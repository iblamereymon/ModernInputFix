#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <climits>
namespace mif {
// Fixed memory, cumulative telemetry. Live snapshots are approximate across fields;
// quiescent snapshots have exact count/sum/max unless the 32-bit sum saturated.
struct LatencySnapshot {
    std::array<unsigned,33> bins{};
    std::uint64_t count=0;
    unsigned sumUs=0,maximumUs=0;
    bool sumSaturated=false;
    unsigned PercentileUpper(unsigned percent) const noexcept {
        return percent>100?0:PercentileUpperPermille(percent*10);
    }
    unsigned PercentileUpperPermille(unsigned permille) const noexcept {
        if(!count || !permille || permille>1000)return 0;
        const auto target=(count/1000)*permille+((count%1000)*permille+999)/1000;
        std::uint64_t n=0;
        for(unsigned i=0;i<bins.size();++i){
            n+=bins[i];
            if(n>=target)return i==0?0:i>=32?UINT_MAX:(1u<<i)-1;
        }
        return UINT_MAX;
    }
};
class LatencyHistogram {
    std::array<std::atomic<unsigned>,33> bins_{};
    std::atomic<unsigned> sum_{0},maximum_{0};
    static void Add(std::atomic<unsigned>& counter,unsigned amount) noexcept {
        unsigned old=counter.load(std::memory_order_relaxed);
        while(old!=UINT_MAX){const unsigned next=amount>UINT_MAX-old?UINT_MAX:old+amount;
            if(counter.compare_exchange_weak(old,next,std::memory_order_relaxed))break;}
    }
public:
    void Record(unsigned micros) noexcept {
        unsigned bin=0;
        for(unsigned v=micros;v;v>>=1)++bin;
        Add(bins_[bin],1);Add(sum_,micros);
        unsigned old=maximum_.load(std::memory_order_relaxed);
        while(old<micros&&!maximum_.compare_exchange_weak(old,micros,std::memory_order_relaxed)){}
    }
    LatencySnapshot Snapshot() const noexcept {
        LatencySnapshot s;
        for(unsigned i=0;i<bins_.size();++i){s.bins[i]=bins_[i].load(std::memory_order_relaxed);s.count+=s.bins[i];}
        s.sumUs=sum_.load(std::memory_order_relaxed);s.maximumUs=maximum_.load(std::memory_order_relaxed);s.sumSaturated=s.sumUs==UINT_MAX;
        return s;
    }
};
enum class LatencyMetric : unsigned { CaptureProcessing, BufferedDecode, AccumulatorLockWait, OldestInputAge, NewestInputAge, OldestPublicationAge, DirectInputRead, RawBurst, Count };
inline const char* LatencyName(LatencyMetric m) noexcept {
    switch(m){
        case LatencyMetric::CaptureProcessing:return "capture_processing";
        case LatencyMetric::BufferedDecode:return "buffered_decode_and_publish";
        case LatencyMetric::AccumulatorLockWait:return "accumulator_lock_wait";
        case LatencyMetric::OldestInputAge:return "oldest_capture_entry_age";
        case LatencyMetric::NewestInputAge:return "newest_capture_entry_age";
        case LatencyMetric::OldestPublicationAge:return "oldest_before_unlock_publication_age";
        case LatencyMetric::DirectInputRead:return "directinput_get_device_state";
        case LatencyMetric::RawBurst:return "raw_burst";
        case LatencyMetric::Count:break;
    }return "unknown";
}
inline LatencyHistogram latencyHistograms[static_cast<unsigned>(LatencyMetric::Count)];
inline LatencyHistogram& InputLatency(LatencyMetric m) noexcept {return latencyHistograms[static_cast<unsigned>(m)];}
} // namespace mif
