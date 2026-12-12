#pragma once

#include "mhw_ally/engine/functions.h"

namespace mhw_ally {

struct LocalPlayerContext;

void* ResolveTimeEffectRequestOperand(std::uintptr_t site, LocalPlayerContext* owner);
void UpdateTimeEffectRequests(void* time, FnVoidPtr_t original);
void CommitTimeEffectPresentation(const LocalPlayerContext& view);
void RebuildTimeEffects(void* time, bool initializesStage);
void KillTimeEffects(void* time, FnVoidPtr_t original);
void ExpireTimeEffectsFor(LocalPlayerContext& owner);
void ClearTimeEffectRequests();

} // namespace mhw_ally
