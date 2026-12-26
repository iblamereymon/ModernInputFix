#include "mouse_device.h"

#include "legacy_messages.h"
#include "logger.h"
#include "cursor_fix.h"
#include "config.h"
#include "sensitivity_fix.h"
#include "input_timing.h"
#include "camera_probe.h"
#include <atomic>
#include <cstddef>
#include <cstring>

namespace {
std::atomic<unsigned> nextConsumerIdentifier{1};
constexpr unsigned kCaptureFallback = 5;

static_assert(sizeof(DIMOUSESTATE) == offsetof(DIMOUSESTATE2, rgbButtons) + 4);
static_assert(sizeof(DIMOUSESTATE2) == offsetof(DIMOUSESTATE2, rgbButtons) + 8);
class DeviceStateLock {
  public:
    explicit DeviceStateLock(SRWLOCK& value) : lock_(value) { AcquireSRWLockExclusive(&lock_); }
    ~DeviceStateLock() { ReleaseSRWLockExclusive(&lock_); }

  private:
    SRWLOCK& lock_;
};

// Accept complete standard relative mappings. Specific axes/instances are
// order independent; wildcard buttons retain SDK enumeration order. Other
// native-accepted layouts use native input.

bool IsStandardMouseFormat(LPCDIDATAFORMAT f) {
    // The optional-object bit appears in standard DirectInput mouse formats,
    // but the Microsoft SDK does not expose MinGW's DIDFT_OPTIONAL name.
    constexpr DWORD optionalObjectFlag = 0x80000000u;
    if (!f || f->dwSize != sizeof(DIDATAFORMAT) || f->dwObjSize != sizeof(DIOBJECTDATAFORMAT) ||
        f->dwFlags != DIDF_RELAXIS || !f->rgodf)
        return false;
    const DWORD buttons = f->dwDataSize == sizeof(DIMOUSESTATE)    ? 4u
                          : f->dwDataSize == sizeof(DIMOUSESTATE2) ? 8u
                                                                   : 0u;
    if (!buttons || f->dwNumObjs != 3 + buttons)
        return false;
    DWORD seen = 0;
    DWORD buttonOrdinal=0;
    bool wildcardButtons=false,orderedButtons=true;
    for (DWORD i = 0; i < f->dwNumObjs; ++i) {
        const auto& o = f->rgodf[i];
        DWORD object = 0;
        if (o.dwOfs == DIMOFS_X)
            object = 0;
        else if (o.dwOfs == DIMOFS_Y)
            object = 1;
        else if (o.dwOfs == DIMOFS_Z)
            object = 2;
        else if (o.dwOfs >= DIMOFS_BUTTON0 && o.dwOfs < DIMOFS_BUTTON0 + buttons)
            object = 3 + o.dwOfs - DIMOFS_BUTTON0;
        else
            return false;
        if (seen & (1u << object))
            return false;
        seen |= 1u << object;
        const GUID* expected = object == 0   ? &GUID_XAxis
                               : object == 1 ? &GUID_YAxis
                               : object == 2 ? &GUID_ZAxis
                                             : &GUID_Button;
        // SDK c_dfDIMouse/c_dfDIMouse2 use anonymous button GUIDs. Their
        // button type/instance/offset still defines the standard mapping;
        // axes require their specific GUID to avoid accepting another axis.
        if ((o.pguid ? !IsEqualGUID(*o.pguid,*expected) : object<3) || o.dwFlags != 0)
            return false;
        const DWORD type = o.dwType & 0xffu;
        const DWORD instance = o.dwType & DIDFT_ANYINSTANCE;
        const DWORD expectedType = object < 3 ? DWORD(DIDFT_AXIS) : DWORD(DIDFT_BUTTON);
        if(object>=3){
            orderedButtons=orderedButtons&&(object-3==buttonOrdinal);
            ++buttonOrdinal;
            wildcardButtons=wildcardButtons||instance==DIDFT_ANYINSTANCE;
        }
        if (type != expectedType ||
            (instance != DIDFT_ANYINSTANCE &&
             instance != ((object < 3 ? object : object - 3) << 8)) ||
            (o.dwType & ~(optionalObjectFlag | DIDFT_ANYINSTANCE | 0xffu)))
            return false;
    }
    // Wildcard buttons select native instances in descriptor order. Reordered
    // wildcard layouts are not equivalent to standard button offsets.
    return seen == ((1u << (3 + buttons)) - 1) && (!wildcardButtons||orderedButtons);
}

DWORD ButtonCountForStateSize(DWORD stateSize) {
    DWORD available = stateSize == sizeof(DIMOUSESTATE) ? 4u : 8u;
    return available < kMouseButtonCount ? available : kMouseButtonCount;
}

} // namespace

RawMouseDevice::RawMouseDevice(IDirectInputDevice8A* inner, bool unicode) : m_inner(inner) {
    m_identifier=nextConsumerIdentifier.fetch_add(1,std::memory_order_relaxed);
    mif::Record(mif::Event::ProxyCreated,m_identifier);
    (void)unicode; // Unicode creations are retained natively by WrapMouseDevice.
    m_slot = rawmouse::AcquireSlot();
    if (m_slot == rawmouse::kInvalidSlot)
        EnterPassthrough(6); // A known native mouse has escaped the Raw capacity.
}

RawMouseDevice::~RawMouseDevice() {
    mif::Record(mif::Event::ProxyDestroyed,m_identifier);
    ReleaseCursorClip();
    rawmouse::ReleaseSlot(m_slot);
    rawmouse::YieldRegistrationIfIdle();
    m_slot = rawmouse::kInvalidSlot;
    if (m_inner) {
        m_inner->Release();
        m_inner = nullptr;
    }
}

HRESULT STDMETHODCALLTYPE RawMouseDevice::QueryInterface(REFIID riid, LPVOID* object) {
    DeviceStateLock stateLock(m_stateLock);
    if (!object) {
        return E_POINTER;
    }

    *object = nullptr;
    if (riid == IID_IDirectInputDeviceA || riid == IID_IDirectInputDevice2A ||
        riid == IID_IDirectInputDevice7A || riid == IID_IDirectInputDevice8A) {
        LPVOID probe = nullptr;
        const HRESULT supported = m_inner->QueryInterface(riid, &probe);
        if (FAILED(supported) || !probe)
            return FAILED(supported) ? supported : E_NOINTERFACE;
        reinterpret_cast<IUnknown*>(probe)->Release();
        AddRef();
        *object = static_cast<IDirectInputDevice8A*>(this);
        return S_OK;
    }
    // This object is an ANSI tear-off. Native IUnknown is the controlling
    // identity. Encoding-specific/unknown interfaces must retain native ABI.
    LPVOID native = nullptr;
    const HRESULT result = m_inner->QueryInterface(riid, &native);
    if (FAILED(result) || !native)
        return FAILED(result) ? result : E_NOINTERFACE;
    *object = native;
    EnterPassthrough(1);
    return result;
}

bool RawMouseDevice::EnterPassthrough(unsigned reason) {
    if (m_passthrough)
        return true;
    mif::Record(mif::Event::FallbackReason,((m_identifier&0x00ffffffu)<<8)|(reason&0xffu));
    mif::SuspendDynamicSensitivity();
    // Never reconstruct native queues or merge the old raw epoch into them.
    ReleaseCursorClip();
    rawmouse::ReleaseSlot(m_slot);
    rawmouse::YieldRegistrationIfIdle();
    m_slot = rawmouse::kInvalidSlot;
    // A native alias or terminal capture failure can be the first observation
    // after Alt+Tab. Do not transfer a foreground acquisition already revoked.
    const bool lostFocus = RawFocusLost();
    if (lostFocus)
        m_acquired = false;
    HRESULT acquisition = DI_OK;
    if (m_acquired) {
        acquisition = m_inner->Acquire();
        if (FAILED(acquisition))
            m_acquired = false;
    }
    m_passthrough = true;
    mif::Record(mif::Event::NativeFallback, FAILED(acquisition) ? static_cast<unsigned>(acquisition) : 0u);
    // This read lost a previously acquired device. Do not hide that behind
    // a second native operation returning NOTACQUIRED; let the game retry.
    return !lostFocus && !FAILED(acquisition);
}

// Called with m_stateLock held. Native acquisition is authoritative after handover.
void RawMouseDevice::DropRawAcquisition() {
    ReleaseCursorClip();
    rawmouse::SetConsumerEnabled(m_slot, false);
    m_acquired = false;
}

HRESULT RawMouseDevice::AcquireNative() {
    const HRESULT result = m_inner->Acquire();
    if (!FAILED(result)) {
        m_acquired = true;
        mif::Record(mif::Event::ProxyAcquired, m_identifier);
    } else {
        mif::Record(mif::Event::ProxyAcquireFailed, static_cast<unsigned>(result));
    }
    return result;
}

HRESULT RawMouseDevice::ReadNativeState(DWORD size, LPVOID data) {
    const HRESULT result = m_inner->GetDeviceState(size, data);
    if (FAILED(result))
        mif::Record(mif::Event::NativeReadFailed, static_cast<unsigned>(result));
    return result;
}

bool RawMouseDevice::RecoverRawLoss() {
    // A verified overlay can temporarily own registration. Preserve the
    // acquisition so the next verified Raw generation can resume it.
    if (!rawmouse::CaptureStopped())
        return false;
    mif::SuspendDynamicSensitivity(); // Dependency loss is independent of fallback policy.
    if (!mif::ActiveSettings().safeFallback) {
        DropRawAcquisition();
        return false;
    }
    return EnterPassthrough(kCaptureFallback);
}

bool RawMouseDevice::RawFocusLost() const {
    if (m_passthrough || !m_acquired || !mif::ActiveSettings().fixAltTab)
        return false;
    const HWND root = m_window ? GetAncestor(m_window, GA_ROOT) : nullptr;
    return m_focusEpoch != rawmouse::FocusEpoch() ||
           (m_window && GetForegroundWindow() != (root ? root : m_window));
}

bool RawMouseDevice::ReconcileFocus() {
    if (!RawFocusLost())
        return false;
    DropRawAcquisition();
    return true;
}

ULONG STDMETHODCALLTYPE RawMouseDevice::AddRef() {
    return static_cast<ULONG>(InterlockedIncrement(&m_references));
}

ULONG STDMETHODCALLTYPE RawMouseDevice::Release() {
    LONG remaining = InterlockedDecrement(&m_references);
    if (remaining == 0) {
        delete this;
        return 0;
    }
    return static_cast<ULONG>(remaining);
}

HRESULT STDMETHODCALLTYPE RawMouseDevice::GetCapabilities(LPDIDEVCAPS caps) {
    return m_inner->GetCapabilities(caps);
}

HRESULT STDMETHODCALLTYPE RawMouseDevice::EnumObjects(LPDIENUMDEVICEOBJECTSCALLBACKA callback,
                                                      LPVOID ref, DWORD flags) {
    return m_inner->EnumObjects(callback, ref, flags);
}

HRESULT STDMETHODCALLTYPE RawMouseDevice::GetProperty(REFGUID guid, LPDIPROPHEADER header) {
    DeviceStateLock stateLock(m_stateLock);
    return m_inner->GetProperty(guid, header);
}

HRESULT STDMETHODCALLTYPE RawMouseDevice::SetProperty(REFGUID guid, LPCDIPROPHEADER header) {
    DeviceStateLock stateLock(m_stateLock);
    if (m_passthrough)
        return m_inner->SetProperty(guid, header);
    ReconcileFocus();
    if (m_acquired)
        return DIERR_ACQUIRED;
    if ((&guid == &DIPROP_BUFFERSIZE || &guid == &DIPROP_AXISMODE) &&
        (!header || header->dwSize != sizeof(DIPROPDWORD) ||
         header->dwHeaderSize != sizeof(DIPROPHEADER) || header->dwObj != 0 ||
         header->dwHow != DIPH_DEVICE))
        return DIERR_INVALIDPARAM;
    if (&guid == &DIPROP_BUFFERSIZE && reinterpret_cast<LPCDIPROPDWORD>(header)->dwData &&
        !mif::ActiveSettings().safeFallback)
        return DIERR_UNSUPPORTED;
    const HRESULT result = m_inner->SetProperty(guid, header);
    if (FAILED(result))
        return result;
    if (&guid == &DIPROP_BUFFERSIZE) {
        m_bufferSize = reinterpret_cast<LPCDIPROPDWORD>(header)->dwData;
        if (m_bufferSize)
            EnterPassthrough(2);
    } else if (&guid == &DIPROP_AXISMODE) {
        if (reinterpret_cast<LPCDIPROPDWORD>(header)->dwData == DIPROPAXISMODE_ABS)
            EnterPassthrough(3);
    } else {
        // Device-specific properties must affect the native input path that
        // implements them; don't accept a native setting then ignore its effect.
        EnterPassthrough();
    }
    return result;
}

HRESULT STDMETHODCALLTYPE RawMouseDevice::Acquire() {
    DeviceStateLock stateLock(m_stateLock);
    if (!m_passthrough && m_exclusive && !mif::ActiveSettings().fixCursorClip)
        EnterPassthrough();
    if (m_passthrough)
        return AcquireNative();
    ReconcileFocus();
    if (!m_dataFormatSet)
        return DIERR_INVALIDPARAM;
    if (m_window) {
        const HWND root = GetAncestor(m_window, GA_ROOT);
        if (GetForegroundWindow() != (root ? root : m_window)) {
            DropRawAcquisition();
            return DIERR_OTHERAPPHASPRIO;
        }
    }
    if (m_acquired && rawmouse::ConsumerActive(m_slot))
        return S_FALSE;
    const bool stopped = rawmouse::CaptureStopped();
    if (m_acquired && !stopped)
        return DIERR_INPUTLOST; // Temporarily paused Raw acquisition.
    if (stopped || !rawmouse::SetConsumerEnabled(m_slot, true, &m_focusEpoch)) {
        // Revoke Raw before entering passthrough. This explicit Acquire owns
        // the native call and returns its HRESULT once.
        DropRawAcquisition();
        if (!mif::ActiveSettings().safeFallback)
            return DIERR_INPUTLOST;
        EnterPassthrough(kCaptureFallback);
        return AcquireNative();
    }
    m_acquired = true;
    // Other native or not-yet-acquired devices cannot redirect this window.
    if (m_window)
        legacy::SetTargetWindow(m_window);
    ApplyCursorClip();
    mif::Record(mif::Event::ProxyAcquired,m_identifier);
    return DI_OK;
}

HRESULT STDMETHODCALLTYPE RawMouseDevice::Unacquire() {
    DeviceStateLock stateLock(m_stateLock);
    if (m_passthrough) {
        const HRESULT result = m_inner->Unacquire();
        if (!FAILED(result))
            m_acquired = false;
        return result;
    }

    ReconcileFocus();
    if (!m_acquired)
        return DI_NOEFFECT;
    DropRawAcquisition();
    mif::Record(mif::Event::ProxyUnacquired,m_identifier);
    return DI_OK;
}

HRESULT STDMETHODCALLTYPE RawMouseDevice::GetDeviceState(DWORD size, LPVOID data) {
    mif::InputTimingScope readTime(mif::LatencyMetric::DirectInputRead);
    DeviceStateLock stateLock(m_stateLock);
    if (!m_passthrough && rawmouse::CaptureStopped() && !RecoverRawLoss())
        return DIERR_INPUTLOST;
    if (m_passthrough)
        return ReadNativeState(size, data);
    if (ReconcileFocus())
        return DIERR_INPUTLOST;

    if (!data) {
        return E_POINTER;
    }
    if (!m_dataFormatSet || size != m_stateSize) {
        return DIERR_INVALIDPARAM;
    }
    if (!m_acquired) {
        return DIERR_NOTACQUIRED;
    }

    MouseSample sample;
    if (!rawmouse::Take(m_slot, &sample))
        return RecoverRawLoss() ? ReadNativeState(size, data) : DIERR_INPUTLOST;
    mif::UpdateSensitivity(); // Valid acquired Raw immediate reads only.
    mif::CaptureCameraTrace(m_identifier,sample);
    if(!m_readObserved){m_readObserved=true;mif::Record(mif::Event::ProxyReadFirst,m_identifier);}
    if(!m_movementObserved&&(sample.x||sample.y)){m_movementObserved=true;mif::Record(mif::Event::ProxyMovementFirst,m_identifier);}
    if(mif::InputStatisticsEnabled()){
        mif::Record(mif::Event::ProxyReads,m_identifier);
        if(sample.buttons!=m_lastButtons)mif::Record(mif::Event::ProxyButtons,((m_identifier&0x00ffffffu)<<8)|(sample.buttons&0xffu));
    }
    m_lastButtons=sample.buttons;

    DIMOUSESTATE2 state{};
    state.lX = sample.x;
    state.lY = sample.y;
    // Raw input already reports the wheel in WHEEL_DELTA multiples, which is
    // the unit DirectInput uses for lZ.
    state.lZ = sample.wheel;

    DWORD buttons = ButtonCountForStateSize(m_stateSize);
    for (DWORD index = 0; index < buttons; ++index) {
        state.rgbButtons[index] = (sample.buttons & (1UL << index)) ? 0x80 : 0x00;
    }
    std::memcpy(data, &state, size);

    return DI_OK;
}

HRESULT STDMETHODCALLTYPE RawMouseDevice::GetDeviceData(DWORD size, LPDIDEVICEOBJECTDATA data,
                                                        LPDWORD count, DWORD flags) {
    DeviceStateLock stateLock(m_stateLock);
    if (!m_passthrough && rawmouse::CaptureStopped() && !RecoverRawLoss())
        return DIERR_INPUTLOST;
    if (m_passthrough)
        return m_inner->GetDeviceData(size, data, count, flags);
    if (!count)
        return E_POINTER;
    if ((size != sizeof(DIDEVICEOBJECTDATA) && size != sizeof(DIDEVICEOBJECTDATA_DX3)) ||
        (flags & ~DIGDD_PEEK))
        return DIERR_INVALIDPARAM;
    if (ReconcileFocus())
        return DIERR_INPUTLOST;
    if (!m_acquired)
        return DIERR_NOTACQUIRED;
    if (!rawmouse::ConsumerActive(m_slot))
        return RecoverRawLoss() ? m_inner->GetDeviceData(size, data, count, flags)
                                : DIERR_INPUTLOST;
    return DIERR_NOTBUFFERED; // Positive buffer sizes always select the native device.
}

HRESULT STDMETHODCALLTYPE RawMouseDevice::SetDataFormat(LPCDIDATAFORMAT format) {
    DeviceStateLock stateLock(m_stateLock);
    if (m_passthrough)
        return m_inner->SetDataFormat(format);
    ReconcileFocus();
    if (m_acquired)
        return DIERR_ACQUIRED;
    bool supported = IsStandardMouseFormat(format);
    if (supported && format->dwDataSize == sizeof(DIMOUSESTATE2)) {
        DIDEVCAPS caps{};
        caps.dwSize = sizeof(caps);
        const HRESULT capsResult = m_inner->GetCapabilities(&caps);
        if (FAILED(capsResult))
            mif::Record(mif::Event::ProxyCapsFailed, static_cast<unsigned>(capsResult));
        else
            mif::Record(mif::Event::ProxyCaps, caps.dwButtons);
        if (FAILED(capsResult) || caps.dwButtons > kMouseButtonCount)
            supported = false;
    }
    if (!supported && !mif::ActiveSettings().safeFallback)
        return DIERR_UNSUPPORTED;
    const HRESULT result = m_inner->SetDataFormat(format);
    if (FAILED(result))
        return result;

    // Low 16 bits hold the native-accepted state size. Bit 16 marks Raw eligibility.
    const auto stateSize = format ? format->dwDataSize & 0xffffu : 0u;
    mif::Record(mif::Event::ProxyFormat, stateSize | (supported ? 0x10000u : 0u));

    if (supported) {
        m_stateSize = format->dwDataSize;
        m_dataFormatSet = true;
    } else {
        EnterPassthrough(4);
    }

    return result;
}

HRESULT STDMETHODCALLTYPE RawMouseDevice::SetEventNotification(HANDLE event) {
    DeviceStateLock stateLock(m_stateLock);
    if (m_passthrough)
        return m_inner->SetEventNotification(event);
    ReconcileFocus();
    if (m_acquired)
        return DIERR_ACQUIRED;
    const HRESULT result = m_inner->SetEventNotification(event);
    if (FAILED(result))
        return result;
    if (!rawmouse::SetNotificationEvent(m_slot, event)) {
        const DWORD error = GetLastError();
        const HRESULT restored = m_inner->SetEventNotification(m_notificationEvent);
        if (FAILED(restored)) {
            mif::Record(mif::Event::NotificationFailed, static_cast<unsigned>(restored));
            EnterPassthrough();
        }
        return error ? HRESULT_FROM_WIN32(error) : DIERR_GENERIC;
    }
    m_notificationEvent = event;
    return result;
}

HRESULT STDMETHODCALLTYPE RawMouseDevice::SetCooperativeLevel(HWND window, DWORD flags) {
    DeviceStateLock stateLock(m_stateLock);
    if (m_passthrough)
        return m_inner->SetCooperativeLevel(window, flags);
    ReconcileFocus();
    if (m_acquired)
        return DIERR_ACQUIRED;
    HRESULT result = m_inner->SetCooperativeLevel(window, flags);
    if (FAILED(result)) {
        return result;
    }

    m_window = window;
    m_exclusive = (flags & DISCL_EXCLUSIVE) != 0;
    if (flags & DISCL_BACKGROUND)
        EnterPassthrough(5);
    return result;
}

HRESULT STDMETHODCALLTYPE RawMouseDevice::GetObjectInfo(LPDIDEVICEOBJECTINSTANCEA instance,
                                                        DWORD object, DWORD how) {
    return m_inner->GetObjectInfo(instance, object, how);
}

HRESULT STDMETHODCALLTYPE RawMouseDevice::GetDeviceInfo(LPDIDEVICEINSTANCEA instance) {
    return m_inner->GetDeviceInfo(instance);
}

HRESULT STDMETHODCALLTYPE RawMouseDevice::RunControlPanel(HWND owner, DWORD flags) {
    return m_inner->RunControlPanel(owner, flags);
}

HRESULT STDMETHODCALLTYPE RawMouseDevice::Initialize(HINSTANCE instance, DWORD version,
                                                     REFGUID guid) {
    return m_inner->Initialize(instance, version, guid);
}

HRESULT STDMETHODCALLTYPE RawMouseDevice::CreateEffect(REFGUID guid, LPCDIEFFECT effect,
                                                       LPDIRECTINPUTEFFECT* created,
                                                       LPUNKNOWN outer) {
    return m_inner->CreateEffect(guid, effect, created, outer);
}

HRESULT STDMETHODCALLTYPE RawMouseDevice::EnumEffects(LPDIENUMEFFECTSCALLBACKA callback, LPVOID ref,
                                                      DWORD type) {
    return m_inner->EnumEffects(callback, ref, type);
}

HRESULT STDMETHODCALLTYPE RawMouseDevice::GetEffectInfo(LPDIEFFECTINFOA info, REFGUID guid) {
    return m_inner->GetEffectInfo(info, guid);
}

HRESULT STDMETHODCALLTYPE RawMouseDevice::GetForceFeedbackState(LPDWORD state) {
    return m_inner->GetForceFeedbackState(state);
}

HRESULT STDMETHODCALLTYPE RawMouseDevice::SendForceFeedbackCommand(DWORD command) {
    return m_inner->SendForceFeedbackCommand(command);
}

HRESULT STDMETHODCALLTYPE RawMouseDevice::EnumCreatedEffectObjects(
    LPDIENUMCREATEDEFFECTOBJECTSCALLBACK callback, LPVOID ref, DWORD flags) {
    return m_inner->EnumCreatedEffectObjects(callback, ref, flags);
}

HRESULT STDMETHODCALLTYPE RawMouseDevice::Escape(LPDIEFFESCAPE escape) {
    return m_inner->Escape(escape);
}

HRESULT STDMETHODCALLTYPE RawMouseDevice::Poll() {
    DeviceStateLock stateLock(m_stateLock);
    if (!m_passthrough && rawmouse::CaptureStopped() && !RecoverRawLoss())
        return DIERR_INPUTLOST;
    if (m_passthrough)
        return m_inner->Poll();
    if (ReconcileFocus())
        return DIERR_INPUTLOST;
    if (!m_acquired) {
        return DIERR_NOTACQUIRED;
    }
    if (!rawmouse::ConsumerActive(m_slot))
        return RecoverRawLoss() ? m_inner->Poll() : DIERR_INPUTLOST;
    // A mouse is not a polled device; the accumulator is always current.
    return DI_NOEFFECT;
}

HRESULT STDMETHODCALLTYPE RawMouseDevice::SendDeviceData(DWORD objectDataSize,
                                                         LPCDIDEVICEOBJECTDATA data, LPDWORD inOut,
                                                         DWORD flags) {
    return m_inner->SendDeviceData(objectDataSize, data, inOut, flags);
}

HRESULT STDMETHODCALLTYPE RawMouseDevice::EnumEffectsInFile(LPCSTR fileName,
                                                            LPDIENUMEFFECTSINFILECALLBACK callback,
                                                            LPVOID ref, DWORD flags) {
    return m_inner->EnumEffectsInFile(fileName, callback, ref, flags);
}

HRESULT STDMETHODCALLTYPE RawMouseDevice::WriteEffectToFile(LPCSTR fileName, DWORD entries,
                                                            LPDIFILEEFFECT fileEffect,
                                                            DWORD flags) {
    return m_inner->WriteEffectToFile(fileName, entries, fileEffect, flags);
}

HRESULT STDMETHODCALLTYPE RawMouseDevice::BuildActionMap(LPDIACTIONFORMATA format, LPCSTR userName,
                                                         DWORD flags) {
    return m_inner->BuildActionMap(format, userName, flags);
}

HRESULT STDMETHODCALLTYPE RawMouseDevice::SetActionMap(LPDIACTIONFORMATA format, LPCSTR userName,
                                                       DWORD flags) {
    DeviceStateLock stateLock(m_stateLock);
    if (m_passthrough)
        return m_inner->SetActionMap(format, userName, flags);
    ReconcileFocus();
    // Action mapping drives the device through DirectInput's own data path,
    // which the accumulator cannot serve.
    if (m_acquired)
        return DIERR_ACQUIRED;
    const HRESULT result = m_inner->SetActionMap(format, userName, flags);
    if (!FAILED(result))
        EnterPassthrough();
    return result;
}

HRESULT STDMETHODCALLTYPE RawMouseDevice::GetImageInfo(LPDIDEVICEIMAGEINFOHEADERA header) {
    return m_inner->GetImageInfo(header);
}

void RawMouseDevice::ApplyCursorClip() {
    mif::SetCursorRequest(m_slot, m_window, m_acquired && m_exclusive);
}
void RawMouseDevice::ReleaseCursorClip() { mif::ClearCursorRequest(m_slot); }
