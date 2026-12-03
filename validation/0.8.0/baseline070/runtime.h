#pragma once
#include "config.h"
#include "raw_startup.h"
namespace mif {
bool SiblingPath(HMODULE module,const wchar_t* name,wchar_t* output,DWORD capacity) noexcept;
Settings LoadSettings(const wchar_t* path) noexcept;
InitState GetInitializationState() noexcept;
}
