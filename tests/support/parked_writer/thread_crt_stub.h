#pragma once

#include <windows.h>
#include <cerrno>
#include <thread>

namespace diagnostics_fixture {
inline bool parkWriter=false;
inline HANDLE parkedHandle=reinterpret_cast<HANDLE>(0x7123);
inline unsigned (WINAPI* parkedEntry)(void*)=nullptr;
inline void* parkedContext=nullptr;
inline std::uintptr_t BeginThread(void*,unsigned,unsigned(WINAPI* entry)(void*),void* context,unsigned,unsigned*) {
    ++fake::beginThreadCalls;
    if(parkWriter){
        parkedEntry=entry;
        parkedContext=context;
        return reinterpret_cast<std::uintptr_t>(parkedHandle);
    }
    const auto handle=CreateThread(nullptr,0,entry,context,0,nullptr);
    if(!handle)errno=EAGAIN;
    return reinterpret_cast<std::uintptr_t>(handle);
}
}

#define _beginthreadex diagnostics_fixture::BeginThread
