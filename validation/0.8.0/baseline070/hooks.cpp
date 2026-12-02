#include "hooks.h"
#include "thread_freeze.h"
#include "logger.h"
#include "MinHook.h"
namespace mif {
bool InstallHook(HookSlot& slot,void* target,void* detour) noexcept {
    if(!target || !detour) return false;
    if(slot.state.load(std::memory_order_acquire)==HookState::Enabled) {
        if(slot.target==target) return true;
        Record(Event::HookTargetChanged);return false;
    }
    // Process coordination always precedes MinHook's private lock.
    ThreadFreezeLock lock;
    if(!lock.owns_lock()) { Record(Event::FreezeUnavailable,static_cast<unsigned>(lock.failure_code()));return false; }
    const auto state=slot.state.load(std::memory_order_acquire);
    if(state==HookState::Enabled || state==HookState::Created) {
        if(slot.target!=target) { Record(Event::HookTargetChanged);return false; }
        if(state==HookState::Enabled) return true;
    }
    if(state!=HookState::Created) {
        void* original=nullptr;
        const auto status=MH_CreateHook(target,detour,&original);
        if(status!=MH_OK) {
            slot.state.store(HookState::Failed,std::memory_order_release);
            Record(Event::HookCreateFailed,static_cast<unsigned>(status));
            return false; // ALREADY_CREATED never establishes ownership.
        }
        slot.target=target;
        slot.trampoline.store(original,std::memory_order_release);
        slot.state.store(HookState::Created,std::memory_order_release);
    }
    if(!slot.trampoline.load(std::memory_order_acquire)) {
        // No activation attempted: safe to remove only this invalid owned entry.
        const auto removed=MH_RemoveHook(target);
        if(removed==MH_OK) { slot.target=nullptr;slot.state.store(HookState::Failed,std::memory_order_release); }
        else Record(Event::HookRemoveFailed,static_cast<unsigned>(removed));
        Record(Event::HookCreateFailed);return false;
    }
    const auto status=MH_EnableHook(target);
    if(status==MH_OK || status==MH_ERROR_ENABLED) {
        slot.state.store(HookState::Enabled,std::memory_order_release);
        Record(Event::HookEnabled);return true;
    }
    Record(Event::HookEnableFailed,static_cast<unsigned>(status));
    // Freeze translates thread IPs before patching. A failed VirtualProtect can
    // leave readers inside a never-enabled trampoline. Retain/reuse it and its
    // module for process lifetime; never Disable/Remove after an enable attempt.
    return false;
}
}
