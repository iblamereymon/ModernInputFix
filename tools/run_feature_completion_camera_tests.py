#!/usr/bin/env python3
"""Run the production camera Windows path with simulated Win32 memory and scheduling boundaries."""
import argparse
import json
import pathlib
import subprocess
import sys


CASES = (
    'flush_rollback', 'single_word_flush', 'partial_install', 'partial_retirement',
    'protection', 'rollback_geometry', 'detoured_entry', 'geometry_update', 'geometry_suspend', 'geometry_vertical_first',
    'handover', 'local_retirement_retry', 'local_then_native', 'lost_references', 'local_admission_failure', 'native_during_cooldown',
    'timer_failure', 'detour_before_install', 'detour_before_update', 'raw_disabled', 'local_partial_retirement',
) + tuple(f'mixed_retirement_{mask}' for mask in range(1, 32))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', choices=('g++', 'cl'), default='g++')
    parser.add_argument('--sanitize', action='store_true')
    parser.add_argument('--build-dir', type=pathlib.Path)
    args = parser.parse_args()
    if args.sanitize and args.compiler == 'cl':
        parser.error('--sanitize requires g++')
    root = pathlib.Path(__file__).resolve().parents[1]
    out = (args.build_dir or root / 'build/feature-completion/camera').resolve()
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

    sources = [root / 'tests/unit/feature_completion_camera_tests.cpp',
               root / 'src/sensitivity_fix.cpp', root / 'src/logger.cpp']
    include = root / 'tests/support/camera_completion'
    hde = root / 'vendor/minhook/src/hde/hde32.c'
    if args.compiler == 'cl':
        executable = out / 'feature-completion-camera.exe'
        obj = out / 'camera-hde32.obj'
        compile_hde = ['cl', '/nologo', '/c', '/W3', '/O2', hde, '/Fo:' + str(obj)]
        compile_suite = ['cl', '/nologo', '/std:c++17', '/EHsc', '/W4', '/WX', '/O2',
                         '/I' + str(include), '/I' + str(root / 'src'),
                         *sources, obj, '/Fe:' + str(executable)]
    else:
        executable = out / 'feature-completion-camera'
        obj = out / 'camera-hde32.o'
        compile_hde = ['g++', '-c', '-O2', '-D_M_IX86=1', '-I' + str(root / 'tests/support'),
                       hde, '-o', obj]
        compile_suite = ['g++', '-std=c++17', '-D_WIN32=1', '-O2', '-Wall', '-Wextra', '-Wpedantic',
                         '-Werror', '-pthread', '-I' + str(include), '-I' + str(root / 'src'),
                         *sources, obj, '-o', executable]
        if args.sanitize:
            flags = ['-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-g']
            compile_hde += flags + ['-fno-sanitize=alignment']
            compile_suite += flags + ['-no-pie']
    if run(compile_hde) == 0 and run(compile_suite) == 0:
        for case in CASES:
            run([executable, case])
    (out / 'results.json').write_text(json.dumps({'scope': __doc__, 'compiler': args.compiler,
        'sanitize': args.sanitize, 'results': results}, indent=2) + '\n', encoding='utf-8')
    return int(any(item['exit_code'] for item in results))


if __name__ == '__main__':
    sys.exit(main())
