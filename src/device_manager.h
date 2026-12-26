#pragma once
#include <array>
#include <cstdint>
#include <cstddef>
namespace mif {
struct PhysicalReport {
    std::int32_t x = 0, y = 0, wheel = 0, horizontalWheel = 0;
    std::uint32_t held = 0, pressed = 0;
    std::uint16_t legacyFlags = 0;
    std::size_t device = 0;
    bool accepted = false;
};
class PhysicalDevices {
  public:
    static constexpr std::size_t capacity = 64;
    PhysicalReport Update(std::uintptr_t id, bool absolute, bool virtualDesktop, std::int32_t x,
                          std::int32_t y, std::uint16_t buttons, std::int16_t wheel,
                          std::int32_t width, std::int32_t height) noexcept;
    bool Arrive(std::uintptr_t id, bool& duplicate) noexcept;
    bool Remove(std::uintptr_t id, std::size_t &index) noexcept;
    // Retire genuine UPs from a known source without accepting motion, presses
    // or new devices. Returns only buttons no longer held by any device.
    std::uint32_t RetireButtonUps(std::uintptr_t id, std::uint16_t flags) noexcept;
    void ClearInput() noexcept;
    void ResetMotion() noexcept;
    std::uint32_t Held() const noexcept;

  private:
    struct Device {
        std::uintptr_t id = 0;
        bool used = false, absolute = false, virtualDesktop = false;
        std::int32_t x = 0, y = 0, width = 0, height = 0;
        std::uint32_t held = 0;
    };
    // Capture-thread owned; only actual button transitions update these.
    void SetHeld(Device& device, std::uint32_t held) noexcept;
    std::array<unsigned, 5> holders_{};
    std::uint32_t held_ = 0;
    std::array<Device, capacity> devices_{};
    std::size_t cached_=capacity;
};
} // namespace mif
