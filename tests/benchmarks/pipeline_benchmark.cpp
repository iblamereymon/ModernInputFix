// Actual capture source, with explicit host Windows API/synchronization doubles.
#include <windows.h>
#include <chrono>
#include <ctime>
#include <array>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>
#include <cstdint>
#if defined(MIF_UPSTREAM)
#define clock upstreamclock
#endif
#include MIF_RAW_SOURCE_PATH
#if !defined(MIF_BENCH_010)
#if defined(MIF_UPSTREAM)
#undef clock
namespace upstreamclock {
#else
namespace inputclock {
#endif
void Initialize(){}
LONGLONG MicrosSince(LONGLONG before,LONGLONG* now){*now=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();return (*now-before)/1000;}
}
#endif
// Explicit declarations bypass tests/support/windows.h. These imports retain
// Win32 stdcall ABI even though that boundary header defines WINAPI as empty.
#if defined(_WIN32)
namespace benchmark_win32 {
struct FileTime { std::uint32_t low,high; };
extern "C" __declspec(dllimport) int __stdcall GetProcessTimes(void*,FileTime*,FileTime*,FileTime*,FileTime*);
#if defined(MIF_BENCH_010)
extern "C" __declspec(dllimport) int __stdcall QueryPerformanceCounter(void*);
extern "C" __declspec(dllimport) int __stdcall QueryPerformanceFrequency(void*);
#endif
}
#endif
static std::int64_t ProcessCpuNs(){
#if defined(_WIN32)
 benchmark_win32::FileTime creation{},exit{},kernel{},user{};
 if(!benchmark_win32::GetProcessTimes(reinterpret_cast<void*>(static_cast<std::intptr_t>(-1)),&creation,&exit,&kernel,&user)){
  std::fputs("GetProcessTimes failed\n",stderr);std::abort();
 }
 return static_cast<std::int64_t>(((static_cast<std::uint64_t>(kernel.high)<<32)|kernel.low)+
   ((static_cast<std::uint64_t>(user.high)<<32)|user.low))*100;
#else
 return static_cast<std::int64_t>(static_cast<double>(std::clock())*1e9/CLOCKS_PER_SEC);
#endif
}
#if defined(MIF_BENCH_010)
// Production clock.cpp is linked by run_010. Only the OS boundary is supplied.
BOOL QueryPerformanceFrequency(LARGE_INTEGER* value){
#if defined(_WIN32)
 return benchmark_win32::QueryPerformanceFrequency(value);
#else
 value->QuadPart=1000000000;return TRUE;
#endif
}
BOOL QueryPerformanceCounter(LARGE_INTEGER* value){
#if defined(_WIN32)
 return benchmark_win32::QueryPerformanceCounter(value);
#else
 value->QuadPart=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();return TRUE;
#endif
}
#endif
namespace legacy {HWND TargetWindow(){return reinterpret_cast<HWND>(1);}void TrackCursor(){}void PostButtons(USHORT,LONG){}void RefreshTargetMetrics(){}void ResetInputState(){}}
static void CheckAt(bool value,const char* expression,int line){
 if(!value){std::fprintf(stderr,"benchmark check failed at line %d: %s\n",line,expression);std::abort();}
}
#define Check(expression) CheckAt((expression),#expression,__LINE__)
static void PrepareStream(unsigned reports){
 boundary::rawBufferStream=true;boundary::rawBufferPacketBytes=40;boundary::rawBufferOffset=0;boundary::rawBufferCount=reports;
 boundary::rawBuffer.assign(reports*40,0);
 for(unsigned i=0;i<reports;++i){auto* p=boundary::rawBuffer.data()+i*40;
  const unsigned size=40;const int x=3,y=-7;const USHORT flags=i%20==0?RI_MOUSE_RIGHT_BUTTON_DOWN:i%20==1?RI_MOUSE_RIGHT_BUTTON_UP:i%20==2?RI_MOUSE_WHEEL:0;const SHORT wheel=120;
  std::memcpy(p+4,&size,4);std::memcpy(p+20,&flags,2);std::memcpy(p+22,&wheel,2);std::memcpy(p+28,&x,4);std::memcpy(p+32,&y,4);
 }
 fake::streamRawMessages=true;fake::streamTimerPending=true;fake::streamTimerDispatches=0;fake::streamRemainingAtControl=0;
 fake::rawReads=0;boundary::bufferCalls=0;fake::messageCalls=0;fake::peeked=0;fake::queuedRawMessages=reports;
}
#if !defined(MIF_BENCH_010)
int main(){
#if !defined(MIF_UPSTREAM)
 mif::Settings settings;settings.bufferedInput=true;mif::PublishSettings(settings);
#endif
 const int slot=rawmouse::AcquireSlot();rawmouse::g_foreground=true;
 std::puts("path,rate,samples,reports,mean_ns_per_report,p95_sample_ns_per_report,p99_sample_ns_per_report,mean_ns_per_burst,cpu_ns_per_report,individual_api_calls,buffered_api_calls,message_loop_calls,controls_dispatched,remaining_at_first_control,sum_x,sum_y,sum_wheel,median_ns_per_report,min_ns_per_report,max_ns_per_report,throughput_reports_per_second,integrity");
 for(bool queued:{false,true})for(unsigned rate:{125u,250u,500u,1000u,2000u,4000u,8000u}){
  std::array<double,101> samples{};std::int64_t total=0,totalCpu=0,sumX=0,sumY=0,sumWheel=0;
  unsigned callsData=0,callsBuffer=0,messages=0,controls=0,remaining=0;
  // Fixed warm-up; not counted in timed samples.
  RAWMOUSE warm{};warm.lLastX=1;for(unsigned i=0;i<1000;++i)rawmouse::AccumulateMouse(warm);rawmouse::Reset(slot);
  for(auto& sample:samples){
   rawmouse::Reset(slot);
   if(queued)PrepareStream(rate);
   const auto cpuStart=ProcessCpuNs();const auto started=std::chrono::steady_clock::now();
   if(queued)rawmouse::RawInputThread(nullptr);
   else for(unsigned i=0;i<rate;++i){RAWMOUSE m{};m.lLastX=3;m.lLastY=-7;m.usButtonFlags=i%20==0?RI_MOUSE_RIGHT_BUTTON_DOWN:i%20==1?RI_MOUSE_RIGHT_BUTTON_UP:i%20==2?RI_MOUSE_WHEEL:0;m.usButtonData=120;rawmouse::AccumulateMouse(m);}
   MouseSample result;rawmouse::Take(slot,&result);
   const auto ns=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-started).count();totalCpu+=ProcessCpuNs()-cpuStart;
   Check(result.x==static_cast<LONG>(3*rate)&&result.y==-static_cast<LONG>(7*rate));
   const unsigned wheels=(rate+17)/20;Check(result.wheel==static_cast<LONG>(wheels*120));
   Check((result.buttons&2)!=0);sumX+=result.x;sumY+=result.y;sumWheel+=result.wheel;
   total+=ns;sample=static_cast<double>(ns)/rate;
   if(queued){callsData+=fake::rawReads;callsBuffer+=boundary::bufferCalls;messages+=fake::messageCalls;controls+=fake::streamTimerDispatches;remaining=fake::streamRemainingAtControl;Check(boundary::rawBufferCount==0&&fake::streamTimerDispatches==1);}
  }
  std::sort(samples.begin(),samples.end());const auto events=rate*samples.size();
  std::printf("%s,%u,101,%zu,%.3f,%.3f,%.3f,%.3f,%.3f,%u,%u,%u,%u,%u,%lld,%lld,%lld,%.3f,%.3f,%.3f,%.3f,PASS\n",queued?"queued_fake_win32":"capture_accumulate",rate,events,
    static_cast<double>(total)/events,samples[95],samples[99],static_cast<double>(total)/samples.size(),static_cast<double>(totalCpu)/events,
    callsData,callsBuffer,messages,controls,remaining,static_cast<long long>(sumX),static_cast<long long>(sumY),static_cast<long long>(sumWheel),samples[50],samples.front(),samples.back(),1e9*events/static_cast<double>(total));
 }
#if defined(MIF_CURRENT_STATS)
 mif::Settings instrumented;instrumented.logInputStatistics=true;mif::PublishSettings(instrumented);
 for(unsigned i=0;i<10000;++i){RAWMOUSE m{};m.lLastX=3;m.lLastY=-7;rawmouse::AccumulateMouse(m);MouseSample result;rawmouse::Take(slot,&result);}
 for(unsigned i=0;i<static_cast<unsigned>(mif::LatencyMetric::Count);++i){const auto metric=static_cast<mif::LatencyMetric>(i);const auto s=mif::InputLatency(metric).Snapshot();
  if(s.count)std::fprintf(stderr,"metric=%s count=%llu mean_us=%.3f median_upper_us=%u p95_upper_us=%u p99_upper_us=%u max_us=%u sum_saturated=%u\n",mif::LatencyName(metric),static_cast<unsigned long long>(s.count),s.sumSaturated?-1.0:static_cast<double>(s.sumUs)/s.count,s.PercentileUpper(50),s.PercentileUpper(95),s.PercentileUpper(99),s.maximumUs,s.sumSaturated?1u:0u);
 }
#endif
 rawmouse::ReleaseSlot(slot);
}

#else
// 0.10 runner: the exact fixture and production clock are shared by all sources.
// Calls remain synthetic and unpaced, including when native QPC/SRW are selected.
static RAWMOUSE Report(unsigned i){
 RAWMOUSE mouse{};mouse.lLastX=3;mouse.lLastY=-7;
 mouse.usButtonFlags=i%20==0?RI_MOUSE_RIGHT_BUTTON_DOWN:i%20==1?RI_MOUSE_RIGHT_BUTTON_UP:i%20==2?RI_MOUSE_WHEEL:0;
 mouse.usButtonData=120;return mouse;
}
int main(int argc,char** argv){
 unsigned sampleCount=101;
 if(argc>=2)sampleCount=static_cast<unsigned>(std::strtoul(argv[1],nullptr,10));
 Check(sampleCount>=3&&sampleCount<=10001);
#if defined(_MSC_VER)
 static_assert(sizeof(void*)==4,"run_010 requires the MSVC x86 Developer Prompt");
#endif
 FILE* raw=nullptr;
 if(argc>=3){
#if defined(_MSC_VER)
  Check(fopen_s(&raw,argv[2],"w")==0);
#else
  raw=std::fopen(argv[2],"w");
#endif
  Check(raw!=nullptr);std::fputs("path,rate,sample,reports,wall_ns,ns_per_report\n",raw);
 }
 inputclock::Initialize();
 struct Profile {const char* name;bool queued,buffered,diagnostics;unsigned consumers;bool notification;};
 const Profile profiles[]={
  {"capture_default",false,false,false,1,false},
  {"capture_diagnostics",false,false,true,1,false},
  {"capture_four_consumers_notifications",false,false,false,4,true},
  {"queued_individual_default",true,false,false,1,false},
  {"queued_buffered_low_latency",true,true,false,1,false},
  {"queued_buffered_diagnostics",true,true,true,1,false}
 };
 std::puts("path,rate,samples,reports,mean_ns_per_report,p95_sample_ns_per_report,p99_sample_ns_per_report,mean_ns_per_burst,cpu_ns_per_report,individual_api_calls,buffered_api_calls,message_loop_calls,controls_dispatched,remaining_at_first_control,sum_x,sum_y,sum_wheel,median_ns_per_report,min_ns_per_report,max_ns_per_report,throughput_reports_per_second,consumer_snapshots,notification_calls,integrity");
 for(const auto& profile:profiles){
  mif::Settings settings;settings.bufferedInput=profile.buffered;
  settings.logInputStatistics=profile.diagnostics;settings.logLatencyStatistics=profile.diagnostics;mif::PublishSettings(settings);
  std::vector<int> slots;
  const HANDLE event=profile.notification?CreateEventW(nullptr,FALSE,FALSE,nullptr):nullptr;
  if(profile.notification)Check(event!=nullptr);
  for(unsigned i=0;i<profile.consumers;++i){const auto slot=rawmouse::AcquireSlot();Check(slot>=0);slots.push_back(slot);if(event)Check(rawmouse::SetNotificationEvent(slot,event));}
  rawmouse::g_foreground=true;
  for(unsigned rate:{125u,250u,500u,1000u,2000u,4000u,8000u}){
   std::vector<double> samples;std::int64_t total=0,sumX=0,sumY=0,sumWheel=0;
   unsigned callsData=0,callsBuffer=0,messages=0,controls=0,remaining=0;
   // Full representative workload warmup before each measured workload.
   const auto exercise=[&](bool measured){
    for(const auto slot:slots)rawmouse::Reset(slot);
    if(profile.queued)PrepareStream(rate);
    const auto started=std::chrono::steady_clock::now();
    if(profile.queued)rawmouse::RawInputThread(nullptr);
    else for(unsigned i=0;i<rate;++i)rawmouse::AccumulateMouse(Report(i));
    if(!profile.queued)rawmouse::SignalNotification();
    for(const auto slot:slots){MouseSample sample;rawmouse::Take(slot,&sample);
     Check(sample.x==static_cast<LONG>(3*rate)&&sample.y==-static_cast<LONG>(7*rate));
     Check(sample.wheel==static_cast<LONG>(((rate+17)/20)*120));Check((sample.buttons&2)!=0);
     if(measured){sumX+=sample.x;sumY+=sample.y;sumWheel+=sample.wheel;}
    }
    const auto ns=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-started).count();
    if(profile.queued)Check(boundary::rawBufferCount==0&&fake::streamTimerDispatches==1);
    if(measured){total+=ns;samples.push_back(static_cast<double>(ns)/rate);
     if(profile.queued){callsData+=fake::rawReads;callsBuffer+=boundary::bufferCalls;messages+=fake::messageCalls;controls+=fake::streamTimerDispatches;remaining=fake::streamRemainingAtControl;}}
   };
   for(unsigned i=0;i<3;++i)exercise(false);
   const auto signalsBefore=fake::signalCount;
   // CPU covers repeated workload including its reset, queue preparation and
   // conservation checks. Wall samples cover capture plus consumer delivery.
   const auto cpuStart=ProcessCpuNs();
   for(unsigned i=0;i<sampleCount;++i)exercise(true);
   const auto cpu=ProcessCpuNs()-cpuStart;
   const auto signals=fake::signalCount-signalsBefore;
   if(profile.notification)Check(signals==sampleCount*profile.consumers);
   if(raw)for(std::size_t i=0;i<samples.size();++i)std::fprintf(raw,"%s,%u,%zu,%u,%.0f,%.9f\n",profile.name,rate,i+1,rate,samples[i]*rate,samples[i]);
   std::sort(samples.begin(),samples.end());const auto events=static_cast<std::uint64_t>(rate)*sampleCount;
   const auto percentile=[&](unsigned p){return samples[(samples.size()*p+99)/100-1];};
   std::printf("%s,%u,%u,%llu,%.3f,%.3f,%.3f,%.3f,%.3f,%u,%u,%u,%u,%u,%lld,%lld,%lld,%.3f,%.3f,%.3f,%.3f,%llu,%u,PASS\n",
    profile.name,rate,sampleCount,static_cast<unsigned long long>(events),static_cast<double>(total)/static_cast<double>(events),percentile(95),percentile(99),static_cast<double>(total)/sampleCount,static_cast<double>(cpu)/static_cast<double>(events),
    callsData,callsBuffer,messages,controls,remaining,static_cast<long long>(sumX),static_cast<long long>(sumY),static_cast<long long>(sumWheel),percentile(50),samples.front(),samples.back(),1e9*static_cast<double>(events)/static_cast<double>(total),static_cast<unsigned long long>(sampleCount)*profile.consumers,signals);
  }
  for(const auto slot:slots)rawmouse::ReleaseSlot(slot);
  if(event)Check(CloseHandle(event)!=FALSE);
 }
 if(raw)Check(std::fclose(raw)==0);
}
#endif
