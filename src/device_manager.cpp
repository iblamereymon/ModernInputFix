#include "device_manager.h"
#include <limits>
namespace mif {
std::uint32_t PhysicalDevices::Held() const noexcept {
    return held_;
}
void PhysicalDevices::SetHeld(Device& device, std::uint32_t held) noexcept {
    const auto changed = device.held ^ held;
    for (unsigned bit = 0; bit < 5; ++bit) {
        const std::uint32_t mask = 1u << bit;
        if (!(changed & mask)) continue;
        if (held & mask) { ++holders_[bit]; held_ |= mask; }
        else if (--holders_[bit] == 0) held_ &= ~mask;
    }
    device.held = held;
}
std::uint32_t PhysicalDevices::RetireButtonUps(std::uintptr_t id, std::uint16_t flags) noexcept {
    constexpr std::uint16_t buttonUps = 0x2aau; // RI_MOUSE_BUTTON_{1..5}_UP.
    if (!held_ || !(flags & buttonUps)) return 0;
    for (auto& d : devices_) {
        if (!d.used || d.id != id) continue;
        std::uint32_t held = d.held;
        for (unsigned bit = 0; bit < 5; ++bit)
            if (flags & (2u << (2 * bit))) held &= ~(1u << bit);
        const auto before = held_;
        SetHeld(d, held);
        return before & ~held_;
    }
    return 0;
}
void PhysicalDevices::ResetMotion() noexcept {
    for (auto &d : devices_)
        d.absolute = false;
}
void PhysicalDevices::ClearInput() noexcept {
    held_ = 0; holders_.fill(0);
    for (auto &d : devices_) {
        d.held = 0;
        d.absolute = false;
    }
}
bool PhysicalDevices::Arrive(std::uintptr_t id, bool& duplicate) noexcept {
    duplicate = false;
    for (const auto& device : devices_)
        if (device.used && device.id == id) { duplicate = true; return true; }
    for (auto& device : devices_)
        if (!device.used) { device.used = true; device.id = id; return true; }
    return false;
}
bool PhysicalDevices::Remove(std::uintptr_t id, std::size_t &index) noexcept {
    for (std::size_t i = 0; i < capacity; ++i)
        if (devices_[i].used && devices_[i].id == id) {
            SetHeld(devices_[i], 0);
            if(cached_==i)cached_=capacity;
            devices_[i] = {};
            index = i;
            return true;
        }
    return false;
}
PhysicalReport PhysicalDevices::Update(std::uintptr_t id, bool absolute, bool virtualDesktop,
                                       std::int32_t x, std::int32_t y, std::uint16_t buttons,
                                       std::int16_t wheel, std::int32_t width,
                                       std::int32_t height) noexcept {
    PhysicalReport result;
    // Remove invalidates cached_ before a slot can be reused; no second used
    // check is needed on this capture-thread-owned cache hit.
    std::size_t index = cached_<capacity && devices_[cached_].id==id?cached_:capacity;
    if(index==capacity)for (std::size_t i = 0; i < capacity; ++i)
        if (devices_[i].used && devices_[i].id == id) {
            index = i;
            break;
        }
    if (index == capacity)
        for (std::size_t i = 0; i < capacity; ++i)
            if (!devices_[i].used) {
                index = i;
                devices_[i].used = true;
                devices_[i].id = id;
                break;
            }
    if (index == capacity)
        return result;
    cached_=index;
    auto &d = devices_[index];
    result.device = index;
    result.accepted = true;
    if (absolute) {
        if (x < 0 || x > 65535 || y < 0 || y > 65535 || width <= 0 || height <= 0) {
            d.absolute = false;
            result.accepted = false;
            return result;
        }
        const auto px =
            static_cast<std::int32_t>(static_cast<std::int64_t>(x) * (width - 1) / 65535);
        const auto py =
            static_cast<std::int32_t>(static_cast<std::int64_t>(y) * (height - 1) / 65535);
        if (d.absolute && d.virtualDesktop == virtualDesktop && d.width == width &&
            d.height == height) {
            result.x = px - d.x;
            result.y = py - d.y;
        }
        d.x = px;
        d.y = py;
        d.width = width;
        d.height = height;
        d.virtualDesktop = virtualDesktop;
        d.absolute = true;
    } else {
        d.absolute = false;
        result.x = x;
        result.y = y;
    }
    result.held = held_;
    // Relative motion without button/wheel transitions is the high-frequency
    // case. Preserve other devices' held state without visiting five bit pairs.
    if(!buttons)return result;
    result.legacyFlags = static_cast<std::uint16_t>(buttons & 0x0c00u);
    for (unsigned bit = 0; bit < 5; ++bit) {
        const auto down = static_cast<std::uint16_t>(1u << (bit * 2));
        const auto up = static_cast<std::uint16_t>(2u << (bit * 2));
        const std::uint32_t mask = 1u << bit;
        if (buttons & down) {
            if (!(Held() & mask))
                result.legacyFlags |= down;
            SetHeld(d, d.held | mask);
            result.pressed |= mask;
        }
        if (buttons & up) {
            SetHeld(d, d.held & ~mask);
            if (!(Held() & mask))
                result.legacyFlags |= up;
        }
    }
    result.held = Held();
    if (buttons & 0x400u)
        result.wheel = wheel;
    if (buttons & 0x800u)
        result.horizontalWheel = wheel;
    return result;
}
} // namespace mif
