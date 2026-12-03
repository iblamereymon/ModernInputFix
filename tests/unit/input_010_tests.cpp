#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "../../src/raw_input.cpp"
namespace inputclock {
static LONGLONG ticks=100;
void Initialize() {}
LONGLONG MicrosSince(LONGLONG before,LONGLONG* now) { *now=++ticks;return before?*now-before:0; }
}
namespace legacy {
HWND TargetWindow(){return reinterpret_cast<HWND>(1);}
void TrackCursor(){}
void PostButtons(USHORT,LONG){}
void RefreshTargetMetrics(){}
void ResetInputState(){}
}
static void Check(bool valid,const char* why) {
    if(!valid){std::fprintf(stderr,"FAIL: %s\n",why);std::exit(1);}
}
static unsigned registrationLocks=0;
static SRWLOCK* watched=nullptr;
static std::uint64_t initialSamples=0;
static void CountRegistration(SRWLOCK* lock) {
    if(lock==&rawmouse::g_registrationLock)++registrationLocks;
}
static void ObserveRelease(SRWLOCK* lock) {
    if(lock==watched)Check(mif::InputLatency(mif::LatencyMetric::AccumulatorLockWait).Snapshot().count==initialSamples,
        "lock-wait histogram must be published after SRW release");
}
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    mif::Settings settings;
    if(!std::strcmp(argv[1],"telemetry_release")) {
        mif::PublishSettings(settings);
        const int slot=rawmouse::AcquireSlot();
        settings.logLatencyStatistics=true;mif::PublishSettings(settings);
        watched=&rawmouse::g_accumulators[slot].lock;
        initialSamples=mif::InputLatency(mif::LatencyMetric::AccumulatorLockWait).Snapshot().count;
        fake::beforeSrwRelease=&ObserveRelease;
        {rawmouse::SlotLock lock(rawmouse::g_accumulators[slot]);}
        fake::beforeSrwRelease=nullptr;
        const auto result=mif::InputLatency(mif::LatencyMetric::AccumulatorLockWait).Snapshot();
        Check(result.count==initialSamples+1&&result.maximumUs==1,"deferred histogram retains exact acquisition wait");
        rawmouse::ReleaseSlot(slot);
    } else if(!std::strcmp(argv[1],"cursor_disabled")) {
        settings.fixCursorPosition=false;mif::PublishSettings(settings);
        const int slot=rawmouse::AcquireSlot();
        rawmouse::g_window=reinterpret_cast<HWND>(77);
        rawmouse::g_legacySuppressed=false;
        fake::beforeSrwLock=&CountRegistration;
        Check(rawmouse::GameIsForeground()&&rawmouse::GameIsForeground(),"foreground unchanged with cursor correction disabled");
        Check(registrationLocks==0,"cursor-disabled policy must not renegotiate registration each report");
        fake::beforeSrwLock=nullptr;rawmouse::g_window=nullptr;rawmouse::ReleaseSlot(slot);
    } else if(!std::strcmp(argv[1],"window_queries")) {
        mif::PublishSettings(settings);const int slot=rawmouse::AcquireSlot();
        rawmouse::g_window=reinterpret_cast<HWND>(77);rawmouse::g_legacySuppressed=true;
        boundary::windowQueries=boundary::ancestorQueries=0;
        Check(rawmouse::GameIsForeground(),"foreground target recognized");
        Check(boundary::windowQueries==1&&boundary::ancestorQueries==1,"one target/root observation per report");
        fake::foregroundWindow=reinterpret_cast<HWND>(2);rawmouse::g_legacySuppressed=false;
        Check(!rawmouse::GameIsForeground(),"focus excursion observed immediately without cached result");
        fake::foregroundWindow=reinterpret_cast<HWND>(1);rawmouse::g_legacySuppressed=true;
        Check(rawmouse::GameIsForeground(),"focus recovery observed immediately");
        rawmouse::g_window=nullptr;rawmouse::ReleaseSlot(slot);
    } else return 2;
    std::printf("PASS: %s\n",argv[1]);
}
