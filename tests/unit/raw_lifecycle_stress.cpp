// Reproducible stateful differential test; all Win32 calls are test doubles.
// The oracle uses only public lifecycle events, packet fields and per-device
// button ownership, not production internals. It checks three independent
// readers, reuse/removal of 12 mouse handles (zero included), visible focus
// changes, a focus flush during OS data copy, full lease loss, and per-record
// background flags across standard and WOW64 input. See the runner for seeds.
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "raw_capture_fixture.h"
#include "../../src/raw_input.cpp"
namespace inputclock {
LONGLONG MicrosBetween(LONGLONG a,LONGLONG b) noexcept { return b >= a ? b-a:-1; }
void Initialize() {}
LONGLONG MicrosSince(LONGLONG,LONGLONG* now) { *now=10; return 0; }
}
namespace legacy {
HWND TargetWindow(){return nullptr;} void TrackCursor(){} void PostButtons(USHORT,LONG){} void RefreshTargetMetrics(){} void ResetInputState(){}
}
namespace {
constexpr unsigned N=12;
struct Expected {
  LONG x=0,y=0,w=0,h=0; unsigned held=0; std::array<unsigned,N> latch{};
};
struct State {
  std::array<Expected,3> s{}; std::array<bool,3> enabled{{true,true,true}};
  std::array<unsigned,N> held{}; std::array<bool,N> used{};
  std::uint32_t seed=0,u=0; unsigned step=0,checks=0;
  std::array<int,3> slots{};
  unsigned next(){u^=u<<13;u^=u>>17;u^=u<<5;return u;}
  void die(const char* why, unsigned slot=0) { std::fprintf(stderr,"FAIL %s seed=%u step=%u slot=%u\n",why,seed,step,slot);std::exit(1); }
  unsigned allheld(){unsigned v=0;for(auto x:held)v|=x;return v;}
  void accept(unsigned d,LONG x,LONG y,LONG wheel,USHORT edges){
    used[d]=true;unsigned down=0;
    for(unsigned i=0;i<5;++i){unsigned bit=1u<<i;
      if(edges&(1u<<(2*i))){held[d]|=bit;down|=bit;} if(edges&(2u<<(2*i)))held[d]&=~bit;
    }
    const unsigned agg=allheld();
    for(unsigned i=0;i<s.size();++i)if(enabled[i]){
      auto& ss=s[i];ss.x+=x;ss.y+=y;ss.held=agg;ss.latch[d]|=down;
      if(edges&RI_MOUSE_WHEEL)ss.w+=wheel;
      if(edges&RI_MOUSE_HWHEEL)ss.h+=wheel;
    }
  }
  // A delayed background UP only retires already-known held state from
  // that device. It cannot publish a press, movement, wheel or fresh latch.
  void delayedUp(unsigned d, USHORT flags) {
    if (!used[d]) return;
    const unsigned before=allheld();
    for(unsigned b=0;b<5;++b) if(flags&(2u<<(2*b))) held[d]&=~(1u<<b);
    const unsigned released=before&~allheld();
    for(unsigned i=0;i<s.size();++i)if(enabled[i])s[i].held&=~released;
  }
  void remove(unsigned d){
    if(!used[d])return;
    held[d]=0;used[d]=false;unsigned a=allheld();
    for(unsigned i=0;i<s.size();++i)if(enabled[i]){s[i].held=a;s[i].latch[d]=0;}
  }
  void read(unsigned i) {
    MouseSample sample{};bool ok=rawmouse::Take(slots[i],&sample);
    if(ok!=enabled[i])die("Take validity",i);
    auto& ss=s[i];unsigned flags=ss.held;for(auto b:ss.latch)flags|=b;
    if(sample.x!=ss.x ||sample.y!=ss.y ||sample.wheel!=ss.w||sample.horizontalWheel!=ss.h||sample.buttons!=flags)
        die("sample != reference",i);
    ss.x=ss.y=ss.w=ss.h=0;ss.latch.fill(0);++checks;
  }
  void flush(){for(auto& x:s)x={};held.fill(0);}
} st;
void cutFocus(){rawmouse::FlushFocusEpoch(true);st.flush();}
void stampInput(unsigned d,LONG x,LONG y,USHORT flags,SHORT wheel,WPARAM origin,bool afterFocus,bool buffered,bool wow){
  const auto h=reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(d));
  if(!buffered){
    fake::rawReadable=true;auto& p=fake::rawPacket;p={};
    p.header.dwType=RIM_TYPEMOUSE;p.header.dwSize=sizeof(p);p.header.hDevice=h;p.header.wParam=origin;
    p.data.mouse.lLastX=x;p.data.mouse.lLastY=y;p.data.mouse.usButtonFlags=flags;p.data.mouse.usButtonData=static_cast<USHORT>(wheel);
    fake::afterRawDataCopy=afterFocus?cutFocus:nullptr;
    rawmouse::RawInputWndProc(fake::rawOwner,WM_INPUT,origin,0);fake::afterRawDataCopy=nullptr;
  }else{
    const unsigned hdr=wow?24:16,len=hdr+24;
    boundary::rawBuffer.assign(len,0);auto* p=boundary::rawBuffer.data();boundary::rawBufferCount=1;
    std::memcpy(p+4,&len,4);std::memcpy(p+8,&d,4);p[wow?16:12]=static_cast<unsigned char>(origin);
    std::memcpy(p+hdr+4,&flags,2);std::memcpy(p+hdr+6,&wheel,2);std::memcpy(p+hdr+12,&x,4);std::memcpy(p+hdr+16,&y,4);
    rawmouse::g_wow64=wow;fake::afterRawBufferCopy=afterFocus?cutFocus:nullptr;
    rawmouse::ReadBufferedBatch();fake::afterRawBufferCopy=nullptr;
  }
  if (!afterFocus) {
    if (origin==RIM_INPUT) st.accept(d,x,y,wheel,flags);
    else st.delayedUp(d,flags);
  }
}
}
int main(int argc,char** argv) {
  st.seed=argc>1?static_cast<unsigned>(std::strtoul(argv[1],nullptr,10)):12345;st.u=st.seed;
  const unsigned total=argc>2?static_cast<unsigned>(std::strtoul(argv[2],nullptr,10)):100000;
  mif::Settings settings;settings.fixStuckButtons=true;mif::PublishSettings(settings);
  mif_test::RawCaptureFixture fixture;if(!fixture.Start())st.die("start");
  for(auto& sl:st.slots){sl=rawmouse::AcquireSlot();if(sl<0||!rawmouse::SetConsumerEnabled(sl,true))st.die("initial lease");}
  for(st.step=0;st.step<total;++st.step){
    const unsigned e=st.next()%32u,i=st.next()%3u,d=st.next()%N;
    // Frequent reads, varying cadence per consumer.
    if(e<7){st.read(i);continue;}
    if(e==7){rawmouse::FlushFocusEpoch(true);st.flush();continue;}
    if(e==8){auto h=reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(d));rawmouse::RawInputWndProc(fake::rawOwner,WM_INPUT_DEVICE_CHANGE,GIDC_REMOVAL,reinterpret_cast<LPARAM>(h));st.remove(d);continue;}
    if(e==9){auto h=reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(d));rawmouse::RawInputWndProc(fake::rawOwner,WM_INPUT_DEVICE_CHANGE,GIDC_ARRIVAL,reinterpret_cast<LPARAM>(h));st.used[d]=true;continue;}
    if(e==10){rawmouse::Reset(st.slots[i]);st.s[i]={};continue;}
    if(e==11&&i){bool en=!st.enabled[i];if(!rawmouse::SetConsumerEnabled(st.slots[i],en))st.die("peer toggle");st.enabled[i]=en;st.s[i]={};continue;}
    if(e==12){
      for(int s:st.slots)rawmouse::SetConsumerEnabled(s,false);
      st.s={};st.held.fill(0);st.used.fill(false);
      for(unsigned idx=0;idx<3;++idx)if(st.enabled[idx]&&!rawmouse::SetConsumerEnabled(st.slots[idx],true))st.die("reopen stream");
      continue;
    }
    LONG x=static_cast<LONG>(st.next()%4001u)-2000,y=static_cast<LONG>(st.next()%4001u)-2000;
    const auto b=st.next()%5u;const auto mode=st.next()%8u;
    USHORT f=mode==0?static_cast<USHORT>(1u<<(b*2)):mode==1?static_cast<USHORT>(2u<<(b*2)):mode==2?static_cast<USHORT>(3u<<(b*2)):0;
    f|=(st.next()%4u==0)?RI_MOUSE_WHEEL:0;
    f|=(st.next()%8u==0)?RI_MOUSE_HWHEEL:0;
    const SHORT w=static_cast<SHORT>(st.next()%2u?120:-120);
    stampInput(d,x,y,f,w,e==13?RIM_INPUTSINK:RIM_INPUT,e==14,(st.next()&1u)!=0,(st.next()&1u)!=0);
  }
  for(unsigned i=0;i<3;++i){st.read(i);rawmouse::ReleaseSlot(st.slots[i]);}
  std::printf("PASS seed=%u event-steps=%u checked-consumer-snapshots=%u\n",st.seed,total,st.checks);
}
