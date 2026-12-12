#pragma once

#include "mhw_ally/engine/functions.h"

namespace mhw_ally {

void CastFishingLine(void* controller, FnVoidPtr_t original);
void ReleaseFishingLine(void* controller, FnVoidPtr_t original);
void PrepareFishingCast(void* controller);
void SetFishingHooked(void* fishing);
void* ResolveFishingPlayer(void* players);
std::uint8_t UpdateFishingFish(void* fish, FnUPlayerU8_t original);
void RunFishingPulse(void* fishing, std::uint8_t vibration, void(__fastcall* original)(void*, std::uint8_t));
void ApplyFishingProfile(void* fishing, const void* profile, void(__fastcall* original)(void*, const void*));
void ResetFishingStage();

} // namespace mhw_ally
