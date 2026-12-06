#include "../integration/native_pipeline_policy.h"
#include <cstdio>
int main() {
    if(NativePipelineExit(true,true,false,0,false,false)!=77){
        std::puts("FAIL: unavailable stimulus is BLOCKED after structural checks");return 1;
    }
    if(NativePipelineExit(true,true,false,64,true,true)!=1){
        std::puts("FAIL: delivered movement without buffered reports is a failure");return 1;
    }
    if(NativePipelineExit(false,true,false,0,false,false)!=1 ||
       NativePipelineExit(true,false,false,0,true,true)!=77 ||
       NativePipelineExit(true,false,false,64,false,false)!=77 ||
       NativePipelineExit(true,false,false,64,true,false)!=1 ||
       NativePipelineExit(true,true,true,64,true,true)!=0){
        std::puts("FAIL: native pipeline qualification boundary");return 1;
    }
    std::puts("PASS: native pipeline stimulus, structural and batch qualification");
}
