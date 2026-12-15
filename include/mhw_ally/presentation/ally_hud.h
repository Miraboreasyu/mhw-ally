#pragma once

#include "mhw_ally/engine/functions.h"

namespace mhw_ally {

using FnGuiTransitionRequest = void(__fastcall*)(void*, void*, void*, void*);
void QueueActorGuiTransition(void* gui, void* first, void* second, void* unit, FnGuiTransitionRequest original);
using FnGuiTransitionCopy = void*(__fastcall*)(void*, void*);
void* CopyGuiTransition(void* entry, void* request, FnGuiTransitionCopy original);
extern "C" void DispatchActorGuiTransition();
extern "C" void DispatchWideRangeItemPrompt();
extern "C" void DispatchWideRangeItemResult();
extern "C" void DispatchWideRangeItemStat();

struct LocalPlayerContext;

enum class HudUnitKind : std::uint8_t {
    None, Dynamic, WorldDisplay, MenuSession, SelectWindow, Account, Tutorial, RadialShortcut,
    EquipPlMenu, Gauge, ExGauge, ItemWindow, LockOn, WeaponLockOn,
    BowLockOn, BowgunLockOn, RodLockOn, TargetCamera, Slinger, StatusSideBar
};

HudUnitKind ClassifyHudUnit(const void* gui) noexcept;
LocalPlayerContext* ResolveHudFocusContext(void* gui, HudUnitKind kind);
using FnHudMessage_t = void(__fastcall*)(void*, void*);
void RunOwnedHudMessage(void* gui, void* message, FnHudMessage_t original);
void QueueSelectWindow(void* gui, void* request, FnHudMessage_t original);
bool CanRunHudSessionOperation();
void ScheduleHudOperation(void* gui, FnVoidPtr_t original);
void QueuePlayerChat(void* chat, const char* message, float duration, std::uint32_t kind,
                     std::uint8_t flags, FnSChatShowMsg_t original);
void SubmitPlayerChat(LocalPlayerContext& view, FnSChatShowMsg_t original);
void PrepareHudUnitForFocus(void* gui, HudUnitKind kind, LocalPlayerContext& targetCtx);
void* CopyOwnedHudNotification(void* callback, void* destination);
void ReceiveHudNotification(void* callback);
void RecordHudEventCode(void* gui, std::int32_t code);
void SubmitHudPresentation(LocalPlayerContext& view);
void ProcessRadialItemForFocus(void* gui, LocalPlayerContext& actor, FnVoidPtr_t original);
void SelectAmmoItemForFocus(void* gui, std::uint32_t itemId, LocalPlayerContext& actor,
                           FnSMhGuiSelectAmmo_t original);
void* ResolveBallistaAmmoOperand(bool viewed);
void RebindAllTrackedHudToHost();
void RefreshControlledItemWindow(LocalPlayerContext& owner);
void ApplyPouchHudRefreshForFocus(void* closure, FnVoidPtr_t original);
void RefreshRadialShortcutForFocus(void* shortcutGui);
void ClearTrackedHudUnits() noexcept;
void BindStatusSideBarOriginals(FnVoidPtr_t loadStartMenu, FnVoidPtr_t refreshEquipWork) noexcept;
void RunStatusSideBarLoadStartMenu(void* sidebar, FnVoidPtr_t original);
void RunStatusSideBarRefresh(void* sidebar, FnVoidPtr_t original);
void SanitizeHudNameHeadEntries(void* gui) noexcept;

} // namespace mhw_ally
