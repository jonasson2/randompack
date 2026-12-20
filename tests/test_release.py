"""Offline checks for release preparation, recovery and wheel selection."""

from contextlib import redirect_stderr, redirect_stdout
import hashlib
import io
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "scripts"))
import release


class Versions(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.addCleanup(os.chdir, Path.cwd())
        os.chdir(tmp.name)
        for name in (*release.FIELDS, "LICENSE", "scripts/syncpy.sh", "scripts/syncR.sh",
                     "scripts/check-builtin-blas-exports.py"):
            Path(name).parent.mkdir(parents=True, exist_ok=True)
            shutil.copy(ROOT / name, name)
        Path("r-package/inst").mkdir()
        self.old = release.local_version()
        self.new = ("1" if self.old[0] != "1" else "2") + self.old[1:]
        quiet = patch.object(release, "run", self.run_sync)
        quiet.start()
        self.addCleanup(quiet.stop)

    def bump(self):
        with redirect_stdout(io.StringIO()):
            release.versions(release.local_version(), self.new)
            release.versions(release.local_version())
        self.assertEqual(release.local_version(), self.new)

    def test_same_size_and_timestamp(self):
        # Give the new header the same mtime as both existing copies.
        header = Path("src/randompack.h")
        self.run_sync("scripts/syncpy.sh")
        self.run_sync("scripts/syncR.sh")
        timestamp = header.stat().st_mtime_ns
        replace = Path.replace

        def same_time(path, dest):
            if dest == header:
                os.utime(path, ns=(timestamp, timestamp))
            return replace(path, dest)

        with patch.object(Path, "replace", same_time):
            self.bump()

    @staticmethod
    def run_sync(script):
        subprocess.run([script], stdout=subprocess.DEVNULL, check=True)

    def test_interrupted_replace_and_sync(self):
        replace = Path.replace

        def interrupt(path, dest):
            if dest == Path("python/pyproject.toml"):
                raise OSError("interrupted")
            return replace(path, dest)

        with redirect_stderr(io.StringIO()):
            with patch.object(Path, "replace", interrupt), self.assertRaises(OSError):
                self.bump()
            self.assertEqual(release.local_version(), self.old)
            with patch.object(release, "run", side_effect=OSError), \
                 self.assertRaises(OSError):
                self.bump()
            self.assertEqual(release.local_version(), self.new)
        self.bump()

    def test_mismatch_before_writes(self):
        Path("meson.build").write_text("  version: '99.99.99',\n", encoding="utf-8")
        header = Path("src/randompack.h").read_bytes()
        with self.assertRaisesRegex(ValueError, "meson.build"):
            self.bump()
        self.assertEqual(Path("src/randompack.h").read_bytes(), header)
        for invalid in ("01.2.3", "1.02.3", "1.2.03", "1.2", "1a2b3"):
            with self.assertRaises(ValueError):
                release.version_number(invalid)

    def test_untagged(self):
        subprocess.run(["git", "init", "-q"], check=True)
        self.assertEqual(release.wheel_status(self.new), "no local tag")
        with self.assertRaisesRegex(ValueError, "Missing local tag"):
            release.tagged_commit(self.new)


class Wheels(unittest.TestCase):
    def test_expected_workflows_only(self):
        def listing(*args):
            workflow = args[args.index("--workflow") + 1]
            if workflow == "windows.yml":
                return "[]"
            return json.dumps([dict(headBranch="v1.2.3", headSha="abc",
                                    conclusion="success")])

        with patch.object(release, "tagged_commit", return_value="abc"), \
             patch.object(release, "output", listing):
            self.assertEqual(release.wheel_status("1.2.3"),
                             "4/5 successful, windows missing")

    def test_wrong_tag_or_commit(self):
        for branch, sha in (("main", "abc"), ("v1.2.3", "def")):
            rows = json.dumps([dict(headBranch=branch, headSha=sha)])
            with patch.object(release, "output", return_value=rows), \
                 self.assertRaises(ValueError):
                release.latest_run("linux", "v1.2.3", "abc")

    def test_partial_dispatch(self):
        with patch.object(release, "tagged_commit", return_value="abc"), \
             patch.object(release, "output", return_value="abc"), \
             patch.object(release, "run", side_effect=[None, OSError, None]) as run, \
             redirect_stdout(io.StringIO()) as log:
            with self.assertRaises(OSError):
                release.dispatch("1.2.3", ["linux", "windows"])
            self.assertIn("Dispatched linux v1.2.3", log.getvalue())
            release.dispatch("1.2.3", ["windows"])
            self.assertEqual([c.args[3] for c in run.call_args_list],
                             ["linux.yml", "windows.yml", "windows.yml"])
            self.assertEqual(run.call_args.args[-2:], ("--ref", "v1.2.3"))

    def test_mismatched_upstream_tag_blocks_dispatch(self):
        with patch.object(release, "tagged_commit", return_value="abc"), \
             patch.object(release, "output", return_value="def"), \
             patch.object(release, "run") as run:
            with self.assertRaisesRegex(ValueError, "tags disagree"):
                release.dispatch("1.2.3", [])
            run.assert_not_called()

    def test_incomplete_download_is_retryable(self):
        row = dict(databaseId=1, conclusion="success")
        with tempfile.TemporaryDirectory() as tmp, \
             patch.object(release, "ROOT", Path(tmp)), \
             patch.object(release, "tagged_commit", return_value="abc"), \
             patch.object(release, "latest_run", return_value=row), \
             patch.object(release, "run") as download:
            dest = release.release_dir("1.2.3") / "wheels"
            with self.assertRaisesRegex(ValueError, "Missing wheels"):
                release.wheels("1.2.3")
            self.assertFalse(dest.exists())
            self.assertFalse(list(dest.parent.iterdir()))
            dest.mkdir()
            with self.assertRaisesRegex(ValueError, "existing"):
                release.wheels("1.2.3")
            dest.rmdir()
            (dest.parent / "SHA256SUMS").touch()
            with self.assertRaisesRegex(ValueError, "Manifest already exists"):
                release.wheels("1.2.3")
            download.assert_called_once()

    def test_interrupted_manifest_is_retryable(self):
        def interrupt(path, content, **kwargs):
            path.write_bytes(content[:8].encode())
            raise KeyboardInterrupt()

        with tempfile.TemporaryDirectory() as tmp, redirect_stdout(io.StringIO()), \
             patch.object(release, "ROOT", Path(tmp)):
            out = release.release_dir("1.2.3")
            out.mkdir(parents=True)
            sums = out / "R-SHA256SUMS"
            archive = out / "randompack_1.2.3.tar.gz"
            archive.write_bytes(b"candidate")
            command = ["release.py", "check-r", "--version", "1.2.3"]
            with patch.object(Path, "write_text", interrupt), \
                 patch.object(sys, "argv", command + ["--record"]), \
                 self.assertRaises(KeyboardInterrupt):
                release.main()
            self.assertEqual(list(out.iterdir()), [archive])
            with patch.object(sys, "argv", command + ["--record"]):
                release.main()
            with patch.object(sys, "argv", command):
                release.main()
            digest = hashlib.sha256(b"candidate").hexdigest()
            self.assertEqual(sums.read_text(), f"{digest}  {archive.name}\n")

    def test_index_checks_and_partial_uploads(self):
        with tempfile.TemporaryDirectory() as tmp, redirect_stdout(io.StringIO()), \
             patch.object(release, "ROOT", Path(tmp)), \
             patch.object(release, "WORKFLOWS", {"windows": ("win_amd64",)}), \
             patch.object(release, "read") as read:
            out = release.release_dir("1.2.3")
            (out / "wheels").mkdir(parents=True)
            files = [out / "randompack-1.2.3.tar.gz"] + [
                out / "wheels" / f"randompack-1.2.3-{py}-{py}-win_amd64.whl"
                for py in release.PYTHONS]
            urls = []
            for path in files:
                content = path.name.encode()
                path.write_bytes(content)
                urls.append(dict(filename=path.name,
                                 digests=dict(sha256=hashlib.sha256(content).hexdigest())))
            release.check_dist("1.2.3", record=True)
            read.return_value = json.dumps({"urls": urls})
            release.check_dist("1.2.3", index="pypi")
            read.assert_called_with("https://pypi.org/pypi/randompack/1.2.3/json")
            read.return_value = json.dumps({"urls": urls[1:-1]})
            with self.assertRaisesRegex(ValueError, "Missing on testpypi") as error:
                release.check_dist("1.2.3", index="testpypi")
            read.assert_called_with("https://test.pypi.org/pypi/randompack/1.2.3/json")
            self.assertEqual(str(error.exception).splitlines()[1:],
                             [str(files[0]), str(files[-1])])
            urls[1]["digests"]["sha256"] = "wrong"
            read.return_value = json.dumps({"urls": urls[1:]})
            with self.assertRaisesRegex(ValueError, "differing digest"):
                release.check_dist("1.2.3", index="pypi")

    def test_original_files_required_for_upload(self):
        with tempfile.TemporaryDirectory() as tmp, redirect_stdout(io.StringIO()), \
             patch.object(release, "ROOT", Path(tmp)), \
             patch.object(release, "WORKFLOWS", {"windows": ("win_amd64",)}):
            out = release.release_dir("1.2.3")
            (out / "wheels").mkdir(parents=True)
            sdist = out / "randompack-1.2.3.tar.gz"
            sdist.touch()
            for py in release.PYTHONS:
                wheel = out / "wheels" / f"randompack-1.2.3-{py}-{py}-win_amd64.whl"
                wheel.touch()
            release.check_dist("1.2.3", record=True)
            release.check_dist("1.2.3")
            sdist.write_bytes(b"rebuilt")
            with self.assertRaises(FileExistsError):
                release.check_dist("1.2.3", record=True)
            with self.assertRaisesRegex(ValueError, "differ"):
                release.check_dist("1.2.3")
            wheel.unlink()
            with self.assertRaisesRegex(ValueError, "Missing wheels"):
                release.check_dist("1.2.3")

    def test_linux_arm_matrix(self):
        platform = "manylinux2014_aarch64.manylinux_2_17_aarch64"
        files = [Path(f"randompack-1.2.3-{py}-{py}-{platform}.whl")
                 for py in release.PYTHONS]
        expected = release.WORKFLOWS["linux-arm"]
        release.check_wheels(files, "1.2.3", expected)
        with self.assertRaisesRegex(ValueError, release.PYTHONS[-1]):
            release.check_wheels(files[:-1], "1.2.3", expected)
        for other in (files[0], Path(str(files[0]).replace("aarch64", "x86_64")),
                      Path(str(files[0]).replace("1.2.3", "1.2.4"))):
            with self.assertRaises(ValueError):
                release.check_wheels(files + [other], "1.2.3", expected)


if __name__ == "__main__":
    unittest.main()
