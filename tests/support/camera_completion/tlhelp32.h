#pragma once
#include "windows.h"
constexpr DWORD TH32CS_SNAPTHREAD = 4;
struct THREADENTRY32 { DWORD dwSize, th32OwnerProcessID, th32ThreadID; };
HANDLE CreateToolhelp32Snapshot(DWORD, DWORD);
BOOL Thread32First(HANDLE, THREADENTRY32*);
BOOL Thread32Next(HANDLE, THREADENTRY32*);
