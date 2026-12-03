#!/usr/bin/env python3
"""Actual raw/proxy code with host threads and Windows boundary doubles; not Windows ABI validation."""
import argparse,json,pathlib,subprocess,sys
parser=argparse.ArgumentParser()
parser.add_argument('--compiler',choices=['g++','cl'],default='g++')
parser.add_argument('--sanitize',choices=['address','thread'])
args=parser.parse_args()
root=pathlib.Path(__file__).resolve().parents[1]
out=root/('build/integrity-tests'+('-'+args.sanitize if args.sanitize else ''));out.mkdir(parents=True,exist_ok=True)
results=[]
for name in ['raw_input_notification','raw_input_concurrency','mouse_notification']:
 folder=out/name;folder.mkdir(exist_ok=True)
 exe=folder/(name+'.exe' if args.compiler=='cl' else name)
 sources=[f'tests/unit/{name}_tests.cpp','src/raw_startup.cpp','src/logger.cpp','tests/support/windows_sync.cpp','src/device_manager.cpp','src/raw_buffer.cpp','src/cursor_fix.cpp','src/dpi_awareness.cpp','src/sensitivity_fix.cpp']
 if args.compiler=='cl':
  if args.sanitize:parser.error('sanitizers in this runner use GCC')
  command=['cl','/nologo','/DMIF_HOST_TESTING=1','/std:c++17','/EHsc','/W4','/WX','/Itests/support',*sources,'/Fe:'+str(exe),'/Fo:'+str(folder)+'\\']
 else:
  command=['g++','-DMIF_HOST_TESTING=1','-std=c++17','-Wall','-Wextra','-Werror','-pthread','-Itests/support',*sources,'-o',str(exe)]
  if args.sanitize:command+=['-fsanitize='+('address,undefined' if args.sanitize=='address' else 'thread'),'-fno-omit-frame-pointer','-g']
 build=subprocess.run(command,cwd=root,text=True,capture_output=True)
 print(build.stdout+build.stderr,end='')
 if build.returncode:sys.exit(build.returncode)
 run=subprocess.run([str(exe)],cwd=root,text=True,capture_output=True,timeout=60)
 print(run.stdout+run.stderr,end='')
 results.append({'name':name,'exit_code':run.returncode,'output':run.stdout+run.stderr})
 if run.returncode:break
(out/('results'+('-'+args.sanitize if args.sanitize else '')+'.json')).write_text(json.dumps({'scope':__doc__,'results':results},indent=2)+'\n')
sys.exit(0 if len(results)==3 and all(r['exit_code']==0 for r in results) else 1)
