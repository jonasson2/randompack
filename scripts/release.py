#!/usr/bin/env python3
"""Prepare releases, inspect registries and manage tagged wheel builds."""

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
WORKFLOWS = {
    "linux": ("manylinux_x86_64", "musllinux_x86_64"),
    "linux-arm": ("manylinux_aarch64",),
    "mac-arm": ("macosx_arm64",),
    "mac-x86": ("macosx_x86_64",),
    "windows": ("win_amd64",),
}
INDEXES = {"testpypi": "https://test.pypi.org", "pypi": "https://pypi.org"}
PYTHONS = ("cp310", "cp311", "cp312", "cp313", "cp314")
NUMBER = r"(?:0|[1-9][0-9]*)(?:\.(?:0|[1-9][0-9]*)){2}"
FIELDS = {
    "src/randompack.h": '#define RANDOMPACK_VERSION "@"',
    "python/pyproject.toml": 'version = "@"',
    "r-package/DESCRIPTION": "Version: @",
    "Randompack.jl/Project.toml": 'version = "@"',
    "packaging/build_tarballs.jl": 'version = v"@"',
    "meson.build": "  version: '@',",
    "python/meson.build": "  version: '@',",
    # Replace VERSION last so a retry still knows the original version.
    "VERSION": "@",
}


def output(*args):
    return subprocess.check_output(args, encoding="utf-8").strip()


def run(*args):
    subprocess.run(args, check=True)


def version_number(value):
    if not re.fullmatch(NUMBER, value):
        raise ValueError("Expected X.Y.Z without leading zeros")
    return value


def update_files(changes):
    with tempfile.TemporaryDirectory(dir=".") as tmp:
        for path, content in changes.items():
            staged = Path(tmp) / path
            staged.parent.mkdir(parents=True, exist_ok=True)
            staged.write_bytes(content.encode("utf-8"))
            shutil.copymode(path, staged)
        for path in changes:
            (Path(tmp) / path).replace(path)
    run("scripts/syncpy.sh")
    run("scripts/syncR.sh")


def versions(version, new=None):
    changes = {}
    for name, pattern in FIELDS.items():
        path = Path(name)
        old = path.read_bytes().decode("utf-8")
        field = pattern.replace("@", f"({NUMBER})")
        matches = list(re.finditer(rf"^{field}\r?$", old, re.M))
        if len(matches) != 1:
            raise ValueError(f"Expected one version field in {name}")
        start, end = matches[0].span(1)
        if old[start:end] not in (version, new):
            raise ValueError(f"{name} has {old[start:end]}, expected {version}")
        if new:
            changes[path] = old[:start] + new + old[end:]
    try:
        if new:
            update_files(changes)
        header = Path("src/randompack.h").read_bytes()
        for folder in ("python/src", "r-package/src", "r-package/inst/include"):
            if (Path(folder) / "randompack.h").read_bytes() != header:
                raise ValueError(f"Stale header in {folder}. Run both sync scripts.")
    except (OSError, ValueError, subprocess.CalledProcessError, KeyboardInterrupt):
        if new:
            print("Version fields or synced sources may be partially updated.",
                  f"Review git status and retry scripts/set_version.sh {new}.",
                  file=sys.stderr)
        raise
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


def latest_run(workflow, tag, commit):
    rows = json.loads(output(
        "gh", "run", "list", "-R", REPO, "--workflow", workflow + ".yml",
        "--commit", commit, "--branch", tag, "--limit", "1", "--json",
        "databaseId,headBranch,headSha,conclusion,status"))
    if not rows:
        return None
    row = rows[0]
    if row["headBranch"] != tag or row["headSha"] != commit:
        raise ValueError(f"Unexpected run for {workflow} at {tag}")
    return row


def wheel_status(version):
    tag = "v" + version
    commit = tagged_commit(version, optional=True)
    if not commit:
        return "no local tag"
    other = []
    for workflow in WORKFLOWS:
        row = latest_run(workflow, tag, commit)
        result = (row["conclusion"] or row["status"]) if row else "missing"
        if result != "success":
            other.append(f"{workflow} {result}")
    total = len(WORKFLOWS)
    return ", ".join([f"{total - len(other)}/{total} successful"] + other)


def pulls(repo):
    if repo == "conda-forge/randompack-feedstock":
        return output("gh", "api", "--paginate", f"repos/{repo}/pulls",
                      "--jq", '.[] | .title + " " + .html_url') or "none open"
    rows = json.loads(output("gh", "pr", "list", "-R", repo, "--search",
                             "randompack in:title", "--json", "title,url"))
    return ", ".join(row["title"] + " " + row["url"] for row in rows) or "none open"


def status(version):
    print("Local VERSION:", local_version())
    print("Working tree:", output("git", "status", "--short", "--branch"))
    checks = {
        "GitHub latest": lambda: output("gh", "release", "view", "-R", REPO,
                                        "--json", "tagName", "--jq", ".tagName"),
        f"Wheels v{version}": lambda: wheel_status(version),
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


def tagged_commit(version, optional=False):
    tag = "v" + version
    try:
        commit = output("git", "rev-parse", "--verify", "--quiet",
                        f"refs/tags/{tag}^{{commit}}")
    except subprocess.CalledProcessError as error:
        if error.returncode != 1:
            raise
        if optional:
            return None
        raise ValueError(f"Missing local tag {tag}") from error
    if output("git", "show", commit + ":VERSION") != version:
        raise ValueError("Tag and VERSION disagree")
    return commit


def archive(version):
    commit = tagged_commit(version)
    url = f"https://github.com/{REPO}/archive/refs/tags/v{version}.tar.gz"
    data = read(url)
    actual = subprocess.check_output(["git", "get-tar-commit-id"],
                                     input=gzip.decompress(data)).decode().strip()
    if actual != commit:
        raise ValueError("GitHub archive does not match the local tag")
    print(url)
    print("Commit:", commit)
    print("SHA-256:", hashlib.sha256(data).hexdigest())


def dispatch(version, workflows):
    tag = "v" + version
    commit = tagged_commit(version)
    remote = output("gh", "api", f"repos/{REPO}/commits/refs/tags/{tag}", "--jq", ".sha")
    if remote != commit:
        raise ValueError("Upstream and local tags disagree")
    for workflow in workflows or WORKFLOWS:
        run("gh", "workflow", "run", workflow + ".yml", "-R", REPO, "--ref", tag)
        print("Dispatched", workflow, tag, flush=True)


def release_dir(version):
    return ROOT / "nogit" / ("release-" + version)


def platform_name(tag):
    if tag == "win_amd64":
        return tag
    tag = tag.replace("manylinux2014_", "manylinux_2_17_")
    match = re.fullmatch(r"(manylinux|musllinux|macosx)_\d+_\d+_(.+)", tag)
    if not match:
        raise ValueError(f"Unexpected platform tag: {tag}")
    return f"{match[1]}_{match[2]}"


def check_wheels(files, version, platforms):
    missing = {(py, platform) for py in PYTHONS for platform in platforms}
    for wheel in files:
        match = re.fullmatch(rf"randompack-{re.escape(version)}-(cp[0-9]+)-\1-(.+)\.whl",
                             wheel.name)
        if not match:
            raise ValueError(f"Unexpected wheel: {wheel.name}")
        # Multiple manylinux policy tags can describe the same architecture.
        tags = {platform_name(tag) for tag in match[2].split(".")}
        if len(tags) != 1:
            raise ValueError(f"Mixed platforms: {wheel.name}")
        key = (match[1], tags.pop())
        if key not in missing:
            raise ValueError(f"Unexpected or duplicate wheel: {wheel.name}")
        missing.remove(key)
    if missing:
        raise ValueError("Missing wheels: " + ", ".join(
            f"{py}-{platform}" for py, platform in sorted(missing)))


def wheels(version):
    tag = "v" + version
    commit = tagged_commit(version)
    dest = release_dir(version) / "wheels"
    if (dest.parent / "SHA256SUMS").exists():
        raise ValueError("Manifest already exists. Restore the recorded wheels.")
    if dest.exists():
        raise ValueError(f"Review existing {dest} before downloading again")
    dest.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=dest.parent) as tmp:
        staged = Path(tmp) / "wheels"
        staged.mkdir()
        for workflow, platforms in WORKFLOWS.items():
            latest = latest_run(workflow, tag, commit)
            if not latest or latest["conclusion"] != "success":
                raise ValueError(f"No successful latest run for {workflow} at {tag}")
            folder = Path(tmp) / workflow
            run("gh", "run", "download", str(latest["databaseId"]), "-R", REPO,
                "-p", "wheels-*", "-D", str(folder))
            files = list(folder.rglob("*.whl"))
            check_wheels(files, version, platforms)
            for wheel in files:
                wheel.rename(staged / wheel.name)
            print(workflow, latest["databaseId"], len(files), "wheels")
        staged.rename(dest)
    print("Verified wheel coverage in", dest)


def check_manifest(sums, files, record):
    lines = []
    hashes = {}
    for path in files:
        digest = hashlib.sha256(path.read_bytes()).hexdigest()
        hashes[path.name] = digest
        lines.append(f"{digest}  {path.relative_to(sums.parent).as_posix()}\n")
    content = "".join(lines)
    if record:
        # Publish only a complete file, without replacing an existing manifest.
        with tempfile.TemporaryDirectory(dir=sums.parent) as tmp:
            staged = Path(tmp) / sums.name
            staged.write_text(content, encoding="utf-8")
            os.link(staged, sums)
        print("Recorded", sums)
    elif sums.read_text(encoding="utf-8") != content:
        raise ValueError(f"Distributions differ from {sums}")
    else:
        print("Verified", sums)
    return hashes


def check_dist(version, record=False, index=None):
    out = release_dir(version)
    wheel_files = sorted((out / "wheels").iterdir())
    platforms = [p for group in WORKFLOWS.values() for p in group]
    check_wheels(wheel_files, version, platforms)
    files = [out / f"randompack-{version}.tar.gz", *wheel_files]
    hashes = check_manifest(out / "SHA256SUMS", files, record)
    if index:
        data = json.loads(read(f"{INDEXES[index]}/pypi/randompack/{version}/json"))
        remote = {item["filename"]: item["digests"]["sha256"] for item in data["urls"]}
        if any(hashes.get(k) != v for k, v in remote.items()):
            raise ValueError(f"Unexpected file or differing digest on {index}")
        missing = [str(path) for path in files if path.name not in remote]
        if missing:
            raise ValueError(f"Missing on {index}:\n" + "\n".join(missing))
        print("Verified all files on", index)


def local_version():
    return version_number(Path("VERSION").read_text(encoding="utf-8").strip())


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="command", required=True)
    commands.add_parser("check")
    commands.add_parser("set-version").add_argument("new", type=version_number)
    actions = {"status": status, "archive": archive, "wheels": wheels}
    for name in (*actions, "dispatch", "check-dist", "check-r"):
        command = commands.add_parser(name)
        command.add_argument("--version", type=version_number, help="defaults to VERSION")
        if name == "dispatch":
            command.add_argument("workflows", nargs="*", help=", ".join(WORKFLOWS))
        if name in ("check-dist", "check-r"):
            group = command.add_mutually_exclusive_group()
            group.add_argument("--record", action="store_true", help="create the manifest")
            if name == "check-dist":
                group.add_argument("--index", choices=INDEXES, help="verify remote files")
    args = parser.parse_args()
    if args.command in ("set-version", "check"):
        versions(local_version(), getattr(args, "new", None))
        return
    version = args.version or local_version()
    if args.command == "check-dist":
        return check_dist(version, args.record, args.index)
    if args.command == "check-r":
        out = release_dir(version)
        tarball = out / f"randompack_{version}.tar.gz"
        check_manifest(out / "R-SHA256SUMS", [tarball], args.record)
        return
    if args.command == "dispatch":
        selected = set(args.workflows)
        if selected - WORKFLOWS.keys() or len(selected) != len(args.workflows):
            parser.error("Choose each workflow at most once from " + ", ".join(WORKFLOWS))
        dispatch(version, args.workflows)
        return
    return actions[args.command](version)


if __name__ == "__main__":
    os.chdir(ROOT)
    try:
        sys.exit(main())
    except (ValueError, OSError, subprocess.CalledProcessError) as error:
        sys.exit(str(error))
