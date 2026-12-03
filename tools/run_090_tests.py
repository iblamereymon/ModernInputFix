#!/usr/bin/env python3
"""Production sensitivity calculations and deterministic camera formula fixtures; no game execution."""
import argparse
import json
import pathlib
import subprocess
import sys


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', choices=('g++', 'cl'), default='g++')
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--case', choices=('transaction', 'final_range', 'tiny', 'invalid', 'matrix', 'sequence'))
    parser.add_argument('--build-dir', type=pathlib.Path)
    args = parser.parse_args()
    if args.compiler == 'cl' and args.sanitize:
        parser.error('--sanitize requires g++ (address/undefined sanitizers)')
    root = pathlib.Path(__file__).resolve().parents[1]
    out = args.build_dir or root / 'build' / '090' / ('camera-asan' if args.sanitize else 'camera')
    out = out.resolve()
    out.mkdir(parents=True, exist_ok=True)
    exe = out / ('camera_090.exe' if args.compiler == 'cl' else 'camera_090')
    sources = [root / name for name in ('tests/unit/camera_090_tests.cpp', 'src/sensitivity_fix.cpp', 'src/logger.cpp')]
    if args.compiler == 'cl':
        command = ['cl', '/nologo', '/std:c++17', '/EHsc', '/O2', '/W4', '/WX',
                   '/DMIF_HOST_TESTING=1', '/I' + str(root / 'src'), '/I' + str(root / 'tests/support'),
                   *map(str, sources), '/Fe:' + str(exe)]
    else:
        command = ['g++', '-DMIF_HOST_TESTING=1', '-std=c++17', '-O2', '-Wall', '-Wextra',
                   '-Wpedantic', '-Werror', '-pthread', '-I' + str(root / 'src'),
                   '-I' + str(root / 'tests/support'), *map(str, sources), '-o', str(exe)]
        if args.sanitize:
            command += ['-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-g']
    results = []

    def run(cmd):
        print('COMMAND:', ' '.join(map(str, cmd)), flush=True)
        try:
            result = subprocess.run(cmd, cwd=out, capture_output=True, text=True, timeout=120)
            output, code = result.stdout + result.stderr, result.returncode
        except (OSError, subprocess.TimeoutExpired) as error:
            output, code = str(error) + '\n', 1
        print(output, end='', flush=True)
        results.append({'command': list(map(str, cmd)), 'exit_code': code, 'output': output})
        return code

    if run(command) == 0:
        for case in ([args.case] if args.case else ['transaction', 'final_range', 'tiny', 'invalid', 'matrix', 'sequence']):
            run([str(exe), case])
    (out / 'results.json').write_text(json.dumps({'scope': __doc__, 'compiler': args.compiler,
        'sanitize': args.sanitize, 'results': results}, indent=2) + '\n', encoding='utf-8')
    return int(any(result['exit_code'] for result in results))


if __name__ == '__main__':
    sys.exit(main())
