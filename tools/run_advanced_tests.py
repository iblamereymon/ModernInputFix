#!/usr/bin/env python3
import pathlib,subprocess,sys,json
r=pathlib.Path(__file__).resolve().parents[1];o=r/'build/advanced-tests';o.mkdir(parents=True,exist_ok=True)
common=['src/raw_startup.cpp','src/logger.cpp','tests/support/windows_sync.cpp','src/device_manager.cpp','src/raw_buffer.cpp','src/cursor_fix.cpp','src/dpi_awareness.cpp','src/sensitivity_fix.cpp']
b=subprocess.run(['g++','-DMIF_HOST_TESTING=1','-std=c++17','-O2','-Wall','-Wextra','-Wpedantic','-Werror','-pthread','-Isrc','-Itests/support/parked_writer','-Itests/support','tests/unit/advanced_input_tests.cpp','src/logger_windows.cpp',*common,'-o',str(o/'advanced')],cwd=r,capture_output=True,text=True);print(b.stdout+b.stderr,end='');b.check_returncode()
subprocess.run(['g++','-DMIF_HOST_TESTING=1','-std=c++17','-O2','-Wall','-Wextra','-Wpedantic','-Werror','-pthread','-Isrc','-Itests/support','tests/unit/camera_probe_tests.cpp','src/config.cpp','src/logger.cpp','tests/support/windows_sync.cpp','-o',str(o/'camera-probe')],cwd=r,check=True)
subprocess.run([str(o/'camera-probe')],cwd=r,check=True)
subprocess.run(['g++','-std=c++17','-O2','-Wall','-Wextra','-Wpedantic','-Werror','-pthread','-Isrc','-Itests/support','tests/unit/clock_timing_tests.cpp','src/clock.cpp','-o',str(o/'clock-timing')],cwd=r,check=True)
subprocess.run([str(o/'clock-timing')],cwd=r,check=True)
results=[]
for case in (sys.argv[1:] or ['read_fault','histogram','age','sensitivity_refresh','full_burst','batch_then_error','thread_control']):
 t=subprocess.run([str(o/'advanced'),case],capture_output=True,text=True,timeout=30);print(case,t.stdout+t.stderr,end='');results.append({'case':case,'exit_code':t.returncode,'output':t.stdout+t.stderr})
(o/'results.json').write_text(json.dumps(results,indent=2)+'\n');sys.exit(int(any(t['exit_code'] for t in results)))

