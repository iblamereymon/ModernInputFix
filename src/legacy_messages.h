#pragma once

#include <windows.h>

// Legacy mouse message suppression.
//
// RIDEV_NOLEGACY is what actually removes the stutter: the per-packet work
// Windows does to generate WM_MOUSEMOVE and friends for this process costs
// more than the raw input read itself, and it is done under the desktop input
// lock, so it serialises against the game thread rather than merely competing
// with it for CPU. The messages the front-end genuinely needs, the cursor
// position, the clicks, the wheel and the double clicks, are posted back to
// the game window from here instead.
namespace legacy {
namespace detail {
// Written only on the Raw capture thread, including silent release retirement.
struct ButtonMemory { WPARAM keys{}; DWORD lastPressTicks[5]{}; };
inline ButtonMemory buttons;
} // namespace detail

// Clear only previously held buttons that no physical mouse holds anymore.
// The UI never saw an UP, so the next DOWN must start a fresh double-click
// sequence. No message is posted to a background window.
inline void RetirePhysicalReleases(unsigned released) noexcept {
    constexpr WPARAM keys[] = {MK_LBUTTON, MK_RBUTTON, MK_MBUTTON, MK_XBUTTON1, MK_XBUTTON2};
    for (unsigned i=0; i<sizeof(keys)/sizeof(keys[0]); ++i) {
        if (!(released & (1u << i))) continue;
        detail::buttons.keys &= ~keys[i];
        detail::buttons.lastPressTicks[i] = 0;
    }
}

// The cooperative game window, published after successful Raw acquisition.
void SetTargetWindow(HWND window);
HWND TargetWindow();

// Re-reads the client size and the double-click metrics of the target
// window. Called from the raw input thread's maintenance timer.
void RefreshTargetMetrics();
void ResetInputState();

// Posts WM_MOUSEMOVE with where Windows has put the cursor, rate limited and
// only when the position changed. Called for every packet.
void TrackCursor();

// Posts the button and wheel messages for one packet's RI_MOUSE_* flags.
void PostButtons(USHORT flags, LONG wheel);

} // namespace legacy
