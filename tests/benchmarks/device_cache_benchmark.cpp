#include "device_manager.h"
#include <array>
#include <chrono>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
int main(){
 std::puts("devices,pattern,reports,mean_ns_per_report,median_ns_per_report,p95_ns_per_report,p99_ns_per_report,integrity");
 for(unsigned population:{1u,8u,64u})for(bool switching:{false,true}){
  mif::PhysicalDevices devices;bool duplicate=false;
  for(unsigned i=0;i<population;++i)if(!devices.Arrive(i,duplicate))std::abort();
  std::array<double,101> samples{};long long sumX=0,sumY=0;double total=0;
  for(auto& ns:samples){auto started=std::chrono::steady_clock::now();
   for(unsigned i=0;i<100000;++i){const auto id=switching?i%population:population-1;
    const auto r=devices.Update(id,false,false,3,-7,0,0,0,0);sumX+=r.x;sumY+=r.y;}
   ns=std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-started).count()/100000;total+=ns;
  }
  if(sumX!=30300000||sumY!=-70700000)std::abort();
  std::sort(samples.begin(),samples.end());
  std::printf("%u,%s,10100000,%.3f,%.3f,%.3f,%.3f,PASS\n",population,switching?"round_robin":"repeated",total/samples.size(),samples[50],samples[95],samples[99]);
 }
}
