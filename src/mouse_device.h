#pragma once

#include <windows.h>
#include <dinput.h>

#include "raw_input.h"

// ANSI DirectInput tear-off backed by coherent per-consumer Raw Input state.
// The transferred native reference supplies metadata and controlling IUnknown.
// Unicode, buffered input, custom formats and unsupported native capabilities
// select a permanent native handover; native events are never synthesized.
// State transitions are serialized independently from the raw accumulator lock.
class RawMouseDevice final : public IDirectInputDevice8A {
public:
    RawMouseDevice(IDirectInputDevice8A* inner, bool unicode);

    // IUnknown
    STDMETHOD(QueryInterface)(REFIID riid, LPVOID* object) override;
    STDMETHOD_(ULONG, AddRef)() override;
    STDMETHOD_(ULONG, Release)() override;

    // IDirectInputDevice8A
    STDMETHOD(GetCapabilities)(LPDIDEVCAPS caps) override;
    STDMETHOD(EnumObjects)(LPDIENUMDEVICEOBJECTSCALLBACKA callback, LPVOID ref,
                           DWORD flags) override;
    STDMETHOD(GetProperty)(REFGUID guid, LPDIPROPHEADER header) override;
    STDMETHOD(SetProperty)(REFGUID guid, LPCDIPROPHEADER header) override;
    STDMETHOD(Acquire)() override;
    STDMETHOD(Unacquire)() override;
    STDMETHOD(GetDeviceState)(DWORD size, LPVOID data) override;
    STDMETHOD(GetDeviceData)(DWORD objectDataSize, LPDIDEVICEOBJECTDATA data,
                             LPDWORD inOut, DWORD flags) override;
    STDMETHOD(SetDataFormat)(LPCDIDATAFORMAT format) override;
    STDMETHOD(SetEventNotification)(HANDLE event) override;
    STDMETHOD(SetCooperativeLevel)(HWND window, DWORD flags) override;
    STDMETHOD(GetObjectInfo)(LPDIDEVICEOBJECTINSTANCEA instance, DWORD object,
                             DWORD how) override;
    STDMETHOD(GetDeviceInfo)(LPDIDEVICEINSTANCEA instance) override;
    STDMETHOD(RunControlPanel)(HWND owner, DWORD flags) override;
    STDMETHOD(Initialize)(HINSTANCE instance, DWORD version,
                          REFGUID guid) override;
    STDMETHOD(CreateEffect)(REFGUID guid, LPCDIEFFECT effect,
                            LPDIRECTINPUTEFFECT* created,
                            LPUNKNOWN outer) override;
    STDMETHOD(EnumEffects)(LPDIENUMEFFECTSCALLBACKA callback, LPVOID ref,
                           DWORD type) override;
    STDMETHOD(GetEffectInfo)(LPDIEFFECTINFOA info, REFGUID guid) override;
    STDMETHOD(GetForceFeedbackState)(LPDWORD state) override;
    STDMETHOD(SendForceFeedbackCommand)(DWORD command) override;
    STDMETHOD(EnumCreatedEffectObjects)(
        LPDIENUMCREATEDEFFECTOBJECTSCALLBACK callback, LPVOID ref,
        DWORD flags) override;
    STDMETHOD(Escape)(LPDIEFFESCAPE escape) override;
    STDMETHOD(Poll)() override;
    STDMETHOD(SendDeviceData)(DWORD objectDataSize,
                              LPCDIDEVICEOBJECTDATA data, LPDWORD inOut,
                              DWORD flags) override;
    STDMETHOD(EnumEffectsInFile)(LPCSTR fileName,
                                 LPDIENUMEFFECTSINFILECALLBACK callback,
                                 LPVOID ref, DWORD flags) override;
    STDMETHOD(WriteEffectToFile)(LPCSTR fileName, DWORD entries,
                                 LPDIFILEEFFECT fileEffect,
                                 DWORD flags) override;
    STDMETHOD(BuildActionMap)(LPDIACTIONFORMATA format, LPCSTR userName,
                              DWORD flags) override;
    STDMETHOD(SetActionMap)(LPDIACTIONFORMATA format, LPCSTR userName,
                            DWORD flags) override;
    STDMETHOD(GetImageInfo)(LPDIDEVICEIMAGEINFOHEADERA header) override;

private:
    ~RawMouseDevice();

    void ApplyCursorClip();
    void ReleaseCursorClip();
    // False if a previously valid Raw acquisition was lost during handover.
    bool EnterPassthrough(unsigned reason=0);
    void DropRawAcquisition();
    HRESULT AcquireNative();
    HRESULT ReadNativeState(DWORD size, LPVOID data);
    bool RecoverRawLoss();
    bool RawFocusLost() const;
    bool ReconcileFocus();

    SRWLOCK m_stateLock=SRWLOCK_INIT;
    unsigned m_identifier=0;
    bool m_readObserved=false,m_movementObserved=false;
    ULONG m_lastButtons=0;
    LONG m_references = 1;
    IDirectInputDevice8A* m_inner = nullptr;
    bool m_passthrough = false;
    bool m_acquired = false;
    unsigned m_focusEpoch=0;
    bool m_exclusive = false;
    bool m_dataFormatSet = false;
    int m_slot = rawmouse::kInvalidSlot;
    DWORD m_stateSize = 0;
    DWORD m_bufferSize = 0;
    HWND m_window = nullptr;
    HANDLE m_notificationEvent = nullptr;

};
