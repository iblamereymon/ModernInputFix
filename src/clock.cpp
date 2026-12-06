#include "clock.h"
#include <atomic>
#include <limits>

namespace inputclock {
namespace {

std::atomic<LONGLONG> g_ticksPerSecond{0};
constexpr ULONGLONG kMicrosPerSecond=1000000;

// Exact floor(remainder * 1,000,000 / frequency), including theoretical QPC
// frequencies too large for the intermediate product. Real QPC frequencies
// take the single-division fast path.
ULONGLONG FractionMicros(ULONGLONG remainder,ULONGLONG frequency) {
    if(remainder<=(std::numeric_limits<ULONGLONG>::max)()/kMicrosPerSecond)
        return remainder*kMicrosPerSecond/frequency;
    ULONGLONG quotient=0,residual=0;
    for(unsigned bit=1u<<19;bit;bit>>=1){
        quotient*=2;residual*=2; // frequency <= LLONG_MAX, so doubling fits.
        if(residual>=frequency){residual-=frequency;++quotient;}
        if(kMicrosPerSecond&bit){
            if(residual>=frequency-remainder){residual-=frequency-remainder;++quotient;}
            else residual+=remainder;
        }
    }
    return quotient;
}
LONGLONG DurationMicros(LONGLONG start,LONGLONG end,LONGLONG frequency) noexcept {
    const bool negative=end<start;
    // Unsigned subtraction also represents differences exceeding LLONG_MAX.
    const auto elapsed=negative?static_cast<ULONGLONG>(start)-static_cast<ULONGLONG>(end):
                                static_cast<ULONGLONG>(end)-static_cast<ULONGLONG>(start);
    const auto maximum=static_cast<ULONGLONG>((std::numeric_limits<LONGLONG>::max)());
    const auto ticksPerSecond=static_cast<ULONGLONG>(frequency);
    // Normal intervals fit the direct product: one division is exact and
    // avoids quotient/remainder conversion of the seconds separately.
    if(elapsed<=maximum/kMicrosPerSecond){
        const auto micros=static_cast<LONGLONG>(elapsed*kMicrosPerSecond/ticksPerSecond);
        return negative?-micros:micros;
    }
    const auto limit=maximum+(negative?1u:0u);
    const auto seconds=elapsed/ticksPerSecond;
    const auto saturated=negative?(std::numeric_limits<LONGLONG>::min)():(std::numeric_limits<LONGLONG>::max)();
    if(seconds>limit/kMicrosPerSecond)return saturated;
    const auto whole=seconds*kMicrosPerSecond;
    const auto fraction=FractionMicros(elapsed%ticksPerSecond,ticksPerSecond);
    if(fraction>limit-whole)return saturated;
    const auto micros=whole+fraction;
    if(negative&&micros==maximum+1)return saturated;
    return negative?-static_cast<LONGLONG>(micros):static_cast<LONGLONG>(micros);
}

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
    // Zero is the existing "no starting timestamp" sentinel at every caller.
    // Acquisition does not convert the system uptime to a discarded duration.
    if(!ticks)return 0;
    return DurationMicros(ticks,counter.QuadPart,frequency);
}

LONGLONG MicrosBetween(LONGLONG start,LONGLONG end) noexcept {
    if(!start||!end||end<start)return -1;
    const auto frequency=g_ticksPerSecond.load(std::memory_order_acquire);
    return frequency>0?DurationMicros(start,end,frequency):-1;
}

} // namespace inputclock
