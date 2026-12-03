# Camera lifecycle 0.10 implementation evidence

Production: `sensitivity_fix.cpp` delegates private installed snapshots, per-site retirement,
and final-target publication to `camera_site_lifecycle.h`. Existing HDE32 scalar and ordered
flow validators are reused. Snapshot canonicalization replaces only proven owned operands
with their captured original words; it never masks a foreign opcode/operand/flow/coefficient.
Ownership and arithmetic are checked on every update before the unchanged-reference cache.
Healthy sites remain active; final overflow retires only the affected site (e.g. M16 while
3:4 and 2.5:4 normalized paths still fit). No new game address/layout/dispatch is introduced.

PatchResult tracks post-transaction residual ownership separately from `conflict`, rollback,
and protection restoration. A clean foreign operand conflict is retired without false
Degraded residual. Unknown opcodes are preserved byte-for-byte and any retained own-cell
address remains Degraded; stable cells have process lifetime. Protection-restoration failure
is conservatively latched Degraded even after later ownership cleanup: the original page
protection has not been proven repaired. No thread-freeze behavior was broadened.

## RED / GREEN

- `red-unknown-opcode.log`: executable assertion fails under the initial unsafe prototype
  that restored an operand under an unknown changed opcode. Final implementation preserves
  all foreign bytes and keeps the own cell as explicit residual. GREEN in `green.log`.
- `red-install-classification.log`: executable assertion fails because rejected installation
  was conservatively but incorrectly marked residual despite only original/foreign values.
  Final implementation inspects actual post-transaction operands on early rejection too.
- `red-transaction.log` is a superseded exploratory assertion from the rejected independent
  operand-ownership policy; it is NOT evidence for the final conservative opcode policy.
- Portable normal and ASan/UBSan runs pass (`green.log`, `asan.log`, results.json in camera
  and camera-asan). HDE32 upstream's intentional unaligned x86 decoding excludes alignment
  sanitizer; address and remaining undefined behavior checks remain enabled.
- Prior patch regression (seven cases), camera 0.9 (8640 movement/settings/path/FPS/aspect
  combinations + numerical range/tiny/invalid/sequence) are included in the portable runner.
- 0.8 flow suite: five routines and 355 arithmetic/flow mutations; capture integration:
  245 scenarios and variable frames; both advanced-input cases passed (`regression080.log`).

## Native fixture scope and commands

`tools/run_native_camera_smoke.py --configuration Debug|Release` builds real Win32/x86
production sensitivity/thread-freeze/logger sources, HDE32 as C, and the lab source. It never
sets MIF_HOST_TESTING, includes tests/support, or substitutes Windows APIs. The lab maps private
executable/read-only fixtures at the already documented routine addresses and maps their
original documented scalar/coefficient cells. It calls public production configure/update/
suspend APIs. Fragments are independently assembled interoperability data from existing
camera_mouse_blocks.S, not complete game functions; fixture x86 code is not executed.

Seven fresh processes exercise unchanged references, foreign operand, unknown opcode,
flow edit, coefficient edit, selectively invalid final target, and real inaccessible page
read failure/retry. Unknown-opcode case proves own cell is still alive at its exact previous
float value, then removes only the injected edit so handover can retry. Unchanged case records
real QPC median/P95/P99/max microseconds per UpdateSensitivity (20 warmup + 1001 samples),
without thresholds, game inference, or physical latency claims. High executable image base
keeps the documented low fixture addresses free in the isolated lab.

Optional `--source-root <fixed-baseline-checkout>` compiles the current native lab against old
production sources to reproduce original unchanged-cache/global-target failures. Expect a
nonzero native baseline result; do not mistake it for a native GREEN run.

This Linux container has no Windows/MSVC x86 runtime/toolchain. Native invocation was actually
attempted and recorded NOT RUN, exit 2 (`native-not-run.log`, native-camera-Release/results.json).
Native compilation/execution, QPC measurements, and native baseline RED remain CI prerequisites.
No GTA/SA-MP/open.mp runtime or physical performance validation was performed.
