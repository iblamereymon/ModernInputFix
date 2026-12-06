#include "raw_startup.h"
#include "logger.h"
#ifdef MIF_HOST_TESTING
#include <thread_crt_stub.h>
#else
#include <process.h>
#endif
#include <cerrno>
namespace mif {
namespace {
class ExclusiveLock {
public:
    explicit ExclusiveLock(SRWLOCK& lock) noexcept:lock_(lock) { AcquireSRWLockExclusive(&lock_); }
    ~ExclusiveLock() { ReleaseSRWLockExclusive(&lock_); }
    ExclusiveLock(const ExclusiveLock&)=delete;
    ExclusiveLock& operator=(const ExclusiveLock&)=delete;
private: SRWLOCK& lock_;
};
}
bool RawStartup::Start(DWORD(WINAPI* entry)(LPVOID),DWORD timeoutMs) noexcept {
    ExclusiveLock lock(lock_);
    if(state_==InitState::Ready) return true;
    if(state_==InitState::Stopping) return false;
    if(state_!=InitState::Starting) {
        if(!entry) return false;
        if(worker_) {
            if(WaitForSingleObject(worker_,0)!=WAIT_OBJECT_0) return false;
            if(!CloseHandle(worker_)) { Record(Event::CleanupFailed,GetLastError());return false; }
            worker_=nullptr;
        }
        if(retriesBlocked_ || everReady_) return false;
        state_=InitState::Starting;entry_=entry;
        worker_=reinterpret_cast<HANDLE>(_beginthreadex(nullptr,0,&Run,this,0,nullptr));
        if(!worker_) {
            state_=InitState::Failed;Record(Event::RawStartFailed,static_cast<unsigned>(errno));
            WakeAllConditionVariable(&changed_);return false;
        }
    }
    const ULONGLONG begin=GetTickCount64();
    while(state_==InitState::Starting) {
        const ULONGLONG elapsed=GetTickCount64()-begin;
        if(elapsed>=timeoutMs) { Record(Event::RawWaitFailed,ERROR_TIMEOUT);return false; }
        if(!SleepConditionVariableSRW(&changed_,&lock_,timeoutMs-static_cast<DWORD>(elapsed),0)) {
            const DWORD error=GetLastError();
            if(state_==InitState::Ready) return true;
            Record(Event::RawWaitFailed,error);return false;
        }
    }
    return state_==InitState::Ready;
}
void RawStartup::PublishReady() noexcept {
    ExclusiveLock lock(lock_);
    if(state_==InitState::Starting) {
        everReady_=true;state_=InitState::Ready;
        Record(Event::RawReady);WakeAllConditionVariable(&changed_);
    }
}
void RawStartup::BeginStop() noexcept {
    ExclusiveLock lock(lock_);
    if(state_==InitState::Starting || state_==InitState::Ready) {
        state_=InitState::Stopping;
        WakeAllConditionVariable(&changed_);
    }
}
void RawStartup::BlockRetries() noexcept {
    ExclusiveLock lock(lock_);retriesBlocked_=true;state_=InitState::Fallback;WakeAllConditionVariable(&changed_);
}
InitState RawStartup::State() noexcept { ExclusiveLock lock(lock_);return state_; }
unsigned WINAPI RawStartup::Run(LPVOID context) {
    auto& self=*static_cast<RawStartup*>(context);
    DWORD(WINAPI* entry)(LPVOID)=nullptr;
    { ExclusiveLock lock(self.lock_);entry=self.entry_; }
    const DWORD result=entry(nullptr);
    {
        ExclusiveLock lock(self.lock_);
        // A published capture may have active consumers. Recovery needs a
        // coordinated device-path handover; do not silently start a new epoch.
        self.state_=(self.everReady_ || self.retriesBlocked_)?InitState::Fallback:InitState::Failed;
        Record(Event::RawStopped,result);WakeAllConditionVariable(&self.changed_);
    }
    return static_cast<unsigned>(result);
}
}
