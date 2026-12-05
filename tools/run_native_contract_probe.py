#!/usr/bin/env python3
"""Observe the real Windows SDK mouse contract in fresh x86 processes."""
import json
import os
import pathlib
import platform
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]


def main():
    if os.name != "nt":
        print("NOT RUN: native Windows/MSVC x86 required")
        return 2
    out = ROOT / "build/feature-completion/native-contract"
    out.mkdir(parents=True, exist_ok=True)
    executable = out / "contract-probe.exe"
    command = ["cl", "/nologo", "/std:c++17", "/EHsc", "/O2", "/MT", "/W4", "/WX",
               "/D_WIN32_WINNT=0x0601", "/DNOMINMAX",
               str(ROOT / "tests/integration/windows_contract_probe.cpp"),
               "/Fe:" + str(executable), "/Fo:" + str(out) + "\\",
               "/link", "/MACHINE:X86", "user32.lib", "dinput8.lib", "dxguid.lib"]
    results = {"scope": "native SDK observation; no ASI or physical input",
               "platform": platform.platform(), "commands": [], "cases": []}
    try:
        build = subprocess.run(command, cwd=ROOT, text=True, capture_output=True, timeout=120)
        (out / "build.log").write_text(build.stdout + build.stderr, encoding="utf-8")
        results["commands"].append({"command": command, "exit_code": build.returncode})
        if build.returncode:
            print(build.stdout + build.stderr)
            return build.returncode
        for name, option in (("standard", "1"), ("extended", "2")):
            process = subprocess.run([str(executable), option], cwd=ROOT, text=True,
                                     capture_output=True, timeout=30)
            (out / (name + ".log")).write_text(process.stdout + process.stderr, encoding="utf-8")
            records = [json.loads(line[9:]) for line in process.stdout.splitlines()
                       if line.startswith("CONTRACT ")]
            case = {"format": name, "exit_code": process.returncode, "records": records}
            loads=[json.loads(line[12:]) for line in process.stdout.splitlines() if line.startswith("ATOMIC_LOAD ")]
            case['atomic_load_probe']=loads
            results["cases"].append(case)
            # One compact annotation per format, below GitHub's 4096-byte limit.
            print("::notice title=Native SDK contract::" + json.dumps(case, separators=(",", ":")))
            if process.returncode or len(records) < 15:
                print(process.stdout + process.stderr)
                return process.returncode or 1
        return 0
    finally:
        (out / "results.json").write_text(json.dumps(results, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    sys.exit(main())
