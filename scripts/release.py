#!/usr/bin/env python3
"""Local release preparation and read-only registry checks for Randompack."""

import argparse
import concurrent.futures
import gzip
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import urllib.request

ROOT = Path(__file__).resolve().parents[1]
REPO = "jonasson2/randompack"
WORKFLOWS = ("linux", "linux-arm", "mac-arm", "mac-x86", "windows")
NUMBER = r"[0-9]+\.[0-9]+\.[0-9]+"
FIELDS = {
    "VERSION": r"^()@()$",
    "src/randompack.h": r'^(#define RANDOMPACK_VERSION ")@(")$',
    "python/pyproject.toml": r'^(version = ")@(")$',
    "r-package/DESCRIPTION": r"^(Version: )@()$",
    "Randompack.jl/Project.toml": r'^(version = ")@(")$',
    "packaging/build_tarballs.jl": r'^(version = v")@(")$',
    "meson.build": r"^(  version: ')@(',)$",
    "python/meson.build": r"^(  version: ')@(',)$",
}


def output(*args):
    return subprocess.check_output(args, text=True).strip()


def run(*args):
    subprocess.run(args, check=True)


def versions(new=None):
    changes = {}
    for name, pattern in FIELDS.items():
        path = Path(name)
        old = path.read_text()
        matches = list(re.finditer(pattern.replace("@", NUMBER), old, re.M))
        if len(matches) != 1:
            raise ValueError(f"Expected one version field in {name}")
        match = matches[0]
        start, end = match.end(1), match.start(2)
        if old[start:end] != version:
            raise ValueError(f"{name} has {old[start:end]}, expected {version}")
        if new:
            changes[path] = old[:start] + new + old[end:]
    if new:
        for path, content in changes.items():
            path.write_text(content)
        run("scripts/syncpy.sh")
        run("scripts/syncR.sh")
    header = Path("src/randompack.h").read_bytes()
    for folder in ("python/src", "r-package/src", "r-package/inst/include"):
        if (Path(folder) / "randompack.h").read_bytes() != header:
            raise ValueError(f"Stale header in {folder}. Run both sync scripts.")
    print("Version fields and public headers agree:", new or version)
    print("Review Randompack_jll compatibility, CHANGELOG.md and r-package/NEWS.md.")


def read(url):
    with urllib.request.urlopen(url, timeout=20) as response:
        return response.read()


def registry(path):
    data = read("https://raw.githubusercontent.com/JuliaRegistries/General/master/"
                + path + "/Versions.toml").decode()
    versions = re.findall(r'^\["([^"]+)"\]', data, re.M)
    if not versions:
        raise ValueError("No versions in General")
    return versions[-1]


def cran():
    url = "https://cran.r-project.org/web/packages/randompack/DESCRIPTION"
    match = re.search(r"^Version: (\S+)", read(url).decode(), re.M)
    if not match:
        raise ValueError("No version in CRAN DESCRIPTION")
    return match[1]


def wheel_status():
    runs = json.loads(output("gh", "run", "list", "-R", REPO, "--commit",
                             tagged_commit(), "--limit", "100", "--json",
                             "headBranch,workflowName,conclusion,status"))
    latest = {}
    for row in runs:
        name = row["workflowName"]
        if row["headBranch"] == tag and name.endswith("-wheels"):
            latest.setdefault(name, row["conclusion"] or row["status"])
    passed = sum(result == "success" for result in latest.values())
    other = [f"{name} {result}" for name, result in latest.items() if result != "success"]
    return ", ".join([f"{passed}/{len(WORKFLOWS)} successful"] + other)


def pulls(repo):
    rows = json.loads(output("gh", "pr", "list", "-R", repo, "--search",
                             "randompack in:title", "--json", "title,url"))
    return ", ".join(row["title"] + " " + row["url"] for row in rows) or "none open"


def status():
    print("Local VERSION:", version)
    print("Working tree:", output("git", "status", "--short", "--branch"))
    checks = {
        "GitHub latest": lambda: output("gh", "release", "view", "-R", REPO,
                                        "--json", "tagName", "--jq", ".tagName"),
        f"Wheels {tag}": wheel_status,
        "PyPI": lambda: json.loads(
            read("https://pypi.org/pypi/randompack/json"))["info"]["version"],
        "CRAN": cran,
        "Julia binary": lambda: registry("jll/R/Randompack_jll"),
        "Julia wrapper": lambda: registry("R/Randompack"),
        "Yggdrasil PRs": lambda: pulls("JuliaPackaging/Yggdrasil"),
        "General PRs": lambda: pulls("JuliaRegistries/General"),
        "Feedstock PRs": lambda: pulls("conda-forge/randompack-feedstock"),
    }
    for package in ("librandompack", "randompack"):
        checks["conda " + package] = lambda p=package: json.loads(read(
            "https://api.anaconda.org/package/conda-forge/" + p))["latest_version"]
    failed = False
    with concurrent.futures.ThreadPoolExecutor(max_workers=6) as pool:
        results = {name: pool.submit(check) for name, check in checks.items()}
        for name, result in results.items():
            try:
                print(f"{name:22} {result.result()}")
            except Exception as error:
                print(f"{name:22} unknown ({error})")
                failed = True
    print("Check CRAN confirmation mail and pending submissions before uploading.")
    return int(failed)


def tagged_commit():
    commit = output("git", "rev-parse", "--verify", f"refs/tags/{tag}^{{commit}}")
    if output("git", "show", commit + ":VERSION") != version:
        raise ValueError("Tag and VERSION disagree")
    return commit


def archive():
    commit = tagged_commit()
    url = f"https://github.com/{REPO}/archive/refs/tags/{tag}.tar.gz"
    data = read(url)
    actual = subprocess.check_output(["git", "get-tar-commit-id"],
                                     input=gzip.decompress(data)).decode().strip()
    if actual != commit:
        raise ValueError("GitHub archive does not match the local tag")
    print(url)
    print("Commit:", commit)
    print("SHA-256:", hashlib.sha256(data).hexdigest())


def wheels(dispatch):
    commit = tagged_commit()
    if dispatch:
        remote = output("gh", "api", f"repos/{REPO}/commits/{tag}", "--jq", ".sha")
        if remote != commit:
            raise ValueError("Upstream and local tags disagree")
        for workflow in WORKFLOWS:
            run("gh", "workflow", "run", workflow + ".yml", "-R", REPO, "--ref", tag)
        return
    dest = ROOT / "nogit" / ("release-" + version) / "wheels"
    if dest.exists():
        raise ValueError(f"Review existing {dest} before downloading again")
    dest.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=dest.parent) as tmp:
        staged = Path(tmp) / "wheels"
        staged.mkdir()
        for workflow in WORKFLOWS:
            runs = json.loads(output(
                "gh", "run", "list", "-R", REPO, "--workflow", workflow + ".yml",
                "--commit", commit, "--json", "databaseId,headBranch,conclusion"))
            latest = next((r for r in runs if r["headBranch"] == tag), None)
            if not latest or latest["conclusion"] != "success":
                raise ValueError(f"No successful latest run for {workflow} at {tag}")
            folder = Path(tmp) / workflow
            run("gh", "run", "download", str(latest["databaseId"]), "-R", REPO,
                "-p", "wheels-*", "-D", str(folder))
            files = list(folder.rglob("*.whl"))
            if not files:
                raise ValueError(f"No wheels for {workflow}")
            for wheel in files:
                target = staged / wheel.name
                if not wheel.name.startswith(f"randompack-{version}-") or target.exists():
                    raise ValueError(f"Unexpected or duplicate wheel: {wheel.name}")
                shutil.move(wheel, target)
            print(workflow, latest["databaseId"], len(files), "wheels")
        staged.rename(dest)
    print("Review wheel coverage in", dest)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    for name in ("status", "check", "archive", "wheels", "dispatch"):
        commands.add_parser(name)
    commands.add_parser("set-version").add_argument("new")
    args = parser.parse_args()
    if args.command == "status":
        return status()
    if args.command == "check":
        versions()
    elif args.command == "set-version":
        if not re.fullmatch(NUMBER, args.new):
            parser.error("Expected X.Y.Z")
        versions(args.new)
    elif args.command == "archive":
        archive()
    else:
        wheels(args.command == "dispatch")


if __name__ == "__main__":
    os.chdir(ROOT)
    version = Path("VERSION").read_text().strip()
    if not re.fullmatch(NUMBER, version):
        sys.exit("Expected X.Y.Z in VERSION")
    tag = "v" + version
    try:
        sys.exit(main())
    except (ValueError, OSError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
