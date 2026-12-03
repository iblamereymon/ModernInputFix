// Links the selected snapshot's actual clock.cpp. Native Windows builds must
// omit MIF_HOST_TESTING and tests/support from their include path to use QPC.
#include "clock.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#if defined(MIF_HOST_TESTING)
// Deterministic API boundary only; conversion/acquisition remains production.
// This is an arithmetic microbenchmark, not a model of QPC's Windows cost.
static LONGLONG mockCounter=10000000000000LL;
BOOL QueryPerformanceFrequency(LARGE_INTEGER* value){value->QuadPart=10000000;return TRUE;}
BOOL QueryPerformanceCounter(LARGE_INTEGER* value){mockCounter+=7;value->QuadPart=mockCounter;return TRUE;}
#elif defined(_WIN32)
static_assert(sizeof(void*)==4,"Native comparison requires Win32/x86");
#else
#error "Use MIF_HOST_TESTING for the portable boundary, or build on Windows x86"
#endif

static void Check(bool condition,const char* reason){
    if(!condition){std::fprintf(stderr,"FAIL: %s\n",reason);std::exit(1);}
}
static unsigned Argument(const char* value){
    char* end=nullptr;const auto parsed=std::strtoul(value,&end,10);
    Check(*value&&end&&!*end&&parsed>0&&parsed<=100000000,"invalid positive benchmark argument");
    return static_cast<unsigned>(parsed);
}
static double Percentile(const std::vector<double>& sorted,unsigned percentile){
    const auto rank=(sorted.size()*percentile+99)/100;
    return sorted[rank-1];
}
int main(int argc,char** argv){
    unsigned samples=101,iterations=10000;
    const char* rawPath=nullptr;
    for(int i=1;i<argc;i+=2){
        Check(i+1<argc,"missing benchmark option value");
        if(std::strcmp(argv[i],"--samples")==0)samples=Argument(argv[i+1]);
        else if(std::strcmp(argv[i],"--iterations")==0)iterations=Argument(argv[i+1]);
        else if(std::strcmp(argv[i],"--raw-csv")==0)rawPath=argv[i+1];
        else Check(false,"unknown benchmark option");
    }
    std::FILE* raw=nullptr;
    if(rawPath){
#ifdef _MSC_VER
        Check(fopen_s(&raw,rawPath,"w")==0&&raw!=nullptr,"cannot open raw sample CSV");
#else
        raw=std::fopen(rawPath,"w");Check(raw!=nullptr,"cannot open raw sample CSV");
#endif
        std::fputs("path,sample,iterations,total_ns,ns_per_operation\n",raw);
    }
    inputclock::Initialize();
    LONGLONG initial=0;Check(inputclock::MicrosSince(0,&initial)>=0&&initial>1,"performance counter unavailable");
    std::puts("path,samples,iterations,mean_ns_per_operation,p50_ns_per_operation,p95_ns_per_operation,p99_ns_per_operation,checksum,integrity");
    // Keep the same nonzero starting tick for both paths and all snapshots.
    for(bool timestampOnly:{true,false}){
        const LONGLONG start=timestampOnly?0:initial-1;
        ULONGLONG checksum=0;
        for(unsigned i=0;i<10000;++i){LONGLONG now=0;const auto elapsed=inputclock::MicrosSince(start,&now);
            Check(now>0&&elapsed>=0,"warm-up clock failure");checksum+=static_cast<ULONGLONG>(now);}
        std::vector<double> observations;observations.reserve(samples);
        std::vector<long long> rawDurations;rawDurations.reserve(samples);
        std::chrono::nanoseconds total{0};
        for(unsigned sample=0;sample<samples;++sample){
            LONGLONG now=0,elapsed=0;
            const auto begin=std::chrono::steady_clock::now();
            for(unsigned i=0;i<iterations;++i){
                elapsed=inputclock::MicrosSince(start,&now);
                // Timestamp callers intentionally discard the conversion result.
                checksum+=static_cast<ULONGLONG>(timestampOnly?now:elapsed);
            }
            const auto duration=std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now()-begin);
            Check(now>0&&elapsed>=0,"timed clock failure");
            total+=duration;observations.push_back(static_cast<double>(duration.count())/iterations);
            rawDurations.push_back(static_cast<long long>(duration.count()));
        }
        if(raw)for(unsigned sample=0;sample<samples;++sample)
            Check(std::fprintf(raw,"%s,%u,%u,%lld,%.9f\n",timestampOnly?"timestamp_only":"nonzero_duration",sample,iterations,rawDurations[sample],
                               static_cast<double>(rawDurations[sample])/iterations)>0,"cannot write raw samples");
        std::sort(observations.begin(),observations.end());
        std::printf("%s,%u,%u,%.3f,%.3f,%.3f,%.3f,%llu,PASS\n",timestampOnly?"timestamp_only":"nonzero_duration",samples,iterations,
                    static_cast<double>(total.count())/samples/iterations,Percentile(observations,50),Percentile(observations,95),Percentile(observations,99),
                    static_cast<unsigned long long>(checksum));
    }
    if(raw)Check(std::fclose(raw)==0,"cannot close raw sample CSV");
}
