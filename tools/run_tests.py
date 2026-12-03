#!/usr/bin/env python3
"""Build current raw source; all listed regression cases must pass."""
import argparse
import json
import pathlib
import subprocess
import sys
p=argparse.ArgumentParser()
p.add_argument('--compiler',default='g++',choices=['g++','cl'])
p.add_argument('--require-fixed',action='store_true',help='Compatibility flag: all regressions are now always strict')
p.add_argument('--sanitize',action='store_true',help='GCC AddressSanitizer and UndefinedBehaviorSanitizer')
a=p.parse_args()
root=pathlib.Path(__file__).resolve().parents[1]
out=root/('build/tests-sanitized' if a.sanitize else 'build/tests');out.mkdir(parents=True,exist_ok=True)
exe=out/('raw_tests.exe' if a.compiler=='cl' else 'raw_tests')
src=root/'tests/unit/raw_input_characterization.cpp'
if a.compiler=='cl':
 if a.sanitize:p.error('sanitizers in this runner use GCC')
 cmd=['cl','/nologo','/DMIF_HOST_TESTING=1','/std:c++17','/EHsc','/W4','/WX','/I'+str(root/'tests/support'),str(src),'/Fe:'+str(exe),'/Fo:'+str(out)+'\\']
else:
 cmd=['g++','-DMIF_HOST_TESTING=1','-std=c++17','-Wall','-Wextra','-Werror','-I'+str(root/'tests/support'),str(src),'-o',str(exe)]
cmd += [str(root/'src/raw_startup.cpp'),str(root/'src/logger.cpp'),str(root/'src/device_manager.cpp'),str(root/'src/raw_buffer.cpp'),str(root/'src/cursor_fix.cpp'),str(root/'src/dpi_awareness.cpp'),str(root/'src/sensitivity_fix.cpp'),str(root/'tests/support/windows_sync.cpp')]
if a.compiler!='cl':
 cmd += ['-pthread']
 if a.sanitize:cmd += ['-fsanitize=address,undefined','-fno-omit-frame-pointer','-g']
r=subprocess.run(cmd,cwd=root,text=True,capture_output=True)
print(r.stdout+r.stderr,end='')
if r.returncode:sys.exit(r.returncode)
regressions=['axis_snapshot','reset_buttons','slot_generation','overflow','notification_isolation','focus_release','reset_latch','overflow_conservation','inactive_take','wm_cleanup','short_mouse','bad_packet_size','valid_mouse','bounded_burst','qpc_focus_fallback','background_flush','absolute_focus_epoch','finite_backlog_boundary','wheel_backlog']
results=[];unexpected=False
for case in ['characterization','stress','startup_retry','class_failure','window_failure','registration_failure','timer_failure','timer_failure_new_owner','cleanup_failure','read_error_diagnostic',*regressions]:
 r=subprocess.run([str(exe),case],text=True,capture_output=True)
 log=r.stdout+r.stderr
 status='PASS' if r.returncode==0 else 'FAIL'
 print(f'{status}: {case}\n{log}',end='')
 results.append({'case':case,'status':status,'exit_code':r.returncode,'output':log})
 unexpected|=status=='FAIL'
(out/'results.json').write_text(json.dumps({'kind':'synthetic source harness; no Windows ABI or runtime validation','results':results},indent=2)+'\n')
print(f'{len(results)} raw source cases; every acceptance regression is required to pass.')
sys.exit(1 if unexpected else 0)
