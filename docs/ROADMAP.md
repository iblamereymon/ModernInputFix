# Roadmap — development checkpoints

Current: **0.3.1-dev**, fixed GTA SA 1.0 US / SA-MP. Development acceptance is separate from
stable public qualification. No executable-version detection, hashes or alternate-version
address tables are planned. Original v1.0.7 and 0.2 tags remain recoverable.

| Stage | Delivered / next action | Gate |
| --- | --- | --- |
| P0/P1/0.2 baseline | Original audit, prepared build/tests, safe hooks/startup/config/logging, coherent accumulators/events | Preserved strict baseline, original license/vendor verification |
| 0.3 Core | ANSI/native COM handover, complete standard layouts, native buffered fallback, serialized acquisition/failures, inactive-slot mask | Host contracts/concurrency/mutations and real x86 builds; native DirectInput smoke pending |
| 0.3 UI/device | Capture-owned legacy fields, DPI Auto/context scope, clip ownership, focus epochs/WinEvent, per-physical-device hot plug/latches | Source tests + TSan reproduction/fix; Windows DPI/overlay/device matrix pending |
| 0.3 camera experiment | Locally checked five camera scalar reads, independent/link math, preserved game setting | Off until per-mode angular tests and native patch-failure/ownership qualification |
| 0.3 batch experiment | Bounded aligned GetRawInputBuffer with WOW64 decoder and current-message ownership | Off until real API A/B integrity/control-latency/CPU tests; portable microbenchmark is insufficient |
| 0.3.1 Core/UI corrections | Focus/capture reacquisition, native setter authority, acquired-window publication, screen wheel coordinates and checked UI posts | 22 source scenarios and five mutations added; experimental defaults unchanged |
| Next native validation | Windows 10/11 smoke, MSVC Debug/Release and /analyze, actual loader-order/COM/focus/clip/API-failure tests | Store real logs, identify regressions, disable only failing module |
| Game qualification | SA-MP/client/mod combinations, required cameras/weapons/menus/TextDraws, DPI/monitor/polling/FPS matrix | Reproducible results; no universal compatibility or anticheat claim |
| FPS/aspect research | Measure angular response separately from FOV/zoom and raw count timing | Implement only a demonstrated mode-specific defect; no dummy INI switches |
| Beta/release | Prolonged hardware sessions, benchmark three configurations, simplify defaults after evidence, signed provenance when available | No known qualified regressions, complete notices/source/config/log/hash package, documented limitations |

Functional dependencies: accurate proxy/native/focus state precedes cursor and sensitivity
qualification; per-device lifetime precedes hot-plug acceptance; DPI context precedes coordinate
matrix; buffered native API correctness precedes optimization/default selection. Camera patching
is independent of Core availability: a local camera conflict leaves Core active. FRAME/aspect
changes require new evidence rather than more address tables. See IMPLEMENTATION_PLAN.
