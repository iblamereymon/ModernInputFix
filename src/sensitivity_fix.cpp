#include "sensitivity_fix.h"
#include "camera_sensitivity.h"
#include "logger.h"
#include "patch_transaction.h"
#include <atomic>
#include <cmath>
#include <limits>
namespace mif {
namespace {
Settings options;
std::atomic<SensitivityState> state{SensitivityState::Disabled};
std::atomic<unsigned> coverage[5]{};
} // namespace
namespace detail {
bool CalculateSensitivityTargets(const Settings &s, double x, double y, bool already,
                                 double verticalScale, SensitivityTargets &result) noexcept {
    if (!std::isfinite(x) || !std::isfinite(y) || x < 0 || y < 0 ||
        !std::isfinite(s.sensitivityX) || !std::isfinite(s.sensitivityY) || s.sensitivityX < 0.01 ||
        s.sensitivityX > 10 || s.sensitivityY < 0.01 || s.sensitivityY > 10)
        return false;
    const double vertical = s.fixAxisImbalance || already ? x : y;
    const SensitivityTargets next{
        x * s.sensitivityX,
        vertical * ((s.linkAxes ? s.sensitivityX : s.sensitivityY) * verticalScale)};
    const auto fitsCell = [](double source, double target) noexcept {
        if (!std::isfinite(target) || target > (std::numeric_limits<float>::max)())
            return false;
        // Explicit zero is valid; a positive source must survive publication.
        // Float subnormals are accepted when conversion retains a nonzero value.
        return source == 0 || static_cast<float>(target) > 0;
    };
    if (!fitsCell(x, next.x) || !fitsCell(vertical, next.y))
        return false;
    result = next;
    return true;
}
} // namespace detail
bool CalculateSensitivity(const Settings &s, double x, double y, bool already,
                          SensitivityTargets &result) noexcept {
    return detail::CalculateSensitivityTargets(s, x, y, already, 1.0, result);
}
SensitivityRefresh SensitivityTracker::Refresh(const Settings& s,double x,double y,bool already,SensitivityTargets& output) noexcept {
    if(valid_&&x==x_&&y==y_&&already==already_&&s.fixAxisImbalance==fix_&&s.linkAxes==linked_&&s.sensitivityX==multX_&&s.sensitivityY==multY_){output=targets_;return SensitivityRefresh::Unchanged;}
    SensitivityTargets next;
    if(!CalculateSensitivity(s,x,y,already,next))return SensitivityRefresh::Invalid;
    x_=x;y_=y;already_=already;fix_=s.fixAxisImbalance;linked_=s.linkAxes;multX_=s.sensitivityX;multY_=s.sensitivityY;targets_=next;valid_=true;
    output=next;return SensitivityRefresh::Changed;
}
SensitivityState CurrentSensitivityState() noexcept {
    return state.load(std::memory_order_acquire);
}
unsigned CurrentCameraCoverage(unsigned routine) noexcept {
    return routine<5?coverage[routine].load(std::memory_order_acquire):0;
}
} // namespace mif
#if defined(_WIN32) && !defined(MIF_HOST_TESTING)
#include <windows.h>
#include <tlhelp32.h>
#include "thread_freeze.h"
#include "camera_site_lifecycle.h"
#include <array>
#include <cstdint>
#include <cstring>
namespace mif {
namespace {
constexpr std::uintptr_t horizontalAddress = 0xB6EC1C, verticalAddress = 0xB6EC18;
// Fixed 1.0 US camera read operands, documented by the ThirteenAG/SilentPatch fix.
using CameraSite=CameraSiteLifecycle;
std::array<CameraSite,5> sites{};
static_assert(sizeof(std::atomic<float>)==sizeof(float) && std::atomic<float>::is_always_lock_free,
              "x86 native float cells");
bool dynamic=false;
float previousHorizontal = 0, previousVertical = 0;
bool referenceValid = false;
float originalHorizontal=0,originalVertical=0;
SRWLOCK sensitivityLock = SRWLOCK_INIT;
struct Lock {
    explicit Lock(bool tryOnly=false) {
        if(tryOnly)owned=TryAcquireSRWLockExclusive(&sensitivityLock)!=FALSE;
        else AcquireSRWLockExclusive(&sensitivityLock);
    }
    ~Lock() { if(owned)ReleaseSRWLockExclusive(&sensitivityLock); }
    bool owned=true;
};
bool nativeHandover=false;
bool referencesUnavailable=false; // A failed live reference read retires every Raw camera site.
ULONGLONG nextTimerAdmission=0; // Retry allocation failures off device poll cadence.
bool maintenanceScheduled=false; // Protected by sensitivityLock, including the first arm.
// Only the scheduling owner uses these. The module and timer live for the process.
PTP_TIMER maintenanceTimer=nullptr;
constexpr unsigned firstMaintenanceDelay=25,maxMaintenanceDelay=500;
unsigned maintenanceDelay=firstMaintenanceDelay;
bool Read(std::uintptr_t address, void *output, std::size_t bytes, bool executable = false) {
    MEMORY_BASIC_INFORMATION memory{};
    if (!VirtualQuery(reinterpret_cast<const void *>(address), &memory, sizeof(memory)) ||
        memory.State != MEM_COMMIT || (memory.Protect & (PAGE_GUARD | PAGE_NOACCESS)))
        return false;
    const auto begin = reinterpret_cast<std::uintptr_t>(memory.BaseAddress);
    if (address < begin || bytes > memory.RegionSize || address - begin > memory.RegionSize - bytes)
        return false;
    if (executable && !(memory.Protect & (PAGE_EXECUTE | PAGE_EXECUTE_READ |
                                          PAGE_EXECUTE_READWRITE | PAGE_EXECUTE_WRITECOPY)))
        return false;
    SIZE_T copied = 0;
    return ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<const void *>(address), output,
                             bytes, &copied) &&
           copied == bytes;
}
class ThreadPause {
    ThreadFreezeLock coordination_{0};
    std::array<HANDLE, 256> threads_{};
    std::size_t count_ = 0, paused_ = 0;
    bool valid_ = false;

  public:
    ThreadPause(const ThreadPause &) = delete;
    ThreadPause &operator=(const ThreadPause &) = delete;
    ThreadPause() {
        if (!coordination_.owns_lock()) {
            Record(Event::SensitivityFailure,coordination_.failure_code());
            return;
        }
        const HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        if (snapshot == INVALID_HANDLE_VALUE)
            return;
        THREADENTRY32 entry{};
        entry.dwSize = sizeof(entry);
        bool ok = Thread32First(snapshot, &entry) != FALSE;
        if (ok)
            do {
                if (entry.th32OwnerProcessID != GetCurrentProcessId() ||
                    entry.th32ThreadID == GetCurrentThreadId())
                    continue;
                if (count_ == threads_.size()) {
                    ok = false;
                    break;
                }
                const HANDLE thread = OpenThread(THREAD_SUSPEND_RESUME, FALSE, entry.th32ThreadID);
                if (!thread) {
                    ok = false;
                    break;
                }
                threads_[count_++] = thread;
            } while (Thread32Next(snapshot, &entry));
        if (ok && GetLastError() != ERROR_NO_MORE_FILES)
            ok = false;
        if (!CloseHandle(snapshot))
            ok = false;
        if (!ok)
            return;
        for (; paused_ < count_; ++paused_)
            if (SuspendThread(threads_[paused_]) == static_cast<DWORD>(-1))
                return;
        valid_ = true;
    }
    bool Valid() const { return valid_; }
    ~ThreadPause() {
        for (std::size_t i = 0; i < paused_; ++i)
            if (ResumeThread(threads_[i]) == static_cast<DWORD>(-1))
                Record(Event::SensitivityFailure, GetLastError());
        for (std::size_t i = 0; i < count_; ++i)
            if (!CloseHandle(threads_[i]))
                Record(Event::CleanupFailed, GetLastError());
    }
};
bool ReadCameraMemory(void*,std::uintptr_t address,void* output,std::size_t bytes,bool executable) {
    return Read(address,output,bytes,executable);
}
bool AnalyzeSite(std::size_t index,CameraOperandPlan& plan,CameraPath& path) {
    return AnalyzeCameraSite(index,nullptr,ReadCameraMemory,nullptr,plan,path);
}
enum class RetirementGeometry { Foreign, Unavailable, Scalar };
RetirementGeometry ObserveRetirementGeometry(const CameraRoutine& routine,const PatchWord& word) {
    std::array<unsigned char,4096> code;
    if(word.address<routine.entry+2||word.address-routine.entry>code.size()-4)
        return RetirementGeometry::Foreign;
    const auto opcodeOffset=word.address-routine.entry-2;
    const auto bytes=opcodeOffset+6;
    if(!Read(routine.entry,code.data(),bytes,true))return RetirementGeometry::Unavailable;
    std::uint16_t opcode=0;std::memcpy(&opcode,code.data()+opcodeOffset,2);
    // These two unprefixed opcodes encode exactly six bytes. Prove the start
    // from the live routine entry before treating the DWORD as a scalar.
    if(opcode!=word.opcode||(opcode!=0x05D9&&opcode!=0x0DD8)||
       !CameraRetirementEntry(code.data(),bytes)||
       !CameraInstructionBoundary(code.data(),bytes,opcodeOffset))return RetirementGeometry::Foreign;
    return RetirementGeometry::Scalar;
}
PatchResult Commit(void*,CameraSite& site,bool restore) {
    ThreadPause pause;
    if(!pause.Valid()){
        site.retryable=restore;
        PatchResult result;result.residualOwned=restore;return result;
    }
    // Installation requires a current contract under the existing thread pause.
    if(!restore){
        PatchResult rejected;rejected.conflict=true;rejected.residualOwned=false;
        CameraOperandPlan current;CameraPath path=CameraPath::ScalarOnly;
        if(!AnalyzeSite(site.index,current,path) || path!=site.path ||
           current.externalScalar!=site.externalScalar)return rejected;
        const auto expectedFirst=(dynamic || site.path!=CameraPath::ScalarOnly)?
            current.horizontal:cameraRoutines[site.index].verticalOperand;
        if(site.words[0].address!=expectedFirst)return rejected;
    }
    unsigned scalar=0,unavailable=0;
    if(restore)for(std::size_t i=0;i<site.count;++i){
        const auto geometry=ObserveRetirementGeometry(cameraRoutines[site.index],site.words[i]);
        if(geometry==RetirementGeometry::Scalar)scalar|=1u<<i;
        if(geometry==RetirementGeometry::Unavailable)unavailable|=1u<<i;
    }
    const PatchMemory memory{&scalar,
        [](void*, const PatchWord& w, std::uint32_t& value, std::uint16_t& opcode){
            unsigned char instruction[6]{};
            if(!Read(w.address-2,instruction,6,true))return false;
            std::memcpy(&opcode,instruction,2);std::memcpy(&value,instruction+2,4);return true;
        },
        [](void*, std::uintptr_t address, bool enable, std::uint32_t& protection){
            DWORD old=0;const bool ok=VirtualProtect(reinterpret_cast<void*>(address),4,enable?PAGE_EXECUTE_READWRITE:static_cast<DWORD>(protection),&old)!=FALSE;
            if(ok&&enable)protection=old;
            if(!ok)Record(Event::SensitivityFailure,GetLastError());
            return ok;
        },
        [](void*,std::uintptr_t address,std::uint32_t value){
            SIZE_T bytes=0;const bool ok=WriteProcessMemory(GetCurrentProcess(),reinterpret_cast<void*>(address),&value,4,&bytes)!=FALSE&&bytes==4;
            if(!ok)Record(Event::SensitivityFailure,GetLastError());
            return ok;
        },
        [](void*){const bool ok=FlushInstructionCache(GetCurrentProcess(),nullptr,0)!=FALSE;if(!ok)Record(Event::SensitivityFailure,GetLastError());return ok;},
        restore?+[](void* context,std::size_t index){return (*static_cast<const unsigned*>(context)&(1u<<index))!=0;}:nullptr};
    const auto result=CommitPatchWords(site.words.data(),site.count,restore,memory,
                                       site.protectionFailed?0:site.rollbackUncertain);
    if(restore){
        auto uncertainty=site.rollbackUncertain|result.rollbackUncertain;
        const bool protectionAccounted=!site.protectionFailed&&result.protectionRestored;
        if(protectionAccounted&&result.flushVerified)uncertainty&=~(result.originalWords&~result.rollbackUncertain);
        site.retryable=result.unreadableWords||(result.ownedWords&(scalar|unavailable))||
            (protectionAccounted&&(uncertainty&(result.originalWords|unavailable)));
    }
    return result;
}
bool ReadReferences(float& x,float& y) {
    // The adjacent game cells are sampled with one API call. They remain untouched.
    float values[2]{};
    if(!Read(verticalAddress,values,sizeof(values)))return false;
    y=values[0];x=values[1];return true;
}
bool ResolveSite(std::size_t index) {
    auto& site=sites[index];
    site.validation.valid=false;
    site.index=index;
    const auto address=cameraRoutines[index].verticalOperand;
    CameraOperandPlan plan;
    if(!AnalyzeSite(index,plan,site.path))return false;
    site.externalScalar=plan.externalScalar;
    SensitivityTargets targets;
    if(!CalculateCameraSensitivity(options,originalHorizontal,originalVertical,site.externalScalar,site.path,targets))return false;
    site.horizontal.store(static_cast<float>(targets.x),std::memory_order_relaxed);
    site.vertical.store(static_cast<float>(targets.y),std::memory_order_relaxed);
    const bool useCells=dynamic || site.path!=CameraPath::ScalarOnly;
    if(useCells){
        site.words[site.count++]={plan.horizontal,static_cast<std::uint32_t>(horizontalAddress),
            static_cast<std::uint32_t>(reinterpret_cast<std::uintptr_t>(&site.horizontal)),plan.horizontalOpcode};
    }
    const auto source=site.externalScalar?horizontalAddress:verticalAddress;
    const auto destination=useCells?reinterpret_cast<std::uintptr_t>(&site.vertical):(options.fixAxisImbalance?horizontalAddress:source);
    if(destination!=source)site.words[site.count++]={address,static_cast<std::uint32_t>(source),static_cast<std::uint32_t>(destination),plan.verticalOpcode};
    return true;
}
bool BuildPlan() {
    referenceValid = false;
    if(!ReadReferences(originalHorizontal,originalVertical))return false;
    dynamic=options.sensitivityX!=1.0 || (options.linkAxes?options.sensitivityX:options.sensitivityY)!=1.0 || !options.preserveGameSensitivity;
    bool any=false,failed=false;
    for(std::size_t index=0;index<sites.size();++index){
        auto& site=sites[index];
        if(!ResolveSite(index)){
            coverage[index].store(CameraConflict,std::memory_order_release);
            failed=true;Record(Event::CameraPathRejected,static_cast<unsigned>(index));continue;
        }
        if(site.count){
            const auto result=Commit(nullptr,site,false);
            if(!result.Complete()){
                RememberCameraRollback(site,result);
                // Incomplete rollback can outlive an exact operand match.
                if(site.degraded)RetireCameraSite(site,Commit,nullptr);
                coverage[index].store(site.degraded?CameraDegraded:CameraConflict,std::memory_order_release);
                failed=true;Record(Event::CameraPathRejected,static_cast<unsigned>(index));continue;
            }
        }
        site.active=true;any=true;
        const unsigned flags=(site.path==CameraPath::ScalarOnly?CameraScalarOnly:
            (CameraTemporalNative|CameraProjectionNative|CameraExperimental|
             (options.fixAxisImbalance?CameraAngularNormalized:CameraScalarOnly))) |
             (site.externalScalar?CameraExternalScalar:0u);
        coverage[index].store(flags,std::memory_order_release);
        Record(Event::CameraPathActive,(static_cast<unsigned>(index)<<16)|static_cast<unsigned>(site.path));
    }
    bool ownedDegraded=false;for(const auto& site:sites)ownedDegraded=ownedDegraded||site.degraded;
    state=ownedDegraded?SensitivityState::Degraded:
        any?(failed?SensitivityState::Degraded:SensitivityState::Active):SensitivityState::Conflict;
    return any;
}
bool RestoreSites(bool retryOnly=false){
    bool complete=true;
    for(auto& site:sites){
        if(!(site.active||site.degraded))continue;
        if(retryOnly&&!site.retryable){complete=false;continue;}
        const bool clean=RetireCameraSite(site,Commit,nullptr);
        coverage[site.index].store(clean?CameraSuspended:CameraDegraded,std::memory_order_release);
        complete=complete&&clean;
    }
    return complete;
}
bool TimerAdmissionCoolingDown() {
    return nextTimerAdmission && GetTickCount64()<nextTimerAdmission;
}
bool HasRetryableRetirement() {
    for(const auto& site:sites)if(site.degraded&&site.retryable)return true;
    return false;
}
bool RetireForHandover(bool retryOnly){
    const auto outcome=RestoreSites(retryOnly)?SensitivityState::Suspended:SensitivityState::Degraded;
    state.store(outcome,std::memory_order_release);
    Record(Event::SensitivityState,static_cast<unsigned>(outcome));
    return HasRetryableRetirement();
}
void ArmMaintenance(PTP_TIMER timer){
    // Negative FILETIME is relative in 100 ns units. One shot, no periodic queue.
    const auto ticks=std::uint64_t{0}-static_cast<std::uint64_t>(maintenanceDelay)*10000u;
    FILETIME due{static_cast<DWORD>(ticks),static_cast<DWORD>(ticks>>32)};
    SetThreadpoolTimer(timer,&due,0,0);
}
void PublishRuntimeState(SensitivityState emptyState) {
    bool any=false,rejected=false,residual=false;
    for(const auto& site:sites){
        any=any||site.active;residual=residual||site.degraded;
        rejected=rejected||coverage[site.index].load(std::memory_order_relaxed)==CameraConflict;
    }
    state=residual?SensitivityState::Degraded:
        any?(rejected?SensitivityState::Degraded:SensitivityState::Active):
        rejected?SensitivityState::Conflict:emptyState;
}
// A local validation failure revokes just that routine. Reuse the same bounded
// maintenance worker as native handover, but never suspend a healthy Raw site.
bool RetryLocalRetirements() {
    if(referencesUnavailable){
        state=RestoreSites(true)?SensitivityState::Unavailable:SensitivityState::Degraded;
        return HasRetryableRetirement();
    }
    for(auto& site:sites){
        if(site.active||!site.degraded||!site.retryable)continue;
        const bool clean=RetireCameraSite(site,Commit,nullptr);
        coverage[site.index].store(clean?CameraConflict:CameraDegraded,std::memory_order_release);
    }
    PublishRuntimeState(SensitivityState::Unavailable);
    return HasRetryableRetirement();
}
void CALLBACK MaintainRetirements(PTP_CALLBACK_INSTANCE,void*,PTP_TIMER timer){
    {
        Lock lock(true);
        if(lock.owned&&!(nativeHandover?RetireForHandover(true):RetryLocalRetirements())){
            maintenanceScheduled=false;
            return;
        }
    }
    maintenanceDelay=maintenanceDelay<maxMaintenanceDelay/2?maintenanceDelay*2:maxMaintenanceDelay;
    ArmMaintenance(timer);
}
void ScheduleMaintenance(){
    // The reservation is already published. Allocate lazily, outside both
    // locks, and reuse this timer for the lifetime of the pinned module.
    if(!maintenanceTimer)maintenanceTimer=CreateThreadpoolTimer(MaintainRetirements,nullptr,nullptr);
    if(!maintenanceTimer){
        const auto error=GetLastError();
        Lock lock;
        nextTimerAdmission=GetTickCount64()+maxMaintenanceDelay;
        maintenanceScheduled=false;
        Record(Event::SensitivityFailure,error);
        return;
    }
    maintenanceDelay=firstMaintenanceDelay;
    ArmMaintenance(maintenanceTimer);
}
} // namespace
void ConfigureSensitivity(const Settings& s) noexcept {
    Lock lock;
    if(nativeHandover||referencesUnavailable)return;
    options=s;
    const auto configured=s.enabled&&s.rawInput&&s.sensitivity?SensitivityState::Pending:SensitivityState::Disabled;
    state.store(configured,std::memory_order_release);
    Record(Event::SensitivityState,static_cast<unsigned>(configured));
}
namespace {
void UpdateSensitivityLocked() {
    if(referencesUnavailable)return;
    if(state==SensitivityState::Pending){
        if(!BuildPlan() && state==SensitivityState::Pending)state=SensitivityState::Unavailable;
        Record(Event::SensitivityState,static_cast<unsigned>(state.load()));
    }
    if(state!=SensitivityState::Active && state!=SensitivityState::Degraded)return;
    float x=originalHorizontal,y=originalVertical;
    if(options.preserveGameSensitivity && !ReadReferences(x,y)){
        referencesUnavailable=true;
        state=RestoreSites()?SensitivityState::Unavailable:SensitivityState::Degraded;
        Record(Event::SensitivityFailure,ERROR_INVALID_DATA);return;
    }
    // Ownership, opcode, ordered flow and referenced coefficients are checked
    // on every update, including unchanged source references. Canonicalization
    // happens only in the private observation; foreign code is never rewritten.
    for(auto& site:sites){
        if(!site.active)continue;
        if(!RevalidateCameraSite(site,ReadCameraMemory,nullptr,Commit,nullptr)){
            coverage[site.index].store(site.degraded?CameraDegraded:CameraConflict,std::memory_order_release);
            Record(Event::CameraPathRejected,static_cast<unsigned>(site.index));
        }
    }
    PublishRuntimeState(SensitivityState::Unavailable);
    if(referenceValid && x == previousHorizontal && y == previousVertical)return;
    // Invalid final targets retire only the affected routine. Other sites keep
    // their independently validated targets and process-lifetime cells.
    for(auto& site:sites){
        if(!site.active)continue;
        if(!RefreshCameraSite(site,options,x,y,Commit,nullptr)){
            coverage[site.index].store(site.degraded?CameraDegraded:CameraConflict,std::memory_order_release);
            Record(Event::SensitivityFailure,ERROR_INVALID_DATA);
        }
    }
    PublishRuntimeState(SensitivityState::Unavailable);
    previousHorizontal=x;previousVertical=y;referenceValid=true;
}
} // namespace
void UpdateSensitivity() noexcept {
    const auto first=state.load(std::memory_order_acquire);
    if(first==SensitivityState::Disabled || first==SensitivityState::Suspended ||
       first==SensitivityState::Conflict || first==SensitivityState::Unavailable)return;
    {
        Lock lock;
        if(nativeHandover)return;
        UpdateSensitivityLocked();
        if(state!=SensitivityState::Degraded||maintenanceScheduled||!HasRetryableRetirement())return;
        if(TimerAdmissionCoolingDown())return;
        maintenanceScheduled=true;
    }
    ScheduleMaintenance();
}
void SuspendDynamicSensitivity() noexcept {
    {
        Lock lock;
        const bool firstHandover=!nativeHandover;
        nativeHandover=true;
        const auto current=state.load(std::memory_order_relaxed);
        if(current==SensitivityState::Disabled||current==SensitivityState::Suspended)return;
        if(!firstHandover && (maintenanceScheduled||TimerAdmissionCoolingDown()))return;
        // A local retry may already own the timer. Still retire active sites
        // immediately on the first handover; do not start a second timer.
        if(!RetireForHandover(false)||maintenanceScheduled)return;
        maintenanceScheduled=true;
    }
    ScheduleMaintenance();
}
} // namespace mif
#else
namespace mif {
namespace { std::atomic<bool> nativeHandover{false}; }
void ConfigureSensitivity(const Settings& s) noexcept {
    if(nativeHandover)return;
    options=s;
    const auto configured=s.enabled&&s.rawInput&&s.sensitivity?SensitivityState::Pending:SensitivityState::Disabled;
    state.store(configured,std::memory_order_release);
    Record(Event::SensitivityState,static_cast<unsigned>(configured));
}
void UpdateSensitivity() noexcept {
    if (state == SensitivityState::Pending)
        state = SensitivityState::Unavailable;
}
void SuspendDynamicSensitivity() noexcept {
    nativeHandover=true;
    if (state != SensitivityState::Disabled)
        state = SensitivityState::Suspended;
}
} // namespace mif
#endif
