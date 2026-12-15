#pragma once

// ============================================================================
//  Internal declarations shared between overlay_ui.cpp and overlay_ui_panels.cpp
// ============================================================================

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "mhw_ally_api.h"
#include "mhw_overlay_api.h"

#include <cstdint>

namespace mhw_ally {

struct LocalPlayerContext;

const char* WeaponTypeName(std::int32_t wpType);
const char* SharpnessColorName(std::uint32_t lvl);
const char* InteractKindName(std::int32_t kind);

void DrawSubDisplayPanel(const MhwOverlayUiApi* ui, float uiScale);
void DrawLegacyViewportLabPanel(const MhwOverlayUiApi* ui, float uiScale);
void DrawControlProfilePanel(const MhwOverlayUiApi* ui, float uiScale, LocalPlayerContext& ally);
void DrawMealAndLoadoutPanel(const MhwOverlayUiApi* ui, float uiScale, LocalPlayerContext& ally,
                             std::int32_t state, MhwAllyLoadoutSpec& loadoutSpec);
void DrawCombatAndInteractPanel(const MhwOverlayUiApi* ui, float uiScale, LocalPlayerContext& ally,
                                std::int32_t state);
void DrawLiveTelemetryPanel(const MhwOverlayUiApi* ui, float uiScale, LocalPlayerContext& ally,
                            const MhwAllyObservation& obs, bool hasObs);

} // namespace mhw_ally
