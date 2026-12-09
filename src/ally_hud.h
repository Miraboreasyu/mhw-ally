#pragma once

#include <cstdint>

namespace mhw_ally {

struct LocalPlayerContext;

enum class HudUnitKind : std::uint8_t {
    None, Dynamic, Gauge, ExGauge, ItemWindow, LockOn, WeaponLockOn, BowLockOn, BowgunLockOn, RodLockOn,
    TargetCamera, Slinger
};

HudUnitKind ClassifyHudUnit(const void* gui) noexcept;
void PrepareHudUnitForFocus(void* gui, HudUnitKind kind, LocalPlayerContext& targetCtx);
void RebindAllTrackedHudToHost();
void ClearTrackedHudUnits() noexcept;

} // namespace mhw_ally
