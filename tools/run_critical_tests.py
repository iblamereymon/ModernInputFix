#!/usr/bin/env python3
"""Targeted production-source regressions on explicit API doubles; not SA-MP qualification."""
import json,pathlib,subprocess,sys
r=pathlib.Path(__file__).resolve().parents[1];o=r/'build/critical-tests';o.mkdir(parents=True,exist_ok=True)
cmd=['g++','-DMIF_HOST_TESTING=1','-std=c++17','-Wall','-Wextra','-Werror','-pthread','-Isrc','-Itests/support','tests/unit/critical_hotfix_tests.cpp','src/raw_startup.cpp','src/logger.cpp','tests/support/windows_sync.cpp','src/device_manager.cpp','src/raw_buffer.cpp','src/cursor_fix.cpp','src/dpi_awareness.cpp','src/sensitivity_fix.cpp','-o',str(o/'critical')]
b=subprocess.run(cmd,cwd=r,text=True,capture_output=True);print(b.stdout+b.stderr,end='')
if b.returncode:sys.exit(b.returncode)
results=[]
for case in (sys.argv[1:] or ['duplicate_arrival','absolute_arrival','registration_idempotent','foreign_owner','native_yield','native_failure','secondary_yield','overlay_once','nvidia_owner','sensitivity_null','sensitivity_unacquired','sensitivity_focus','sensitivity_buffered','sensitivity_valid']):
 p=subprocess.run([str(o/'critical'),case],cwd=r,text=True,capture_output=True,timeout=20);print(p.stdout+p.stderr,end='',flush=True);results.append({'case':case,'exit_code':p.returncode,'output':p.stdout+p.stderr})
(o/'results.json').write_text(json.dumps(results,indent=2)+'\n')
sys.exit(int(any(x['exit_code'] for x in results)))
