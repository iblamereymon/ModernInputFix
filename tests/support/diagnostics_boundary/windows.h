#pragma once

// Replace file and debugger calls locally while keeping the shared Win32 types.
#define CreateFileW SharedCreateFileW
#define WriteFile SharedWriteFile
#define GetTempPathW SharedGetTempPathW
#define OutputDebugStringA SharedOutputDebugStringA
#include "../windows.h"
#undef CreateFileW
#undef WriteFile
#undef GetTempPathW
#undef OutputDebugStringA

HANDLE CreateFileW(const wchar_t*, DWORD, DWORD, LPVOID, DWORD, DWORD, HANDLE);
BOOL WriteFile(HANDLE, const void*, DWORD, DWORD*, LPVOID);
DWORD GetTempPathW(DWORD, wchar_t*);
void OutputDebugStringA(const char*);

// The shared synchronization TU can still provide its ordinary Sleep.
void DiagnosticsSleep(DWORD);
#define Sleep DiagnosticsSleep
