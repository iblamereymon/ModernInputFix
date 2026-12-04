#!/usr/bin/env python3
"""Native Windows x86 production camera install/update/restore with private executable fixtures; not GTA execution."""
import argparse
import json
import os
import pathlib
import subprocess
import sys

CASES = ('unchanged', 'operand', 'opcode', 'flow', 'coefficient', 'target_range', 'read_failure',
         'geometry_update', 'geometry_suspend', 'handover_busy', 'handover_unreadable')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--configuration', choices=('Debug', 'Release'), default='Release')
    parser.add_argument('--build-dir', type=pathlib.Path)
    parser.add_argument('--case', choices=CASES, help='Run one case (default: all cases)')
    parser.add_argument('--source-root', type=pathlib.Path,
                        help='Optional fixed source tree for a lifecycle regression RED run')
    args = parser.parse_args()
    root = pathlib.Path(__file__).resolve().parents[1]
    source = (args.source_root or root).resolve()
    cases = [args.case] if args.case else list(CASES)
    out = (args.build_dir or root / 'build/010' / ('native-camera-' + args.configuration)).resolve()
    out.mkdir(parents=True, exist_ok=True)
    results = []
    if os.name != 'nt':
        message = 'NOT RUN: native Windows/MSVC x86 required; this runner never uses API doubles'
        print(message)
        (out / 'results.json').write_text(json.dumps({'scope': __doc__, 'status': 'NOT RUN',
            'reason': message, 'configuration': args.configuration, 'source_root': str(source),
            'selected_cases': cases}, indent=2) + '\n', encoding='utf-8')
        return 2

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

    executable = out / 'camera-lifecycle-smoke.exe'
    runtime = '/MTd' if args.configuration == 'Debug' else '/MT'
    hde = out / 'camera-hde32.obj'
    hde_command = ['cl', '/nologo', '/c', '/W3', runtime,
                   '/Od' if args.configuration == 'Debug' else '/O2',
                   str(source / 'vendor/minhook/src/hde/hde32.c'), '/Fo:' + str(hde)]
    # Deliberately no MIF_HOST_TESTING or tests/support include path. A high fixed
    # executable base avoids the image occupying documented fixture addresses.
    # The lab reserves exact fixture mappings in its suspended child before CRT
    # startup; ordinary heap placement remains explicitly diagnosed in the parent.
    command = ['cl', '/nologo', '/std:c++17', '/EHsc', '/W4', '/WX', runtime,
               '/Od' if args.configuration == 'Debug' else '/O2', '/D_WIN32_WINNT=0x0601',
               '/I' + str(source / 'src'),
               str(root / 'tests/integration/windows_camera_lifecycle_smoke.cpp'),
               str(source / 'src/sensitivity_fix.cpp'), str(source / 'src/thread_freeze.cpp'),
               str(source / 'src/logger.cpp'), str(hde),
               '/Fe:' + str(executable), '/link', '/MACHINE:X86', '/BASE:0x10000000', '/DYNAMICBASE:NO']
    if run(hde_command) == 0 and run(command) == 0:
        for case in cases:
            # Each parent bootstraps a fresh child: production cells/activation
            # have process lifetime, and fixture mappings precede child CRT startup.
            if run([executable, case]):
                break
    status = 'FAIL' if any(item['exit_code'] for item in results) else 'PASS'
    (out / 'results.json').write_text(json.dumps({'scope': __doc__, 'status': status,
        'configuration': args.configuration, 'source_root': str(source),
        'selected_cases': cases, 'results': results}, indent=2) + '\n', encoding='utf-8')
    return int(status != 'PASS')


if __name__ == '__main__':
    sys.exit(main())
