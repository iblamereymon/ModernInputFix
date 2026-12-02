#!/usr/bin/env python3
import os,pathlib,subprocess,sys
root=pathlib.Path(__file__).resolve().parents[1]
if os.name!='nt':
 print('NOT RUN: native Windows/MSVC required; no boundary doubles used by this command');sys.exit(2)
out=root/'build/native-input';out.mkdir(parents=True,exist_ok=True)
subprocess.run(['cl','/nologo','/c','/W3','/MT','vendor/minhook/src/hde/hde32.c','/Fo:'+str(out/'hde32.obj')],cwd=root,check=True)
subprocess.run(['cl','/nologo','/std:c++17','/EHsc','/W4','/WX','/MT','/D_WIN32_WINNT=0x0601','/DNOMINMAX','/Isrc','tests/integration/windows_input_smoke.cpp','src/raw_startup.cpp','src/logger.cpp','src/device_manager.cpp','src/raw_buffer.cpp','src/cursor_fix.cpp','src/dpi_awareness.cpp','src/sensitivity_fix.cpp','src/thread_freeze.cpp','/Fe:'+str(out/'input-smoke.exe'),'/Fo:'+str(out)+'\\',str(out/'hde32.obj'),'/link','user32.lib'],cwd=root,check=True)
subprocess.run([str(out/'input-smoke.exe')],cwd=root,check=True,timeout=60)
