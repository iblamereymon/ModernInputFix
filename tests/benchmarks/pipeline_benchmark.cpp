// Actual capture source, with explicit host Windows API/synchronization doubles.
#include <windows.h>
#include <chrono>
#include <ctime>
#include <array>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#if defined(MIF_UPSTREAM)
#define clock upstreamclock
#endif
#include MIF_RAW_SOURCE_PATH
#if defined(MIF_UPSTREAM)
#undef clock
namespace upstreamclock {
#else
namespace inputclock {
#endif
void Initialize(){}
LONGLONG MicrosSince(LONGLONG before,LONGLONG* now){*now=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();return (*now-before)/1000;}
}
namespace legacy {HWND TargetWindow(){return reinterpret_cast<HWND>(1);}void TrackCursor(){}void PostButtons(USHORT,LONG){}void RefreshTargetMetrics(){}void ResetInputState(){}}
static void Check(bool v){if(!v)std::abort();}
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
   const auto cpuStart=std::clock();const auto started=std::chrono::steady_clock::now();
   if(queued)rawmouse::RawInputThread(nullptr);
   else for(unsigned i=0;i<rate;++i){RAWMOUSE m{};m.lLastX=3;m.lLastY=-7;m.usButtonFlags=i%20==0?RI_MOUSE_RIGHT_BUTTON_DOWN:i%20==1?RI_MOUSE_RIGHT_BUTTON_UP:i%20==2?RI_MOUSE_WHEEL:0;m.usButtonData=120;rawmouse::AccumulateMouse(m);}
   MouseSample result;rawmouse::Take(slot,&result);
   const auto ns=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-started).count();totalCpu+=std::clock()-cpuStart;
   Check(result.x==static_cast<LONG>(3*rate)&&result.y==-static_cast<LONG>(7*rate));
   const unsigned wheels=(rate+17)/20;Check(result.wheel==static_cast<LONG>(wheels*120));
   Check((result.buttons&2)!=0);sumX+=result.x;sumY+=result.y;sumWheel+=result.wheel;
   total+=ns;sample=static_cast<double>(ns)/rate;
   if(queued){callsData+=fake::rawReads;callsBuffer+=boundary::bufferCalls;messages+=fake::messageCalls;controls+=fake::streamTimerDispatches;remaining=fake::streamRemainingAtControl;Check(boundary::rawBufferCount==0&&fake::streamTimerDispatches==1);}
  }
  std::sort(samples.begin(),samples.end());const auto events=rate*samples.size();
  std::printf("%s,%u,101,%zu,%.3f,%.3f,%.3f,%.3f,%.3f,%u,%u,%u,%u,%u,%lld,%lld,%lld,%.3f,%.3f,%.3f,%.3f,PASS\n",queued?"queued_fake_win32":"capture_accumulate",rate,events,
    static_cast<double>(total)/events,samples[95],samples[99],static_cast<double>(total)/samples.size(),static_cast<double>(totalCpu)*1e9/CLOCKS_PER_SEC/events,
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
