#pragma once
#include <dinput.h>
struct TestDirectInput : IDirectInputDevice8A {
    HRESULT eventResult=DI_OK,formatResult=DI_OK,propertyResult=DI_OK,acquireResult=DI_OK,unacquireResult=DI_OK,dataResult=DI_OK;
    HRESULT stateResult=DI_OK,pollResult=DI_OK;
    unsigned pollCalls=0,stateCalls=0,dataCalls=0,acquireCalls=0,unacquireCalls=0,propertyCalls=0;
    DWORD nativeBuffer=0,buttonCount=5,lastDataFlags=0;
    unsigned eventCalls=0,releaseCalls=0;
    HANDLE selectedEvent=nullptr;
    HRESULT SetEventNotification(HANDLE event) override {++eventCalls;if(FAILED(eventResult))return eventResult;selectedEvent=event;return eventResult;}
    HRESULT SetDataFormat(LPCDIDATAFORMAT) override {return formatResult;}
    HRESULT Acquire() override {++acquireCalls;return acquireResult;}
    HRESULT Unacquire() override {++unacquireCalls;return unacquireResult;}
    ULONG Release() override {++releaseCalls;return 1;}
    HRESULT QueryInterface(REFIID iid, LPVOID* out) override { if(!out)return E_POINTER;*out=nullptr;if(iid.value==999)return E_NOINTERFACE;*out=this;AddRef();return DI_OK; }
    ULONG AddRef() override { return 0; }
    HRESULT GetCapabilities(LPDIDEVCAPS p) override { p->dwButtons=buttonCount;return 0; }
    HRESULT EnumObjects(LPDIENUMDEVICEOBJECTSCALLBACKA, LPVOID, DWORD) override { return 0; }
    HRESULT GetProperty(REFGUID, LPDIPROPHEADER) override { return 0; }
    HRESULT SetProperty(REFGUID guid, LPCDIPROPHEADER h) override {++propertyCalls;if(FAILED(propertyResult))return propertyResult;if(&guid==&DIPROP_BUFFERSIZE&&h)nativeBuffer=reinterpret_cast<LPCDIPROPDWORD>(h)->dwData;return DI_OK;}
    HRESULT GetDeviceState(DWORD, LPVOID) override {++stateCalls;return stateResult;}
    HRESULT GetDeviceData(DWORD, LPDIDEVICEOBJECTDATA, LPDWORD count, DWORD flags) override {++dataCalls;lastDataFlags=flags;if(count)*count=0;return dataResult;}
    HRESULT SetCooperativeLevel(HWND, DWORD) override { return 0; }
    HRESULT GetObjectInfo(LPDIDEVICEOBJECTINSTANCEA, DWORD, DWORD) override { return 0; }
    HRESULT GetDeviceInfo(LPDIDEVICEINSTANCEA) override { return 0; }
    HRESULT RunControlPanel(HWND, DWORD) override { return 0; }
    HRESULT Initialize(HINSTANCE, DWORD, REFGUID) override { return 0; }
    HRESULT CreateEffect(REFGUID, LPCDIEFFECT, LPDIRECTINPUTEFFECT*, LPUNKNOWN) override { return 0; }
    HRESULT EnumEffects(LPDIENUMEFFECTSCALLBACKA, LPVOID, DWORD) override { return 0; }
    HRESULT GetEffectInfo(LPDIEFFECTINFOA, REFGUID) override { return 0; }
    HRESULT GetForceFeedbackState(LPDWORD) override { return 0; }
    HRESULT SendForceFeedbackCommand(DWORD) override { return 0; }
    HRESULT EnumCreatedEffectObjects(LPDIENUMCREATEDEFFECTOBJECTSCALLBACK, LPVOID, DWORD) override { return 0; }
    HRESULT Escape(LPDIEFFESCAPE) override { return 0; }
    HRESULT Poll() override { ++pollCalls;return pollResult; }
    HRESULT SendDeviceData(DWORD, LPCDIDEVICEOBJECTDATA, LPDWORD, DWORD) override { return 0; }
    HRESULT EnumEffectsInFile(LPCSTR, LPDIENUMEFFECTSINFILECALLBACK, LPVOID, DWORD) override { return 0; }
    HRESULT WriteEffectToFile(LPCSTR, DWORD, LPDIFILEEFFECT, DWORD) override { return 0; }
    HRESULT BuildActionMap(LPDIACTIONFORMATA, LPCSTR, DWORD) override { return 0; }
    HRESULT SetActionMap(LPDIACTIONFORMATA, LPCSTR, DWORD) override { return 0; }
    HRESULT GetImageInfo(LPDIDEVICEIMAGEINFOHEADERA) override { return 0; }
};
