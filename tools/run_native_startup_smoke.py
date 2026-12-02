#!/usr/bin/env python3
import os,pathlib,subprocess,sys
root=pathlib.Path(__file__).resolve().parents[1]
if os.name!='nt':
 print('NOT RUN: native Windows/MSVC required; no boundary doubles used by this command');sys.exit(2)
out=root/'build/native-startup';out.mkdir(parents=True,exist_ok=True)
subprocess.run(['cl','/nologo','/std:c++17','/EHsc','/W4','/WX','/D_WIN32_WINNT=0x0601','/Isrc','tests/integration/windows_startup_smoke.cpp','src/raw_startup.cpp','src/logger.cpp','/Fe:'+str(out/'startup-smoke.exe'),'/Fo:'+str(out)+'\\'],cwd=root,check=True)
subprocess.run([str(out/'startup-smoke.exe')],cwd=root,check=True,timeout=20)
