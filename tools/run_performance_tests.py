#!/usr/bin/env python3
"""Production physical-device state and aggregate diagnostics; no Windows runtime."""
import pathlib,subprocess
r=pathlib.Path(__file__).resolve().parents[1];out=r/'build/performance-tests';out.mkdir(parents=True,exist_ok=True)
cmd=['g++','-std=c++17','-O2','-Wall','-Wextra','-Wpedantic','-Werror','-Isrc','tests/unit/performance_tests.cpp','src/device_manager.cpp','src/raw_buffer.cpp','src/logger.cpp','-o',str(out/'performance')]
subprocess.run(cmd,cwd=r,check=True)
subprocess.run([str(out/'performance')],cwd=r,check=True)

cmd=['g++','-DMIF_HOST_TESTING=1','-std=c++17','-O2','-Wall','-Wextra','-Wpedantic','-Werror','-pthread','-Isrc','-Itests/support/parked_writer','-Itests/support','tests/unit/input_precision_tests.cpp','src/logger_windows.cpp','src/raw_startup.cpp','src/logger.cpp','tests/support/windows_sync.cpp','src/device_manager.cpp','src/raw_buffer.cpp','src/cursor_fix.cpp','src/dpi_awareness.cpp','src/sensitivity_fix.cpp','-o',str(out/'input-precision')]
subprocess.run(cmd,cwd=r,check=True)
subprocess.run([str(out/'input-precision')],cwd=r,check=True)
