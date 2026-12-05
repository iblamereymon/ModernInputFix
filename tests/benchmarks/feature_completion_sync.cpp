#include "feature_completion_boundary.h"

#if defined(MIF_BENCH_NATIVE)
#define AcquireSRWLockExclusive DoubleAcquireSRWLockExclusive
#define ReleaseSRWLockExclusive DoubleReleaseSRWLockExclusive
#define SleepConditionVariableSRW DoubleSleepConditionVariableSRW
#define WakeAllConditionVariable DoubleWakeAllConditionVariable
#define CreateEventW DoubleCreateEventW
#define DuplicateHandle DoubleDuplicateHandle
#define SetEvent DoubleSetEvent
#define WaitForSingleObject DoubleWaitForSingleObject
#define CloseHandle DoubleCloseHandle
#endif
#include <windows_sync.cpp>
#include <cstdlib>

// A distinct TU keeps the parked callback linkable without letting MSVC
// propagate this fail-fast endpoint into unreachable writer code under /WX.
// It is never executed by a valid producer-only benchmark.
void DiagnosticsSleep(DWORD) { std::abort(); }

#if defined(MIF_BENCH_NATIVE)
#undef AcquireSRWLockExclusive
#undef ReleaseSRWLockExclusive
#undef SleepConditionVariableSRW
#undef WakeAllConditionVariable
#undef CreateEventW
#undef DuplicateHandle
#undef SetEvent
#undef WaitForSingleObject
#undef CloseHandle

namespace benchmark {
void Lock(void*);
void Unlock(void*);
std::uint32_t SleepCondition(void*, void*, std::uint32_t, std::uint32_t);
void WakeCondition(void*);
void* NewEvent(bool, bool);
bool DuplicateEvent(void*, void**);
bool SignalEvent(void*);
std::uint32_t WaitEvent(void*, std::uint32_t);
bool CloseEvent(void*);
}

static_assert(sizeof(SRWLOCK) == sizeof(void*) && alignof(SRWLOCK) == alignof(void*));
static_assert(sizeof(CONDITION_VARIABLE) == sizeof(void*) && alignof(CONDITION_VARIABLE) == alignof(void*));

void AcquireSRWLockExclusive(SRWLOCK* lock) { benchmark::Lock(lock); }
void ReleaseSRWLockExclusive(SRWLOCK* lock) { benchmark::Unlock(lock); }
BOOL SleepConditionVariableSRW(CONDITION_VARIABLE* cv, SRWLOCK* lock, DWORD ms, ULONG flags) {
    const auto error = benchmark::SleepCondition(cv, lock, ms, flags);
    if (error) fake::lastError = error;
    return error == 0;
}
void WakeAllConditionVariable(CONDITION_VARIABLE* cv) { benchmark::WakeCondition(cv); }

HANDLE CreateEventW(LPVOID, BOOL manual, BOOL signaled, const wchar_t*) {
    return benchmark::NewEvent(manual != FALSE, signaled != FALSE);
}
BOOL DuplicateHandle(HANDLE, HANDLE event, HANDLE, HANDLE* duplicate, DWORD, BOOL, DWORD) {
    return benchmark::DuplicateEvent(event, duplicate);
}
BOOL SetEvent(HANDLE event) { return benchmark::SignalEvent(event); }
DWORD WaitForSingleObject(HANDLE handle, DWORD ms) {
    const std::lock_guard<std::mutex> lock(registryLock);
    for (const auto& worker : workers) {
        if (worker.get() == handle) return worker->done ? WAIT_OBJECT_0 : 258u;
    }
    return benchmark::WaitEvent(handle, ms);
}
BOOL CloseHandle(HANDLE handle) {
    // The logger's file and deliberately parked writer have no OS handles.
    if (handle == reinterpret_cast<HANDLE>(11) || handle == reinterpret_cast<HANDLE>(13)) return TRUE;
    {
        const std::lock_guard<std::mutex> lock(registryLock);
        for (auto& worker : workers) {
            if (worker.get() != handle) continue;
            if (worker->closed) return FALSE;
            worker->closed = true;
            --fake::liveThreadHandles;
            return TRUE;
        }
    }
    return benchmark::CloseEvent(handle);
}
#else
#include <ctime>
namespace benchmark {
std::int64_t Ticks() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
std::int64_t Frequency() { return 1000000000; }
std::uint64_t ProcessCpuNs() {
    return static_cast<std::uint64_t>(static_cast<double>(std::clock()) * 1e9 / CLOCKS_PER_SEC);
}
}
#endif

BOOL QueryPerformanceFrequency(LARGE_INTEGER* value) {
    value->QuadPart = benchmark::Frequency();
    return value->QuadPart > 0;
}
BOOL QueryPerformanceCounter(LARGE_INTEGER* value) {
    value->QuadPart = benchmark::Ticks();
    return TRUE;
}

namespace benchmark {
bool ConsumeEvent(void* event) {
#if defined(MIF_BENCH_NATIVE)
    return WaitEvent(event, 0) == WAIT_OBJECT_0;
#else
    const std::lock_guard<std::mutex> lock(registryLock);
    const auto found = eventHandles.find(event);
    if (found == eventHandles.end() || !found->second->signaled) return false;
    found->second->signaled = false;
    return true;
#endif
}
}
