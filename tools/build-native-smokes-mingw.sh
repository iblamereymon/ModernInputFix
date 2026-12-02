#!/usr/bin/env bash
# Cross-builds real Windows-header smoke programs; never labels them executed.
set -euo pipefail
project_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$project_dir"
compiler="${MIF_CXX:-i686-w64-mingw32-g++-posix}"
c_compiler="${MIF_CC:-i686-w64-mingw32-gcc-posix}"
output="build/native-cross-smoke"
mkdir -p "$output"
"$c_compiler" -c vendor/minhook/src/hde/hde32.c -o "$output/hde32.o"
flags=(-std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror -static -static-libgcc -static-libstdc++ -D_WIN32_WINNT=0x0601 -DNOMINMAX -DDIRECTINPUT_VERSION=0x0800 -Isrc)
"$compiler" "${flags[@]}" tests/integration/windows_startup_smoke.cpp src/raw_startup.cpp src/logger.cpp -o "$output/startup-smoke.exe" -luser32
common=(src/raw_startup.cpp src/logger.cpp src/device_manager.cpp src/raw_buffer.cpp src/cursor_fix.cpp src/dpi_awareness.cpp src/sensitivity_fix.cpp src/thread_freeze.cpp)
"$compiler" "${flags[@]}" tests/integration/windows_input_smoke.cpp "${common[@]}" "$output/hde32.o" -o "$output/input-smoke.exe" -luser32
"$compiler" "${flags[@]}" tests/integration/windows_directinput_smoke.cpp src/mouse_device.cpp src/raw_input.cpp "${common[@]}" src/legacy_messages.cpp src/clock.cpp "$output/hde32.o" -o "$output/directinput-smoke.exe" -luser32 -ldinput8 -ldxguid
printf '%s\n' 'PASS: three Windows x86 smoke executables cross-built; execution NOT RUN'
