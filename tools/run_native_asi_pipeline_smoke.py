#!/usr/bin/env python3
"""Load the actual built ASI; use SDK DirectInput/Raw Input and private camera fixtures."""
import argparse
import hashlib
import json
import os
import pathlib
import shutil
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--configuration", choices=("Debug", "Release"), default="Release")
    parser.add_argument("--asi", type=pathlib.Path, required=True)
    args = parser.parse_args()
    out = ROOT / "build/feature-completion" / ("native-pipeline-" + args.configuration)
    out.mkdir(parents=True, exist_ok=True)
    evidence = {"scope": __doc__, "status": "NOT RUN", "cases": [],
                "limitations": "synthetic SendInput and private camera snippets; no GTA or physical polling"}
    report = out / "results.json"

    def save():
        # Readers see a complete record. A killed rerun must not leave an old PASS.
        temp = report.with_suffix(".tmp")
        temp.write_text(json.dumps(evidence, indent=2) + "\n", encoding="utf-8")
        temp.replace(report)

    evidence["stage"] = "preflight"
    save()
    try:
        if os.name != "nt":
            evidence["reason"] = "native Windows/MSVC x86 required"
            print("NOT RUN:", evidence["reason"])
            return 2
        if not args.asi.is_file():
            evidence["reason"] = f"ASI file unavailable: {args.asi}"
            print("NOT RUN:", evidence["reason"])
            return 2
        source_asi = args.asi.resolve(strict=True)
        evidence["asi_sha256"] = sha(source_asi)
        executable = out / "asi-pipeline-smoke.exe"
        command = ["cl", "/nologo", "/std:c++17", "/EHsc", "/W4", "/WX", "/MT",
                   "/Od" if args.configuration == "Debug" else "/O2", "/D_WIN32_WINNT=0x0601",
                   "/DNOMINMAX", "/I" + str(ROOT / "src"),
                   str(ROOT / "tests/integration/windows_asi_pipeline_smoke.cpp"),
                   "/Fe:" + str(executable), "/Fo:" + str(out) + "\\", "/link",
                   "/MACHINE:X86", "/BASE:0x10000000", "/DYNAMICBASE:NO",
                   "user32.lib", "dinput8.lib", "dxguid.lib"]
        evidence["stage"] = "compile"
        evidence["status"] = "RUNNING"
        save()
        build = subprocess.run(command, cwd=out, capture_output=True, text=True, timeout=120)
        (out / "build.log").write_text(build.stdout + build.stderr, encoding="utf-8")
        evidence["build"] = {"command": command, "exit_code": build.returncode}
        if build.returncode:
            evidence["status"] = "FAIL"
            print(build.stdout + build.stderr)
            return 1
        blocked = False
        cases=[(fmt+("-buffered" if buffered else "-individual"),buffered)
               for fmt in ("standard","extended") for buffered in (0,1)]
        cases.extend([(name,0) for name in ("foreign-owner","capture-stop","capture-stop-no-fallback","native-format")])
        evidence["stage"] = "test"
        for name,buffered in cases:
            evidence["current_case"] = name
            save()
            case_dir = out / name
            case_dir.mkdir(exist_ok=True)
            asi = case_dir / "ModernInputFix.asi"
            shutil.copyfile(source_asi, asi)
            log = case_dir / "ModernInputFix.log"
            log.unlink(missing_ok=True)
            # Isolated test profile. Public/testing INIs remain unchanged.
            (case_dir / "ModernInputFix.ini").write_text(
                "[General]\nSchemaVersion=2\nEnabled=1\n[RawInput]\nEnabled=1\n"
                f"BufferedInput={buffered}\n[Sensitivity]\nEnabled=1\n"
                "FixAxisImbalance=1\nSensitivityX=1\nSensitivityY=1\n"
                f"[Compatibility]\nSafeFallback={0 if name in ('foreign-owner','capture-stop-no-fallback') else 1}\n"
                "[Debug]\nEnabled=1\nLogErrors=1\nLogInputStatistics=1\n", encoding="ascii")
            env = dict(os.environ, MIF_TEST_ASI=str(asi), MIF_TEST_LOG=str(log))
            process = subprocess.run([str(executable), name], cwd=case_dir,
                env=env, capture_output=True, text=True, timeout=80)
            (case_dir / "host.log").write_text(process.stdout + process.stderr, encoding="utf-8")
            if sha(asi) != evidence["asi_sha256"]:
                raise RuntimeError("test ASI differs from the built source")
            row = {"case": name, "exit_code": process.returncode,
                   "asi_sha256": sha(asi), "observations": [line for line in process.stdout.splitlines()
                       if line.startswith(("PIPELINE ", "PASS:", "BLOCKED:", "FAIL:"))]}
            evidence["cases"].append(row)
            print("::notice title=Actual ASI pipeline::" + json.dumps(row, separators=(",", ":")))
            if process.returncode not in (0, 77):
                evidence["status"] = "FAIL"
                print(process.stdout + process.stderr)
                if log.exists():
                    print(log.read_text(encoding="utf-8", errors="replace")[-10000:])
                return 1
            blocked = blocked or process.returncode == 77
        evidence.pop("current_case", None)
        evidence["stage"] = "complete"
        evidence["status"] = "PARTIAL" if blocked else "PASS"
        return 77 if blocked else 0
    except (OSError, subprocess.TimeoutExpired, RuntimeError) as error:
        # No native tests ran if the compiler was not installed. Timeouts and
        # aborted build/case attempts, on the other hand, are test-run failures.
        unavailable = isinstance(error, FileNotFoundError) and evidence["stage"] == "compile"
        evidence["status"] = "NOT RUN" if unavailable else "FAIL"
        evidence["reason"] = str(error)
        print(evidence["status"] + ":", evidence["reason"])
        return 2 if unavailable else 1
    finally:
        save()


if __name__ == "__main__":
    sys.exit(main())
