#!/usr/bin/env python3
"""0.7 host behavioral tests. API doubles and camera formula fixtures, not GTA execution."""
import argparse,json,pathlib,subprocess,sys
p=argparse.ArgumentParser();p.add_argument('--sanitize',action='store_true');a=p.parse_args()
r=pathlib.Path(__file__).resolve().parents[1];out=r/('build/tests070'+('-asan' if a.sanitize else ''));out.mkdir(parents=True,exist_ok=True)
common=['src/raw_startup.cpp','src/logger.cpp','tests/support/windows_sync.cpp','src/device_manager.cpp','src/raw_buffer.cpp','src/cursor_fix.cpp','src/dpi_awareness.cpp','src/sensitivity_fix.cpp']
programs={
 'camera_engine':(['tests/unit/camera_engine_tests.cpp','src/sensitivity_fix.cpp','src/logger.cpp'],[None]),
 'latency_tail':(['tests/unit/latency_tail_tests.cpp'],[None]),
 'buffer_policy':(['tests/unit/buffer_policy_tests.cpp'],[None]),
 'camera_operands':(['tests/unit/camera_operand_plan_tests.cpp','vendor/minhook/src/hde/hde32.c'],[None]),
 'queue_filter':(['tests/unit/queue_filter_tests.cpp'],[None]),
 'integrated_camera':(['tests/unit/integrated_camera_input_tests.cpp','src/config.cpp',*common],[None]),
 'input070':(['tests/unit/advanced_input_tests.cpp','src/logger_windows.cpp',*common],['growth','adaptive','notification_fast_path','device_cache'])}
results=[]
for name,(sources,cases) in programs.items():
 exe=out/name
 cmd=['g++','-DMIF_HOST_TESTING=1','-std=c++17','-O2','-Wall','-Wextra','-Wpedantic','-Werror','-pthread','-Isrc','-Itests/support/parked_writer','-Itests/support',*sources,'-o',str(exe)]
 if name=='camera_operands':cmd+=['-D_M_IX86=1']
 if a.sanitize:cmd+=['-fsanitize=address,undefined','-fno-omit-frame-pointer','-g']
 if a.sanitize and name=='camera_operands':cmd+=['-fno-sanitize=alignment']
 # HDE32 is an existing x86 decoder using permitted x86 unaligned loads. The
 # alignment sanitizer is excluded; bounds/overflow/other UB checks stay enabled.
 b=subprocess.run(cmd,cwd=r,capture_output=True,text=True);print(b.stdout+b.stderr,end='',flush=True);b.check_returncode()
 for case in cases:
  t=subprocess.run([str(exe),*([case] if case else [])],cwd=r,capture_output=True,text=True,timeout=60)
  print(name,case,t.stdout+t.stderr,end='',flush=True);results.append({'program':name,'case':case,'exit_code':t.returncode,'output':t.stdout+t.stderr})
(out/'results.json').write_text(json.dumps({'scope':__doc__,'sanitize':a.sanitize,'alignment_sanitizer':False if a.sanitize else None,'results':results},indent=2)+'\n')
sys.exit(int(any(x['exit_code'] for x in results)))
