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
    for (unsigned pass = 0; pass < 2; ++pass) {
        offset = 0;
        for (std::size_t i = 0; i < count; ++i) {
            if (offset > bytes || bytes - offset < header) {
                result.valid = false;
                return result;
            }
            const auto *p = data + offset;
            const auto type = Read<std::uint32_t>(p, 0), size = Read<std::uint32_t>(p, 4);
            if (size < header || size > bytes - offset || (type == 0 && size < header + 24)) {
                result.valid = false;
                return result;
            }
            if (pass == 1) {
                if (type == 0) {
                    BufferedMouse m;
                    m.device = Read<std::uint32_t>(p, 8);
                    m.flags = Read<std::uint16_t>(p, header);
                    m.buttons = Read<std::uint16_t>(p, header + 4);
                    m.wheel = Read<std::int16_t>(p, header + 6);
                    m.x = Read<std::int32_t>(p, header + 12);
                    m.y = Read<std::int32_t>(p, header + 16);
                    if (sink)
                        sink(m, context);
                    ++result.processed;
                } else
                    ++result.nonMouse;
            }
            const std::size_t stride =
                (static_cast<std::size_t>(size) + alignment - 1) & ~(alignment - 1);
            if (i + 1 < count && stride > bytes - offset) {
                result.valid = false;
                return result;
            }
            offset += stride;
        }
    }
    return result;
}
} // namespace mif
