// Actual capture/accumulator code against explicit Win32 API doubles.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <array>
#include "raw_capture_fixture.h"
#include "parked_writer.h"
#include "../../src/raw_input.cpp"
BOOL QueryPerformanceFrequency(LARGE_INTEGER* frequency) {
    frequency->QuadPart = 1000000;
    return TRUE;
}
namespace inputclock {
LONGLONG MicrosBetween(LONGLONG start,LONGLONG end) noexcept {
    return start && end && end >= start ? end - start : -1;
}
void Initialize(){} LONGLONG MicrosSince(LONGLONG ticks,LONGLONG* now){*now=100;return ticks?5:100;}}
namespace legacy {HWND TargetWindow(){return reinterpret_cast<HWND>(1);}void TrackCursor(){}void PostButtons(USHORT,LONG){}void RefreshTargetMetrics(){}void ResetInputState(){}}
static void Check(bool ok){if(!ok)std::abort();}
static std::array<unsigned,static_cast<unsigned>(mif::Event::Count)> counters{};
static void Sink(mif::Event event,unsigned n,unsigned,void*) noexcept {counters[static_cast<unsigned>(event)]+=n;}
static RAWMOUSE Report(LONG x,LONG y,USHORT buttons=0){RAWMOUSE m{};m.lLastX=x;m.lLastY=y;m.usButtonFlags=buttons;return m;}
int main(){
    mif::Settings s;s.logInputStatistics=true;mif::PublishSettings(s);
    Check(diagnostics_fixture::StartParkedDiagnostics(s));
    const int slot=mif_test::AcquireConsumer();
    // Count conservation across different consumer cadences, not camera/FOV proof.
    for(unsigned fps:{30u,60u,120u,144u,240u,8000u}){
        rawmouse::Reset(slot);
        std::int64_t x=0,y=0;unsigned next=0;
        for(unsigned i=0;i<8000;++i){
            rawmouse::AccumulateMouse(Report(3,-7));
            if((i+1)*fps/8000>next){MouseSample m;rawmouse::Take(slot,&m);x+=m.x;y+=m.y;++next;}
        }
        MouseSample m;rawmouse::Take(slot,&m);x+=m.x;y+=m.y;
        Check(x==24000&&y==-56000);
    }
    mif::DrainDiagnostics(Sink,nullptr);
    Check(counters[static_cast<unsigned>(mif::Event::AccumulatedX)]==144000);
    Check(counters[static_cast<unsigned>(mif::Event::ConsumedY)]==336000);
    for(bool wow:{false,true}){
        rawmouse::Reset(slot);rawmouse::g_wow64=wow;rawmouse::g_bufferedActive=true;
        const unsigned header=wow?24:16,size=header+24;
        boundary::rawBuffer.assign(size*3,0);boundary::rawBufferCount=3;
        for(unsigned i=0;i<3;++i){auto* p=boundary::rawBuffer.data()+size*i;
            const unsigned device=17;const int x=static_cast<int>(i+1),y=-x;
            const USHORT buttons=i==0?RI_MOUSE_RIGHT_BUTTON_DOWN:i==1?RI_MOUSE_RIGHT_BUTTON_UP:RI_MOUSE_WHEEL;
            const SHORT wheel=-120;
            std::memcpy(p+4,&size,4);std::memcpy(p+8,&device,4);
            std::memcpy(p+header+4,&buttons,2);std::memcpy(p+header+6,&wheel,2);
            std::memcpy(p+header+12,&x,4);std::memcpy(p+header+16,&y,4);
        }
        rawmouse::DrainBufferedInput();MouseSample m;rawmouse::Take(slot,&m);
        Check(m.x==6&&m.y==-6&&m.wheel==-120&&m.buttons==2);
        rawmouse::Take(slot,&m);Check(m.x==0&&m.y==0&&m.wheel==0&&m.buttons==0);
        Check(rawmouse::g_bufferedActive&&!rawmouse::g_captureFault);
    }
    mif::DrainDiagnostics(Sink,nullptr);
    Check(counters[static_cast<unsigned>(mif::Event::BufferedReports)]==6);
    Check(counters[static_cast<unsigned>(mif::Event::BufferedBatches)]==2);
    Check(counters[static_cast<unsigned>(mif::Event::ProcessingMicros)]==10);
    // A malformed consumed suffix must emit no prefix and must fault Raw capture.
    boundary::rawBuffer.assign(80,0);boundary::rawBufferCount=2;rawmouse::g_wow64=false;
    const unsigned size=40,bad=1;const int delta=9;
    std::memcpy(boundary::rawBuffer.data()+4,&size,4);std::memcpy(boundary::rawBuffer.data()+28,&delta,4);
    std::memcpy(boundary::rawBuffer.data()+44,&bad,4);
    rawmouse::DrainBufferedInput();MouseSample m;rawmouse::Take(slot,&m);
    Check(!rawmouse::g_bufferedActive&&rawmouse::g_captureFault&&m.x==0);
    mif::DrainDiagnostics(Sink,nullptr);Check(counters[static_cast<unsigned>(mif::Event::DiscardedReports)]==2);
    rawmouse::ReleaseSlot(slot);
    std::puts("PASS: cadence/count conservation, x86/WOW64 batches, right-button latch, wheel, diagnostics, malformed suffix");
}
