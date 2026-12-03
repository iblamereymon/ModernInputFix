#pragma once
#include <windows.h>
#include <cerrno>
#include <thread>
// CRT boundary only; not an MSVC CRT/TLS emulator.
inline std::uintptr_t mif_test_beginthreadex(void*,unsigned,unsigned(WINAPI* entry)(void*),void* context,unsigned,unsigned*){++fake::beginThreadCalls;auto h=CreateThread(nullptr,0,entry,context,0,nullptr);if(!h)errno=EAGAIN;return reinterpret_cast<std::uintptr_t>(h);}

// Substitute only after the standard library has loaded its real CRT headers.
#define _beginthreadex mif_test_beginthreadex
