#pragma once

// ============================================================================
//  Internal Declarations Shared Across Ally Simulation Translation Units
// ============================================================================

#include "mhw_ally_api.h"

#include <cstdint>

namespace mhw_ally {

struct LocalPlayerContext;

// ---- Hurtbox & Aim Raycast Helpers (ally_raycast.cpp) ----
void ConfigureAllyAimRayRanges(void* ally, void* aimRay, std::uint8_t& checkTargets);
bool RaycastUnitGroup22Hurtboxes(void* ally,
                                 float ox, float oy, float oz,
                                 float dx, float dy, float dz,
                                 float maxT,
                                 float& outBestT,
                                 void*& outHitUnit,
                                 bool& outIsMonster);

// ---- SEH-Guarded POD-Only Observation Capture (ally_observation.cpp) ----
bool SafeCaptureSelfObsImpl(LocalPlayerContext& ctx, void* ally, void* ctrl, MhwAllySelfObs* outSelf);
bool SafeCaptureMonstersObsImpl(void* ally, MhwAllyMonsterObs* outArr, std::uint32_t* outCount);
void PublishFullAllyObservation(LocalPlayerContext& ctx, void* ally, void* ctrl, float dt);

} // namespace mhw_ally
