// Equivalent unpaced synthetic workloads: no real Win32 APIs, lock or game timing.
#include "raw_buffer.h"
#include "device_manager.h"
#include <array>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <cstdlib>
struct Context {
    mif::PhysicalDevices devices;
    std::int64_t x=0,y=0,wheel=0;
    unsigned reports=0,presses=0;
};
static void Consume(const mif::BufferedMouse& m,void* ptr){
    auto& c=*static_cast<Context*>(ptr);
    const auto r=c.devices.Update(m.device,false,false,m.x,m.y,m.buttons,m.wheel,0,0);
    if(!r.accepted)std::abort();
    c.x+=r.x;c.y+=r.y;c.wheel+=r.wheel;c.presses+=r.pressed!=0;++c.reports;
}
int main(){
    std::puts("rate,layout,batch,reports,decoder_calls,mean_ns_per_report,p95_sample_ns_per_report,p99_sample_ns_per_report,cpu_ns_per_report,sum_x,sum_y,sum_wheel,presses,win32_api_calls");
    for(unsigned rate:{125u,500u,1000u,2000u,4000u,8000u})
    for(bool wow:{false,true})for(unsigned batch:{1u,64u}){
        alignas(8) std::array<unsigned char,48*64> bytes{};
        const unsigned header=wow?24:16,size=header+24;
        for(unsigned j=0;j<64;++j){
            auto* p=bytes.data()+size*j;
            const unsigned id=1+j%4;const int x=3,y=-7;
            const std::uint16_t flags=j%8==0?4:j%8==1?8:j%8==2?0x400:0;
            const std::int16_t wheel=120;
            std::memcpy(p+4,&size,4);std::memcpy(p+8,&id,4);
            std::memcpy(p+header+4,&flags,2);std::memcpy(p+header+6,&wheel,2);
            std::memcpy(p+header+12,&x,4);std::memcpy(p+header+16,&y,4);
        }
        // Fixed warm-up, then one predetermined campaign of 101 samples.
        Context warm;
        for(unsigned i=0;i<1000;++i)mif::DecodeRawBuffer(bytes.data(),size*batch,batch,wow,Consume,&warm);
        Context c;
        std::array<double,101> samples{};
        std::int64_t totalNs=0;unsigned calls=0;
        const auto cpuStart=std::clock();
        for(auto& sample:samples){
            const auto start=std::chrono::steady_clock::now();
            for(unsigned i=0;i<rate;){
                const unsigned n=std::min(batch,rate-i);
                const auto r=mif::DecodeRawBuffer(bytes.data(),size*n,n,wow,Consume,&c);
                if(!r.valid||r.processed!=n)return 1;
                i+=n;++calls;
            }
            const auto ns=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-start).count();
            sample=static_cast<double>(ns)/rate;totalNs+=ns;
        }
        const auto cpu=std::clock()-cpuStart;
        std::sort(samples.begin(),samples.end());
        const unsigned events=rate*101;
        if(c.reports!=events||c.x!=3ll*events||c.y!=-7ll*events)return 1;
        unsigned expectedWheel=0,expectedPresses=0;
        for(unsigned i=0;i<rate;){const unsigned n=std::min(batch,rate-i);for(unsigned j=0;j<n;++j){expectedWheel+=(j%8==2)*120;expectedPresses+=j%8==0;}i+=n;}
        if(c.wheel!=101ll*expectedWheel||c.presses!=101u*expectedPresses)return 1;
        std::printf("%u,%s,%u,%u,%u,%.3f,%.3f,%.3f,%.3f,%lld,%lld,%lld,%u,0\n",rate,wow?"wow64":"x86",batch,events,calls,
            static_cast<double>(totalNs)/events,samples[95],samples[99],static_cast<double>(cpu)*1e9/CLOCKS_PER_SEC/events,
            static_cast<long long>(c.x),static_cast<long long>(c.y),static_cast<long long>(c.wheel),c.presses);
    }
}
