#pragma once
#include <windows.h>
namespace mif {
enum class InitState { Dormant, Starting, Ready, Failed, Fallback, Stopping };
class RawStartup {
public:
    RawStartup()=default;
    RawStartup(const RawStartup&)=delete;
    RawStartup& operator=(const RawStartup&)=delete;
    bool Start(DWORD(WINAPI* entry)(LPVOID),DWORD timeoutMs=5000) noexcept;
    void PublishReady() noexcept;
    void BeginStop() noexcept;
    void BlockRetries() noexcept;
    InitState State() noexcept;
private:
    static unsigned WINAPI Run(LPVOID context);
    SRWLOCK lock_=SRWLOCK_INIT;
    CONDITION_VARIABLE changed_=CONDITION_VARIABLE_INIT;
    InitState state_=InitState::Dormant;
    HANDLE worker_=nullptr;
    bool everReady_=false;
    bool retriesBlocked_=false;
    DWORD(WINAPI* entry_)(LPVOID)=nullptr;
};
}
