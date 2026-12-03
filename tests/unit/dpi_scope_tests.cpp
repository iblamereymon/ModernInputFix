#include "dpi_awareness.h"
#include <cstdlib>
#include <cstdio>
namespace {
HANDLE current = reinterpret_cast<HANDLE>(1);
unsigned changes = 0;
bool fail = false;
HANDLE WINAPI Window(HWND) { return reinterpret_cast<HANDLE>(2); }
HANDLE WINAPI Set(HANDLE next) {
    ++changes;
    if (fail)
        return nullptr;
    HANDLE old = current;
    current = next;
    return old;
}
mif::DpiApi TemporaryApi(){mif::DpiApi a;a.windowContext=Window;a.setThread=Set;return a;}
} // namespace
int main() {
    mif::DpiApi api;
    api.windowContext = Window;
    api.setThread = Set;
    {
        mif::DpiScope scope(reinterpret_cast<HWND>(4), api, true);
        if (current != reinterpret_cast<HANDLE>(2))
            return 1;
    }
    {
        mif::DpiScope scope(reinterpret_cast<HWND>(4), api, false);
        if (current != reinterpret_cast<HANDLE>(1))
            return 1;
    }
    if (changes != 2 || current != reinterpret_cast<HANDLE>(1))
        return 1;
    { mif::DpiScope temporary(reinterpret_cast<HWND>(4), TemporaryApi(), true); }
    if(current!=reinterpret_cast<HANDLE>(1)||changes!=4)return 1;
    fail = true;
    {
        mif::DpiScope scope(reinterpret_cast<HWND>(4), api, true);
    }
    if (changes != 5 || current != reinterpret_cast<HANDLE>(1))
        return 1;
    std::puts("PASS: target-window DPI scope restores caller context and honors disable");
}
