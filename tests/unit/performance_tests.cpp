#include "device_manager.h"
#include "logger.h"
#include "raw_buffer.h"
#include <cstring>
#include <array>
#include <climits>
#include <cstdio>
#include <cstdlib>
static void Check(bool v) { if (!v) std::abort(); }
static unsigned n=0,code=0;
static void Sink(mif::Event,unsigned count,unsigned last,void*) noexcept { n=count;code=last; }
static unsigned emitted=0;
static void Packet(const mif::BufferedMouse& m,void*) {Check(m.x==9&&m.y==-11&&m.buttons==0x800&&m.wheel==-120);++emitted;}
int main(){
    for(bool wow:{false,true}){
        std::array<unsigned char,96> bytes{};
        const unsigned header=wow?24:16,pad=wow?8:4,first=header+1,stride=(first+pad-1)&~(pad-1),last=header+24,total=stride+last;
        const unsigned keyboard=1;const int x=9,y=-11;const std::uint16_t button=0x800;const std::int16_t wheel=-120;
        std::memcpy(bytes.data(),&keyboard,4);std::memcpy(bytes.data()+4,&first,4);
        auto* mouse=bytes.data()+stride;std::memcpy(mouse+4,&last,4);
        std::memcpy(mouse+header+4,&button,2);std::memcpy(mouse+header+6,&wheel,2);
        std::memcpy(mouse+header+12,&x,4);std::memcpy(mouse+header+16,&y,4);
        for(unsigned n=0;n<total;++n){emitted=0;auto r=mif::DecodeRawBuffer(bytes.data(),n,2,wow,Packet,nullptr);Check(!r.valid&&emitted==0);}
        emitted=0;auto r=mif::DecodeRawBuffer(bytes.data(),total,2,wow,Packet,nullptr);Check(r.valid&&r.nonMouse==1&&r.processed==1&&emitted==1);
    }

    mif::DiagnosticCounters stats;
    stats.Add(mif::Event::BufferedReports,17,9);
    stats.Add(mif::Event::BufferedReports,25,12);
    stats.Drain(Sink,nullptr);Check(n==42&&code==12);
    stats.Add(mif::Event::BufferedReports,UINT_MAX-3);
    stats.Add(mif::Event::BufferedReports,8);
    stats.Drain(Sink,nullptr);Check(n==UINT_MAX);
    mif::PhysicalDevices devices;
    std::array<unsigned,64> held{};
    unsigned seed=0x13579u;
    for(unsigned i=0;i<100000;++i){
        seed=1664525u*seed+1013904223u;
        const unsigned id=(seed>>16)%64,bit=(seed>>8)%5,mask=1u<<bit;
        const unsigned action=seed%11;
        if(action==0){std::size_t index=0;devices.Remove(id,index);held[id]=0;}
        else if(action==1){devices.ClearInput();held.fill(0);}
        else {
            const unsigned flags=action<6?(1u<<(2*bit)):(2u<<(2*bit));
            unsigned before=0;for(auto v:held)before|=v;
            if(action<6)held[id]|=mask;else held[id]&=~mask;
            unsigned after=0;for(auto v:held)after|=v;
            auto r=devices.Update(id,false,false,3,-7,static_cast<std::uint16_t>(flags),0,0,0);
            Check(r.accepted&&r.x==3&&r.y==-7&&r.held==after);
            Check(r.pressed==(action<6?mask:0));
            const unsigned legacy=action<6?((before&mask)?0:flags):((after&mask)?0:flags);
            Check(r.legacyFlags==legacy);
            bool duplicate=false;Check(devices.Arrive(id,duplicate)&&duplicate);
        }
        unsigned all=0;for(auto v:held)all|=v;
        Check(devices.Held()==all);
    }
    devices.ClearInput();
    // All 64 physical devices may hold the same button; no reference-count wrap.
    for(unsigned i=0;i<64;++i)Check(devices.Update(i,false,false,0,0,4,0,0,0).held==2);
    for(unsigned i=0;i<63;++i){std::size_t index=0;Check(devices.Remove(i,index)&&devices.Held()==2);}
    std::size_t index=0;Check(devices.Remove(63,index)&&devices.Held()==0);
    std::puts("PASS: aggregate saturation and 100000 physical-device reference-model operations");
}
