#include "logger.h"
#include <windows.h>
#include <cstdio>
#include <cstring>
namespace {
unsigned versionCalls=0;
LONG WINAPI Version(OSVERSIONINFOW* version) {
 ++versionCalls;
 if(version->dwOSVersionInfoSize!=sizeof(*version)) return -1;
 version->dwMajorVersion=10;version->dwBuildNumber=19045;return 0;
}
}
BOOL QueryPerformanceFrequency(LARGE_INTEGER*) { return FALSE; }
int main(int argc,char** argv){if(argc!=2)return 2;
 if(std::strcmp(argv[1],"disabled")==0){if(!mif::StartDiagnostics(L"log",false,false)||fake::fileWrites||fake::createThreadCalls)return 1;}
 else if(std::strcmp(argv[1],"unwritable")==0){fake::fileAccessDenied=true;if(mif::StartDiagnostics(L"log",false,true)||fake::fileWrites||fake::createThreadCalls)return 1;}
 else if(std::strcmp(argv[1],"thread_failure")==0){fake::threadFailure=true;if(mif::StartDiagnostics(L"log",false,true)||fake::fileWrites!=1||fake::liveThreadHandles)return 1;}
 else if(std::strcmp(argv[1],"version_export")==0){
  fake::ntdllAvailable=true;
  auto function=&Version;
  static_assert(sizeof(function)==sizeof(fake::exportFunction));
  std::memcpy(&fake::exportFunction,&function,sizeof(function));
  if(mif::StartDiagnostics(L"log",false,true)||versionCalls!=1||fake::fileWrites!=1)return 1;
 }
 else if(std::strcmp(argv[1],"missing_version_export")==0){
  fake::ntdllAvailable=true;
  if(mif::StartDiagnostics(L"log",false,true)||versionCalls||fake::fileWrites!=1)return 1;
 }
 else return 2;
 std::printf("PASS: diagnostics %s\n",argv[1]);}
