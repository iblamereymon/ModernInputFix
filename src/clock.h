#pragma once

#include <windows.h>

namespace inputclock {

// Reads the performance counter frequency. Called once before any
// MicrosSince.
void Initialize();

// Stores the current counter in `now`. With ticks == 0, only acquires the
// timestamp and returns 0; zero is the no-start sentinel, not elapsed uptime.
// Otherwise returns microseconds since `ticks`, truncated toward zero and
// saturated to LONGLONG limits. Returns -1 on unavailable frequency/QPC,
// leaving `now` unchanged. `now` must point to writable storage.
LONGLONG MicrosSince(LONGLONG ticks, LONGLONG* now);

// Converts a captured interval using the published frequency without reading
// QPC. Zero stamps, backward time and unavailable frequency return -1.
// Valid elapsed microseconds are truncated and saturate at LONGLONG_MAX.
LONGLONG MicrosBetween(LONGLONG start, LONGLONG end) noexcept;

} // namespace inputclock
