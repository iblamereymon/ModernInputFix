#include "clock.h"
#include <atomic>
#include <thread>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>

static std::atomic<LONGLONG> frequency{1000000},counter{123456789};
static std::atomic<bool> frequencyAvailable{true},counterAvailable{true};
static std::atomic<unsigned> counterReads{0};
BOOL QueryPerformanceFrequency(LARGE_INTEGER* value) {
    value->QuadPart=frequency.load();return frequencyAvailable.load()?TRUE:FALSE;
}
BOOL QueryPerformanceCounter(LARGE_INTEGER* value) {
    ++counterReads;value->QuadPart=counter.load();return counterAvailable.load()?TRUE:FALSE;
}
static void Check(bool condition,const char* message) {
    if(!condition){std::fprintf(stderr,"FAIL: %s\n",message);std::exit(1);}
}
static void Timestamp() {
    frequency=3;counter=(std::numeric_limits<LONGLONG>::max)();inputclock::Initialize();
    LONGLONG now=7;
    Check(inputclock::MicrosSince(0,&now)==0,"zero start is timestamp-only, independent of uptime conversion");
    Check(now==(std::numeric_limits<LONGLONG>::max)(),"timestamp preserves every QPC tick");
}
static void Conversion() {
    frequency=1000000;counter=123456789;inputclock::Initialize();LONGLONG now=0;
    Check(inputclock::MicrosSince(123450000,&now)==6789&&now==123456789,"microsecond conversion and output timestamp");
    frequency=3;counter=11;inputclock::Initialize();
    Check(inputclock::MicrosSince(1,&now)==3333333,"nonintegral frequency truncates once after whole seconds");
    Check(inputclock::MicrosSince(12,&now)==-333333,"negative elapsed preserves truncation toward zero");
    frequency=10000000;counter=900000000012345LL;inputclock::Initialize();
    Check(inputclock::MicrosSince(1,&now)==90000000001234LL,"long uptime does not overflow intermediate tick multiplication");
}
static void Saturation() {
    frequency=1;counter=(std::numeric_limits<LONGLONG>::max)();inputclock::Initialize();LONGLONG now=0;
    Check(inputclock::MicrosSince(1,&now)==(std::numeric_limits<LONGLONG>::max)(),"positive unrepresentable duration saturates");
    counter=(std::numeric_limits<LONGLONG>::min)();
    Check(inputclock::MicrosSince(1,&now)==(std::numeric_limits<LONGLONG>::min)(),"negative duration subtraction and conversion saturate safely");
    frequency=(std::numeric_limits<LONGLONG>::max)();counter=frequency.load()-1;inputclock::Initialize();
    Check(inputclock::MicrosSince(1,&now)==999999,"large remainder conversion stays precise without multiplication overflow");
    counter=(std::numeric_limits<LONGLONG>::max)();
    Check(inputclock::MicrosSince((std::numeric_limits<LONGLONG>::min)(),&now)==2000000,"unsigned difference handles the full signed timestamp span");
    counter=(std::numeric_limits<LONGLONG>::min)();
    Check(inputclock::MicrosSince((std::numeric_limits<LONGLONG>::max)(),&now)==-2000000,"full negative timestamp span");
}
static void Unavailable() {
    LONGLONG now=765;frequency=0;inputclock::Initialize();const auto before=counterReads.load();
    Check(inputclock::MicrosSince(0,&now)==-1&&now==765,"unavailable timestamp preserves caller output");
    Check(counterReads==before,"unavailable frequency does not read QPC");
    frequency=1000000;frequencyAvailable=false;inputclock::Initialize();
    Check(inputclock::MicrosSince(1,&now)==-1&&now==765,"frequency API failure");
    frequencyAvailable=true;inputclock::Initialize();counterAvailable=false;
    Check(inputclock::MicrosSince(0,&now)==-1&&now==765,"timestamp QPC failure");
    Check(inputclock::MicrosSince(1,&now)==-1&&now==765,"duration QPC failure");
    counterAvailable=true;
}
static void Concurrent() {
    frequency=1000000;counter=123456789;inputclock::Initialize();
    std::thread initializer([]{for(unsigned i=0;i<20000;++i){frequency=i%2?1000000:2000000;inputclock::Initialize();}});
    for(unsigned i=0;i<20000;++i){LONGLONG now=0;const auto micros=inputclock::MicrosSince(123450000,&now);
        Check((micros==6789||micros==3394)&&now==123456789,"concurrent frequency publication yields a complete conversion");
        Check(inputclock::MicrosSince(0,&now)==0&&now==123456789,"concurrent timestamp acquisition");}
    initializer.join();
}
int main(int argc,char** argv) {
    struct Case {const char* name;void(*run)();};
    for(const auto& test:{Case{"timestamp",Timestamp},Case{"conversion",Conversion},Case{"saturation",Saturation},Case{"unavailable",Unavailable},Case{"concurrent",Concurrent}})
        if(argc<2||std::strcmp(argv[1],test.name)==0){test.run();std::printf("PASS: clock %s\n",test.name);}
}
