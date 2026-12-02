#pragma once
// Test-only declarations; not a COM/DirectInput ABI emulator.
#include <windows.h>
#define STDMETHODCALLTYPE
#define STDMETHOD(name) virtual HRESULT name
#define STDMETHOD_(type,name) virtual type name
using HRESULT=LONG;
struct GUID {unsigned value;};using REFGUID=const GUID&;using REFIID=const GUID&;
inline bool operator==(const GUID&a,const GUID&b){return a.value==b.value;}
inline bool IsEqualGUID(REFGUID a,REFGUID b){return a==b;}inline bool IsEqualIID(REFIID a,REFIID b){return a==b;}
inline const GUID GUID_SysMouse{1},IID_IDirectInput8A{2},IID_IDirectInput8W{3};
struct IUnknown {virtual HRESULT QueryInterface(REFIID,LPVOID*)=0;virtual ULONG AddRef()=0;virtual ULONG Release()=0;};using LPUNKNOWN=IUnknown*;struct IDirectInput8A {};struct IDirectInput8W {};
struct DIOBJECTDATAFORMAT {const GUID* pguid=nullptr;DWORD dwOfs=0,dwType=0,dwFlags=0;};
struct DIDATAFORMAT {DWORD dwSize=0,dwObjSize=0,dwFlags=0,dwDataSize=0,dwNumObjs=0;DIOBJECTDATAFORMAT* rgodf=nullptr;};
using LPCDIDATAFORMAT=const DIDATAFORMAT*;
struct DIMOUSESTATE {LONG lX=0,lY=0,lZ=0;BYTE rgbButtons[4]{};};
struct DIMOUSESTATE2 {LONG lX=0,lY=0,lZ=0;BYTE rgbButtons[8]{};};
struct DIPROPHEADER {DWORD dwSize=0,dwHeaderSize=0,dwObj=0,dwHow=0;};
struct DIPROPDWORD {DIPROPHEADER diph;DWORD dwData=0;};
using LPDIPROPDWORD=DIPROPDWORD*;using LPCDIPROPDWORD=const DIPROPDWORD*;
struct DIDEVICEOBJECTDATA_DX3 {DWORD dwOfs=0,dwData=0,dwTimeStamp=0,dwSequence=0;};
inline const GUID IID_IUnknown{10},IID_IDirectInputDeviceA{11},IID_IDirectInputDevice2A{12},IID_IDirectInputDevice7A{13},IID_IDirectInputDevice8A{14},IID_IDirectInputDeviceW{15},IID_IDirectInputDevice2W{16},IID_IDirectInputDevice7W{17},IID_IDirectInputDevice8W{18};
inline const GUID DIPROP_BUFFERSIZE{20},DIPROP_AXISMODE{21};
inline const GUID GUID_XAxis{31},GUID_YAxis{32},GUID_ZAxis{33},GUID_Button{34};
constexpr DWORD DISCL_BACKGROUND=8;
constexpr HRESULT DIERR_INPUTLOST=static_cast<HRESULT>(0x8007001eu),DIERR_UNSUPPORTED=static_cast<HRESULT>(0x80004001u);
constexpr DWORD DIDF_RELAXIS=2,DIDFT_RELAXIS=1,DIDFT_AXIS=3,DIDFT_BUTTON=12,DIDFT_ANYINSTANCE=0x00ffff00u,DIDFT_OPTIONAL=0x80000000u,DIPH_DEVICE=0,DIDOI_ASPECTPOSITION=0x100;
constexpr DWORD DIDF_ABSAXIS=1,DIPROPAXISMODE_ABS=0,DISCL_EXCLUSIVE=1,DIGDD_PEEK=1;
constexpr DWORD DIMOFS_X=0,DIMOFS_Y=4,DIMOFS_Z=8,DIMOFS_BUTTON0=12;
constexpr HRESULT DI_OK=0,DI_NOEFFECT=1,S_FALSE=1,E_POINTER=static_cast<HRESULT>(0x80004003u),E_NOINTERFACE=static_cast<HRESULT>(0x80004002u),DIERR_INVALIDPARAM=static_cast<HRESULT>(0x80070057u),DIERR_NOTACQUIRED=static_cast<HRESULT>(0x8007000cu),DIERR_NOTBUFFERED=static_cast<HRESULT>(0x80070015u),DIERR_ACQUIRED=static_cast<HRESULT>(0x800700aau),DIERR_GENERIC=static_cast<HRESULT>(0x80004005u);
inline HRESULT HRESULT_FROM_WIN32(DWORD error){return error?static_cast<HRESULT>(0x80070000u|(error&0xffffu)):0;}

struct DIDEVICEOBJECTDATA;using LPCDIDEVICEOBJECTDATA=const DIDEVICEOBJECTDATA*;
using LPCDIEFFECT=void*;
using LPCDIPROPHEADER=const DIPROPHEADER*;
using LPDIACTIONFORMATA=void*;
struct DIDEVCAPS {DWORD dwSize=0,dwFlags=0,dwDevType=0,dwAxes=0,dwButtons=0,dwPOVs=0,dwFFSamplePeriod=0,dwFFMinTimeResolution=0,dwFirmwareRevision=0,dwHardwareRevision=0,dwFFDriverVersion=0;};
using LPDIDEVCAPS=DIDEVCAPS*;
using LPDIDEVICEIMAGEINFOHEADERA=void*;
using LPDIDEVICEINSTANCEA=void*;
using LPDIDEVICEOBJECTDATA=DIDEVICEOBJECTDATA*;
using LPDIDEVICEOBJECTINSTANCEA=void*;
using LPDIEFFECTINFOA=void*;
using LPDIEFFESCAPE=void*;
using LPDIENUMCREATEDEFFECTOBJECTSCALLBACK=void*;
using LPDIENUMDEVICEOBJECTSCALLBACKA=void*;
using LPDIENUMEFFECTSCALLBACKA=void*;
using LPDIENUMEFFECTSINFILECALLBACK=void*;
using LPDIFILEEFFECT=void*;
using LPDIPROPHEADER=DIPROPHEADER*;
using LPDIRECTINPUTEFFECT=void*;
using LPDWORD=DWORD*;
struct DIDEVICEOBJECTDATA {DWORD dwOfs=0,dwData=0,dwTimeStamp=0,dwSequence=0;std::uintptr_t uAppData=0;};
struct IDirectInputDevice8A : IUnknown {
    
    virtual HRESULT QueryInterface(REFIID riid, LPVOID* object) = 0;
    virtual ULONG AddRef() = 0;
    virtual ULONG Release() = 0;

    
    virtual HRESULT GetCapabilities(LPDIDEVCAPS caps) = 0;
    virtual HRESULT EnumObjects(LPDIENUMDEVICEOBJECTSCALLBACKA callback, LPVOID ref,
                           DWORD flags) = 0;
    virtual HRESULT GetProperty(REFGUID guid, LPDIPROPHEADER header) = 0;
    virtual HRESULT SetProperty(REFGUID guid, LPCDIPROPHEADER header) = 0;
    virtual HRESULT Acquire() = 0;
    virtual HRESULT Unacquire() = 0;
    virtual HRESULT GetDeviceState(DWORD size, LPVOID data) = 0;
    virtual HRESULT GetDeviceData(DWORD objectDataSize, LPDIDEVICEOBJECTDATA data,
                             LPDWORD inOut, DWORD flags) = 0;
    virtual HRESULT SetDataFormat(LPCDIDATAFORMAT format) = 0;
    virtual HRESULT SetEventNotification(HANDLE event) = 0;
    virtual HRESULT SetCooperativeLevel(HWND window, DWORD flags) = 0;
    virtual HRESULT GetObjectInfo(LPDIDEVICEOBJECTINSTANCEA instance, DWORD object,
                             DWORD how) = 0;
    virtual HRESULT GetDeviceInfo(LPDIDEVICEINSTANCEA instance) = 0;
    virtual HRESULT RunControlPanel(HWND owner, DWORD flags) = 0;
    virtual HRESULT Initialize(HINSTANCE instance, DWORD version,
                          REFGUID guid) = 0;
    virtual HRESULT CreateEffect(REFGUID guid, LPCDIEFFECT effect,
                            LPDIRECTINPUTEFFECT* created,
                            LPUNKNOWN outer) = 0;
    virtual HRESULT EnumEffects(LPDIENUMEFFECTSCALLBACKA callback, LPVOID ref,
                           DWORD type) = 0;
    virtual HRESULT GetEffectInfo(LPDIEFFECTINFOA info, REFGUID guid) = 0;
    virtual HRESULT GetForceFeedbackState(LPDWORD state) = 0;
    virtual HRESULT SendForceFeedbackCommand(DWORD command) = 0;
    virtual HRESULT EnumCreatedEffectObjects(
        LPDIENUMCREATEDEFFECTOBJECTSCALLBACK callback, LPVOID ref,
        DWORD flags) = 0;
    virtual HRESULT Escape(LPDIEFFESCAPE escape) = 0;
    virtual HRESULT Poll() = 0;
    virtual HRESULT SendDeviceData(DWORD objectDataSize,
                              LPCDIDEVICEOBJECTDATA data, LPDWORD inOut,
                              DWORD flags) = 0;
    virtual HRESULT EnumEffectsInFile(LPCSTR fileName,
                                 LPDIENUMEFFECTSINFILECALLBACK callback,
                                 LPVOID ref, DWORD flags) = 0;
    virtual HRESULT WriteEffectToFile(LPCSTR fileName, DWORD entries,
                                 LPDIFILEEFFECT fileEffect,
                                 DWORD flags) = 0;
    virtual HRESULT BuildActionMap(LPDIACTIONFORMATA format, LPCSTR userName,
                              DWORD flags) = 0;
    virtual HRESULT SetActionMap(LPDIACTIONFORMATA format, LPCSTR userName,
                            DWORD flags) = 0;
    virtual HRESULT GetImageInfo(LPDIDEVICEIMAGEINFOHEADERA header) = 0;


};
struct IDirectInputDevice8W:IDirectInputDevice8A {};
using LPDIRECTINPUTDEVICE8A=IDirectInputDevice8A*;using LPDIRECTINPUTDEVICE8W=IDirectInputDevice8W*;
constexpr HRESULT DIERR_NOTINITIALIZED=static_cast<HRESULT>(0x80070015u),S_OK=0;
inline bool FAILED(HRESULT h){return h<0;}

constexpr DWORD DISCL_FOREGROUND=4;
constexpr HRESULT DI_BUFFEROVERFLOW=1,DIERR_OTHERAPPHASPRIO=static_cast<HRESULT>(0x80070005u);
