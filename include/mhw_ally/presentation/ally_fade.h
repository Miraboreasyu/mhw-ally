#pragma once

#include "mhw_ally/engine/functions.h"

namespace mhw_ally {

struct LocalPlayerContext;

std::uint8_t RunDeathAction(void* action, FnUPlayerU8_t original);
using FnLinearFade_t = void(__fastcall*)(void*, float, std::uint32_t);
void* PlayerFadeSystem(LocalPlayerContext* owner);
void StartPlayerBlendFade(void* fade, float duration, float hold, float release,
                          std::uint32_t startEase, std::uint32_t endEase, FnCFadeStart_t original);
void StartPlayerLinearFade(void* fade, float duration, std::uint32_t easing, FnLinearFade_t original);
void TickPlayerFades(void* nativeFade);
bool ShouldDrawPlayerFade(const void* imagePlane, const LocalPlayerContext* view);
void RetirePlayerFade(LocalPlayerContext& owner);

extern "C" void CompareDeathFadeCompletion();

} // namespace mhw_ally
