#pragma once

// ============================================================================
//  Internal Hook Group Installers & Shared Detour Helpers
// ============================================================================

#include "mhw_ally/hooks/game_hooks.h"
#include "mhw_ally/core/ally_object_scope.h"
#include "mhw_ally/core/ally_state.h"
#include "mhw_ally/core/hook_engine.h"
#include "mhw_ally/engine/functions.h"
#include "mhw_ally/engine/globals.h"
#include "mhw_ally/engine/offsets.h"

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace mhw_ally {

// Domain hook installers / removers
bool InstallPlayerHooks(HookArena& arena);
bool RemovePlayerHooks();
bool InstallWeaponsCombatHooks(HookArena& arena);
bool RemoveWeaponsCombatHooks();
bool InstallInputHooks(HookArena& arena);
bool RemoveInputHooks();
bool InstallHudUiHooks(HookArena& arena);
bool RemoveHudUiHooks();
bool InstallCameraAudioHooks(HookArena& arena);
bool RemoveCameraAudioHooks();
bool InstallRenderFadeHooks(HookArena& arena);
bool RemoveRenderFadeHooks();
bool InstallInteractWorldHooks(HookArena& arena);
bool RemoveInteractWorldHooks();

// Player code readiness probe used by WaitForGameCodeReady()
bool IsPlayerCodeReady();

// Shared Wwise zone vtable RVAs and cached zone units
constexpr std::uintptr_t kWwiseZoneVftRvas[] = {kRvaVftUWwiseTrigger, kRvaVftUWwiseGenerator};

// Shared original function pointers & state
extern FnCpObjCollGetCollNode_t      g_orig_cpobjcoll_get_coll_node;
extern FnRequestGesture_t        g_orig_request_gesture;
extern FnRequestItem_t           g_orig_request_item;
extern FnSCameraSetActiveCamRaw_t g_orig_scamera_set_active_cam_raw;
extern FnSChatShowMsg_t          g_orig_schat_show_message;
extern FnSPlayerGetMainPlayer_t  g_orig_splayer_get_main_player;
extern FnUnitOnMessage_t         g_orig_uplayer_on_message;
extern std::atomic<void*> g_wwise_zone_units[2];

// Shared internal helper functions
LocalPlayerContext* FindControllerContext(const void* ctrl);
bool IsQuestStatActive(const void* quest);
bool IsWorkingSave(const void* save);
void* ResolveViewFocusPlayer(void* excludingPl = nullptr, bool liveFocus = false);
void* GetLiveHostCamera();
void StopCameraInterpolation(std::uint8_t* interp, bool clearFrom, bool clearTo);
void RebindLiveCameraColGeoms(PlayerCamColClone& clone, void* objColl, bool restore);
void PatchLiveCameraColGeoms(LocalPlayerContext& ctx, void* objColl);
void RebindAudioFocus(void* bgm, void* excludingPl, bool spatial, bool liveFocus = false);

// Shared routing detours
void* __fastcall Detour_SPlayerGetMainPlayer(void* players);
std::uint8_t __fastcall Detour_SPlayerIsMainPlayer(void* players, void* player);
void* __fastcall Detour_GetHmControllerIfMainPlayer(void* player);
std::uint8_t __fastcall Detour_InitializingPlayer(void* players, void* player);
void* __fastcall Detour_LocalController(void* player);
std::uint8_t __fastcall Detour_IsLocalActor(void* players, void* player);
void* __fastcall Detour_InteractionController(void* player);
void* __fastcall Detour_ViewedActor(void* players);
std::uint8_t __fastcall Detour_ViewedListenerActor(void* players, void* player);
std::uint8_t __fastcall Detour_WorldAuthorityPlayer(void* players, void* player);

// Shared template detours (inline variables for C++17 ODR safety)
template<std::uintptr_t Rva>
inline FnVoidPtr_t g_owned_tick = nullptr;

template<std::uintptr_t Rva, ObjectBoundary Boundary>
void __fastcall Detour_OwnedTick(void* object) {
    DetourActiveGuard guard;
    RunObjectTick(object, g_owned_tick<Rva>, Boundary);
}

template<std::uintptr_t Rva>
inline FnUnitOnMessage_t g_collision_message = nullptr;

template<std::uintptr_t Rva, ObjectBoundary Boundary>
void __fastcall Detour_CollisionMessage(void* object, void* message) {
    DetourActiveGuard guard;
    RunCollisionMessage(object, message, g_collision_message<Rva>, Boundary);
}

template<std::uintptr_t Rva, typename Ret, typename... Args>
using FnShellCallback_t = Ret(__fastcall*)(void*, Args...);

template<std::uintptr_t Rva, typename Ret, typename... Args>
inline FnShellCallback_t<Rva, Ret, Args...> g_shell_callback = nullptr;

template<std::uintptr_t Rva, typename Ret, typename... Args>
Ret __fastcall Detour_ShellCallback(void* shell, Args... args) {
    DetourActiveGuard guard;
    auto* owner = FindShellOwner(shell);
    auto* source = FindShellSource(shell);
    ObjectContextScope scope(owner ? owner : source, source);
    return g_shell_callback<Rva, Ret, Args...>(shell, args...);
}

template<typename Result, std::uintptr_t Rva>
inline Result (__fastcall* g_actor_action)(void*) = nullptr;

template<typename Result, std::uintptr_t Rva>
Result __fastcall Detour_ActorAction(void* action) {
    DetourActiveGuard guard;
    auto* actor = FindLiveLocalActor(CRefAt<void*>(action, 0x28U));
    SimContextScope scope(actor);
    SourceContextScope source(actor);
    return g_actor_action<Result, Rva>(action);
}

} // namespace mhw_ally
