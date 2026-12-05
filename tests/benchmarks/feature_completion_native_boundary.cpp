// This translation unit is compiled with the real Windows SDK, isolated from
// the fake Win32 headers used by the raw capture translation units.
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstdint>
#include <cstdlib>

static_assert(sizeof(void*) == 4, "requires the MSVC x86 Developer Command Prompt");
static_assert(sizeof(SRWLOCK) == sizeof(void*) && alignof(SRWLOCK) == alignof(void*));
static_assert(sizeof(CONDITION_VARIABLE) == sizeof(void*) && alignof(CONDITION_VARIABLE) == alignof(void*));

namespace benchmark {
std::int64_t Ticks() {
    LARGE_INTEGER value{};
    if (!QueryPerformanceCounter(&value)) std::abort();
    return value.QuadPart;
}

std::int64_t Frequency() {
    LARGE_INTEGER value{};
    if (!QueryPerformanceFrequency(&value)) std::abort();
    return value.QuadPart;
}

std::uint64_t ProcessCpuNs() {
    FILETIME creation{}, exit{}, kernel{}, user{};
    if (!GetProcessTimes(GetCurrentProcess(), &creation, &exit, &kernel, &user)) std::abort();
    const auto units = [](const FILETIME& time) {
        return (static_cast<std::uint64_t>(time.dwHighDateTime) << 32) | time.dwLowDateTime;
    };
    return (units(kernel) + units(user)) * 100;
}

void Lock(void* lock) { AcquireSRWLockExclusive(static_cast<SRWLOCK*>(lock)); }
void Unlock(void* lock) { ReleaseSRWLockExclusive(static_cast<SRWLOCK*>(lock)); }
std::uint32_t SleepCondition(void* cv, void* lock, std::uint32_t ms, std::uint32_t flags) {
    if (SleepConditionVariableSRW(static_cast<CONDITION_VARIABLE*>(cv), static_cast<SRWLOCK*>(lock), ms, flags)) return 0;
    return GetLastError();
}
void WakeCondition(void* cv) { WakeAllConditionVariable(static_cast<CONDITION_VARIABLE*>(cv)); }

void* NewEvent(bool manual, bool signaled) { return CreateEventW(nullptr, manual, signaled, nullptr); }
bool DuplicateEvent(void* original, void** duplicate) {
    const auto process = GetCurrentProcess();
    return DuplicateHandle(process, original, process, duplicate, 0, FALSE, DUPLICATE_SAME_ACCESS) != FALSE;
}
bool SignalEvent(void* event) { return SetEvent(event) != FALSE; }
std::uint32_t WaitEvent(void* event, std::uint32_t ms) { return WaitForSingleObject(event, ms); }
bool CloseEvent(void* event) { return CloseHandle(event) != FALSE; }
} // namespace benchmark
