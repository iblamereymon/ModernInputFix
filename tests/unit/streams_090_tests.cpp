// Production capture/accumulation with Win32 doubles. No physical polling or game execution.
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "raw_capture_fixture.h"
#include "../../src/raw_input.cpp"
namespace inputclock {
LONGLONG MicrosBetween(LONGLONG start,LONGLONG end) noexcept {
    return start && end && end >= start ? end - start : -1;
}

void Initialize() {}
LONGLONG MicrosSince(LONGLONG before, LONGLONG* now) { *now=1000; return before?0:1000; }
}
namespace legacy {
HWND TargetWindow() { return reinterpret_cast<HWND>(1); }
void TrackCursor() {}
void PostButtons(USHORT,LONG) {}
void RefreshTargetMetrics() {}
void ResetInputState() {}
}
static void Check(bool valid,const char* message) {
    if(!valid) { std::fprintf(stderr,"FAIL: %s\n",message); std::exit(1); }
}
struct Totals { long long x=0,y=0,wheel=0,horizontal=0; unsigned presses=0; };
static RAWMOUSE Packet(unsigned index) {
    RAWMOUSE mouse{};
    mouse.lLastX=static_cast<LONG>(index%35)-17;
    mouse.lLastY=-3*mouse.lLastX;
    mouse.usButtonFlags=index%2?RI_MOUSE_LEFT_BUTTON_UP:RI_MOUSE_LEFT_BUTTON_DOWN;
    if(index%11==0) mouse.usButtonFlags|=RI_MOUSE_WHEEL;
    if(index%13==0) mouse.usButtonFlags|=RI_MOUSE_HWHEEL;
    mouse.usButtonData=120;
    return mouse;
}
static void Consume(int slot,Totals& totals) {
    MouseSample sample{};rawmouse::Take(slot,&sample);
    Check(sample.y==-3*sample.x,"coherent X/Y in every consumer snapshot");
    if(sample.buttons&1u) ++totals.presses;
    totals.x+=sample.x;totals.y+=sample.y;
    totals.wheel+=sample.wheel;totals.horizontal+=sample.horizontalWheel;
}
static void Stream(unsigned count,bool buffered,bool wow64) {
    const std::array<int,3> slots{{mif_test::AcquireConsumer(),mif_test::AcquireConsumer(),mif_test::AcquireConsumer()}};
    for(int slot:slots) Check(slot>=0,"consumer allocation");
    std::array<Totals,3> totals{};Totals expected;
    unsigned steps=0,focusTransitions=0,removals=0;
    auto service=[&](bool flush) {
        ++steps;
        for(unsigned c=0;c<slots.size();++c)
            if(flush || steps%(2*c+1)==0) Consume(slots[c],totals[c]);
    };
    auto transition=[&](unsigned progress) {
        if(progress>=count/2 && !focusTransitions) {
            service(true);
            fake::foregroundProcessId=2;
            rawmouse::AccumulateMouse(RAWMOUSE{});
            fake::foregroundProcessId=1;
            ++focusTransitions;
        }
        if(progress>=count/3 && !removals) {
            // Removal preserves pending motion in slow consumers.
            rawmouse::RemovePhysicalDevice(reinterpret_cast<HANDLE>(1));
            ++removals;
        }
    };
    const unsigned header=wow64?24:16,size=header+24;
    if(buffered) {
        boundary::rawBuffer.assign(static_cast<std::size_t>(count)*size,0);
        boundary::rawBufferCount=count;boundary::rawBufferOffset=0;
        boundary::rawBufferStream=true;boundary::rawBufferPacketBytes=size;
        rawmouse::g_wow64=wow64;rawmouse::g_bufferedActive=true;
    }
    for(unsigned i=0;i<count;++i) {
        const auto mouse=Packet(i);
        expected.x+=mouse.lLastX;expected.y+=mouse.lLastY;
        if(i%11==0) expected.wheel+=120;
        if(i%13==0) expected.horizontal+=120;
        const unsigned device=i%2+1;
        if(buffered) {
            auto* bytes=boundary::rawBuffer.data()+static_cast<std::size_t>(i)*size;
            std::memcpy(bytes+4,&size,4);std::memcpy(bytes+8,&device,4);
            std::memcpy(bytes+header+4,&mouse.usButtonFlags,2);
            std::memcpy(bytes+header+6,&mouse.usButtonData,2);
            std::memcpy(bytes+header+12,&mouse.lLastX,4);
            std::memcpy(bytes+header+16,&mouse.lLastY,4);
        } else {
            rawmouse::AccumulateMouse(mouse,reinterpret_cast<HANDLE>(static_cast<std::uintptr_t>(device)));
            if(i%97==0) { service(false);transition(i+1); }
        }
    }
    if(buffered) {
        while(boundary::rawBufferCount) {
            const auto before=boundary::rawBufferCount;
            rawmouse::DrainBufferedInput();
            Check(boundary::rawBufferCount<before,"bounded drain makes progress");
            Check(rawmouse::g_bufferedActive&&!rawmouse::g_captureFault,"valid stream keeps capture active");
            service(false);transition(count-boundary::rawBufferCount);
        }
        Check(boundary::rawBufferOffset==static_cast<std::size_t>(count)*size,"queued bytes consumed exactly once");
        Check(rawmouse::g_batchCapacity<=mif::kMaximumRawBuffer,"production buffer remains bounded");
    }
    service(true);
    for(unsigned c=0;c<slots.size();++c) {
        Check(totals[c].x==expected.x && totals[c].y==expected.y,"all movement preserved for independent consumer");
        Check(totals[c].wheel==expected.wheel && totals[c].horizontal==expected.horizontal,"both wheel totals preserved");
        Check(totals[c].presses>0,"interleaved button presses reach every consumer");
        MouseSample empty{};rawmouse::Take(slots[c],&empty);
        Check(empty.x==0&&empty.y==0&&empty.wheel==0&&empty.horizontalWheel==0,"no duplicate movement on repeated read");
        rawmouse::ReleaseSlot(slots[c]);
    }
    rawmouse::g_devices.ClearInput();
    std::printf("PASS: %u reports path=%s layout=%s; three consumption cadences, focus and removal, exact XY/wheels\n",count,buffered?"buffered":"accumulate",wow64?"WOW64":"x86");
}
int main() {
    mif::Settings settings;mif::PublishSettings(settings);
    for(unsigned count:{1000u,10000u,100000u,1000000u}) {
        Stream(count,false,false);Stream(count,true,false);Stream(count,true,true);
    }
}
