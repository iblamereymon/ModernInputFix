#include "cursor_fix.h"
#include <windows.h>
#include <cstdio>
int main() {
    mif::SetCursorRequest(0, reinterpret_cast<HWND>(1), true);
    RECT ours{};
    GetClipCursor(&ours);
    if (ours.left != -1920 || ours.right != -1120)
        return 1;
    const unsigned applied = boundary::clipCalls;
    mif::RefreshCursorClip();
    if (boundary::clipCalls != applied)
        return 1;
    fake::foregroundWindow = reinterpret_cast<HWND>(2);
    mif::RefreshCursorClip();
    RECT released{};
    GetClipCursor(&released);
    if (released.right != 1920)
        return 1;
    fake::foregroundWindow = reinterpret_cast<HWND>(1);
    mif::RefreshCursorClip();
    RECT foreign{-1500, 0, -1200, 300};
    ClipCursor(&foreign);
    mif::RefreshCursorClip();
    mif::ClearCursorRequest(0);
    RECT actual{};
    GetClipCursor(&actual);
    if (actual.left != foreign.left || actual.right != foreign.right)
        return 1;
    std::puts("PASS: cursor ownership, negative origin, no redundant clip and preservation of "
              "foreign confinement");
}
