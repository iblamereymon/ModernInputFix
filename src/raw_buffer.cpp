#include "raw_buffer.h"
#include <cstring>
namespace mif {
namespace {
template <class T> T Read(const unsigned char *data, std::size_t offset) {
    T v{};
    std::memcpy(&v, data + offset, sizeof(v));
    return v;
}
} // namespace
BatchResult DecodeRawBuffer(const void *input, std::size_t bytes, std::size_t count, bool wow64,
                            BufferedSink sink, void *context) noexcept {
    BatchResult result;
    if ((!input && bytes) || count > bytes / 16) {
        result.valid = false;
        return result;
    }
    const auto *data = static_cast<const unsigned char *>(input);
    const std::size_t header = wow64 ? 24u : 16u, alignment = wow64 ? 8u : 4u;
    std::size_t offset = 0;
    // Validate the whole batch before emitting anything: malformed trailing records
    // must not cause a prefix to be replayed by an error recovery path.
    for (std::size_t i = 0; i < count; ++i) {
        if (offset > bytes || bytes - offset < header) {
            result.valid = false; return result;
        }
        const auto* p = data + offset;
        const auto type = Read<std::uint32_t>(p, 0), size = Read<std::uint32_t>(p, 4);
        if (size < header || size > bytes - offset || (type == 0 && size < header + 24)) {
            result.valid = false; return result;
        }
        // The final packet needs no trailing alignment bytes. Avoid size_t
        // wrap on x86 even when a caller supplies a nearly 4 GiB extent.
        if (i + 1 < count) {
            const std::size_t padding = (alignment - (size & (alignment - 1))) & (alignment - 1);
            if (padding > bytes - offset - size) { result.valid = false; return result; }
            offset += size + padding;
        }
    }
    // The capture-owned storage is unchanged between passes. Bounds are already
    // established for every packet, so emission does not repeat validation.
    offset = 0;
    for (std::size_t i = 0; i < count; ++i) {
        const auto* p = data + offset;
        const auto type = Read<std::uint32_t>(p, 0), size = Read<std::uint32_t>(p, 4);
        if (type == 0) {
            BufferedMouse m;
            m.device = Read<std::uint32_t>(p, 8);
            // WOW64 buffered input uses the native 64-bit header; only the
            // low byte of WPARAM carries the Win32 raw input code.
            m.inputCode = p[wow64 ? 16u : 12u];
            m.flags = Read<std::uint16_t>(p, header);
            m.buttons = Read<std::uint16_t>(p, header + 4);
            m.wheel = Read<std::int16_t>(p, header + 6);
            m.x = Read<std::int32_t>(p, header + 12);
            m.y = Read<std::int32_t>(p, header + 16);
            if (sink) sink(m, context);
            ++result.processed;
        } else ++result.nonMouse;
        if (i + 1 < count) offset += static_cast<std::size_t>(size) +
            ((alignment - (size & (alignment - 1))) & (alignment - 1));
    }
    return result;
}
} // namespace mif
