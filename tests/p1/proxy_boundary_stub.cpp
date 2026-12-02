#include "mouse_device.h"
RawMouseDevice::RawMouseDevice(IDirectInputDevice8A* inner,bool unicode):m_inner(inner){(void)unicode;}
HRESULT RawMouseDevice::QueryInterface(REFIID, LPVOID*) { return 0; }
ULONG RawMouseDevice::AddRef() { return 0; }
ULONG RawMouseDevice::Release() { return 0; }
HRESULT RawMouseDevice::GetCapabilities(LPDIDEVCAPS) { return 0; }
HRESULT RawMouseDevice::EnumObjects(LPDIENUMDEVICEOBJECTSCALLBACKA, LPVOID, DWORD) { return 0; }
HRESULT RawMouseDevice::GetProperty(REFGUID, LPDIPROPHEADER) { return 0; }
HRESULT RawMouseDevice::SetProperty(REFGUID, LPCDIPROPHEADER) { return 0; }
HRESULT RawMouseDevice::Acquire() { return 0; }
HRESULT RawMouseDevice::Unacquire() { return 0; }
HRESULT RawMouseDevice::GetDeviceState(DWORD, LPVOID) { return 0; }
HRESULT RawMouseDevice::GetDeviceData(DWORD, LPDIDEVICEOBJECTDATA, LPDWORD, DWORD) { return 0; }
HRESULT RawMouseDevice::SetDataFormat(LPCDIDATAFORMAT) { return 0; }
HRESULT RawMouseDevice::SetEventNotification(HANDLE) { return 0; }
HRESULT RawMouseDevice::SetCooperativeLevel(HWND, DWORD) { return 0; }
HRESULT RawMouseDevice::GetObjectInfo(LPDIDEVICEOBJECTINSTANCEA, DWORD, DWORD) { return 0; }
HRESULT RawMouseDevice::GetDeviceInfo(LPDIDEVICEINSTANCEA) { return 0; }
HRESULT RawMouseDevice::RunControlPanel(HWND, DWORD) { return 0; }
HRESULT RawMouseDevice::Initialize(HINSTANCE, DWORD, REFGUID) { return 0; }
HRESULT RawMouseDevice::CreateEffect(REFGUID, LPCDIEFFECT, LPDIRECTINPUTEFFECT*, LPUNKNOWN) { return 0; }
HRESULT RawMouseDevice::EnumEffects(LPDIENUMEFFECTSCALLBACKA, LPVOID, DWORD) { return 0; }
HRESULT RawMouseDevice::GetEffectInfo(LPDIEFFECTINFOA, REFGUID) { return 0; }
HRESULT RawMouseDevice::GetForceFeedbackState(LPDWORD) { return 0; }
HRESULT RawMouseDevice::SendForceFeedbackCommand(DWORD) { return 0; }
HRESULT RawMouseDevice::EnumCreatedEffectObjects(LPDIENUMCREATEDEFFECTOBJECTSCALLBACK, LPVOID, DWORD) { return 0; }
HRESULT RawMouseDevice::Escape(LPDIEFFESCAPE) { return 0; }
HRESULT RawMouseDevice::Poll() { return 0; }
HRESULT RawMouseDevice::SendDeviceData(DWORD, LPCDIDEVICEOBJECTDATA, LPDWORD, DWORD) { return 0; }
HRESULT RawMouseDevice::EnumEffectsInFile(LPCSTR, LPDIENUMEFFECTSINFILECALLBACK, LPVOID, DWORD) { return 0; }
HRESULT RawMouseDevice::WriteEffectToFile(LPCSTR, DWORD, LPDIFILEEFFECT, DWORD) { return 0; }
HRESULT RawMouseDevice::BuildActionMap(LPDIACTIONFORMATA, LPCSTR, DWORD) { return 0; }
HRESULT RawMouseDevice::SetActionMap(LPDIACTIONFORMATA, LPCSTR, DWORD) { return 0; }
HRESULT RawMouseDevice::GetImageInfo(LPDIDEVICEIMAGEINFOHEADERA) { return 0; }
