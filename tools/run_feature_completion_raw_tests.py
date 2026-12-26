#!/usr/bin/env python3
"""Capture lease, physical continuity and input-copy admission with Win32 doubles."""
import argparse
import json
import pathlib
import subprocess
import sys

CASES = [
    'startup_preserves_foreign', 'startup_preserves_null_target',
    'idle_preserves_owner', 'foreign_takeover', 'foreign_notify_takeover', 'query_failure',
    'apply_failure', 'active_query_failure', 'large_table', 'growing_table',
    'page_registration', 'overlay_pause', 'idle_removal_failure',
    'active_registration_absent', 'gap_release', 'gap_unplug', 'gap_absolute_reuse',
    'late_background_poll_only', 'late_background_hook_delayed', 'late_background_observed',
    'late_background_newer_press', 'late_background_other_held', 'late_background_ordered_press',
    'late_background_optout', 'sink_message_data', 'sink_header_data', 'sink_buffer_x86', 'sink_buffer_wow64',
    'quit_peek_input', 'quit_peek_device_change', 'quit_peek_timer',
    'focus_copy_data', 'focus_copy_buffer', 'pre_data_stamp', 'pre_buffer_stamp', 'mid_buffer_reset',
    'buffer_retry_stamp', 'global_copy_gap', 'foreign_during_prepare', 'notify_query_roundtrip', 'foreign_after_unconfirmed_write',
]

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--compiler', choices=['g++', 'cl'], default='g++')
parser.add_argument('--sanitize', action='store_true')
parser.add_argument('--case', action='append', choices=CASES)
parser.add_argument('--output', type=pathlib.Path)
args = parser.parse_args()
root = pathlib.Path(__file__).resolve().parents[1]
out = (args.output or root / 'build/feature-completion/raw' /
       ('sanitized' if args.sanitize else 'normal')).resolve()
out.mkdir(parents=True, exist_ok=True)
exe = out / ('capture.exe' if args.compiler == 'cl' else 'capture')
sources = ['tests/unit/feature_completion_raw_tests.cpp', 'src/raw_startup.cpp',
           'src/logger.cpp', 'src/device_manager.cpp', 'src/raw_buffer.cpp',
           'src/cursor_fix.cpp', 'src/dpi_awareness.cpp', 'src/sensitivity_fix.cpp',
           'tests/support/windows_sync.cpp']
if args.compiler == 'cl':
    if args.sanitize:
        parser.error('sanitizers require g++')
    command = ['cl', '/nologo', '/std:c++17', '/EHsc', '/W4', '/WX', '/DMIF_HOST_TESTING=1',
               '/Isrc', '/Itests/support', *sources, '/Fe:' + str(exe), '/Fo:' + str(out) + '\\']
else:
    command = ['g++', '-std=c++17', '-O2', '-Wall', '-Wextra', '-Wpedantic', '-Werror',
               '-pthread', '-DMIF_HOST_TESTING=1', '-Isrc', '-Itests/support', *sources, '-o', str(exe)]
    if args.sanitize:
        command += ['-fsanitize=address,undefined', '-fno-omit-frame-pointer', '-g', '-no-pie']
results = []
for cmd in [command, *[[str(exe), case] for case in (args.case or CASES)]]:
    run = subprocess.run(cmd, cwd=root, text=True, capture_output=True, timeout=120)
    result = {'command': cmd, 'exit_code': run.returncode, 'output': run.stdout + run.stderr}
    print(result['output'], end='', flush=True)
    results.append(result)
    if run.returncode and cmd is command:
        break
(out / 'results.json').write_text(json.dumps({'scope': __doc__, 'results': results}, indent=2) + '\n')
sys.exit(int(any(result['exit_code'] for result in results)))
