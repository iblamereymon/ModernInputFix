#pragma once
#include <atomic>
namespace mif {
enum class HookState { Dormant, Created, Enabled, Failed };
struct HookSlot {
    std::atomic<HookState> state{HookState::Dormant};
    std::atomic<void*> trampoline{nullptr};
    void* target=nullptr; // Coordination mutex protects writes; immutable after Enabled.
};
bool InstallHook(HookSlot& slot,void* target,void* detour) noexcept;
}
