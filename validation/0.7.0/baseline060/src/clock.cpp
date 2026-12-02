#include "clock.h"
#include <atomic>

namespace inputclock {
namespace {

std::atomic<LONGLONG> g_ticksPerSecond{0};

} // namespace

void Initialize() {
    LARGE_INTEGER frequency = {};
    g_ticksPerSecond.store(QueryPerformanceFrequency(&frequency) ? frequency.QuadPart : 0,std::memory_order_release);
}

LONGLONG MicrosSince(LONGLONG ticks, LONGLONG* now) {
    LARGE_INTEGER counter = {};
    const auto frequency=g_ticksPerSecond.load(std::memory_order_acquire);
    if (frequency<=0 || !QueryPerformanceCounter(&counter)) {
        return -1;
    }
    *now = counter.QuadPart;
    // Whole seconds and the remainder are converted apart: multiplying the
    // full difference by a million overflows once it spans about ten days of
    // a 10 MHz counter, and a zero `ticks` spans the whole system uptime.
    LONGLONG elapsed = counter.QuadPart - ticks;
    return elapsed / frequency * 1000000 +
           elapsed % frequency * 1000000 / frequency;
}

} // namespace inputclock
