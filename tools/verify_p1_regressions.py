#!/usr/bin/env python3
"""Mutation checks: tests must reject three concrete P1 regressions. Not feature acceptance."""
import pathlib,subprocess,sys,json
root=pathlib.Path(__file__).resolve().parents[1];out=root/'build/p1-mutations';out.mkdir(parents=True,exist_ok=True)
hooks=(root/'src/hooks.cpp').read_text();startup=(root/'src/raw_startup.cpp').read_text()
cases=[
('missing_freeze_gate','hooks.cpp',hooks.replace('if(!lock.owns_lock())','if(false)',1),'tests/p1/hooks_tests.cpp',['src/thread_freeze.cpp'],'no hooks without mutex'),
('reclaim_failed_activation','hooks.cpp',hooks.replace('Record(Event::HookEnableFailed,static_cast<unsigned>(status));','Record(Event::HookEnableFailed,static_cast<unsigned>(status)); MH_RemoveHook(target); slot.trampoline.store(nullptr);',1),'tests/p1/hooks_tests.cpp',['src/thread_freeze.cpp'],'failed activation retains'),
('sticky_start_failure','raw_startup.cpp',startup.replace('state_=InitState::Failed;Record(Event::RawStartFailed','state_=InitState::Starting;Record(Event::RawStartFailed',1),'tests/p1/raw_startup_tests.cpp',[],'A06: failed startup retries')]
results=[]
for name,filename,source,test,extras,marker in cases:
 path=out/(name+'-'+filename);path.write_text(source);exe=out/name
 command=['g++','-DMIF_HOST_TESTING=1','-std=c++17','-Wall','-Wextra','-Werror','-pthread','-Isrc','-Itests/support','-Ivendor/minhook/include',test,str(path),*extras,'tests/support/windows_sync.cpp','-o',str(exe)]
 build=subprocess.run(command,cwd=root,text=True,capture_output=True)
 if build.returncode:print(build.stdout+build.stderr);sys.exit(build.returncode)
 r=subprocess.run([str(exe)],cwd=root,text=True,capture_output=True,timeout=15);log=r.stdout+r.stderr
 if r.returncode!=1 or marker not in log:print(log);sys.exit(1)
 print('DETECTED:',name,log.strip());results.append({'mutation':name,'expected_exit':1,'actual_exit':r.returncode,'output':log})
(out/'results.json').write_text(json.dumps(results,indent=2)+'\n')
print('PASS: all three regressions rejected; actual production source was not modified')
