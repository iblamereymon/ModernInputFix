#include "cursor_fix.h"
#include "dpi_awareness.h"
#include <windows.h>
#include <condition_variable>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <thread>

namespace {
void Check(bool condition, const char* message) {
    if (condition) return;
    std::fprintf(stderr, "FAIL: %s\n", message);
    std::exit(1);
}

HANDLE callerDpi = reinterpret_cast<HANDLE>(1);
HANDLE windowDpi = reinterpret_cast<HANDLE>(2);
HANDLE currentDpi = callerDpi;
bool windowHasDpi = true;

HANDLE WINAPI ThreadDpi() { return currentDpi; }
HANDLE WINAPI WindowDpi(HWND) { return windowHasDpi ? windowDpi : nullptr; }
HANDLE WINAPI SetDpi(HANDLE next) {
    const HANDLE previous = currentDpi;
    currentDpi = next;
    return previous;
}
template <class T> FARPROC Function(T pointer) {
    FARPROC result;
    static_assert(sizeof(result) == sizeof(pointer));
    std::memcpy(&result, &pointer, sizeof(result));
    return result;
}
FARPROC ResolveDpi(const char* name) {
    if (!std::strcmp(name, "GetThreadDpiAwarenessContext")) return Function(ThreadDpi);
    if (!std::strcmp(name, "GetWindowDpiAwarenessContext")) return Function(WindowDpi);
    if (!std::strcmp(name, "SetThreadDpiAwarenessContext")) return Function(SetDpi);
    return nullptr;
}

std::mutex pauseLock;
std::condition_variable pauseChanged;
bool requestPending = false, allowRequest = false;
thread_local bool pauseRequest = false;

void PauseBeforeClipLock(SRWLOCK*) {
    if (!pauseRequest) return;
    std::unique_lock<std::mutex> lock(pauseLock);
    requestPending = true;
    pauseChanged.notify_all();
    pauseChanged.wait(lock, [] { return allowRequest; });
}
}

int main() {
    const auto window = reinterpret_cast<HWND>(1);
    mif::SetCursorRequest(0, window, true);
    Check(boundary::clipCalls == 0, "capture clip admission starts closed");
    mif::OpenCaptureClipSession();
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

    ClipCursor(nullptr);
    mif::SetCursorRequest(0, window, true);
    // When the request wins the lock, shutdown clears it without waiting for
    // the owning proxy to call Unacquire or Release.
    mif::CloseCaptureClipSession();
    GetClipCursor(&actual);
    Check(actual.right == 1920, "closing capture restores a matching owned clip");
    mif::OpenCaptureClipSession();
    mif::RefreshCursorClip();
    GetClipCursor(&actual);
    Check(actual.right == 1920, "shutdown discards prior generation requests");

    // When shutdown wins, a caller suspended at cursor admission cannot
    // reinstate confinement after it resumes.
    fake::beforeSrwLock = PauseBeforeClipLock;
    std::thread acquiring([&] {
        pauseRequest = true;
        mif::SetCursorRequest(0, window, true);
    });
    {
        std::unique_lock<std::mutex> lock(pauseLock);
        pauseChanged.wait(lock, [] { return requestPending; });
    }
    mif::CloseCaptureClipSession();
    {
        std::lock_guard<std::mutex> lock(pauseLock);
        allowRequest = true;
    }
    pauseChanged.notify_all();
    acquiring.join();
    fake::beforeSrwLock = nullptr;
    mif::RefreshCursorClip();
    GetClipCursor(&actual);
    Check(actual.right == 1920, "late request cannot reinstall a clip after close");

    mif::OpenCaptureClipSession();
    mif::SetCursorRequest(0, window, true);
    ClipCursor(&foreign);
    mif::CloseCaptureClipSession();
    GetClipCursor(&actual);
    Check(actual.left == foreign.left && actual.right == foreign.right,
          "shutdown preserves a third-party replacement of its clip");

    ClipCursor(nullptr);
    mif::OpenCaptureClipSession();
    mif::SetCursorRequest(0, window, true);
    boundary::getClipFailuresRemaining = 1;
    mif::CloseCaptureClipSession();
    Check(GetClipCursor(&actual) && actual.right == 1920,
          "failed ownership lookup receives one checked cleanup retry");

    mif::OpenCaptureClipSession();
    mif::SetCursorRequest(0, window, true);
    boundary::clipFailuresRemaining = 3;
    const auto beforeClose = boundary::clipCalls;
    mif::CloseCaptureClipSession();
    Check(boundary::clipCalls == beforeClose + 2 && boundary::clipFailuresRemaining == 1,
          "failed clip release receives bounded cleanup retries");
    boundary::clipFailuresRemaining = 0;
    ClipCursor(&foreign);
    mif::CloseCaptureClipSession();
    Check(GetClipCursor(&actual) && actual.left == foreign.left && actual.right == foreign.right,
          "cleanup of retained ownership rechecks for intervening confinement");
    // Cleanup may run on a different-DPI thread after the former HWND is gone.
    ClipCursor(nullptr);
    fake::ntdllAvailable = true;
    boundary::resolver = ResolveDpi;
    mif::InitializeDpi(true);
    mif::OpenCaptureClipSession();
    mif::SetCursorRequest(0, window, true);
    Check(GetClipCursor(&actual) && actual.right == -1120 && currentDpi == callerDpi,
          "setup applies confinement with the window context and restores caller DPI");
    windowHasDpi = false;
    mif::CloseCaptureClipSession();
    Check(GetClipCursor(&actual) && actual.right == 1920 && currentDpi == callerDpi,
          "shutdown releases our clip after the previous HWND loses its DPI context");

    windowHasDpi = true;
    mif::OpenCaptureClipSession();
    mif::SetCursorRequest(0, window, true);
    Check(GetClipCursor(&actual) && actual.right == -1120,
          "new session can install confinement after window destruction");
    ClipCursor(&foreign);
    windowHasDpi = false;
    mif::CloseCaptureClipSession();
    Check(GetClipCursor(&actual) && actual.left == foreign.left && actual.right == foreign.right
          && currentDpi == callerDpi, "destroyed-window cleanup preserves a foreign clip");
    // Desktop/other-process changes can occur while Win32 computes client
    // coordinates, outside of our own mutex. Do not overwrite their confinement.
    ClipCursor(nullptr);
    windowHasDpi = true;
    mif::OpenCaptureClipSession();
    boundary::afterClientToScreen = [] {
        const RECT external{-1500, 0, -1200, 300};
        ClipCursor(&external);
        boundary::afterClientToScreen = nullptr;
    };
    mif::SetCursorRequest(0, window, true);
    Check(GetClipCursor(&actual) && actual.left == foreign.left && actual.right == foreign.right,
          "user/overlay clip changed during coordinate lookup must not be overwritten");
    mif::CloseCaptureClipSession();

    ClipCursor(nullptr);
    mif::OpenCaptureClipSession();
    boundary::afterClientToScreen = [] {
        fake::foregroundWindow = reinterpret_cast<HWND>(2);
        boundary::afterClientToScreen = nullptr;
    };
    mif::SetCursorRequest(0, window, true);
    Check(GetClipCursor(&actual) && actual.right == 1920, "focus loss during lookup prevents late confinement");
    fake::foregroundWindow = window;
    mif::RefreshCursorClip();
    Check(GetClipCursor(&actual) && actual.right == -1120, "new foreground observation recovers confinement");
    boundary::clientToScreenFailure = true;
    mif::RefreshCursorClip();
    Check(GetClipCursor(&actual) && actual.right == 1920, "unusable screen coordinates release the stale owned area");
    boundary::clientToScreenFailure = false;
    mif::CloseCaptureClipSession();
    // IsWindow may still be true after the old numeric HWND has been recycled.
    fake::foregroundWindow = window;
    fake::foregroundProcessId = 2;
    ClipCursor(nullptr);
    mif::OpenCaptureClipSession();
    mif::SetCursorRequest(0, window, true);
    Check(GetClipCursor(&actual) && actual.right == 1920,
          "recycled foreground handle owned by another process is not a game clip target");
    mif::CloseCaptureClipSession();
    fake::foregroundProcessId = 1;
    std::puts("PASS: cursor ownership, negative origin, admission and shutdown ordering");
}
