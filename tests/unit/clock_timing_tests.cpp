#include "clock.h"
#include <atomic>
#include <thread>
#include <cstdio>
#include <cstdlib>
static std::atomic<LONGLONG> frequency{1000000},counter{123456789};
BOOL QueryPerformanceFrequency(LARGE_INTEGER* v){v->QuadPart=frequency.load();return TRUE;}
BOOL QueryPerformanceCounter(LARGE_INTEGER* v){v->QuadPart=counter.load();return TRUE;}
static void Check(bool v){if(!v)std::abort();}
int main(){
 inputclock::Initialize();LONGLONG now=0;
 Check(inputclock::MicrosSince(123450000,&now)==6789&&now==123456789);
 frequency=0;inputclock::Initialize();Check(inputclock::MicrosSince(0,&now)==-1);
 frequency=1000000;inputclock::Initialize();
 std::thread initializer([]{for(unsigned i=0;i<20000;++i){frequency=i%2?1000000:2000000;inputclock::Initialize();}});
 for(unsigned i=0;i<20000;++i){const auto micros=inputclock::MicrosSince(123450000,&now);Check(micros==6789||micros==3394);}
 initializer.join();
 std::puts("PASS: real clock conversion, unavailable clock, concurrent frequency publication/read");
}
