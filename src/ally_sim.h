#pragma once

// ============================================================================
//  Ally Local Simulation & Cloned cHumanControllerPlMaster Vtable Callbacks
// ============================================================================

#include "engine_1523.h"

#include <cstdint>

namespace mhw_ally {

struct LocalPlayerContext;

class AllyHostMenuBlockScope {
public:
    explicit AllyHostMenuBlockScope(bool maskGui);
    ~AllyHostMenuBlockScope();

    AllyHostMenuBlockScope(const AllyHostMenuBlockScope&) = delete;
    AllyHostMenuBlockScope& operator=(const AllyHostMenuBlockScope&) = delete;

private:
    void* const pad_;
    void* const gui_;
    std::uint32_t padMenuBlockA_ = 0U;
    std::uint32_t padMenuBlockB_ = 0U;
    std::uint8_t guiMenuBlock_ = 0U;
};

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
void SyncAllyCombatTargetsFromHost(LocalPlayerContext& ctx, void* ally, void* mainPl);

void ResetAllyPlMasterSafe(void* ctrl);
void ResetAllyStateSafe(LocalPlayerContext& ctx, void* pl);
void FanOutWideRangeFromHostToAllies(void* hostPl);
void DestroyPlMasterWithSTimeGuard(void* ctrl);

bool HasLiveAllyCamera(LocalPlayerContext& ctx);
void PrepareAllyCameraBeforeMove(LocalPlayerContext& ctx, void* ally, void* ctrl, void* cam);
void PostAllyCameraMove(LocalPlayerContext& ctx, void* ally, void* ctrl, void* cam);
void SetOrigPlMasterDtor(void* fn);
void SetOrigRequestItemFn(FnRequestItem_t fn);
void SetOrigRequestGestureFn(FnRequestGesture_t fn);

void* __fastcall Detour_AllyPlMasterDtor(void* ctrl, std::uint64_t flags);
void  __fastcall Detour_AllyPlMasterUpdate(void* ctrl);
void  __fastcall Detour_AllyPlMasterPostMove(void* ctrl);
void  __fastcall Detour_AllyPlMasterEndFrame(void* ctrl);
void  RunAllyPostLateMove(LocalPlayerContext& ctx, void* ally);
void  __fastcall Detour_AllyPlMasterOnActionStart(void* ctrl, const std::int32_t* action);
void  __fastcall Detour_AllyPlMasterOnActionEnd(void* ctrl, const std::int32_t* action);

} // namespace mhw_ally
