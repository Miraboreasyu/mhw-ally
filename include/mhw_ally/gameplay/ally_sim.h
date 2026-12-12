#pragma once

// ============================================================================
//  Ally Local Simulation & Cloned cHumanControllerPlMaster Vtable Callbacks
// ============================================================================

#include "mhw_ally/engine/functions.h"

#include <cstdint>

namespace mhw_ally {

struct LocalPlayerContext;

void SyncAllyHurtbox(void* ally, bool enable);
void SyncAllySlingerFromHost(LocalPlayerContext& ctx, void* ally, void* mainPl);
void SyncAllyAimFromHost(LocalPlayerContext& ctx, void* ally, const void* mainPl, bool useConfiguredOffset);
void SyncAllyRangedCursorFromHost(void* ally, void* mainPl);
void SyncAllyRangedWeaponState(LocalPlayerContext& ctx, void* ally, void* mainPl, bool mirrorMode,
                               std::uint32_t reqAmmoItemId = 0U,
                               std::int32_t reqCoatingCursor = -2,
                               bool isInitialSpawn = false,
                               std::int8_t reqSpecialAmmo = -1,
                               bool reqCoatingDirectEquip = false);
void SyncAllyTransformFromHost(LocalPlayerContext& ctx, void* ally, const void* mainPl);

void DestroyPlMasterWithSTimeGuard(void* ctrl);

bool HasLiveAllyCamera(LocalPlayerContext& ctx);
void PrepareAllyCameraBeforeMove(LocalPlayerContext& ctx, void* ally, void* ctrl, void* cam);
void PostAllyCameraMove(LocalPlayerContext& ctx, void* ally, void* ctrl, void* cam);
void SetOrigRequestItemFn(FnRequestItem_t fn);
void SetOrigRequestGestureFn(FnRequestGesture_t fn);

void RunNativePlayerPostMove(void* ctrl, FnVoidPtr_t original);
void RunNativePlayerPreMove(void* ctrl, FnVoidPtr_t original);
void ReadPlayerPad(void* ctrl, LocalPlayerContext* owner, FnVoidPtr_t original);
void RunNativePlayerReset(void* player, std::uint8_t isInit, FnUPlayerResetState_t original);
void RunNativeCommandUpdate(void* command);
void  RunAllyPostLateMove(LocalPlayerContext& ctx, void* ally);
void  __fastcall Detour_AllyPlMasterOnActionStart(void* ctrl, const std::int32_t* action);
void  __fastcall Detour_AllyPlMasterOnActionEnd(void* ctrl, const std::int32_t* action);

} // namespace mhw_ally
