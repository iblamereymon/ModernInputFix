#!/usr/bin/env python3
"""P1 source, fault and host concurrency tests; Windows boundaries are explicit doubles."""
import argparse,json,pathlib,subprocess,sys
p=argparse.ArgumentParser();p.add_argument('--compiler',choices=['g++','cl'],default='g++');p.add_argument('--sanitize',action='store_true');a=p.parse_args()
root=pathlib.Path(__file__).resolve().parents[1];base=root/'build/p1-tests';base.mkdir(parents=True,exist_ok=True)
common=['tests/support/windows_sync.cpp']
programs={
'config':(['tests/p1/config_tests.cpp','src/config.cpp'],[None]),
'hooks':(['tests/p1/hooks_tests.cpp','src/hooks.cpp','src/thread_freeze.cpp',*common],[None]),
'startup':(['tests/p1/raw_startup_tests.cpp','src/raw_startup.cpp',*common],[None]),
'logger':(['tests/p1/logger_tests.cpp','src/logger.cpp'],[None]),
'logger_sink':(['tests/p1/logger_sink_tests.cpp','src/logger.cpp','src/logger_windows.cpp','src/sensitivity_fix.cpp',*common],['disabled','unwritable','thread_failure','version_export','missing_version_export']),
'runtime':(['tests/p1/runtime_tests.cpp','src/config.cpp','src/runtime.cpp',*common],[None]),
'bootstrap':(['tests/p1/bootstrap_tests.cpp','tests/p1/proxy_boundary_stub.cpp','src/hooks.cpp','src/thread_freeze.cpp','src/config.cpp','src/runtime.cpp','src/logger.cpp','src/dpi_awareness.cpp','src/sensitivity_fix.cpp',*common],['pin_failure','bootstrap_thread_failure','disabled','load_failure','export_failure','enable_failure','freeze_timeout','late_creation_failure','raw_failure_preserves_real_device','raw_failure_camera','shared_target_ansi_first','shared_target_wide_first','same_factory_identity','shared_target_other_receiver','unverified_factory_image','retained_factory_image','aggregated_native_mouse'])}
results=[]
for name,(sources,cases) in programs.items():
 out=base/name;out.mkdir(exist_ok=True);exe=out/(name+'.exe' if a.compiler=='cl' else name)
 if a.compiler=='cl':cmd=['cl','/nologo','/DMIF_HOST_TESTING=1','/std:c++17','/EHsc','/W4','/WX','/Isrc','/Itests/support','/Ivendor/minhook/include',*sources,'/Fe:'+str(exe),'/Fo:'+str(out)+'\\']
 else:
  cmd=['g++','-DMIF_HOST_TESTING=1','-std=c++17','-Wall','-Wextra','-Werror','-pthread','-Isrc','-Itests/support','-Ivendor/minhook/include',*sources,'-o',str(exe)]
  if a.sanitize:cmd+=['-fsanitize=address,undefined','-fno-omit-frame-pointer','-g']
 r=subprocess.run(cmd,cwd=root,text=True,capture_output=True);print(r.stdout+r.stderr,end='')
 if r.returncode:sys.exit(r.returncode)
 for case in cases:
  r=subprocess.run([str(exe)]+([case] if case else []),cwd=root,text=True,capture_output=True,timeout=20);log=r.stdout+r.stderr;print(f'{name}/{case}: exit {r.returncode}');print(log,end='')
  results.append({'program':name,'case':case,'exit_code':r.returncode,'output':log})
  if r.returncode:
   (base/'results.json').write_text(json.dumps({'status':'FAIL','results':results},indent=2)+'\n');sys.exit(r.returncode)
(base/'results.json').write_text(json.dumps({'status':'PASS','scope':'current source with Windows/CRT/COM doubles and host threads, not native validation','sanitizers':a.sanitize,'results':results},indent=2)+'\n')
print(f'PASS: {len(results)} P1 scenario invocations; native Windows/ASI/game gates pending')
