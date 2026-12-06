#include "parked_writer.h"
#include "camera_probe.h"
#include "raw_capture_fixture.h"
#include "../../src/raw_input.cpp"

#include <algorithm>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <limits>
#include <string>

namespace legacy {
HWND TargetWindow() { return nullptr; }
void TrackCursor() {}
void PostButtons(USHORT,LONG) {}
void RefreshTargetMetrics() {}
void ResetInputState() {}
}

namespace {
void Check(bool condition,const char* message) {
    if(!condition){
        std::fprintf(stderr,"FAIL: %s\n",message);
        // A release-hook assertion can fail while the slot lock is still held.
        std::fflush(stderr);
        std::_Exit(1);
    }
}
struct Tick {LONGLONG value;bool available=true;};
thread_local std::array<Tick,8> script{};
thread_local std::size_t ticksUsed=0,ticksAvailable=0;
thread_local bool runningScript=false;

// A QPC script exercises production inputclock with exact absolute ticks.
class Script {
public:
    Script(std::initializer_list<Tick> next) {
        Check(next.size()<=script.size(),"clock script fits fixture");
        std::copy(next.begin(),next.end(),script.begin());
        ticksUsed=0;
        ticksAvailable=next.size();
        runningScript=true;
    }
    ~Script() { runningScript=false; }
    void CheckReads(std::size_t expected) const {
        if(ticksUsed!=expected)std::fprintf(stderr,"observed %zu QPC reads, expected %zu\n",ticksUsed,expected);
        Check(ticksUsed==expected,"Take uses one age endpoint in addition to the two lock-wait reads");
    }
};

using Metric=mif::LatencyMetric;
constexpr std::array<Metric,3> ages{{Metric::OldestInputAge,Metric::NewestInputAge,Metric::OldestPublicationAge}};
constexpr std::size_t logCapacity=1024*1024;
std::size_t writtenBytes=0;
unsigned writerWakes=0;
unsigned cameraReads=0;
bool ReadCamera(std::uintptr_t,void*,std::size_t,void*) noexcept {
    ++cameraReads;
    return false;
}
std::array<mif::LatencySnapshot,3> Snapshot() {
    return {mif::InputLatency(ages[0]).Snapshot(),mif::InputLatency(ages[1]).Snapshot(),mif::InputLatency(ages[2]).Snapshot()};
}
SRWLOCK* watched=nullptr;
std::array<mif::LatencySnapshot,3> beforeRelease{};
unsigned releaseCount=0;
std::uint64_t waitBeforeRelease=0;
void ObserveRelease(SRWLOCK* lock) {
    if(lock!=watched)return;
    ++releaseCount;
    const auto actual=Snapshot();
    for(std::size_t i=0;i<actual.size();++i)
        Check(actual[i].count==beforeRelease[i].count,"age histograms remain unchanged until slot SRW release");
    Check(mif::InputLatency(Metric::AccumulatorLockWait).Snapshot().count==waitBeforeRelease,
          "lock wait histogram remains unchanged until slot SRW release");
}
void Emit(LONG x,LONG y,USHORT flags=0,USHORT wheel=0) {
    RAWMOUSE report{};
    report.lLastX=x;
    report.lLastY=y;
    report.usButtonFlags=flags;
    report.usButtonData=wheel;
    rawmouse::AccumulateMouse(report,reinterpret_cast<HANDLE>(17));
}
void InitialReports(LONG x=3,LONG y=-5) {
    {
        Script clock{{1000},{1100},{1110},{1200},{1300}};
        Emit(x,y);
        clock.CheckReads(5);
    }
    {
        Script clock{{2000},{2100},{2110},{2200}};
        Emit(x,y);
        clock.CheckReads(4);
    }
}
MouseSample Take(int slot,std::initializer_list<Tick> points,std::size_t expectedReads,
                 bool accepted=true,bool observeRelease=true) {
    const Script clock(points);
    releaseCount=0;
    beforeRelease=Snapshot();
    waitBeforeRelease=mif::InputLatency(Metric::AccumulatorLockWait).Snapshot().count;
    watched=slot>=0?&rawmouse::g_accumulators[slot].lock:nullptr;
    fake::beforeSrwRelease=observeRelease?&ObserveRelease:nullptr;
    MouseSample sample;
    Check(rawmouse::Take(slot,&sample)==accepted,"Take reports slot admission independently of timing availability");
    fake::beforeSrwRelease=nullptr;
    if(observeRelease&&watched)Check(releaseCount==1,"observe the slot lock's actual release boundary once");
    watched=nullptr;
    clock.CheckReads(expectedReads);
    return sample;
}
void CheckAges(const std::array<mif::LatencySnapshot,3>& before,std::array<int,3> expected) {
    const auto actual=Snapshot();
    for(std::size_t i=0;i<actual.size();++i){
        const auto count=static_cast<std::uint64_t>(expected[i]>=0?1u:0u);
        const auto sum=expected[i]>=0?static_cast<unsigned>(expected[i]):0u;
        Check(actual[i].count-before[i].count==count&&actual[i].sumUs-before[i].sumUs==sum,
              "each valid age equals its start-to-common-endpoint interval");
    }
}
} // namespace

BOOL QueryPerformanceFrequency(LARGE_INTEGER* frequency) {
    frequency->QuadPart=10000000;
    return TRUE;
}
BOOL QueryPerformanceCounter(LARGE_INTEGER* counter) {
    const auto index=runningScript?ticksUsed++:script.size();
    const auto step=index<ticksAvailable?script[index]:Tick{6000};
    counter->QuadPart=step.value;
    return step.available?TRUE:FALSE;
}
HANDLE CreateFileW(const wchar_t*,DWORD access,DWORD,LPVOID,DWORD,DWORD,HANDLE) {
    return SharedCreateFileW(nullptr,access,0,nullptr,0,0,nullptr);
}
BOOL WriteFile(HANDLE,const void*,DWORD size,DWORD* written,LPVOID) {
    *written=size;
    writtenBytes+=size;
    Check(writtenBytes<=logCapacity,"real writer honors cap under Raw fixture");
    return TRUE;
}
DWORD GetTempPathW(DWORD,wchar_t*) { return 0; }
void OutputDebugStringA(const char*) {}
void Sleep(DWORD cadence) {
    Check(cadence==100&&++writerWakes<20000,"cap pressure through effective camera writer cadence terminates");
    mif::Record(mif::Event::RawReportFirst);
}

int main(int argc,char** argv) {
    if(argc!=2)return 2;
    const std::string scenario=argv[1];
    mif::Settings settings;
    settings.fixCursorPosition=false;
    settings.fixCursorClip=false;
    settings.logLatencyStatistics=true;
    settings.logErrors=false;
    if(scenario=="failed-sink")fake::fileAccessDenied=true;
    if(scenario=="stopped-sink")settings.debug=settings.logCameraSamples=settings.logInputStatistics=true;
    mif::PublishSettings(settings);
    Check(diagnostics_fixture::StartParkedDiagnostics(settings)==!fake::fileAccessDenied,"real diagnostics activation follows file outcome");
    const int slot=mif_test::AcquireConsumer();
    Check(slot>=0,"actual capture startup allows test consumer");
    const auto initial=Snapshot();
    if(scenario=="endpoint-release"||scenario=="endpoint-count"){
        InitialReports();
        const auto sample=Take(slot,{{3000},{3010},{3500},{3600},{3700}},3,true,scenario=="endpoint-release");
        Check(sample.x==6&&sample.y==-10,"coherent slot snapshot carries exact deltas");
        CheckAges(initial,{250,150,230});
        Take(slot,{{4000},{4010}},2);
        CheckAges(initial,{250,150,230});
    } else if(scenario=="endpoint-failure"||scenario=="reverse"){
        InitialReports();
        const bool reverse=scenario=="reverse";
        const auto sample=Take(slot,{{2200},{2210},reverse?Tick{999}:Tick{3500,false}},3);
        Check(sample.x==6&&sample.y==-10,"missing or backward endpoint preserves input delivery");
        CheckAges(initial,{-1,-1,-1});
    } else if(scenario=="partial"||scenario=="paused"){
        {
            const bool paused=scenario=="paused";
            Script clock{{1000},{1100},{1110},paused?Tick{1000}:Tick{1200,false},{1300}};
            Emit(0,0,RI_MOUSE_LEFT_BUTTON_DOWN|RI_MOUSE_WHEEL,120);
            clock.CheckReads(5);
        }
        const auto sample=Take(slot,{{2000},{2010},scenario=="paused"?Tick{1000}:Tick{3500}},3);
        Check(sample.x==0&&sample.y==0&&sample.wheel==120&&sample.buttons==1,"wheel and button-only delivery creates a timed snapshot");
        CheckAges(initial,scenario=="paused"?std::array<int,3>{0,0,0}:std::array<int,3>{250,250,-1});
    } else if(scenario=="remainder"){
        constexpr LONG upper=(std::numeric_limits<LONG>::max)(),lower=(std::numeric_limits<LONG>::min)();
        InitialReports(upper,lower);
        auto sample=Take(slot,{{3000},{3010},{3500}},3);
        Check(sample.x==upper&&sample.y==lower,"first Take clamps each signed LONG boundary");
        CheckAges(initial,{250,150,230});
        const auto first=Snapshot();
        sample=Take(slot,{{3600},{3610},{4000}},3);
        Check(sample.x==upper&&sample.y==lower,"second Take drains exact remainder");
        CheckAges(first,{300,200,280});
        const auto second=Snapshot();
        Take(slot,{{4100},{4110}},2);
        CheckAges(second,{-1,-1,-1});
    } else if(scenario=="epochs"){
        InitialReports();
        rawmouse::Reset(slot);
        Check(Take(slot,{{2200},{2210}},2).x==0,"reset drops previous movement and stamps");
        InitialReports();
        rawmouse::FlushFocusEpoch(true);
        Check(Take(slot,{{2300},{2310}},2).x==0,"focus epoch drops previous movement and stamps");
        InitialReports();
        rawmouse::SetConsumerEnabled(slot,false);
        Take(slot,{{2400},{2410}},2,false);
        Check(rawmouse::SetConsumerEnabled(slot,true),"lifecycle can activate a fresh slot epoch");
        Check(Take(slot,{{2500},{2510}},2).x==0,"reactivation retains no old ages");
        Take(rawmouse::kInvalidSlot,{},0,false);
        CheckAges(initial,{-1,-1,-1});
    } else if(scenario=="failed-sink"||scenario=="stopped-sink"){
        if(scenario=="stopped-sink"){
            Check(mif::InputStatisticsEnabled()&&mif::LatencyStatisticsEnabled()&&mif::CameraSamplesEnabled(),
                  "all requested optional producers are initially live");
            Check(diagnostics_fixture::parkedEntry!=nullptr,"real CRT start left the writer callback parked");
            diagnostics_fixture::parkedEntry(diagnostics_fixture::parkedContext);
            Check(mif::EffectiveRuntimeDiagnostics().phase==mif::DiagnosticPhase::CapacityReached&&writerWakes>1000,
                  "real writer exhausted the bounded file");
            mif::DrainDiagnostics([](mif::Event,unsigned,unsigned,void*) noexcept {},nullptr);
        }
        Script clock{};
        Emit(7,-13,RI_MOUSE_LEFT_BUTTON_DOWN|RI_MOUSE_WHEEL,120);
        mif::CaptureCameraTrace(0,MouseSample{},ReadCamera,nullptr);
        clock.CheckReads(0);
        const auto sample=Take(slot,{},0);
        Check(sample.x==7&&sample.y==-13&&sample.wheel==120&&sample.buttons==1,
              "input continues after diagnostics stop without optional QPC or histogram");
        Check(cameraReads==0&&mif::cameraTraceCount==0,"disabled producer does not probe or queue camera data");
        mif::DrainDiagnostics([](mif::Event event,unsigned,unsigned,void*) noexcept {
            Check(event!=mif::Event::InputReports&&event!=mif::Event::AccumulatedX&&event!=mif::Event::ConsumedX,
                  "actual Raw producer and consumer publish no input counters after revocation");
        },nullptr);
        CheckAges(initial,{-1,-1,-1});
    } else return 2;
    rawmouse::ReleaseSlot(slot);
    std::printf("PASS: %s\n",argv[1]);
}
