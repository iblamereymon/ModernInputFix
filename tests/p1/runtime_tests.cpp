#include "runtime.h"
#include <cstdio>
#include <cstdlib>
#include <cwchar>
static void check(bool ok,const char* s){if(!ok){std::fprintf(stderr,"FAIL: %s\n",s);std::exit(1);}}
int main(){wchar_t out[256]{};
 check(mif::SiblingPath(reinterpret_cast<HMODULE>(1),L"ModernInputFix.ini",out,256)&&std::wcscmp(out,L"C:\\GTA\\scripts\\ModernInputFix.ini")==0,"ASI-relative configuration");
 check(!mif::SiblingPath(reinterpret_cast<HMODULE>(1),L"ModernInputFix.ini",out,5)&&out[0]==0,"truncated path");
 auto s=mif::LoadSettings(L"config");check(s.enabled&&!s.issues,"missing config");fake::fileAccessDenied=true;s=mif::LoadSettings(L"config");check(!s.enabled&&s.issues==1,"unreadable config");
 fake::fileAccessDenied=false;fake::fileExists=true;fake::fileData="[General]\nEnabled=0\n";fake::fileLength=20;s=mif::LoadSettings(L"config");check(!s.enabled&&!s.issues,"supported file");
 fake::fileLength=65537;s=mif::LoadSettings(L"config");check(!s.enabled&&s.issues==1,"oversized file");fake::fileLength=20;fake::shortRead=true;s=mif::LoadSettings(L"config");check(!s.enabled&&s.issues==1,"short read");
 fake::shortRead=false;fake::closeFailure=true;s=mif::LoadSettings(L"config");check(!s.enabled&&s.issues,"close failure");
 std::puts("PASS: configuration file/path boundaries");}
