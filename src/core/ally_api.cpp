#include "mhw_ally/core/ally_api.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "mhw_ally/gameplay/ally_input.h"
#include "mhw_ally/gameplay/ally_pouch.h"
#include "mhw_ally/core/ally_state.h"
#include "mhw_ally/core/log.h"

#include <atomic>
#include <cstring>
#include <string>

// Defined and exported in dllmain.cpp (resolved at link time; preserves strict Layer 5 acyclicity).
extern "C" void MhwAlly_Shutdown();

namespace mhw_ally {
namespace {

// Lock ordering (strictly acyclic):
//   g_c11_reg_lock (Exclusive, SetInputCallback/ShutdownAllyApi only)
//     -> ally_input g_ext_provider_lock (Shared in SampleAllyInput; Exclusive in SetExternalInputProvider)
//       -> g_c11_cb_lock (Shared in C11InputProvider::Sample; Exclusive in SetInputCallback/ShutdownAllyApi)
// Never acquire g_ext_provider_lock while holding g_c11_cb_lock!
SRWLOCK                 g_c11_reg_lock = SRWLOCK_INIT;
SRWLOCK                 g_c11_cb_lock  = SRWLOCK_INIT;
MhwAllyInputCallbackFn  g_c11_cb_fn[kMaxLocalPlayers]   = {};
void*                   g_c11_cb_user[kMaxLocalPlayers] = {};
std::atomic<std::uint32_t> g_c11_cb_mask{0U};

class C11InputProvider final : public IAllyInputProvider {
public:
    const char* Name() const override { return "ExternalC11Api"; }

    void Sample(const AllyInputContext& ctx, AllyFrameInput& out) override {
        out = AllyFrameInput{};
        if (g_shutting_down.load(std::memory_order_acquire)) {
            return;
        }

        auto& target = ctx.ctx ? *ctx.ctx : g_players.PrimaryAlly();
        const std::uint32_t slotId = target.identity.slot_id;
        if (slotId >= kMaxLocalPlayers) {
            return;
        }

        AcquireSRWLockShared(&g_c11_cb_lock);
        const MhwAllyInputCallbackFn fn = g_c11_cb_fn[slotId];
        void* const userData = g_c11_cb_user[slotId];
        if (!fn) {
            ReleaseSRWLockShared(&g_c11_cb_lock);
            return;
        }

        MhwAllyObservation obs{};
        if (!target.obs.CopyLatestObservation(obs)) {
            MhwAlly_ZeroBytes(&obs, sizeof(obs));
            obs.structSize  = static_cast<std::uint32_t>(sizeof(obs));
            obs.valid       = 0U;
            obs.areaId      = -1;
            obs.controlMode = static_cast<std::uint32_t>(target.policy.mode.load(std::memory_order_relaxed));
        }

        MhwAllyFrameInput cIn{};
        MhwAlly_InitFrameInput(&cIn);
        fn(&obs, &cIn, userData);
        ReleaseSRWLockShared(&g_c11_cb_lock);

        MhwAllyFrameInputToInternal(cIn, out);
        target.telemetry.api_callbacks.fetch_add(1ULL, std::memory_order_relaxed);
    }
};

C11InputProvider g_c11_provider;

LocalPlayerContext* ResolveApiAllySlot(std::uint32_t slotId) noexcept {
    if (slotId <= kHostSlotId || slotId >= kMaxLocalPlayers) return nullptr;
    return &g_players.Slot(slotId);
}

LocalPlayerContext* ResolveApiAnySlot(std::uint32_t slotId) noexcept {
    if (slotId >= kMaxLocalPlayers) return nullptr;
    return &g_players.Slot(slotId);
}

std::wstring GetModuleDirW(HMODULE mod) {
    wchar_t buf[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(mod, buf, MAX_PATH);
    if (n == 0U || n >= MAX_PATH) {
        return L".";
    }
    std::wstring s(buf, n);
    const std::size_t pos = s.find_last_of(L"\\/");
    return (pos == std::wstring::npos) ? L"." : s.substr(0, pos);
}

std::string WideToUtf8(const std::wstring& ws) {
    if (ws.empty()) {
        return {};
    }
    const int needed = WideCharToMultiByte(
        CP_UTF8, 0, ws.data(), static_cast<int>(ws.size()), nullptr, 0, nullptr, nullptr);
    if (needed <= 0) {
        return {};
    }
    std::string out(static_cast<std::size_t>(needed), '\0');
    WideCharToMultiByte(
        CP_UTF8, 0, ws.data(), static_cast<int>(ws.size()), &out[0], needed, nullptr, nullptr);
    return out;
}

bool HasExtensionCaseInsensitive(const std::string& s, const char* ext) {
    const std::size_t extLen = std::strlen(ext);
    if (s.size() < extLen) {
        return false;
    }
    const char* tail = s.c_str() + (s.size() - extLen);
    return _stricmp(tail, ext) == 0;
}

std::string ResolveRecordingPathUtf8(const char* nameOrPathUtf8, bool createDirs) {
    if (!nameOrPathUtf8 || nameOrPathUtf8[0] == '\0') {
        return {};
    }
    std::string raw(nameOrPathUtf8);
    const bool hasSep = (raw.find('\\') != std::string::npos) ||
                        (raw.find('/') != std::string::npos) ||
                        (raw.find(':') != std::string::npos);
    if (hasSep) {
        return raw;
    }
    if (raw.find("..") != std::string::npos) {
        return {};
    }
    if (!HasExtensionCaseInsensitive(raw, ".mha")) {
        raw += ".mha";
    }

    const std::wstring modDir = GetModuleDirW(g_self_mod);
    const std::wstring allyDir = modDir + L"\\mhw_ally";
    const std::wstring recDir = allyDir + L"\\recordings";
    if (createDirs) {
        CreateDirectoryW(allyDir.c_str(), nullptr);
        CreateDirectoryW(recDir.c_str(), nullptr);
    }
    const std::string dirUtf8 = WideToUtf8(recDir);
    if (dirUtf8.empty()) {
        return {};
    }
    return dirUtf8 + "\\" + raw;
}

// ---- MhwAllyApiV1 Callbacks ----

std::int32_t MHW_ALLY_CALL Api_GetLifecycleState(void) {
    return g_players.PrimaryAlly().identity.state.load(std::memory_order_acquire);
}

void MHW_ALLY_CALL Api_RequestSpawn(void) {
    if (g_retiring_for_unload.load(std::memory_order_acquire)) return;
    g_players.PrimaryAlly().identity.req_spawn.store(true, std::memory_order_release);
}

void MHW_ALLY_CALL Api_RequestDespawn(void) {
    g_players.PrimaryAlly().identity.req_despawn.store(true, std::memory_order_release);
}

void MHW_ALLY_CALL Api_RequestTeleportToHost(void) {
    g_players.PrimaryAlly().identity.req_teleport.store(true, std::memory_order_release);
}

void MHW_ALLY_CALL Api_RequestRefillPouch(void) {
    g_players.PrimaryAlly().identity.req_refill_pouch.store(true, std::memory_order_release);
}

bool MHW_ALLY_CALL Api_SetSlotControlMode(std::uint32_t slotId, std::int32_t mode) {
    auto* ctx = ResolveApiAllySlot(slotId);
    if (!ctx || mode < kModeStandby || mode > kModeGamepad) {
        return false;
    }
    ctx->policy.mode.store(mode, std::memory_order_relaxed);
    return true;
}

bool MHW_ALLY_CALL Api_SetControlMode(std::int32_t mode) {
    return Api_SetSlotControlMode(kPrimaryAllySlotId, mode);
}

std::int32_t MHW_ALLY_CALL Api_GetControlMode(void) {
    return g_players.PrimaryAlly().policy.mode.load(std::memory_order_relaxed);
}

bool MHW_ALLY_CALL Api_SetInteractPolicy(bool enableSceneInteract, std::uint32_t allowMask, bool enableFarcasterWarp) {
    g_players.PrimaryAlly().policy.enable_scene_interact.store(enableSceneInteract, std::memory_order_relaxed);
    g_players.PrimaryAlly().policy.interact_allow_mask.store(allowMask, std::memory_order_relaxed);
    g_players.PrimaryAlly().policy.enable_farcaster_warp.store(enableFarcasterWarp, std::memory_order_relaxed);
    return true;
}

bool MHW_ALLY_CALL Api_GetInteractPolicy(
    bool* outEnableSceneInteract,
    std::uint32_t* outAllowMask,
    bool* outEnableFarcasterWarp) {
    if (outEnableSceneInteract) {
        *outEnableSceneInteract = g_players.PrimaryAlly().policy.enable_scene_interact.load(std::memory_order_relaxed);
    }
    if (outAllowMask) {
        *outAllowMask = g_players.PrimaryAlly().policy.interact_allow_mask.load(std::memory_order_relaxed);
    }
    if (outEnableFarcasterWarp) {
        *outEnableFarcasterWarp = g_players.PrimaryAlly().policy.enable_farcaster_warp.load(std::memory_order_relaxed);
    }
    return true;
}

bool MHW_ALLY_CALL Api_SetSlotInputCallback(std::uint32_t slotId, MhwAllyInputCallbackFn fn, void* userData) {
    if (!ResolveApiAllySlot(slotId)) {
        return false;
    }
    AcquireSRWLockExclusive(&g_c11_reg_lock);
    if (fn && (g_retiring_for_unload.load(std::memory_order_acquire) ||
               g_shutting_down.load(std::memory_order_acquire))) {
        ReleaseSRWLockExclusive(&g_c11_reg_lock);
        return false;
    }

    if (fn == nullptr) {
        SetExternalInputProviderForSlot(slotId, nullptr);
        AcquireSRWLockExclusive(&g_c11_cb_lock);
        g_c11_cb_fn[slotId]   = nullptr;
        g_c11_cb_user[slotId] = nullptr;
        g_c11_cb_mask.fetch_and(~(1U << slotId), std::memory_order_release);
        ReleaseSRWLockExclusive(&g_c11_cb_lock);
        ReleaseSRWLockExclusive(&g_c11_reg_lock);
        Logf("[API ] External C11 input callback cleared (slot=%u).", slotId);
        return true;
    }

    AcquireSRWLockExclusive(&g_c11_cb_lock);
    g_c11_cb_fn[slotId]   = fn;
    g_c11_cb_user[slotId] = userData;
    g_c11_cb_mask.fetch_or(1U << slotId, std::memory_order_release);
    ReleaseSRWLockExclusive(&g_c11_cb_lock);

    SetExternalInputProviderForSlot(slotId, &g_c11_provider);
    ReleaseSRWLockExclusive(&g_c11_reg_lock);
    Logf("[API ] External C11 input callback registered (slot=%u, %p).",
         slotId, reinterpret_cast<const void*>(fn));
    return true;
}

bool MHW_ALLY_CALL Api_SetInputCallback(MhwAllyInputCallbackFn fn, void* userData) {
    return Api_SetSlotInputCallback(kPrimaryAllySlotId, fn, userData);
}

bool MHW_ALLY_CALL Api_HasExternalInput(void) {
    return HasExternalInputProvider();
}

bool MHW_ALLY_CALL Api_GetObservation(MhwAllyObservation* outObs) {
    if (!outObs) {
        return false;
    }
    if (outObs->structSize != 0U && outObs->structSize < static_cast<std::uint32_t>(sizeof(MhwAllyObservation))) {
        return false;
    }
    MhwAllyObservation snap{};
    const bool valid = g_players.PrimaryAlly().obs.CopyLatestObservation(snap);
    *outObs = snap;
    return valid;
}

bool MHW_ALLY_CALL Api_SetControlProfile(const MhwAllyControlProfile* profile) {
    if (!profile || profile->structSize < static_cast<std::uint32_t>(sizeof(MhwAllyControlProfile))) {
        return false;
    }
    return g_players.PrimaryAlly().inventory.SetControlProfile(*profile);
}

bool MHW_ALLY_CALL Api_GetControlProfile(MhwAllyControlProfile* outProfile) {
    if (!outProfile) {
        return false;
    }
    if (outProfile->structSize != 0U && outProfile->structSize < static_cast<std::uint32_t>(sizeof(MhwAllyControlProfile))) {
        return false;
    }
    g_players.PrimaryAlly().inventory.GetControlProfile(*outProfile);
    return true;
}

bool MHW_ALLY_CALL Api_SetLoadoutSpec(const MhwAllyLoadoutSpec* spec) {
    if (!spec || spec->structSize < static_cast<std::uint32_t>(sizeof(MhwAllyLoadoutSpec))) {
        return false;
    }
    return g_players.PrimaryAlly().inventory.SetLoadoutSpec(*spec);
}

bool MHW_ALLY_CALL Api_GetLoadoutSpec(MhwAllyLoadoutSpec* outSpec) {
    if (!outSpec) {
        return false;
    }
    if (outSpec->structSize != 0U && outSpec->structSize < static_cast<std::uint32_t>(sizeof(MhwAllyLoadoutSpec))) {
        return false;
    }
    g_players.PrimaryAlly().inventory.GetLoadoutSpec(*outSpec);
    return true;
}

void MHW_ALLY_CALL Api_ClearLoadoutSpec(void) {
    g_players.PrimaryAlly().inventory.ClearLoadoutSpec();
}

bool MHW_ALLY_CALL Api_ApplyMealNow(void) {
    g_players.PrimaryAlly().identity.req_apply_meal.store(true, std::memory_order_release);
    return g_players.PrimaryAlly().identity.state.load(std::memory_order_acquire) == kStateActive;
}

std::uint32_t MHW_ALLY_CALL Api_GetPouchItemCount(std::uint32_t itemId) {
    return g_players.PrimaryAlly().inventory.pouch.GetCount(itemId);
}

std::int32_t MHW_ALLY_CALL Api_ModifyPouchItem(std::uint32_t itemId, std::int32_t delta, std::uint32_t* outStatus) {
    return g_players.PrimaryAlly().inventory.pouch.Modify(itemId, delta, outStatus);
}

std::int32_t MHW_ALLY_CALL Api_CraftByRecipe(std::uint32_t recipeIdx, std::int32_t count) {
    return g_players.PrimaryAlly().CraftByRecipe(recipeIdx, count);
}

std::int32_t MHW_ALLY_CALL Api_CraftByResultItem(std::uint32_t resultItemId, std::int32_t count) {
    return g_players.PrimaryAlly().CraftByResultItem(resultItemId, count);
}

bool MHW_ALLY_CALL Api_StartRecording(void) {
    return StartInputRecording();
}

bool MHW_ALLY_CALL Api_StopRecording(void) {
    MhwAllyRecorderStatus st{};
    GetInputRecorderStatus(st);
    const bool wasRecording = (st.state == MHW_ALLY_RECORDER_RECORDING);
    StopInputRecording();
    return wasRecording;
}

bool MHW_ALLY_CALL Api_StartReplay(bool loop, float speed, bool alignStartPos) {
    if (speed < 0.05f || speed > 8.0f) {
        speed = 1.0f;
    }
    SetReplayOptions(speed, loop, alignStartPos);
    const bool ok = StartInputReplay(true);
    if (ok) {
        g_players.PrimaryAlly().policy.mode.store(kModeReplay, std::memory_order_relaxed);
    }
    return ok;
}

void MHW_ALLY_CALL Api_StopReplay(void) {
    StopInputReplay();
}

bool MHW_ALLY_CALL Api_SaveRecording(const char* nameOrPathUtf8) {
    const std::string resolved = ResolveRecordingPathUtf8(nameOrPathUtf8, true);
    if (resolved.empty()) {
        return false;
    }
    return SaveInputRecording(resolved.c_str());
}

bool MHW_ALLY_CALL Api_LoadRecording(const char* nameOrPathUtf8) {
    const std::string resolved = ResolveRecordingPathUtf8(nameOrPathUtf8, false);
    if (resolved.empty()) {
        return false;
    }
    return LoadInputRecording(resolved.c_str());
}

bool MHW_ALLY_CALL Api_GetRecorderStatus(MhwAllyRecorderStatus* outStatus) {
    if (!outStatus) {
        return false;
    }
    if (outStatus->structSize != 0U && outStatus->structSize < static_cast<std::uint32_t>(sizeof(MhwAllyRecorderStatus))) {
        return false;
    }
    GetInputRecorderStatus(*outStatus);
    return true;
}

void MHW_ALLY_CALL Api_Shutdown(void) {
    MhwAlly_Shutdown();
}

std::int32_t MHW_ALLY_CALL Api_GetSlotLifecycleState(std::uint32_t slotId) {
    auto* ctx = ResolveApiAnySlot(slotId);
    return ctx ? ctx->identity.state.load(std::memory_order_acquire) : kStateIdle;
}

bool MHW_ALLY_CALL Api_RequestSlotSpawn(std::uint32_t slotId) {
    auto* ctx = ResolveApiAllySlot(slotId);
    if (!ctx || g_retiring_for_unload.load(std::memory_order_acquire)) return false;
    ctx->identity.req_spawn.store(true, std::memory_order_release);
    return true;
}

bool MHW_ALLY_CALL Api_RequestSlotDespawn(std::uint32_t slotId) {
    auto* ctx = ResolveApiAllySlot(slotId);
    if (!ctx) return false;
    ctx->identity.req_despawn.store(true, std::memory_order_release);
    return true;
}

bool MHW_ALLY_CALL Api_RequestSlotTeleportToHost(std::uint32_t slotId) {
    auto* ctx = ResolveApiAllySlot(slotId);
    if (!ctx) return false;
    ctx->identity.req_teleport.store(true, std::memory_order_release);
    return true;
}

bool MHW_ALLY_CALL Api_RequestSlotRefillPouch(std::uint32_t slotId) {
    auto* ctx = ResolveApiAllySlot(slotId);
    if (!ctx) return false;
    ctx->identity.req_refill_pouch.store(true, std::memory_order_release);
    return true;
}

std::int32_t MHW_ALLY_CALL Api_GetSlotControlMode(std::uint32_t slotId) {
    auto* ctx = ResolveApiAllySlot(slotId);
    return ctx ? ctx->policy.mode.load(std::memory_order_relaxed) : kModeStandby;
}

bool MHW_ALLY_CALL Api_HasSlotExternalInput(std::uint32_t slotId) {
    return HasExternalInputProviderForSlot(slotId);
}

bool MHW_ALLY_CALL Api_GetSlotObservation(std::uint32_t slotId, MhwAllyObservation* outObs) {
    auto* ctx = ResolveApiAnySlot(slotId);
    if (!ctx || !outObs) return false;
    if (outObs->structSize != 0U && outObs->structSize < static_cast<std::uint32_t>(sizeof(MhwAllyObservation))) {
        return false;
    }
    MhwAllyObservation snap{};
    const bool valid = ctx->obs.CopyLatestObservation(snap);
    *outObs = snap;
    return valid;
}

bool MHW_ALLY_CALL Api_SetSlotControlProfile(std::uint32_t slotId, const MhwAllyControlProfile* profile) {
    auto* ctx = ResolveApiAllySlot(slotId);
    if (!ctx || !profile || profile->structSize < static_cast<std::uint32_t>(sizeof(MhwAllyControlProfile))) {
        return false;
    }
    return ctx->inventory.SetControlProfile(*profile);
}

bool MHW_ALLY_CALL Api_GetSlotControlProfile(std::uint32_t slotId, MhwAllyControlProfile* outProfile) {
    auto* ctx = ResolveApiAllySlot(slotId);
    if (!ctx || !outProfile) return false;
    if (outProfile->structSize != 0U && outProfile->structSize < static_cast<std::uint32_t>(sizeof(MhwAllyControlProfile))) {
        return false;
    }
    ctx->inventory.GetControlProfile(*outProfile);
    return true;
}

bool MHW_ALLY_CALL Api_SetSlotLoadoutSpec(std::uint32_t slotId, const MhwAllyLoadoutSpec* spec) {
    auto* ctx = ResolveApiAllySlot(slotId);
    if (!ctx || !spec || spec->structSize < static_cast<std::uint32_t>(sizeof(MhwAllyLoadoutSpec))) {
        return false;
    }
    return ctx->inventory.SetLoadoutSpec(*spec);
}

bool MHW_ALLY_CALL Api_GetSlotLoadoutSpec(std::uint32_t slotId, MhwAllyLoadoutSpec* outSpec) {
    auto* ctx = ResolveApiAllySlot(slotId);
    if (!ctx || !outSpec) return false;
    if (outSpec->structSize != 0U && outSpec->structSize < static_cast<std::uint32_t>(sizeof(MhwAllyLoadoutSpec))) {
        return false;
    }
    ctx->inventory.GetLoadoutSpec(*outSpec);
    return true;
}

bool MHW_ALLY_CALL Api_ClearSlotLoadoutSpec(std::uint32_t slotId) {
    auto* ctx = ResolveApiAllySlot(slotId);
    if (!ctx) return false;
    ctx->inventory.ClearLoadoutSpec();
    return true;
}

bool MHW_ALLY_CALL Api_ApplySlotMealNow(std::uint32_t slotId) {
    auto* ctx = ResolveApiAllySlot(slotId);
    if (!ctx) return false;
    ctx->identity.req_apply_meal.store(true, std::memory_order_release);
    return ctx->identity.state.load(std::memory_order_acquire) == kStateActive;
}

std::uint32_t MHW_ALLY_CALL Api_GetSlotPouchItemCount(std::uint32_t slotId, std::uint32_t itemId) {
    auto* ctx = ResolveApiAllySlot(slotId);
    return ctx ? ctx->inventory.pouch.GetCount(itemId) : 0U;
}

std::int32_t MHW_ALLY_CALL Api_ModifySlotPouchItem(std::uint32_t slotId, std::uint32_t itemId, std::int32_t delta, std::uint32_t* outStatus) {
    auto* ctx = ResolveApiAllySlot(slotId);
    if (!ctx) {
        if (outStatus) *outStatus = 0U;
        return delta;
    }
    return ctx->inventory.pouch.Modify(itemId, delta, outStatus);
}

std::int32_t MHW_ALLY_CALL Api_CraftSlotByRecipe(std::uint32_t slotId, std::uint32_t recipeIdx, std::int32_t count) {
    auto* ctx = ResolveApiAllySlot(slotId);
    return ctx ? ctx->CraftByRecipe(recipeIdx, count) : 0;
}

std::int32_t MHW_ALLY_CALL Api_CraftSlotByResultItem(std::uint32_t slotId, std::uint32_t resultItemId, std::int32_t count) {
    auto* ctx = ResolveApiAllySlot(slotId);
    return ctx ? ctx->CraftByResultItem(resultItemId, count) : 0;
}

bool MHW_ALLY_CALL Api_StartSlotReplay(std::uint32_t slotId, bool loop, float speed, bool alignStartPos) {
    auto* ctx = ResolveApiAllySlot(slotId);
    if (!ctx) return false;
    if (speed < 0.05f || speed > 8.0f) speed = 1.0f;
    SetReplayOptionsForSlot(*ctx, speed, loop, alignStartPos);
    const bool ok = StartInputReplayForSlot(*ctx, true);
    if (ok && !HasExternalInputProviderForSlot(slotId)) {
        ctx->policy.mode.store(kModeReplay, std::memory_order_relaxed);
    }
    return ok;
}

bool MHW_ALLY_CALL Api_StopSlotReplay(std::uint32_t slotId) {
    auto* ctx = ResolveApiAllySlot(slotId);
    if (!ctx) return false;
    StopInputReplayForSlot(*ctx);
    return true;
}

bool MHW_ALLY_CALL Api_GetSlotRecorderStatus(std::uint32_t slotId, MhwAllyRecorderStatus* outStatus) {
    auto* ctx = ResolveApiAllySlot(slotId);
    if (!ctx || !outStatus) return false;
    if (outStatus->structSize != 0U && outStatus->structSize < static_cast<std::uint32_t>(sizeof(MhwAllyRecorderStatus))) {
        return false;
    }
    GetInputRecorderStatusForSlot(*ctx, *outStatus);
    return true;
}

const MhwAllyApiV1 g_ally_api_v1 = {
    MHW_ALLY_MAGIC,
    MHW_ALLY_API_VERSION,
    static_cast<std::uint32_t>(sizeof(MhwAllyApiV1)),
    MHW_ALLY_RUNTIME_BUILD,

    &Api_GetLifecycleState,
    &Api_RequestSpawn,
    &Api_RequestDespawn,
    &Api_RequestTeleportToHost,
    &Api_RequestRefillPouch,
    &Api_SetControlMode,
    &Api_GetControlMode,

    &Api_SetInteractPolicy,
    &Api_GetInteractPolicy,

    &Api_SetInputCallback,
    &Api_HasExternalInput,

    &Api_GetObservation,

    &Api_SetControlProfile,
    &Api_GetControlProfile,

    &Api_SetLoadoutSpec,
    &Api_GetLoadoutSpec,
    &Api_ClearLoadoutSpec,
    &Api_ApplyMealNow,

    &Api_GetPouchItemCount,
    &Api_ModifyPouchItem,
    &Api_CraftByRecipe,
    &Api_CraftByResultItem,

    &Api_StartRecording,
    &Api_StopRecording,
    &Api_StartReplay,
    &Api_StopReplay,
    &Api_SaveRecording,
    &Api_LoadRecording,
    &Api_GetRecorderStatus,

    &Api_Shutdown,

    &Api_GetSlotLifecycleState,
    &Api_RequestSlotSpawn,
    &Api_RequestSlotDespawn,
    &Api_RequestSlotTeleportToHost,
    &Api_RequestSlotRefillPouch,
    &Api_SetSlotControlMode,
    &Api_GetSlotControlMode,
    &Api_SetSlotInputCallback,
    &Api_HasSlotExternalInput,
    &Api_GetSlotObservation,
    &Api_SetSlotControlProfile,
    &Api_GetSlotControlProfile,
    &Api_SetSlotLoadoutSpec,
    &Api_GetSlotLoadoutSpec,
    &Api_ClearSlotLoadoutSpec,
    &Api_ApplySlotMealNow,
    &Api_GetSlotPouchItemCount,
    &Api_ModifySlotPouchItem,
    &Api_CraftSlotByRecipe,
    &Api_CraftSlotByResultItem,
    &Api_StartSlotReplay,
    &Api_StopSlotReplay,
    &Api_GetSlotRecorderStatus
};

} // namespace

void ShutdownAllyApi() {
    AcquireSRWLockExclusive(&g_c11_reg_lock);
    for (std::uint32_t slot = kPrimaryAllySlotId; slot < kMaxLocalPlayers; ++slot) {
        SetExternalInputProviderForSlot(slot, nullptr);
    }
    AcquireSRWLockExclusive(&g_c11_cb_lock);
    for (std::uint32_t slot = 0U; slot < kMaxLocalPlayers; ++slot) {
        g_c11_cb_fn[slot]   = nullptr;
        g_c11_cb_user[slot] = nullptr;
    }
    g_c11_cb_mask.store(0U, std::memory_order_release);
    ReleaseSRWLockExclusive(&g_c11_cb_lock);
    ReleaseSRWLockExclusive(&g_c11_reg_lock);
}

bool HasC11InputCallback() {
    return g_c11_cb_mask.load(std::memory_order_acquire) != 0U;
}

} // namespace mhw_ally

extern "C" __declspec(dllexport) const MhwAllyApiV1* MHW_ALLY_CALL MhwAlly_GetApi(std::uint32_t abiVersion) {
    if (abiVersion != MHW_ALLY_API_VERSION) {
        return nullptr;
    }
    return &mhw_ally::g_ally_api_v1;
}
