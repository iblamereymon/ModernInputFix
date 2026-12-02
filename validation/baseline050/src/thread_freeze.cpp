#include "thread_freeze.h"
#include "logger.h"

#include <windows.h>

#include <cwchar>

ThreadFreezeLock::ThreadFreezeLock(unsigned long timeoutMs) : mutex(nullptr), owned(false), errorCode(0) {
    wchar_t name[64]{};
    if (swprintf_s(name, L"Local\\GtaSaMinHookFreeze-%lu", static_cast<unsigned long>(GetCurrentProcessId())) < 0) { errorCode = ERROR_INVALID_PARAMETER; return; }
    mutex = CreateMutexW(nullptr, FALSE, name);
    if (mutex) {
        const DWORD wait = WaitForSingleObject(mutex, timeoutMs);
        owned = wait == WAIT_OBJECT_0 || wait == WAIT_ABANDONED;
        if (!owned) errorCode = wait == WAIT_FAILED ? GetLastError() : wait;
    } else errorCode = GetLastError();
}

ThreadFreezeLock::~ThreadFreezeLock() {
    if (owned) {
        if (!ReleaseMutex(mutex)) mif::Record(mif::Event::CleanupFailed, GetLastError());
    }
    if (mutex) {
        if (!CloseHandle(mutex)) mif::Record(mif::Event::CleanupFailed, GetLastError());
    }
}
