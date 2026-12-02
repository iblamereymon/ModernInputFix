#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include "../vendor/minhook/src/hde/hde32.h"
namespace mif {
struct CameraOperandPlan {
    std::uintptr_t horizontal=0;
    std::uint16_t horizontalOpcode=0,verticalOpcode=0;
    bool externalScalar=false,originalCoefficients=false;
};
using CameraFloatRead=bool(*)(std::uintptr_t,float&,void*) noexcept;
// Pure planning. No process writes, no allocation, no executable-version test.
// The coefficient check is a conservative local guard, not full symbolic execution.
inline bool AnalyzeCameraOperands(const unsigned char* code,std::size_t bytes,std::uintptr_t entry,
    std::uintptr_t target,std::uint32_t horizontal,std::uint32_t vertical,
    CameraFloatRead read,void* context,CameraOperandPlan& output)noexcept {
    CameraOperandPlan plan;
    if(!code || !read || bytes<6 || entry>(std::numeric_limits<std::uintptr_t>::max)()-bytes ||
       target<entry || target-entry>bytes-6 || code[0]==0xE9 || code[0]==0xEB || code[0]==0xCC)return false;
    bool coefficient3=false,coefficient4=false;
    for(std::size_t offset=0;offset<bytes;){
        // HDE reads ahead internally. Bound that read independently of the source mapping.
        unsigned char scratch[32]{};const auto remaining=bytes-offset;
        std::memcpy(scratch,code+offset,remaining<sizeof(scratch)?remaining:sizeof(scratch));
        hde32s decoded{};const auto length=hde32_disasm(scratch,&decoded);
        if(!length || (decoded.flags&F_ERROR) || length>remaining)return false;
        const auto current=entry+offset;const auto* op=code+offset;
        if(length==6 && (op[0]==0xD9 || op[0]==0xD8) && (op[1]&0xC7)==0x05){
            std::uint32_t source=0;std::memcpy(&source,op+2,4);
            if((current>=target || target-current<=192) && (current<=target || current-target<64)){
                float value=0;if(read(source,value,context)){
                    coefficient3=coefficient3 || value==3.0f || value==-3.0f;
                    coefficient4=coefficient4 || value==4.0f || value==-4.0f;
                }
            }
            const bool scalar=(op[0]==0xD9&&op[1]==0x05)||(op[0]==0xD8&&op[1]==0x0D);
            if(current==target){
                if(!scalar || (source!=horizontal && source!=vertical))return false;
                plan.externalScalar=source==horizontal;std::memcpy(&plan.verticalOpcode,op,2);
            }
            if(scalar && current<target && target-current<=64 && source==horizontal){
                if(plan.horizontal)return false;
                plan.horizontal=current+2;std::memcpy(&plan.horizontalOpcode,op,2);
            }
        }
        if(current<target && length>target-current)return false;
        offset+=length;if(current>=target && current-target>=64)break;
    }
    if(!plan.verticalOpcode || !plan.horizontal)return false;
    plan.originalCoefficients=coefficient3&&coefficient4;output=plan;return true;
}
} // namespace mif
