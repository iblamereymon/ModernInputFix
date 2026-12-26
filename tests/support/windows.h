#pragma once
// Test-only Win32 boundary, never on the ASI/native-smoke include path.
#include <cstdint>
#include <cstddef>
#include <cstring>
#include <cwchar>
#include <mutex>
#include <vector>
using INT8=std::int8_t;using INT16=std::int16_t;using INT32=std::int32_t;using INT64=std::int64_t;
using UINT8=std::uint8_t;using UINT16=std::uint16_t;using UINT32=std::uint32_t;using UINT64=std::uint64_t;
using LONG=std::int32_t;using ULONG=std::uint32_t;using DWORD=std::uint32_t;using UINT=std::uint32_t;
using USHORT=std::uint16_t;using SHORT=std::int16_t;using BYTE=unsigned char;using LONGLONG=std::int64_t;
using ULONGLONG=std::uint64_t;using LONG_PTR=std::intptr_t;using WPARAM=std::uintptr_t;using LPARAM=std::intptr_t;
using LRESULT=std::intptr_t;using UINT_PTR=std::uintptr_t;using BOOL=int;using HANDLE=void*;using HWND=void*;
using HRAWINPUT=void*;using HINSTANCE=void*;using HMODULE=void*;using LPVOID=void*;using VOID=void;
using WORD=std::uint16_t;
using LPCWSTR=const wchar_t*;using LPCSTR=const char*;using FARPROC=void(*)();
#define WINAPI
#define CALLBACK
constexpr BOOL TRUE=1,FALSE=0;
constexpr int VK_SHIFT=16,VK_CONTROL=17,GCL_STYLE=-26,SM_CXDOUBLECLK=36,SM_CYDOUBLECLK=37;
constexpr UINT CS_DBLCLKS=8,WM_MOUSEMOVE=512,WM_LBUTTONDOWN=513,WM_LBUTTONUP=514,WM_LBUTTONDBLCLK=515,WM_RBUTTONDOWN=516,WM_RBUTTONUP=517,WM_RBUTTONDBLCLK=518,WM_MBUTTONDOWN=519,WM_MBUTTONUP=520,WM_MBUTTONDBLCLK=521,WM_MOUSEWHEEL=522,WM_XBUTTONDOWN=523,WM_XBUTTONUP=524,WM_XBUTTONDBLCLK=525;
constexpr WPARAM MK_LBUTTON=1,MK_RBUTTON=2,MK_SHIFT=4,MK_CONTROL=8,MK_MBUTTON=16,MK_XBUTTON1=32,MK_XBUTTON2=64;
constexpr WORD XBUTTON1=1,XBUTTON2=2;
#define MAKELPARAM(low,high) static_cast<LPARAM>((static_cast<std::uint32_t>(high)<<16)|static_cast<std::uint16_t>(low))
#define MAKEWPARAM(low,high) static_cast<WPARAM>((static_cast<std::uint32_t>(high)<<16)|static_cast<std::uint16_t>(low))
inline SHORT GetAsyncKeyState(int){return 0;}inline LONG_PTR GetClassLongPtrW(HWND,int){return CS_DBLCLKS;}inline DWORD GetDoubleClickTime(){return 500;}
struct PostedMessage {HWND window;UINT message;WPARAM wParam;LPARAM lParam;};
namespace boundary {inline std::vector<PostedMessage> posts;inline bool postFailure=false,clientConversionFailure=false;}
inline BOOL PostMessageW(HWND w,UINT m,WPARAM wp,LPARAM lp){if(boundary::postFailure)return FALSE;boundary::posts.push_back({w,m,wp,lp});return TRUE;}
constexpr DWORD INFINITE=0xffffffffu;
struct POINT {LONG x=0,y=0;};struct RECT {LONG left=0,top=0,right=0,bottom=0;};
inline void ZeroMemory(void* data,std::size_t size){std::memset(data,0,size);}
namespace boundary {inline std::mutex atomicLock;}
inline LONG InterlockedIncrement(volatile LONG* p){std::lock_guard<std::mutex> lock(boundary::atomicLock);return ++*p;}
inline LONG InterlockedDecrement(volatile LONG* p){std::lock_guard<std::mutex> lock(boundary::atomicLock);return --*p;}
inline DWORD GetTickCount(){return 1;}
namespace boundary {inline bool clientRectFailure=false,emptyClientRect=false;inline bool clientToScreenFailure=false;inline void(*afterClientToScreen)()=nullptr;}
inline BOOL GetClientRect(HWND window,RECT* rect){if(boundary::clientRectFailure)return FALSE;if(boundary::emptyClientRect){*rect={};return TRUE;}*rect=window==reinterpret_cast<HWND>(2)?RECT{0,0,1600,1200}:RECT{0,0,800,600};return TRUE;}
inline BOOL ClientToScreen(HWND,POINT* point){if(boundary::clientToScreenFailure)return FALSE;point->x-=1920;point->y-=100;if(boundary::afterClientToScreen)boundary::afterClientToScreen();return TRUE;}
inline BOOL ScreenToClient(HWND,POINT* point){if(boundary::clientConversionFailure)return FALSE;point->x+=1920;point->y+=100;return TRUE;}
inline BOOL GetCursorPos(POINT* point){*point={-720,800};return TRUE;}
namespace boundary {inline RECT currentClip{-1920,-100,1920,1080};inline unsigned clipCalls=0,clipFailuresRemaining=0,getClipFailuresRemaining=0;}
inline BOOL ClipCursor(const RECT* value){++boundary::clipCalls;if(boundary::clipFailuresRemaining){--boundary::clipFailuresRemaining;return FALSE;}boundary::currentClip=value?*value:RECT{-1920,-100,1920,1080};return TRUE;}
inline BOOL GetClipCursor(RECT* value){if(boundary::getClipFailuresRemaining){--boundary::getClipFailuresRemaining;return FALSE;}*value=boundary::currentClip;return TRUE;}
using WNDENUMPROC=BOOL(*)(HWND,LPARAM);
namespace boundary {inline bool enumerationFailure=false,hasProcessWindow=false;inline FARPROC(*resolver)(const char*)=nullptr;}
inline BOOL EnumWindows(WNDENUMPROC callback,LPARAM value){if(boundary::enumerationFailure)return FALSE;if(boundary::hasProcessWindow)callback(reinterpret_cast<HWND>(1),value);return TRUE;}

constexpr WPARAM RIM_INPUT=0,RIM_INPUTSINK=1;
#define GET_RAWINPUT_CODE_WPARAM(wParam) ((wParam)&0xff)
using HWINEVENTHOOK=HANDLE;
using WINEVENTPROC=void(CALLBACK*)(HWINEVENTHOOK,DWORD,HWND,LONG,LONG,DWORD,DWORD);
constexpr DWORD EVENT_SYSTEM_FOREGROUND=3,WINEVENT_OUTOFCONTEXT=0;
inline HWINEVENTHOOK SetWinEventHook(DWORD,DWORD,HMODULE,WINEVENTPROC,DWORD,DWORD,DWORD){return reinterpret_cast<HWINEVENTHOOK>(17);}
inline BOOL UnhookWinEvent(HWINEVENTHOOK){return TRUE;}
constexpr WPARAM GIDC_ARRIVAL=1,GIDC_REMOVAL=2;
constexpr UINT WM_QUIT=0x0012,WM_INPUT_DEVICE_CHANGE=254;
constexpr DWORD RIDEV_DEVNOTIFY=0x2000;
constexpr USHORT RI_MOUSE_HWHEEL=0x800;
constexpr UINT WM_MOUSEHWHEEL=526;
constexpr UINT WM_INPUT=255,WM_TIMER=275,PM_REMOVE=1,RID_INPUT=0x10000003,RIM_TYPEMOUSE=0,GA_ROOT=2,ERROR_INSUFFICIENT_BUFFER=122;
constexpr DWORD ERROR_SUCCESS=0,DUPLICATE_SAME_ACCESS=2,ERROR_INVALID_HANDLE=6,ERROR_INVALID_DATA=13,ERROR_NOT_ENOUGH_MEMORY=8;
constexpr DWORD RIDEV_INPUTSINK=0x100,RIDEV_NOLEGACY=0x30,RIDEV_REMOVE=1,RIDEV_PAGEONLY=0x20,RIDEV_EXCLUDE=0x10;
constexpr USHORT MOUSE_MOVE_ABSOLUTE=1,MOUSE_VIRTUAL_DESKTOP=2;
constexpr USHORT RI_MOUSE_LEFT_BUTTON_DOWN=1,RI_MOUSE_LEFT_BUTTON_UP=2,RI_MOUSE_RIGHT_BUTTON_DOWN=4,RI_MOUSE_RIGHT_BUTTON_UP=8;
constexpr USHORT RI_MOUSE_MIDDLE_BUTTON_DOWN=16,RI_MOUSE_MIDDLE_BUTTON_UP=32,RI_MOUSE_BUTTON_4_DOWN=64,RI_MOUSE_BUTTON_4_UP=128;
constexpr USHORT RI_MOUSE_BUTTON_5_DOWN=256,RI_MOUSE_BUTTON_5_UP=512,RI_MOUSE_WHEEL=1024;
constexpr int SM_XVIRTUALSCREEN=76,SM_YVIRTUALSCREEN=77,SM_CXVIRTUALSCREEN=78,SM_CYVIRTUALSCREEN=79,SM_CXSCREEN=0,SM_CYSCREEN=1;
constexpr DWORD WAIT_OBJECT_0=0,WAIT_ABANDONED=128,WAIT_FAILED=0xffffffffu,ERROR_TIMEOUT=1460,ERROR_INVALID_PARAMETER=87,ERROR_CLASS_ALREADY_EXISTS=1410;
constexpr DWORD GENERIC_READ=0x80000000u,GENERIC_WRITE=0x40000000u,FILE_SHARE_READ=1,OPEN_EXISTING=3,CREATE_ALWAYS=2,FILE_ATTRIBUTE_NORMAL=0x80;
constexpr DWORD ERROR_FILE_NOT_FOUND=2,ERROR_PATH_NOT_FOUND=3,GET_MODULE_HANDLE_EX_FLAG_PIN=1,GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS=4,DLL_PROCESS_ATTACH=1;
inline HWND const HWND_MESSAGE=reinterpret_cast<HWND>(static_cast<std::intptr_t>(-3));
inline HANDLE const INVALID_HANDLE_VALUE=reinterpret_cast<HANDLE>(static_cast<std::intptr_t>(-1));
struct RAWMOUSE {USHORT usFlags=0,usButtonFlags=0,usButtonData=0;ULONG ulRawButtons=0;LONG lLastX=0,lLastY=0;ULONG ulExtraInformation=0;};
struct RAWINPUTHEADER {DWORD dwType=0,dwSize=0;HANDLE hDevice=nullptr;WPARAM wParam=0;};
struct RAWINPUT {RAWINPUTHEADER header;struct {RAWMOUSE mouse;} data;};
using PRAWINPUT=RAWINPUT*;
namespace boundary {inline std::vector<unsigned char> rawBuffer;inline UINT rawBufferCount=0;inline unsigned bufferCalls=0;inline bool bufferFailure=false;inline bool rawBufferStream=false;inline UINT rawBufferPacketBytes=40;inline unsigned failBufferCall=0;inline std::size_t rawBufferOffset=0;}
UINT GetRawInputBuffer(PRAWINPUT,UINT*,UINT);
inline BOOL IsWow64Process(HANDLE,BOOL* wow){*wow=FALSE;return TRUE;}
struct RAWINPUTDEVICE {USHORT usUsagePage=0,usUsage=0;DWORD dwFlags=0;HWND hwndTarget=nullptr;};
struct WNDCLASSEXW {UINT cbSize=0;LRESULT(*lpfnWndProc)(HWND,UINT,WPARAM,LPARAM)=nullptr;HINSTANCE hInstance=nullptr;const wchar_t* lpszClassName=nullptr;};
struct MSG {HWND hwnd=nullptr;UINT message=0;WPARAM wParam=0;LPARAM lParam=0;};
struct SRWLOCK {void* opaque=nullptr;};struct CONDITION_VARIABLE {void* opaque=nullptr;};
struct LARGE_INTEGER {LONGLONG QuadPart=0;};
BOOL QueryPerformanceFrequency(LARGE_INTEGER*);
BOOL QueryPerformanceCounter(LARGE_INTEGER*);
struct OSVERSIONINFOW {DWORD dwOSVersionInfoSize=0,dwMajorVersion=0,dwMinorVersion=0,dwBuildNumber=0,dwPlatformId=0;wchar_t szCSDVersion[128]{};};
#define SRWLOCK_INIT {}
#define CONDITION_VARIABLE_INIT {}
namespace fake {
inline void(*afterExchange)(volatile LONG*)=nullptr;inline void(*beforeAdd)(volatile LONG*)=nullptr;
inline unsigned createEventCalls=0,signalCount=0,createThreadCalls=0,liveThreadHandles=0,beginThreadCalls=0;
inline HANDLE signaled=nullptr;inline bool eventFailure=false,mutexFailure=false,threadFailure=true;
inline DWORD waitResult=0;inline thread_local DWORD lastError=0;
inline bool classFailure=false,windowFailure=false,timerFailure=false,registrationFailure=false,destroyFailure=false,timerStealsRegistration=false;
inline unsigned windowCreates=0,windowDestroys=0,classUnregisters=0,rawRegisterCalls=0,timerCalls=0;
inline RAWINPUT rawPacket{};inline UINT rawCopied=sizeof(RAWINPUT);
inline bool rawReadable=false,queueBurst=false,streamRawMessages=false,streamTimerPending=false;inline unsigned streamTimerDispatches=0,streamRemainingAtControl=0;inline unsigned rawReads=0,defaultRawCalls=0,messageCalls=0,queuedRawMessages=0,peeked=0;
inline DWORD foregroundProcessId=1;
inline HWND foregroundWindow=reinterpret_cast<HWND>(1);
inline bool omitRawNotifyFromQuery=false; // Native Windows SDK probe: DEVNOTIFY is not returned.
inline HWND rawOwner=nullptr;inline DWORD rawFlags=0;
inline bool rawNullTarget=false,rawQueryFailure=false;
inline unsigned rawRegistrationQueries=0;
inline std::vector<RAWINPUTDEVICE> extraRawDevices, rawGrowthOnRead;
inline void(*afterRawBufferCopy)()=nullptr;
inline void(*afterRawDataCopy)()=nullptr;
inline void(*onRawBufferCapacityFailure)()=nullptr;
inline int(*getMessageOverride)(MSG*)=nullptr;
inline UINT quitAtPeekFilter=0; // Request WM_QUIT at a deterministic point in the pump.
inline const wchar_t* modulePath=L"C:\\GTA\\scripts\\ModernInputFix.asi";
inline bool fileExists=false,fileAccessDenied=false,shortRead=false,closeFailure=false;
inline const char* fileData="";inline LONGLONG fileLength=0;inline unsigned fileWrites=0;
inline bool duplicateFailure=false;
inline void(*beforeSrwLock)(SRWLOCK*)=nullptr;
inline void(*afterSrwLock)(SRWLOCK*)=nullptr;
inline void(*beforeSrwRelease)(SRWLOCK*)=nullptr;
inline bool pinFailure=false,loadFailure=false,exportFailure=false;inline unsigned loadCalls=0,freeCalls=0;
inline FARPROC exportFunction=nullptr;inline bool ntdllAvailable=false;
void JoinWorkers();
std::size_t LiveEventHandles();
}
inline UINT GetRawInputBuffer(PRAWINPUT output,UINT* size,UINT){
 ++boundary::bufferCalls;if(boundary::bufferFailure||boundary::failBufferCall==boundary::bufferCalls)return static_cast<UINT>(-1);
 if(boundary::rawBufferStream){
  const UINT capacity=*size/boundary::rawBufferPacketBytes;
  const UINT count=boundary::rawBufferCount<capacity?boundary::rawBufferCount:capacity;
  if(!count&&boundary::rawBufferCount){fake::lastError=ERROR_INSUFFICIENT_BUFFER;if(fake::onRawBufferCapacityFailure)fake::onRawBufferCapacityFailure();return static_cast<UINT>(-1);}
  const auto n=static_cast<std::size_t>(count)*boundary::rawBufferPacketBytes;
  if(n)std::memcpy(output,boundary::rawBuffer.data()+boundary::rawBufferOffset,n);
  boundary::rawBufferOffset+=n;
  boundary::rawBufferCount-=count;fake::queuedRawMessages=boundary::rawBufferCount;
  if(count&&fake::afterRawBufferCopy)fake::afterRawBufferCopy();
  return count;
 }
 if(boundary::rawBuffer.size()>*size){*size=static_cast<UINT>(boundary::rawBuffer.size());fake::lastError=ERROR_INSUFFICIENT_BUFFER;if(fake::onRawBufferCapacityFailure)fake::onRawBufferCapacityFailure();return static_cast<UINT>(-1);}
 if(!boundary::rawBuffer.empty())std::memcpy(output,boundary::rawBuffer.data(),boundary::rawBuffer.size());
 const UINT result=boundary::rawBufferCount;boundary::rawBuffer.clear();boundary::rawBufferCount=0;fake::queuedRawMessages=0;
 if(result&&fake::afterRawBufferCopy)fake::afterRawBufferCopy();
 return result;
}
inline LONG InterlockedExchange(volatile LONG* p,LONG v){LONG old;{std::lock_guard<std::mutex> lock(boundary::atomicLock);old=*p;*p=v;}if(fake::afterExchange){auto f=fake::afterExchange;fake::afterExchange=nullptr;f(p);}return old;}
inline LONG InterlockedCompareExchange(volatile LONG* p,LONG v,LONG expected){std::lock_guard<std::mutex> lock(boundary::atomicLock);LONG old=*p;if(old==expected)*p=v;return old;}
inline LONG InterlockedExchangeAdd(volatile LONG* p,LONG v){if(fake::beforeAdd){auto f=fake::beforeAdd;fake::beforeAdd=nullptr;f(p);}std::lock_guard<std::mutex> lock(boundary::atomicLock);LONG old=*p;const auto bits=static_cast<std::uint32_t>(old)+static_cast<std::uint32_t>(v);LONG result=0;std::memcpy(&result,&bits,sizeof result);*p=result;return old;}
inline LONG InterlockedOr(volatile LONG* p,LONG v){std::lock_guard<std::mutex> lock(boundary::atomicLock);LONG old=*p;*p=old|v;return old;}
inline LONG InterlockedAnd(volatile LONG* p,LONG v){std::lock_guard<std::mutex> lock(boundary::atomicLock);LONG old=*p;*p=old&v;return old;}
#ifdef MIF_INPUT_010_TESTING
namespace boundary { inline unsigned windowQueries=0, ancestorQueries=0; }
inline BOOL IsWindow(HWND h){++boundary::windowQueries;return h!=nullptr;}
inline HWND GetAncestor(HWND h,UINT){++boundary::ancestorQueries;return h;}
#else
inline BOOL IsWindow(HWND h){return h!=nullptr;}inline HWND GetAncestor(HWND h,UINT){return h;}
#endif
inline HWND GetForegroundWindow(){return fake::foregroundWindow;}
inline DWORD GetWindowThreadProcessId(HWND,DWORD* pid){*pid=fake::foregroundProcessId;return 1;}inline DWORD GetCurrentProcessId(){return 1;}
BOOL SetEvent(HANDLE);
BOOL DuplicateHandle(HANDLE,HANDLE,HANDLE,HANDLE*,DWORD,BOOL,DWORD);
inline HANDLE GetCurrentProcess(){return reinterpret_cast<HANDLE>(4);}
inline void SetLastError(DWORD value){fake::lastError=value;}
inline int GetSystemMetrics(int n){return n==SM_XVIRTUALSCREEN?-1920:n==SM_YVIRTUALSCREEN?-100:n==SM_CXVIRTUALSCREEN?3840:n==SM_CYVIRTUALSCREEN?1180:n==SM_CXSCREEN?1920:1080;}
inline int MulDiv(int a,int b,int d){return static_cast<int>((static_cast<std::int64_t>(a)*b)/d);}
inline UINT GetRawInputData(HRAWINPUT,UINT,LPVOID output,UINT* size,UINT){
 ++fake::rawReads;if(!fake::rawReadable)return static_cast<UINT>(-1);
 const UINT bytes=fake::rawCopied<*size?fake::rawCopied:*size;
 std::memcpy(output,&fake::rawPacket,bytes<sizeof(RAWINPUT)?bytes:sizeof(RAWINPUT));
 *size=fake::rawCopied;
 if(fake::afterRawDataCopy)fake::afterRawDataCopy();
 return fake::rawCopied;
}
inline BOOL RegisterRawInputDevices(const RAWINPUTDEVICE* d,UINT count,UINT bytes){
 ++fake::rawRegisterCalls;
 if(count!=1||bytes!=sizeof(RAWINPUTDEVICE)||d->usUsagePage!=1||d->usUsage!=2||
    ((d->dwFlags&RIDEV_REMOVE)&&d->hwndTarget)){fake::lastError=ERROR_INVALID_PARAMETER;return FALSE;}
 if(fake::registrationFailure){fake::lastError=5;return FALSE;}
 fake::rawOwner=d->hwndTarget;
 fake::rawFlags=d->dwFlags;
 fake::rawNullTarget=!d->hwndTarget&&!(d->dwFlags&RIDEV_REMOVE);
 return TRUE;
}
inline HMODULE GetModuleHandleW(const wchar_t* name){return name&&!fake::ntdllAvailable?nullptr:reinterpret_cast<HMODULE>(1);}
namespace boundary {inline bool driverOverlay=false;}
inline int GetClassNameW(HWND,wchar_t* name,int capacity){const wchar_t* text=L"{F54CC444-0903-46F8-AF1E-105BE5E18F46}";const auto n=std::wcslen(text);if(!boundary::driverOverlay||capacity<=static_cast<int>(n))return 0;std::wmemcpy(name,text,n+1);return static_cast<int>(n);}inline int lstrcmpW(const wchar_t* a,const wchar_t* b){return std::wcscmp(a,b);}
inline UINT GetRegisteredRawInputDevices(RAWINPUTDEVICE* d,UINT* count,UINT bytes){
 ++fake::rawRegistrationQueries;
 if(bytes!=sizeof(RAWINPUTDEVICE)||fake::rawQueryFailure){
  fake::lastError=bytes!=sizeof(RAWINPUTDEVICE)?ERROR_INVALID_PARAMETER:5;
  return static_cast<UINT>(-1);
 }
 if(d&&!fake::rawGrowthOnRead.empty()){
  fake::extraRawDevices.insert(fake::extraRawDevices.end(),fake::rawGrowthOnRead.begin(),fake::rawGrowthOnRead.end());
  fake::rawGrowthOnRead.clear();
 }
 const bool mousePresent=fake::rawOwner||fake::rawNullTarget;
 const UINT needed=static_cast<UINT>(fake::extraRawDevices.size())+(mousePresent?1u:0u);
 const UINT capacity=*count;
 *count=needed;
 if(!d)return 0;
 if(capacity<needed){fake::lastError=ERROR_INSUFFICIENT_BUFFER;return static_cast<UINT>(-1);}
 if(mousePresent)*d++={1,2,fake::omitRawNotifyFromQuery?fake::rawFlags&~RIDEV_DEVNOTIFY:fake::rawFlags,fake::rawOwner};
 for(const auto& device:fake::extraRawDevices)*d++=device;
 return needed;
}
inline DWORD GetLastError(){return fake::lastError;}inline LRESULT DefWindowProcW(HWND,UINT message,WPARAM,LPARAM){if(message==WM_INPUT)++fake::defaultRawCalls;return 0;}
inline unsigned short RegisterClassExW(const WNDCLASSEXW*){if(fake::classFailure){fake::lastError=5;return 0;}return 1;}
inline HWND CreateWindowExW(DWORD,const wchar_t*,const wchar_t*,DWORD,int,int,int,int,HWND,LPVOID,HINSTANCE,LPVOID){++fake::windowCreates;if(fake::windowFailure){fake::lastError=5;return nullptr;}return reinterpret_cast<HWND>(1);}
inline BOOL DestroyWindow(HWND){++fake::windowDestroys;return fake::destroyFailure?FALSE:TRUE;}
inline UINT_PTR SetTimer(HWND,UINT_PTR id,UINT,LPVOID){++fake::timerCalls;if(fake::timerStealsRegistration){fake::rawOwner=reinterpret_cast<HWND>(99);fake::rawFlags=0;}if(fake::timerFailure){fake::lastError=5;return 0;}return id;}
inline BOOL PopStreamInput(MSG* message){
 if(!boundary::rawBufferCount)return FALSE;
 const auto* p=boundary::rawBuffer.data()+boundary::rawBufferOffset;
 const unsigned header=boundary::rawBufferPacketBytes==48?24:16;
 fake::rawPacket={};fake::rawPacket.header.dwType=RIM_TYPEMOUSE;fake::rawPacket.header.dwSize=sizeof(RAWINPUT);
 std::memcpy(&fake::rawPacket.data.mouse.usButtonFlags,p+header+4,2);
 std::memcpy(&fake::rawPacket.data.mouse.usButtonData,p+header+6,2);
 std::memcpy(&fake::rawPacket.data.mouse.lLastX,p+header+12,4);std::memcpy(&fake::rawPacket.data.mouse.lLastY,p+header+16,4);
 fake::rawReadable=true;fake::rawCopied=sizeof(RAWINPUT);
 --boundary::rawBufferCount;boundary::rawBufferOffset+=boundary::rawBufferPacketBytes;fake::queuedRawMessages=boundary::rawBufferCount;
 message->message=WM_INPUT;message->wParam=RIM_INPUT;return TRUE;
}
inline int GetQueuedMessageW(MSG* message){
 if(fake::streamRawMessages){++fake::messageCalls;
  if(PopStreamInput(message))return 1;
  if(fake::streamTimerPending){fake::streamTimerPending=false;message->message=WM_TIMER;message->wParam=1;return 1;}
  return 0;
 }
 if(!fake::queueBurst)return 0;
 ++fake::messageCalls;
 if(fake::messageCalls==1){message->message=WM_INPUT;message->wParam=RIM_INPUT;return 1;}
 if(fake::messageCalls==2){message->message=WM_TIMER;message->wParam=1;return 1;}
 return 0;
}
inline int GetMessageW(MSG* message,HWND,UINT,UINT){
 return fake::getMessageOverride?fake::getMessageOverride(message):GetQueuedMessageW(message);
}
inline BOOL PeekMessageW(MSG* message,HWND,UINT minimum,UINT,UINT){
 // Win32: WM_QUIT is returned even when outside of the requested message filter.
 if(fake::quitAtPeekFilter && minimum==fake::quitAtPeekFilter){fake::quitAtPeekFilter=0;*message={};message->message=WM_QUIT;return TRUE;}
 if(fake::streamRawMessages){
  if(minimum==WM_TIMER){if(!fake::streamTimerPending)return FALSE;fake::streamTimerPending=false;message->message=WM_TIMER;message->wParam=1;return TRUE;}
  if(minimum==WM_INPUT){if(PopStreamInput(message)){++fake::peeked;return TRUE;}return FALSE;}
 }
 if(minimum!=WM_INPUT)return FALSE;
 if(!fake::queuedRawMessages)return FALSE;
 --fake::queuedRawMessages;++fake::peeked;message->message=WM_INPUT;message->wParam=RIM_INPUT;return TRUE;
}
inline BOOL TranslateMessage(const MSG*){return TRUE;}inline LRESULT DispatchMessageW(const MSG* message){if(fake::streamRawMessages&&message->message==WM_TIMER){++fake::streamTimerDispatches;fake::streamRemainingAtControl=boundary::rawBufferCount;}return 0;}
HANDLE CreateEventW(LPVOID,BOOL,BOOL,const wchar_t*);
inline BOOL GetClassInfoExW(HINSTANCE,const wchar_t*,WNDCLASSEXW*){return FALSE;}
inline BOOL UnregisterClassW(const wchar_t*,HINSTANCE){++fake::classUnregisters;return TRUE;}inline BOOL KillTimer(HWND,UINT_PTR){return TRUE;}
HANDLE CreateThread(LPVOID,std::size_t,DWORD(*)(LPVOID),LPVOID,DWORD,DWORD*);
BOOL CloseHandle(HANDLE);DWORD WaitForSingleObject(HANDLE,DWORD);HANDLE CreateMutexW(LPVOID,BOOL,const wchar_t*);BOOL ReleaseMutex(HANDLE);
void AcquireSRWLockExclusive(SRWLOCK*);void ReleaseSRWLockExclusive(SRWLOCK*);
BOOL SleepConditionVariableSRW(CONDITION_VARIABLE*,SRWLOCK*,DWORD,ULONG);void WakeAllConditionVariable(CONDITION_VARIABLE*);
ULONGLONG GetTickCount64();void Sleep(DWORD);
template<typename... A> int swprintf_s(wchar_t* out,std::size_t capacity,const wchar_t* fmt,A... args){
#ifdef _MSC_VER
 return ::_snwprintf_s(out,capacity,_TRUNCATE,fmt,args...);
#else
 return std::swprintf(out,capacity,fmt,args...);
#endif
}
template<std::size_t N,typename... A> int swprintf_s(wchar_t(&out)[N],const wchar_t* fmt,A... args){return swprintf_s(static_cast<wchar_t*>(out),N,fmt,args...);}
inline DWORD GetModuleFileNameW(HMODULE,wchar_t* out,DWORD cap){const auto n=std::wcslen(fake::modulePath);if(n>=cap)return cap;std::wmemcpy(out,fake::modulePath,n+1);return static_cast<DWORD>(n);}
inline HANDLE CreateFileW(const wchar_t*,DWORD access,DWORD,LPVOID,DWORD,DWORD,HANDLE){if(fake::fileAccessDenied){fake::lastError=5;return INVALID_HANDLE_VALUE;}if(access==GENERIC_WRITE)return reinterpret_cast<HANDLE>(11);if(!fake::fileExists){fake::lastError=ERROR_FILE_NOT_FOUND;return INVALID_HANDLE_VALUE;}return reinterpret_cast<HANDLE>(10);}
inline BOOL GetFileSizeEx(HANDLE,LARGE_INTEGER* size){size->QuadPart=fake::fileLength;return TRUE;}
inline BOOL ReadFile(HANDLE,LPVOID out,DWORD size,DWORD* read,LPVOID){*read=fake::shortRead&&size?size-1:size;std::memcpy(out,fake::fileData,*read);return TRUE;}
inline BOOL WriteFile(HANDLE,const void*,DWORD size,DWORD* written,LPVOID){++fake::fileWrites;*written=size;return TRUE;}
inline DWORD GetTempPathW(DWORD cap,wchar_t* out){constexpr wchar_t s[]=L"C:\\Temp\\";if(cap<9)return 0;std::wmemcpy(out,s,9);return 8;}
inline void OutputDebugStringA(const char*){}inline FARPROC GetProcAddress(HMODULE,const char* name){return boundary::resolver?boundary::resolver(name):(fake::exportFailure?nullptr:fake::exportFunction);}
inline HMODULE LoadLibraryW(const wchar_t*){++fake::loadCalls;return fake::loadFailure?nullptr:reinterpret_cast<HMODULE>(55);}
inline BOOL FreeLibrary(HMODULE){++fake::freeCalls;return TRUE;}
inline BOOL GetModuleHandleExW(DWORD,const wchar_t*,HMODULE* out){*out=reinterpret_cast<HMODULE>(1);return fake::pinFailure?FALSE:TRUE;}
