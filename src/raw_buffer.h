#pragma once
#include <cstddef>
#include <cstdint>
namespace mif {
struct BufferedMouse {
    std::uintptr_t device = 0;
    std::uint16_t flags = 0, buttons = 0;
    std::int16_t wheel = 0;
    std::uint8_t inputCode = 0; // Low byte of the wire header WPARAM.
    std::int32_t x = 0, y = 0;
};
using BufferedSink = void (*)(const BufferedMouse &, void *);
struct BatchResult {
    std::size_t processed = 0, nonMouse = 0;
    bool valid = true;
};
// Input must remain immutable until return; sink must not mutate its backing bytes.
BatchResult DecodeRawBuffer(const void *data, std::size_t bytes, std::size_t count, bool wow64,
                            BufferedSink sink, void *context) noexcept;
} // namespace mif
