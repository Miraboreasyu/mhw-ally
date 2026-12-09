#pragma once

// ============================================================================
//  Ally Spawn / Despawn / MoveLine-10 / PlMaster Upgrade Lifecycle
// ============================================================================

namespace mhw_ally {

void SetMoveLine10Serial(bool serial);
void DespawnAllyMainThread(const char* reason);
void RestoreAllyVtableForUnload();
void TeleportAllyToHost(void* ally, float offsetX, float offsetZ);
void SnapAllyCameraImmediate(void* ally, void* cam, float pitchDeg, float yawDeg);

void TickAllyLifecyclePre(void* sPl);
void TickAllyLifecyclePost(void* sPl);
void UpgradeAllyToPlMaster(void* pl);
void ApplyAllyMealBuffs(void* sPl, void* pl);

} // namespace mhw_ally
