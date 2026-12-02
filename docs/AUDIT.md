# Audit update — 0.3.1-dev (2026-12-02)

Fixed target remains GTA SA 1.0 US / SA-MP. Source checkpoint and exact evidence are in
phase4-evidence. Previous audits below retain their own original snapshots/line numbers.

| ID / severity / evidence | 0.3.0 cause | 0.3.1 correction / limits |
| --- | --- | --- |
| C01 / high / reproduced source-model | mouse_device.cpp::Acquire returned S_FALSE before epoch/current focus/capture validation; Poll and unbuffered GetDeviceData missed loss | Reconcile Raw acquisition before cached success and setters; observe capture failure consistently; native fallback once, error propagation tested. Actual Windows timing pending |
| C02 / high / reproduced source-model | Native SetDataFormat/EventNotification/CooperativeLevel/ActionMap rejected requests using stale proxy acquisition after native alias Unacquire | Native mode delegates acquisition authority to original device; HRESULTs preserved; actual COM/DirectInput smoke only cross-compiled |
| C03 / high / reproduced source-model | SetCooperativeLevel from background/native or unacquired secondary consumer overwrote global legacy HWND, suppressing primary raw input | Publish game HWND only after successful Raw Acquire; failed/secondary native configuration cannot steal it. Existing single game-window policy retained |
| C04 / medium / reproduced source-model | legacy_messages.cpp::PostButtons produced wheel coordinates from client-clamped position, dropped one axis when both flags set and depended on client conversion | PostWheels uses actual screen position in existing DPI scope and each indicated axis once; real mixed-DPI/SA-MP interfaces still pending |
| C05 / medium / reproduced fault model | TrackCursor marked failed PostMessage as delivered; button down failure still seeded double-click history; failures silent | Cache only successful movement; aggregate legacy.post_failed; no delayed click/wheel replay, no failed-down double-click candidate. OS queue failure still cannot guarantee delivery |

22 focused continuation cases were compared against actual preserved 0.3.0 source: 21 fail
and one already passes. All 22 now pass; these are overlapping scenarios for five root-cause
groups, not 21 unrelated bugs or an in-game reproduction. Five new mutations deliberately
reintroduce focus, window publication, cursor-cache, wheel-coordinate and native-cache defects;
all are rejected. Prior tests and original baseline/license/vendor bytes remain preserved.

No new claim of universal COM/overlay/anticheat compatibility, no stable-release qualification
and no camera experiment enablement follow from this review. Deferred hook installation, queued
native focus notifications, process-global registration and clip ownership limits still require
Windows/game validation. See FINAL_REVIEW_PT-BR and COMPATIBILITY.

---

# Audit update — 0.3.0-dev

2026-11-30. Current source continues tag baseline/0.2.0-dev. The original comprehensive
v1.0.7 audit is preserved below with historical line numbers; its approval gate and old
future version-detection suggestions are superseded by the authorized current work and
fixed GTA SA 1.0 US target. No executable version detection was added.

## Current disposition and new review

| Finding / severity | Evidence / cause | Current action and remaining risk |
| --- | --- | --- |
| F01–F07, F19 / original high-medium | Existing 0.2 coherent slots, INT64 backlog, event ownership, WM_INPUT validation/cleanup | Preserved; original strict regressions, concurrency and targeted mutations continue to run |
| F08 / high potential | Cooperative plugin freezing can deadlock if ownership ignored | Existing checked named mutex retained; zero-timeout camera coordination fails closed; arbitrary noncooperating plugins remain outside guarantee |
| F09 / high potential | Deferred bootstrap may miss objects created before export hook | Preserved safe deferred policy; late objects remain native, no unsafe synchronous loader-lock workaround; native loader-order tests pending |
| F10 / high source defect | ANSI proxy previously advertised W/string ABI on same pointer | Unicode creation now native; QI native controlling identity and typed native escape; A support probed, alias lifetime tested. Actual COM/DirectInput ABI qualification pending |
| F11 / high source defect | Size/count-only custom-format acceptance | Full offsets/GUID/type/instance/flags and native button capabilities checked; unsupported native mapping used, or rejected when configured |
| F12 / high source defect | Frame totals cannot recover timestamps/order/multiple click history | Removed synthetic buffered queue entirely; positive native buffer property selects original event stream before acquisition |
| F13–F14 / high-medium source defect | State/property/event publication before failed calls, acquired/native divergence | Native HRESULT tested; setters reject acquired state, fail before committing; native acquisition handover, failure preserves state; event rollback failure selects native safety path |
| F15 / medium source gap | Cached foreground misses short excursions and wrong cooperative target | Strict report checks + foreground WinEvent + focus epoch + clean reacquire; background policy native. Source tests do not certify all native cooperative HRESULTs |
| F16 / medium source defect | Physical devices shared absolute and button state | Per-hDevice table and per-source latch removal; aggregate buttons retained for other mice. Fixed 64-source capacity, invalid absolute data/capacity faults capture rather than corrupt state |
| F17 / medium source gap | Blind/unrefreshed ClipCursor operations | Explicit requests, focus/size maintenance and observed ownership; preserve foreign rectangle. No true Win32 owner token/CAS, identical foreign rectangles remain indistinguishable |
| F18 / medium, now reproduced | Consumer SetTargetWindow wrote metrics while capture read them | TSan reproduced actual 0.2 race (22); only HWND now published, capture owns remaining fields. Corrected/full sanitizer tests pass their model scopes |
| F20–F21 / medium potential | Silent API faults/fixed lifetime resources | Aggregated errors/module/rate/API counters; explicit one-time dinput8 lifetime owner, bounded lease cleanup. Process pinning/threads intentionally persist; no hot-unload claim |
| F22–F23 / vendor dormant/potential | Original MinHook disable/context/cleanup concerns | Vendor bytes unchanged; no new unsafe disable/unload path. New camera transaction has separate local checks and remains experimental |
| F24–F25 / compliance/verification | Binary license omission and missing test matrix | Complete original/toolchain notices retained, source/baselines/logs/hashes; CI expanded, no unexecuted CI result claimed |
| R01 / medium source defect | Foreground Acquire succeeded for another cooperative window | Failing focus_acquire test in 24, then foreground check and source contract pass |
| R02 / high potential, experiment | Byte-only horizontal scan could match inside another instruction; opcode might change between planning/commit | Manual SensFix now decodes from documented fixed camera entries with existing HDE32, rejects ambiguous/invalid boundaries; commit revalidates opcode and operand. Native patch transaction still unqualified, off by default |
| R03 / medium potential, experiment | Malformed consumed batch cannot be recovered by replay | Whole-batch validation before delivery; invalid consumed data faults capture, API failure before consumption switches individual reads. WOW64/real queue tests pending |
| R04 / medium integration risk | DPI process/window already established on late ASI load | Preserve existing mode/windows, dynamic APIs and target-window thread scope; setter failure never claims PMv2. Mixed-DPI native tests pending |

No critical exploitable memory flaw was established. This review does not prove absence of
races/leaks in arbitrary third-party code. INT64 saturation necessarily loses excess beyond
finite storage and logs it; intentional focus discard is not a conservation failure. Immediate
mode coalesces multiple physical clicks between reads. Raw standard emulation supports five
buttons, with conservative native fallback for larger native capabilities.

New code: sensitivity_fix, dpi_awareness, cursor_fix, device_manager, raw_buffer (.cpp/.h).
Changed contracts: mouse_device.cpp::QueryInterface/SetDataFormat/SetProperty/Acquire/
Unacquire/GetDeviceState/GetDeviceData/EnterPassthrough; raw_input.cpp::AccumulateMouse/
FlushFocusEpoch/ForegroundEvent/RemovePhysicalDevice/RawInputThread; legacy_messages.cpp::
SetTargetWindow/UpdateTargetMetrics/TrackCursor/PostButtons. See ARCHITECTURE, TEST_PLAN,
CAMERA_RESEARCH, FEATURE_STATUS and FINAL_REVIEW_PT-BR for current implementation/evidence.

## Preserved original Phase 0 audit

# ModernInputFix — Phase 0 audit

> Phase 0 baseline reference. P1 source changes and current evidence are in [P1_REPORT](P1_REPORT.md). Original line references identify the preserved ZIP/tag, not changed current line numbers. Native qualification remains pending.


Date: 2026-11-29. Scope: the complete supplied HighPollingRateFix 1.0.7 archive, including
all 36 non-directory files and vendored MinHook/HDE sources. No production behavior changed.
Approval is required before Core changes. This is a source audit with deterministic synthetic
counterexamples, not a Windows/game certification or an exhaustive formal proof.

## Reference and reproducibility

- Original upstream: https://github.com/sonochiwa/sa-high-polling-rate-fix
- ZIP comment identifies `9daf019bce179c82b39208af2da0ed8e9458e1dd`.
- ZIP SHA-256: `a2010316594d9f57623cc0847377d581c079a136a316f55e60342078cd03c66b`.
- `src/version.h:3–7` and `CHANGELOG.md:3–6` declare 1.0.7.
- `baseline/upstream-v1.0.7.zip` retains exact uploaded bytes; `baseline/manifest.json`
  records all member hashes and local baseline commit. `archive-baseline/v1.0.7` points to
  a local snapshot commit, **not** the upstream commit object/history. A ZIP comment is
  provenance metadata, not independent cryptographic authentication of the upstream commit.
- Source references below use original paths and original 1-based line numbers, unchanged in
  `src/` and `vendor/`. Original README/changelog are also in `docs/upstream/`.

## Evidence vocabulary and severity

**Proven/source:** a path or omitted contract is demonstrable in the supplied source.
**Reproduced/synthetic:** actual original functions fail a desired assertion with deterministic
API doubles; does not establish real Windows scheduling frequency. **Potential:** a plausible
failure path requiring integration/fault tests. **Hypothesis:** game/hardware-specific behavior
not established by this audit. Severity describes impact if triggered: critical = process-wide
unrecoverable memory compromise/data corruption; high = hangs, loss of input, materially broken
input contracts; medium = bounded/conditional inconsistency; low = maintenance/diagnostic issue.
No critical exploit or real-process use-after-free was established.

## Findings

| ID | Severity / evidence | Original location | Cause, consequence and next check |
| --- | --- | --- | --- |
| F01 | High; reproduced A01 | `raw_input.cpp:193–197,448–464`, `AccumulateMouse/Take` | Separate X/Y adds and exchanges allow one `(1,1)` report to become `(0,1)` then `(1,0)`. Totals remain conserved in this schedule; frame-vector coherence does not. Commit/consume one complete report snapshot; compare lock and packed-CAS options on x86. |
| F02 | High; reproduced A02/A07 | `raw_input.cpp:146–153,436–445`; `mouse_device.cpp:142–173` | Background up events are discarded; `Reset` never clears `buttonsDown`; Acquire resets the latch only. Press, lose focus, release, reacquire can retain a held button. Reset needs a defined focus/device epoch, with no fabricated down event. |
| F03 | High; reproduced A03 | `raw_input.cpp:187–213,417–434` | Producer can pass `active`, pause, and write after release/reacquire. Static storage prevents freed-object access but not stale-generation contamination. Claim also publishes active before reset. Require lifecycle fencing/generation validation encompassing the write. |
| F04 | Medium; reproduced A04 | `raw_input.cpp:41–52,193–200` | Unbounded 32-bit signed counters wrap. Injected INT32_MAX+1 reverses sign. This is an arithmetic boundary, not an observed normal-session overflow. Decide 64-bit backlog plus bounded return/chunking versus explicit saturation with loss diagnostics; never silently promise unlimited lossless storage. |
| F05 | High; reproduced A05, stale-handle risk potential | `raw_input.cpp:61,127–132,467–469`; `mouse_device.cpp:47–49,323–326` | Last device overwrites a process-global notification event; any notifying device destruction clears it. Return from inner SetEventNotification is not checked before publication. Raw worker can load a handle before unregister/close and signal a closed or recycled handle. Per-consumer ownership and in-flight signaling synchronization are needed; atomic handle exchange alone cannot solve lifetime. |
| F06 | Medium; reproduced A06; concurrent publication potential | `raw_input.cpp:56–60,394–414` | `g_started=1` precedes event/thread success and is never reset on failure. Simultaneous callers return `g_windowReady` immediately instead of joining initialization. Plain readiness flag is read across threads, and the 5-second wait result is ignored. Add explicit starting/ready/failed states and synchronized publication; test late readiness. |
| F07 | High; proven unchecked path; injected Windows failures pending | `HighPollingRateFix.cpp:104–130,150–174` | `MH_EnableHook` results are ignored. CreateDevice trampoline pointer doubles as installed-state guard, so enable failure leaves a published non-null pointer and suppresses retries. No explicit rollback/status log. Preserve valid trampolines before activation but distinguish created from enabled. |
| F08 | High; potential deadlock / proven missing gate | `thread_freeze.cpp:13–20`; `HighPollingRateFix.cpp:128–129,171–172`; `vendor/minhook/src/hook.c:328–390,480–507,722–768` | Mutex timeout/failure does not prevent hook activation, and the caller cannot inspect ownership. Cooperative plugins serialize; nonparticipants can still suspend a lock holder. Preserve mutex name; fail safely on missing ownership. Never claim this solves arbitrary third-party suspension. |
| F09 | High; potential startup bypass | `HighPollingRateFix.cpp:132–147,190–204` | Worker starts after DllMain returns and export hook installation is asynchronous. A DirectInput object/device created before hook activation is not retroactively wrapped. Observe ASI-loader order and startup timestamps before choosing an early-entry mechanism; do not move LoadLibrary or waits into DllMain. |
| F10 | High; proven protocol gap; runtime impact pending | `mouse_device.cpp:35–36,57–80,96–113,346–445`; `mouse_device.h:91` | QI advertises A and W interfaces on one pointer, while forwarding all descriptions to a single original encoding; `m_unicode` is never used. Same vtable shape does not convert string buffers/callbacks. Cross-encoding QI violates the advertised ABI contract. Use separate views with one IUnknown identity or a narrowly correct supported-interface contract. Test old interface versions too. |
| F11 | High; proven protocol gap | `mouse_device.cpp:13–25,306–320` | Standard format recognition checks size/count but not object offsets/GUID/types, `dwObjSize` or object array. A custom layout of the same size/count can be accepted and populated at wrong offsets. Compare full supported descriptors after inner acceptance; otherwise passthrough. |
| F12 | High; proven semantic mismatch | `mouse_device.cpp:213–303`; `mouse_device.h:84–87` | Buffered data is synthesized on read from totals/latch: original packet order, timestamps and repeated click edges cannot be recovered. Buffer size is stored but never controls capacity; no DI_BUFFEROVERFLOW path. PEEK preserves synthesized entries, not the original physical event stream. Use a real event queue only if justified, or select original-device buffered fallback before acquisition. |
| F13 | Medium; proven validation omissions | `mouse_device.cpp:105–139,255–303,323–326` | Property header size alone is checked; object/how/header size and acquired-state restrictions are not reproduced. Unknown GetDeviceData flags are accepted. Property notifications can be published even when inner call fails. Build an HRESULT/side-effect conformance table against real DirectInput. |
| F14 | High; potential state divergence | `mouse_device.cpp:127–139,306–320,435–440` | Passthrough can be selected after proxy acquisition or even before an inner property/action call fails. No explicit state transfer/inner reacquire occurs. Raw and real acquisition, cursor state and cached properties can diverge. Establish transitions only while unacquired, or perform transactional handover. |
| F15 | Medium; proven focus policy mismatch | `raw_input.cpp:100–124`; `mouse_device.cpp:329–343,176–210` | Focus cache can lag up to 32 ms; checks process identity, not a consumer cooperative window; background/nonexclusive flags are not modeled. GetDeviceState still returns success after foreground loss. Same-process dialogs receive raw accumulation even if they are not gameplay. Test exact cooperative-level HRESULT rules. |
| F16 | Medium; proven omission, runtime impact pending | `raw_input.cpp:64–66,158–179,234–239,242–259` | All absolute devices share one previous position; hDevice is discarded. Two absolute devices or absolute-screen mode changes can create jumps. No DEVNOTIFY/device-removal path or per-physical-device held-button state exists. Multiple relative mouses also share button bits; releasing one can clear another's held button. |
| F17 | Medium; proven ownership/update gaps | `mouse_device.cpp:448–483` | Clip updates only at Acquire or cooperative-level change; no move/resize/overlay/focus observer. Cached ownership may disagree after Windows or another plugin changes the clip. Unacquire/destruction unclips globally even if another owner replaced the rectangle. Trace real clip ownership; do not continuously reclaim it. |
| F18 | Medium; proven C++ shared-data races, manifestation pending | `legacy_messages.cpp:17–38,88–114,120–228` | Only HWND is interlocked. SetTargetWindow and RefreshTargetMetrics on the consumer thread mutate size/last-post/double-click fields read or written by raw worker. Move metrics publication to one owner with a consistent snapshot. Test target replacement/destruction. |
| F19 | Medium; conditional API-contract gap | `raw_input.cpp:317–333,369–381` | Both WM_INPUT paths bypass DefWindowProc. Microsoft requires cleanup for RIM_INPUT. Actual INPUTSINK delivery classification must be traced; a concrete Windows resource leak is **not** established. Do not call DefRawInputProc as a supposed cleanup substitute: Microsoft documents it as a header-size check only. |
| F20 | Medium; proven silent failure paths | `raw_input.cpp:225–239,290–315,342–363,369–386`; `legacy_messages.cpp:146–147,208,219,227` | Read errors, registration renewal errors, class/timer creation and PostMessage failures lack diagnostics; payload verifies header size but not full mouse payload/header consistency. Message flood and short payload behavior need injection. GetMessage -1 is treated like normal exit. Bound raw-burst draining so control messages progress. |
| F21 | Low/medium; proven retention, no growing leak established | `HighPollingRateFix.cpp:156–164,181–204`; `raw_input.cpp:57–60,394–414`; `mouse_device.cpp:43–55` | Raw thread/event handles, window/class/timer and dinput8 module reference live until process exit; no shutdown API. Module pinning is deliberate to protect callbacks/proxies. Some failure paths retain resources. Quantify fixed retention versus growth before labeling it a leak; no safe hot unload is promised. PinSelf and DisableThreadLibraryCalls results are unchecked. |
| F22 | Medium; proven vendored dormant defect | `vendor/minhook/src/hook.c:722–753` | DisableHook routes Freeze with ACTION_ENABLE unconditionally. Enabled hook thread-IP translation on disable can be skipped. Current plugin only enables and never calls disable/remove/uninitialize, so this is dormant here; matters before adding rollback/unload. Evaluate pinned upstream comparison and targeted dependency test before changing vendor. |
| F23 | Low/medium; potential vendor failure handling | `vendor/minhook/src/buffer.c:306–311`; `hook.c:199–259,328–390,430–433`; `trampoline.c:120–315` | IsExecutableAddress ignores VirtualQuery failure, context operations/resume/protection restore/cache flush can fail unchecked. Trampoline bounds check output size/instruction count, but readable/executable cross-page prologue spans still warrant guard-page tests. No exploit is demonstrated. Keep vendor unchanged pending focused evidence/version identification. |
| F24 | High; proven release compliance omission | original `.github/workflows/release.yml:39–43`; `vendor/minhook/LICENSE.txt:9–13,38–42`; `LICENSE:12–13` | Original binary ZIP stages only ASI and README: full MIT and binary dependency notices are absent. Preserve all notices and bundle them in any future release. Preparation removes active auto-publishing and retains original workflow in baseline/tag. |
| F25 | Low; proven verification gaps | original `.github/workflows/release.yml:15–25,66–82`; `HighPollingRateFix.vcxproj:49–94,108–126` | Upstream builds Release only, with no tests/static analysis. Own code already W4/WX; vendor W3/non-WX is an existing explicit distinction. SHA-256 and attestation already exist. Debug/Release overwrite the same output name if run in one directory; use isolated CI jobs. |

## Coverage of requested investigations

- Race conditions: F01/F03/F05/F06/F07/F18. MinHook serializes its own tables, but that
  does not serialize plugin pointer publication or independent library copies.
- Deadlocks/loader lock: F08/F09. DllMain starts a thread but **does not wait**; LoadLibrary
  executes in the worker. Thus a definite loader-lock deadlock is not proven. Static CRT
  (`vcxproj:58,82`) and DisableThreadLibraryCalls need MSVC/loader verification.
- Memory leaks/handle leaks/UAF: fixed lifetime retention F21, event handle reuse F05,
  bounds risk F20/F23. Static accumulators and module pinning are real protections.
  No actual heap UAF or unbounded memory leak was observed.
- Buttons/latch/scroll: F02/F12/F16. Immediate latch preserves presence of a short press,
  not multiplicity of several presses in one read interval. Vertical wheel uses signed
  USHORT-to-SHORT conversion; positive and negative totals tested. Horizontal wheel absent.
- Overlay/raw ownership: F15/F17/F20; existing NVIDIA exception and ReShade renewal in
  `raw_input.cpp:262–315` must remain regression cases, as must startup dialog suppression
  (`ShouldSuppressLegacy:91–98`, changelog 1.0.7).
- Camera/FPS/aspect/DPI: **unproven hypotheses**, no game executables or capture data supplied.
  `0xB6EC1C` and `0xB6EC18` are investigation leads, not validated addresses. Do not patch.

## Baseline builds and results

Host: Linux x86_64, GCC 14.2.0, Python 3.12.14. MSVC v143, Windows SDK, MSBuild,
Wine and a MinGW cross-compiler were unavailable. Both requested msbuild commands were
attempted through subprocess and failed at executable lookup; see `evidence/baseline-release.txt`
and `baseline-debug.txt`. There are **no ASI compiler warnings/errors to enumerate**, because
compilation never started; this is not a clean MSVC build claim.

Fresh local source harness: characterization PASS; seven rate groups PASS, 952,500 synthetic
reports total with eight consumers; A01–A07 each exit 1 with its expected marker. These are
seven **open** acceptance failures, not seven passing tests. `evidence/source-tests.txt` and
`source-results.json` hold outputs. The harness compiled under GCC Werror without diagnostics.
No GTA, SA-MP, open.mp, Windows hardware/COM/hook/overlay tests were executed. No real FPS,
frametime, input latency, polling capacity or CPU improvement measurement exists.

## Strengths to retain

No GTA code addresses/patches; narrow GUID_SysMouse/nonaggregation hook filter
(`HighPollingRateFix.cpp:64–68`); per-consumer storage; no producer references to device
objects; reference ownership transfer with nothrow allocation; published trampoline before
hook enable; process pinning; static per-packet storage; normal-priority raw thread;
clock avoids multiplying full system uptime (`clock.cpp:21–26`); signed scroll; button latch;
real cursor position for menu coordinate semantics; overlay and dialog adaptations.
These are protections, not grounds for asserting complete correctness.

## Decision and approval gate

Recommend retain MSVC/C++17 and the original solution during Phase 0, add tests/docs/CI,
then repair initialization and lifecycle before throughput optimizations. Prefer a small
bounded synchronization protocol initially; benchmark packed CAS and per-consumer queues
only after topology and invariants are proven. Do not choose SPSC for multiple concurrent
readers of one consumer. Camera corrections require their own evidence gate.
See `IMPLEMENTATION_PLAN.md` for independent tasks, red tests and exit conditions.

## Primary references checked

Accessed 2026-11-29; statements above are inferences combining these contracts with local code.

- [WM_INPUT cleanup](https://learn.microsoft.com/en-us/windows/win32/inputdev/wm-input)
- [DefRawInputProc behavior](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-defrawinputproc)
- [GetRawInputBuffer, queue removal and WOW64](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-getrawinputbuffer)
- [Raw registration, one window per class and DEVNOTIFY](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-registerrawinputdevices)
- [DLL/loader-lock practices](https://learn.microsoft.com/en-us/windows/win32/dlls/dynamic-link-library-best-practices)
- [COM identity/interface rules](https://learn.microsoft.com/en-us/windows/win32/com/rules-for-implementing-queryinterface)
- [DirectInput immediate state](https://learn.microsoft.com/en-us/previous-versions/windows/desktop/ee417897(v=vs.85))
- [Process DPI timing and failure](https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-setprocessdpiawarenesscontext)
