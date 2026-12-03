Task 1 — consumer admission epochs

Root cause: the receiving bitmap is advisory. After a report selected a slot,
release/acquire, disable/enable, Reset, or focus flush could finish before its
slot lock. active/receiving both became true again, so old XY/wheel/buttons and
notification-pending were written into the replacement epoch. The old test
paused only after acquiring the lock and could not exercise this schedule.

Linearization: AccumulateMouse's first atomic load admits a report at stamp E,
before foreground checking, device decoding and the receiving-mask load.
ClearState advances the monotonic clock while holding its slot lock, recording
stamp S as that slot's lifecycle boundary. Under the same lock, publication is
allowed only for active receiving slots with S <= E. This rejects changed slots
even when reuse precedes the mask load or occurs while an earlier consumer delays
the loop. Unchanged consumers keep the report. All fields and notification state
remain covered by the original slot transaction; handles never escape its lock.
The clock saturates at UINT64_MAX, requests capture fallback, and rejects further
admissions; lifecycle calls cannot wrap/ABA. Every ClearState path participates,
including repeated SetConsumerEnabled(true) and focus flush.

Cost: one lock-free atomic64 acquire load and max check per report; one uint64
comparison per selected slot. Only lifecycle paths perform global CAS increments.
No new lock, allocation, queue, replay, or unbounded memory. One global uint64 plus
one uint64 per slot; host compile checks sizeof(Accumulator) stays 384 bytes before
and after, because existing cache-line padding absorbs the field. Native Win32
layout and MSVC lowering remain Windows CI gates. A static_assert requires
std::atomic<uint64_t>::is_always_lock_free. GCC -m32 -march=i686 primitive probe
passes, lowering the load to fildq/fistpq and lifecycle CAS to lock cmpxchg8b.
Full GCC std::atomic IA32 probe is unavailable due missing multilib C++ headers;
this primitive probe is not native Windows ABI evidence. Real latency/hardware
measurements are separate from the host integration benchmark.

RED: all five lifecycle transitions fail against unchanged production for both
target-slot and earlier-slot pre-lock pauses (10 schedules). Logs task1-red-*.log.
A late-admission mutation fails the pre-decode registration-boundary schedule;
a wrapping fetch_add implementation fails fallback at epoch exhaustion.
GREEN: final integrity runner includes those schedules, actual samples/events,
unaffected-consumer delivery, fresh-epoch delivery, exhausted clock, and 40k
concurrent diagonal reports across four consumers. Source/P1/feature and integrity
mutations passed. Address/UB and ThreadSanitizer harnesses passed; final refreshed
runs also include the pre-decode schedule. No claim of native Windows/game
qualification or measured hardware performance.
