#include "camera_probe.h"
#include "config.h"
#include "input_timing.h"
#include "logger_runtime.h"
#include "sensitivity_fix.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <string>
#include <thread>
#include <vector>

namespace {
constexpr std::size_t logCapacity=1024*1024;
constexpr std::size_t metadataCapTarget=logCapacity-16;
HANDLE const fileHandle=reinterpret_cast<HANDLE>(71);
HANDLE const threadHandle=reinterpret_cast<HANDLE>(72);
DWORD (*writer)(LPVOID)=nullptr;
LPVOID writerContext=nullptr;
unsigned writes=0,fileCloses=0,threadCloses=0,coverageReads=0;
unsigned sleeps=0;
DWORD cadence=0;
unsigned failWrite=0,shortWrite=0;
unsigned qpcReads=0,qpfReads=0,probeReads=0,probeLocks=0;
unsigned coverageAtMetadata=0;
LONGLONG clockFrequency=1000000,clockTicks=100;
ULONGLONG uptime=1;
bool frequencyAvailable=true,counterAvailable=true;
bool failPreferred=false,allowTemp=false,failThread=false,runBeforeReturn=false;
bool assertDisabledInClose=false;
std::vector<std::wstring> paths;
std::string file,debugger,scenario;

void Check(bool condition,const char* message) {
    if(!condition){
        std::fprintf(stderr,"FAIL: %s\n",message);
        std::exit(1);
    }
}
bool Contains(const char* value) { return file.find(value)!=std::string::npos; }
void Effective(bool input,bool latency,bool camera,mif::DiagnosticPhase phase) {
    const auto effective=mif::EffectiveRuntimeDiagnostics();
    Check(effective.phase==phase,"writer phase matches its resource state");
    Check(mif::InputStatisticsEnabled()==input&&mif::LatencyStatisticsEnabled()==latency&&
          mif::CameraSamplesEnabled()==camera,"producer capabilities match effective sink policy");
    if(phase!=mif::DiagnosticPhase::Running)Check(effective.categories==0,"inactive writer exposes no categories");
}

bool CameraRead(std::uintptr_t address,void* data,std::size_t bytes,void*) noexcept {
    ++probeReads;
    if(address==0xB6F028+0x59){*static_cast<unsigned char*>(data)=0;return true;}
    if(address==0xB6F028+0x174){
        std::memset(data,0,bytes);
        const float fov=70;
        std::memcpy(static_cast<unsigned char*>(data)+0xB4,&fov,sizeof(fov));
        return true;
    }
    if(address==0xC3EFA4||address==0xB7CB5C){
        const float value=1;
        std::memcpy(data,&value,sizeof(value));
        return true;
    }
    return false;
}
void Produce() {
    const auto start=mif::InputTimestamp();
    mif::RecordInputDuration(mif::LatencyMetric::RawBurst,start);
    mif::CaptureCameraTrace(0,MouseSample{},CameraRead,nullptr);
    if(mif::InputStatisticsEnabled())mif::Record(mif::Event::InputReports);
}
void CheckProducerOff() {
    const auto clockBefore=qpcReads,probeBefore=probeReads,locksBefore=probeLocks;
    const auto tracesBefore=mif::cameraTraceCount;
    const auto latencyBefore=mif::InputLatency(mif::LatencyMetric::RawBurst).Snapshot().count;
    for(int i=0;i<8;++i)Produce();
    Check(qpcReads==clockBefore&&probeReads==probeBefore&&probeLocks==locksBefore,
          "inactive sink performs no optional QPC, memory reads or queue locking");
    Check(mif::cameraTraceCount==tracesBefore&&mif::InputLatency(mif::LatencyMetric::RawBurst).Snapshot().count==latencyBefore,
          "inactive sink leaves camera queue and histogram untouched");
    mif::DrainDiagnostics([](mif::Event e,unsigned,unsigned,void*) noexcept {
        Check(e!=mif::Event::InputReports,"inactive sink publishes no optional input counters");
    },nullptr);
}

// Fill with actual event lines. Changing only timestamp digits lets the same
// writer reach the exact cap or reject a complete line that exceeds it by one.
void FillLog(std::size_t goal) {
    constexpr char base[]="uptime_ms=1 event=raw.first_report_received count=1 last_code=0\r\n";
    constexpr std::size_t width=sizeof(base)-1;
    const auto left=goal-file.size();
    const auto extra=(std::min)(left%width,std::size_t{19});
    uptime=1;
    for(std::size_t i=0;i<extra;++i)uptime*=10;
    mif::Record(mif::Event::RawReportFirst);
}
} // namespace

HANDLE CreateFileW(const wchar_t* path,DWORD access,DWORD share,LPVOID,DWORD creation,DWORD,HANDLE) {
    Check(access==GENERIC_WRITE&&share==FILE_SHARE_READ&&creation==CREATE_ALWAYS,"log open uses file writer contract");
    Check(mif::EffectiveRuntimeDiagnostics().phase==mif::DiagnosticPhase::Starting,"open precedes capability publication");
    paths.emplace_back(path);
    return paths.size()==1&&failPreferred?INVALID_HANDLE_VALUE:fileHandle;
}
BOOL WriteFile(HANDLE handle,const void* data,DWORD size,DWORD* written,LPVOID) {
    Check(handle==fileHandle,"writes use the file handle");
    const auto effective=mif::EffectiveRuntimeDiagnostics();
    if(!writer)Check(effective.phase==mif::DiagnosticPhase::Starting&&effective.categories==0,
                    "header and bootstrap events precede capability publication");
    ++writes;
    if(writes==failWrite)return FALSE;
    *written=writes==shortWrite?size-1:size;
    file.append(static_cast<const char*>(data),*written);
    Check(file.size()<=logCapacity,"sink never writes beyond its cap");
    return TRUE;
}
DWORD GetTempPathW(DWORD capacity,wchar_t* path) {
    constexpr wchar_t temp[]=L"C:\\Temp\\";
    if(!allowTemp||capacity<sizeof(temp)/sizeof(*temp))return 0;
    std::wmemcpy(path,temp,sizeof(temp)/sizeof(*temp));
    return static_cast<DWORD>(sizeof(temp)/sizeof(*temp)-1);
}
void OutputDebugStringA(const char* message) { debugger+=message; }
HANDLE CreateThread(LPVOID,std::size_t,DWORD (*entry)(LPVOID),LPVOID context,DWORD,DWORD*) {
    Check(mif::EffectiveRuntimeDiagnostics().phase==mif::DiagnosticPhase::Running,
          "activation precedes the first possible writer callback");
    if(failThread)return nullptr;
    writer=entry;
    writerContext=context;
    if(runBeforeReturn)writer(writerContext);
    return threadHandle;
}
BOOL CloseHandle(HANDLE handle) {
    if(handle==fileHandle){
        ++fileCloses;
        if(assertDisabledInClose)Check(mif::EffectiveRuntimeDiagnostics().categories==0,"revocation precedes file close");
        return TRUE;
    }
    if(handle==threadHandle){++threadCloses;return TRUE;}
    return FALSE;
}
ULONGLONG GetTickCount64() { return uptime; }
void Sleep(DWORD ms) {
    cadence=ms;
    ++sleeps;
    if(scenario=="cap-exact"||scenario=="cap-insufficient"){
        Check(sleeps<20000,"writer exits immediately at the cap");
        FillLog(logCapacity+(scenario=="cap-exact"?0u:1u));
        return;
    }
    if(scenario=="cap-metadata"){
        Check(sleeps<20000,"writer exits promptly when metadata cannot fit");
        frequencyAvailable=file.size()==metadataCapTarget;
        if(frequencyAvailable){
            coverageAtMetadata=coverageReads;
            mif::CaptureCameraTrace(0,MouseSample{},CameraRead,nullptr);
        }else FillLog(metadataCapTarget);
        return;
    }
    if(scenario=="cap-pressure"){
        Check(sleeps<16,"bounded writes eventually exhaust the file under pressure");
        for(unsigned i=0;i<1028;++i)Produce();
        return;
    }
    if(scenario=="metadata-short"){
        Check(sleeps==1,"metadata failure exits during the first wake");
        shortWrite=writes+1;
        return;
    }
    if(scenario=="inline-exit"||scenario=="write-failure"||scenario=="short-write"||sleeps==3){
        if(scenario=="short-write")shortWrite=writes+1;
        else failWrite=writes+1;
        mif::Record(mif::Event::HookExportReady);
    } else if(sleeps==2){
        mif::Record(mif::Event::RawStopped,5);
    }
    Check(sleeps<=3,"writer leaves on a terminal write");
}
void AcquireSRWLockExclusive(SRWLOCK*) { ++probeLocks; }
void ReleaseSRWLockExclusive(SRWLOCK*) {}
BOOL QueryPerformanceFrequency(LARGE_INTEGER* frequency) {
    ++qpfReads;
    frequency->QuadPart=clockFrequency;
    return frequencyAvailable?TRUE:FALSE;
}
BOOL QueryPerformanceCounter(LARGE_INTEGER* counter) {
    ++qpcReads;
    counter->QuadPart=clockTicks;
    return counterAvailable?TRUE:FALSE;
}
namespace mif {
unsigned CurrentCameraCoverage(unsigned) noexcept {
    ++coverageReads;
    return CameraAngularNormalized;
}
}

namespace {
void Policy(unsigned bits) {
    mif::Settings s;
    s.debug=(bits&1u)!=0;
    s.logErrors=(bits&2u)!=0;
    s.logInputStatistics=(bits&4u)!=0;
    s.logLatencyStatistics=(bits&8u)!=0;
    s.logCameraSamples=(bits&16u)!=0;
    const bool wanted=s.debug||s.logErrors||s.logInputStatistics||s.logLatencyStatistics;
    const bool histogram=s.logInputStatistics||s.logLatencyStatistics;
    const bool camera=s.debug&&s.logCameraSamples;
    const bool verbose=s.debug||s.logInputStatistics;
    mif::PublishSettings(s);
    mif::Record(mif::Event::ProxyCreated,7);
    assertDisabledInClose=true;
    Check(mif::StartDiagnostics(L"preferred",s),"profile starts or remains intentionally disabled");
    Effective(s.logInputStatistics,histogram,camera,wanted?mif::DiagnosticPhase::Running:mif::DiagnosticPhase::Disabled);
    if(!wanted){
        Check(paths.empty()&&writes==0&&writer==nullptr&&fake::beginThreadCalls==0,"unrequested writer does not open files or make threads");
        CheckProducerOff();
        return;
    }
    const auto effective=mif::EffectiveRuntimeDiagnostics();
    Check(effective.Has(mif::DiagnosticCategory::Errors)==s.logErrors&&
          effective.Has(mif::DiagnosticCategory::Verbose)==verbose,"error and verbose policy are independent");
    Check(paths.size()==1&&writes==2&&writer!=nullptr&&threadCloses==1&&Contains("event=consumer.created "),
          "header and essential bootstrap event are written while writer is parked");
    mif::Record(mif::Event::BufferGrown,4096);
    mif::Record(mif::Event::BufferBudgetYield);
    mif::Record(mif::Event::CameraPathActive,3);
    mif::Record(mif::Event::RawStopped);
    Produce();
    Check(qpcReads==static_cast<unsigned>(histogram)*2u+static_cast<unsigned>(camera)&&
          probeReads==(camera?5u:0u)&&mif::cameraTraceCount==static_cast<std::size_t>(camera),
          "producers observe only the enabled software clocks and camera probe");
    writer(writerContext);
    Check(Contains("metric=raw_burst ")==histogram&&Contains("event=raw.reports ")==s.logInputStatistics,
          "histograms and input counters have independent categories");
    Check(Contains("mean_available=1")==histogram&&Contains("percentiles_available=1")==histogram,
          "valid zero timing is explicitly available");
    Check(Contains("camera_sample ")==camera&&Contains("camera_trace qpc_frequency_hz=")==camera&&cadence==(camera?100u:1000u),
          "camera metadata, rows and fast cadence require effective trace");
    Check(Contains("raw.buffer_capacity_bytes")==verbose&&Contains("raw.drain_budget_yield")==s.logInputStatistics&&
          Contains("camera.site_active")==verbose,"normal events never use error filtering");
    Check(Contains("event=raw.stopped count=1 last_code=0\r\n")==verbose&&
          Contains("event=raw.stopped count=1 last_code=5\r\n")==s.logErrors,"normal and failed stops use independent filters");
    Effective(false,false,false,mif::DiagnosticPhase::WriteFailed);
    Check(fileCloses==1&&sleeps==3,"writer close is terminal and prompt");
    CheckProducerOff();
}

void Lifecycle() {
    mif::Settings s;
    s.debug=true;
    s.logInputStatistics=true;
    s.logCameraSamples=true;
    mif::PublishSettings(s);
    assertDisabledInClose=true;
    failPreferred=scenario=="open-failure"||scenario=="temp-fallback";
    allowTemp=scenario=="temp-fallback";
    if(scenario=="header-failure")failWrite=1;
    if(scenario=="bootstrap-drain-failure"){
        failWrite=2;
        mif::Record(mif::Event::ProxyCreated);
    }
    failThread=scenario=="thread-failure";
    runBeforeReturn=scenario=="inline-exit";
    const bool started=mif::StartDiagnostics(L"preferred",s);
    auto phase=mif::DiagnosticPhase::Running;
    if(scenario=="header-failure")phase=mif::DiagnosticPhase::HeaderFailed;
    if(scenario=="open-failure")phase=mif::DiagnosticPhase::OpenFailed;
    if(scenario=="bootstrap-drain-failure"||runBeforeReturn)phase=mif::DiagnosticPhase::WriteFailed;
    if(failThread)phase=mif::DiagnosticPhase::ThreadFailed;
    if(phase!=mif::DiagnosticPhase::Running){
        Check(started==runBeforeReturn,"bootstrap return reflects whether a writer could be started");
        Check(fileCloses==(scenario=="open-failure"?0u:1u)&&!debugger.empty(),"failure closes any borrowed file and records reason");
        Effective(false,false,false,phase);
    } else {
        Check(started&&writer!=nullptr,"healthy creation parks writer");
        Effective(true,true,true,phase);
        if(allowTemp)Check(paths.size()==2&&paths[1].find(L"C:\\Temp\\ModernInputFix-")==0,"preferred failure uses temp fallback");
        if(scenario=="metadata-short"){
            // Exact path: a trace is queued, metadata fails, the writer must
            // leave before draining or formatting the pending sample.
            mif::CaptureCameraTrace(0,MouseSample{},CameraRead,nullptr);
        }
        writer(writerContext);
        if(scenario=="short-write"||scenario=="metadata-short")phase=mif::DiagnosticPhase::ShortWrite;
        else if(scenario.find("cap-")==0)phase=mif::DiagnosticPhase::CapacityReached;
        else phase=mif::DiagnosticPhase::WriteFailed;
        Effective(false,false,false,phase);
        Check(fileCloses==1,"the writer alone closes the file after transfer");
        if(scenario=="cap-exact")Check(file.size()==logCapacity,"exactly fitting last event revokes the writer immediately");
        if(scenario=="cap-insufficient")Check(file.size()<logCapacity,"oversized next line is never partially written");
        if(scenario=="cap-pressure")Check(Contains("camera_sample ")&&Contains("metric=raw_burst "),"the cap test drains real pressure");
        if(scenario=="cap-metadata")Check(file.size()==metadataCapTarget&&mif::cameraTraceCount==1&&coverageReads==coverageAtMetadata,
            "insufficient space for metadata revokes collection before trace and coverage drains");
        if(scenario=="metadata-short")Check(mif::cameraTraceCount==1&&coverageReads==0&&!Contains("camera_sample "),
            "metadata failure leaves all subsequent drain phases untouched");
    }
    const auto oldOpens=paths.size(),oldWrites=file.size();
    Check(!mif::StartDiagnostics(L"another",s)&&paths.size()==oldOpens&&file.size()==oldWrites,
          "a failed or exhausted writer cannot relaunch");
    CheckProducerOff();
}

void ClockCases() {
    const auto min=(std::numeric_limits<LONGLONG>::min)();
    const auto max=(std::numeric_limits<LONGLONG>::max)();
    clockFrequency=10000000;
    inputclock::Initialize();
    const auto reads=qpcReads;
    Check(inputclock::MicrosBetween(70,70)==0&&inputclock::MicrosBetween(70,71)==0,
          "equal ticks and positive submicrosecond intervals are valid zeros");
    Check(inputclock::MicrosBetween(71,70)==-1,"backward submicrosecond time cannot become valid zero");
    Check(inputclock::MicrosBetween(0,70)==-1&&inputclock::MicrosBetween(-5,0)==-1,"zero is an unavailable stamp");
    Check(inputclock::MicrosBetween(70,100)==3,"conversion uses initialized QPF");
    clockFrequency=max;
    inputclock::Initialize();
    Check(inputclock::MicrosBetween(min,max)==2000000,"full signed tick span computes without signed overflow");
    Check(inputclock::MicrosBetween(1,max-1)==999999,"large fractional interval stays precise");
    clockFrequency=1;
    inputclock::Initialize();
    Check(inputclock::MicrosBetween(min,max)==max&&inputclock::MicrosBetween(max,min)==-1,"forward ages saturate and reverse ages fail");
    frequencyAvailable=false;
    inputclock::Initialize();
    Check(inputclock::MicrosBetween(70,80)==-1&&qpcReads==reads,"pure conversion neither requires nor queries QPC");
}

void HistogramCases() {
    constexpr auto upper=(std::numeric_limits<unsigned>::max)();
    std::atomic<unsigned> counter{upper-1};
    Check(!mif::detail::SaturatingAdd(counter,1)&&counter==upper,"a production counter represents exact saturation boundary");
    Check(!mif::detail::SaturatingAdd(counter,0)&&mif::detail::SaturatingAdd(counter,1)&&counter==upper,
          "zero delta preserves capacity and a lost unit cannot wrap");
    // Exercise the production LONGLONG -> histogram boundary, not just Record(unsigned).
    // A suspended client may report an age of more than ~71 minutes.
    mif::detail::PublishDiagnostics(mif::DiagnosticPhase::Running,
        static_cast<unsigned>(mif::DiagnosticCategory::LatencyStatistics));
    mif::RecordInputElapsed(mif::LatencyMetric::OldestInputAge, static_cast<LONGLONG>(upper) + 1);
    const auto longAge = mif::InputLatency(mif::LatencyMetric::OldestInputAge).Snapshot();
    Check(longAge.count == 1 && longAge.sumSaturated && !longAge.binsSaturated &&
          !longAge.MeanAvailable() && !longAge.PercentilesAvailable(),
          "unrepresentable single duration must not be reported as an exact mean/bucket upper bound");
    mif::detail::LatencyOutputState lastLongAge;
    char ageRow[512]{};
    Check(mif::detail::FormatLatencyRow(ageRow, sizeof(ageRow), 5, mif::LatencyMetric::OldestInputAge,
          longAge, lastLongAge) > 0 && std::strstr(ageRow, "max_lower_bound=1"),
          "an out-of-range sample explicitly marks the capped maximum as a lower bound");

    mif::LatencyHistogram ordinary;
    ordinary.Record(upper);
    auto snap=ordinary.Snapshot();
    Check(snap.sumUs==upper&&snap.MeanAvailable()&&snap.maximumUs==upper,"exact sum capacity preserves the measured mean");
    ordinary.Record(1);
    snap=ordinary.Snapshot();
    Check(snap.count==2&&snap.sumSaturated&&!snap.binsSaturated&&!snap.MeanAvailable()&&
          snap.PercentilesAvailable()&&snap.PercentileUpper(100)==upper,"sum-only loss preserves bin percentiles and max");

    mif::detail::BasicLatencyHistogram<std::uint8_t> compact;
    for(unsigned i=0;i<255;++i)compact.Record(0);
    const auto exact=compact.Snapshot();
    Check(exact.count==255&&exact.MeanAvailable()&&exact.PercentilesAvailable()&&exact.PercentileUpper(50)==0,
          "exact bin capacity preserves availability and true zero percentile");
    char row[512]{};
    mif::detail::LatencyOutputState previous;
    Check(mif::detail::FormatLatencyRow(row,sizeof(row),0,mif::LatencyMetric::RawBurst,exact,previous)>0,
          "writer emits the exact-capacity sample");
    compact.Record(0);
    const auto lost=compact.Snapshot();
    Check(lost.count==exact.count&&lost.sumUs==0&&lost.binsSaturated&&!lost.sumSaturated&&
          !lost.MeanAvailable()&&!lost.PercentilesAvailable(),"extra zero loses only bin and leaves a count lower bound");
    Check(mif::detail::FormatLatencyRow(row,sizeof(row),1,mif::LatencyMetric::RawBurst,lost,previous)>0&&
          std::strstr(row,"count_lower_bound=1")&&std::strstr(row,"mean_available=0")&&std::strstr(row,"percentiles_available=0"),
          "writer emits loss alone even when count, sum and maximum remain identical");
    Check(mif::detail::FormatLatencyRow(row,sizeof(row),2,mif::LatencyMetric::RawBurst,lost,previous)==0,
          "identical loss observation is not emitted twice");
    compact.Record(255);
    compact.Record(256);
    snap=compact.Snapshot();
    Check(snap.count==257&&snap.binsSaturated&&snap.sumSaturated&&snap.maximumUs==256,
          "with both losses the count bound grows monotonically and maximum remains measured");

    mif::LatencyHistogram zeros;
    for(unsigned i=0;i<999;++i)zeros.Record(0);
    Check(!zeros.Snapshot().Percentile999Available(),"P99.9 is not available for 999 samples");
    zeros.Record(0);
    const auto tail=zeros.Snapshot();
    Check(tail.Percentile999Available()&&tail.PercentileUpperPermille(999)==0,"1000 samples make true zero P99.9 available");

    mif::LatencyHistogram concurrent;
    std::vector<std::thread> producers;
    for(unsigned i=1;i<=4;++i)producers.emplace_back([&,i]{for(unsigned j=0;j<10000;++j)concurrent.Record(i);});
    for(auto& producer:producers)producer.join();
    snap=concurrent.Snapshot();
    Check(snap.count==40000&&snap.sumUs==100000&&snap.maximumUs==4&&snap.MeanAvailable(),"quiescent snapshot accounts for parallel producers exactly");
}
} // namespace

int main(int argc,char** argv) {
    if(argc!=2)return 2;
    scenario=argv[1];
    inputclock::Initialize();
    if(scenario.find("policy-")==0)Policy(static_cast<unsigned>(std::strtoul(argv[1]+7,nullptr,10)));
    else if(scenario=="clock")ClockCases();
    else if(scenario=="histogram")HistogramCases();
    else Lifecycle();
    std::printf("PASS: %s\n",argv[1]);
}
