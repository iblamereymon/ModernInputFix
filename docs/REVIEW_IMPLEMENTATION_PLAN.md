> Historical snapshot. Current 0.3.0-dev status: [FINAL_REVIEW_PT-BR](FINAL_REVIEW_PT-BR.md), [FEATURE_STATUS](FEATURE_STATUS.md) and [TEST_PLAN](TEST_PLAN.md). Earlier results below remain attached to their original source/build.

# Input integrity review — implementation plan

Authorized scope: review current project, identify omissions and improve proven errors. Existing
master specification requires coherent motion, safe slots/notifications, reset/focus hygiene and
correct Windows input cleanup. This is incremental Core maintenance, not all remaining features.

## Decisions and alternatives

- Use one short exclusive SRW critical section per consumer slot to commit a complete report,
  consume a snapshot and publish/reset/release its lifecycle. Compared with packed x86 CAS,
  SRW keeps X/Y/wheel/buttons/lifetime in one auditable transaction. SPSC is unsuitable because
  consumers can be multiple threads/devices and reset/registration are additional writers.
  No allocations, disk access, sleeps, callbacks or waiting on events inside packet accumulation.
  This does introduce lock contention (SRW fairness/latency is not guaranteed); measure Windows tail latency before qualification.
- Store movement backlog as signed 64-bit values under that lock. Return LONG-sized chunks and
  retain remainders; detect/saturate at the finite 64-bit storage boundary with diagnostics.
  Never silently wrap or claim mathematically unlimited lossless storage.
- Duplicate notification handles once per consumer registration. Signal/replace/close under its
  slot lock; invalid registration must preserve the preceding valid event. Do not publish before
  DirectInput accepts a registration. Slot release cannot clear another consumer's event.
- Reset held/latch/motion together. On observed foreground loss flush all slots and absolute
  position history; do not manufacture presses on restoration. Preserve existing process focus
  policy/cooperative behavior; full focus/clip redesign remains a separate phase.
- Route manually drained WM_INPUT through DefWindowProc after reading, validate complete mouse
  payload sizes and limit each drain to 256 messages so control messages can run.
- Document SensFix, buffered Raw Input/WOW64 experiments, DPI, hot plug/per-physical-device state,
  COM A/W/buffering/cooperation and real-game qualification as missing rather than enabling stubs.

## Ordered steps and acceptance

1. Preserve compiled 0.1.0-dev source/history; reproduce all six existing known failures.
2. Add regressions for coherent diagonal reads, reset/reuse, LONG overflow conservation, per-slot
   notification ownership/failure/lifetime, focus discard, WM_INPUT cleanup and malformed payloads.
   Observe failures against actual current raw source before edits.
3. Implement slot transaction/backlog/reset fixes; compare conservation and latch behavior.
4. Implement isolated owned notification events and checked proxy call; validate no late signals
   after unregister returns, no cross-consumer clearing, no per-packet duplication/allocation.
5. Implement message cleanup, packet size validation, bounded drain; retain original fallback.
6. Run host regression suites, real-thread synthetic tests, sanitizers where available, original
   baseline hash verification, then genuine CMake Release Windows x86 compilation and PE inspection.
7. Review the full diff; update feature-gap matrix, technical report and development version.
   Deliver updated source, actual ASI, notices and fresh evidence. Do not claim Windows/game tests.

Acceptance: all six original reproductions and new source regressions pass; no unexpected host
failures, unchanged vendor/license baseline, zero compile diagnostics in the actual clean x86
Release build. No new runtime dependency. Remaining untested Windows/COM/game cases are explicit.
