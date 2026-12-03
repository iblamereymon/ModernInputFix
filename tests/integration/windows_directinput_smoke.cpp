// Native DirectInput/COM ABI smoke. No fake headers, GTA or physical movement.
#ifndef DIRECTINPUT_VERSION
#define DIRECTINPUT_VERSION 0x0800
#endif
#include <windows.h>
#include <dinput.h>
#include <cstdio>
#include "mouse_device.h"
#include "config.h"
int main() {
    static_assert(sizeof(void *) == 4, "Windows x86 only");
    const HWND window =
        CreateWindowExW(0, L"STATIC", L"ModernInputFix native contract smoke", WS_OVERLAPPED, 0, 0,
                        100, 100, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
    if (!window)
        return 1;
    IDirectInput8A *input = nullptr;
    IDirectInputDevice8A *original = nullptr;
    if (FAILED(DirectInput8Create(GetModuleHandleW(nullptr), DIRECTINPUT_VERSION,
                                  IID_IDirectInput8A, reinterpret_cast<void **>(&input),
                                  nullptr))) {
        DestroyWindow(window);
        return 1;
    }
    HRESULT result = input->CreateDevice(GUID_SysMouse, &original, nullptr);
    input->Release();
    if (FAILED(result)) {
        DestroyWindow(window);
        return 1;
    }
    auto *proxy = new RawMouseDevice(original, false);
    bool ok = SUCCEEDED(proxy->SetDataFormat(&c_dfDIMouse));
    DIPROPDWORD property{};
    property.diph.dwSize = sizeof(property);
    property.diph.dwHeaderSize = sizeof(property.diph);
    property.diph.dwHow = DIPH_DEVICE;
    property.dwData = 32;
    ok = ok && SUCCEEDED(proxy->SetProperty(DIPROP_BUFFERSIZE, &property.diph));
    property.dwData = 0;
    ok = ok && SUCCEEDED(proxy->GetProperty(DIPROP_BUFFERSIZE, &property.diph)) &&
         property.dwData == 32;
    IUnknown *a = nullptr;
    IUnknown *b = nullptr;
    ok = ok && SUCCEEDED(proxy->QueryInterface(IID_IUnknown, reinterpret_cast<void **>(&a))) &&
         SUCCEEDED(original->QueryInterface(IID_IUnknown, reinterpret_cast<void **>(&b))) && a == b;
    if (a)
        a->Release();
    if (b)
        b->Release();
    IDirectInputDevice8W *wide = nullptr;
    result = proxy->QueryInterface(IID_IDirectInputDevice8W, reinterpret_cast<void **>(&wide));
    if (SUCCEEDED(result)) {
        DIDEVICEINSTANCEW info{};
        info.dwSize = sizeof(info);
        ok = ok && SUCCEEDED(wide->GetDeviceInfo(&info));
        wide->Release();
    } else
        ok = ok && result == E_NOINTERFACE;
    proxy->Release();
    if (!DestroyWindow(window))
        ok = false;
    std::puts(ok ? "PASS: native x86 COM identity, Unicode ABI and buffered capacity"
                 : "FAIL: native DirectInput smoke");
    return ok ? 0 : 1;
}
