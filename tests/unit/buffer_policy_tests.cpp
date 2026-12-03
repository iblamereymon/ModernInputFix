#include "buffer_policy.h"
#include <cstdio>
#include <cstdlib>
#include <limits>
static void Check(bool v,const char* why){if(!v){std::fprintf(stderr,"FAIL: %s\n",why);std::exit(1);}}
int main(){
 Check(mif::NextBufferCapacity(4096,4097,false)==8192,"geometric growth");
 Check(mif::NextBufferCapacity(4096,1024,true)==8192,"WOW64 query unit scaling");
 Check(mif::NextBufferCapacity(4096,0,false)==8192,"unhelpful size result still makes bounded progress");
 Check(mif::NextBufferCapacity(65536,65537,false)==0,"hard allocation cap");
 Check(mif::NextBufferCapacity(4096,(std::numeric_limits<std::size_t>::max)(),true)==0,"multiplication overflow rejected");
 mif::DrainBudget b;Check(b.BatchLimit()==4,"initial burst remains bounded");
 b.Finish(true);Check(b.BatchLimit()==8,"backlog increases next burst budget");
 b.Finish(true);b.Finish(true);Check(b.BatchLimit()==16,"maximum batch bound");
 b.Finish(false);Check(b.BatchLimit()==4,"empty queue resets budget");
 Check(b.ShouldYield(1,300,true)&&!b.ShouldYield(1,100,true),"low-latency time budget");
 Check(!b.ShouldYield(1,-1,true)&&b.ShouldYield(4,-1,true),"unavailable clock still has batch cap");
 std::puts("PASS: bounded geometric capacity, WOW64/overflow, adaptive batch/time budgets");
}
