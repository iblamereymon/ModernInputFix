"""Exercise reporting on aborted native smoke runs without impersonating a native pass."""
import contextlib
import importlib.util
import io
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import types
import unittest
from unittest import mock


SCRIPT = Path(__file__).resolve().parents[2] / "tools/run_native_asi_pipeline_smoke.py"
spec = importlib.util.spec_from_file_location("native_pipeline", SCRIPT)
pipeline = importlib.util.module_from_spec(spec)
spec.loader.exec_module(pipeline)


class NativePipelineEvidence(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory()
        self.addCleanup(temp.cleanup)
        self.root = Path(temp.name)
        self.asi = self.root / "fixture.asi"
        self.results = self.root / "build/feature-completion/native-pipeline-Release/results.json"
        self.results.parent.mkdir(parents=True)
        self.results.write_text('{"status":"PASS","cases":["from a previous run"]}')

    def run_fixture(self, platform_name, effect=None):
        fake_os = types.SimpleNamespace(name=platform_name, environ=os.environ)
        with mock.patch.object(pipeline, "ROOT", self.root), mock.patch.object(pipeline, "os", fake_os), \
                mock.patch.object(sys, "argv", ["runner", "--asi", str(self.asi)]), \
                mock.patch.object(pipeline.subprocess, "run", side_effect=effect), \
                contextlib.redirect_stdout(io.StringIO()):
            code = pipeline.main()
        return code, json.loads(self.results.read_text())

    def test_unsupported_host_invalidates_prior_pass(self):
        code, evidence = self.run_fixture("posix")
        self.assertEqual(code, 2)
        self.assertEqual(evidence["status"], "NOT RUN")
        self.assertEqual(evidence["cases"], [])
        self.assertIn("Windows", evidence["reason"])

    def test_missing_artifact_marks_preflight_not_run(self):
        code, evidence = self.run_fixture("nt")
        self.assertNotEqual(code, 0)
        self.assertEqual(evidence["status"], "NOT RUN")
        self.assertEqual(evidence["stage"], "preflight")
        self.assertEqual(evidence["cases"], [])
        self.assertIn("fixture.asi", evidence["reason"])

    def test_missing_compiler_is_not_a_native_failure(self):
        self.asi.write_bytes(b"test-only: no compiler installed")
        code, evidence = self.run_fixture("nt", FileNotFoundError("cl"))
        self.assertEqual(code, 2)
        self.assertEqual(evidence["status"], "NOT RUN")
        self.assertEqual(evidence["stage"], "compile")

    def test_mocked_case_outcomes_keep_partial_distinct_from_pass(self):
        self.asi.write_bytes(b"test-only: mocked case results")
        for first, code, expected, count in ((0, 0, "PASS", 8), (77, 77, "PARTIAL", 8),
                                             (1, 1, "FAIL", 1)):
            with self.subTest(first_case_exit=first):
                result = lambda n: subprocess.CompletedProcess([], n, stdout="", stderr="")
                mocked = [result(0), result(first)] + [result(0)] * 7
                actual, evidence = self.run_fixture("nt", mocked)
                self.assertEqual(actual, code)
                self.assertEqual(evidence["status"], expected)
                self.assertEqual(len(evidence["cases"]), count)
                self.assertEqual(evidence["cases"][0]["exit_code"], first)

    def test_timed_out_compiler_does_not_report_not_run(self):
        self.asi.write_bytes(b"test-only: the mocked compiler times out")
        code, evidence = self.run_fixture("nt", subprocess.TimeoutExpired(["cl"], 120))
        self.assertNotEqual(code, 0)
        self.assertEqual(evidence["status"], "FAIL")
        self.assertEqual(evidence["cases"], [])
        self.assertIn("timed out", evidence["reason"])


if __name__ == "__main__":
    unittest.main()
