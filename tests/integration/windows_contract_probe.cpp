// Native SDK observation, without ModernInputFix, hardware injection or mocks.
#define WIN32_LEAN_AND_MEAN
#define DIRECTINPUT_VERSION 0x0800
#include <windows.h>
#include <dinput.h>
#include <cstdio>
#include <vector>
#include <limits>
#include <atomic>
#include <cstdint>

volatile std::atomic<std::uint32_t> load32{17};
volatile std::atomic<std::uint64_t> load64{17};
template<class Word> __declspec(noinline) double LoadCost(volatile std::atomic<Word>& word) {
    LARGE_INTEGER frequency{},begin{},end{};
    QueryPerformanceFrequency(&frequency);QueryPerformanceCounter(&begin);
    std::uint64_t sum=0;
    for(unsigned i=0;i<1000000;++i)sum+=word.load(std::memory_order_acquire);
    QueryPerformanceCounter(&end);
    if(sum!=17000000||frequency.QuadPart<=0)return -1;
    return static_cast<double>(end.QuadPart-begin.QuadPart)*1e9/static_cast<double>(frequency.QuadPart)/1e6;
}

namespace {
void Result(const char *phase, HRESULT hr, DWORD buttons = 0) {
    std::printf("CONTRACT {\"phase\":\"%s\",\"hresult\":%ld,\"buttons\":%lu}\n",
                phase, static_cast<long>(hr), static_cast<unsigned long>(buttons));
}
void Registry(const char *phase) {
    for (unsigned attempt = 0; attempt != 8; ++attempt) {
        UINT count = 0;
        if (GetRegisteredRawInputDevices(nullptr, &count, sizeof(RAWINPUTDEVICE)) == UINT(-1)) {
            std::printf("CONTRACT {\"registry\":\"%s\",\"error\":%lu}\n", phase, GetLastError());
            return;
        }
        if (count > 65536) break;
        std::vector<RAWINPUTDEVICE> devices(count ? count : 1);
        UINT capacity = static_cast<UINT>(devices.size());
        const UINT result = GetRegisteredRawInputDevices(devices.data(), &capacity,
                                                         sizeof(RAWINPUTDEVICE));
        if (result == UINT(-1)) {
            if (GetLastError() == ERROR_INSUFFICIENT_BUFFER) continue;
            std::printf("CONTRACT {\"registry\":\"%s\",\"error\":%lu}\n", phase, GetLastError());
            return;
        }
        std::printf("CONTRACT {\"registry\":\"%s\",\"total\":%u,\"mouse\":[", phase, result);
        bool comma = false;
        for (UINT index = 0; index < result; ++index) {
            const auto &entry = devices[index];
            if (entry.usUsagePage != 1 || entry.usUsage != 2) continue;
            std::printf("%s{\"flags\":%lu,\"target\":%llu}", comma ? "," : "",
                        entry.dwFlags, static_cast<unsigned long long>(
                            reinterpret_cast<ULONG_PTR>(entry.hwndTarget)));
            comma = true;
        }
        std::puts("]}");
        return;
    }
    std::printf("CONTRACT {\"registry\":\"%s\",\"error\":\"unstable_or_oversized\"}\n", phase);
}
}

int main(int argc, char **argv) {
    static_assert(sizeof(void *) == 4, "Run using MSVC x86");
    const bool extended = argc == 2 && argv[1][0] == '2';
    for(unsigned round=0;round<5;++round){
        const double first=round%2?LoadCost(load64):LoadCost(load32);
        const double second=round%2?LoadCost(load32):LoadCost(load64);
        std::printf("ATOMIC_LOAD {\"round\":%u,\"load32_ns\":%.6f,\"load64_ns\":%.6f,\"scope\":\"volatile acquire microprobe, not product throughput\"}\n",
                    round,round%2?second:first,round%2?first:second);
    }
    const DIDATAFORMAT& format=extended?c_dfDIMouse2:c_dfDIMouse;
    std::printf("CONTRACT {\"phase\":\"sdk_format\",\"flags\":%lu,\"bytes\":%lu,\"objects\":[",format.dwFlags,format.dwDataSize);
    for(DWORD i=0;i<format.dwNumObjs;++i){
        const auto& item=format.rgodf[i];
        const unsigned kind=!item.pguid?0u:IsEqualGUID(*item.pguid,GUID_XAxis)?1u:
            IsEqualGUID(*item.pguid,GUID_YAxis)?2u:IsEqualGUID(*item.pguid,GUID_ZAxis)?3u:
            IsEqualGUID(*item.pguid,GUID_Button)?4u:5u;
        std::printf("%s{\"ofs\":%lu,\"type\":%lu,\"flags\":%lu,\"guid_kind\":%u}",i?",":"",item.dwOfs,item.dwType,item.dwFlags,kind);
    }
    std::puts("]}");
    Registry("before_factory");
    IDirectInput8A *input = nullptr;
    HRESULT hr = DirectInput8Create(GetModuleHandleW(nullptr), DIRECTINPUT_VERSION,
        IID_IDirectInput8A, reinterpret_cast<void **>(&input), nullptr);
    Result("factory", hr);
    Registry("after_factory");
    if (FAILED(hr)) return 2;
    IDirectInput8A *same = nullptr;
    IDirectInput8W *wide = nullptr;
    const HRESULT sameHr = input->QueryInterface(IID_IDirectInput8A,
        reinterpret_cast<void **>(&same));
    const HRESULT wideHr = input->QueryInterface(IID_IDirectInput8W,
        reinterpret_cast<void **>(&wide));
    const auto entry = [](void *object) -> void * {
        return object ? (*static_cast<void ***>(object))[3] : nullptr;
    };
    std::printf("CONTRACT {\"phase\":\"interface_aliases\",\"same_hresult\":%ld,"
                "\"wide_hresult\":%ld,\"same_pointer\":%s,\"same_create_entry\":%s,"
                "\"wide_pointer\":%s,\"wide_create_entry\":%s}\n",
                static_cast<long>(sameHr), static_cast<long>(wideHr),
                same == input ? "true" : "false", entry(same) == entry(input) ? "true" : "false",
                static_cast<void *>(wide) == input ? "true" : "false",
                entry(wide) == entry(input) ? "true" : "false");
    if (same) same->Release();
    if (wide) wide->Release();
    IDirectInputDevice8A *device = nullptr;
    hr = input->CreateDevice(GUID_SysMouse, &device, nullptr);
    Result("create_device", hr);
    Registry("after_device");
    if (FAILED(hr)) { input->Release(); return 2; }
    DIDEVCAPS caps{};
    caps.dwSize = sizeof(caps);
    hr = device->GetCapabilities(&caps);
    Result("capabilities", hr, caps.dwButtons);
    hr = device->SetDataFormat(extended ? &c_dfDIMouse2 : &c_dfDIMouse);
    Result(extended ? "format_mouse2" : "format_mouse", hr);
    Registry("after_format");
    HWND window = CreateWindowExW(0, L"STATIC", L"MIF native SDK contract probe",
        WS_OVERLAPPEDWINDOW | WS_VISIBLE, 0, 0, 320, 160, nullptr, nullptr,
        GetModuleHandleW(nullptr), nullptr);
    if (!window) { device->Release(); input->Release(); return 2; }
    SetForegroundWindow(window);
    hr = device->SetCooperativeLevel(window, DISCL_FOREGROUND | DISCL_NONEXCLUSIVE);
    Result("cooperative", hr);
    Registry("before_acquire");
    hr = device->Acquire();
    Result("acquire", hr);
    Registry("after_acquire");
    DIMOUSESTATE2 state{};
    hr = device->GetDeviceState(extended ? sizeof(state) : sizeof(DIMOUSESTATE), &state);
    Result("read", hr);
    hr = device->Unacquire();
    Result("unacquire", hr);
    Registry("after_unacquire");
    device->Release();
    input->Release();
    Registry("after_release");
    RAWINPUTDEVICE lease{1,2,RIDEV_INPUTSINK|RIDEV_DEVNOTIFY,window};
    const BOOL registered=RegisterRawInputDevices(&lease,1,sizeof(lease));
    Result("raw_sink_notify",registered?S_OK:HRESULT_FROM_WIN32(GetLastError()));
    Registry("after_raw_sink_notify");
    const RAWINPUTDEVICE remove{1,2,RIDEV_REMOVE,nullptr};
    if(registered)RegisterRawInputDevices(&remove,1,sizeof(remove));
    HWND message=CreateWindowExW(0,L"STATIC",L"",0,0,0,0,0,HWND_MESSAGE,nullptr,GetModuleHandleW(nullptr),nullptr);
    lease.hwndTarget=message;
    lease.dwFlags|=RIDEV_NOLEGACY;
    const BOOL messageRegistered=message&&RegisterRawInputDevices(&lease,1,sizeof(lease));
    Result("raw_message_sink_notify",messageRegistered?S_OK:HRESULT_FROM_WIN32(GetLastError()));
    Registry("after_raw_message_sink_notify");
    if(messageRegistered)RegisterRawInputDevices(&remove,1,sizeof(remove));
    if(message)DestroyWindow(message);
    DestroyWindow(window);
    // Acquisition may be unavailable on a runner desktop; evidence is the HRESULT,
    // never a fabricated successful capture or physical/game validation claim.
    return 0;
}
