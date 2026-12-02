# P1 — initialization safety: source review report

2026-11-29. User approved P1 after Phase 0. **Implementation/local verification are delivered;
native Windows/ASI/game qualification remains open. This is not a release.**

The temporary executor was reset during this work. The verified persistent Phase 0 delivery was
restored, P1 was reconstructed, and the evidence delivered here was regenerated. Historical test
logs not retained before the reset are not fabricated. `before-source-tests.txt` records a fresh
original baseline run before reconstruction; current and mutation checks are separate evidence.

## Problem and root causes

Original source anchors (in the ZIP/tag, not current line numbers):
`HighPollingRateFix.cpp:104–174,181–206`, `raw_input.cpp:336–415`, `thread_freeze.cpp:13–20`.
AUDIT findings F06–F09/F20/F21 describe startup publication, hook failures and resource lifetime.

The original once flag conflated Starting/Ready/Failed and stayed consumed after failure (A06).
Concurrent callers did not join a synchronized generation. A trampoline pointer was treated as
proof of successful hook enable. Freeze ownership was private and ignored by callers. Class,
window, process-wide raw registration and timer lacked a unified failure-cleanup owner.
Static CRT linkage also requires thread notifications, which the original disabled.

## Strategy and technical justification

- `HookSlot` distinguishes Dormant/Created/Enabled/Failed; release/acquire atomics publish
  trampolines before activation. The original named process mutex now gates creation/activation.
  Missing ownership or timeout prevents patching and records the reason. Concurrent requests
  recheck state; a different target is rejected, and unknown ALREADY_CREATED is not ownership.
- After an enable attempt fails, retain/reuse the owned trampoline and its dinput8 reference.
  Vendored MinHook `hook.c:199–259,328–366,393–438,722–768` can move suspended instruction pointers
  into a trampoline before VirtualProtect fails. Failure does not prove there are no readers.
  Immediate reclamation could introduce UAF. Only an invalid owned entry that has never had an
  enable attempt may be removed. No DisableHook rollback or vendor modification was introduced.
- `RawStartup` uses SRW/CV predicates and a bounded startup join. Concurrent callers share one
  generation; timeout does not cancel or duplicate a live worker. Transient startup failure
  can retry only after the old OS thread exits and its handle is retired. Failed cleanup or
  exit after Ready enters terminal Fallback; do not blindly restart while consumers may exist.
  Existing acquired-proxy recovery still belongs to P3. AccumulateMouse/Take gain no locks/waits.
- `RawWindowLease` validates class reuse and owns class/window/timer cleanup. It snapshots the
  previous raw mouse registration before mutation and restores/removes it only when current
  target/flags still appear owned. A new third-party owner is preserved. Win32 provides no
  registration CAS, so this remains best-effort against unrelated concurrent plugins.
- Preserve static CRT attach/detach callbacks; use `_beginthreadex` for CRT-aware workers.
  There are no waits, config reads or file writes in DllMain. This still requires real DLL
  loader verification; no universal loader-lock guarantee is claimed.
- Parse only effective P1 options once, at most 64 KiB, beside the ASI. Unknown/invalid options
  are diagnosed; unsupported schema, embedded NUL, oversize/unreadable/short file or failed
  close fails closed. No floating-point option exists yet; NaN/Inf cannot pass strict booleans.
- Aggregate saturating atomic diagnostic counters. Optional writer thread performs disk I/O
  outside capture/consumer paths, at one-second intervals, with a 1 MiB cap. Preferred log is
  beside the ASI, then process-specific Windows temp, then debugger output if unavailable.
  No typing, credentials, paths, per-report input traces or telemetry. CRT startup failures
  use errno; other codes are event-specific Win32/MinHook status values.

## Files changed

Runtime integration: `src/HighPollingRateFix.cpp`, `raw_input.cpp/.h`, `thread_freeze.cpp/.h`.
New responsibilities: `config.*`, `hooks.*`, `raw_startup.*`, `runtime.*`, `logger.*`,
`logger_windows.cpp`. Build/config: original vcxproj/filter entries, CI, `.gitattributes`,
`ModernInputFix.ini`. Tests/tools: raw source harness, P1 component/fault/concurrency suites,
explicit Windows/CRT/COM boundary doubles, regression mutation checker, native startup smoke.
Documentation/evidence are updated separately from runtime source.

`vendor/`, LICENSE, original solution, `mouse_device.*`, `legacy_messages.*`, `clock.*`, version
and resource metadata remain unchanged. Movement/axis/button/latch/scroll algorithms remain
unchanged. The development ASI still builds under its original filename/version pending P10.
No binary is distributed in this source package.

## Tests and observed results

| Check | Result and scope |
| --- | --- |
| Immutable baseline | All 36 archive member hashes and unchanged vendor/license/solution verified |
| Original baseline reproduction | Seven original known-red cases preserved in fresh before-source log |
| P1 suite | 17 passing scenario invocations, including 10 parser scenarios and file/path boundaries |
| Hook failures/concurrency | Mutex failure/timeout, reason codes, unknown ownership, publication, retained trampoline, null original, retry, target mismatch; eight host callers |
| Raw coordinator | Failure/retry, timeout, one live generation/eight callers, stopped capture and terminal cleanup fallback |
| Bootstrap source | Pin/thread/config/load/export/enable/mutex failure, late lazy-hook failure and original-device fallback |
| Diagnostics | 80,000 updates/eight host threads, single drain, invalid IDs; disabled/unwritable/thread-failure sink paths |
| Raw API failure paths | Class/window/register/timer failure, prior/new owner handling, cleanup terminal state, read-error counter without disk |
| A06 | Now PASS; six original cases A01/A02/A03/A04/A05/A07 remain KNOWN_RED |
| Synthetic conservation | PASS, 952,500 reports, 125–8000 Hz virtual rate groups, eight sequential consumers |
| Regression sensitivity | Tests reject three explicitly mutated copies: missing freeze gate, reclaimed failed-activation trampoline, sticky startup failure. Actual source is not mutated |
| Compiler | Host GCC Wall/Wextra/Werror builds pass; not an MSVC warning claim |
| ASan/UBSan | Current host scenarios rerun; outputs/results supplied in evidence |
| LeakSanitizer | Default attempt fails under ptrace. Final ASan/UBSan run explicitly uses detect_leaks=0; no leak-free claim |
| Native Debug/Release | NOT RUN: MSBuild/MSVC/Windows SDK unavailable; commands/status retained |
| Actual Windows startup smoke | Source/runner/CI prepared; NOT RUN here; never includes tests/support |
| GTA/SA-MP/open.mp/hardware | NOT RUN; no compatibility, performance or physical latency claim |

The source suites use explicit OS/MinHook/CRT/COM substitutes; synchronization tests also use
real host threads/locks. They do not establish Windows ABI, true MinHook IP behavior, actual
CRT initialization, DirectInput fidelity or game compatibility. Mutation checks demonstrate
that regressions are detected, not that production acceptance is complete. The known-red
runner is a development reference; `--require-fixed` still fails.

## Results, residual risks and limitations

Source A06 and targeted initialization paths now pass. No sensitivity, DPI, camera, buffered
reader, hot-plug, slot or button behavior fix was included. Six original failing assertions
and remaining COM/UI/device findings are still open.

An ASI loaded after the first DirectInput call has no retroactive coverage guarantee. The
named mutex only coordinates participating plugins; unrelated suspension may still deadlock.
The inherited 10-second freeze wait now skips patching on timeout. Retained hooks/trampolines
are bounded by three slots and process lifetime, but native IP/failure experiments are pending.
Registration restoration has a third-party TOCTOU window. Existing proxies are not yet handed
back transactionally after capture exit. Failed cleanup can retain a bounded resource and
blocks retries; real handles/heaps/soak testing remains required. Logging adds one sleeping
worker when enabled; its overhead was not measured. No hot unload is promised.

P1 is **not qualified complete** until native Debug/Release, static analysis, actual Windows
smoke, loader and game gates succeed. P2 behavioral implementation has not started.

## Primary references

- [DLL best practices](https://learn.microsoft.com/en-us/windows/win32/dlls/dynamic-link-library-best-practices)
- [Static CRT notifications](https://learn.microsoft.com/en-us/windows/win32/api/libloaderapi/nf-libloaderapi-disablethreadlibrarycalls)
- [CRT-aware worker recommendation](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-createthread)
- [SRW/CV predicate and timeout rules](https://learn.microsoft.com/en-us/windows/win32/api/synchapi/nf-synchapi-sleepconditionvariablesrw)
