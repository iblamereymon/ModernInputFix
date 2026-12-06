#pragma once
#include "../windows.h"

// Only this private harness compiles the camera's Windows path against these APIs.
using SIZE_T = std::size_t;
constexpr DWORD MEM_COMMIT = 0x1000;
constexpr DWORD PAGE_NOACCESS = 1, PAGE_GUARD = 0x100, PAGE_READWRITE = 4;
constexpr DWORD PAGE_EXECUTE = 0x10, PAGE_EXECUTE_READ = 0x20;
constexpr DWORD PAGE_EXECUTE_READWRITE = 0x40, PAGE_EXECUTE_WRITECOPY = 0x80;
constexpr DWORD THREAD_SUSPEND_RESUME = 2, ERROR_NO_MORE_FILES = 18;
struct MEMORY_BASIC_INFORMATION {
    void* BaseAddress;
    SIZE_T RegionSize;
    DWORD State;
    DWORD Protect;
};
struct FILETIME { DWORD dwLowDateTime, dwHighDateTime; };
struct CameraTestTimer;
using PTP_TIMER = CameraTestTimer*;
using PTP_CALLBACK_INSTANCE = void*;
using PTP_TIMER_CALLBACK = void(CALLBACK*)(PTP_CALLBACK_INSTANCE, void*, PTP_TIMER);
SIZE_T VirtualQuery(const void*, MEMORY_BASIC_INFORMATION*, SIZE_T);
BOOL ReadProcessMemory(HANDLE, const void*, void*, SIZE_T, SIZE_T*);
BOOL VirtualProtect(void*, SIZE_T, DWORD, DWORD*);
BOOL WriteProcessMemory(HANDLE, void*, const void*, SIZE_T, SIZE_T*);
BOOL FlushInstructionCache(HANDLE, const void*, SIZE_T);
inline DWORD GetCurrentThreadId() { return 1; }
HANDLE OpenThread(DWORD, BOOL, DWORD);
DWORD SuspendThread(HANDLE);
DWORD ResumeThread(HANDLE);
BOOL TryAcquireSRWLockExclusive(SRWLOCK*);
PTP_TIMER CreateThreadpoolTimer(PTP_TIMER_CALLBACK, void*, void*);
void SetThreadpoolTimer(PTP_TIMER, FILETIME*, DWORD, DWORD);
