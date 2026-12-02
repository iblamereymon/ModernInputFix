# ModernInputFix 0.7.0-dev

Windows x86 ASI for fixed GTA San Andreas 1.0 US, SA-MP and open.mp.
Continues the supplied 0.6.0 source and the MIT HighPollingRateFix 1.0.7 base.

This is an **experimental development update**, not a completed qualification of all five requested features.
A new Release ASI and a separate Debug ASI are compiled from the updated source.

| Area | Delivered behavior | Qualification |
|---|---|---|
| Buffered Raw Input | Reusable 4 KiB buffer, bounded geometric growth to 64 KiB on capacity failure, adaptive 4/8/16 batch budget, 250/1000 us drain target, control progress | Host source tests passed; Windows/WOW64 hardware qualification pending |
| SensFix X/Y | Per-routine float cells and transactions, independent multipliers, menu reference preservation, angular 3:4 normalization in first-person ped and rocket paths when local guard matches | Formula/planner tests passed; actual game patches experimental |
| Input overhead | Notification subscriber mask, separate cache lines for accumulators, last-device cache, fewer message-loop iterations under sustained backlog | Structural and synthetic results; no general latency or FPS gain established |
| Frame independence | Count conservation and source-derived camera formula fixtures at 25–500 FPS | No new temporal camera patch: no erroneous timestep operation demonstrated in the two reversed mouse branches; other modes unresolved |
| Aspect ratio | Constant-context angular tests and projection analysis for six aspect ratios | No new aspect camera patch: inspected branches use CCam FOV, not viewport aspect; other modes unresolved |

## Install and select a profile

1. Use an ASI loader and put `ModernInputFix.asi` and `ModernInputFix.ini` beside the game executable or in the loader's supported scripts folder.
2. Remove the original HighPollingRateFix ASI. Both plugins are replacements for the same input pipeline and must not be loaded together.
3. The normal INI keeps Buffered Input and Sensitivity patches **off** because no native Windows/GTA qualification was performed.
4. For the experimental features, back up the normal INI, copy `ModernInputFix.testing.ini` over `ModernInputFix.ini`, then restart the game. A testing filename is not loaded automatically.
5. The Debug binary is in `debug/ModernInputFix.asi`. Install exactly one binary. The Debug build is not a separate concurrent plugin.

Do not interpret `SchemaVersion=2` as a GTA version check. No executable version or hash detection is implemented.
Every camera patch instead checks its own local instruction and operand contract.

## Build and test

MSVC Win32: `powershell -ExecutionPolicy Bypass -File tools/build-release.ps1 -Configuration Release`

MinGW-w64: `bash tools/build-mingw.sh Release` (or Debug); optional `MINGW_ROOT` points at a user-local prefix containing `bin/`.

Portable host tests: `cmake -S . -B build/host -DMIF_BUILD_ASI=OFF -DMIF_BUILD_HOST_TESTS=ON`, then `ctest --test-dir build/host --output-on-failure`.
The host runners require Python 3 and g++. They use explicit Win32/COM doubles; they do not execute the game.

`python3 tools/run_070_benchmarks.py` rebuilds the five source versions using preserved snapshots.
`python3 verify_package.py` verifies all packaged checksums.

Read [FINAL_REVIEW_PT-BR.md](FINAL_REVIEW_PT-BR.md), [CAMERA_ENGINE.md](CAMERA_ENGINE.md),
[BENCHMARKS.md](BENCHMARKS.md), [TECHNICAL_REFERENCES.md](TECHNICAL_REFERENCES.md) and
[configuration](docs/CONFIGURATION.md) for exact status, results and remaining native checks.
Earlier reports under docs/history and older evidence are retained as historical records, not 0.7 results.
