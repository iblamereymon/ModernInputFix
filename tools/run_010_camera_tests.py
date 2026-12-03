#!/usr/bin/env python3
"""Portable production camera lifecycle core + numerical/transaction regressions; synthetic memory, not Windows/GTA."""
import argparse
import json
import pathlib
import subprocess
import sys


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', choices=('g++', 'cl'), default='g++')
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--build-dir', type=pathlib.Path)
    args = parser.parse_args()
    if args.compiler == 'cl' and args.sanitize:
        parser.error('--sanitize requires g++')
    root = pathlib.Path(__file__).resolve().parents[1]
    out = (args.build_dir or root / 'build/010' / ('camera-asan' if args.sanitize else 'camera')).resolve()
    out.mkdir(parents=True, exist_ok=True)
    results = []

    def run(command):
        print('COMMAND:', ' '.join(map(str, command)), flush=True)
        try:
            process = subprocess.run(list(map(str, command)), cwd=out, capture_output=True,
                                     text=True, timeout=120)
            output, code = process.stdout + process.stderr, process.returncode
        except (OSError, subprocess.TimeoutExpired) as error:
            output, code = str(error) + '\n', 1
        print(output, end='', flush=True)
        results.append({'command': list(map(str, command)), 'exit_code': code, 'output': output})
        return code

    programs = {
        'camera_010_lifecycle': ['tests/unit/camera_010_lifecycle_tests.cpp',
                                 'src/sensitivity_fix.cpp', 'src/logger.cpp'],
        'camera_010_transaction': ['tests/unit/camera_010_transaction_tests.cpp'],
        'patch_regression': ['tests/unit/patch_transaction_tests.cpp'],
        'camera_090_regression': ['tests/unit/camera_090_tests.cpp', 'src/sensitivity_fix.cpp', 'src/logger.cpp'],
    }
    hde_object = out / ('camera-hde32.obj' if args.compiler == 'cl' else 'camera-hde32.o')
    if args.compiler == 'cl':
        hde_command = ['cl', '/nologo', '/c', '/W3', '/O2',
                      '/Dhde32_disasm=mif_camera_010_original_hde32_disasm',
                      str(root / 'vendor/minhook/src/hde/hde32.c'),
                      '/Fo:' + str(hde_object)]
    else:
        hde_command = ['g++', '-c', '-O2', '-D_M_IX86=1', '-DMIF_HOST_TESTING=1',
                       '-I' + str(root / 'tests/support'),
                       '-Dhde32_disasm=mif_camera_010_original_hde32_disasm',
                       str(root / 'vendor/minhook/src/hde/hde32.c'), '-o', str(hde_object)]
        if args.sanitize:
            hde_command += ['-fsanitize=address,undefined', '-fno-sanitize=alignment',
                            '-fno-omit-frame-pointer', '-g']
    hde_ok = run(hde_command) == 0
    for name, sources in programs.items():
        executable = out / (name + ('.exe' if args.compiler == 'cl' else ''))
        if name == 'camera_010_lifecycle':
            if not hde_ok:
                continue
        sources = [str(root / source) for source in sources]
        if name == 'camera_010_lifecycle':
            sources.append(str(hde_object))
        if args.compiler == 'cl':
            command = ['cl', '/nologo', '/std:c++17', '/EHsc', '/O2', '/W4', '/WX',
                       '/DMIF_HOST_TESTING=1', '/I' + str(root / 'src'),
                       '/I' + str(root / 'tests/support'), *sources, '/Fe:' + str(executable)]
        else:
            command = ['g++', '-DMIF_HOST_TESTING=1', '-D_M_IX86=1', '-std=c++17',
                       '-O2', '-Wall', '-Wextra', '-Wpedantic', '-Werror', '-pthread',
                       '-I' + str(root / 'src'), '-I' + str(root / 'tests/support'),
                       *sources, '-o', str(executable)]
            if args.sanitize:
                command += ['-fsanitize=address,undefined',
                            '-fno-omit-frame-pointer', '-g']
        if run(command) == 0:
            run([executable])
    (out / 'results.json').write_text(json.dumps({'scope': __doc__, 'compiler': args.compiler,
        'sanitize': args.sanitize, 'results': results}, indent=2) + '\n', encoding='utf-8')
    return int(any(item['exit_code'] for item in results))


if __name__ == '__main__':
    sys.exit(main())
