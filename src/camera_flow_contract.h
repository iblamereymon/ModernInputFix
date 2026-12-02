#pragma once
#include "camera_operand_plan.h"
#include "camera_sensitivity.h"
#include <array>
#include <initializer_list>
namespace mif {
struct CameraRoutine {
    std::uintptr_t entry, verticalOperand, flow;
    CameraPath path;
    const char* name;
};
inline constexpr std::array<CameraRoutine,5> cameraRoutines{{
    {0x50EB70,0x50F048,0x50F012,CameraPath::FirstPersonPed,"FirstPersonPed"},
    {0x50F970,0x50FB28,0x50FAF6,CameraPath::FollowPed,"FollowPedWithMouse"},
    {0x5105C0,0x510C28,0x510C0E,CameraPath::M16,"M16_1stPerson"},
    {0x511B50,0x511E0A,0x511DD4,CameraPath::Rocket,"Rocket"},
    {0x521500,0x52228E,0x52225D,CameraPath::AimWeapon,"AimWeapon"}
}};
// Ordered instruction contracts for the documented mouse arithmetic. Unlike a
// constant search these constrain x87 stack order, scratch spills/reloads, FOV,
// scalar uses and the output/join. No instruction bytes are executed or changed.
// These are interoperability facts, independently encoded from the local x86
// disassembly; no reference repository implementation is linked or imported.
class CameraFlowCursor {
    const unsigned char* code_;std::size_t size_,offset_;
    std::uintptr_t entry_;CameraFloatRead read_;void* context_;
public:
    CameraFlowCursor(const unsigned char* code,std::size_t size,std::uintptr_t entry,
                     std::uintptr_t start,CameraFloatRead read,void* context) noexcept:
        code_(code),size_(size),offset_(start>=entry?start-entry:size),entry_(entry),read_(read),context_(context){}
    std::uintptr_t Address()const noexcept{return entry_+offset_;}
    bool Bytes(std::initializer_list<unsigned char> bytes)noexcept {
        if(offset_>size_ || bytes.size()>size_-offset_)return false;
        for(auto b:bytes)if(code_[offset_++]!=b)return false;
        return true;
    }
    bool Word(std::uint32_t expected)noexcept {
        if(offset_>size_ || 4>size_-offset_)return false;
        std::uint32_t actual=0;std::memcpy(&actual,code_+offset_,4);offset_+=4;
        return actual==expected;
    }
    bool Constant(std::uintptr_t address,float expected)noexcept {
        float value=0;
        return Bytes({0xD8,0x0D}) && Word(static_cast<std::uint32_t>(address)) &&
               read_ && read_(address,value,context_) && value==expected;
    }
    bool Scalar(unsigned char opcode,std::uint32_t source,std::uintptr_t& operand)noexcept {
        operand=Address()+2;
        return Bytes({opcode,static_cast<unsigned char>(opcode==0xD9?0x05:0x0D)})&&Word(source);
    }
    bool Jump(std::uintptr_t destination)noexcept {
        if(offset_>=size_)return false;
        const auto op=code_[offset_++];std::int64_t delta=0;
        if(op==0xEB){if(offset_>=size_)return false;delta=static_cast<std::int8_t>(code_[offset_++]);}
        else if(op==0xE9){if(size_-offset_<4)return false;std::int32_t d=0;std::memcpy(&d,code_+offset_,4);offset_+=4;delta=d;}
        else return false;
        return static_cast<std::int64_t>(Address())+delta==static_cast<std::int64_t>(destination);
    }
    bool Call(std::uintptr_t destination)noexcept {
        if(!Bytes({0xE8}) || offset_>size_ || size_-offset_<4)return false;
        std::int32_t d=0;std::memcpy(&d,code_+offset_,4);offset_+=4;
        return static_cast<std::int64_t>(Address())+d==static_cast<std::int64_t>(destination);
    }
    bool Conditional(unsigned char op,std::uintptr_t destination)noexcept {
        if(!Bytes({op}) || offset_>=size_)return false;
        const auto d=static_cast<std::int8_t>(code_[offset_++]);
        return static_cast<std::int64_t>(Address())+d==static_cast<std::int64_t>(destination);
    }
};
inline bool ValidateCameraFlow(const unsigned char* code,std::size_t bytes,const CameraRoutine& r,
    CameraFloatRead read,void* context,CameraOperandPlan& plan)noexcept {
    if(!code || !read || r.flow<r.entry || r.flow-r.entry>=bytes ||
       !CameraInstructionBoundary(code,bytes,r.flow-r.entry))return false;
    CameraFlowCursor c(code,bytes,r.entry,r.flow,read,context);
    std::uintptr_t h=0,v=0;
    constexpr std::uint32_t H=0xB6EC1C,V=0xB6EC18;
    const auto source=plan.externalScalar?H:V;
    bool ok=false;
    if(r.path==CameraPath::FirstPersonPed || r.path==CameraPath::Rocket){
        const bool first=r.path==CameraPath::FirstPersonPed;
        const unsigned char mx=first?0x18:0x1C,my=first?0x1C:0x20,sy=first?0x68:0x10,sf=first?0x10:0x14;
        ok=c.Bytes({0xD9,0x44,0x24,mx}) && c.Constant(0x859024,-3) &&
           c.Bytes({0xD9,0x44,0x24,my}) && c.Constant(0x858B90,4) &&
           c.Bytes({0xD9,0x5C,0x24,sy, 0xD9,0x86,0xB4,0,0,0}) && c.Constant(0x85A5C4,0.0125f) &&
           c.Bytes({0xD9,0x54,0x24,sf}) && c.Scalar(0xD8,H,h) &&
           c.Bytes({0xDE,0xC9, 0xD9,0x44,0x24,sf}) && c.Scalar(0xD8,source,v) &&
           c.Bytes({0xD8,0x4C,0x24,sy}) && c.Jump(first?0x50EFD2:0x511D94);
    }else if(r.path==CameraPath::FollowPed){
        ok=c.Bytes({0xD9,0x44,0x24,0x1C}) && c.Constant(0x8631B0,-2.5f) &&
           c.Bytes({0xD9,0x44,0x24,0x20}) && c.Constant(0x858B90,4) &&
           c.Bytes({0xD9,0x87,0xB4,0,0,0}) && c.Constant(0x85A5C4,0.0125f) &&
           c.Scalar(0xD9,H,h) && c.Bytes({0xD8,0xC9,0xD8,0xCB,0xD9,0x5C,0x24,0x14,0xD8,0xC9}) &&
           c.Scalar(0xD8,source,v) && c.Bytes({0xD9,0x5C,0x24,0x10,0xDD,0xD8}) && c.Jump(0x50FBB2);
    }else if(r.path==CameraPath::M16){
        // The -3/+3 input products precede the disabled/menu/paused input gates.
        // Validate their actual uses separately; never impose the 3:4 model here.
        CameraFlowCursor input(code,bytes,r.entry,0x510BA6,read,context);
        float zero=1;
        ok=read(0x858B50,zero,context) && zero==0 && CameraInstructionBoundary(code,bytes,0x510BA6-r.entry) &&
           input.Bytes({0xD9,0x44,0x24,0x2C,0x55}) && input.Constant(0x859024,-3) &&
           input.Bytes({0xD9,0x5C,0x24,0x64,0xD9,0x44,0x24,0x34}) && input.Constant(0x858B3C,3) &&
           input.Bytes({0xD9,0x5C,0x24,0x24}) && input.Call(0x53FB70) &&
           input.Bytes({0x83,0xC4,4,0x66,0x39,0xA8,0x0E,1,0,0}) && input.Conditional(0x75,0x510BFA) &&
           input.Bytes({0x55}) && input.Call(0x53FB70) &&
           input.Bytes({0x8A,0x88,0x17,1,0,0,0x83,0xC4,4,0x84,0xC9}) && input.Conditional(0x75,0x510BFA) &&
           input.Bytes({0xD9,0x05}) && input.Word(0xB7CB5C) && input.Bytes({0xD8,0x1D}) && input.Word(0x858B50) &&
           input.Bytes({0xDF,0xE0,0xF6,0xC4,0x41}) && input.Conditional(0x7A,0x510C0A) &&
           input.Bytes({0xD9,0x05}) && input.Word(0x858B50) &&
           input.Bytes({0xC7,0x44,0x24,0x20,0,0,0,0}) && input.Jump(0x510C0E) &&
           input.Bytes({0xD9,0x44,0x24,0x60}) && input.Address()==r.flow &&
           c.Bytes({0xD9,0x07}) && c.Constant(0x85A5C4,0.0125f) &&
           c.Bytes({0xD9,0x54,0x24,0x60}) && c.Scalar(0xD8,H,h) &&
           c.Bytes({0xDE,0xC9,0xD9,0x44,0x24,0x60}) && c.Scalar(0xD8,source,v) &&
           c.Bytes({0x89,0xAE,0xB0,0,0,0,0x89,0xAE,0xC0,0,0,0,0xD8,0x4C,0x24,0x20}) && c.Jump(0x510D62);
    }else if(r.path==CameraPath::AimWeapon){
        ok=c.Bytes({0xD9,0x86,0xB4,0,0,0}) && c.Constant(0x85A5C4,0.0125f) &&
           c.Bytes({0x8B,0x15}) && c.Word(0xB73428) && c.Bytes({0x8B,0x0D}) && c.Word(0xB73424) &&
           c.Bytes({0x89,0x54,0x24,0x34,0xD9,0x44,0x24,0x34}) && c.Constant(0x858B90,4) &&
           c.Bytes({0x89,0x4C,0x24,0x30,0x83,0xC4,4,0xD8,0xC9}) && c.Scalar(0xD8,source,v) &&
           c.Bytes({0xD9,0x44,0x24,0x2C}) && c.Constant(0x8631B0,-2.5f) &&
           c.Bytes({0xD8,0xCA}) && c.Scalar(0xD8,H,h) &&
           c.Bytes({0x89,0x9E,0xC0,0,0,0,0x89,0x9E,0xB0,0,0,0,
                    0xD8,0x86,0xBC,0,0,0,0xD9,0x9E,0xBC,0,0,0,
                    0xD8,0x86,0xAC,0,0,0,0xD9,0x9E,0xAC,0,0,0,0xDD,0xD8}) && c.Jump(0x5225E3);
    }
    // Both scalar operands must coincide with the HDE boundary plan, not just
    // with a second pattern embedded inside another instruction.
    if(!ok || h!=plan.horizontal || v!=r.verticalOperand)return false;
    if(r.path==CameraPath::FirstPersonPed || r.path==CameraPath::Rocket || r.path==CameraPath::M16){
        const auto join=r.path==CameraPath::FirstPersonPed?0x50EFD2:r.path==CameraPath::Rocket?0x511D94:0x510D62;
        CameraFlowCursor out(code,bytes,r.entry,join,read,context);
        if(!CameraInstructionBoundary(code,bytes,join-r.entry) ||
           !out.Bytes({0xD9,0xC9,0x8B,0xCE,0xD8,0x86,0xBC,0,0,0,0xD9,0x9E,0xBC,0,0,0,
                       0xD8,0x86,0xAC,0,0,0,0xD9,0x9E,0xAC,0,0,0}))return false;
    }
    plan.originalCoefficients=true;return true;
}
} // namespace mif
