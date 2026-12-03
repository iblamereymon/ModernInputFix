# Independent review — 0.10.0-dev

Review of current branch sources by integration_review agent, 2026-12-03. No tests run by reviewer. Source inspection covered camera lifecycle/transactions, clock conversion/callers, foreground policy, deferred SRW telemetry and native benchmark ABI bridge.

Important findings corrected before delivery: unknown opcode could change instruction geometry, so matching DWORD alone must never authorize restoration; final implementation preserves those bytes, retains residual cells and revokes coverage. The shared CSV verifier originally assumed1-based clock samples; actual clock fixture is0-based, corrected after full-run rejection and then rerun successfully.

Final source review: no remaining Important/Critical findings. Declined to judge MSVC runtime, measured benchmark outcomes, native contention or GTA/SA-MP/open.mp without actual execution. These are explicitly distinct runtime gates, not presumed approvals.

Targeted review after native bootstrap change4f4d4b7: no Important/Critical findings. Reviewed exact mapping ownership, newly created child scope, nonce/PID validation, bounded wait/termination, failure propagation and descriptive three-version comparison. Native reservation success and MSVC execution remain CI gates. No tests run by reviewer.

Targeted review of exact certificate optimization: no Important/Critical findings. Fresh code, installed operands/opcodes and all captured coefficient bits remain checked; failed reads, changed observations and retirement/rebuild invalidate. Scalar-only/incomplete/inconsistent/overflowing sets are never cached. Native cost reduction remains a runtime gate. No tests run by reviewer.
