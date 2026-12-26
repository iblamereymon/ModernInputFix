#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <climits>
#include <limits>
namespace mif {
// Fixed memory, cumulative telemetry. Live snapshots are approximate across fields;
// quiescent snapshots have exact count and sum until their respective counters lose units.
struct LatencySnapshot {
    std::array<unsigned,33> bins{};
    std::uint64_t count=0;
    unsigned sumUs=0,maximumUs=0;
    bool sumSaturated=false,binsSaturated=false,maxLowerBound=false;
    bool MeanAvailable() const noexcept { return count!=0&&!sumSaturated&&!binsSaturated; }
    bool PercentilesAvailable() const noexcept { return count!=0&&!binsSaturated&&!maxLowerBound; }
    bool Percentile999Available() const noexcept { return count>=1000&&PercentilesAvailable(); }
    unsigned PercentileUpper(unsigned percent) const noexcept {
        return percent>100?0:PercentileUpperPermille(percent*10);
    }
    unsigned PercentileUpperPermille(unsigned permille) const noexcept {
        if(!PercentilesAvailable() || !permille || permille>1000)return 0;
        const auto target=(count/1000)*permille+((count%1000)*permille+999)/1000;
        std::uint64_t n=0;
        for(unsigned i=0;i<bins.size();++i){
            n+=bins[i];
            if(n>=target)return i==0?0:i>=32?UINT_MAX:(1u<<i)-1;
        }
        return UINT_MAX;
    }
};
namespace detail {
// Returns true only when this add loses units. Exact capacity is representable.
template<typename Counter>
bool SaturatingAdd(std::atomic<Counter>& counter,unsigned amount) noexcept {
    if(!amount)return false;
    constexpr unsigned capacity=(std::numeric_limits<Counter>::max)();
    Counter old=counter.load(std::memory_order_relaxed);
    while(old!=capacity){
        const bool lost=amount>capacity-old;
        const auto next=static_cast<Counter>(lost?capacity:old+amount);
        if(counter.compare_exchange_weak(old,next,std::memory_order_relaxed))return lost;
    }
    return true;
}
template<typename Counter>
class BasicLatencyHistogram {
    static constexpr unsigned kBinLoss=1u,kSumLoss=2u,kValueLoss=4u;
    // Explicit initialization also covers default-constructed C++17 atomics.
    std::array<std::atomic<Counter>,33> bins_{};
    std::atomic<Counter> sum_{0};
    std::atomic<unsigned> maximum_{0},loss_{0};
public:
    BasicLatencyHistogram() noexcept {
        for(auto& bin:bins_)std::atomic_init(&bin,Counter{0});
    }
    // clipped distinguishes a real UINT_MAX from a duration above that bound.
    void Record(unsigned micros, bool clipped=false) noexcept {
        unsigned bin=0;
        for(unsigned v=micros;v;v>>=1)++bin;
        const unsigned binLoss=SaturatingAdd(bins_[bin],1)?kBinLoss:0;
        const unsigned sumLoss=SaturatingAdd(sum_,micros)?kSumLoss:0;
        const unsigned lost=binLoss|sumLoss|(clipped ? (kValueLoss|kSumLoss) : 0);
        if(lost&&(loss_.load(std::memory_order_relaxed)&lost)!=lost)
            loss_.fetch_or(lost,std::memory_order_relaxed);
        unsigned old=maximum_.load(std::memory_order_relaxed);
        while(old<micros&&!maximum_.compare_exchange_weak(old,micros,std::memory_order_relaxed)){}
    }
    LatencySnapshot Snapshot() const noexcept {
        LatencySnapshot s;
        for(unsigned i=0;i<bins_.size();++i){s.bins[i]=bins_[i].load(std::memory_order_relaxed);s.count+=s.bins[i];}
        s.sumUs=sum_.load(std::memory_order_relaxed);
        s.maximumUs=maximum_.load(std::memory_order_relaxed);
        const unsigned lost=loss_.load(std::memory_order_relaxed);
        s.binsSaturated=(lost&kBinLoss)!=0;
        s.sumSaturated=(lost&kSumLoss)!=0;
        s.maxLowerBound=(lost&kValueLoss)!=0;
        return s;
    }
};
} // namespace detail
using LatencyHistogram=detail::BasicLatencyHistogram<unsigned>;
static_assert(std::numeric_limits<unsigned>::digits==32&&std::atomic<unsigned>::is_always_lock_free);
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
