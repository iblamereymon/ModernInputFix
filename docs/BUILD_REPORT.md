> Historical snapshot. Current 0.3.0-dev status: [FINAL_REVIEW_PT-BR](FINAL_REVIEW_PT-BR.md), [FEATURE_STATUS](FEATURE_STATUS.md) and [TEST_PLAN](TEST_PLAN.md). Earlier results below remain attached to their original source/build.

> Current 0.2.0-dev review and remaining gaps: [REVIEW_REPORT](REVIEW_REPORT.md) and [FEATURE_STATUS](FEATURE_STATUS.md). Earlier findings/evidence below describe their original snapshots.

# Windows x86 Release build review

Date: 2026-11-29 (America/Sao_Paulo). Artifact: **ModernInputFix 0.1.0-dev**.
This is a real optimized development binary, not a fully qualified public release.

## Result and provenance

A real MinGW-w64 cross compilation completed on Linux with exit code 0. All 12 production
C++ translation units, all four original MinHook/HDE32 C units and the Windows version
resource were compiled and linked into `ModernInputFix.asi`. The final clean build emitted
**zero warnings and zero errors**, with warnings treated as errors. No warnings were disabled
and no fake Windows headers were used in the ASI build.

Input was current `ModernInputFix-P1-source.zip`, SHA-256
`ed740687b5780dcc1ad525620966f114e8baa77bf5a5e8c485dac1f1df491b1a`, branch base
`98e40af4ce7801c9c0b2e07fb9ad2bfb4bc3eefc`. The exact original ZIP remains in `baseline/`
and its local Git reference remains `archive-baseline/v1.0.7`. It is not a newly downloaded
upstream HEAD. Original MIT and all vendor source bytes were preserved.

Toolchain: Debian trixie MinGW-w64 headers/runtime 12.0.0-5, compiler packages
14.2.0-19+27+b1 (compiler reports `14-posix`, CMake GNU 14.0.0), binutils 2.44,
CMake 4.4.5, C++17, `Release`, `-O3 -DNDEBUG`, i686 target. Tools were extracted from genuine
Debian packages into a user-local prefix because MSVC and system MinGW were unavailable.
The internal apt mirror failed; signed Debian public package indices worked. Downloads,
versions, configure commands and compiler paths are recorded in `build-evidence/17-environment.json`
and the verbose logs. Toolchain executables/packages are not redistributed in the ZIP.

`build-evidence/09-clean-build-release.log` is the final from-clean build log; earlier failed
attempts are retained as evidence. P1-era reports describe earlier unavailable compilers;
this report supersedes that build status without claiming earlier game gates were passed.

## Review coverage

All own runtime sources/headers, resources, build project, tests, workflows, README/changelog,
license and unchanged vendored MinHook/HDE distribution were reviewed against the existing
complete source audit. See `AUDIT.md` for the original 25 findings and evidence categories;
`P1_REPORT.md` records fixes already present before this build task.

| Files / functions | Review conclusion in this step |
| --- | --- |
| `HighPollingRateFix.cpp`: `DllMain`, `PinSelf`, `Initialize`, `HookedDirectInput8Create`, A/W `CreateDevice` hooks | Static CRT notifications retained; deferred worker, pinning and checked hooks unchanged. Binary symbol/link review confirms the user `_DllMain@12`, CRT entry point and hook code were linked. Native loader ordering remains untested. |
| `hooks.cpp/.h`: `InstallHook`, `HookSlot` | Existing named mutex gate, trampoline publication and lifetime policy retained; three mutation tests still reject regressions. |
| `thread_freeze.cpp/.h`: `ThreadFreezeLock` | Process mutex name and coordination retained. MinGW supports the existing secure-print array overload, so no speculative source rewrite was made. |
| `raw_startup.cpp/.h`: `RawStartup::Start`, `Run`, `PublishReady` | Existing state machine and CRT worker compiled with real Windows headers; host fault/concurrency tests pass. Real-kernel smoke was cross-compiled, not executed. |
| `raw_input.cpp/.h`: `RawWindowLease`, `ReadRawInput`, `RawInputThread`, `AccumulateMouse`, `Take`, `Reset`, slots and notifications | Existing batched message drain/GetRawInputData path unchanged. Six acceptance defects remain explicitly reproduced, below. No claim of complete thread safety. |
| `mouse_device.cpp/.h`: COM methods, `Acquire`, `Unacquire`, `GetDeviceState`, `GetDeviceData`, format/property/event/cooperation handling | Real DirectInput declarations compile/link. Existing A/W interface, buffered/event and state contract concerns in F10–F15 remain; compilation does not validate COM semantics. |
| `legacy_messages.cpp/.h`: target metrics, cursor tracking, posted buttons | Existing focus/overlay/cursor paths retained; no DPI factor or new cursor clipping behavior added. Desktop/UI tests remain pending. |
| `clock.cpp/.h`: `Initialize`, `MicrosSince` | Existing QPC conversion compiled unchanged; no clock namespace collision occurred in the actual build. |
| `config.cpp/.h`, `runtime.cpp/.h` | Existing bounded one-time settings/parser/fallback behavior retained; validation and bootstrap tests pass. |
| `logger.cpp/.h`, `logger_windows.cpp`: `StartDiagnostics`, `Writer` | Corrected the actual GCC incompatible-function-cast diagnostic; tested callable and missing version exports. Capture path remains counter-only. |
| `version.h`, `.rc`, `.vcxproj`, solution | Development identity now ModernInputFix 0.1.0-dev; original credits/copyright retained. CMake added; original VS project remains available, output renamed ModernInputFix.asi. |
| `vendor/minhook/`, licenses | No changes to MinHook/HDE sources; original archive/vendor/license verification passes. Static compiler support licenses added for the actual MinGW binary. |

## Actual build blockers and corrections

1. **Typed dynamic export lookup.** `logger_windows.cpp::StartDiagnostics` used
   `reinterpret_cast<VersionFn>(GetProcAddress(...))`; GCC `-Wextra` diagnoses incompatible
   function types, promoted by `-Werror`. A size-checked `std::memcpy` copies the Windows
   function pointer representation into the exact `LONG (WINAPI*)(OSVERSIONINFOW*)` type.
   No API, calling convention, version lookup or diagnostics policy changed. New source tests
   exercise a callable export and a missing export. The failing real compiler log is retained.
2. **Resource compiler preprocessing.** A user-local Debian extraction has versioned GCC
   executables without update-alternatives links. `windres` searched unversioned GCC and
   selected host `gcc`, which cannot find Windows headers. The toolchain explicitly supplies
   the selected cross C compiler plus `-E -xc -DRC_INVOKED`. No include-path workaround or
   host/fake header injection was used.
3. **Build definition and artifact identity.** Added `CMakeLists.txt` and
   `cmake/toolchains/mingw-i686.cmake`, separated host tests, rejected non-Windows/non-32-bit
   ASI builds, required standard C++17, retained static CRT policy on MSVC and statically
   linked compiler support on MinGW. ASI suffix is set on the actual shared-library target.
   Release has NX compatibility and ASLR relocations. Version metadata identifies the fork
   instead of impersonating upstream 1.0.7.

## Binary verification

`file`, MinGW `objdump -p`, symbol inspection and the bounded `tools/verify_pe.py` checker agree:

| Property | Observed |
| --- | --- |
| Container | MZ / PE signature, PE32 optional header `0x010b`, DLL flag |
| Machine | Intel i386 / `0x014c` / 32 bits |
| CRT entry RVA | `0x13b0`; actual `_DllMain@12` symbol linked |
| Static imports | `KERNEL32.dll`, `msvcrt.dll`, `USER32.dll` |
| Dynamic dependency | Windows `dinput8.dll`, loaded by existing `Initialize`; absent from static import table by design |
| Compiler runtimes | libgcc, libstdc++, MinGW CRT and winpthreads archive members statically linked; no libstdc++/libgcc/winpthread DLL required |
| Resource / relocations | Present; ModernInputFix version resource; ASLR and NX flags set |
| SHA-256 / byte count | See authoritative `build-evidence/12-pe-report.json` and package `SHA256SUMS.txt` |

The linker map identifies actual linked archive members. Static import inspection does not
prove every API is available on every Windows version and does not perform LoadLibrary or
GTA execution. No game/client/loader/mod combination was newly certified.

## Tests executed and limits

| Check | Actual result |
| --- | --- |
| Clean real Windows x86 Release build | PASS, zero warnings/errors |
| CTest host suite | Four commands returned 0: P1 tests, raw characterization, mutation checks, baseline verification |
| P1 host scenarios | 19 invocations pass, including two added version-export cases; Windows boundaries are doubles |
| Raw source harness | 10 groups pass; six explicitly KNOWN_RED acceptance failures remain |
| Synthetic conservation | 952,500 reports across seven nominal rates, eight sequential consumers; not physical hardware or actual timed throughput |
| Mutation tests | All three deliberately reintroduced initialization/hook defects rejected |
| ASan + UBSan | 19 P1 scenario invocations pass with `ASAN_OPTIONS=detect_leaks=0`; LeakSanitizer excluded due host tracing restriction |
| PE checker | Seven checks pass, including rejection of x64, EXE, PE32+, truncated files and an invalid import RVA |
| Architecture configure gate | Host/Linux ASI configuration rejected as expected (exit 1) |
| Baseline | Exact ZIP/all 36 member hashes and untouched vendor/license/solution pass |
| Native Windows startup smoke | Real Windows x86 executable cross-compiled without warnings; NOT RUN (no Windows/Wine runtime) |
| MSVC / GitHub Actions / GTA / SA-MP / open.mp / physical mouse / overlays | NOT RUN; prepared CI is not an executed CI result |

CTest's green status means the characterization runner recognized expected failures. It is
**not** evidence of zero input defects. `python tools/run_tests.py --require-fixed` still fails.
The six open reproducible cases are A01 (split diagonal snapshot), A02 (reset preserves held
buttons), A03 (stale slot-generation write), A04 (32-bit accumulator wrap), A05 (global notification
overwrite) and A07 (background release lost after focus change). COM findings and unmeasured
loader/plugin races are also release blockers. Fixes require the planned independently tested
Core phases rather than being hidden inside this compilation change.

No benchmark gain, mouse-to-photon improvement, absence of leaks, absence of anticheat risk or
universal compatibility is claimed. This binary is suitable for controlled development validation.

## Reproduce

See `BUILDING.md` for system MinGW and VS2022 commands. CI now prepares CMake MSVC Win32
Debug/Release plus MinGW Release PE/import checks; the original MSBuild/static-analysis paths
remain present. It does not publish a release. The supplied Git bundle preserves the original
reference and development history. Package manifests permit verifying delivered bytes.

Remove every original HighPollingRateFix ASI before installing ModernInputFix. Copy only the ASI
and INI into the GTA folder or loader-supported scripts folder; keep this report/notices. Remove
both files to uninstall. No camera/sensitivity/DPI/new input correction was added in this task.
