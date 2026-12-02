# Benchmarks — 0.7.0-dev

## Method

Five actual source snapshots rebuilt with the same g++ 14.2 host compiler and -O3:
upstream v1.0.7, archived 0.4 (Git bundle commit 92b6c14cd7c95af3d116fcef977830a6c851118d),
preserved 0.5 snapshot, supplied 0.6 snapshot and updated 0.7.
`tools/run_070_benchmarks.py` reproduces the campaign with the bundled source snapshots and upstream archive.
101 samples per workload, fixed warm-up. Virtual report counts: 125/250/500/1000/2000/4000/8000.
Reports arrive unpaced in host loops: these are workload sizes, not a physical polling-rate or Win32 event-timing measurement.
Raw counts, buttons and wheel totals must pass integrity assertions before any row is emitted.
Two paths: capture/accumulate directly, and the actual capture thread using FIFO Win32 API doubles.
The same original pipeline fixture is used across versions (250 added to the workload list).

Times are ns/report; P95/P99 are percentiles of per-burst average cost, not individual hardware-event latency.
Host synchronization is a test double. The optional timing-histogram pass is separate from the timed workload.
Sequential runs on a shared host are susceptible to interference; no CPU pinning/real-time priority is used.
No Windows/GTA, ETW/WPR/WPA, real sensor, context-switch, idle CPU, FPS or mouse-to-photon measurements were made.

## Results at the virtual 8000-report workload

| Version | Capture mean ns/report | Capture P99 | Queued mean ns/report | Queued P95 | Queued P99 | Queued message-loop calls (101 samples) |
|---|---:|---:|---:|---:|---:|---:|
| upstream-1.0.7 | 37.551 | 55.507 | 49.636 | 63.831 | 85.160 | 303 |
| 0.4.0 | 51.625 | 65.651 | 59.768 | 78.007 | 121.216 | 7979 |
| 0.5.0 | 45.926 | 81.281 | 70.895 | 85.284 | 95.068 | 7979 |
| 0.6.0 | 42.191 | 55.734 | 48.558 | 61.636 | 68.022 | 2121 |
| 0.7.0 | 50.062 | 145.584 | 47.469 | 58.504 | 62.276 | 808 |

0.6→0.7 at 8000: queued mean 48.558→47.469 ns/report (2.24% lower in this campaign),
message-loop calls 2121→808 and individual API calls 2020→707. Buffered API calls remain 7979.
These operation-count reductions reflect the adaptive burst implementation; they do not demonstrate physical input-lag reduction.
Direct capture mean rises 42.191→50.062 ns/report (18.66% worse), and queued 4000 rises 47.712→60.096 (25.96% worse).
Do not report a universal speedup. No second campaign was used to replace unfavorable data.

## Targeted last-device cache workload

Populate 1/8/64 physical slots, then repeatedly update the last slot. 101 samples of 100,000 reports per population.
Actual production device state code, no Win32 calls. Movement totals checked. This isolates lookup cost and is not representative
of a typical single-mouse game workload with 64 attached devices.

| Devices | 0.6 median ns/report | 0.7 median ns/report | 0.6 P95 | 0.7 P95 |
|---|---:|---:|---:|---:|
| 1 | 7.995 | 8.482 | 11.021 | 11.335 |
| 8 | 10.288 | 8.807 | 12.187 | 16.813 |
| 64 | 35.731 | 8.708 | 50.065 | 10.306 |

The repeated high-index device path improves 35.731→8.708 ns/report, while the one-device path costs 7.995→8.482.
The cache is constant-time only for a repeated device; switches/arrival/removal retain bounded linear scans of 64 slots.
A source regression test also proves that SignalNotification takes zero accumulator locks without event subscribers.
The prior code locked every receiving slot to discover that no event existed.

## Camera math and integrity

Two source-derived camera formulas are tested at 11 frame cadences, 5 FOVs and 6 aspects (330 combinations),
plus 77 actual host capture/consumer combinations. This establishes fixture math and count conservation,
not measured GTA angular accuracy. Finite pitch limits and FOV/context changes can naturally change observed totals.
Exact native camera patch activation and modes outside the reconstructed branches remain unmeasured.

Full CSVs, pipeline source fixture, build logs, compiler/OS/methodology and separate instrumented software-age histograms
are under `validation/0.7.0/benchmarks/`. Histogram values in this synthetic host campaign are not native Windows latency results.
The added P99.9 runtime field is a logarithmic bucket upper bound and only marked available with at least 1000 samples.
