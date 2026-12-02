// Portable decoder microbenchmark. No Windows APIs, timed hardware or game loop.
#include "raw_buffer.h"
#include <array>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <cstdint>
struct Totals {
    std::int64_t x = 0, y = 0;
    unsigned events = 0;
};
static void Consume(const mif::BufferedMouse &m, void *c) {
    auto &t = *static_cast<Totals *>(c);
    t.x += m.x;
    t.y += m.y;
    ++t.events;
}
int main() {
    alignas(8) std::array<unsigned char, 48 * 64> records{};
    const unsigned size = 48;
    const int x = 1, y = -1;
    for (unsigned i = 0; i < 64; ++i) {
        auto *p = records.data() + size * i;
        std::memcpy(p + 4, &size, 4);
        std::memcpy(p + 36, &x, 4);
        std::memcpy(p + 40, &y, 4);
    }
    std::puts(
        "model_rate,events,decoder_batch_size,decoder_calls,wall_ns,ns_per_event,sum_x,sum_y");
    for (unsigned rate : {125u, 500u, 1000u, 2000u, 4000u, 8000u, 16000u})
        for (unsigned batch : {1u, 64u}) {
            const unsigned events = rate * 100;
            Totals totals;
            unsigned calls = 0;
            const auto start = std::chrono::steady_clock::now();
            for (unsigned i = 0; i < events;) {
                const unsigned count = (events - i < batch ? events - i : batch);
                const auto result = mif::DecodeRawBuffer(records.data(), size * count, count, true,
                                                         Consume, &totals);
                if (!result.valid)
                    return 1;
                ++calls;
                i += count;
            }
            const auto ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
                                std::chrono::steady_clock::now() - start)
                                .count();
            if (totals.events != events || totals.x != events ||
                totals.y != -static_cast<std::int64_t>(events))
                return 1;
            std::printf("%u,%u,%u,%u,%lld,%.3f,%lld,%lld\n", rate, events, batch, calls,
                        static_cast<long long>(ns), static_cast<double>(ns) / events,
                        static_cast<long long>(totals.x), static_cast<long long>(totals.y));
        }
}
