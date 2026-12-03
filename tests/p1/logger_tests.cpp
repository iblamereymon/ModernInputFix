#include "logger.h"
#include <thread>
#include <vector>
#include <cstdio>
#include <cstdlib>
static unsigned total=0,last=0,calls=0;
static void sink(mif::Event e,unsigned n,unsigned code,void*) noexcept {if(e!=mif::Event::HookEnableFailed)std::abort();total+=n;last=code;++calls;}
int main(){mif::DiagnosticCounters c;std::vector<std::thread> workers;
 for(int i=0;i<8;++i)workers.emplace_back([&]{for(int n=0;n<10000;++n)c.Record(mif::Event::HookEnableFailed,17);});
 for(auto& t:workers) t.join();
 c.Drain(sink,nullptr);if(total!=80000||last!=17||calls!=1)return 1;
 c.Drain(sink,nullptr);if(calls!=1)return 1;c.Record(static_cast<mif::Event>(999),8);c.Drain(sink,nullptr);if(calls!=1)return 1;
 std::puts("PASS: concurrent diagnostic aggregation and drain");}
