#!/usr/bin/env python3
"""Production camera contracts and variable-frame input integration; host/API doubles, not native GTA."""
import argparse,json,pathlib,subprocess,sys,os
p=argparse.ArgumentParser();p.add_argument('--sanitize',action='store_true');a=p.parse_args()
r=pathlib.Path(__file__).resolve().parents[1];out=r/('build/tests080-asan' if a.sanitize else 'build/tests080');out.mkdir(parents=True,exist_ok=True)
results=[]
def run(cmd):
 t=subprocess.run(cmd,cwd=r,capture_output=True,text=True,timeout=120)
 print(t.stdout+t.stderr,end='',flush=True);results.append({'command':list(map(str,cmd)),'exit_code':t.returncode,'output':t.stdout+t.stderr})
 if t.returncode:
  (out/'results.json').write_text(json.dumps({'scope':__doc__,'results':results},indent=2)+'\n');sys.exit(t.returncode)
run(['as','--32','tests/fixtures/camera_mouse_blocks.S','-o',str(out/'camera-blocks.o')])
run(['objcopy','-O','binary','-j','.rodata',str(out/'camera-blocks.o'),str(out/'camera-blocks.bin')])
common=['src/raw_startup.cpp','src/logger.cpp','tests/support/windows_sync.cpp','src/device_manager.cpp','src/raw_buffer.cpp','src/cursor_fix.cpp','src/dpi_awareness.cpp','src/sensitivity_fix.cpp']
programs={
 'gains':(['tests/unit/camera_080_tests.cpp','src/sensitivity_fix.cpp','src/logger.cpp'],[]),
 'flow':(['tests/unit/camera_flow_tests.cpp','vendor/minhook/src/hde/hde32.c'],[str(out/'camera-blocks.bin')]),
 'variable':(['tests/unit/variable_camera_input_tests.cpp',*common],[]),
}
programs['input']=(['tests/unit/advanced_input_tests.cpp','src/logger_windows.cpp',*common],['clock_budget'])
for name,(sources,args) in programs.items():
 exe=out/name;cmd=['g++','-DMIF_HOST_TESTING=1','-std=c++17','-O2','-Wall','-Wextra','-Wpedantic','-Werror','-pthread','-Isrc','-Itests/support/parked_writer','-Itests/support',*sources,'-o',str(exe)]
 if name=='flow':cmd+=['-D_M_IX86=1']
 if a.sanitize:cmd+=['-fsanitize=address,undefined','-fno-omit-frame-pointer','-g']
 if a.sanitize and name=='flow':cmd+=['-fno-sanitize=alignment']
 run(cmd);run([str(exe),*args])
 if name=='input':run([str(exe),'malformed_loss'])
(out/'results.json').write_text(json.dumps({'scope':__doc__,'sanitize':a.sanitize,'results':results},indent=2)+'\n')
