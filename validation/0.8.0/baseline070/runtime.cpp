#include "runtime.h"
#include <memory>
#include <new>
namespace mif {
bool SiblingPath(HMODULE module,const wchar_t* name,wchar_t* output,DWORD capacity) noexcept {
    if(!module || !name || !output || !capacity) return false;
    const DWORD n=GetModuleFileNameW(module,output,capacity);
    if(!n || n>=capacity) { output[0]=0;return false; }
    DWORD base=0;
    for(DWORD i=0;i<n;++i) if(output[i]==L'\\' || output[i]==L'/') base=i+1;
    if(!base) { output[0]=0;return false; }
    DWORD i=0;
    while(name[i]) {
        if(base+i>=capacity-1) { output[0]=0;return false; }
        output[base+i]=name[i];++i;
    }
    output[base+i]=0;return true;
}
Settings LoadSettings(const wchar_t* path) noexcept {
    Settings result;
    const HANDLE file=CreateFileW(path,GENERIC_READ,FILE_SHARE_READ,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE) {
        const DWORD error=GetLastError();
        if(error!=ERROR_FILE_NOT_FOUND && error!=ERROR_PATH_NOT_FOUND) { result.enabled=false;result.issues=1; }
        return result;
    }
    LARGE_INTEGER size{};
    const std::unique_ptr<char[]> bytes(new(std::nothrow) char[kMaxConfigBytes+1]{});
    DWORD read=0;
    if(!bytes || !GetFileSizeEx(file,&size) || size.QuadPart<0 || size.QuadPart>static_cast<LONGLONG>(kMaxConfigBytes) ||
       !ReadFile(file,bytes.get(),static_cast<DWORD>(size.QuadPart),&read,nullptr) || read!=static_cast<DWORD>(size.QuadPart)) {
        result.enabled=false;result.issues=1;
    } else result=ParseSettings(std::string_view(bytes.get(),read));
    if(!CloseHandle(file)) { result.enabled=false;++result.issues; }
    return result;
}
}
