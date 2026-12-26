# Configuration — 0.10.0-dev

The loaded filename is ModernInputFix.ini next to the plugin. Restart after editing.
ModernInputFix.testing.ini is an opt-in template; rename/copy it to the loaded filename.
Schema 1 and 2 are accepted. Unknown keys are reported, duplicates keep their first occurrence,
nonfinite/out-of-range multipliers are rejected. General.Enabled=0 disables the plugin's features.
No FrameIndependentSensitivity or AspectRatioFix setting is provided: no corresponding new patch is implemented.

| Section/key | Normal | Testing | Behavior |
|---|---|---|---|
| General.SchemaVersion | 2 | 2 | Configuration schema, unrelated to the executable version |
| General.Enabled | 1 | 1 | Master enable |
| RawInput.Enabled | 1 | 1 | Raw Input capture through DirectInput proxy; 0 uses native input |
| RawInput.BufferedInput | 0 | 1 | Drain queued reports after reading the removed WM_INPUT; experimental |
| RawInput.ButtonLatch | 1 | 1 | Preserve short button presses until each consumer reads them |
| RawInput.HotPlugSupport | 1 | 1 | Device arrival/removal handling |
| Performance.LowLatencyMode | 1 | 1 | 250 us buffered drain target; 0 selects 1000 us. Checked between batches, not a hard real-time deadline |
| Sensitivity.Enabled | 0 | 1 | Enable guarded camera operand patches; experimental |
| Sensitivity.FixAxisImbalance | 1 | 1 | Normalize five locally verified mouse paths using their own coefficients: 3:4, 2.5:4 or 3:3 |
| Sensitivity.SensitivityX | 1.0 | 1.0 | Horizontal multiplier, 0.01–10.0 |
| Sensitivity.SensitivityY | 1.0 | 1.0 | Vertical multiplier, 0.01–10.0; used when LinkAxes=0 |
| Sensitivity.LinkAxes | 1 | 1 | Use X multiplier for both normalized references. Does not certify all camera modes |
| Sensitivity.PreserveGameSensitivity | 1 | 1 | Follow game H/V reference changes; 0 pins initial reference values |
| DPI.Enabled | 1 | 1 | Existing automatic DPI awareness negotiation; does not set sensor DPI or camera gain |
| DPI.Mode | Auto | Auto | Only supported awareness policy |
| Mouse.FixAltTab | 1 | 1 | Existing foreground/focus epoch recovery |
| Mouse.FixStuckButtons | 1 | 1 | Clear physical/consumer held states on focus loss |
| Mouse.FixCursorPosition | 1 | 1 | Existing game-client cursor handling |
| Mouse.FixCursorClip | 1 | 1 | Existing clip ownership/recovery handling |
| Compatibility.OverlaySupport | 1 | 1 | Existing registration/overlay cooperation |
| Compatibility.SafeFallback | 1 | 1 | Native handover when Raw/proxy path becomes unsafe |
| Debug.Enabled | 0 | 1 | Enable detailed asynchronous diagnostics writer |
| Debug.LogErrors | 1 | 1 | Error diagnostics |
| Debug.LogInputStatistics | 0 | 1 | Counts/rate/API/batch statistics and legacy timing instrumentation |
| Debug.LogCameraSamples | 0 | 1 | Bounded observational camera/count traces, requires Debug.Enabled |
| Debug.LogLatencyStatistics | 0 | 1 | Independent software capture/consume histograms, requires detailed logging to write |

Camera lifecycle in 0.10 actively revalidates installed operands/math before its reference cache. Foreign or invalid sites retire selectively; unknown opcodes or unreadable residual references remain degraded with stable cells alive. No new setting is required. See REPORT_0_10_0.md.

LowLatencyMode only changes the buffered drain budget, not thread priority, affinity, timer resolution, prediction or smoothing.
The batch-count ceiling starts at 4, rises to 8/16 after sustained full batches, and resets after a partial/empty result.
The 16 ms timer is retained for cursor/focus maintenance; input is published during WM_INPUT handling, not held for that timer.

Buffered storage starts at 4 KiB and only grows on ERROR_INSUFFICIENT_BUFFER, at most 64 KiB.
It is aligned to 8 bytes and reused; no per-report allocation occurs. If growth/API recovery fails,
future queued messages use individual reads. This individual Raw path is distinct from a full native DirectInput handover.
A malformed already-consumed batch faults capture, emits no prefix and cannot be recovered by replaying it.

SensFix settings modify camera operands only; UI and Raw counts are not scaled. Each known site is independently guarded.
H and V are never overwritten, avoiding cumulative feedback and gta_sa.set writes.
A foreign operand/entry modification causes that site to be refused, not overwritten.
Native handover restores owned camera operands and leaves sensitivity suspended until restart.
The normal profile disables the two unqualified experimental feature groups instead of enabling them merely because host tests pass.

Detailed histograms are cumulative logarithmic bucket upper bounds. P99.9 is marked available after at least 1000 samples.
They measure software entry/publication/consumption, not physical sensor time or mouse-to-photon latency.
The writer performs aggregated disk I/O; the capture path records bounded counters/queues without per-report disk writes.
No external telemetry exists.

## 0.8 camera coverage

AimWeapon and the legacy FollowPedWithMouse path use TargetY=H*0.625; first-person ped/rocket use H*0.75; M16/sniper uses H. Each factor requires its ordered local instruction contract. H/V globals are sampled and never overwritten. LinkAxes chooses the Y multiplier from X; it does not apply normalization twice. Custom multipliers cover the five redirected sites, not every camera mode. Default FollowPed_SA and vehicle mouse look are already angularly balanced and remain unpatched.

No FrameIndependentSensitivity/AspectRatioFix INI keys exist: the inspected direct formulas already have those invariants at equivalent FOV/context, so there is no artificial mechanism to toggle. See CAMERA_ENGINE.md for transitions, zoom, clipping, scalar-only degradation and external mods.

## Effective diagnostics and dependencies — 0.11

The 26 recognized keys and schema 1/2 remain compatible. Requested values are immutable; an unavailable dependency does not silently rewrite the INI. Sensitivity requires General.Enabled, RawInput.Enabled and Sensitivity.Enabled; without its Raw processing path the effective state is Disabled, not a perpetual Pending.

The live writer publishes effective categories: verbose = Debug.Enabled or LogInputStatistics; errors = LogErrors; input counters = LogInputStatistics; latency histograms = LogInputStatistics or LogLatencyStatistics; camera samples = Debug.Enabled and LogCameraSamples. Latency-only starts a writer without enabling unrelated verbose/counter output. CameraSamples alone does not activate a probe or faster writer cadence. File/header/thread/write/short-write/capacity failure revokes optional collection; requested and effective state remain distinguishable in startup metadata. Existing bounded always-on fault counters do not perform producer disk I/O.

Histogram bin saturation and sum saturation are separate loss states. A single interval above 4,294,967,295 microseconds leaves the observation count intact but marks `max_us` as a lower bound (`max_lower_bound=1`); the mean and percentile bounds are unavailable for that histogram. Derived mean/percentiles are unavailable when their required observations were lost. Take uses one endpoint for oldest/newest/publication ages, with conversion and histogram updates after the slot lock is released. These intervals begin at software capture/publication, not the physical mouse.

Loss of a terminal Ready capture suspends camera ownership even with SafeFallback=0 and without further proxy calls. Bootstrap/allocation/capacity failures which return a known native mouse also suspend camera transformations; the original DirectInput device remains valid. SafeFallback controls representable proxy activation/contracts and does not force an unavailable bootstrap or allocation to manufacture a Raw device.
