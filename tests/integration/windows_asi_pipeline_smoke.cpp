// Load the exact packaged ASI and use the real hooked DirectInput factory.
// Private camera snippets are fixtures, not execution inside GTA.
#define WIN32_LEAN_AND_MEAN
#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <dinput.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "windows_camera_fixture.h"
#include "native_pipeline_policy.h"

namespace {
void Pump() {
    MSG message{};
    while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }
}
std::string ReadLog(const wchar_t *path) {
    HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE |
        FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return {};
    std::string data(1024 * 1024, '\0');
    DWORD read = 0;
    const BOOL ok = ReadFile(file, data.data(), static_cast<DWORD>(data.size()), &read, nullptr);
    CloseHandle(file);
    if (!ok) return {};
    data.resize(read);
    return data;
}
bool WaitForLog(const wchar_t *path, const char *marker, DWORD timeout) {
    const ULONGLONG end = GetTickCount64() + timeout;
    do {
        if (ReadLog(path).find(marker) != std::string::npos) return true;
        Pump();
        Sleep(20); // Test host wait, never a production input-path delay.
    } while (GetTickCount64() < end);
    return false;
}
bool MouseTuple(HWND& target,DWORD& flags) {
    target=nullptr;flags=0;
    UINT count = 0;
    if (GetRegisteredRawInputDevices(nullptr, &count, sizeof(RAWINPUTDEVICE)) == UINT(-1) ||
        count > 65536) return false;
    if(!count)return true;
    std::vector<RAWINPUTDEVICE> entries(count);
    const UINT size = GetRegisteredRawInputDevices(entries.data(), &count, sizeof(RAWINPUTDEVICE));
    if (size == UINT(-1)) return false;
    for (UINT i = 0; i < size; ++i) {
        if (entries[i].usUsagePage != 1 || entries[i].usUsage != 2) continue;
        target=entries[i].hwndTarget;flags=entries[i].dwFlags;
        return true;
    }
    return true;
}
bool RegistryOwned() {
    HWND target=nullptr;DWORD flags=0;
    if(!MouseTuple(target,flags))return false;
    wchar_t name[128]{};
    GetClassNameW(target,name,128);
    std::printf("INFO: acquired registry flags=%lu class=%ls\n",flags,name);
    return target&&std::wcscmp(name,L"HighPollingRateFixRawInput")==0;
}
}

int main(int argc, char **argv) {
    static_assert(sizeof(void *) == 4, "Native x86 only");
    if (argc == 2) return cameraFixture::BootstrapChild(argv[1]);
    if (argc != 4 || std::strcmp(argv[1], "--fixture-child")) return 1;
    const bool extended = std::strstr(argv[2], "extended") != nullptr;
    const bool foreign=std::strcmp(argv[2],"foreign-owner")==0;
    const bool noFallback=std::strcmp(argv[2],"capture-stop-no-fallback")==0;
    const bool stop=std::strcmp(argv[2],"capture-stop")==0||noFallback;
    const bool unsupported=std::strcmp(argv[2],"native-format")==0;
    const bool buffered=std::strstr(argv[2],"buffered")!=nullptr;
    // Mapping lifetime matches the process-pinned plugin; do not free cells
    // while retained callbacks/patches can still address them at process exit.
    auto *lab = new cameraFixture::Lab(std::strtoull(argv[3], nullptr, 16));
    if (!lab->Valid() || cameraFixture::failures) return 1;
    std::array<std::uint32_t, 5> original{};
    for (unsigned i = 0; i < 5; ++i)
        original[i] = lab->Word(mif::cameraRoutines[i].verticalOperand);
    wchar_t asi[32768]{}, log[32768]{};
    if (!GetEnvironmentVariableW(L"MIF_TEST_ASI", asi, 32768) ||
        !GetEnvironmentVariableW(L"MIF_TEST_LOG", log, 32768)) return 1;
    HWND window = CreateWindowExW(0, L"STATIC", L"ModernInputFix native ASI pipeline",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 480, 240, nullptr, nullptr,
        GetModuleHandleW(nullptr), nullptr);
    if (!window) return 1;
    SetForegroundWindow(window);
    Pump();
    if (!LoadLibraryW(asi)) {
        std::printf("FAIL: LoadLibrary ASI error=%lu\n", GetLastError()); return 1;
    }
    if (!WaitForLog(log, "pipeline.export_hook_installed", 10000)) {
        std::puts("FAIL: ASI bootstrap did not publish installed export hook"); return 1;
    }
    IDirectInput8A *input = nullptr;
    IDirectInputDevice8A *mouse = nullptr;
    HRESULT hr = DirectInput8Create(GetModuleHandleW(nullptr), DIRECTINPUT_VERSION,
        IID_IDirectInput8A, reinterpret_cast<void **>(&input), nullptr);
    if (FAILED(hr)) { std::printf("FAIL: factory HRESULT=%ld\n", hr); return 1; }
    hr = input->CreateDevice(GUID_SysMouse, &mouse, nullptr);
    if (FAILED(hr)) { input->Release(); return 1; }
    DIDATAFORMAT custom=c_dfDIMouse;
    std::vector<DIOBJECTDATAFORMAT> objects(custom.rgodf,custom.rgodf+custom.dwNumObjs);
    if(unsupported){std::swap(objects[3],objects[4]);custom.rgodf=objects.data();}
    hr = mouse->SetDataFormat(unsupported ? &custom : extended ? &c_dfDIMouse2 : &c_dfDIMouse);
    std::printf("INFO: format HRESULT=%ld bytes=%lu\n", hr,
                static_cast<unsigned long>(extended ? sizeof(DIMOUSESTATE2) : sizeof(DIMOUSESTATE)));
    if (FAILED(hr)) return 1;
    hr = mouse->SetCooperativeLevel(window, DISCL_FOREGROUND | DISCL_NONEXCLUSIVE);
    if (FAILED(hr)) return 1;
    HWND foreignTarget=nullptr;DWORD foreignFlags=0;
    if(foreign){
        RAWINPUTDEVICE lease{1,2,RIDEV_INPUTSINK|RIDEV_DEVNOTIFY,window};
        if(!RegisterRawInputDevices(&lease,1,sizeof(lease)))return 1;
        if(!MouseTuple(foreignTarget,foreignFlags)||foreignTarget!=window)return 1;
    }
    hr = mouse->Acquire();
    std::printf("INFO: hooked Acquire HRESULT=%ld\n", hr);
    if(foreign){
        HWND target=nullptr;DWORD flags=0;
        const bool preserved=MouseTuple(target,flags)&&target==foreignTarget&&flags==foreignFlags;
        bool untouched=true;
        for(unsigned i=0;i<5;++i)untouched=untouched&&lab->Word(mif::cameraRoutines[i].verticalOperand)==original[i];
        std::printf("PIPELINE foreign_hresult=%ld preserved=%u camera_untouched=%u\n",hr,preserved?1u:0u,untouched?1u:0u);
        mouse->Release();input->Release();
        const RAWINPUTDEVICE remove{1,2,RIDEV_REMOVE,nullptr};
        if(preserved)RegisterRawInputDevices(&remove,1,sizeof(remove));
        DestroyWindow(window);
        return hr==DIERR_INPUTLOST&&preserved&&untouched&&!cameraFixture::failures?0:1;
    }
    if (FAILED(hr)) return 1;
    if(unsupported){
        DIMOUSESTATE state{};
        const HRESULT read=mouse->GetDeviceState(sizeof(state),&state);
        const bool native=!RegistryOwned();
        const HRESULT released=mouse->Unacquire();
        HWND target=nullptr;DWORD flags=0;
        const bool yielded=MouseTuple(target,flags)&&!target;
        mouse->Release();input->Release();DestroyWindow(window);
        std::printf("PIPELINE native_format read=%ld unacquire=%ld native_registry=%u yielded=%u\n",
                    read,released,native?1u:0u,yielded?1u:0u);
        return SUCCEEDED(read)&&SUCCEEDED(released)&&native&&yielded&&!cameraFixture::failures?0:1;
    }
    bool moved = false;
    unsigned inserted=0;
    for (unsigned attempt = 0; attempt < 100; ++attempt) {
        std::array<INPUT,64> events{};
        const UINT count=buffered?static_cast<UINT>(events.size()):1u;
        for(UINT i=0;i<count;++i){
            events[i].type=INPUT_MOUSE;
            events[i].mi.dx=3;events[i].mi.dy=-2;
            events[i].mi.dwFlags=MOUSEEVENTF_MOVE|(buffered?MOUSEEVENTF_MOVE_NOCOALESCE:0u);
        }
        inserted+=SendInput(count,events.data(),sizeof(INPUT)); // Synthetic Windows input; not physical polling.
        Pump(); Sleep(10);
        DIMOUSESTATE2 state{};
        hr = mouse->GetDeviceState(extended ? sizeof(state) : sizeof(DIMOUSESTATE), &state);
        if (FAILED(hr)) { std::printf("FAIL: read HRESULT=%ld\n", hr); return 1; }
        moved = moved || state.lX != 0 || state.lY != 0;
        if (moved && (!buffered || ReadLog(log).find("event=raw.buffered_reports")!=std::string::npos)) break;
    }
    const bool rawRead = WaitForLog(log, "consumer.first_raw_read", 5000);
    const bool ownRegistry = RegistryOwned();
    unsigned patched = 0;
    for (unsigned i = 0; i < 5; ++i)
        if (lab->Word(mif::cameraRoutines[i].verticalOperand) != original[i]) ++patched;
    const bool received = WaitForLog(log, "raw.first_report_received", 3000);
    const bool delivered = WaitForLog(log, "consumer.first_movement_returned", 3000);
    const bool batch= !buffered || WaitForLog(log,"event=raw.buffered_reports",5000);
    bool recovered=true;
    if(stop){
        HWND capture=nullptr;DWORD flags=0;
        recovered=MouseTuple(capture,flags)&&capture;
        const DWORD thread=capture?GetWindowThreadProcessId(capture,nullptr):0;
        recovered=recovered&&thread&&PostThreadMessageW(thread,WM_QUIT,0,0);
        const auto until=GetTickCount64()+5000;
        bool originals=false,native=false;
        do{
            Pump();Sleep(20);
            DIMOUSESTATE state{};
            if(!noFallback)hr=mouse->GetDeviceState(sizeof(state),&state);
            native=!RegistryOwned();originals=true;
            for(unsigned i=0;i<5;++i)originals=originals&&lab->Word(mif::cameraRoutines[i].verticalOperand)==original[i];
        }while((!native||!originals)&&GetTickCount64()<until);
        if(noFallback){DIMOUSESTATE terminal{};hr=mouse->GetDeviceState(sizeof(terminal),&terminal);}
        recovered=recovered&&native&&originals&&(noFallback?hr==DIERR_INPUTLOST:SUCCEEDED(hr));
        std::printf("PIPELINE capture_stop ownership_released=%u camera_restored=%u no_fallback=%u read=%ld\n",
                    native?1u:0u,originals?1u:0u,noFallback?1u:0u,hr);
    }
    const HRESULT released=mouse->Unacquire();
    HWND after=nullptr;DWORD afterFlags=0;
    const bool yielded=MouseTuple(after,afterFlags)&&!after;
    mouse->Release(); input->Release(); DestroyWindow(window);
    std::printf("PIPELINE raw_read=%u registry_owned=%u camera_sites=%u raw_report=%u movement=%u\n",
        rawRead ? 1u : 0u, ownRegistry ? 1u : 0u, patched, received ? 1u : 0u,
        delivered && moved ? 1u : 0u);
    if(buffered)std::printf("PIPELINE buffered_api_reports=%u\n",batch?1u:0u);
    std::printf("PIPELINE inserted_input=%u\n",inserted);
    const bool structural=rawRead&&ownRegistry&&patched==5&&!cameraFixture::failures&&
                          recovered&&SUCCEEDED(released)&&yielded;
    const int verdict=NativePipelineExit(structural,buffered,batch,inserted,received,delivered&&moved);
    if(verdict==1)return 1;
    if(verdict==77){
        std::puts("BLOCKED: Windows SendInput did not complete Raw movement on this desktop");
        return 77;
    }
    std::puts("PASS: actual ASI factory, Raw acquisition/read, Windows synthetic report, camera fixture integration");
    return 0;
}
