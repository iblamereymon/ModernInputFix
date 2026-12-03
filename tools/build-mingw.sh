#!/usr/bin/env bash
set -euo pipefail
project_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
config="${1:-Release}"
case "$config" in Release|Debug) ;; *) echo 'Use Release or Debug' >&2; exit 2;; esac
cmake -S "$project_dir" -B "$project_dir/build/mingw-$config" -DCMAKE_TOOLCHAIN_FILE="$project_dir/cmake/toolchains/mingw-i686.cmake" -DCMAKE_BUILD_TYPE="$config" -DMIF_BUILD_ASI=ON
cmake --build "$project_dir/build/mingw-$config" --parallel
