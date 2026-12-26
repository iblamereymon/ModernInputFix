#pragma once
#include "clock.h"
#include "latency_metrics.h"
#include "logger.h"
namespace mif {
inline LONGLONG InputTimestamp() noexcept {
    LONGLONG now=0;
    // Zero requests only the counter; the duration result is intentionally absent.
    if(LatencyStatisticsEnabled())inputclock::MicrosSince(0,&now);
    return now;
}
inline void RecordInputElapsed(LatencyMetric metric,LONGLONG elapsed) noexcept {
    if(elapsed>=0&&LatencyStatisticsEnabled()) {
        const bool clipped = elapsed > UINT_MAX;
        InputLatency(metric).Record(clipped ? UINT_MAX : static_cast<unsigned>(elapsed), clipped);
    }
}
inline void RecordInputDuration(LatencyMetric metric,LONGLONG start) noexcept {
    if(!start||!LatencyStatisticsEnabled())return;
    LONGLONG now=0;
    const auto elapsed=inputclock::MicrosSince(start,&now);
    if(now&&now>=start)RecordInputElapsed(metric,elapsed);
}
inline void RecordInputDuration(LatencyMetric metric,LONGLONG start,LONGLONG end) noexcept {
    if(start&&end&&LatencyStatisticsEnabled())
        RecordInputElapsed(metric,inputclock::MicrosBetween(start,end));
}
class InputTimingScope {
    LatencyMetric metric_;LONGLONG started_;
public:
    explicit InputTimingScope(LatencyMetric metric) noexcept:metric_(metric),started_(InputTimestamp()){}
    ~InputTimingScope(){RecordInputDuration(metric_,started_);}
    LONGLONG Started() const noexcept {return started_;}
    InputTimingScope(const InputTimingScope&)=delete;
    InputTimingScope& operator=(const InputTimingScope&)=delete;
};
} // namespace mif
