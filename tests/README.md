# Verification — 0.8.0-dev

The current CMake suite registers the preserved tests plus `run_080_tests` and optional `x87_execution`. The latter tries IA32 Linux execution, then optional qemu-i386; unsupported execution is exit 77/SKIP. It was emulated here, not run on native Windows/GTA.

````sh
python3 tools/run_080_tests.py
ASAN_OPTIONS=detect_leaks=0 python3 tools/run_080_tests.py --sanitize
python3 tools/run_x87_tests.py
python3 tools/run_080_benchmarks.py --rounds 5
````

New checks use production camera targets, HDE planner, flow contracts, patch transactions and raw capture/consumer source. The 1000 x87 machine-code cases execute independently assembled arithmetic fragments with production-planned operands. They exclude full functions, camera clipping, Win32 ABI and actual game scheduling. LeakSanitizer is unavailable under this host's ptrace; the failed attempt is preserved, with leak detection disabled only for ASan/UBSan reruns. Native procedure: ../NATIVE_VALIDATION.md.

## Preserved earlier test documentation

# Verification — 0.2.0-dev

Run CMake host tests per docs/BUILDING.md, or individually:

```sh
python3 tools/verify_baseline.py
python3 tools/run_tests.py --require-fixed
python3 tools/run_p1_tests.py
python3 tools/run_integrity_tests.py
python3 tools/verify_p1_regressions.py
python3 tools/verify_integrity_mutations.py
```

All 29 raw cases must pass; no KNOWN_RED acceptance exception remains in the current runner.
The initial six failures and added red tests are preserved in docs/review-evidence/. The old
Interlocked-injection schedules were replaced/supplemented with actual host-thread snapshots,
controlled in-flight slot reuse and mutation checks for the new synchronization protocol.

The raw tests execute production raw_input.cpp. Integrity tests additionally compile the actual
proxy source and exercise HRESULT/registration/rollback/destruction behavior. Windows API,
CRT and DirectInput declarations remain explicit doubles: they are not native ABI certification.
Event boundary doubles model shared kernel object lifetime for duplicated handles and expose
owned-handle counts only to tests. A failed cleanup path is checked for bounded resource ownership.

Synthetic rates cover 125/250/500/1000/2000/4000/8000 nominal reports/s x60 virtual seconds,
952,500 reports total and eight sequential consumers. Concurrent tests use 40,000 diagonal
reports and four host consumer threads. These are integrity workloads, not timed physical input,
Windows throughput, FPS or mouse-to-photon benchmarks. Host lock-double timings are not evidence
of actual SRW performance.

```sh
ASAN_OPTIONS=detect_leaks=0 python3 tools/run_tests.py --sanitize
ASAN_OPTIONS=detect_leaks=0 python3 tools/run_integrity_tests.py --sanitize address
ASAN_OPTIONS=detect_leaks=0 python3 tools/run_p1_tests.py --sanitize
python3 tools/run_integrity_tests.py --sanitize thread
```

Successful ASan/UBSan/TSan results are limited to their exercised paths. LeakSanitizer runs with
leak checking enabled fail because this host uses ptrace/tracing; they are retained as failures,
not green leak checks. Zero modeled event handles at test end is not whole-process leak proof.

Native Windows runners (startup and input) exclude tests/support. The input smoke uses actual
Windows SRW/events and source, but deliberately isolates timing/foreground/legacy posting and
never starts GTA or installs hooks. It was cross-compiled, not executed here. Actual MSVC/kernel,
COM, loader, overlays, DPI/UI, focus and physical-device compatibility remain open gates.

## 0.10 lifecycle and performance checks

Portable regressions: `python3 tools/run_010_camera_tests.py` and `python3 tools/run_010_input_tests.py`; both accept `--compiler cl` in the x86 Developer Prompt, and `--sanitize` with g++. The existing advanced runner covers production clock conversion.

Native Windows/MSVC x86: `python tools/run_native_camera_smoke.py --configuration Release` (or Debug). Seven cases execute the production memory/transaction API using independently assembled private fixtures. A suspended child reserves the documented coordinates before CRT startup, with PID/nonce-verified adoption and bounded cleanup. This does not execute GTA camera functions. `--case unchanged` selects the bounded QPC cost measurement; `--source-root` selects a fixed historical source tree.

Comparisons: `python tools/run_010_benchmarks.py --compiler cl --platform native-clock-locks` runs the five-round input/clock campaign; `python tools/run_010_camera_comparison.py` runs a separate descriptive camera update-cost comparison against fixed 0.8/0.9 and current sources. Both require full Git history. Results and scope JSON explicitly distinguish native APIs, test doubles, burst-average percentiles and unmeasured physical latency.
