#include <windows.h>
#include <cstdio>
int main(){fake::queueBurst=true;fake::queuedRawMessages=1000;MSG m{};
 if(PeekMessageW(&m,nullptr,WM_INPUT_DEVICE_CHANGE,WM_INPUT_DEVICE_CHANGE,PM_REMOVE)||fake::queuedRawMessages!=1000){std::puts("FAIL: device-change filter consumed unrelated WM_INPUT in test double");return 1;}
 std::puts("PASS: Win32 test queue honors message filter");
}
