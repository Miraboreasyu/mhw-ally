#include "ally_hud.h"

#include "ally_state.h"
#include "engine_1523.h"
#include "game_hooks.h"

#include <iterator>

namespace mhw_ally {
namespace {

SRWLOCK g_tracked_hud_lock = SRWLOCK_INIT;
constexpr auto kFirstTrackedKind = static_cast<std::size_t>(HudUnitKind::Gauge);
void* g_tracked_hud[static_cast<std::size_t>(HudUnitKind::Slinger) - kFirstTrackedKind + 1U] = {};
void* g_last_slinger_player = nullptr;

void* GetUnitRefManager() {
    return EngineFn<FnCUnitRefGetMgr_t>(g_base, kRvaFnCUnitRefGetMgr)();
}

void AssignUnitRef(void* csMgr, void* unit, void* slotAddr) {
    EngineFn<FnCUnitRefAssign_t>(g_base, kRvaFnCUnitRefAssign)(csMgr, unit, slotAddr);
}

bool NeedsPlayerRebind(const void* gui, std::size_t offset, const void* targetPl) {
    const void* current = CRefAt<void*>(gui, offset);
    return current && current != targetPl;
}

void RebindRawPlayerPtr(void* gui, std::size_t offset, void* targetPl) {
    if (NeedsPlayerRebind(gui, offset, targetPl)) RefAt<void*>(gui, offset) = targetPl;
}

void* BindGaugeComponent(std::uint8_t* gui, std::size_t offset, void* csMgr,
                         void* targetPl, std::uintptr_t dtiRva) {
    void* compMgr = static_cast<std::uint8_t*>(targetPl) + kOffUPlayerCompMgr;
    const auto find = EngineFn<FnCompMgrFind_t>(g_base, kRvaFnCompMgrFind);
    void* component = find(compMgr, reinterpret_cast<const void*>(g_base + dtiRva), 0U);
    RefAt<void*>(gui, offset) = component;
    AssignUnitRef(csMgr, component ? CRefAt<void*>(component, 0x30U) : targetPl,
                  gui + offset - 0x18U);
    return component;
}

void SnapGaugeMax(void* gui, std::size_t maxOffset, std::size_t flagOffset, float maximum) {
    if (maximum > 0.0f) {
        RefAt<float>(gui, maxOffset) = maximum;
        RefAt<float>(gui, maxOffset + sizeof(float)) = maximum > 0.01f ? maximum - 0.01f : 0.0f;
        RefAt<std::uint8_t>(gui, flagOffset) = 0U;
    }
}

void RebindGauge(std::uint8_t* gui, void* targetPl) {
    if (!NeedsPlayerRebind(gui, 0x2BC8U, targetPl)) return;
    void* csMgr = GetUnitRefManager();
    AssignUnitRef(csMgr, targetPl, gui + 0x2918U); // Sharpness
    AssignUnitRef(csMgr, targetPl, gui + 0x2BC8U); // Health
    void* hpMgr = BindGaugeComponent(gui, 0x2C00U, csMgr, targetPl, kRvaDtiCpHealthManager);
    BindGaugeComponent(gui, 0x2C28U, csMgr, targetPl, kRvaDtiCpHmDamageCheck);
    if (hpMgr) {
        const float maxHp = EngineFn<FnHealthMgrGetMaxHp_t>(g_base, kRvaFnHealthMgrGetMaxHp)(hpMgr);
        SnapGaugeMax(gui, 0x3040U, 0x303AU, maxHp);
    }

    AssignUnitRef(csMgr, targetPl, gui + 0x3090U); // Stamina
    void* stamCtrl = BindGaugeComponent(gui, 0x30C8U, csMgr, targetPl, kRvaDtiCpStaminaController);
    if (stamCtrl) {
        const float maxStam = EngineFn<FnFloatPtr_t>(g_base, kRvaFnStamMgrGetRuntimeMax)(stamCtrl);
        SnapGaugeMax(gui, 0x331CU, 0x3316U, maxStam);
    }
    AssignUnitRef(csMgr, targetPl, gui + 0x3370U); // Condition
    AssignUnitRef(csMgr, targetPl, gui + 0x33F8U); // Active skill
}

void ResetWeaponWidget(void* gui) {
    constexpr std::int32_t kNoWeaponWidget = 14;
    const auto prevWp = CRefAt<std::int32_t>(gui, 0x5FD0U);
    if (prevWp < 0 || prevWp >= kNoWeaponWidget) return;

    void** widgets = CRefAt<void**>(gui, 0x5FC8U);
    void* widget = widgets ? widgets[prevWp] : nullptr;
    void** vtable = widget ? CRefAt<void**>(widget, 0U) : nullptr;
    constexpr std::size_t kHideWidgetSlot = 0x68U / 8U;
    if (vtable && vtable[kHideWidgetSlot]) {
        reinterpret_cast<FnVoidPtr_t>(vtable[kHideWidgetSlot])(widget);
    }
    RefAt<std::int32_t>(gui, 0x5FD0U) = kNoWeaponWidget;
}

void RebindExGauge(std::uint8_t* gui, void* targetPl) {
    if (!NeedsPlayerRebind(gui, 0x5FD8U, targetPl)) return;
    void* csMgr = GetUnitRefManager();
    AssignUnitRef(csMgr, targetPl, gui + 0x5FD8U);

    constexpr std::size_t kWeaponControls[] = {
        0x28F0U, 0x2AF0U, 0x2EC0U, 0x2F30U, 0x3210U, 0x33C0U, 0x37B0U,
        0x3A60U, 0x3AE0U, 0x3D10U, 0x3F70U, 0x40E0U, 0x5D00U
    };
    for (auto offset : kWeaponControls) RebindRawPlayerPtr(gui, offset + 0x58U, targetPl);

    constexpr std::size_t kWhistleRefs[] = {0x4168U, 0x4690U, 0x4B30U};
    for (auto offset : kWhistleRefs) {
        if (CRefAt<void*>(gui, offset)) AssignUnitRef(csMgr, targetPl, gui + offset);
    }
    ResetWeaponWidget(gui);
}

void RebindItemWindow(std::uint8_t* gui, void* targetPl, LocalPlayerContext& targetCtx) {
    constexpr std::size_t kPlayerRef = 0x4548U;
    constexpr std::size_t kItemCursor = 0x3CF0U;
    constexpr std::size_t kAmmoCursor = 0x3CF4U;
    void* prevPl = CRefAt<void*>(gui, kPlayerRef);
    if (!prevPl || prevPl == targetPl) return;

    if (auto* prevCtx = g_players.FindByPlayer(prevPl)) {
        prevCtx->hud.item_bar_cursor = CRefAt<std::int32_t>(gui, kItemCursor);
        prevCtx->hud.ammo_bar_cursor = CRefAt<std::int32_t>(gui, kAmmoCursor);
        prevCtx->hud.valid = true;
    }
    AssignUnitRef(GetUnitRefManager(), targetPl, gui + kPlayerRef);
    RebindRawPlayerPtr(gui, 0x3F10U + 0x58U, targetPl);
    RebindRawPlayerPtr(gui, 0x40C0U + 0x58U, targetPl);
    if (targetCtx.hud.valid) {
        RefAt<std::int32_t>(gui, kItemCursor) = targetCtx.hud.item_bar_cursor;
        RefAt<std::int32_t>(gui, kAmmoCursor) = targetCtx.hud.ammo_bar_cursor;
    }
    EngineFn<FnVoidPtr_t>(g_base, kRvaFnHudItemWinRefreshItems)(gui);
    EngineFn<FnVoidPtr_t>(g_base, kRvaFnHudItemWinRefreshAmmo)(gui);
}

void RebindBowgunLockOn(void* gui, void* targetPl) {
    constexpr std::size_t kControls[] = {0x2980U, 0x2B90U, 0x2D50U, 0x31D0U, 0x33E0U};
    for (auto offset : kControls) RebindRawPlayerPtr(gui, offset + 0x58U, targetPl);
}

void RebindSlinger(void* gui, void* targetPl) {
    AcquireSRWLockExclusive(&g_tracked_hud_lock);
    const bool changed = g_last_slinger_player != targetPl;
    g_last_slinger_player = targetPl;
    ReleaseSRWLockExclusive(&g_tracked_hud_lock);
    if (!changed) return;

    void* holder = static_cast<std::uint8_t*>(targetPl) + kOffUPlayerSlingerHolder;
    const std::uint32_t slingerType = CRefAt<std::uint32_t>(holder, kOffSlingerHolderType);
    const std::int32_t curAmmo = (slingerType < 0x28U)
        ? CRefAt<std::int32_t>(holder, 0x10U + static_cast<std::size_t>(slingerType) * 0x18U) : 0;
    const std::uint8_t inf = CRefAt<std::uint8_t>(holder, kOffSlingerHolderInfFlag);
    const std::int32_t mode = (curAmmo > 0 || inf != 0U) ? 0 : 3;
    EngineFn<FnUGuiHudSlingerApplyMsg_t>(g_base, kRvaHookUGuiHudSlingerApplyMsg)(gui, holder, mode);
}

} // namespace

HudUnitKind ClassifyHudUnit(const void* gui) noexcept {
    if (!gui || !g_base) return HudUnitKind::None;
    const auto vftRva = reinterpret_cast<std::uintptr_t>(CRefAt<void*>(gui, 0U)) - g_base;
    switch (vftRva) {
    case kRvaVftUGuiHudGauge: return HudUnitKind::Gauge;
    case kRvaVftUGuiHudExGauge: return HudUnitKind::ExGauge;
    case kRvaVftUGuiHudItemWindow: return HudUnitKind::ItemWindow;
    case kRvaVftUGuiHudLockOn: return HudUnitKind::LockOn;
    case kRvaVftUGuiHudWeaponLockOn: return HudUnitKind::WeaponLockOn;
    case kRvaVftUGuiHudBowLockOn: return HudUnitKind::BowLockOn;
    case kRvaVftUGuiHudBowgunLockOn: return HudUnitKind::BowgunLockOn;
    case kRvaVftUGuiHudRodLockOn: return HudUnitKind::RodLockOn;
    case kRvaVftUGuiHudTargetCamera: return HudUnitKind::TargetCamera;
    case kRvaVftUGuiHudSlinger: return HudUnitKind::Slinger;
    case kRvaVftUGuiHudItemRingShortcut:
    case kRvaVftUGuiHudItemRingShortcutPC:
    case kRvaVftUGuiHudRadar:
    case kRvaVftUGuiHudName:
    case kRvaVftUGuiHudNameHead:
    case kRvaVftUGuiHudIconHead:
    case kRvaVftUGuiHudOperations:
    case kRvaVftUGuiHudBallistaLockOn:
    case kRvaVftUGuiHudTrialList:
    case kRvaVftUGuiHudPopIcon:
    case kRvaVftUGuiHudPopInfo:
    case kRvaVftUGuiHudRideGauge:
    case kRvaVftUGuiHudFrost:
    case kRvaVftUGuiHudActiveSkill:
    case kRvaVftUGuiHudDamage:
    case kRvaVftUGuiHudBinoculars:
        return HudUnitKind::Dynamic;
    default:
        return HudUnitKind::None;
    }
}

void PrepareHudUnitForFocus(void* gui, HudUnitKind kind, LocalPlayerContext& targetCtx) {
    if (kind <= HudUnitKind::Dynamic || !gui) return;
    const auto index = static_cast<std::size_t>(kind) - kFirstTrackedKind;
    AcquireSRWLockExclusive(&g_tracked_hud_lock);
    g_tracked_hud[index] = gui;
    ReleaseSRWLockExclusive(&g_tracked_hud_lock);

    if ((kind == HudUnitKind::ItemWindow || kind == HudUnitKind::Slinger) &&
        CRefAt<std::int32_t>(gui, kOffUMhGuiState) == 0) return;
    void* sPl = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
    void* targetPl = targetCtx.IsHost() ? GetHostMainPlayer(sPl)
                                       : targetCtx.identity.player.load(std::memory_order_acquire);
    if (!IsUnitLive(targetPl)) return;

    auto* base = static_cast<std::uint8_t*>(gui);
    switch (kind) {
    case HudUnitKind::Gauge:
        RebindGauge(base, targetPl);
        break;
    case HudUnitKind::ExGauge:
        RebindExGauge(base, targetPl);
        break;
    case HudUnitKind::ItemWindow:
        RebindItemWindow(base, targetPl, targetCtx);
        break;
    case HudUnitKind::LockOn:
        if (CRefAt<void*>(gui, 0x2900U) != targetPl) {
            AssignUnitRef(GetUnitRefManager(), targetPl, base + 0x2900U);
        }
        RefAt<void*>(gui, 0x28F8U) = static_cast<std::uint8_t*>(targetPl) + kOffUPlayerAimRay;
        break;
    case HudUnitKind::WeaponLockOn:
    case HudUnitKind::BowLockOn:
    case HudUnitKind::BowgunLockOn:
    case HudUnitKind::RodLockOn:
    case HudUnitKind::TargetCamera:
        if (CRefAt<void*>(gui, 0x28F0U) != targetPl) {
            AssignUnitRef(GetUnitRefManager(), targetPl, base + 0x28F0U);
        }
        if (kind == HudUnitKind::BowgunLockOn) RebindBowgunLockOn(gui, targetPl);
        break;
    case HudUnitKind::Slinger:
        RebindSlinger(gui, targetPl);
        break;
    default:
        break;
    }
}

void RebindAllTrackedHudToHost() {
    void* tracked[std::size(g_tracked_hud)];
    AcquireSRWLockShared(&g_tracked_hud_lock);
    for (std::size_t i = 0; i < std::size(tracked); ++i) tracked[i] = g_tracked_hud[i];
    ReleaseSRWLockShared(&g_tracked_hud_lock);

    void* sPl = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
    if (!sPl || !IsUnitLive(GetHostMainPlayer(sPl))) return;

    auto& host = g_players.Host();
    HudFocusScope hudScope(&host);
    for (std::size_t i = 0; i < std::size(tracked); ++i) {
        void* gui = tracked[i];
        const auto kind = static_cast<HudUnitKind>(kFirstTrackedKind + i);
        if (IsUnitLive(gui) && ClassifyHudUnit(gui) == kind) {
            PrepareHudUnitForFocus(gui, kind, host);
        }
    }
}

void ClearTrackedHudUnits() noexcept {
    AcquireSRWLockExclusive(&g_tracked_hud_lock);
    for (auto& gui : g_tracked_hud) gui = nullptr;
    g_last_slinger_player = nullptr;
    ReleaseSRWLockExclusive(&g_tracked_hud_lock);
}

} // namespace mhw_ally
