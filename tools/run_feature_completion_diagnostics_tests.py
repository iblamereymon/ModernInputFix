#!/usr/bin/env python3
"""Exercise the real diagnostics writer and arithmetic with controlled host boundaries."""

import argparse
import json
import pathlib
import subprocess

ROOT = pathlib.Path(__file__).resolve().parents[1]


def run(command):
    result = subprocess.run(command, cwd=ROOT, text=True, capture_output=True, timeout=60)
    print(result.stdout + result.stderr, end='')
    return {'command': [str(value) for value in command], 'exit_code': result.returncode,
            'stdout': result.stdout, 'stderr': result.stderr}


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', choices=['g++', 'cl'], default='g++')
    parser.add_argument('--sanitize', action='store_true')
    args = parser.parse_args()
    if args.sanitize and args.compiler == 'cl':
        parser.error('--sanitize requires g++')

    output = ROOT / 'build/feature-completion/diagnostics' / ('sanitized' if args.sanitize else args.compiler)
    output.mkdir(parents=True, exist_ok=True)
    programs = [
        ('diagnostics', ['tests/unit/feature_completion_diagnostics_tests.cpp',
                         'src/logger.cpp', 'src/logger_windows.cpp', 'src/clock.cpp'],
         ['tests/support/diagnostics_boundary'],
         [f'policy-{flags}' for flags in range(32)] + ['clock', 'histogram', 'open-failure', 'temp-fallback',
          'header-failure', 'bootstrap-drain-failure', 'thread-failure', 'inline-exit', 'write-failure',
          'short-write', 'metadata-short', 'cap-exact', 'cap-insufficient', 'cap-metadata', 'cap-pressure'], []),
        ('numerics', ['tests/unit/feature_completion_numerics_tests.cpp', 'src/sensitivity_fix.cpp',
                      'src/logger.cpp'], [], [None], []),
        ('take', ['tests/unit/feature_completion_take_tests.cpp', 'src/logger.cpp', 'src/logger_windows.cpp',
                  'src/clock.cpp', 'src/raw_startup.cpp', 'src/device_manager.cpp', 'src/raw_buffer.cpp',
                  'src/cursor_fix.cpp', 'src/dpi_awareness.cpp', 'src/sensitivity_fix.cpp',
                  'tests/support/windows_sync.cpp'], ['tests/support/diagnostics_boundary', 'tests/support/parked_writer'],
         ['endpoint-count', 'endpoint-release', 'endpoint-failure', 'reverse', 'partial', 'paused',
          'remainder', 'epochs', 'failed-sink', 'stopped-sink'], ['MIF_INPUT_010_TESTING=1']),
    ]
    records = []
    for name, sources, includes, cases, defines in programs:
        executable = output / (name + ('.exe' if args.compiler == 'cl' else ''))
        directories = ['src', *includes, 'tests/support', 'vendor/minhook/include']
        if args.compiler == 'cl':
            compile_command = ['cl', '/nologo', '/std:c++17', '/EHsc', '/W4', '/WX', '/DMIF_HOST_TESTING=1',
                               *(f'/I{directory}' for directory in directories), *(f'/D{define}' for define in defines), *sources,
                               f'/Fe:{executable}', f'/Fo:{output}\\']
        else:
            compile_command = ['g++', '-DMIF_HOST_TESTING=1', '-std=c++17', '-O2', '-Wall', '-Wextra',
                               '-Wpedantic', '-Werror', '-pthread', *(f'-I{directory}' for directory in directories),
                               *(f'-D{define}' for define in defines),
                               *sources, '-o', str(executable)]
            if args.sanitize:
                compile_command.extend(['-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-fno-pie', '-no-pie', '-g'])
        compilation = run(compile_command)
        records.append({'test': name, 'compile': compilation})
        if compilation['exit_code']:
            continue
        for case in cases:
            records.append({'test': name, 'case': case, 'run': run([executable, *([case] if case else [])])})

    failures = [record for record in records if (record.get('compile') or record['run'])['exit_code']]
    status = 'FAIL' if failures else 'PASS'
    (output / 'results.json').write_text(json.dumps({'status': status, 'scope': __doc__, 'results': records}, indent=2) + '\n')
    print(f'{status}: {sum("run" in record for record in records)} feature completion diagnostics invocations')
    return bool(failures)


if __name__ == '__main__':
    raise SystemExit(main())
