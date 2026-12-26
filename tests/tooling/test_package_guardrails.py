"""Run distribution and provenance checks as real scripts, including under -O.

The release-helper fixture models the PE report boundary; real PE parsing is
covered by test_verify_pe.py against compiled Windows artifact bytes.
"""
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import unittest
import zipfile


ROOT = Path(__file__).resolve().parents[2]
VERSION = "0.11.0-dev"


def digest(data):
    return hashlib.sha256(data).hexdigest()


class PackageGuardrails(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.base = Path(temp.name)
        self.root = self.base / "source"
        (self.root / "tools").mkdir(parents=True)

    def copy_script(self, relative):
        shutil.copy2(ROOT / relative, self.root / relative)

    def run_script(self, script, optimized=False, *args):
        return subprocess.run(
            [sys.executable, *(["-O"] if optimized else []), str(self.root / script), *args],
            stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, check=False,
        )

    def test_package_verifier(self):
        self.copy_script("verify_package.py")
        artifact = self.root / "example"
        artifact.write_bytes(b"expected")
        valid = f"{digest(artifact.read_bytes())}  example\n"
        cases = [(valid, True), (f"{'0' * 64}  example\n", False),
                 ("", False), (valid + valid, False), (valid.replace("example", "missing"), False)]
        for content, should_pass in cases:
            (self.root / "SHA256SUMS").write_text(content)
            for mode in (False, True):
                with self.subTest(content=content, optimized=mode):
                    result = self.run_script("verify_package.py", mode)
                    self.assertEqual(result.returncode == 0, should_pass, result.stdout)

    def test_strict_inventory_optional_for_extracted_package(self):
        self.copy_script("verify_package.py")
        (self.root / "sample.ini").write_bytes(b"contents")
        files = [self.root / "verify_package.py", self.root / "sample.ini"]
        (self.root / "SHA256SUMS").write_text("".join(
            f"{digest(p.read_bytes())}  {p.name}\n" for p in files))
        for mode in (False, True):
            with self.subTest(optimized=mode):
                extra = self.root / "local.log"
                extra.unlink(missing_ok=True)
                pristine = self.run_script("verify_package.py", mode, "--strict-inventory")
                self.assertEqual(pristine.returncode, 0, pristine.stdout)
                extra.write_bytes(b"unlisted")
                relaxed = self.run_script("verify_package.py", mode)
                self.assertEqual(relaxed.returncode, 0, relaxed.stdout)
                strict = self.run_script("verify_package.py", mode, "--strict-inventory")
                self.assertNotEqual(strict.returncode, 0, strict.stdout)
                self.assertIn("local.log", strict.stdout)

    def test_strict_baseline_checks_installed_source_under_optimization(self):
        script = "tools/verify_baseline.py"
        self.copy_script(script)
        (self.root / "baseline").mkdir()
        (self.root / "src").mkdir()
        src = self.root / "src/test.cpp"
        src.write_bytes(b"original source")
        archive = self.root / "baseline/upstream-v1.0.7.zip"
        with zipfile.ZipFile(archive, "w") as z:
            z.comment = b"test-commit"
            z.writestr("upstream/src/test.cpp", src.read_bytes())
        manifest = {"archive_sha256": digest(archive.read_bytes()),
                    "archive_comment_commit": "test-commit",
                    "files": {"src/test.cpp": digest(src.read_bytes())}}
        (self.root / "baseline/manifest.json").write_text(json.dumps(manifest))
        for mode in (False, True):
            with self.subTest(optimized=mode):
                src.write_bytes(b"original source")
                valid = self.run_script(script, mode, "--strict-working-tree")
                self.assertEqual(valid.returncode, 0, valid.stdout)
                src.write_bytes(b"changed source")
                invalid = self.run_script(script, mode, "--strict-working-tree")
                self.assertNotEqual(invalid.returncode, 0, invalid.stdout)
                self.assertIn("src/test.cpp", invalid.stdout)

    def test_binary_digest_is_not_archive_digest(self):
        script = "tools/package-release.py"
        self.copy_script(script)
        (self.root / "tools/verify_pe.py").write_text(
            "import hashlib\ndef inspect(data):\n"
            "    return {'file_version': [0, 11, 0, 0], 'sha256': hashlib.sha256(data).hexdigest()}\n"
        )
        (self.root / "src").mkdir()
        (self.root / "src/version.h").write_text(f'#define PLUGIN_VERSION "{VERSION}"\n')
        (self.root / "debug").mkdir()
        binary = VERSION.encode("utf-16le")
        (self.root / "ModernInputFix.asi").write_bytes(binary)
        (self.root / "debug/ModernInputFix.asi").write_bytes(binary)
        current = {"filename": "distribution.zip", "asi_sha256": digest(binary), "sha256": "0" * 64}
        old = {"filename": "distribution.zip", "sha256": digest(binary), "zip_sha256": "0" * 64}
        invalid = dict(current, asi_sha256="f" * 64)
        archive_only = {"filename": "distribution.zip", "sha256": digest(binary)}
        # The output path gate must trigger before any provenance or archive writes.
        for mode in (False, True):
            inside = self.root / "not-allowed.zip"
            rejected = self.run_script(script, mode, inside)
            self.assertNotEqual(rejected.returncode, 0, rejected.stdout)
            self.assertIn("outside the source tree", rejected.stdout)
            self.assertFalse(inside.exists())
        for schema, should_pass in ((current, True), (old, True), (invalid, False), (archive_only, False)):
            for mode in (False, True):
                with self.subTest(fields=list(schema), should_pass=should_pass, optimized=mode):
                    record = {"version": VERSION, "release": schema, "debug": schema}
                    (self.root / "BUILD_PROVENANCE.json").write_text(json.dumps(record))
                    target = self.base / "package.zip"
                    target.unlink(missing_ok=True)
                    result = self.run_script(script, mode, target)
                    self.assertEqual(result.returncode == 0, should_pass, result.stdout)
                    self.assertEqual(target.exists(), should_pass, result.stdout)
                    if should_pass:
                        with zipfile.ZipFile(target) as z:
                            self.assertEqual(z.read("package/ModernInputFix.asi"), binary)
                            self.assertEqual(z.read("package/debug/ModernInputFix.asi"), binary)


if __name__ == "__main__":
    unittest.main()
