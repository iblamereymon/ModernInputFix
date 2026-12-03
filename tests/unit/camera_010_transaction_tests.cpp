#include "patch_transaction.h"
#include <array>
#include <cstdio>
struct Memory {
    std::array<std::uint32_t,2> values{{100,200}};
    std::array<std::uint16_t,2> opcodes{{0x05d9,0x0dd8}};
    int writes=0, prepares=0, restores=0, flushes=0;
    int failWrite=-1, failPrepare=-1, failRestore=-1, failFlush=-1;
    bool unreadable=false;
};
static bool Read(void* p,const mif::PatchWord& w,std::uint32_t& value,std::uint16_t& opcode) {
    const auto& m=*static_cast<Memory*>(p);
    value=m.values[w.address];opcode=m.opcodes[w.address];return !m.unreadable;
}
static bool Protect(void* p,std::uintptr_t,bool enable,std::uint32_t& protection) {
    auto& m=*static_cast<Memory*>(p);
    if(enable){protection=0x20;return m.prepares++!=m.failPrepare;}
    return m.restores++!=m.failRestore;
}
static bool Write(void* p,std::uintptr_t address,std::uint32_t value) {
    auto& m=*static_cast<Memory*>(p);m.values[address]=value;return m.writes++!=m.failWrite;
}
static bool Flush(void* p){auto& m=*static_cast<Memory*>(p);return m.flushes++!=m.failFlush;}
int main() {
    const mif::PatchWord words[]{{0,10,100,0x05d9},{1,20,200,0x0dd8}};
    Memory m;
    m.opcodes[0]=0x0dd9; // Foreign arithmetic edit, but operand still references our cell.
    m.values[1]=999; // A foreign operand is never ours to restore.
    auto result=mif::CommitPatchWords(words,2,true,{&m,Read,Protect,Write,Flush});
    if(m.values[0]!=100 || m.values[1]!=999 || m.opcodes[0]!=0x0dd9 || !result.conflict || !result.residualOwned || result.CleanlyRestored()) {
        std::fputs("FAIL: unknown opcode must preserve all foreign bytes and retain residual cell\n",stderr);
        return 1;
    }
    m=Memory{};m.values={{10,999}};
    result=mif::CommitPatchWords(words,2,false,{&m,Read,Protect,Write,Flush});
    if(!result.conflict||result.residualOwned||m.writes!=0){
        std::fputs("FAIL: rejected installation with only original/foreign operands has no residual ownership\n",stderr);
        return 1;
    }
    m=Memory{};m.values[1]=999;
    result=mif::CommitPatchWords(words,2,true,{&m,Read,Protect,Write,Flush});
    if(!result.conflict||!result.CleanlyRestored()||result.Complete()||m.values[0]!=10||m.values[1]!=999){
        std::fputs("FAIL: clean partial foreign retirement is distinct from unresolved cleanup\n",stderr);
        return 1;
    }
    std::puts("PASS: foreign code preservation, residual ownership and clean conflict classification");
}
