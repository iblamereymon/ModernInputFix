#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include "raw_input.h"
#include "logger.h"
namespace mif {
// Observational read-only snapshots at DirectInput delivery, not post-camera hooks.
// Fixed 1.0 US field facts from Plugin-SDK CCamera/CCam/CTimer/CDraw.
struct CameraState {unsigned index=0,mode=0;float yaw=0,pitch=0,fov=0,aspect=0,timeStep=0;};
using CameraRead=bool(*)(std::uintptr_t,void*,std::size_t,void*) noexcept;
inline bool ReadCameraState(CameraRead read,void* context,CameraState& output) noexcept {
    if(!read)return false;
    constexpr std::uintptr_t camera=0xB6F028;
    std::uint8_t index=0,after=0;
    std::array<unsigned char,0xC0> cam{};
    CameraState next;
    if(!read(camera+0x59,&index,1,context)||index>=3||
       !read(camera+0x174+static_cast<std::uintptr_t>(index)*0x238,cam.data(),cam.size(),context)||
       !read(0xC3EFA4,&next.aspect,4,context)||!read(0xB7CB5C,&next.timeStep,4,context)||
       !read(camera+0x59,&after,1,context)||after!=index)return false;
    std::uint16_t mode=0;std::memcpy(&mode,cam.data()+0xC,2);next.mode=mode;next.index=index;
    std::memcpy(&next.pitch,cam.data()+0xAC,4);std::memcpy(&next.fov,cam.data()+0xB4,4);std::memcpy(&next.yaw,cam.data()+0xBC,4);
    if(!std::isfinite(next.yaw)||!std::isfinite(next.pitch)||!std::isfinite(next.fov)||
       !std::isfinite(next.aspect)||!std::isfinite(next.timeStep)||next.fov<=0||next.fov>=180||
       next.aspect<.1f||next.aspect>16||next.timeStep<0||next.timeStep>10000)return false;
    output=next;return true;
}
struct CameraTrace {LONGLONG qpc=0;unsigned consumer=0;LONG x=0,y=0;CameraState camera;std::uint64_t sequence=0;};
inline SRWLOCK cameraTraceLock=SRWLOCK_INIT;
inline std::array<CameraTrace,1024> cameraTraces{};
inline std::size_t cameraTraceHead=0,cameraTraceCount=0;
inline std::uint64_t cameraTraceSequence=0;
inline void QueueCameraTrace(const CameraTrace& trace) noexcept {
    AcquireSRWLockExclusive(&cameraTraceLock);
    if(cameraTraceCount<cameraTraces.size()){
        auto& target=cameraTraces[(cameraTraceHead+cameraTraceCount)%cameraTraces.size()];
        target=trace;target.sequence=++cameraTraceSequence;++cameraTraceCount;
    }else Record(Event::CameraTraceDropped);
    ReleaseSRWLockExclusive(&cameraTraceLock);
}
inline std::size_t DrainCameraTraces(CameraTrace* output,std::size_t capacity) noexcept {
    if(!output)return 0;
    AcquireSRWLockExclusive(&cameraTraceLock);
    const auto n=cameraTraceCount<capacity?cameraTraceCount:capacity;
    for(std::size_t i=0;i<n;++i)output[i]=cameraTraces[(cameraTraceHead+i)%cameraTraces.size()];
    cameraTraceHead=(cameraTraceHead+n)%cameraTraces.size();cameraTraceCount-=n;
    ReleaseSRWLockExclusive(&cameraTraceLock);return n;
}
inline void CaptureCameraTrace(unsigned consumer,const MouseSample& sample,CameraRead read,void* context) noexcept {
    if(!CameraSamplesEnabled())return;
    CameraTrace trace;LARGE_INTEGER now{};
    if(!QueryPerformanceCounter(&now)||!ReadCameraState(read,context,trace.camera)){
        if(CameraSamplesEnabled())Record(Event::CameraProbeFailed);
        return;
    }
    trace.qpc=now.QuadPart;trace.consumer=consumer;trace.x=sample.x;trace.y=sample.y;
    if(CameraSamplesEnabled())QueueCameraTrace(trace);
}
#if defined(_WIN32) && !defined(MIF_HOST_TESTING)
inline bool NativeCameraRead(std::uintptr_t address,void* data,std::size_t bytes,void*) noexcept {
    SIZE_T copied=0;
    return ReadProcessMemory(GetCurrentProcess(),reinterpret_cast<const void*>(address),data,bytes,&copied)&&copied==bytes;
}
inline void CaptureCameraTrace(unsigned consumer,const MouseSample& sample) noexcept {
    CaptureCameraTrace(consumer,sample,NativeCameraRead,nullptr);
}
#else
inline void CaptureCameraTrace(unsigned,const MouseSample&) noexcept {}
#endif
} // namespace mif
