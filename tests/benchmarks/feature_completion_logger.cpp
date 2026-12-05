#include "feature_completion_boundary.h"
#include <windows.h>
#include <thread_crt_stub.h>
#include <cstdlib>

// The CRT boundary parks the writer before execution. Keep the complete TU
// linkable even when the compiler retains Writer; executing its sleep would
// violate the benchmark's declared boundary rather than measure the producer.
void DiagnosticsSleep(DWORD) { std::abort(); }

namespace benchmark {
bool failOpen = false;
unsigned opens = 0, writes = 0, writerStarts = 0;
}

HANDLE CreateFileW(const wchar_t*, DWORD, DWORD, LPVOID, DWORD, DWORD, HANDLE) {
    ++benchmark::opens;
    return benchmark::failOpen ? INVALID_HANDLE_VALUE : reinterpret_cast<HANDLE>(11);
}
BOOL WriteFile(HANDLE handle, const void*, DWORD bytes, DWORD* written, LPVOID) {
    if (handle != reinterpret_cast<HANDLE>(11)) return FALSE;
    ++benchmark::writes;
    *written = bytes;
    return TRUE;
}
DWORD GetTempPathW(DWORD, wchar_t*) { return 0; }
void OutputDebugStringA(const char*) {}

namespace {
std::uintptr_t ParkWriter(void*, unsigned, unsigned(WINAPI*)(void*), void*, unsigned, unsigned*) {
    ++benchmark::writerStarts;
    return 13;
}
}
#undef _beginthreadex
#define _beginthreadex ParkWriter
#include MIF_BENCH_LOGGER_SOURCE
