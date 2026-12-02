#pragma once
#include <windows.h>
#include <cerrno>
// CRT boundary only; not an MSVC CRT/TLS emulator.
inline std::uintptr_t _beginthreadex(void*,unsigned,unsigned(WINAPI* entry)(void*),void* context,unsigned,unsigned*){++fake::beginThreadCalls;auto h=CreateThread(nullptr,0,entry,context,0,nullptr);if(!h)errno=EAGAIN;return reinterpret_cast<std::uintptr_t>(h);}
