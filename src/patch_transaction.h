#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
namespace mif {
struct PatchWord {
    std::uintptr_t address=0;
    std::uint32_t before=0,after=0;
    std::uint16_t opcode=0;
};
struct PatchMemory {
    void* context=nullptr;
    bool(*read)(void*,const PatchWord&,std::uint32_t&,std::uint16_t&)=nullptr;
    bool(*protect)(void*,std::uintptr_t,bool,std::uint32_t&)=nullptr;
    bool(*write)(void*,std::uintptr_t,std::uint32_t)=nullptr;
    bool(*flush)(void*)=nullptr;
};
struct PatchResult {
    bool committed=false,conflict=false,rollbackComplete=true,protectionRestored=true;
    // A foreign word is a conflict, but does not keep our cells alive. A failed
    // read is conservatively treated as residual ownership until a later retry.
    bool residualOwned=true;
    bool Complete()const noexcept {
        return committed&&!conflict&&rollbackComplete&&protectionRestored;
    }
    bool CleanlyRestored()const noexcept {
        return !residualOwned&&protectionRestored&&rollbackComplete;
    }
};
// Caller coordinates threads. Fixed storage; no allocation while memory is writable.
inline PatchResult CommitPatchWords(const PatchWord* words,std::size_t count,bool restore,
                                    const PatchMemory& api)noexcept {
    PatchResult result;
    if(!words||count>10||!api.read||!api.protect||!api.write||!api.flush)return result;
    const auto inspectOwnership=[&]()noexcept {
        result.residualOwned=false;
        for(std::size_t i=0;i<count;++i) {
            std::uint32_t value=0;std::uint16_t opcode=0;
            if(!api.read(api.context,words[i],value,opcode)||value==words[i].after)
                result.residualOwned=true;
        }
    };
    std::array<std::size_t,10> selected{};
    std::array<std::uint32_t,10> protection{};
    std::size_t selectedCount=0;
    for(std::size_t i=0;i<count;++i) {
        std::uint32_t value=0;std::uint16_t opcode=0;
        const bool readable=api.read(api.context,words[i],value,opcode);
        if(!readable||opcode!=words[i].opcode||value!=(restore?words[i].after:words[i].before)) {
            result.conflict=true;
            if(!restore){inspectOwnership();return result;}
            // A changed opcode can change instruction geometry. Preserve all
            // foreign bytes; an unchanged cell address remains residual ownership.
            continue;
        }
        selected[selectedCount++]=i;
    }
    std::size_t writable=0;
    for(;writable<selectedCount;++writable)
        if(!api.protect(api.context,words[selected[writable]].address,true,protection[writable]))break;
    if(writable==selectedCount) {
        std::size_t attempted=0;bool wrote=true;
        while(attempted<selectedCount) {
            const auto& word=words[selected[attempted++]];
            if(!api.write(api.context,word.address,restore?word.before:word.after)) {
                wrote=false;break;
            }
        }
        result.committed=wrote&&api.flush(api.context);
        if(!result.committed) {
            for(std::size_t i=0;i<attempted;++i) {
                const auto& word=words[selected[i]];
                if(!api.write(api.context,word.address,restore?word.after:word.before))
                    result.rollbackComplete=false;
            }
            if(!api.flush(api.context))result.rollbackComplete=false;
        }
    }
    for(std::size_t i=writable;i>0;--i)
        if(!api.protect(api.context,words[selected[i-1]].address,false,protection[i-1]))
            result.protectionRestored=false;
    inspectOwnership();
    return result;
}
} // namespace mif
