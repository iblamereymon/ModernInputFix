#!/usr/bin/env python3
"""Production input optimization regression tests with instrumented Win32 doubles."""
import argparse
import json
import pathlib
import subprocess
import sys

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--compiler', choices=['g++', 'cl'], default='g++')
parser.add_argument('--sanitize', action='store_true')
args = parser.parse_args()
root = pathlib.Path(__file__).resolve().parents[1]
out = root / 'build/010' / ('input-asan' if args.sanitize else 'input')
out.mkdir(parents=True, exist_ok=True)
exe = out / ('input.exe' if args.compiler == 'cl' else 'input')
sources = ['tests/unit/input_010_tests.cpp', 'src/raw_startup.cpp', 'src/logger.cpp', 'src/logger_windows.cpp',
           'src/device_manager.cpp', 'src/raw_buffer.cpp', 'src/cursor_fix.cpp',
           'src/dpi_awareness.cpp', 'src/sensitivity_fix.cpp', 'tests/support/windows_sync.cpp']
if args.compiler == 'cl':
    if args.sanitize: parser.error('sanitizers require g++')
    cmd = ['cl', '/nologo', '/std:c++17', '/EHsc', '/O2', '/W4', '/WX', '/DMIF_HOST_TESTING=1',
           '/DMIF_INPUT_010_TESTING=1', '/Isrc', '/Itests/support/parked_writer', '/Itests/support', *sources,
           '/Fe:' + str(exe), '/Fo:' + str(out) + '\\']
else:
    cmd = ['g++', '-std=c++17', '-O2', '-Wall', '-Wextra', '-Wpedantic', '-Werror', '-pthread',
           '-DMIF_HOST_TESTING=1', '-DMIF_INPUT_010_TESTING=1', '-Isrc', '-Itests/support/parked_writer', '-Itests/support', *sources, '-o', str(exe)]
    if args.sanitize: cmd += ['-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-g']
results = []
for command in [cmd, *[[str(exe), name] for name in ['cursor_disabled', 'window_queries', 'telemetry_release']]]:
    result = subprocess.run(command, cwd=root, text=True, capture_output=True, timeout=120)
    print(result.stdout + result.stderr, end='', flush=True)
    results.append({'command': command, 'exit_code': result.returncode, 'output': result.stdout + result.stderr})
    if result.returncode and command is cmd: break
(out / 'results.json').write_text(json.dumps({'scope': __doc__, 'results': results}, indent=2) + '\n')
sys.exit(int(any(r['exit_code'] for r in results)))
