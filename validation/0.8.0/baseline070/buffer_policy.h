#pragma once
#include <cstddef>
#include <cstdint>
namespace mif {
constexpr std::size_t kInitialRawBuffer=4096,kMaximumRawBuffer=65536;
// pcbSize on WOW64 is not a byte capacity: the documented query multiplier is 8.
// Returning zero declines growth, leaving the caller to select individual reads.
inline std::size_t NextBufferCapacity(std::size_t current,std::size_t required,bool wow64) noexcept {
    if(current>=kMaximumRawBuffer || required>kMaximumRawBuffer/(wow64?8u:1u))return 0;
    required*=wow64?8u:1u;
    auto next=current<kInitialRawBuffer?kInitialRawBuffer:current*2;
    while(next<required && next<kMaximumRawBuffer)next*=2;
    return next<=kMaximumRawBuffer?next:0;
}
class DrainBudget {
    unsigned limit_=4;
public:
    unsigned BatchLimit() const noexcept {return limit_;}
    bool ShouldYield(unsigned completed,std::int64_t elapsed,bool lowLatency)const noexcept {
        return completed>=limit_ || (elapsed>=0 && elapsed>=(lowLatency?250:1000));
    }
    void Finish(bool backlog)noexcept {limit_=backlog?(limit_<16?limit_*2:16):4;}
};
} // namespace mif
