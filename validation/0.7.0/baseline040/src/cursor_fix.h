#pragma once
#include <windows.h>
namespace mif {
void SetCursorRequest(int owner, HWND window, bool exclusiveAcquired) noexcept;
void ClearCursorRequest(int owner) noexcept;
void RefreshCursorClip() noexcept;
} // namespace mif
