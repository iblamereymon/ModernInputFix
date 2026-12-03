# Timing Task2 evidence

Production changes: `clock.cpp`, `clock.h`, comment in `input_timing.h`.
Regression: `tests/unit/clock_timing_tests.cpp`.
Shared benchmark: `tests/benchmarks/clock_benchmark.cpp`.

## Root cause and compatibility audit

At pinned 0.9 commit 822db4219dfc39c76b745c80c234d8d22ef21e5d, timestamp acquisition always converts the entire elapsed system uptime. `InputTimestamp`, buffered-read start and burst start discard the result of `MicrosSince(0,&now)`. The call cannot be optimized across translation units with the normal separate compilation. GCC -O2 x86_64 baseline disassembly shows two signed divisions unconditionally after QPC. See clock-baseline090-assembly.txt.

Zero already means no starting timestamp at every production caller. TrackCursor and GameIsForeground can also call with a zero previous timestamp, but only test success/nonnegative then condition their elapsed comparison on the previous stamp being nonzero. Thus returning zero success instead of uptime preserves initial admission, focus and cursor budget semantics. Nonzero call sites still obtain the same counter and duration. There is no new link symbol and no historical clock stub needs updating.

The documented zero-start branch checks published frequency and QPC exactly as before, leaves output unchanged on failure, then bypasses conversion. Current disassembly shows a branch to return before any division. Short nonzero intervals use bounded direct multiplication then one division; the bound is LLONG_MAX/1,000,000 ticks. This returns the same truncated exact value as the prior whole/remainder split. Large intervals use a checked split and saturate instead of signed overflow. A rare exact binary fraction fallback handles theoretical frequencies whose remainder*1,000,000 cannot fit unsigned64; real QPC frequencies take the direct fraction path. Signed differences are formed as unsigned magnitude so extreme input spans cannot overflow.

## TDD and verification

`timing-red.log`: old production fails timestamp-only success contract with a very long uptime.
`timing-saturation-red.log`: old production fails positive duration saturation.
`timing-green.log`: acquisition, conversion/precision, saturation, failure and concurrent frequency publication pass.
`timing-ubsan.log`: same production-linked suite passes UndefinedBehaviorSanitizer including complete signed timestamp spans.
`timing-advanced-tests.log`: full tools/run_advanced_tests.py passes clock, probe and 7 advanced input cases, including timing ages and histogram.

Root owns raw_input integration: measure lock wait at the same immediate post-Acquire instant, store elapsed, then release SRW before histogram atomic updates. QPC/conversion remains at the original observation instant; moving the observation itself could change semantics. No raw_input edits were made by this worker.

## Microbenchmark evidence and limits

Fixture links the selected real clock.cpp. Portable MIF_HOST_TESTING supplies only deterministic QPC API boundaries. Native Windows must omit that define and tests/support include path to use actual Windows headers/QPC; fixture requires a 32-bit pointer in native mode. This measures wall time, not CPU time or physical input latency.

Five alternating baseline/current rounds used the same fixture/compiler/flags, 10,000 warmup operations/path, 101 samples of 100,000 calls/path/run. Full provenance and results: clock-local-comparison.json; raw samples clock-*-round*-raw.csv. Median round means (ns/call): timestamp baseline 4.155/current 3.976; nonzero baseline 4.146/current 4.116. These tiny host differences are noisy and inconclusive for native performance. The deterministic work reduction is demonstrated by optimized assembly: timestamp acquisition bypasses two baseline divisions; short durations use one division rather than two. No Windows, GTA, SA-MP, open.mp or hardware latency improvement is claimed.

Portable invocation:
```
g++ -DMIF_HOST_TESTING=1 -std=c++17 -O2 -Wall -Wextra -Wpedantic -Werror -Isrc -Itests/support tests/benchmarks/clock_benchmark.cpp src/clock.cpp -o build/010/clock-benchmark
build/010/clock-benchmark --samples 101 --iterations 100000 --raw-csv build/010/clock-raw.csv
```

Native MSVC x86 Developer Prompt invocation (real QPC, no test headers):
```
cl /nologo /std:c++17 /O2 /EHsc /MT /W4 /WX /Isrc tests/benchmarks/clock_benchmark.cpp src/clock.cpp /Fe:build/010/clock-benchmark-native.exe
build\010\clock-benchmark-native.exe --samples 101 --iterations 100000 --raw-csv build/010/clock-native-raw.csv
```
Native invocation is prepared, not executed in this Linux workspace. Integration runner owns pinned 0.8/0.9/0.10 repeated comparisons and MSVC flags/provenance.
