#!/usr/bin/env python3
"""Stress actual accumulation/buffered capture with doubles; no physical polling qualification."""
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
out = root / 'build' / ('streams090-asan' if args.sanitize else 'streams090')
out.mkdir(parents=True, exist_ok=True)
exe = out / ('streams.exe' if args.compiler == 'cl' else 'streams')
sources = ['tests/unit/streams_090_tests.cpp', 'src/raw_startup.cpp', 'src/logger.cpp',
           'src/device_manager.cpp', 'src/raw_buffer.cpp', 'src/cursor_fix.cpp',
           'src/dpi_awareness.cpp', 'src/sensitivity_fix.cpp', 'tests/support/windows_sync.cpp']
if args.compiler == 'cl':
    if args.sanitize:
        parser.error('sanitizers require g++ in this runner')
    command = ['cl', '/nologo', '/std:c++17', '/EHsc', '/W4', '/WX', '/DMIF_HOST_TESTING=1',
               '/Isrc', '/Itests/support', *sources, '/Fe:' + str(exe), '/Fo:' + str(out) + '\\']
else:
    command = ['g++', '-std=c++17', '-O2', '-Wall', '-Wextra', '-Wpedantic', '-Werror',
               '-DMIF_HOST_TESTING=1', '-pthread', '-Isrc', '-Itests/support', *sources, '-o', str(exe)]
    if args.sanitize:
        command += ['-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-g']
results = []
for cmd in [command, [str(exe)]]:
    result = subprocess.run(cmd, cwd=root, text=True, capture_output=True, timeout=180)
    print(result.stdout + result.stderr, end='', flush=True)
    results.append({'command': cmd, 'exit_code': result.returncode, 'output': result.stdout + result.stderr})
    (out / 'results.json').write_text(json.dumps({'scope': __doc__, 'results': results}, indent=2) + '\n')
    if result.returncode:
        sys.exit(result.returncode)
