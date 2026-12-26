#pragma once
#include <windows.h>

namespace mif {
// A cooperative HWND is cached by value. IsWindow alone also accepts a
// destroyed game handle which Windows has since reused for another process.
inline bool IsProcessInputWindow(HWND window) noexcept {
    DWORD processId = 0;
    return window && GetWindowThreadProcessId(window, &processId) != 0 &&
           processId == GetCurrentProcessId();
}
} // namespace mif
