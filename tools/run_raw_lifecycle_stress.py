#!/usr/bin/env python3
"""Replay a seeded trace of raw mouse, focus, device and lease events against an independent oracle. Host doubles, not Windows or gameplay."""
import argparse
import pathlib
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--seed', type=int, action='append', help='repeat for multiple traces; nonzero uint32')
parser.add_argument('--steps', type=int, default=100000, help='events per seed (default: 100000)')
parser.add_argument('--compiler', choices=['g++', 'cl'], default='g++')
parser.add_argument('--sanitize', action='store_true', help='g++ ASan and UBSan')
args = parser.parse_args()
seeds = args.seed or [1, 2, 3, 12345, 345678, 4294967295]
if not 1 <= args.steps <= 10000000 or any(not 1 <= s <= 0xffffffff for s in seeds):
    parser.error('steps must be 1..10000000; seeds must be nonzero uint32')
if args.compiler == 'cl' and args.sanitize:
    parser.error('--sanitize requires g++')

root = pathlib.Path(__file__).resolve().parents[1]
out = root / 'build' / 'raw-lifecycle-stress' / ('sanitized' if args.sanitize else args.compiler)
out.mkdir(parents=True, exist_ok=True)
sources = ['tests/unit/raw_lifecycle_stress.cpp', 'src/raw_startup.cpp', 'src/logger.cpp',
           'src/device_manager.cpp', 'src/raw_buffer.cpp', 'src/cursor_fix.cpp',
           'src/dpi_awareness.cpp', 'src/sensitivity_fix.cpp', 'tests/support/windows_sync.cpp']
if args.compiler == 'cl':
    exe = out / 'stress.exe'
    cmd = ['cl', '/nologo', '/std:c++17', '/EHsc', '/O2', '/W4', '/WX', '/DMIF_HOST_TESTING=1',
           '/Isrc', '/Itests/support', *sources, '/Fe:' + str(exe), '/Fo:' + str(out) + '\\']
else:
    exe = out / 'stress'
    cmd = ['g++', '-std=c++17', '-O2', '-Wall', '-Wextra', '-Wpedantic', '-Werror', '-pthread',
           '-DMIF_HOST_TESTING=1', '-Isrc', '-Itests/support', *sources, '-o', str(exe)]
    if args.sanitize:
        cmd += ['-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-no-pie', '-g']
subprocess.run(cmd, cwd=root, check=True)
for seed in seeds:
    subprocess.run([str(exe), str(seed), str(args.steps)], cwd=root, check=True)
