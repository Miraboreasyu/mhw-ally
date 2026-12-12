#pragma once

#include <cstdint>

// ============================================================================
//  Ally Spawn / Despawn / MoveLine-10 / PlMaster Upgrade Lifecycle
// ============================================================================

namespace mhw_ally {

void DefaultNonMirrorOffset(std::uint32_t slotId, float& outX, float& outZ);

struct LocalPlayerContext;

void RefreshMoveLine10Serial();
void RestoreMoveLine10Threading();
void DespawnAllAlliesMainThread(const char* reason);
bool HasAnyPendingAllyDtors();
void RestoreAllAllyVtablesForUnload(bool loaderLockSafe = false);
void DespawnAllyMainThread(LocalPlayerContext& ctx, const char* reason);
void RestoreAllyVtableForUnload(LocalPlayerContext& ctx, bool loaderLockSafe);
void TeleportAllyToHost(void* ally, float offsetX, float offsetZ);
void SnapAllyCameraImmediate(void* ally, void* cam, float pitchDeg, float yawDeg);

void TickAllyLifecyclePre(void* sPl);
void TickAllyLifecyclePost(void* sPl);
void ReconcileAllySessionMemberIndices(void* sPl);
void RegisterLocalPlMaster(LocalPlayerContext& ctx, void* ctrl);
void FinishAllyPlMasterUpgrade(LocalPlayerContext& ctx, void* pl);
void ApplyAllyMealBuffs(LocalPlayerContext& ctx, void* sPl, void* pl);
void PreparePlayerInitialReset(LocalPlayerContext& ctx, void* pl);
void ClearPlayerInitialSpawnOverride(LocalPlayerContext& ctx, void* pl);
void ResolveResetSpawnPosition(void* area, std::int32_t member, float* position, float* rotation);

} // namespace mhw_ally
