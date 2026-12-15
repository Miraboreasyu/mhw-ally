#include "mhw_ally/presentation/ally_hud.h"

#include "mhw_ally/core/ally_state.h"
#include "mhw_ally/presentation/ally_presentation.h"
#include "mhw_ally/core/ally_object_scope.h"
#include "mhw_ally/engine/functions.h"
#include "mhw_ally/engine/globals.h"
#include "mhw_ally/engine/hooks/hud_ui_rvas.h"
#include "mhw_ally/engine/memory.h"
#include "mhw_ally/engine/offsets.h"
#include "mhw_ally/hooks/game_hooks.h"
#include "mhw_ally/core/hook_engine.h"

#include <iterator>
#include <optional>
#include <string>
#include <utility>

namespace mhw_ally {

namespace {

constexpr std::size_t kGuiTransitionFirst = 0x8F68U;
constexpr std::size_t kGuiTransitionStride = 0xB8U;
constexpr std::size_t kGuiTransitionCapacity = 64U;

struct GuiTransitionActor {
    const void* gui = nullptr;
    PlayerContextRef actor;
};

std::mutex g_gui_transition_mutex;
std::array<GuiTransitionActor, kGuiTransitionCapacity> g_gui_transition_actors;
thread_local GuiTransitionActor g_gui_transition_request;

GuiTransitionActor* FindGuiTransitionActor(const void* gui, const void* entry) {
    const auto first = reinterpret_cast<std::uintptr_t>(gui) + kGuiTransitionFirst;
    const auto offset = reinterpret_cast<std::uintptr_t>(entry) - first;
    if (!gui || offset >= kGuiTransitionStride * kGuiTransitionCapacity ||
        offset % kGuiTransitionStride != 0U) return nullptr;
    return &g_gui_transition_actors[offset / kGuiTransitionStride];
}

} // namespace

void QueueActorGuiTransition(void* gui, void* first, void* second, void* unit, FnGuiTransitionRequest original) {
    auto* actor = CurrentSimContext();
    const GuiTransitionActor request{actor ? gui : nullptr, PlayerContextRef(actor)};
    struct Restore {
        GuiTransitionActor previous;
        ~Restore() { g_gui_transition_request = previous; }
    } restore{std::exchange(g_gui_transition_request, request)};
    original(gui, first, second, unit);
}

void* CopyGuiTransition(void* entry, void* request, FnGuiTransitionCopy original) {
    auto* result = original(entry, request);
    const auto* gui = ReadGlobalPtr(g_base, kRvaGlobalSMhGui);
    if (auto* record = FindGuiTransitionActor(gui, entry)) {
        std::lock_guard<std::mutex> lock(g_gui_transition_mutex);
        *record = gui == g_gui_transition_request.gui ? g_gui_transition_request : GuiTransitionActor{};
    }
    return result;
}

extern "C" void __fastcall OpenActorGuiTransition(void* unit, void* argument, const void* entry) {
    DetourActiveGuard guard;
    const auto* gui = ReadGlobalPtr(g_base, kRvaGlobalSMhGui);
    GuiTransitionActor captured{};
    if (auto* record = FindGuiTransitionActor(gui, entry)) {
        std::lock_guard<std::mutex> lock(g_gui_transition_mutex);
        captured = std::exchange(*record, {});
    }
    auto* actor = captured.actor.Get();
    if (captured.gui == gui && gui && (!actor || actor != &PresentationView())) return;
    SimContextScope scope(actor, kSimFlagNone, 0.0f, actor != nullptr);
    EngineFn<FnUnitOnMessage_t>(g_base, kRvaFnGuiTransitionOpen)(unit, argument);
}
namespace {

SRWLOCK g_tracked_hud_lock = SRWLOCK_INIT;
constexpr auto kFirstTrackedKind = static_cast<std::size_t>(HudUnitKind::Gauge);
constexpr auto kLastTrackedKind = static_cast<std::size_t>(HudUnitKind::StatusSideBar);
void* g_tracked_hud[kLastTrackedKind - kFirstTrackedKind + 1U] = {};
void* g_last_slinger_player = nullptr;

constexpr std::size_t kOffEquipPlMenuTargetKind = 0x28F0U;
constexpr std::size_t kOffStatusSideBarMode = 0x28F4U;

constexpr bool IsPlayerStatusSideBarMode(std::uint32_t mode) noexcept {
    return mode == 0x02U || mode == 0x06U || mode == 0x26U;
}

struct StatusSideBarSnapshot {
    void* gui = nullptr;
    void* player = nullptr;
    std::uint32_t mode = 0U;
    std::int32_t atk = 0;
    std::int32_t def = 0;
    std::int32_t aff = 0;
    std::int32_t elem = 0;
};

StatusSideBarSnapshot g_sidebar_snapshot{};
FnVoidPtr_t g_orig_sidebar_load_start_menu = nullptr;
FnVoidPtr_t g_orig_sidebar_refresh_equip = nullptr;

LocalPlayerContext* ResolvePlayerStatusFocusContext() noexcept {
    return g_focus.IsViewingAlly() ? g_focus.GetViewFocusContext() : g_focus.GetControlFocusContext();
}

struct HudNotification {
    std::int32_t id;
    std::uint8_t mode;
};

struct HudRequests {
    PlayerContextRef owner;
    std::uint32_t token = 0;
    std::deque<HudNotification> notifications;
    std::optional<std::int32_t> event_code;
    bool operation = false;
};

struct ChatRequest {
    std::string message;
    float duration;
    std::uint32_t kind;
    std::uint8_t flags;
};

struct PlayerChat {
    PlayerContextRef owner;
    std::deque<ChatRequest> messages;
};

struct PresentedEventCode {
    PlayerContextRef owner;
    void* child = nullptr;
    std::int32_t code = 0;
    std::int32_t previous = 0;
};

std::mutex g_hud_request_mutex;
std::array<HudRequests, kMaxLocalPlayers> g_hud_requests;
std::array<PlayerChat, kMaxLocalPlayers> g_player_chat;
std::unordered_map<void*, PlayerContextRef> g_hud_sessions;
void* g_select_window = nullptr;
PresentedEventCode g_presented_event;
std::uint32_t g_next_hud_token = 1;

HudRequests& RequestsFor(LocalPlayerContext& owner) {
    auto& requests = g_hud_requests[owner.identity.slot_id];
    if (requests.owner.Get() != &owner) {
        requests = {};
        requests.owner = PlayerContextRef(&owner);
        // The native closure copies these three padding bytes with its arguments.
        if (g_next_hud_token < 0xFFFFFFU) requests.token = g_next_hud_token++;
    }
    return requests;
}

extern "C" void __fastcall ShowWideRangeItemPrompt(void* ui, std::uint32_t type, void* player) {
    DetourActiveGuard guard;
    auto* actor = FindLiveLocalActor(player);
    if (actor && actor != CurrentViewFocusContext()) return;
    using Show = void(__fastcall*)(void*, std::uint32_t);
    EngineFn<Show>(g_base, kRvaFnWideRangeItemPrompt)(ui, type);
}

extern "C" void __fastcall ShowWideRangeItemResult(void* ui, std::uint32_t type, std::uint32_t amount, void* player) {
    DetourActiveGuard guard;
    auto* actor = FindLiveLocalActor(player);
    if (actor && actor != CurrentViewFocusContext()) return;
    using Show = void(__fastcall*)(void*, std::uint32_t, std::uint32_t);
    EngineFn<Show>(g_base, kRvaFnWideRangeItemResult)(ui, type, amount);
}

void ShowHudNotification(void* gui, const HudNotification& notification) {
    if (auto* child = CRefAt<void*>(gui, 0x14090U); IsUnitLive(child)) {
        using FnShow = void(__fastcall*)(void*, std::int32_t, std::uint8_t);
        EngineFn<FnShow>(g_base, kRvaFnHudShowNotification)(child, notification.id, notification.mode);
    }
}

void ApplyHudEventCode(void* gui, std::int32_t code) {
    if (auto* child = CRefAt<void*>(gui, 0x13FA0U); IsUnitLive(child)) {
        RefAt<std::int32_t>(child, 0x2D708U) = code;
    }
}

void SubmitHudEventCode(void* child, LocalPlayerContext& view) {
    if (!IsUnitLive(child)) {
        g_presented_event = {};
        return;
    }
    auto& nativeCode = RefAt<std::int32_t>(child, 0x2D708U);
    auto* previousOwner = g_presented_event.owner.Get();
    if (g_presented_event.child != child || nativeCode != g_presented_event.code) {
        g_presented_event = {};
    } else if (previousOwner != &view) {
        if (previousOwner) {
            auto& pending = RequestsFor(*previousOwner).event_code;
            if (!pending) pending = g_presented_event.code;
        }
        nativeCode = g_presented_event.previous;
        g_presented_event = {};
    }

    auto& code = RequestsFor(view).event_code;
    if (code) {
        const auto previous = g_presented_event.child ? g_presented_event.previous : nativeCode;
        g_presented_event = {PlayerContextRef(&view), child, *code, previous};
        nativeCode = *code;
        code.reset();
    }
}

void ForgetHudSession(void* gui) {
    g_hud_sessions.erase(gui);
    if (g_select_window == gui) g_select_window = nullptr;
}

constexpr std::size_t kGuiItemWindow = 0x140C0U;
constexpr std::size_t kPendingAmmoCraft = 0x14988U;
constexpr std::size_t kPendingAmmoCraftAll = 0x1498CU;
constexpr std::size_t kItemWindowPlayer = 0x4548U;
constexpr std::size_t kItemWindowItemCursor = 0x3CF0U;
constexpr std::size_t kItemWindowAmmoCursor = 0x3CF4U;
constexpr std::size_t kItemWindowSelectedAmmo = 0x31CCU;
constexpr std::size_t kItemWindowSpecialAmmo = 0x4537U;
constexpr std::size_t kItemWindowSiegeAmmo = 0x4538U;

void* GetContextPlayer(const LocalPlayerContext& ctx) {
    return ctx.IsHost() ? GetHostMainPlayer(ReadGlobalPtr(g_base, kRvaGlobalSPlayer))
                        : ctx.identity.player.load(std::memory_order_acquire);
}

void SaveItemWindowCursors(const void* window, LocalPlayerContext& ctx) {
    ctx.hud.item_bar_cursor = CRefAt<std::int32_t>(window, kItemWindowItemCursor);
    ctx.hud.ammo_bar_cursor = CRefAt<std::int32_t>(window, kItemWindowAmmoCursor);
}

class PreserveAmmoCraftRequest {
public:
    explicit PreserveAmmoCraftRequest(void* gui)
        : recipe_(RefAt<std::int32_t>(gui, kPendingAmmoCraft)),
          craft_all_(RefAt<std::uint8_t>(gui, kPendingAmmoCraftAll)),
          saved_recipe_(recipe_), saved_craft_all_(craft_all_) {}

    ~PreserveAmmoCraftRequest() {
        recipe_ = saved_recipe_;
        craft_all_ = saved_craft_all_;
    }

private:
    std::int32_t& recipe_;
    std::uint8_t& craft_all_;
    std::int32_t saved_recipe_;
    std::uint8_t saved_craft_all_;
};

class RadialAmmoState {
public:
    explicit RadialAmmoState(LocalPlayerContext& actor) : actor_(&actor) {
        void* player = GetContextPlayer(actor);
        if (!IsUnitLive(player)) return;
        if ((CRefAt<std::uint32_t>(player, kOffUPlayerSpecialFlags7) & (1U << 13)) != 0U) {
            ballista_ctrl_ = CRefAt<void*>(player, kOffUPlayerHmCtrl);
            if (ballista_ctrl_) ballista_item_ = CRefAt<std::uint32_t>(ballista_ctrl_, kOffPlMasterBallistaAmmo);
        }
        void* weapon = CRefAt<void*>(player, kOffUPlayerCurWeapon);
        if (!IsUnitLive(weapon)) return;
        const auto type = EngineFn<FnUPlayerGetWpType_t>(g_base, kRvaFnUPlayerGetWeaponType)(player);
        if (type == 11) weapon_item_ = &RefAt<std::uint32_t>(weapon, kOffUWpBowSelectedCoatingItem);
        if (type == 12 || type == 13) weapon_item_ = &RefAt<std::uint32_t>(weapon, kOffUWpGunSelAmmoItemId);
        if (weapon_item_) selected_item_ = *weapon_item_;
    }

    bool IsActor(const LocalPlayerContext& actor) const { return actor_ == &actor; }
    bool IsUsingBallista() const { return ballista_ctrl_ != nullptr; }

    void Select(std::uint32_t itemId) {
        if (ballista_ctrl_) ballista_item_ = itemId;
        else selected_item_ = itemId;
        Apply();
    }

    void Apply() const {
        if (weapon_item_) *weapon_item_ = selected_item_;
        if (ballista_ctrl_) {
            using FnSetBallistaAmmo_t = void(__fastcall*)(void*, std::uint32_t);
            EngineFn<FnSetBallistaAmmo_t>(g_base, kRvaFnPlMasterSetBallistaAmmo)(ballista_ctrl_, ballista_item_);
            if (IsBallistaAmmo(ballista_item_)) {
                actor_->hud.ballista_ammo_id = ballista_item_;
                if (actor_ == g_focus.GetControlFocusContext()) {
                    if (void* gui = ReadGlobalPtr(g_base, kRvaGlobalSMhGui)) {
                        RefAt<std::uint32_t>(gui, kOffSMhGuiBallistaAmmo) = ballista_item_;
                    }
                }
            }
        }
    }

private:
    LocalPlayerContext* actor_;
    std::uint32_t* weapon_item_ = nullptr;
    void* ballista_ctrl_ = nullptr;
    std::uint32_t selected_item_ = 0U;
    std::uint32_t ballista_item_ = 0U;
};

thread_local RadialAmmoState* g_radial_ammo = nullptr;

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
    void* prevPl = CRefAt<void*>(gui, kItemWindowPlayer);
    if (!prevPl || prevPl == targetPl) return;

    if (auto* prevCtx = g_players.FindByPlayer(prevPl)) {
        SaveItemWindowCursors(gui, *prevCtx);
    }
    AssignUnitRef(GetUnitRefManager(), targetPl, gui + kItemWindowPlayer);
    RebindRawPlayerPtr(gui, 0x3F10U + 0x58U, targetPl);
    RebindRawPlayerPtr(gui, 0x40C0U + 0x58U, targetPl);
    RefAt<std::int32_t>(gui, kItemWindowItemCursor) = targetCtx.hud.item_bar_cursor;
    RefAt<std::int32_t>(gui, kItemWindowAmmoCursor) = targetCtx.hud.ammo_bar_cursor;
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

bool QueryPlayerDisplayStatTuple(const void* player, std::int32_t& atk, std::int32_t& def,
                                 std::int32_t& aff, std::int32_t& elem) noexcept {
    if (!IsUnitLive(player) || !g_base) return false;
    const void* statusMgr = CRefAt<const void*>(player, kOffUPlayerStatusMgr);
    if (!statusMgr) return false;
    using FnGetStatFloat_t = float(__fastcall*)(const void*);
    using FnGetTotalDef_t = float(__fastcall*)(const void*, std::uint8_t);
    using FnGetStatI32_t = std::int32_t(__fastcall*)(const void*);
    atk = static_cast<std::int32_t>(
        EngineFn<FnGetStatFloat_t>(g_base, kRvaFnStatusMgrGetDisplayAtk)(statusMgr));
    def = static_cast<std::int32_t>(
        EngineFn<FnGetTotalDef_t>(g_base, kRvaFnStatusMgrGetTotalDef)(statusMgr, 0U));
    aff = static_cast<std::int32_t>(
        EngineFn<FnGetStatFloat_t>(g_base, kRvaFnStatusMgrGetDisplayAff)(statusMgr));
    elem = EngineFn<FnGetStatI32_t>(g_base, kRvaFnStatusMgrGetDisplayElem)(statusMgr);
    return true;
}

void RecordStatusSideBarSnapshot(void* gui, void* player, std::uint32_t mode) noexcept {
    std::int32_t atk = 0;
    std::int32_t def = 0;
    std::int32_t aff = 0;
    std::int32_t elem = 0;
    if (!QueryPlayerDisplayStatTuple(player, atk, def, aff, elem)) return;
    AcquireSRWLockExclusive(&g_tracked_hud_lock);
    g_sidebar_snapshot = {gui, player, mode, atk, def, aff, elem};
    ReleaseSRWLockExclusive(&g_tracked_hud_lock);
}

void RebindStatusSideBar(void* gui, void* targetPl) {
    const auto state = CRefAt<std::int32_t>(gui, kOffUMhGuiState);
    if (state != 1 && state != 2) return;

    const auto mode = CRefAt<std::uint32_t>(gui, kOffStatusSideBarMode);
    if (!IsPlayerStatusSideBarMode(mode)) {
        AcquireSRWLockExclusive(&g_tracked_hud_lock);
        if (g_sidebar_snapshot.gui == gui) g_sidebar_snapshot = {};
        ReleaseSRWLockExclusive(&g_tracked_hud_lock);
        return;
    }

    std::int32_t atk = 0;
    std::int32_t def = 0;
    std::int32_t aff = 0;
    std::int32_t elem = 0;
    if (!QueryPlayerDisplayStatTuple(targetPl, atk, def, aff, elem)) return;

    bool needFullLoad = false;
    bool needStatRefresh = false;
    FnVoidPtr_t loadFn = nullptr;
    FnVoidPtr_t refreshFn = nullptr;
    AcquireSRWLockExclusive(&g_tracked_hud_lock);
    needFullLoad = (g_sidebar_snapshot.gui != gui ||
                    g_sidebar_snapshot.player != targetPl ||
                    g_sidebar_snapshot.mode != mode);
    needStatRefresh = !needFullLoad &&
                      (g_sidebar_snapshot.atk != atk ||
                       g_sidebar_snapshot.def != def ||
                       g_sidebar_snapshot.aff != aff ||
                       g_sidebar_snapshot.elem != elem);
    if (needFullLoad || needStatRefresh) {
        g_sidebar_snapshot = {gui, targetPl, mode, atk, def, aff, elem};
    }
    loadFn = g_orig_sidebar_load_start_menu;
    refreshFn = g_orig_sidebar_refresh_equip;
    ReleaseSRWLockExclusive(&g_tracked_hud_lock);

    if (needFullLoad) {
        if (mode == 0x26U && loadFn) {
            loadFn(gui);
        } else if (refreshFn) {
            refreshFn(gui);
        }
    } else if (needStatRefresh && refreshFn) {
        refreshFn(gui);
    }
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
    case kRvaVftUGuiStatusSideBar: return HudUnitKind::StatusSideBar;
    case kRvaVftUGuiEquipPlMenu: return HudUnitKind::EquipPlMenu;
    case kRvaVftUGuiHudItemRingShortcut:
    case kRvaVftUGuiHudItemRingShortcutPC:
    case kRvaVftUGuiCraft:
    case kRvaVftUGuiItemMakeShortcut:
    case kRvaVftUGuiRingStatus:
        return HudUnitKind::RadialShortcut;
    case kRvaVftUGuiHudIconBarter:
    case kRvaVftUGuiHudPhoto:
    case kRvaVftUGuiHudCustomize:
    case kRvaVftUGuiHudWTalkChoice:
    case kRvaVftUGuiHudItemBase:
    case kRvaVftUGuiHudQuestInfo:
    case kRvaVftUGuiCharaMake:
        return HudUnitKind::MenuSession;
    case kRvaVftUGuiCommonSelectWindow:
        return HudUnitKind::SelectWindow;
    case kRvaVftUGuiHudStartMenuIcon:
        return HudUnitKind::RadialShortcut;
    case kRvaVftUGuiHudLoginBonus:
    case kRvaVftUGuiHudVoiceChat:
        return HudUnitKind::Account;
    case kRvaVftUGuiHudTutorial:
    case kRvaVftUGuiHudTutorialParts:
        return HudUnitKind::Tutorial;
    case kRvaVftUGuiHudResultMenu:
    case kRvaVftUGuiHudClock:
    case kRvaVftUGuiHudQuest:
        return HudUnitKind::WorldDisplay;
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

void* CopyOwnedHudNotification(void* callback, void* destination) {
    std::uint32_t token = 0;
    if (auto* owner = CurrentSimContext(); owner && g_players.AnyNonIdleAlly()) {
        std::lock_guard<std::mutex> lock(g_hud_request_mutex);
        token = RequestsFor(*owner).token;
        if (!token) token = 0xFFFFFFU;
    }
    std::memcpy(static_cast<std::uint8_t*>(callback) + 0x15U, &token, 3U);
    using FnCopy = void*(__fastcall*)(void*, void*);
    return EngineFn<FnCopy>(g_base, kRvaFnCopyHudNotification)(callback, destination);
}

void ReceiveHudNotification(void* callback) {
    const HudNotification notification{CRefAt<std::int32_t>(callback, 0x10U),
                                       CRefAt<std::uint8_t>(callback, 0x14U)};
    std::uint32_t token = 0;
    std::memcpy(&token, static_cast<const std::uint8_t*>(callback) + 0x15U, 3U);
    if (!token) {
        ShowHudNotification(CRefAt<void*>(callback, 8U), notification);
        return;
    }
    std::lock_guard<std::mutex> lock(g_hud_request_mutex);
    for (auto& requests : g_hud_requests) {
        if (requests.token == token && requests.owner.Get()) {
            requests.notifications.push_back(notification);
            return;
        }
    }
}

void RecordHudEventCode(void* gui, std::int32_t code) {
    if (auto* owner = CurrentSimContext(); owner && g_players.AnyActiveAlly()) {
        std::lock_guard<std::mutex> lock(g_hud_request_mutex);
        RequestsFor(*owner).event_code = code;
        return;
    }
    ApplyHudEventCode(gui, code);
}

void SubmitHudPresentation(LocalPlayerContext& view) {
    auto* gui = ReadGlobalPtr(g_base, kRvaGlobalSMhGui);
    if (!gui) return;
    const PlayerContextRef generation(&view);
    std::deque<HudNotification> notifications;
    bool operation = false;
    {
        std::lock_guard<std::mutex> lock(g_hud_request_mutex);
        auto* child = CRefAt<void*>(gui, 0x13FA0U);
        if (!g_players.AnyNonIdleAlly()) {
            if (child == g_presented_event.child && IsUnitLive(child) &&
                CRefAt<std::int32_t>(child, 0x2D708U) == g_presented_event.code) {
                RefAt<std::int32_t>(child, 0x2D708U) = g_presented_event.previous;
            }
            g_presented_event = {};
            return;
        }
        auto& requests = RequestsFor(view);
        if (IsUnitLive(CRefAt<void*>(gui, 0x14090U))) notifications.swap(requests.notifications);
        SubmitHudEventCode(child, view);
        if (IsUnitLive(child)) operation = std::exchange(requests.operation, false);
    }
    HudFocusScope scope(generation.Get());
    for (const auto& notification : notifications) {
        if (generation.Get() != &view) return;
        ShowHudNotification(gui, notification);
    }
    if (operation && generation.Get() == &view) {
        // The original scheduled closure only captures the GUI singleton.
        struct HudOperation { void* vtable; void* gui; };
        HudOperation callback{nullptr, gui};
        EngineFn<FnVoidPtr_t>(g_base, kRvaFnApplyHudOperation)(&callback);
    }
}

LocalPlayerContext* ResolveHudFocusContext(void* gui, HudUnitKind kind) {
    if (kind == HudUnitKind::None || g_shutting_down.load(std::memory_order_acquire) ||
        !g_players.AnyNonIdleAlly()) return nullptr;
    if (kind == HudUnitKind::WorldDisplay || kind == HudUnitKind::Tutorial) return &PresentationView();
    if (kind == HudUnitKind::Account) return &g_players.Host();
    if (kind == HudUnitKind::MenuSession || kind == HudUnitKind::SelectWindow) {
        auto* owner = CurrentHudFocusContext();
        if (!owner) owner = CurrentRecipientContext();
        if (!owner) owner = CurrentSimContext();
        if (!owner) owner = CurrentControlFocusContext();
        std::lock_guard<std::mutex> lock(g_hud_request_mutex);
        if (kind == HudUnitKind::SelectWindow && CRefAt<std::uint64_t>(gui, 0x2C38U) == 0U &&
            (CRefAt<std::uint32_t>(gui, 0x2298U) & 0x80000011U) == 0U) {
            ForgetHudSession(gui);
            return owner;
        }
        auto& session = g_hud_sessions[gui];
        if (auto* current = session.Get()) return current;
        session = PlayerContextRef(owner);
        return owner;
    }
    if (kind == HudUnitKind::ItemWindow || kind == HudUnitKind::RadialShortcut) {
        return g_focus.GetControlFocusContext();
    }
    if (kind == HudUnitKind::EquipPlMenu) {
        return CRefAt<std::uint32_t>(gui, kOffEquipPlMenuTargetKind) == 1U
            ? &g_players.Host()
            : ResolvePlayerStatusFocusContext();
    }
    if (kind == HudUnitKind::StatusSideBar) {
        return IsPlayerStatusSideBarMode(CRefAt<std::uint32_t>(gui, kOffStatusSideBarMode))
            ? ResolvePlayerStatusFocusContext()
            : &g_players.Host();
    }
    return g_focus.GetViewFocusContext();
}

void RunOwnedHudMessage(void* gui, void* message, FnHudMessage_t original) {
    const auto kind = ClassifyHudUnit(gui);
    if (kind == HudUnitKind::None || !message || !g_players.AnyActiveAlly()) {
        original(gui, message);
        return;
    }
    auto* owner = ResolveHudFocusContext(gui, kind);
    HudFocusScope scope(owner);
    using FnMessageId = std::uint32_t(__fastcall*)(const void*);
    const auto vft = CRefAt<FnMessageId*>(message, 0U);
    const auto id = vft[1](message);
    original(gui, message);
    if ((kind == HudUnitKind::MenuSession || kind == HudUnitKind::SelectWindow) && id == 0x4BU) {
        std::lock_guard<std::mutex> lock(g_hud_request_mutex);
        ForgetHudSession(gui);
    }
}

bool CanRunHudSessionOperation() {
    auto* actor = CurrentSimContext();
    if (!actor || !g_players.AnyNonIdleAlly()) return true;
    std::lock_guard<std::mutex> lock(g_hud_request_mutex);
    const auto session = g_hud_sessions.find(g_select_window);
    auto* owner = session == g_hud_sessions.end() ? nullptr : session->second.Get();
    return actor == (owner ? owner : CurrentControlFocusContext());
}

void QueueSelectWindow(void* gui, void* request, FnHudMessage_t original) {
    if (!g_players.AnyNonIdleAlly()) {
        original(gui, request);
        return;
    }
    auto* owner = CurrentHudFocusContext();
    if (!owner) owner = CurrentRecipientContext();
    if (!owner) owner = CurrentSimContext();
    {
        std::lock_guard<std::mutex> lock(g_hud_request_mutex);
        auto& session = g_hud_sessions[gui];
        if (CRefAt<std::uint64_t>(gui, 0x2C38U) == 0U &&
            (CRefAt<std::uint32_t>(gui, 0x2298U) & 0x80000011U) == 0U) session = {};
        if (auto* existing = session.Get()) {
            if (owner && owner != existing) return;
            owner = existing;
        } else {
            if (!owner) owner = CurrentControlFocusContext();
            session = PlayerContextRef(owner);
        }
        g_select_window = gui;
    }
    HudFocusScope scope(owner);
    original(gui, request);
}

void ScheduleHudOperation(void* gui, FnVoidPtr_t original) {
    if (auto* owner = CurrentSimContext(); owner && g_players.AnyNonIdleAlly()) {
        std::lock_guard<std::mutex> lock(g_hud_request_mutex);
        RequestsFor(*owner).operation = true;
        return;
    }
    original(gui);
}

void QueuePlayerChat(void* chat, const char* message, float duration, std::uint32_t kind,
                     std::uint8_t flags, FnSChatShowMsg_t original) {
    auto* owner = CurrentSimContext();
    if (!owner || !message || !g_players.AnyActiveAlly() ||
        chat != ReadGlobalPtr(g_base, kRvaGlobalSChat) || owner == &PresentationView()) {
        original(chat, message, duration, kind, flags);
        return;
    }
    std::lock_guard<std::mutex> lock(g_hud_request_mutex);
    auto& queue = g_player_chat[owner->identity.slot_id];
    if (queue.owner.Get() != owner) {
        queue.messages.clear();
        queue.owner = PlayerContextRef(owner);
    }
    queue.messages.push_back({message, duration, kind, flags});
}

void SubmitPlayerChat(LocalPlayerContext& view, FnSChatShowMsg_t original) {
    auto* chat = ReadGlobalPtr(g_base, kRvaGlobalSChat);
    if (!chat) return;
    const PlayerContextRef generation(&view);
    std::deque<ChatRequest> messages;
    {
        std::lock_guard<std::mutex> lock(g_hud_request_mutex);
        auto& queue = g_player_chat[view.identity.slot_id];
        if (queue.owner.Get() == &view) queue.messages.swap(messages);
    }
    SimContextScope scope(generation.Get());
    for (const auto& message : messages) {
        if (!generation.Get()) return;
        original(chat, message.message.c_str(), message.duration, message.kind, message.flags);
    }
}

void PrepareHudUnitForFocus(void* gui, HudUnitKind kind, LocalPlayerContext& targetCtx) {
    if (kind < HudUnitKind::Gauge || !gui) return;
    const auto index = static_cast<std::size_t>(kind) - kFirstTrackedKind;
    AcquireSRWLockExclusive(&g_tracked_hud_lock);
    g_tracked_hud[index] = gui;
    ReleaseSRWLockExclusive(&g_tracked_hud_lock);

    if ((kind == HudUnitKind::ItemWindow || kind == HudUnitKind::Slinger ||
         kind == HudUnitKind::StatusSideBar) &&
        CRefAt<std::int32_t>(gui, kOffUMhGuiState) == 0) return;
    void* targetPl = GetContextPlayer(targetCtx);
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
    case HudUnitKind::StatusSideBar:
        RebindStatusSideBar(gui, targetPl);
        break;
    default:
        break;
    }
}

void ProcessRadialItemForFocus(void* gui, LocalPlayerContext& actor, FnVoidPtr_t original) {
    HudFocusScope hudScope(&actor);
    if (&actor == g_focus.GetControlFocusContext()) {
        original(gui);
        return;
    }

    PreserveAmmoCraftRequest preserveCraft(gui);
    RadialAmmoState ammo(actor);
    auto* previous = std::exchange(g_radial_ammo, &ammo);
    original(gui);
    g_radial_ammo = previous;
    ammo.Apply();
}

void SelectAmmoItemForFocus(void* gui, std::uint32_t itemId, LocalPlayerContext& actor,
                           FnSMhGuiSelectAmmo_t original) {
    auto& owner = *g_focus.GetControlFocusContext();
    auto& itemWindow = RefAt<void*>(gui, kGuiItemWindow);
    void* window = IsUnitLive(itemWindow) ? itemWindow : nullptr;
    if (&actor == &owner) {
        if (window) PrepareHudUnitForFocus(window, HudUnitKind::ItemWindow, actor);
        original(gui, itemId);
        if (window && CRefAt<void*>(window, kItemWindowPlayer) == GetContextPlayer(actor)) {
            SaveItemWindowCursors(window, actor);
        }
        return;
    }

    RadialAmmoState standaloneAmmo(actor);
    auto& ammo = g_radial_ammo && g_radial_ammo->IsActor(actor) ? *g_radial_ammo : standaloneAmmo;
    PreserveAmmoCraftRequest preserveCraft(gui);
    void* actorPlayer = GetContextPlayer(actor);
    void* ownerPlayer = GetContextPlayer(owner);
    if (!window || CRefAt<std::int32_t>(window, kOffUMhGuiState) == 0 ||
        !CRefAt<void*>(window, kItemWindowPlayer) || !IsUnitLive(actorPlayer) || !IsUnitLive(ownerPlayer)) {
        SimContextScope actorScope(&actor);
        HudFocusScope hudScope(&actor);
        void* savedWindow = std::exchange(itemWindow, nullptr);
        original(gui, itemId);
        itemWindow = savedWindow;
        return;
    }
    {
        SimContextScope actorScope(&actor);
        HudFocusScope hudScope(&actor);
        auto& special = RefAt<std::uint8_t>(window, kItemWindowSpecialAmmo);
        auto& siege = RefAt<std::uint8_t>(window, kItemWindowSiegeAmmo);
        const auto savedSpecial = std::exchange(special, std::uint8_t{0});
        const auto savedSiege = std::exchange(siege, static_cast<std::uint8_t>(ammo.IsUsingBallista()));
        PrepareHudUnitForFocus(window, HudUnitKind::ItemWindow, actor);
        original(gui, itemId);
        SaveItemWindowCursors(window, actor);
        if (CRefAt<std::uint32_t>(window, kItemWindowSelectedAmmo) == itemId) ammo.Select(itemId);
        special = savedSpecial;
        siege = savedSiege;
    }
    HudFocusScope hudScope(&owner);
    PrepareHudUnitForFocus(window, HudUnitKind::ItemWindow, owner);
    EngineFn<FnVoidPtr_t>(g_base, kRvaFnHudItemWinRebuildAmmoRows)(window);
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
    g_sidebar_snapshot = {};
    ReleaseSRWLockExclusive(&g_tracked_hud_lock);
    std::lock_guard<std::mutex> lock(g_hud_request_mutex);
    g_hud_sessions.clear();
    g_select_window = nullptr;
    g_presented_event = {};
    g_hud_requests = {};
    g_player_chat = {};
}

void RefreshControlledItemWindow(LocalPlayerContext& owner) {
    if (!owner.IsActive() || g_focus.GetControlFocusContext() != &owner) return;
    constexpr auto index = static_cast<std::size_t>(HudUnitKind::ItemWindow) - kFirstTrackedKind;
    AcquireSRWLockShared(&g_tracked_hud_lock);
    auto* window = g_tracked_hud[index];
    ReleaseSRWLockShared(&g_tracked_hud_lock);
    if (!IsUnitLive(window) || ClassifyHudUnit(window) != HudUnitKind::ItemWindow ||
        CRefAt<void*>(window, kItemWindowPlayer) != GetContextPlayer(owner)) return;
    HudFocusScope scope(&owner);
    EngineFn<FnVoidPtr_t>(g_base, kRvaFnHudItemWinRefreshItems)(window);
    EngineFn<FnVoidPtr_t>(g_base, kRvaFnHudItemWinRefreshAmmo)(window);
}

void ApplyPouchHudRefreshForFocus(void* closure, FnVoidPtr_t original) {
    if (!closure || g_shutting_down.load(std::memory_order_acquire) || !g_players.AnyNonIdleAlly()) {
        original(closure);
        return;
    }
    auto* focus = g_focus.GetControlFocusContext();
    HudFocusScope hudScope(focus);
    void* gui = CRefAt<void*>(closure, 0x08U);
    void* window = gui ? CRefAt<void*>(gui, kGuiItemWindow) : nullptr;
    if (!IsUnitLive(window)) window = nullptr;
    if (window && focus) {
        PrepareHudUnitForFocus(window, HudUnitKind::ItemWindow, *focus);
    }
    original(closure);
    if (window && focus && CRefAt<void*>(window, kItemWindowPlayer) == GetContextPlayer(*focus)) {
        SaveItemWindowCursors(window, *focus);
    }
}

void RefreshRadialShortcutForFocus(void* shortcutGui) {
    if (!shortcutGui) return;
    const bool focusHud = !g_shutting_down.load(std::memory_order_acquire) && g_players.AnyNonIdleAlly();
    HudFocusScope hudScope(focusHud ? g_focus.GetControlFocusContext() : nullptr);
    auto* sub = static_cast<std::uint8_t*>(shortcutGui) + 0x2A60U;
    const auto vft = CRefAt<FnVoidPtr_t*>(sub, 0U);
    if (vft && vft[1]) vft[1](sub);
}

void* ResolveBallistaAmmoOperand(bool viewed) {
    auto* gui = ReadGlobalPtr(g_base, kRvaGlobalSMhGui);
    auto* actor = viewed ? CurrentViewFocusContext() : CurrentSimContext();
    if (!actor || !gui || !g_players.AnyActiveAlly()) return gui;

    auto selected = actor->hud.ballista_ammo_id;
    if (!viewed && IsBallistaAmmo(CRefAt<std::uint32_t>(gui, kOffSMhGuiBallistaAmmo))) {
        selected = CRefAt<std::uint32_t>(gui, kOffSMhGuiBallistaAmmo);
    } else if (void* player = GetContextPlayer(*actor); IsUnitLive(player)) {
        if (const auto* ctrl = ResolveLocalPlMaster(*actor, player)) {
            const auto ammo = CRefAt<std::uint32_t>(ctrl, kOffPlMasterBallistaAmmo);
            if (IsBallistaAmmo(ammo)) selected = ammo;
        }
    }
    if (!viewed) actor->hud.ballista_ammo_id = selected;
    if (!viewed && !actor->ResidesInNativeSingletons()) {
        const auto alternate = selected == 0xCAU ? 0xCBU : 0xCAU;
        const auto& pouch = actor->inventory.pouch;
        if (pouch.GetCount(selected) == 0U && pouch.GetCount(alternate) != 0U) selected = alternate;
    }
    alignas(16) static thread_local std::uint8_t operand[kOffSMhGuiBallistaAmmo + sizeof(std::uint32_t)]{};
    RefAt<std::uint32_t>(operand, kOffSMhGuiBallistaAmmo) = selected;
    return operand;
}

void BindStatusSideBarOriginals(FnVoidPtr_t loadStartMenu, FnVoidPtr_t refreshEquipWork) noexcept {
    AcquireSRWLockExclusive(&g_tracked_hud_lock);
    g_orig_sidebar_load_start_menu = loadStartMenu;
    g_orig_sidebar_refresh_equip = refreshEquipWork;
    ReleaseSRWLockExclusive(&g_tracked_hud_lock);
}

void RunStatusSideBarLoadStartMenu(void* sidebar, FnVoidPtr_t original) {
    if (!sidebar || g_shutting_down.load(std::memory_order_acquire) || !g_players.AnyNonIdleAlly()) {
        original(sidebar);
        return;
    }
    auto* target = ResolvePlayerStatusFocusContext();
    HudFocusScope scope(target);
    original(sidebar);
    if (target) {
        RecordStatusSideBarSnapshot(sidebar, GetContextPlayer(*target), 0x26U);
    }
}

void RunStatusSideBarRefresh(void* sidebar, FnVoidPtr_t original) {
    if (!sidebar || g_shutting_down.load(std::memory_order_acquire) || !g_players.AnyNonIdleAlly()) {
        original(sidebar);
        return;
    }
    const auto mode = CRefAt<std::uint32_t>(sidebar, kOffStatusSideBarMode);
    auto* target = IsPlayerStatusSideBarMode(mode) ? ResolvePlayerStatusFocusContext() : &g_players.Host();
    HudFocusScope scope(target);
    original(sidebar);
    if (target && IsPlayerStatusSideBarMode(mode)) {
        RecordStatusSideBarSnapshot(sidebar, GetContextPlayer(*target), mode);
    }
}

void SanitizeHudNameHeadEntries(void* gui) noexcept {
    if (!gui || !g_base || !g_players.AnyNonIdleAlly()) return;
    const auto vftRva = reinterpret_cast<std::uintptr_t>(CRefAt<void*>(gui, 0U)) - g_base;
    if (vftRva != kRvaVftUGuiHudNameHead) return;
    if (CRefAt<std::int32_t>(gui, kOffUMhGuiState) == 0) return;

    void* saveSlot = nullptr;
    using FnGetSave_t = void*(__fastcall*)(void*);
    if (void* sUserData = ReadGlobalPtr(g_base, kRvaGlobalSUserData)) {
        saveSlot = EngineFn<FnGetSave_t>(g_base, kRvaFnSUserDataGetSave)(sUserData);
    }
    const char* hostSaveName = saveSlot
        ? reinterpret_cast<const char*>(static_cast<const std::uint8_t*>(saveSlot) + 0x50U)
        : nullptr;
    if (!hostSaveName) return;

    constexpr std::size_t kOffNameHeadEntries   = 0x28F0U;
    constexpr std::size_t kStrideNameHeadEntry  = 0x1C0U;
    constexpr std::size_t kCountNameHeadEntries = 32U;

    using FnCGuiObjSetHide_t = void(__fastcall*)(void* cGuiObj, std::uint8_t hide);
    auto setHide = EngineFn<FnCGuiObjSetHide_t>(g_base, kRvaFnCGuiObjSetHide);

    auto* base = static_cast<std::uint8_t*>(gui) + kOffNameHeadEntries;
    for (std::size_t i = 0; i < kCountNameHeadEntries; ++i) {
        auto* entry = base + i * kStrideNameHeadEntry;
        void* unit = CRefAt<void*>(entry, 0x18U);
        if (!IsUnitLive(unit)) continue;
        if (!g_players.FindAllyByPlayer(unit)) continue;

        if (CRefAt<const char*>(entry, 0x100U) == hostSaveName) {
            RefAt<const char*>(entry, 0x100U) = nullptr;
            if (void* textCtrl = CRefAt<void*>(entry, 0x40U)) {
                setHide(textCtrl, 1U);
            }
            if (void* iconCtrl = CRefAt<void*>(entry, 0x138U)) {
                setHide(iconCtrl, 1U);
            }
        }
    }
}

} // namespace mhw_ally
