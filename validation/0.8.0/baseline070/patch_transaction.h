#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
namespace mif {
struct PatchWord {std::uintptr_t address=0;std::uint32_t before=0,after=0;std::uint16_t opcode=0;};
struct PatchMemory {
 void* context=nullptr;
 bool(*read)(void*,const PatchWord&,std::uint32_t&,std::uint16_t&)=nullptr;
 bool(*protect)(void*,std::uintptr_t,bool,std::uint32_t&)=nullptr;
 bool(*write)(void*,std::uintptr_t,std::uint32_t)=nullptr;
 bool(*flush)(void*)=nullptr;
};
struct PatchResult {
 bool committed=false,conflict=false,rollbackComplete=true,protectionRestored=true;
 bool Complete()const noexcept{return committed&&!conflict&&rollbackComplete&&protectionRestored;}
};
// Caller coordinates threads. Fixed storage; no allocation while memory is writable.
inline PatchResult CommitPatchWords(const PatchWord* words,std::size_t count,bool restore,const PatchMemory& api)noexcept{
 PatchResult r;
 if(!words||count>10||!api.read||!api.protect||!api.write||!api.flush)return r;
 std::array<std::size_t,10> selected{};std::array<std::uint32_t,10> protection{};std::size_t n=0;
 for(std::size_t i=0;i<count;++i){std::uint32_t value=0;std::uint16_t opcode=0;
  if(!api.read(api.context,words[i],value,opcode)||opcode!=words[i].opcode||value!=(restore?words[i].after:words[i].before)){
   r.conflict=true;if(!restore)return r;continue; // Restore other still-owned sites.
  }selected[n++]=i;
 }
 std::size_t writable=0;
 for(;writable<n;++writable)if(!api.protect(api.context,words[selected[writable]].address,true,protection[writable]))break;
 if(writable==n){std::size_t attempted=0;bool wrote=true;
  for(;attempted<n;){const auto& w=words[selected[attempted++]];if(!api.write(api.context,w.address,restore?w.before:w.after)){wrote=false;break;}}
  r.committed=wrote&&api.flush(api.context);
  if(!r.committed){
   for(std::size_t i=0;i<attempted;++i){const auto& w=words[selected[i]];if(!api.write(api.context,w.address,restore?w.after:w.before))r.rollbackComplete=false;}
   if(!api.flush(api.context))r.rollbackComplete=false;
  }
 }
 for(std::size_t i=writable;i>0;--i)if(!api.protect(api.context,words[selected[i-1]].address,false,protection[i-1]))r.protectionRestored=false;
 return r;
}
}
