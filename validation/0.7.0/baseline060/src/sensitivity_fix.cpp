#include "sensitivity_fix.h"
#include "logger.h"
#include "patch_transaction.h"
#include <atomic>
#include <cmath>
#include <limits>
namespace mif {
namespace {
Settings options;
std::atomic<SensitivityState> state{SensitivityState::Disabled};
} // namespace
bool CalculateSensitivity(const Settings &s, double x, double y, bool already,
                          SensitivityTargets &result) noexcept {
    if (!std::isfinite(x) || !std::isfinite(y) || x < 0 || y < 0 ||
        !std::isfinite(s.sensitivityX) || !std::isfinite(s.sensitivityY) || s.sensitivityX < 0.01 ||
        s.sensitivityX > 10 || s.sensitivityY < 0.01 || s.sensitivityY > 10)
        return false;
    result.x = x * s.sensitivityX;
    result.y =
        (s.fixAxisImbalance || already ? x : y) * (s.linkAxes ? s.sensitivityX : s.sensitivityY);
    return std::isfinite(result.x) && std::isfinite(result.y) &&
           result.x <= (std::numeric_limits<float>::max)() &&
           result.y <= (std::numeric_limits<float>::max)();
}
SensitivityRefresh SensitivityTracker::Refresh(const Settings& s,double x,double y,bool already,SensitivityTargets& output) noexcept {
    if(valid_&&x==x_&&y==y_&&already==already_&&s.fixAxisImbalance==fix_&&s.linkAxes==linked_&&s.sensitivityX==multX_&&s.sensitivityY==multY_){output=targets_;return SensitivityRefresh::Unchanged;}
    SensitivityTargets next;
    if(!CalculateSensitivity(s,x,y,already,next))return SensitivityRefresh::Invalid;
    x_=x;y_=y;already_=already;fix_=s.fixAxisImbalance;linked_=s.linkAxes;multX_=s.sensitivityX;multY_=s.sensitivityY;targets_=next;valid_=true;
    output=next;return SensitivityRefresh::Changed;
}
void ConfigureSensitivity(const Settings &s) noexcept {
    options = s;
    state = (s.enabled && s.sensitivity) ? SensitivityState::Pending : SensitivityState::Disabled;
    Record(Event::SensitivityState, static_cast<unsigned>(state.load()));
}
SensitivityState CurrentSensitivityState() noexcept {
    return state.load(std::memory_order_acquire);
}
} // namespace mif
#if defined(_WIN32) && !defined(MIF_HOST_TESTING)
#include <windows.h>
#include <tlhelp32.h>
#include "thread_freeze.h"
#include "../vendor/minhook/src/hde/hde32.h"
#include <array>
#include <cstdint>
#include <cstring>
namespace mif {
namespace {
constexpr std::uintptr_t horizontalAddress = 0xB6EC1C, verticalAddress = 0xB6EC18;
// Fixed 1.0 US camera read operands, documented by the ThirteenAG/SilentPatch fix.
constexpr std::uintptr_t verticalOperands[] = {0x50F048, 0x50FB28, 0x510C28, 0x511E0A, 0x52228E};
// Camera routine entries used by the same published 1.0 US fix. These anchor
// instruction decoding; a raw byte match inside another instruction is rejected.
constexpr std::uintptr_t cameraEntries[] = {0x50EB70, 0x50F970, 0x5105C0, 0x511B50, 0x521500};
std::array<PatchWord, 10> operands{};
std::size_t operandCount = 0;
alignas(4) std::atomic<float> horizontalCell{0}, verticalCell{0};
static_assert(sizeof(horizontalCell) == sizeof(float) && std::atomic<float>::is_always_lock_free,
              "x86 native float cell");
bool manual = false, alreadyCorrected = false;
SensitivityTracker referenceTracker;
float originalHorizontal = 0, originalVertical = 0;
SRWLOCK sensitivityLock = SRWLOCK_INIT;
struct Lock {
    Lock() { AcquireSRWLockExclusive(&sensitivityLock); }
    ~Lock() { ReleaseSRWLockExclusive(&sensitivityLock); }
};
bool Read(std::uintptr_t address, void *output, std::size_t bytes, bool executable = false) {
    MEMORY_BASIC_INFORMATION memory{};
    if (!VirtualQuery(reinterpret_cast<const void *>(address), &memory, sizeof(memory)) ||
        memory.State != MEM_COMMIT || (memory.Protect & (PAGE_GUARD | PAGE_NOACCESS)))
        return false;
    const auto begin = reinterpret_cast<std::uintptr_t>(memory.BaseAddress);
    if (address < begin || bytes > memory.RegionSize || address - begin > memory.RegionSize - bytes)
        return false;
    if (executable && !(memory.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ |
                                          PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)))
        return false;
    SIZE_T copied = 0;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void *>(address), output,
                             bytes, &copied) &&
           copied == bytes;
}
class ThreadPause {
    ThreadFreezeLock coordination_{0};
    std::array<HANDLE, 256> threads_{};
    std::size_t count_ = 0, paused_ = 0;
    bool valid_ = false;

  public:
    ThreadPause(const ThreadPause &) = delete;
    ThreadPause &operator=(const ThreadPause &) = delete;
    ThreadPause() {
        if (!coordination_.owns_lock())
            return;
        const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        if (snapshot == INVALID_HANDLE_VALUE)
            return;
        THREADENTRY32 entry{};
        entry.dwSize = sizeof(entry);
        bool ok = Thread32First(snapshot, &entry) != FALSE;
        if (ok)
            do {
                if (entry.th32OwnerProcessID != GetCurrentProcessId() ||
                    entry.th32ThreadID == GetCurrentThreadId())
                    continue;
                if (count_ == threads_.size()) {
                    ok = false;
                    break;
                }
                const HANDLE thread = OpenThread(THREAD_SUSPEND_RESUME, FALSE, entry.th32ThreadID);
                if (!thread) {
                    ok = false;
                    break;
                }
                threads_[count_++] = thread;
            } while (Thread32Next(snapshot, &entry));
        if (ok && GetLastError() != ERROR_NO_MORE_FILES)
            ok = false;
        if (!CloseHandle(snapshot))
            ok = false;
        if (!ok)
            return;
        for (; paused_ < count_; ++paused_)
            if (SuspendThread(threads_[paused_]) == static_cast<DWORD>(-1))
                return;
        valid_ = true;
    }
    bool Valid() const { return valid_; }
    ~ThreadPause() {
        for (std::size_t i = 0; i < paused_; ++i)
            if (ResumeThread(threads_[i]) == static_cast<DWORD>(-1))
                Record(Event::SensitivityFailure, GetLastError());
        for (std::size_t i = 0; i < count_; ++i)
            if (!CloseHandle(threads_[i]))
                Record(Event::CleanupFailed, GetLastError());
    }
};
bool Commit(bool restore) {
    ThreadPause pause;
    if (!pause.Valid()) return false;
    const PatchMemory memory{nullptr,
        [](void*, const PatchWord& w, std::uint32_t& value, std::uint16_t& opcode){
            unsigned char instruction[6]{};
            if(!Read(w.address-2,instruction,6,true))return false;
            std::memcpy(&opcode,instruction,2);std::memcpy(&value,instruction+2,4);return true;
        },
        [](void*, std::uintptr_t address, bool enable, std::uint32_t& protection){
            DWORD old=0;const bool ok=VirtualProtect(reinterpret_cast<void*>(address),4,enable?PAGE_EXECUTE_READWRITE:static_cast<DWORD>(protection),&old)!=FALSE;
            if(ok&&enable)protection=old;
            if(!ok)Record(Event::SensitivityFailure,GetLastError());
            return ok;
        },
        [](void*,std::uintptr_t address,std::uint32_t value){
            SIZE_T bytes=0;const bool ok=WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(address),&value,4,&bytes)!=FALSE&&bytes==4;
            if(!ok)Record(Event::SensitivityFailure,GetLastError());
            return ok;
        },
        [](void*){const bool ok=FlushInstructionCache(GetCurrentProcess(),nullptr,0)!=FALSE;if(!ok)Record(Event::SensitivityFailure,GetLastError());return ok;}};
    const auto result=CommitPatchWords(operands.data(),operandCount,restore,memory);
    if(!result.rollbackComplete||!result.protectionRestored||(restore&&result.conflict)){
        state=SensitivityState::Degraded;Record(Event::SensitivityState,static_cast<unsigned>(SensitivityState::Degraded));
    }
    return result.Complete();
}
bool BuildPlan() {
    referenceTracker=SensitivityTracker{};
    if (!Read(horizontalAddress, &originalHorizontal, 4) ||
        !Read(verticalAddress, &originalVertical, 4))
        return false;
    SensitivityTargets targets;
    if (!CalculateSensitivity(options, originalHorizontal, originalVertical, false, targets))
        return false;
    manual = options.sensitivityX != 1.0 ||
             (options.linkAxes ? options.sensitivityX : options.sensitivityY) != 1.0 ||
             !options.preserveGameSensitivity;
    operandCount = 0;
    int existing = -1;
    for (std::size_t site = 0; site < 5; ++site) {
        const auto address = verticalOperands[site];
        unsigned char instruction[6]{};
        if (!Read(address - 2, instruction, 6, true) ||
            !((instruction[0] == 0xD9 && instruction[1] == 0x05) ||
              (instruction[0] == 0xD8 && instruction[1] == 0x0D)))
            return false;
        std::uint32_t source = 0;
        std::memcpy(&source, instruction + 2, 4);
        if (source != horizontalAddress && source != verticalAddress)
            return false;
        const int fixed = source == horizontalAddress ? 1 : 0;
        if (existing != -1 && existing != fixed)
            return false;
        existing = fixed;
        std::uint16_t verticalOpcode = 0;
        std::memcpy(&verticalOpcode, instruction, 2);
        if (manual) {
            const auto entry = cameraEntries[site];
            const auto target = address - 2;
            std::array<unsigned char, 4096> context{};
            const auto bytes = target - entry + sizeof(instruction);
            if (target < entry || bytes > context.size() - 16 ||
                !Read(entry, context.data(), bytes, true))
                return false;
            std::uintptr_t horizontal = 0;
            std::uint16_t horizontalOpcode = 0;
            std::size_t offset = 0;
            while (entry + offset < target) {
                hde32s decoded{};
                const auto length = hde32_disasm(context.data() + offset, &decoded);
                if (!length || (decoded.flags & F_ERROR) || length > target - entry - offset)
                    return false;
                const auto *candidate = context.data() + offset;
                if (length == 6 && entry + offset >= address - 64 &&
                    ((candidate[0] == 0xD9 && candidate[1] == 0x05) ||
                     (candidate[0] == 0xD8 && candidate[1] == 0x0D))) {
                    std::uint32_t reference = 0;
                    std::memcpy(&reference, candidate + 2, 4);
                    if (reference == horizontalAddress) {
                        if (horizontal)
                            return false;
                        horizontal = entry + offset + 2;
                        std::memcpy(&horizontalOpcode, candidate, 2);
                    }
                }
                offset += length;
            }
            if (entry + offset != target || !horizontal)
                return false;
            operands[operandCount++] = {
                horizontal, static_cast<std::uint32_t>(horizontalAddress),
                static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&horizontalCell)),
                horizontalOpcode};
        }
        const auto destination = manual ? reinterpret_cast<std::uintptr_t>(&verticalCell)
                                        : (options.fixAxisImbalance ? horizontalAddress : source);
        if (destination != source)
            operands[operandCount++] = {address, source, static_cast<std::uint32_t>(destination),
                                        verticalOpcode};
    }
    alreadyCorrected = existing == 1;
    if (referenceTracker.Refresh(options, originalHorizontal, originalVertical, alreadyCorrected,
                              targets)==SensitivityRefresh::Invalid)
        return false;
    horizontalCell.store(static_cast<float>(targets.x), std::memory_order_relaxed);
    verticalCell.store(static_cast<float>(targets.y), std::memory_order_relaxed);
    return true;
}
} // namespace
void UpdateSensitivity() noexcept {
    if (state.load(std::memory_order_acquire) == SensitivityState::Disabled)
        return;
    Lock lock;
    const auto current = state.load();
    if (current == SensitivityState::Pending) {
        if (!BuildPlan()) {
            state = SensitivityState::Conflict;
            Record(Event::SensitivityFailure, ERROR_INVALID_DATA);
            return;
        }
        if (operandCount && !Commit(false)) {
            if(state!=SensitivityState::Degraded)state = SensitivityState::Unavailable;
            Record(Event::SensitivityFailure, GetLastError());
            return;
        }
        state = alreadyCorrected && !manual ? SensitivityState::AlreadyCorrected
                                            : SensitivityState::Active;
        Record(Event::SensitivityState, static_cast<unsigned>(state.load()));
    }
    if (manual && state == SensitivityState::Active) {
        float x = originalHorizontal, y = originalVertical;
        if (options.preserveGameSensitivity &&
            (!Read(horizontalAddress, &x, 4) || !Read(verticalAddress, &y, 4))) {
            if (operandCount && !Commit(true)) {
                Record(Event::SensitivityFailure, GetLastError());
                return;
            }
            state = SensitivityState::Unavailable;
            Record(Event::SensitivityState, static_cast<unsigned>(state.load()));
            return;
        }
        SensitivityTargets targets;
        const auto refresh=referenceTracker.Refresh(options,x,y,alreadyCorrected,targets);
        if(refresh==SensitivityRefresh::Unchanged)return;
        if (refresh==SensitivityRefresh::Invalid) {
            if (operandCount && !Commit(true)) {
                Record(Event::SensitivityFailure, GetLastError());
                return;
            }
            state = SensitivityState::Unavailable;
            Record(Event::SensitivityFailure, ERROR_INVALID_DATA);
            return;
        }
        horizontalCell.store(static_cast<float>(targets.x), std::memory_order_relaxed);
        verticalCell.store(static_cast<float>(targets.y), std::memory_order_relaxed);
    }
}
void SuspendDynamicSensitivity() noexcept {
    // Called outside Update's lock from native-interface/path handover.
    if (state == SensitivityState::Disabled)
        return;
    const bool dynamic = options.sensitivityX != 1.0 ||
                         (options.linkAxes ? options.sensitivityX : options.sensitivityY) != 1.0 ||
                         !options.preserveGameSensitivity;
    if (!dynamic)
        return;
    Lock lock;
    if ((state == SensitivityState::Active || state == SensitivityState::Degraded) && operandCount && !Commit(true)) {
        Record(Event::SensitivityFailure, GetLastError());
        return;
    }
    state = SensitivityState::Suspended;
    Record(Event::SensitivityState, static_cast<unsigned>(state.load()));
}
} // namespace mif
#else
namespace mif {
void UpdateSensitivity() noexcept {
    if (state == SensitivityState::Pending)
        state = SensitivityState::Unavailable;
}
void SuspendDynamicSensitivity() noexcept {
    if (state != SensitivityState::Disabled)
        state = SensitivityState::Suspended;
}
} // namespace mif
#endif
