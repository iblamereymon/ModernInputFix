#include "device_manager.h"
#include "raw_buffer.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <array>
static void check(bool ok, const char *why) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", why);
        std::exit(1);
    }
}
static unsigned seen = 0;
static int total = 0;
static void Sink(const mif::BufferedMouse &m, void *) {
    ++seen;
    total += m.x;
}
int main() {
    mif::PhysicalDevices devices;
    auto a = devices.Update(1, false, false, 3, 4, 1, 0, 1920, 1080);
    check(a.pressed == 1 && a.held == 1, "first physical press");
    auto b = devices.Update(2, false, false, 0, 0, 1, 0, 1920, 1080);
    check(b.held == 1, "second physical press");
    a = devices.Update(1, false, false, 0, 0, 2, 0, 1920, 1080);
    check(a.held == 1 && (a.legacyFlags & 2) == 0, "one mouse release must not release another");
    std::size_t index = 0;
    check(devices.Remove(2, index) && devices.Held() == 0, "remove only remaining held device");
    a = devices.Update(1, true, false, 1000, 1000, 0, 0, 1920, 1080);
    check(a.x == 0 && a.y == 0, "first absolute baseline");
    b = devices.Update(2, true, false, 60000, 60000, 0, 0, 1920, 1080);
    check(b.x == 0 && b.y == 0, "absolute baselines isolated");
    a = devices.Update(1, true, false, 2000, 2000, 0, 0, 1920, 1080);
    check(a.x > 0 && a.x < 100, "absolute delta preserves own history");
    devices.ClearInput();
    a = devices.Update(1, true, false, 60000, 60000, 0, 0, 1920, 1080);
    check(a.x == 0, "focus epoch resets absolute baseline");
    for (bool wow64 : {false, true}) {
        alignas(8) std::array<unsigned char, 96> buffer{};
        const unsigned header = wow64 ? 24 : 16, size = header + 24;
        for (unsigned i = 0; i < 2; ++i) {
            auto *p = buffer.data() + i * size;
            std::memcpy(p + 4, &size, 4);
            const int x = 7;
            std::memcpy(p + header + 12, &x, 4);
        }
        seen = 0;
        total = 0;
        auto result = mif::DecodeRawBuffer(buffer.data(), size * 2, 2, wow64, Sink, nullptr);
        check(result.valid && seen == 2 && total == 14, "native/WOW64 batch order and movement");
        const unsigned malformed = 1;
        std::memcpy(buffer.data() + size + 4, &malformed, 4);
        seen = 0;
        result = mif::DecodeRawBuffer(buffer.data(), size * 2, 2, wow64, Sink, nullptr);
        check(!result.valid && seen == 0, "malformed suffix cannot partially emit batch");
    }
    std::puts(
        "PASS: physical-device ownership, absolute epochs and native/WOW64 bounded batch decoding");
}
