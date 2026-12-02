> Historical snapshot. Current 0.3.0-dev status: [FINAL_REVIEW_PT-BR](FINAL_REVIEW_PT-BR.md), [FEATURE_STATUS](FEATURE_STATUS.md) and [TEST_PLAN](TEST_PLAN.md). Earlier results below remain attached to their original source/build.

# Source review and input integrity fixes — ModernInputFix 0.2.0-dev

Date: 2026-11-30. Baseline: the delivered 0.1.0-dev source at
`a40ec5b0c948441af628258eae5bafd83b73fd7d`, recovered from the verified current release ZIP
(SHA-256 `df4268f8feb251d59b64b7589820e9245f4b397cc8e73f21c3770d8585cc2ed9`).
Original HighPollingRateFix 1.0.7 archive, baseline Git reference, MIT license and vendor sources
remain preserved. No upstream push/public release or independent-agent review was performed.

## Outcome and review scope

The six previously reproduced raw-state failures now pass the required regression tests.
Additional fixes cover Windows message cleanup, complete mouse packet bounds, finite backlog,
QPC/focus fallback, compiler namespace compatibility and checked proxy notification publication.
A newly linked **Release Windows x86 ASI** accompanies source, complete logs and notices.
This is still a development build; it is not GTA/SA-MP/open.mp qualification.

The complete own source/header/build/test/document tree and existing 25-finding audit were
reviewed. Unchanged vendored MinHook/HDE was checked against the exact baseline manifest.
[FEATURE_STATUS](FEATURE_STATUS.md) maps all master phases to actual code and missing work;
[REVIEW_IMPLEMENTATION_PLAN](REVIEW_IMPLEMENTATION_PLAN.md) records decisions/dependencies.
Historical Phase 0/P1/build reports retain the evidence for their own snapshots.

## Problems, cause and implementation

| Finding / severity | Cause in 0.1.0-dev | Current change / files | Evidence and residual limit |
| --- | --- | --- | --- |
| A01 / high: diagonal snapshot split | Separate Interlocked adds/exchanges let one report straddle reads | `raw_input.cpp::SlotLock`, `AccumulateMouse`, `Take` commit/consume X/Y/wheel/buttons in one per-slot transaction | Concurrent 40,000 diagonal reports/four consumers: each snapshot coherent, totals conserved. No Windows latency guarantee. |
| A02 + A07 / high: held buttons survive reset/background release | `Reset` cleared latch but not held bits; background releases were discarded while prior state survived | `ClearState`, `Reset`, background epoch flush reset held/latch/movement and absolute baseline together | Reset/latch, background without reacquire and absolute-resume cases pass. Full UI/hot-plug/focus module remains pending. |
| A03 / high: stale producer in reused slot | Active check/write and release/reset/publication had no common lifecycle fence | Same slot SRW lock covers lifecycle plus producer state access; inactive Take returns zero; initialization precedes active publication | Controlled in-flight producer prevents reclamation until commit, then new slot reads zero. This protects supported slot API use, not invalid stale COM calls after object destruction. |
| A04 / medium: signed 32-bit wrap reverses movement | Unbounded LONG accumulators | `AddCount` uses signed 64-bit backlog, `DrainCount` retains LONG-overflow remainders; actual finite 64-bit exhaustion saturates and records error | Positive/negative/scroll backlog conservation and finite-boundary sanitizer cases pass. Extreme LONG chunking can span reads; vector chunks at that ABI boundary are not an extra sensitivity correction. Counts beyond 64-bit storage capacity are explicitly not retained. |
| A05 / high: consumers overwrite global event / stale handle | One global borrowed HANDLE, cleared by unrelated device destruction, no lifetime synchronization | `SetNotificationEvent(slot,event)` duplicates once; `SignalSlot`, replacement and release share slot lock; each consumer owns its event | Two consumers, unregister/reuse, duplicate failure and close lifetime tests pass. Caller must still obey DirectInput's event lifetime contract. |
| Notification publication / high contract gap | Proxy published raw event before checking inner HRESULT and allowed change while proxy acquired | `mouse_device.cpp::SetEventNotification` checks acquired state and inner result, rolls inner registration back if raw setup fails; destruction releases only its slot | Actual proxy source tests reject premature publication, propagate failure, enforce DIERR_ACQUIRED and verify rollback/release. Whole COM ABI/buffering still unqualified. |
| Message cleanup / medium protocol defect | WndProc and manually drained WM_INPUT returned/skipped default processing | `ProcessRawMessage` reads payload then calls DefWindowProc for RIM_INPUT; both paths use it exactly once | Foreground/read-failure cleanup test and burst count pass. Actual kernel memory/resource behavior requires native execution. |
| Packet validation / medium | Only RAWINPUTHEADER length checked before reading RAWMOUSE | `ReadRawInput` verifies copied/storage/header sizes and full mouse extent; malformed records are diagnosed | Truncated mouse/header-overrun fixtures rejected; complete mouse movement retained. No interpretation of unsupported HID payloads added. |
| Unbounded burst / medium | Filtered PeekMessage loop had no finite work budget | At most 256 input messages handled before returning to GetMessage | Synthetic queued burst tests pass. Message-count budget is not a wall-clock bound or a guarantee about Windows timer scheduling under continuous load. |
| QPC failure / medium | `GameIsForeground` returned true when timing failed | Timing failure now bypasses cache and still queries foreground process | Failure case rejects background process; original process-based focus/cooperative policy otherwise retained. |
| Clock namespace / low build-integration defect | Global `namespace clock` collides with CRT `clock()` when chrono/thread headers are included | Renamed internal namespace to `inputclock` in clock/raw/legacy and test users; no QPC math change | Actual concurrent test first failed on the collision, then host and actual Windows x86 compilation pass. |
| Repeated cleanup failure / resource risk caught during this implementation | A new duplicate candidate could become unowned if both old and candidate CloseHandle failed | One retained cleanup handle per slot; retry cleanup before further allocation; failed cleanup blocks slot reuse | New red test reproduced growth; green fault test shows bounded handles, eventual cleanup and zero owned test event handles. This was caught while improving notification ownership, not attributed to old code that had no duplication. |

## Synchronization decision and tradeoffs

| Alternative | Assessment |
| --- | --- |
| Per-slot exclusive SRW (chosen development reference) | Simple multi-field and lifecycle transaction, independent consumers, native x86 implementation, fixed storage and no per-packet heap work. Locks can contend and are not fair/FIFO; no bounded wait-time claim. |
| One global lock | Simpler global snapshot but unnecessarily couples every consumer, registration and lifecycle. |
| Packed 64-bit CAS on x86 | Can cover two 32-bit axes but not the widened axes, wheel, buttons, active generation and event lifetime in one operation; more protocols/overflow constraints are needed. No evidence justifies that complexity here. |
| SPSC queues | Report producer is dedicated, but device reads/reset/lifecycle/notification operations can involve other threads and multiple consumers. Queue fullness and command ownership need additional design; not selected merely for lock-free terminology. |

Locks are never nested across slots. Packet accumulation performs arithmetic/state updates only
inside its slot transaction, with counter recording only on capacity exhaustion. Event signaling
is batched after input draining; duplicate/close work occurs on registration/lifecycle paths.
Take can signal a retained LONG backlog so event consumers can continue draining. No disk access,
input parsing, sleeps, spin waits or synthetic delays were added to the production input path.
The Windows x86 contention/processing-tail benchmark remains a qualification gate; host test-double
timings are not used as performance evidence.

## Tests, failures observed and actual results

Evidence lives in `docs/review-evidence/`, including the initial failing cases, intermediate failures,
final successful tests and unsuccessful LeakSanitizer attempts. Failures are not hidden as expected
acceptance successes anymore: `tools/run_tests.py` now requires every listed regression to return 0.
The legacy `--require-fixed` argument remains accepted for command compatibility; it is always strict.

| Check | Result |
| --- | --- |
| Original six regressions before edits | All six fail with their original markers (`01-before-raw.log`) |
| Extended reset/overflow/released-slot tests before edits | All three fail (`03-new-regressions-red.log`) |
| Cleanup/short-size/header-size/unbounded-drain tests before fixes | Expected failures reproduced; a valid-payload control already passes (`11-message-regressions-red.log`) |
| Final raw source runner | 29 cases PASS, no KNOWN_RED bypass |
| Conservation | 952,500 synthetic reports at seven nominal rates with eight sequential consumers; additional 40,000 diagonal reports with four actual host consumer threads |
| P1 tests | 19 scenario invocations PASS (config/hooks/startup/logging/runtime/bootstrap) |
| Integrity programs | Raw notification ownership/failure tests, actual-thread lifecycle/snapshots and actual proxy notification tests PASS |
| CTest | Six registered command groups PASS, including original baseline verification and mutation checks |
| Mutation checks | Three P1 and two new input/proxy regressions deliberately reintroduced in temporary copies: all rejected |
| ASan + UBSan | Final raw, integrity and P1 suites PASS with leak detection explicitly disabled |
| ThreadSanitizer | All three integrity programs PASS; no race reported in exercised code/host boundaries |
| LeakSanitizer | NOT VALIDATED: detect_leaks=1 runs terminate because LeakSanitizer does not work under this host's ptrace/tracing; logs 27/28 retain the actual failure |
| Resource fault assertions | Test event ownership returns to zero, including duplicate failure and repeated close-failure cleanup. This is not a whole-process leak-free proof. |
| Real clean Release x86 build | PASS, zero compiler warnings/errors; final verbose log `29-clean-release-build.log` |
| PE verification | PE32, i386/0x014c, DLL, actual DllMain, resources, ASLR/NX and relocations; seven checker tests PASS |
| Native Windows input smoke | Compiled with real MinGW Windows headers/locks/events; NOT EXECUTED here. New Windows runner/CI step prepared. Foreground/legacy posting are deliberately isolated even in that smoke. |
| GTA/client/hardware/overlay/MSVC/GitHub Actions execution | NOT RUN; no new compatibility combination certified |

The original A01/A03 forced-Interlocked injection helpers no longer address the new synchronized
implementation. Their initial red evidence is preserved. They were supplemented with real-thread
snapshot and in-flight lifecycle tests; mutation tests prove those checks reject loss of the new
guard. The proxy test compiles the actual production method/body rather than copying its algorithm.
All test doubles stay outside the real ASI include path.

## Build, dependencies and distribution

CMake C++17 / MinGW-w64 i686 / Release `-O3 -DNDEBUG`; own code uses
`-Wall -Wextra -Wpedantic -Werror` and unchanged vendor C uses `-Wall -Werror`.
The original VS2022 Win32 project remains available but was not run here.
`review-evidence/30-pe-report.json` contains the actual byte count/hash. Static imports remain
KERNEL32.dll, USER32.dll and msvcrt.dll; existing startup dynamically loads Windows dinput8.dll.
Compiler support remains statically linked with the existing accompanying notices; no new runtime
library dependency was introduced. No game addresses, DPI mode, camera multipliers or gameplay rules
were modified. Metadata/log header now consistently report 0.2.0-dev.

Remove all original HighPollingRateFix ASIs before installing the updated ASI/INI. The ZIP contains
updated source, Git history, exact baseline, logs, linker map, notices and SHA-256 manifest.
Installation is for controlled validation, not a claim of completed master project functionality.

## Remaining high-priority work

The review still identifies COM A/W/format/buffer/acquisition contract concerns (audit F10–F15),
legacy target/metric shared-state races (F18), full focus/clip/overlay behavior, process-global raw
registration contention, per-physical-device absolute/button ownership and late-hook/native loader
tests. The current foreground cache can miss an entire rapid focus excursion; this change flushes
observed epochs and does not claim full focus-event handling. Normalized absolute input still has
one capture-wide baseline, not a hot-plug-aware device map.

SensFix, FPS/aspect corrections, DPI, buffered Raw Input, game-version signature validation and
full diagnostics/configuration remain unimplemented. They require the dependencies/evidence shown
in FEATURE_STATUS. No fabricated benchmark percentage, physical polling guarantee, anticheat safety
claim or universal compatibility is made.

## Primary API references consulted

- [WM_INPUT cleanup and input codes](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-input)
- [GetRawInputData return/buffer contract](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getrawinputdata)
- [DuplicateHandle ownership](https://learn.microsoft.com/en-us/windows/win32/api/handleapi/nf-handleapi-duplicatehandle)
- [DirectInput SetEventNotification acquired/lifetime contract](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ee417927(v=vs.85))
- [SRW exclusive/nonrecursive/fairness constraints](https://learn.microsoft.com/en-us/windows/win32/sync/slim-reader-writer--srw--locks)
