# Final build verification — ModernInputFix 0.3.1-dev

2026-12-02. Runtime checkpoint `0ff9472ff3e29ba2b8d121071897d5e8f9c7beb2`, base `7ac5b17fe26f6c1aea7efc3a701fd46da2080a2d`,
tag baseline/0.3.0-dev. Original supplied ZIP hash:
`caf9762ebf7093b4523e42bc608e940e335e0b5a25314182bed60c2b7dd41fa0`.
Original source/binary, earlier tags, MIT and MinHook/HDE bytes are preserved.
Historical 0.3 report is in history/FINAL_BUILD_REPORT_0_3_0.md.

## Actual build

CMake 4.5.1, C++17, MinGW-w64 GCC 14-posix / SDK 12 / binutils 2.44, Windows x86.
The compiler/SDK packages were restored from official Debian packages and checked against the
recorded hashes of the previous toolchain. Dependencies are vendored or Windows system DLLs;
no runtime dependency was added. The toolchain is outside distributed source.

A real clean Release cross-build succeeded with zero errors and zero warnings, compiling all
17 own C++ units, four unchanged MinHook/HDE32 C units and the Windows resource. Release
uses -O3 -DNDEBUG; own C++ uses -Wall -Wextra -Wpedantic -Werror with no warning suppression.
Debug x86 also compiled without warnings. Final configure/build logs: phase4-evidence/25–28.
The previous ASI was not reused. CMake host doubles never enter this build.

| Final Release property | Observed |
| --- | --- |
| Artifact | ModernInputFix.asi, PE32 DLL |
| Machine | Intel i386, 0x014c, 32 bits |
| File/resource version | 0.3.1.0; string 0.3.1-dev |
| Byte count | 1128158 |
| SHA-256 | `44a1afe3b2f1b595e2545719b6079162f3050900ba551146a503e905203d763c` |
| Static imports | KERNEL32.dll, msvcrt.dll, USER32.dll |
| Dynamic system use | dinput8.dll and optional Windows DPI/version API lookups |
| Compiler runtime DLLs | None; existing compiler support statically linked, licenses retained |
| ASLR / DEP/NX / relocations | Enabled / enabled / present |
| Exports | Empty intentionally; initialization uses CRT/DllMain |
| Entry points | Actual DllMain@12 and CRT startup linked |

PE report and nine rejection tests pass (36–39); objdump, symbols and file output are included.
Actual metadata/version strings, import whitelist and delivered hash were checked. Static PE
inspection does not load/execute the DLL. Ordinary PE timestamps mean this is not a promise
of bit-identical rebuilds elsewhere. SHA256SUMS verifies the actual packaged bytes.

## Verification scopes

Untouched 0.3.0 baseline: seven CTest suites pass (06), before source edits.
Current: eight CTest suites pass (24/full output 44), covering 29 raw cases, 19 P1 invocations,
three integrity programs and 47 feature invocations. Ten targeted mutations (five existing plus
five new) are detected. The 22 new source-model scenarios produce 21 failures on original
0.3.0 code and 22 passes after correction; these overlap five root-cause groups.
ASan/UBSan: feature/P1/integrity/raw scopes pass. TSan: feature/integrity scopes pass.
Cppcheck 2.17.1 Win32 model: 17 own units, exhaustive warning/performance/portability checks,
zero diagnostics (16). No /analyze execution is claimed.

Three Windows x86 smoke programs (startup/input/DirectInput) were cross-compiled with real
SDK headers and warnings as errors, not executed (33–35). MSVC, hosted GitHub Actions,
Windows desktop, GTA, SA-MP/open.mp, physical devices and overlay/mixed-DPI matrix were not
executed here. LeakSanitizer was attempted but failed under host ptrace (31); no leak-free
claim follows. Previous 2-million-report timing remains historical 0.3.0 evidence; no new
physical benchmark or FPS/latency gain was measured.

SensFix and GetRawInputBuffer remain experimental/off. No game version detection or new
camera patch was added. See FINAL_REVIEW_PT-BR, TEST_PLAN and COMPATIBILITY for native gates.
