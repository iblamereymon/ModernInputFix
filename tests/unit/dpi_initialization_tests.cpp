#include "dpi_awareness.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
namespace {
const char* scenario=nullptr;int actual=0;unsigned modern=0,legacy=0,shcore=0;
HANDLE WINAPI Thread(){return reinterpret_cast<HANDLE>(static_cast<LONG_PTR>(actual==2?-3:actual==1?-2:-1));}
int WINAPI Awareness(HANDLE){return actual;} BOOL WINAPI Equal(HANDLE a,HANDLE b){return a==b;}
BOOL WINAPI Modern(HANDLE request){++modern;
 if(std::strcmp(scenario,"denied")==0){SetLastError(5);return FALSE;}
 if(std::strcmp(scenario,"unknown")==0){SetLastError(8);return FALSE;}
 if(request==reinterpret_cast<HANDLE>(static_cast<LONG_PTR>(-4))){SetLastError(87);return FALSE;}
 actual=2;return TRUE;}
LONG WINAPI Shcore(int){++shcore;return static_cast<LONG>(0x80004001u);}
BOOL WINAPI Legacy(){++legacy;actual=1;return TRUE;}
template<class T> FARPROC Function(T p){FARPROC r=nullptr;static_assert(sizeof(p)==sizeof(r));std::memcpy(&r,&p,sizeof(r));return r;}
FARPROC Resolve(const char* name){
 if(!std::strcmp(name,"GetThreadDpiAwarenessContext"))return Function(Thread);
 if(!std::strcmp(name,"GetAwarenessFromDpiAwarenessContext"))return Function(Awareness);
 if(!std::strcmp(name,"AreDpiAwarenessContextsEqual"))return Function(Equal);
 if(!std::strcmp(name,"SetProcessDpiAwarenessContext"))return std::strcmp(scenario,"shcore")==0?nullptr:Function(Modern);
 if(!std::strcmp(name,"SetProcessDpiAwareness"))return Function(Shcore);
 if(!std::strcmp(name,"SetProcessDPIAware"))return Function(Legacy);
 return nullptr;
}
}
int main(int argc,char** argv){if(argc!=2)return 2;scenario=argv[1];fake::ntdllAvailable=true;boundary::resolver=Resolve;
 if(!std::strcmp(scenario,"window"))boundary::hasProcessWindow=true;
 if(!std::strcmp(scenario,"aware"))actual=1;
 // Baseline signature initially has no serialized boundary; test fallback first.
 mif::InitializeDpi(true,std::strcmp(scenario,"async")!=0);
 bool ok=true;
 if(!std::strcmp(scenario,"unsupported"))ok=modern==2&&mif::EffectiveDpiMode()==mif::DpiMode::PerMonitor;
 else if(!std::strcmp(scenario,"shcore"))ok=shcore==1&&legacy==1&&mif::EffectiveDpiMode()==mif::DpiMode::System;
 else if(!std::strcmp(scenario,"denied")||!std::strcmp(scenario,"unknown"))ok=modern==1&&legacy==0&&shcore==0;
 else ok=modern==0&&legacy==0&&shcore==0;
 if(!ok){std::fprintf(stderr,"FAIL: DPI %s modern=%u legacy=%u shcore=%u\n",scenario,modern,legacy,shcore);return 1;}
 std::printf("PASS: DPI %s\n",scenario);
}
