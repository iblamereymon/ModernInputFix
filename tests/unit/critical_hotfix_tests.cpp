// Production capture/proxy code; Win32/COM boundaries are explicit doubles.
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "directinput_device_stub.h"
#include "mouse_format_fixture.h"
#include "raw_capture_fixture.h"
#include "../../src/raw_input.cpp"
#include "../../src/mouse_device.cpp"
#include "../../src/legacy_messages.cpp"
namespace inputclock {
LONGLONG MicrosBetween(LONGLONG start,LONGLONG end) noexcept {
    return start && end && end >= start ? end - start : -1;
}
void Initialize(){} LONGLONG MicrosSince(LONGLONG,LONGLONG* now){*now=1;return 3000;}}
static void Check(bool ok,const char* message){if(!ok){std::fprintf(stderr,"FAIL: %s\n",message);std::exit(1);}}
static RAWMOUSE Report(LONG x,LONG y,USHORT buttons=0){RAWMOUSE r{};r.lLastX=x;r.lLastY=y;r.usButtonFlags=buttons;return r;}
static void Prepare(RawMouseDevice* d){MouseFormatFixture f;Check(d->SetDataFormat(&f.format)==DI_OK,"format");Check(d->SetCooperativeLevel(reinterpret_cast<HWND>(1),DISCL_FOREGROUND)==DI_OK,"cooperative");Check(d->Acquire()==DI_OK,"acquire");}
struct NativeProbe : TestDirectInput {
    bool requireYield=false;
    HRESULT Acquire() override {
        ++acquireCalls;
        if(requireYield && fake::rawOwner==rawmouse::g_window)return DIERR_INPUTLOST;
        return acquireResult;
    }
};
static void DummyExport(){}
static FARPROC OverlayApi(const char* name){return (!std::strcmp(name,"ReShadeRegisterAddon")||!std::strcmp(name,"ReShadeUnregisterAddon"))?&DummyExport:nullptr;}
int main(int argc,char** argv){
    if(argc!=2)return 2;
    const char* mode=argv[1];
    legacy::SetTargetWindow(reinterpret_cast<HWND>(1));
    mif_test::EnsureRawCapture();
    if(std::strcmp(mode,"overlay_once")==0 || std::strcmp(mode,"nvidia_owner")==0){
        const int slot=mif_test::AcquireConsumer();const HWND window=rawmouse::g_window;
        rawmouse::EnsureRegistration(window);const unsigned before=fake::rawRegisterCalls;
        fake::ntdllAvailable=true;
        if(std::strcmp(mode,"overlay_once")==0)boundary::resolver=OverlayApi;
        else {boundary::driverOverlay=true;fake::rawOwner=reinterpret_cast<HWND>(90);}
        for(int i=0;i<20;++i)rawmouse::EnsureRegistration(window);
        Check(fake::rawRegisterCalls==before+(std::strcmp(mode,"overlay_once")==0?1u:0u),"one observer resync or unchanged NVIDIA owner, no periodic fight");
        Check(!rawmouse::CaptureStopped(),"known overlay alone does not fault capture");
        rawmouse::ReleaseSlot(slot);
    }else if(std::strncmp(mode,"sensitivity_",12)==0){
        mif::Settings settings;settings.sensitivity=true;mif::PublishSettings(settings);mif::ConfigureSensitivity(settings);
        NativeProbe inner;auto* d=new RawMouseDevice(&inner,false);DIMOUSESTATE state{};
        if(std::strcmp(mode,"sensitivity_unacquired")==0){MouseFormatFixture f;d->SetDataFormat(&f.format);Check(d->GetDeviceState(sizeof(state),&state)==DIERR_NOTACQUIRED,"unacquired");}
        else {Prepare(d);
            if(std::strcmp(mode,"sensitivity_null")==0)Check(d->GetDeviceState(sizeof(state),nullptr)==E_POINTER,"null");
            else if(std::strcmp(mode,"sensitivity_focus")==0){rawmouse::FlushFocusEpoch(true);Check(d->GetDeviceState(sizeof(state),&state)==DIERR_INPUTLOST,"focus");}
            else if(std::strcmp(mode,"sensitivity_buffered")==0){DWORD count=0;Check(d->GetDeviceData(sizeof(DIDEVICEOBJECTDATA),nullptr,&count,0)==DIERR_NOTBUFFERED,"buffered");}
            else if(std::strcmp(mode,"sensitivity_valid")==0)Check(d->GetDeviceState(sizeof(state),&state)==DI_OK,"valid");
            else return 2;
        }
        Check(mif::CurrentSensitivityState()==(std::strcmp(mode,"sensitivity_valid")==0?mif::SensitivityState::Unavailable:mif::SensitivityState::Pending),"only valid Raw immediate reads may activate sensitivity (host has no patch memory)");d->Release();
    }else if(std::strcmp(mode,"duplicate_arrival")==0 || std::strcmp(mode,"absolute_arrival")==0){
        const int slot=mif_test::AcquireConsumer();const HANDLE physical=reinterpret_cast<HANDLE>(33);
        auto r=Report(9,-7,RI_MOUSE_RIGHT_BUTTON_DOWN);
        if(std::strcmp(mode,"absolute_arrival")==0){r.usFlags=MOUSE_MOVE_ABSOLUTE;r.lLastX=1000;r.lLastY=1000;}
        rawmouse::AccumulateMouse(r,physical);
        rawmouse::RawInputWndProc(rawmouse::g_window,WM_INPUT_DEVICE_CHANGE,GIDC_ARRIVAL,reinterpret_cast<LPARAM>(physical));
        rawmouse::RawInputWndProc(rawmouse::g_window,WM_INPUT_DEVICE_CHANGE,GIDC_ARRIVAL,reinterpret_cast<LPARAM>(physical));
        if(r.usFlags){r.lLastX=2000;r.lLastY=2000;r.usButtonFlags=0;rawmouse::AccumulateMouse(r,physical);}
        MouseSample sample{};rawmouse::Take(slot,&sample);
        Check((sample.buttons&2)!=0,"duplicate arrivals preserve physical right-button and latch");
        Check(r.usFlags ? sample.x>0 : sample.x==9&&sample.y==-7,"arrivals preserve XY and absolute baseline");
        rawmouse::RawInputWndProc(rawmouse::g_window,WM_INPUT_DEVICE_CHANGE,GIDC_REMOVAL,reinterpret_cast<LPARAM>(physical));
        rawmouse::Take(slot,&sample);Check(sample.buttons==0,"actual removal clears only removed source");rawmouse::ReleaseSlot(slot);
    }else if(std::strcmp(mode,"registration_idempotent")==0 || std::strcmp(mode,"foreign_owner")==0){
        const int slot=mif_test::AcquireConsumer();const HWND window=rawmouse::g_window;
        rawmouse::EnsureRegistration(window);const auto calls=fake::rawRegisterCalls;
        if(std::strcmp(mode,"foreign_owner")==0){fake::rawOwner=reinterpret_cast<HWND>(90);fake::rawFlags=RIDEV_INPUTSINK;}
        for(int i=0;i<20;++i)rawmouse::EnsureRegistration(window);
        Check(fake::rawRegisterCalls==calls,"no periodic re-registration or stealing foreign ownership");
        rawmouse::ReleaseSlot(slot);
    }else if(std::strcmp(mode,"native_yield")==0 || std::strcmp(mode,"native_failure")==0){
        NativeProbe inner;auto* d=new RawMouseDevice(&inner,false);Prepare(d);
        Check(fake::rawOwner==rawmouse::g_window,"own registration");
        inner.requireYield=true;
        if(std::strcmp(mode,"native_failure")==0)inner.acquireResult=DIERR_OTHERAPPHASPRIO;
        void* identity=nullptr;Check(d->QueryInterface(IID_IUnknown,&identity)==DI_OK,"identity contract");
        Check(inner.acquireCalls==1 && fake::rawOwner!=rawmouse::g_window,"idle Raw registration yields before native Acquire");
        if(std::strcmp(mode,"native_failure")==0)Check(d->Acquire()==DIERR_OTHERAPPHASPRIO,"native acquisition error must propagate");
        else Check(d->Acquire()==DI_OK,"native input can reacquire");
        d->Release();
    }else if(std::strcmp(mode,"secondary_yield")==0){
        NativeProbe a,b;auto* first=new RawMouseDevice(&a,false);auto* second=new RawMouseDevice(&b,false);Prepare(first);Prepare(second);
        Check(fake::rawOwner==rawmouse::g_window,"own registration");
        void* identity=nullptr;Check(second->QueryInterface(IID_IUnknown,&identity)==DI_OK,"secondary native alias");
        Check(fake::rawOwner==rawmouse::g_window,"secondary handover cannot unregister active primary");
        rawmouse::AccumulateMouse(Report(4,-5,RI_MOUSE_RIGHT_BUTTON_DOWN));DIMOUSESTATE state{};
        Check(first->GetDeviceState(sizeof(state),&state)==DI_OK && state.lX==4 && state.lY==-5 && state.rgbButtons[1]==0x80,"primary movement/right button survive secondary handover");
        second->Release();first->Release();
    }else return 2;
    std::printf("PASS: critical hotfix %s\n",mode);
}
