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
inline bool CameraInstructionBoundary(const unsigned char* code,std::size_t bytes,std::size_t target)noexcept {
    if(!code || target>=bytes)return false;
    for(std::size_t offset=0;offset<=target;){
        if(offset==target)return true;
        unsigned char scratch[32]{};const auto remaining=bytes-offset;
        std::memcpy(scratch,code+offset,remaining<sizeof(scratch)?remaining:sizeof(scratch));
        hde32s decoded{};const auto length=hde32_disasm(scratch,&decoded);
        if(!length || (decoded.flags&F_ERROR) || length>remaining || length>target-offset)return false;
        offset+=length;
    }
    return false;
}
inline bool CameraEntryTransfer(const hde32s& instruction)noexcept {
    switch(instruction.opcode){
    case 0xE9:case 0xEB:case 0xEA: // direct jumps
    case 0xC3:case 0xC2:case 0xCB:case 0xCA: // returns
    case 0xCC:case 0xCD: // traps
        return true;
    case 0xFF:
        return instruction.modrm_reg==4||instruction.modrm_reg==5; // indirect jumps
    default:
        return instruction.opcode==0x0F&&instruction.opcode2==0x0B; // UD2
    }
}
inline bool CameraRetirementEntry(const unsigned char* code,std::size_t bytes)noexcept {
    unsigned char scratch[32]{};
    std::memcpy(scratch,code,bytes<sizeof(scratch)?bytes:sizeof(scratch));
    hde32s entry{};
    const auto length=hde32_disasm(scratch,&entry);
    if(!length||length>bytes||(entry.flags&F_ERROR)||CameraEntryTransfer(entry))return false;
    // Reject immediate-target trampolines such as PUSH imm; RET and MOV reg,
    // imm; JMP reg. After the entry, retirement uses only bounded local decode.
    const bool loadsImmediate=entry.opcode==0x68||entry.opcode==0x6A||
        (entry.opcode>=0xB8&&entry.opcode<=0xBF);
    if(!loadsImmediate||length==bytes)return true;
    hde32s next{};
    const auto nextLength=hde32_disasm(scratch+length,&next);
    return nextLength&&nextLength<=bytes-length&&!(next.flags&F_ERROR)&&!CameraEntryTransfer(next);
}
// Pure planning. No process writes, no allocation, no executable-version test.
// Instruction boundaries and unique scalar references only. Angular certification
// belongs to the ordered, per-routine data-flow contracts, never nearby constants.
inline bool AnalyzeCameraOperands(const unsigned char* code,std::size_t bytes,std::uintptr_t entry,
    std::uintptr_t target,std::uint32_t horizontal,std::uint32_t vertical,
    CameraFloatRead read,void* context,CameraOperandPlan& output)noexcept {
    CameraOperandPlan plan;
    if(!code || !read || bytes<6 || entry>(std::numeric_limits<std::uintptr_t>::max)()-bytes ||
       target<entry || target-entry>bytes-6 || code[0]==0xE9 || code[0]==0xEB || code[0]==0xCC ||
       code[0]==0xC3 || code[0]==0xC2 || (code[0]==0xFF && (code[1]&0x38)==0x20))return false;
    for(std::size_t offset=0;offset<bytes;){
        // HDE reads ahead internally. Bound that read independently of the source mapping.
        unsigned char scratch[32]{};const auto remaining=bytes-offset;
        std::memcpy(scratch,code+offset,remaining<sizeof(scratch)?remaining:sizeof(scratch));
        hde32s decoded{};const auto length=hde32_disasm(scratch,&decoded);
        if(!length || (decoded.flags&F_ERROR) || length>remaining)return false;
        const auto current=entry+offset;const auto* op=code+offset;
        if(length==6 && (op[0]==0xD9 || op[0]==0xD8) && (op[1]&0xC7)==0x05){
            std::uint32_t source=0;std::memcpy(&source,op+2,4);
            const bool scalar=(op[0]==0xD9&&op[1]==0x05)||(op[0]==0xD8&&op[1]==0x0D);
            if(current==target){
                if(!scalar || (source!=horizontal && source!=vertical))return false;
                plan.externalScalar=source==horizontal;std::memcpy(&plan.verticalOpcode,op,2);
            }
            const auto distance=current<target?target-current:current-target;
            if(scalar && current!=target && distance<=64 && source==horizontal){
                if(plan.horizontal)return false;
                plan.horizontal=current+2;std::memcpy(&plan.horizontalOpcode,op,2);
            }
        }
        if(current<target && length>target-current)return false;
        offset+=length;if(current>=target && current-target>=64)break;
    }
    if(!plan.verticalOpcode || !plan.horizontal)return false;
    (void)context;
    output=plan;return true;
}
} // namespace mif
