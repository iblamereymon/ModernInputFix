#include "windows.h"
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <vector>
namespace {
std::mutex registryLock;std::timed_mutex freezeMutex;
std::unordered_map<SRWLOCK*,std::unique_ptr<std::mutex>> locks;
std::unordered_map<CONDITION_VARIABLE*,std::unique_ptr<std::condition_variable>> conditions;
struct Worker {std::thread thread;std::atomic<bool> done{false};bool closed=false;};
std::vector<std::shared_ptr<Worker>> workers;
struct TestEvent { bool signaled=false; };
std::unordered_map<HANDLE,std::shared_ptr<TestEvent>> eventHandles;
std::uintptr_t nextEventHandle=0x1000;
HANDLE NewEventHandle(std::shared_ptr<TestEvent> event) {
    const auto handle=reinterpret_cast<HANDLE>(nextEventHandle++);
    eventHandles.emplace(handle,std::move(event));return handle;
}
std::mutex& GetLock(SRWLOCK* key){std::lock_guard<std::mutex> l(registryLock);auto& p=locks[key];if(!p)p=std::make_unique<std::mutex>();return *p;}
std::condition_variable& GetCondition(CONDITION_VARIABLE* key){std::lock_guard<std::mutex> l(registryLock);auto& p=conditions[key];if(!p)p=std::make_unique<std::condition_variable>();return *p;}
}
void AcquireSRWLockExclusive(SRWLOCK* p){if(fake::beforeSrwLock)fake::beforeSrwLock(p);GetLock(p).lock();if(fake::afterSrwLock)fake::afterSrwLock(p);}void ReleaseSRWLockExclusive(SRWLOCK* p){
#ifdef MIF_INPUT_010_TESTING
 if(fake::beforeSrwRelease)fake::beforeSrwRelease(p);
#endif
 GetLock(p).unlock();}
BOOL SleepConditionVariableSRW(CONDITION_VARIABLE* cv,SRWLOCK* lock,DWORD ms,ULONG){std::unique_lock<std::mutex> held(GetLock(lock),std::adopt_lock);const auto status=GetCondition(cv).wait_for(held,std::chrono::milliseconds(ms));held.release();if(status==std::cv_status::timeout){fake::lastError=ERROR_TIMEOUT;return FALSE;}return TRUE;}
void WakeAllConditionVariable(CONDITION_VARIABLE* cv){GetCondition(cv).notify_all();}
ULONGLONG GetTickCount64(){return static_cast<ULONGLONG>(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());}
HANDLE CreateThread(LPVOID,std::size_t,DWORD(*entry)(LPVOID),LPVOID context,DWORD,DWORD*){++fake::createThreadCalls;if(fake::threadFailure)return nullptr;auto w=std::make_shared<Worker>();{std::lock_guard<std::mutex> l(registryLock);workers.push_back(w);++fake::liveThreadHandles;}w->thread=std::thread([w,entry,context]{entry(context);w->done=true;});return w.get();}
BOOL CloseHandle(HANDLE h){if(fake::closeFailure)return FALSE;std::lock_guard<std::mutex> l(registryLock);if(eventHandles.erase(h))return TRUE;for(auto& w:workers)if(w.get()==h){if(w->closed)return FALSE;w->closed=true;--fake::liveThreadHandles;return TRUE;}return TRUE;}
DWORD WaitForSingleObject(HANDLE h,DWORD ms){if(h==reinterpret_cast<HANDLE>(3)){if(fake::waitResult!=WAIT_OBJECT_0&&fake::waitResult!=WAIT_ABANDONED)return fake::waitResult;return freezeMutex.try_lock_for(std::chrono::milliseconds(ms))?fake::waitResult:258;}std::lock_guard<std::mutex> l(registryLock);auto event=eventHandles.find(h);if(event!=eventHandles.end())return event->second->signaled?WAIT_OBJECT_0:258;for(auto& w:workers)if(w.get()==h)return w->done?WAIT_OBJECT_0:258;return fake::waitResult;}
void fake::JoinWorkers(){std::vector<std::shared_ptr<Worker>> copy;{std::lock_guard<std::mutex> l(registryLock);copy=workers;}for(auto& w:copy)if(w->thread.joinable())w->thread.join();}
void Sleep(DWORD ms){std::this_thread::sleep_for(std::chrono::milliseconds(ms));}
HANDLE CreateMutexW(LPVOID,BOOL,const wchar_t*){if(fake::mutexFailure){fake::lastError=5;return nullptr;}return reinterpret_cast<HANDLE>(3);}
BOOL ReleaseMutex(HANDLE){freezeMutex.unlock();return TRUE;}

HANDLE CreateEventW(LPVOID,BOOL,BOOL signaled,const wchar_t*) {
 ++fake::createEventCalls;if(fake::eventFailure)return nullptr;
 std::lock_guard<std::mutex> lock(registryLock);
 auto event=std::make_shared<TestEvent>();event->signaled=signaled!=FALSE;
 return NewEventHandle(std::move(event));
}
BOOL DuplicateHandle(HANDLE,HANDLE original,HANDLE,HANDLE* duplicate,DWORD,BOOL,DWORD) {
 std::lock_guard<std::mutex> lock(registryLock);
 const auto it=eventHandles.find(original);
 if(fake::duplicateFailure||it==eventHandles.end()){fake::lastError=ERROR_INVALID_HANDLE;return FALSE;}
 *duplicate=NewEventHandle(it->second);return TRUE;
}
BOOL SetEvent(HANDLE handle) {
 std::lock_guard<std::mutex> lock(registryLock);
 const auto it=eventHandles.find(handle);
 if(it==eventHandles.end()){fake::lastError=ERROR_INVALID_HANDLE;return FALSE;}
 it->second->signaled=true;fake::signaled=handle;++fake::signalCount;return TRUE;
}

std::size_t fake::LiveEventHandles(){std::lock_guard<std::mutex> lock(registryLock);return eventHandles.size();}
