# Exact camera certificate reuse

The Windows lab measured approximately 287.6 us per unchanged active UpdateSensitivity
before this change versus approximately 0.9 us in historical cached implementations.
Those measurements identified repeated HDE boundary/flow scans as avoidable work; the
new optimization has no claimed native timing until rerun in that same lab.

Each site retains fixed storage for its last accepted canonical code bytes and every
unique float dependency actually read by both existing analyzers (current contracts:
3/3/4/3/3 coefficients). Each update still reads the entire code observation, proves
owned operand addresses/opcodes, canonicalizes only those words in the private copy,
compares every observed byte, and freshly reads every captured coefficient. Exact
matching observations reuse the accepted plan/path without HDE. Any changed byte or
coefficient reruns both original validators; only accepted same-site contracts replace
the certificate. No hash, sampling interval, or stale memory read substitutes for these
checks. Unused stack snapshot tail is not zeroed because every consumer is bounded by
the successfully read extent.

A fixed sixteen-entry dependency budget exceeds the four current maximum unique values.
Overflow, failed reads, inconsistent repeated reads, and any ScalarOnly fallback remain
non-cacheable. Retirement and rebuild revoke certificates. Stable cells, per-site patch
counts, selective restoration, conservative protection failures and foreign edits retain
the prior lifecycle behavior.

RED: build/010/camera-cache-red.log records ten behavior assertion failures: unchanged
validation repeatedly decoded five routines, and newly accepted snapshots were decoded
again on the next observation. Compilation/instrumentation failures were corrected before
this behavioral RED was captured. HDE instrumentation is test-only: its unchanged vendor
object is compiled with a renamed export; the test executable provides the counted original
symbol and calls that export. No vendor or production instrumentation branch is added.

GREEN: build/010/camera-cache-green.log and build/010/camera-cache-asan.log. Four programs
pass in each run, including prior transaction/numerical matrix regressions. New behavior
checks cover 64 unchanged observations for each of five sites with zero extra decoder calls,
exact fresh code/dependency read counts, accepted code changes and renewed reuse, all sixteen
coefficient dependencies individually changed, cache-hidden code/coefficient read failures,
uncertified scalar fallback, dependency overflow and inconsistent observations. Existing
foreign operand/opcode/flow/coefficient and ownership/failure/rollback cases remain green.

ASan/UBSan now disable alignment instrumentation only for the separately built upstream
HDE object, whose x86 decoder intentionally reads unaligned values. All lifecycle C++
sources retain full alignment checking. Native Windows CI and QPC cost comparison remain
required for actual performance evidence.
