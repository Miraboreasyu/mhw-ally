#pragma once

// ============================================================================
//  Internal helpers shared between ally_interact_registry.cpp and
//  ally_interact_world.cpp
// ============================================================================

#include "mhw_ally/gameplay/ally_interact.h"

#include <cstdint>

namespace mhw_ally {

struct InteractPolicy {
    std::uint32_t mask;
    std::int32_t preferKind = kInteractNone;

    bool Allows(std::uint32_t bit) const { return (mask & bit) != 0U; }
};

InteractPolicy ResolveInteractPolicy(LocalPlayerContext& ctx, const AllyFrameInput& input);

bool IsUnitWedgeBeetle(const void* unit);
bool IsUnitUGm000(const void* unit);
bool IsUnitUGm063(const void* unit);
bool IsUnitGimmick(const void* unit);
bool IsCampWingdrake(const void* unit);
bool IsWorldServiceGimmick(const void* unit);
bool IsStageGimmick(const void* unit);
bool IsUnitUEmDetachParts(const void* unit);
bool IsUnitEnemy(const void* unit);
bool IsUGm000SlingerNode(const void* gm);

LocalPlayerContext* FindInteractionSender(const void* msg, std::uint32_t msgId);

void ClearAllWorldInteractCaches();
void ClearWorldInteractSlot(std::uint32_t slotId);
void EraseWorldInteractOwner(void* owner);

} // namespace mhw_ally
