#include <windows.h>
#include <tlhelp32.h>
#include "camera_flow_contract.h"
#include "camera_010_fixtures.h"
#include "logger.h"
#include "thread_freeze.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>

struct CameraTestTimer {
    PTP_TIMER_CALLBACK callback = nullptr;
    void* context = nullptr;
    std::uint64_t deadline = 0;
};

namespace {
constexpr std::uintptr_t H = 0xB6EC1C, V = 0xB6EC18;
constexpr std::uintptr_t firstH = 0x50F03C;
constexpr std::uintptr_t firstV = 0x50F048;
constexpr std::uintptr_t m16H = 0x510C1C;
constexpr std::uintptr_t m16V = 0x510C28;
constexpr std::uintptr_t aimV = 0x52228E;
constexpr std::uintptr_t aimH = 0x5222A0;
constexpr std::uint32_t intermediate = 0x00B6AB1C;
unsigned failures = 0;
void Check(bool condition, const char* name) {
    if (!condition) {
        ++failures;
        std::fprintf(stderr, "FAIL: %s\n", name);
    }
}

struct Region {
    std::uintptr_t start;
    unsigned char* data;
    std::size_t size;
    DWORD protection;
};
std::array<std::array<unsigned char, 4096>, 5> code;
std::array<float, 2> references{{.0015f, .0025f}};
std::array<float, 6> coefficients{{-3, 4, .0125f, -2.5f, 3, 0}};
std::array<Region, 12> regions{};
Region* Find(std::uintptr_t address, std::size_t count) {
    for (auto& region : regions) {
        if (address >= region.start && count <= region.size &&
            address - region.start <= region.size - count) return &region;
    }
    return nullptr;
}
unsigned char* At(std::uintptr_t address) {
    const auto* region = Find(address, 1);
    if (!region) std::abort();
    return region->data + address - region->start;
}
std::uint32_t Word(std::uintptr_t address) {
    std::uint32_t value = 0;
    std::memcpy(&value, At(address), sizeof(value));
    return value;
}
void Store(std::uintptr_t address, std::uint32_t value) {
    std::memcpy(At(address), &value, sizeof(value));
}
void Populate() {
    for (unsigned i = 0; i < 5; ++i) {
        code[i] = camera010::Fixture(i);
        regions[i] = {mif::cameraRoutines[i].entry, code[i].data(), code[i].size(), PAGE_EXECUTE_READ};
    }
    // The real routines share sections, whereas these observations are private arrays.
    regions[0].size = mif::cameraRoutines[1].entry - regions[0].start;
    regions[1].size = mif::cameraRoutines[2].entry - regions[1].start;
    regions[2].size = 4096;
    constexpr std::uintptr_t addresses[]{0x859024, 0x858B90, 0x85A5C4, 0x8631B0, 0x858B3C, 0x858B50};
    for (unsigned i = 0; i < 6; ++i) {
        regions[i + 5] = {addresses[i], reinterpret_cast<unsigned char*>(&coefficients[i]), 4, PAGE_READWRITE};
    }
    regions[11] = {V, reinterpret_cast<unsigned char*>(references.data()), 8, PAGE_READWRITE};
}

int blockedFlushes = 0;
bool partialInstall = false, partialRetirement = false, failProtectionRestore = false;
unsigned firstHWrites = 0;
bool freezeBusy = false, freezeOwned = false, peerSuspended = false;
bool lockHeld = false, callbackBusyLock = false, denyTimer = false;
unsigned freezeAttempts = 0, schedules = 0, timerCreates = 0;
std::uint64_t now = 0;
CameraTestTimer timer;

void Advance(std::uint64_t milliseconds) {
    now += milliseconds;
    if (timer.deadline && timer.deadline <= now) {
        timer.deadline = 0;
        timer.callback(nullptr, timer.context, &timer);
    }
}
unsigned Coverage(unsigned index) { return mif::CurrentCameraCoverage(index); }
void Begin(bool scalarOnly = false) {
    Populate();
    if (scalarOnly) coefficients[0] = -2;
    mif::Settings settings;
    settings.sensitivity = true;
    mif::ConfigureSensitivity(settings);
    mif::UpdateSensitivity();
}
void FlushUncertainty() {
    blockedFlushes = 3; // Install flush, rollback flush, and attempted immediate cleanup flush.
    Begin();
    Check(Word(firstH) == H && Word(firstV) == V, "flush failure leaves original operand bytes");
    Check(Coverage(0) == mif::CameraDegraded, "original bytes alone cannot clear incomplete rollback");
    Check(firstHWrites == 2, "rollback flush failure does not write an original operand a third time");
    mif::SuspendDynamicSensitivity();
    Check(mif::CurrentSensitivityState() == mif::SensitivityState::Suspended,
          "fresh original geometry and cache flush discharge rollback uncertainty");
    Check(firstHWrites == 2, "a successful verification flush needs no operand write");
}
void InexactWord(bool duringRetirement) {
    partialInstall = !duringRetirement;
    Begin();
    partialRetirement = duringRetirement;
    if (duringRetirement) mif::SuspendDynamicSensitivity();
    Check(Word(firstH) == intermediate, "short store and failed rollback leave a readable intermediate DWORD");
    Check(Coverage(0) == mif::CameraDegraded, "no exact owned cell is insufficient to declare clean rollback");
    if (duringRetirement) {
        Advance(1000);
        Check(Word(firstV) == V, "a scheduled retry restores the untouched exact-after sibling");
    }
    mif::SuspendDynamicSensitivity();
    Check(Coverage(0) == mif::CameraDegraded && mif::CurrentSensitivityState() == mif::SensitivityState::Degraded,
          "retry must retain uncertain coverage while the intermediate DWORD survives");
    Check(Word(firstH) == intermediate, "the intermediate DWORD survives repeated retirement");
    Check(!timer.deadline, "ambiguous foreign bytes alone do not schedule further freezes");
    Store(firstH, static_cast<std::uint32_t>(H));
    const auto writes = firstHWrites;
    mif::SuspendDynamicSensitivity();
    Check(mif::CurrentSensitivityState() == mif::SensitivityState::Suspended && firstHWrites == writes,
          "fixture-owner repair allows cleanup without overwriting the repaired word");
}
void StickyProtection() {
    failProtectionRestore = true;
    Begin();
    Check(Coverage(0) == mif::CameraDegraded && Word(firstH) == H && Word(firstV) == V,
          "lost original protection remains degraded after both operands are restored");
    mif::SuspendDynamicSensitivity();
    Check(mif::CurrentSensitivityState() == mif::SensitivityState::Degraded && timerCreates == 0,
          "later protection calls cannot infer original protection; no futile timer is armed");
}
void ScalarOnlyFlushUncertainty() {
    blockedFlushes = 3;
    Begin(true);
    Check(Word(firstH) == H && Word(firstV) == V && firstHWrites == 0,
          "the scalar-only fault leaves its one original word and never writes horizontal");
    Check(Coverage(0) == mif::CameraDegraded, "single-word site retains failed rollback flush evidence");
    mif::SuspendDynamicSensitivity();
    Check(mif::CurrentSensitivityState() == mif::SensitivityState::Suspended,
          "single-word cleanup can prove the original instruction and flush");
}
void OriginalWordNeedsGeometry() {
    blockedFlushes = 3;
    Begin();
    *At(firstH - 6) = 0xb8;
    const auto writes = firstHWrites;
    mif::SuspendDynamicSensitivity();
    Check(Coverage(0) == mif::CameraDegraded && Word(firstH) == H,
          "original DWORD needs positive instruction geometry even if the cache can be flushed");
    const auto attempts = freezeAttempts;
    Advance(1000); // Drain the wake legitimately armed before the fixture lost its geometry.
    Check(!timer.deadline && attempts == freezeAttempts && Coverage(0) == mif::CameraDegraded,
          "permanent geometry uncertainty neither retries writes nor schedules new wakes");
    *At(firstH - 6) = 0xd9;
    mif::SuspendDynamicSensitivity();
    Check(mif::CurrentSensitivityState() == mif::SensitivityState::Suspended && firstHWrites == writes,
          "fixture-owned geometry repair resolves uncertainty without another operand store");
}
void DetouredEntry() {
    Begin();
    const auto h = Word(firstH), v = Word(firstV);
    // A trampoline-style PUSH imm32; RET entry looks linearly decodable all
    // the way to the old scalars but cannot establish their geometry.
    const unsigned char transfer[]{0x68, 0, 0, 0x60, 0, 0xc3};
    auto* entry = At(mif::cameraRoutines[0].entry);
    std::memcpy(entry, transfer, sizeof(transfer));
    mif::SuspendDynamicSensitivity();
    Check(Coverage(0) == mif::CameraDegraded && Word(firstH) == h && Word(firstV) == v,
          "a detoured entry cannot authorize writes to its previous scalar operands");
    Check(std::memcmp(entry, transfer, sizeof(transfer)) == 0 && Coverage(1) == mif::CameraSuspended,
          "handover preserves the detour and withdraws independently anchored routines");
}
void DetourBeforeActivation(bool installed) {
    if(installed)Begin();else Populate();
    const auto writes=firstHWrites;
    const unsigned char transfer[]{0x68,0,0,0x60,0,0xc3};
    auto* entry=At(mif::cameraRoutines[0].entry);
    std::memcpy(entry,transfer,sizeof(transfer));
    if(!installed){mif::Settings settings;settings.sensitivity=true;mif::ConfigureSensitivity(settings);}
    references[1]=.004f;
    mif::UpdateSensitivity();
    Check(firstHWrites==writes,"a preexisting or newly observed detour cannot authorize operand writes");
    Check(Coverage(0)==(installed?mif::CameraDegraded:mif::CameraConflict),
          "installation and active revalidation reject the same decoded entry transfer");
    Check(std::memcmp(entry,transfer,sizeof(transfer))==0 &&
          (Coverage(1)&mif::CameraAngularNormalized),"detour is preserved and unrelated routine remains active");
}
void Geometry(bool direct, bool verticalFirst) {
    Begin();
    const auto site = verticalFirst ? 4u : 2u;
    const auto word = verticalFirst ? aimV : m16H;
    const auto sibling = verticalFirst ? aimH : m16V;
    const auto siblingOriginal = verticalFirst ? H : V;
    const auto start = word - (verticalFirst ? 7 : 6);
    Check((Coverage(site) & mif::CameraAngularNormalized) && Word(sibling) != siblingOriginal,
          "both instructions are initially installed");
    std::array<unsigned char, 6> original{};
    std::memcpy(original.data(), At(word - 2), original.size());
    if (verticalFirst) {
        // Aim: MOV AL,imm8 and MOV AX,imm16 consume the earlier add and
        // scalar opcode. The next 0d then consumes the old DWORD as OR.
        const unsigned char mov[]{0xb0, 0xc4, 0x66, 0xb8, 0xc9};
        std::memcpy(At(start), mov, sizeof(mov));
    } else {
        // M16: d9 54 24 60 d8 0d [DWORD] becomes b8 54 24 60 d8
        // (MOV EAX, imm32), then 0d [DWORD] (OR EAX, imm32).
        *At(start) = 0xb8;
    }
    Check(std::memcmp(original.data(), At(word - 2), original.size()) == 0,
          "independent foreign change leaves all six prior scalar bytes intact");
    std::array<unsigned char, 12> untouched{};
    const auto extent = word + 4 - start;
    std::memcpy(untouched.data(), At(start), extent);
    if (direct) mif::SuspendDynamicSensitivity();
    else mif::UpdateSensitivity();
    Check(std::memcmp(untouched.data(), At(start), extent) == 0,
          "retirement preserves all bytes of the foreign instruction spanning the old scalar");
    Check(Coverage(site) == mif::CameraDegraded, "embedded exact-after operand keeps possible ownership degraded");
    Check(Word(sibling) == siblingOriginal, "the independently decodable sibling is selectively retired");
    Check(direct ? Coverage(0) == mif::CameraSuspended : (Coverage(0) & mif::CameraAngularNormalized) != 0,
          "unrelated routine follows the requested activation state");
    if (!direct) {
        mif::UpdateSensitivity();
        Check(Word(sibling) == siblingOriginal, "update cannot reinstall a retired sibling");
    }
}
// A routine can lose its certificate while Raw is still serving the other
// routines. A temporary busy freeze must not strand its old sensitivity cells.
void LocalRetirementRetry() {
    Begin();
    const auto installed = Word(firstH);
    Check(installed != H && (Coverage(4) & mif::CameraAngularNormalized),
          "fixture begins with owned operands and independent active sites");
    // Alter only the downstream flow at the first site, away from both
    // redirected operands; it no longer qualifies for angular correction.
    *At(0x50EFD2) = 0x90;
    freezeBusy = true;
    mif::UpdateSensitivity();
    Check(Word(firstH) == installed && Coverage(0) == mif::CameraDegraded,
          "transient lock contention reports the retired but still owned site");
    const auto other = Word(aimH);
    const auto attempts = freezeAttempts;
    for(int i=0;i<20;++i)mif::UpdateSensitivity();
    Check(freezeAttempts == attempts && schedules == 1 && timerCreates == 1,
          "normal Raw updates cannot spin on a rejected routine or arm duplicate wakes");
    freezeBusy = false;
    Advance(1000);
    mif::UpdateSensitivity();
    Check(Word(firstH) == H && Word(firstV) == V && Coverage(0) == mif::CameraConflict,
          "successful cleanup restores both operands without reactivating the invalid site");
    Check(Word(aimH) == other && (Coverage(4) & mif::CameraAngularNormalized),
          "retry of a retired site preserves unrelated working camera paths");
}
void LocalThenNative() {
    Begin();
    *At(0x50EFD2) = 0x90;
    freezeBusy = true;
    mif::UpdateSensitivity();
    Check(timer.deadline && (Coverage(4) & mif::CameraAngularNormalized), "Raw queued only its rejected site");
    freezeBusy = false;
    mif::SuspendDynamicSensitivity();
    Check(Coverage(4) == mif::CameraSuspended && Word(aimH) == H && Word(aimV) == V,
          "a pending local wake does not postpone native handover of healthy sites");
    const auto attempts = freezeAttempts;
    Advance(1000);
    Check(mif::CurrentSensitivityState() == mif::SensitivityState::Suspended && !timer.deadline &&
          freezeAttempts == attempts && schedules == 1,
          "one coalesced wake drains without touching already-restored native sites");
}
void LostReferences() {
    Begin();
    regions[11].protection = PAGE_NOACCESS;
    freezeBusy = true;
    mif::UpdateSensitivity();
    const auto attempts = freezeAttempts;
    for(int i=0;i<20;++i)mif::UpdateSensitivity();
    Check(Coverage(0) == mif::CameraDegraded && Coverage(4) == mif::CameraDegraded &&
          attempts == freezeAttempts && schedules == 1,
          "unreadable game references retire once without per-poll freezes");
    regions[11].protection = PAGE_READWRITE;
    freezeBusy = false;
    Advance(1000);
    Check(mif::CurrentSensitivityState() == mif::SensitivityState::Unavailable && !timer.deadline &&
          Word(firstH) == H && Word(aimV) == V && Coverage(4) == mif::CameraSuspended,
          "all owned cells are withdrawn without reactivating on reference recovery");
}
void LocalAdmissionFailure(bool nativeFirst = false) {
    Begin();
    *At(0x50EFD2) = 0x90;
    freezeBusy = denyTimer = true;
    mif::UpdateSensitivity();
    for(int i=0;i<20;++i)mif::UpdateSensitivity();
    Check(Coverage(0) == mif::CameraDegraded && timerCreates == 1 && !timer.deadline,
          "timer allocation failure cannot allocate repeatedly on every Raw poll");
    freezeBusy = denyTimer = false;
    if (nativeFirst) {
        mif::SuspendDynamicSensitivity();
        Check(mif::CurrentSensitivityState() == mif::SensitivityState::Suspended &&
                Word(firstH) == H && Word(aimV) == V && timerCreates == 1 && !timer.deadline,
              "first native handover is immediate even inside Raw's failed-allocation cooldown");
        return;
    }
    Advance(1000);
    mif::UpdateSensitivity();
    Advance(1000);
    Check(timerCreates == 2 && !timer.deadline && Word(firstH) == H && Coverage(0) == mif::CameraConflict,
          "Raw retries admission after backoff and eventually uninstalls the rejected routine");
}
// Deterministic schedules combine pre-restored/foreign vertical words with
// changing lock availability. Each mask starts in a fresh process, like the game.
void MixedRetirement(unsigned mask) {
    Begin();
    std::array<std::uintptr_t, 5> h{};
    std::array<std::uint32_t, 5> installedH{}, installedV{}, changedV{};
    for (unsigned i = 0; i < h.size(); ++i) {
        const auto& routine = mif::cameraRoutines[i];
        const auto original = camera010::Fixture(i);
        const auto read = [](std::uintptr_t, float&, void*) noexcept { return false; };
        mif::CameraOperandPlan plan{};
        Check(mif::AnalyzeCameraOperands(original.data(), original.size(), routine.entry,
                routine.verticalOperand - 2, H, V, read, nullptr, plan),
              "fixture identifies each independent camera operand");
        if (!plan.horizontal) return;
        h[i] = plan.horizontal;
        installedH[i] = Word(h[i]);
        installedV[i] = Word(routine.verticalOperand);
        // The fixture owner restores or redirects this word independently.
        changedV[i] = ((i + mask) % 2 == 0) ? H : V;
        if (mask & (1u << i)) Store(routine.verticalOperand, changedV[i]);
    }
    freezeBusy = true;
    mif::UpdateSensitivity();
    Check(timer.deadline && timerCreates == 1, "all rejected routines share one deferred wake");
    std::uint32_t random = 0xaf734502u ^ mask;
    for (unsigned step = 0; step < 18; ++step) {
        random = random * 1664525u + 1013904223u;
        freezeBusy = (random & 3u) != 0;
        if (random & 16u) mif::UpdateSensitivity();
        callbackBusyLock = (random & 32u) != 0;
        Advance(15u + (random >> 24));
        callbackBusyLock = false;
        for (unsigned i = 0; i < h.size(); ++i) {
            const auto v = mif::cameraRoutines[i].verticalOperand;
            if (mask & (1u << i)) {
                Check(Word(v) == changedV[i] && !(Coverage(i) & mif::CameraAngularNormalized),
                      "withdrawals never overwrite a foreign/restored word or reactivate a rejected site");
            } else {
                Check(Word(h[i]) == installedH[i] && Word(v) == installedV[i] &&
                        (Coverage(i) & mif::CameraAngularNormalized),
                      "arbitrary peer retirements and retries keep healthy sites installed");
            }
        }
    }
    freezeBusy = false;
    Advance(1000);
    Check(!timer.deadline && timerCreates == 1, "bounded retry drains without duplicate timers");
    for (unsigned i = 0; i < h.size(); ++i) if (mask & (1u << i))
        Check(Coverage(i) == mif::CameraConflict && Word(h[i]) == H, "eventual cleanup of only the owned sibling");
    mif::SuspendDynamicSensitivity();
    Check(mif::CurrentSensitivityState() == mif::SensitivityState::Suspended, "explicit native handover drains all healthy peers");
    for (unsigned i = 0; i < h.size(); ++i)
        Check(Word(h[i]) == H && Word(mif::cameraRoutines[i].verticalOperand) == ((mask & (1u << i)) ? changedV[i] : V),
              "full handover preserves every external word");
}
void LocalPartialRetirement() {
    Begin();
    *At(0x50EFD2) = 0x90;
    partialRetirement = true;
    mif::UpdateSensitivity();
    Check(Word(firstH) == intermediate && Coverage(0) == mif::CameraDegraded, "short local withdrawal retains uncertainty");
    const auto writes = firstHWrites;
    Advance(1000);
    for (unsigned i = 0; i < 12; ++i) { mif::UpdateSensitivity(); Advance(1000); }
    Check(!timer.deadline && firstHWrites == writes && Word(firstH) == intermediate && Word(firstV) == V &&
            Coverage(0) == mif::CameraDegraded && (Coverage(4) & mif::CameraAngularNormalized),
          "no hot retry or foreign write once only unprovable ownership remains");
    Store(firstH, H); // External fixture restores its own word.
    mif::SuspendDynamicSensitivity();
    Check(mif::CurrentSensitivityState() == mif::SensitivityState::Suspended && firstHWrites == writes,
          "explicit handover accepts new positive proof without writing the foreign word");
}
void Handover(bool admissionFailure) {
    Begin();
    Check(mif::CurrentSensitivityState() == mif::SensitivityState::Active && timerCreates == 0,
          "normal activation allocates no maintenance timer");
    const auto installed = Word(firstH);
    freezeBusy = true;
    denyTimer = admissionFailure;
    mif::SuspendDynamicSensitivity();
    Check(mif::CurrentSensitivityState() == mif::SensitivityState::Degraded && Word(firstH) == installed,
          "busy initial handover leaves owned cells degraded");
    if (admissionFailure) {
        bool diagnosed = false;
        mif::DrainDiagnostics([](mif::Event event, unsigned, unsigned errorCode, void* context) noexcept {
            if (event == mif::Event::SensitivityFailure && errorCode == 8) *static_cast<bool*>(context) = true;
        }, &diagnosed);
        Check(diagnosed && schedules == 0, "timer creation failure remains visibly degraded with the OS cause");
        const auto attempts = freezeAttempts;
        for (int i = 0; i < 20; ++i) mif::SuspendDynamicSensitivity();
        Check(timerCreates == 1 && freezeAttempts == attempts,
              "repeated native fallback polls back off both allocation and freeze attempts");
        Advance(1000);
        denyTimer = false;
        mif::SuspendDynamicSensitivity();
        Check(timerCreates == 2 && schedules == 1, "later native observation can retry timer admission");
        freezeBusy = false;
        Advance(1000);
        Check(mif::CurrentSensitivityState() == mif::SensitivityState::Suspended && !timer.deadline &&
                Word(firstH) == H && Word(aimV) == V,
              "recovered native timer retires every owned operand without additional device polls");
        return;
    }
    const auto attempts = freezeAttempts;
    mif::SuspendDynamicSensitivity();
    mif::SuspendDynamicSensitivity();
    Check(freezeAttempts == attempts && schedules == 1 && timerCreates == 1,
          "repeated handover coalesces to one published maintenance wake");
    mif::Settings settings;settings.sensitivity = true;
    references[1] = .004f;
    mif::ConfigureSensitivity(settings);
    mif::UpdateSensitivity();
    Check(mif::CurrentSensitivityState() == mif::SensitivityState::Degraded && freezeAttempts == attempts,
          "a later raw update or configure cannot undo latched handover");
    Advance(1);
    Check(freezeAttempts == attempts, "maintenance is delayed off the caller's stack");
    callbackBusyLock = true;
    Advance(999);
    Check(freezeAttempts == attempts && schedules == 2, "camera lock contention rearms without blocking the callback");
    callbackBusyLock = false;
    Advance(1000);
    Check(freezeAttempts > attempts && schedules == 3, "busy freeze gets a delayed bounded retry");
    freezeBusy = false;
    // From here there are no further camera mutator, proxy or capture calls.
    Advance(1000);
    Check(mif::CurrentSensitivityState() == mif::SensitivityState::Suspended && Word(firstH) == H && Word(firstV) == V,
          "autonomous callback withdraws ownership after freeze availability returns");
    const auto completeAttempts = freezeAttempts;
    Advance(1000);
    Check(freezeAttempts == completeAttempts && !timer.deadline && timerCreates == 1,
          "successful recovery cancels the retry chain");
}
} // namespace

SIZE_T VirtualQuery(const void* address, MEMORY_BASIC_INFORMATION* out, SIZE_T bytes) {
    const auto* region = Find(reinterpret_cast<std::uintptr_t>(address), 1);
    if (!region) return 0;
    *out = {reinterpret_cast<void*>(region->start), region->size, MEM_COMMIT, region->protection};
    return bytes;
}
BOOL ReadProcessMemory(HANDLE, const void* address, void* out, SIZE_T bytes, SIZE_T* copied) {
    const auto start = reinterpret_cast<std::uintptr_t>(address);
    const auto* region = Find(start, bytes);
    if (!region || region->protection == PAGE_NOACCESS) return FALSE;
    std::memcpy(out, At(start), bytes);
    *copied = bytes;
    return TRUE;
}
BOOL VirtualProtect(void* address, SIZE_T bytes, DWORD protection, DWORD* previous) {
    const auto start = reinterpret_cast<std::uintptr_t>(address);
    auto* region = Find(start, bytes);
    Check(freezeOwned && peerSuspended, "code protection changes only under a successful thread pause");
    if (!region) return FALSE;
    if (failProtectionRestore && start == firstH && protection == PAGE_EXECUTE_READ) {
        failProtectionRestore = false;
        SetLastError(5);
        return FALSE;
    }
    *previous = region->protection;
    region->protection = protection;
    return TRUE;
}
BOOL WriteProcessMemory(HANDLE, void* address, const void* value, SIZE_T bytes, SIZE_T* copied) {
    const auto start = reinterpret_cast<std::uintptr_t>(address);
    const auto* region = Find(start, bytes);
    Check(freezeOwned && peerSuspended, "operand writes only under a successful thread pause");
    if (!region || region->protection != PAGE_EXECUTE_READWRITE) return FALSE;
    if (start == firstH) {
        const auto call = firstHWrites++;
        const auto faultAt = partialRetirement ? 1u : 0u;
        if ((partialInstall || partialRetirement) && call <= faultAt + 1 && call >= faultAt) {
            if (call == faultAt) Store(firstH, intermediate);
            *copied = call == faultAt ? 2u : 0u;
            SetLastError(299);
            return FALSE;
        }
    }
    std::memcpy(At(start), value, bytes);
    *copied = bytes;
    return TRUE;
}
BOOL FlushInstructionCache(HANDLE, const void*, SIZE_T) {
    Check(freezeOwned && peerSuspended, "instruction-cache flush runs under thread pause");
    if (!blockedFlushes) return TRUE;
    --blockedFlushes;
    SetLastError(5);
    return FALSE;
}
ThreadFreezeLock::ThreadFreezeLock(unsigned long timeoutMs)
    : mutex(nullptr), owned(!freezeBusy), errorCode(freezeBusy ? ERROR_TIMEOUT : 0) {
    Check(timeoutMs == 0 && !freezeOwned, "camera takes freeze coordination with zero wait");
    ++freezeAttempts;
    freezeOwned = owned;
}
ThreadFreezeLock::~ThreadFreezeLock() { freezeOwned = false; }
HANDLE CreateToolhelp32Snapshot(DWORD, DWORD) { return reinterpret_cast<HANDLE>(1); }
BOOL Thread32First(HANDLE, THREADENTRY32* entry) {
    entry->th32OwnerProcessID = 1;
    entry->th32ThreadID = 2;
    return TRUE;
}
BOOL Thread32Next(HANDLE, THREADENTRY32*) { SetLastError(ERROR_NO_MORE_FILES); return FALSE; }
HANDLE OpenThread(DWORD, BOOL, DWORD) { return reinterpret_cast<HANDLE>(2); }
DWORD SuspendThread(HANDLE) { peerSuspended = true;return 0; }
DWORD ResumeThread(HANDLE) { peerSuspended = false;return 1; }
BOOL CloseHandle(HANDLE) { return TRUE; }
void AcquireSRWLockExclusive(SRWLOCK*) {
    Check(!lockHeld && !callbackBusyLock, "ordinary camera lock is available to the caller");
    lockHeld = true;
}
BOOL TryAcquireSRWLockExclusive(SRWLOCK*) {
    if (lockHeld || callbackBusyLock) return FALSE;
    lockHeld = true;
    return TRUE;
}
void ReleaseSRWLockExclusive(SRWLOCK*) { lockHeld = false; }
ULONGLONG GetTickCount64() { return now; }
PTP_TIMER CreateThreadpoolTimer(PTP_TIMER_CALLBACK callback, void* context, void*) {
    Check(!lockHeld && !freezeOwned, "timer created outside camera and freeze locks");
    ++timerCreates;
    if (denyTimer) { SetLastError(8);return nullptr; }
    timer.callback = callback;
    timer.context = context;
    return &timer;
}
void SetThreadpoolTimer(PTP_TIMER handle, FILETIME* due, DWORD period, DWORD) {
    Check(!lockHeld && !freezeOwned, "timer armed outside camera and freeze locks");
    Check(handle == &timer && due && !period && !timer.deadline, "only one one-shot timer is pending");
    if (!due) return;
    const auto bits = (static_cast<std::uint64_t>(due->dwHighDateTime) << 32) | due->dwLowDateTime;
    const auto delay = (0u - bits) / 10000;
    Check(delay >= 2 && delay <= 1000, "maintenance delay is relative and bounded");
    timer.deadline = now + delay;
    ++schedules;
}

int main(int argc, char** argv) {
    if (argc != 2) return 2;
    const auto* name = argv[1];
    if (!std::strcmp(name, "flush_rollback")) FlushUncertainty();
    else if (!std::strcmp(name, "single_word_flush")) ScalarOnlyFlushUncertainty();
    else if (!std::strcmp(name, "partial_install")) InexactWord(false);
    else if (!std::strcmp(name, "partial_retirement")) InexactWord(true);
    else if (!std::strcmp(name, "protection")) StickyProtection();
    else if (!std::strcmp(name, "rollback_geometry")) OriginalWordNeedsGeometry();
    else if (!std::strcmp(name, "detoured_entry")) DetouredEntry();
    else if (!std::strcmp(name, "detour_before_install")) DetourBeforeActivation(false);
    else if (!std::strcmp(name, "detour_before_update")) DetourBeforeActivation(true);
    else if (!std::strcmp(name, "raw_disabled")) {
        mif::Settings settings;settings.sensitivity=true;settings.rawInput=false;
        mif::ConfigureSensitivity(settings);
        Check(mif::CurrentSensitivityState()==mif::SensitivityState::Disabled,
              "no Raw processing path means effective sensitivity is disabled, not Pending");
        mif::UpdateSensitivity();
        Check(mif::CurrentSensitivityState()==mif::SensitivityState::Disabled,
              "an unavailable dependency cannot activate patches");
    }
    else if (!std::strcmp(name, "geometry_update")) Geometry(false, false);
    else if (!std::strcmp(name, "geometry_suspend")) Geometry(true, false);
    else if (!std::strcmp(name, "geometry_vertical_first")) Geometry(true, true);
    else if (!std::strcmp(name, "handover")) Handover(false);
    else if (!std::strcmp(name, "local_retirement_retry")) LocalRetirementRetry();
    else if (!std::strcmp(name, "local_then_native")) LocalThenNative();
    else if (!std::strcmp(name, "lost_references")) LostReferences();
    else if (!std::strcmp(name, "local_admission_failure")) LocalAdmissionFailure();
    else if (!std::strcmp(name, "native_during_cooldown")) LocalAdmissionFailure(true);
    else if (!std::strncmp(name, "mixed_retirement_", 17)) {
        const auto mask = static_cast<unsigned>(std::strtoul(name + 17, nullptr, 10));
        if (!mask || mask >= 32) return 2;
        MixedRetirement(mask);
    }
    else if (!std::strcmp(name, "local_partial_retirement")) LocalPartialRetirement();
    else if (!std::strcmp(name, "timer_failure")) Handover(true);
    else return 2;
    if (failures) return 1;
    std::printf("PASS: %s, production camera with simulated Win32 boundaries\n", name);
}
