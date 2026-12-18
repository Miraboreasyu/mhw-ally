// ============================================================================
//  Global Engine Hook Coordinator & Exported Focus/Camera Helpers
// ============================================================================

#include "mhw_ally/hooks/game_hooks.h"
#include "mhw_ally/hooks/hook_groups.h"

#include "mhw_ally/presentation/ally_fade.h"
#include "mhw_ally/presentation/ally_hud.h"
#include "mhw_ally/gameplay/ally_input.h"
#include "mhw_ally/gameplay/ally_interact.h"
#include "mhw_ally/gameplay/ally_fishing.h"
#include "mhw_ally/gameplay/ally_lifecycle.h"
#include "mhw_ally/gameplay/ally_loadout.h"
#include "mhw_ally/gameplay/ally_pouch.h"
#include "mhw_ally/presentation/ally_presentation.h"
#include "mhw_ally/presentation/ally_subdisplay.h"
#include "mhw_ally/presentation/ally_time.h"
#include "mhw_ally/gameplay/ally_sim.h"
#include "mhw_ally/engine/memory.h"
#include "mhw_ally/core/log.h"
#include "mhw_ally/gameplay/world_delivery.h"
#include "mhw_ally/engine/hooks/player_combat_rvas.h"

#include <cstring>

namespace mhw_ally {

namespace {

HookArena g_arena;

} // namespace

std::atomic<void*> g_wwise_zone_units[2]{};

LocalPlayerContext* FindControllerContext(const void* ctrl) {
    if (auto* ctx = g_players.FindByCtrl(ctrl)) return ctx;
    return ctrl ? g_players.FindByPlayer(CRefAt<void*>(ctrl, kOffPlMasterPlayerPtr)) : nullptr;
}

bool IsQuestStatActive(const void* quest) {
    return CRefAt<std::uint32_t>(quest, kOffSQuestGeneralState) == 2U &&
           CRefAt<std::uint32_t>(quest, kOffSQuestState) == 2U;
}

void* ResolveViewFocusPlayer(void* excludingPl, bool liveFocus) {
    void* sPl = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
    if (!g_shutting_down.load(std::memory_order_acquire)) {
        const auto* focus = liveFocus ? g_focus.GetViewFocusContext() : CurrentViewFocusContext();
        if (focus && !focus->ResidesInNativeSingletons() && focus->IsActive()) {
            void* ally = focus->identity.player.load(std::memory_order_acquire);
            if (ally && ally != excludingPl && IsUnitLive(ally)) return ally;
        }
    }
    void* host = sPl ? GetHostMainPlayer(sPl) : nullptr;
    return (host && host != excludingPl && IsUnitLive(host)) ? host : nullptr;
}

std::uint8_t __fastcall Detour_IsLocalActor(void* players, void* player) {
    DetourActiveGuard guard;
    return FindLiveLocalActor(player) != nullptr || IsHostMainPlayer(players, player);
}

void* __fastcall Detour_InteractionController(void* player) {
    DetourActiveGuard guard;
    if (IsUnitLive(player)) {
        if (auto* actor = g_players.FindByPlayer(player)) return ResolveLocalPlMaster(*actor, player);
    }
    return Detour_GetHmControllerIfMainPlayer(player);
}

void* __fastcall Detour_ViewedActor(void* players) {
    DetourActiveGuard guard;
    if (void* viewed = ResolveViewFocusPlayer()) return viewed;
    return GetHostMainPlayer(players);
}

std::uint8_t __fastcall Detour_ViewedListenerActor(void* players, void* player) {
    DetourActiveGuard guard;
    if (const auto* viewed = ResolveViewFocusPlayer()) return viewed == player ? 1U : 0U;
    return IsHostMainPlayer(players, player) ? 1U : 0U;
}

std::uint8_t __fastcall Detour_WorldAuthorityPlayer(void* players, void* player) {
    DetourActiveGuard guard;
    return IsHostMainPlayer(players, player) ? 1U : 0U;
}

bool IsWorkingSave(const void* save) {
    bool working = false;
    g_players.ForEachAlly([&](LocalPlayerContext& ctx) {
        working |= ctx.inventory.working_save.Owns(save);
    });
    return working;
}

void* GetLiveHostCamera() {
    const void* host = GetHostMainPlayer(ReadGlobalPtr(g_base, kRvaGlobalSPlayer));
    void* cam = IsUnitLive(host) ? CRefAt<void*>(host, kOffUPlayerCamera) : nullptr;
    return IsUnitLive(cam) ? cam : nullptr;
}

void StopCameraInterpolation(std::uint8_t* interp, bool clearFrom, bool clearTo) {
    RefAt<std::uint8_t>(interp, kOffInterpCamActive) = 0U;
    if (!clearFrom && !clearTo) return;
    void* mgr = EngineFn<FnCUnitRefGetMgr_t>(g_base, kRvaFnCUnitRefGetMgr)();
    const auto assign = EngineFn<FnCUnitRefAssign_t>(g_base, kRvaFnCUnitRefAssign);
    if (clearFrom) assign(mgr, nullptr, interp + kOffInterpCamFromRef);
    if (clearTo) assign(mgr, nullptr, interp + kOffInterpCamToRef);
}

void RebindLiveCameraColGeoms(PlayerCamColClone& clone, void* objColl, bool restore) {
    const auto liveCount = CRefAt<std::uint32_t>(objColl, kOffCpObjCollNodeCount);
    auto nodes = CRefAt<void**>(objColl, kOffCpObjCollNodeData);
    if (liveCount && !nodes) return;
    for (std::uint32_t nodeIdx = 0; nodeIdx < liveCount; ++nodeIdx) {
        void* node = nodes[nodeIdx];
        if (!node) continue;
        auto geoms = CRefAt<void**>(node, kOffSCollNodeGeomData);
        const auto geomCount = CRefAt<std::uint32_t>(node, kOffSCollNodeGeomCount);
        for (std::uint32_t geomIdx = 0; geoms && geomIdx < geomCount; ++geomIdx) {
            void* geom = geoms[geomIdx];
            if (!geom) continue;
            auto& source = RefAt<void*>(geom, kOffCGeomCollGeomPtr);
            if (!source) continue;
            for (std::uint32_t idx = 0; idx < clone.node_count; ++idx) {
                if (source != (restore ? clone.c_coll_geom[idx] : clone.orig_geom[idx])) continue;
                source = restore ? clone.orig_geom[idx] : clone.c_coll_geom[idx];
                RefAt<void*>(geom, kOffCGeomCollNodePtr) = restore ? clone.orig_node[idx] : clone.c_coll_node[idx];
                break;
            }
        }
    }
    clone.patched_node_count = liveCount;
}

void PatchLiveCameraColGeoms(LocalPlayerContext& ctx, void* objColl) {
    if (CRefAt<std::uint32_t>(objColl, kOffCpObjCollNodeCount) != ctx.cam_col.patched_node_count) {
        RebindLiveCameraColGeoms(ctx.cam_col, objColl, false);
    }
}

bool RemoveAllHooksInternal() {
    BeginHookRemoveBatch();
    bool allRestored = true;
    allRestored = RemoveInteractWorldHooks() && allRestored;
    allRestored = RemoveRenderFadeHooks() && allRestored;
    allRestored = RemoveCameraAudioHooks() && allRestored;
    allRestored = RemoveHudUiHooks() && allRestored;
    allRestored = RemoveInputHooks() && allRestored;
    allRestored = RemoveWeaponsCombatHooks() && allRestored;
    allRestored = RemovePlayerHooks() && allRestored;
    allRestored = CommitHookRemoveBatch() && allRestored;
    return allRestored;
}

void WaitForGameCodeReady() {
    for (int i = 0; i < 6000; ++i) {
        if (IsPlayerCodeReady()) {
            return;
        }
        Sleep(10);
    }
    Logf("[INIT] Timed out waiting for game code unpack; proceeding to prologue verification.");
}

bool InstallAllHooks() {
    if (!g_arena.Init(g_base)) {
        Logf("[INIT] HookArena::Init failed.");
        return false;
    }
    if (!g_players.AllocateAllyWorkingSaves()) {
        g_arena.Shutdown();
        return false;
    }

    BeginHookInstallBatch();
    bool ok = true;
    ok = ok && InstallPlayerHooks(g_arena);
    ok = ok && InstallWeaponsCombatHooks(g_arena);
    ok = ok && InstallInputHooks(g_arena);
    ok = ok && InstallHudUiHooks(g_arena);
    ok = ok && InstallCameraAudioHooks(g_arena);
    ok = ok && InstallRenderFadeHooks(g_arena);
    ok = ok && InstallInteractWorldHooks(g_arena);

    if (ok) {
        ok = CommitHookInstallBatch();
    } else {
        AbortHookInstallBatch();
    }

    if (!ok) {
        const bool allRestored = RemoveAllHooksInternal();
        if (allRestored && WaitForDetoursToDrain(200U) && ActiveDetourCount() == 0) {
            g_players.ReleaseAllWorkingSaves();
            g_arena.Shutdown();
        }
        return false;
    }

    SetOrigRequestItemFn(g_orig_request_item);
    SetOrigRequestGestureFn(g_orig_request_gesture);
    g_hooks_ok.store(true, std::memory_order_release);
    return true;
}

void UninstallAllHooks() {
    g_hooks_ok.store(false, std::memory_order_release);
    ResetSubDisplayViewport(ReadGlobalPtr(g_base, kRvaGlobalSMhCamera), g_orig_scamera_set_active_cam_raw);
    ResetLegacySecondaryViewport(ReadGlobalPtr(g_base, kRvaGlobalSMhCamera), g_orig_scamera_set_active_cam_raw);
    RetirePlayerFade(g_players.Host());
    RetirePlayerPresentation(g_players.Host());
    g_players.ForEachAlly([](LocalPlayerContext& owner) {
        RetirePlayerFade(owner);
        RetirePlayerPresentation(owner);
    });
    const bool allRestored = RemoveAllHooksInternal();
    const bool drained = WaitForDetoursToDrain(200U);
    ShutdownSubDisplay();
    SetOrigRequestItemFn(nullptr);
    SetOrigRequestGestureFn(nullptr);
    if (allRestored && drained && ActiveDetourCount() == 0) {
        ClearTimeEffectRequests();
        g_orig_splayer_get_main_player = nullptr;
        g_orig_uplayer_on_message = nullptr;
        g_players.ReleaseAllWorkingSaves();
        g_arena.Shutdown();
    } else {
        Logf("[HOOK] Skipped HookArena::Shutdown() (allRestored=%d, active=%d).",
             allRestored ? 1 : 0, static_cast<int>(ActiveDetourCount()));
    }
}

void* GetHostMainPlayer(void* sPl) {
    if (!sPl) return nullptr;
    FnSPlayerGetMainPlayer_t fn = g_orig_splayer_get_main_player;
    if (!fn) {
        fn = EngineFn<FnSPlayerGetMainPlayer_t>(g_base, kRvaHookSPlayerGetMainPlayer);
    }
    return fn(sPl);
}

void RebindAudioFocus(void* bgm, void* excludingPl, bool spatial, bool liveFocus) {
    void* targetPl = ResolveViewFocusPlayer(excludingPl, liveFocus);
    void* csMgr = EngineFn<FnCUnitRefGetMgr_t>(g_base, kRvaFnCUnitRefGetMgr)();
    const auto assignUnitRef = EngineFn<FnCUnitRefAssign_t>(g_base, kRvaFnCUnitRefAssign);
    const auto rebindRef = [&](void* obj, std::size_t off, bool onlyIfNonNull) {
        if (!obj) return;
        void* cur = CRefAt<void*>(obj, off);
        const bool retiring = excludingPl && cur == excludingPl;
        const bool needsFocus = targetPl && cur != targetPl && (!onlyIfNonNull || cur);
        if (retiring || needsFocus) {
            assignUnitRef(csMgr, targetPl, static_cast<std::uint8_t*>(obj) + off);
        }
    };

    rebindRef(bgm, kOffSWwiseBgmPlayerRef, false);
    rebindRef(bgm, kOffSWwiseBgmAltPlayerRef, true);
    if (!spatial) return;
    rebindRef(ReadGlobalPtr(g_base, kRvaGlobalSWwiseSpacialData), kOffSWwiseSpacialPlayerRef, false);
    for (std::size_t idx = 0; idx < std::size(g_wwise_zone_units); ++idx) {
        auto& cached = g_wwise_zone_units[idx];
        void* unit = cached.load(std::memory_order_acquire);
        if (!unit) continue;
        if (IsUnitLive(unit) &&
            reinterpret_cast<std::uintptr_t>(CRefAt<void*>(unit, 0U)) - g_base == kWwiseZoneVftRvas[idx]) {
            rebindRef(unit, kOffUWwiseZonePlayerRef, false);
        } else {
            cached.compare_exchange_strong(unit, nullptr, std::memory_order_acq_rel);
        }
    }
}

bool ShouldForceHostFocus() {
    return g_shutting_down.load(std::memory_order_acquire) ||
           GetEventDemoState(g_base) >= 2U || IsQuestExiting(g_base);
}

void SyncAudioFocusPlayer(void* excludingPl) {
    RebindAudioFocus(ReadGlobalPtr(g_base, kRvaGlobalSWwiseBgmManager), excludingPl, true, true);
}

void SnapViewportToHostCamera() {
    auto* system = ReadGlobalPtr(g_base, kRvaGlobalSMhCamera);
    if (!system) return;
    ResetSubDisplayViewport(system, g_orig_scamera_set_active_cam_raw);
    ResetLegacySecondaryViewport(system, g_orig_scamera_set_active_cam_raw);
    if (auto* hostCamera = GetLiveHostCamera()) {
        auto* interp = CRefAt<std::uint8_t*>(system, kOffSMhCameraInterpCam);
        if (IsUnitLive(interp)) StopCameraInterpolation(interp, true, true);
        g_orig_scamera_set_active_cam_raw(system, 0, hostCamera);
        RefAt<std::uint8_t>(system, kOffSMhCameraVp0ActiveFlag) = 1U;
    }
}

void EnsureAllyCameraColIsolated(LocalPlayerContext& ctx, void* cam) {
    void* objColl = cam ? CRefAt<void*>(cam, kOffUMhCamObjColl) : nullptr;
    if (!objColl || !CRefAt<void*>(objColl, kOffCpObjCollSlot0Res)) return;

    auto& clone = ctx.cam_col;
    if (clone.obj_coll.load(std::memory_order_acquire) != objColl) {
        if (g_shutting_down.load(std::memory_order_acquire)) return;
        clone.obj_coll.store(nullptr, std::memory_order_release);
        std::uint32_t nodeCount = 0U;
        for (std::uint32_t idx = 0; idx < PlayerCamColClone::kMaxNodes; ++idx) {
            clone.orig_geom[idx] = nullptr;
            void* node = g_orig_cpobjcoll_get_coll_node(objColl, 0U, idx);
            void* rGeom = node ? CRefAt<void*>(node, kOffCCollNodeRCollGeom) : nullptr;
            if (!rGeom || !CRefAt<std::uint32_t>(rGeom, kOffRCollGeomCount)) continue;
            auto geoms = CRefAt<void**>(rGeom, kOffRCollGeomData);
            if (!geoms || !geoms[0]) continue;

            clone.orig_node[idx] = node;
            clone.orig_geom[idx] = geoms[0];
            std::memcpy(clone.c_coll_geom[idx], geoms[0], sizeof(clone.c_coll_geom[idx]));
            clone.geom_ptr_slot[idx] = clone.c_coll_geom[idx];
            std::memcpy(clone.r_coll_geom[idx], rGeom, sizeof(clone.r_coll_geom[idx]));
            RefAt<std::uint32_t>(clone.r_coll_geom[idx], kOffRCollGeomCount) = 1U;
            RefAt<void**>(clone.r_coll_geom[idx], kOffRCollGeomData) = &clone.geom_ptr_slot[idx];
            std::memcpy(clone.c_coll_node[idx], node, sizeof(clone.c_coll_node[idx]));
            RefAt<void*>(clone.c_coll_node[idx], kOffCCollNodeRCollGeom) = clone.r_coll_geom[idx];
            nodeCount = idx + 1U;
        }
        clone.node_count = nodeCount;
        clone.patched_node_count = 0U;
        if (!nodeCount) return;
        clone.obj_coll.store(objColl, std::memory_order_release);
    }
    PatchLiveCameraColGeoms(ctx, objColl);
}

void ReleaseAllyCameraCol(LocalPlayerContext& ctx, void* cam) {
    auto& clone = ctx.cam_col;
    void* objColl = clone.obj_coll.exchange(nullptr, std::memory_order_acq_rel);
    if (objColl && IsUnitLive(cam) && CRefAt<void*>(cam, kOffUMhCamObjColl) == objColl) {
        RebindLiveCameraColGeoms(clone, objColl, true);
    }
    clone.node_count = 0U;
    clone.patched_node_count = 0U;
}

void ReleaseGlobalCameraRefs(void* dyingCam) {
    if (!dyingCam) return;
    void* sCam = ReadGlobalPtr(g_base, kRvaGlobalSMhCamera);
    if (!sCam) return;
    ResetSubDisplayViewport(sCam, g_orig_scamera_set_active_cam_raw, dyingCam);
    ResetLegacySecondaryViewport(sCam, g_orig_scamera_set_active_cam_raw, dyingCam);
    auto* interp = static_cast<std::uint8_t*>(CRefAt<void*>(sCam, kOffSMhCameraInterpCam));
    bool detachedInterp = false;
    if (interp && IsUnitLive(interp)) {
        const bool clearFrom = CRefAt<void*>(interp, kOffInterpCamFromRef) == dyingCam;
        const bool clearTo = CRefAt<void*>(interp, kOffInterpCamToRef) == dyingCam;
        if (clearFrom || clearTo) {
            StopCameraInterpolation(interp, clearFrom, clearTo);
            detachedInterp = true;
        }
    }

    auto& active = RefAt<void*>(sCam, kOffSMhCameraActive);
    if (active == dyingCam || (detachedInterp && active == interp)) {
        void* hostCam = GetLiveHostCamera();
        active = hostCam != dyingCam ? hostCam : nullptr;
        if (active) RefAt<std::uint8_t>(sCam, kOffSMhCameraVp0ActiveFlag) = 1U;
    }
}

bool IsHostMainPlayer(void* sPl, const void* pl) {
    if (!sPl || !pl) return false;
    return GetHostMainPlayer(sPl) == pl;
}

bool IsUMhCameraDti(void* cam) {
    if (!cam || !g_base) return false;
    void** vft = CRefAt<void**>(cam, 0U);
    if (!vft || !vft[4]) return false;
    using FnGetDti_t = void*(__fastcall*)(void*);
    void* dti = reinterpret_cast<FnGetDti_t>(vft[4])(cam);
    const void* cameraName = ReadGlobalPtr(g_base, kRvaPtrUMhCameraDtiName);
    if (!cameraName) return false;
    for (int hop = 0; dti && hop < 16; ++hop, dti = CRefAt<void*>(dti, 0x20U)) {
        if (CRefAt<void*>(dti, 0x08U) == cameraName) {
            return true;
        }
    }
    return false;
}


} // namespace mhw_ally
