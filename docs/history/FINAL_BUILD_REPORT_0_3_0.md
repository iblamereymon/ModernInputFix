# Final build verification — ModernInputFix 0.3.0-dev

Date: 2026-11-30. Runtime source checkpoint: `6d41edc686273deace407e983975625e29f2e08b`.
Continues supplied 0.2 commit `9d8cc93d271096e21a62e7dc42b892f781ffc82e`, tag baseline/0.2.0-dev.
Original v1.0.7 archive and all 36 members/vendor/licenses remain unchanged.

Actual CMake C++17 Windows x86 Release cross compilation completed from clean with exit 0,
zero errors and zero warnings. No previous ASI was substituted. All 17 own C++ translation
units, four unchanged MinHook/HDE32 C units and Windows version resource were rebuilt.
Final verbose log: phase3-evidence/84-delivery-clean-release.log; configure: 51.
An actual Debug x86 build also succeeded without warnings (85). Actual tool versions: 81.
Compiler/toolchain: MinGW-w64 GCC 14-posix, genuine SDK/runtime 12, binutils 2.44,
CMake 4.4.5, GNU Make. User-local Debian toolchain extraction is outside distributed source.
Release uses -O3 -DNDEBUG, static compiler support, -Wall -Wextra -Wpedantic -Werror on own C++.
No warning suppression or fake Windows include path enters the ASI build.

| Final Release property | Verified value |
| --- | --- |
| Filename/container | ModernInputFix.asi / PE32 DLL |
| Machine | Intel i386 / 0x014c / 32 bits |
| Bytes | 1129509 |
| SHA-256 | `5172055aa0a9e6ec14ca9a271917ed159bfb027277fc683dc1bff7522991633e` |
| DLL characteristics | 0x140, ASLR and DEP/NX enabled |
| Relocations/resources | Present; file version 0.3.0.0, UTF-16 string 0.3.0-dev |
| Static DLL imports | KERNEL32.dll, msvcrt.dll, USER32.dll |
| Dynamic system use | dinput8.dll; optional user32/shcore DPI exports; ntdll version query |
| Compiler runtime DLLs | None; support archives linked statically, notices included |
| Exports | Empty by design; ASI initialization is via CRT/DllMain |
| Entry/symbols | Entry RVA 0x13b0; actual DllMain@12 and DllMainCRTStartup symbols linked |

PE checker, nine adversarial PE tests, genuine objdump/file output, symbols and summary:
phase3-evidence/88–91, 79–80. The checker rejects non-PE/x64/EXE/PE32+, truncated data,
invalid imports and disabled ASLR/NX. Import whitelist and actual version strings were also
asserted. Static inspection does not load the DLL, certify all supported Windows APIs or
prove runtime/game compatibility. Ordinary PE build timestamps mean hashes can differ on
another build; supplied SHA256SUMS identifies delivered bytes, not a reproducible-build claim.

Seven host CTest suites pass (83): 29 raw cases, 19 P1 scenario invocations, three integrity
programs, 25 feature invocations, five targeted mutation checks and original baseline validation.
ASan/UBSan and TSan pass recorded scopes, including old legacy race reproduction followed
by corrected verification. Extended synthetic stress conserves 2,000,000 reports for four
consumers. LeakSanitizer was attempted but blocked by ptrace; see TEST_PLAN/STATIC_ANALYSIS_REPORT.

Three actual Windows x86 smoke EXEs (startup, input, DirectInput) were cross-compiled with real
SDK headers; NOT executed. MSVC, GitHub Actions, Windows runtime, GTA, SA-MP, open.mp,
physical mice, mixed-DPI monitors and overlays were NOT executed/qualified here. Native
smoke sources and CI commands are prepared; an unexecuted workflow is not a CI result.

The release remains development. Sensitivity and GetRawInputBuffer experiments remain off;
FPS/aspect fixes have no justified implementation. See FEATURE_STATUS, CAMERA_RESEARCH,
COMPATIBILITY and FINAL_REVIEW_PT-BR for limitations and acceptance gates. No telemetry,
aiming automation, anticheat evasion or executable game-version detection is present.
