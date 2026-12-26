#pragma once

#include <windows.h>

// Number of buttons reported to DirectInput consumers: left, right, middle,
// X1 and X2, in the order DIMOUSESTATE uses.
constexpr int kMouseButtonCount = 5;

// One frame worth of mouse movement, in the same units DirectInput reports:
// raw device counts for the axes and WHEEL_DELTA multiples for the wheel.
struct MouseSample {
    LONG x = 0;
    LONG y = 0;
    LONG wheel = 0;
    LONG horizontalWheel = 0;
    // Bit 0 is the left button, bit 4 is X2.
    ULONG buttons = 0;
};

namespace rawmouse {

// Returned by AcquireSlot when no accumulator is free.
constexpr int kInvalidSlot = -1;

// Join one bounded startup generation; retry transient failure after exit.
// Failed cleanup blocks further retries. False preserves real DirectInput.
bool Start();

// Reserves a disabled accumulator. Every device gets its own, because DirectInput gives
// every device its own copy of the movement: two devices reading one
// accumulator would take movement from each other, and the game would receive
// an arbitrary fraction of what the mouse reported.
int AcquireSlot();
void ReleaseSlot(int slot);
// Release only our process registration when no acquired Raw consumer remains.
void YieldRegistrationIfIdle();
// Enable requires Ready and a verified process registration. Failed enables
// leave the slot disabled. Disable reports whether a slot was revoked.
// On a successful enable, return the same focus epoch used to arm loss notifications.
bool SetConsumerEnabled(int slot, bool enabled, unsigned* acquiredFocusEpoch = nullptr);
bool ConsumerActive(int slot);
bool CaptureStopped();
unsigned FocusEpoch();

// Discards everything accumulated in one slot. Called when a device is
// acquired so that movement from before the acquisition is not delivered as
// one jump.
void Reset(int slot);

// Takes a coherent snapshot, retaining any excess beyond LONG range. Called once per
// frame by the DirectInput device proxy. False means no live admission.
bool Take(int slot, MouseSample* sample);

// Per-consumer notification. Duplicates a borrowed caller event once; capture
// signals only its owned duplicate. Failure preserves the old registration.
// nullptr unregisters. ReleaseSlot closes the duplicate under the signaling lock.
bool SetNotificationEvent(int slot, HANDLE event);


} // namespace rawmouse
