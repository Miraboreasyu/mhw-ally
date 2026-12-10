#include "player_context.h"

#include "ally_state.h"
#include "log.h"

#include <cstring>

namespace mhw_ally {

LocalPlayerRegistry g_players;
FocusState g_focus;

PlayerInventoryState::PlayerInventoryState() {
    MhwAlly_InitControlProfile(&profile);
    MhwAlly_InitLoadoutSpec(&loadout);
}

PlayerObservationState::PlayerObservationState() {
    ClearObservation();
}

void LocalPlayerContext::ResetTelemetry() {
    telemetry.ally_ticks.store(0, std::memory_order_relaxed);
    telemetry.post_ticks.store(0, std::memory_order_relaxed);
    telemetry.late_ticks.store(0, std::memory_order_relaxed);
    telemetry.trans_ticks.store(0, std::memory_order_relaxed);
    telemetry.cam_ticks.store(0, std::memory_order_relaxed);
    telemetry.logged_input_diag.store(false, std::memory_order_relaxed);
    telemetry.hitstop_triggers.store(0, std::memory_order_relaxed);
    telemetry.dmg_auth_allows.store(0, std::memory_order_relaxed);
    telemetry.dmg_react_count.store(0, std::memory_order_relaxed);
    telemetry.last_dmg_react_id.store(0, std::memory_order_relaxed);
    telemetry.last_flags_8938.store(0, std::memory_order_relaxed);
    telemetry.last_flags_893c.store(0, std::memory_order_relaxed);
    telemetry.last_slinger_id.store(0x1EU, std::memory_order_relaxed);
    telemetry.last_slinger_cnt.store(0, std::memory_order_relaxed);
    telemetry.emote_syncs.store(0, std::memory_order_relaxed);
    telemetry.last_emote_id.store(0, std::memory_order_relaxed);
    telemetry.item_syncs.store(0, std::memory_order_relaxed);
    telemetry.last_item_id.store(0, std::memory_order_relaxed);
    telemetry.revive_count.store(0, std::memory_order_relaxed);
    telemetry.wide_range_heals.store(0, std::memory_order_relaxed);
    telemetry.health_aug_procs.store(0, std::memory_order_relaxed);
    telemetry.mash_pulses.store(0, std::memory_order_relaxed);
    telemetry.last_interact_kind.store(0, std::memory_order_relaxed);
    telemetry.scene_pickups.store(0, std::memory_order_relaxed);
    telemetry.scene_carves.store(0, std::memory_order_relaxed);
    telemetry.scene_wingdrake_rides.store(0, std::memory_order_relaxed);
    telemetry.scene_camp_wingdrakes.store(0, std::memory_order_relaxed);
    telemetry.scene_wedge_beetles.store(0, std::memory_order_relaxed);
    telemetry.scene_farcaster_warps.store(0, std::memory_order_relaxed);
    telemetry.farcaster_host_warps_blocked.store(0, std::memory_order_relaxed);
    telemetry.craft_syncs.store(0, std::memory_order_relaxed);
    telemetry.independent_aggro_syncs.store(0, std::memory_order_relaxed);
    telemetry.aim_raycasts.store(0, std::memory_order_relaxed);
    telemetry.meal_applies.store(0, std::memory_order_relaxed);
    telemetry.api_callbacks.store(0, std::memory_order_relaxed);
    telemetry.shadow_save_hits.store(0, std::memory_order_relaxed);
    telemetry.last_action_set.store(0, std::memory_order_relaxed);
    telemetry.last_action_id.store(0, std::memory_order_relaxed);
    telemetry.last_hitstop_state.store(-1, std::memory_order_relaxed);
    telemetry.last_hp.store(0.0f, std::memory_order_relaxed);
    telemetry.last_max_hp.store(0.0f, std::memory_order_relaxed);
    telemetry.last_pos_x.store(0.0f, std::memory_order_relaxed);
    telemetry.last_pos_y.store(0.0f, std::memory_order_relaxed);
    telemetry.last_pos_z.store(0.0f, std::memory_order_relaxed);
    telemetry.last_vpad_bits.store(0, std::memory_order_relaxed);
    telemetry.last_vpad_lx.store(0.0f, std::memory_order_relaxed);
    telemetry.last_vpad_ly.store(0.0f, std::memory_order_relaxed);
    inventory.pouch.ResetTelemetry();
    obs.ClearObservation();
}

std::int32_t LocalPlayerContext::CraftByResultItem(std::uint32_t resultItemId, std::int32_t count) {
    const auto crafted = inventory.pouch.CraftByResultItem(resultItemId, count);
    if (crafted > 0) telemetry.craft_syncs.fetch_add(static_cast<std::uint64_t>(crafted), std::memory_order_relaxed);
    return crafted;
}

std::int32_t LocalPlayerContext::CraftByRecipe(std::uint32_t recipeIdx, std::int32_t count) {
    const auto crafted = inventory.pouch.CraftByRecipe(recipeIdx, count);
    if (crafted > 0) telemetry.craft_syncs.fetch_add(static_cast<std::uint64_t>(crafted), std::memory_order_relaxed);
    return crafted;
}

bool PlayerInventoryState::SetControlProfile(const MhwAllyControlProfile& value) {
    if (value.structSize != static_cast<std::uint32_t>(sizeof(MhwAllyControlProfile))) {
        return false;
    }
    MhwAllyControlProfile sanitized = value;
    sanitized.structSize        = static_cast<std::uint32_t>(sizeof(MhwAllyControlProfile));
    sanitized.overrideEnabled   = (sanitized.overrideEnabled != 0U) ? 1U : 0U;
    sanitized.r1Shortcut        = (sanitized.r1Shortcut != 0U) ? 1U : 0U;
    sanitized.slingerAimReticle = (sanitized.slingerAimReticle != 0U) ? 1U : 0U;
    sanitized.rStickCam         = (sanitized.rStickCam <= 3U) ? sanitized.rStickCam : 3U;
    sanitized.dashControl       = (sanitized.dashControl <= 2U) ? sanitized.dashControl : 0U;
    sanitized.targetCam         = (sanitized.targetCam <= 2U) ? sanitized.targetCam : 0U;
    sanitized.actionStartFacing = (sanitized.actionStartFacing != 0U) ? 1U : 0U;
    sanitized.slingerAimAssist  = (sanitized.slingerAimAssist != 0U) ? 1U : 0U;
    sanitized.autoSheathe       = (sanitized.autoSheathe != 0U) ? 1U : 0U;
    sanitized.directionalType   = (sanitized.directionalType != 0U) ? 1U : 0U;
    sanitized.meleeAimToggle    = (sanitized.meleeAimToggle != 0U) ? 1U : 0U;
    sanitized.rangedAimToggle   = (sanitized.rangedAimToggle != 0U) ? 1U : 0U;

    AcquireSRWLockExclusive(&profile_lock);
    profile = sanitized;
    profile_override_fast.store(sanitized.overrideEnabled != 0U, std::memory_order_release);
    profile_gen.fetch_add(1ULL, std::memory_order_acq_rel);
    ReleaseSRWLockExclusive(&profile_lock);
    return true;
}

void PlayerInventoryState::GetControlProfile(MhwAllyControlProfile& outProfile) const {
    AcquireSRWLockShared(&profile_lock);
    outProfile = profile;
    ReleaseSRWLockShared(&profile_lock);
    outProfile.structSize = static_cast<std::uint32_t>(sizeof(MhwAllyControlProfile));
}

bool PlayerInventoryState::IsProfileOverrideEnabled() const {
    return profile_override_fast.load(std::memory_order_acquire);
}

std::uint64_t PlayerInventoryState::GetProfileGeneration() const {
    return profile_gen.load(std::memory_order_acquire);
}

bool PlayerInventoryState::SetLoadoutSpec(const MhwAllyLoadoutSpec& spec) {
    if (spec.structSize != static_cast<std::uint32_t>(sizeof(MhwAllyLoadoutSpec))) {
        return false;
    }
    if (spec.customPouchCount > MHW_ALLY_MAX_CUSTOM_POUCH) {
        return false;
    }
    if (spec.meal.structSize != 0U &&
        spec.meal.structSize != static_cast<std::uint32_t>(sizeof(MhwAllyMealSpec))) {
        return false;
    }
    MhwAllyLoadoutSpec sanitized = spec;
    sanitized.structSize = static_cast<std::uint32_t>(sizeof(MhwAllyLoadoutSpec));
    if (sanitized.loadoutMode > MHW_ALLY_LOADOUT_MODE_CUSTOM_FIELDS) {
        sanitized.loadoutMode = MHW_ALLY_LOADOUT_MODE_CLONE_HOST;
    }
    if (sanitized.hostMySetIndex < 0) {
        sanitized.hostMySetIndex = 0;
    } else if (sanitized.hostMySetIndex >= static_cast<std::int32_t>(kMaxEquipMySets)) {
        sanitized.hostMySetIndex = static_cast<std::int32_t>(kMaxEquipMySets - 1U);
    }
    sanitized.meal.structSize      = static_cast<std::uint32_t>(sizeof(MhwAllyMealSpec));
    sanitized.meal.mealMode        = (sanitized.meal.mealMode <= MHW_ALLY_MEAL_MODE_NONE)
                                         ? sanitized.meal.mealMode
                                         : MHW_ALLY_MEAL_MODE_INHERIT_HOST;
    sanitized.meal.reapplyOnRevive = (sanitized.meal.reapplyOnRevive != 0U) ? 1U : 0U;
    if (sanitized.meal.hpLevel > 5U)      sanitized.meal.hpLevel = 5U;
    if (sanitized.meal.stamLevel > 2U)    sanitized.meal.stamLevel = 2U;
    if (sanitized.meal.atkLevel > 3U)     sanitized.meal.atkLevel = 3U;
    if (sanitized.meal.elemResLevel > 3U) sanitized.meal.elemResLevel = 3U;
    if (sanitized.meal.defLevel > 3U)     sanitized.meal.defLevel = 3U;

    AcquireSRWLockExclusive(&loadout_lock);
    loadout = sanitized;
    ReleaseSRWLockExclusive(&loadout_lock);
    return true;
}

void PlayerInventoryState::GetLoadoutSpec(MhwAllyLoadoutSpec& outSpec) const {
    AcquireSRWLockShared(&loadout_lock);
    outSpec = loadout;
    ReleaseSRWLockShared(&loadout_lock);
    outSpec.structSize = static_cast<std::uint32_t>(sizeof(MhwAllyLoadoutSpec));
    outSpec.meal.structSize = static_cast<std::uint32_t>(sizeof(MhwAllyMealSpec));
}

void PlayerInventoryState::ClearLoadoutSpec() {
    AcquireSRWLockExclusive(&loadout_lock);
    MhwAlly_InitLoadoutSpec(&loadout);
    ReleaseSRWLockExclusive(&loadout_lock);
}

void PlayerObservationState::PublishObservation(const MhwAllyObservation& obs) {
    MhwAllyObservation copy = obs;
    copy.structSize = static_cast<std::uint32_t>(sizeof(MhwAllyObservation));
    copy.self.structSize = static_cast<std::uint32_t>(sizeof(MhwAllySelfObs));
    if (copy.monsterCount > MHW_ALLY_MAX_MONSTERS) {
        copy.monsterCount = MHW_ALLY_MAX_MONSTERS;
    }
    for (std::uint32_t i = 0; i < copy.monsterCount; ++i) {
        copy.monsters[i].structSize = static_cast<std::uint32_t>(sizeof(MhwAllyMonsterObs));
    }

    AcquireSRWLockExclusive(&lock);
    snapshot = copy;
    ReleaseSRWLockExclusive(&lock);
}

void PlayerObservationState::PublishSelfObservation(
    const MhwAllySelfObs& selfObs,
    std::uint64_t frameSeq,
    float simTimeSec,
    float dtSec,
    std::int32_t areaId,
    std::int32_t controlMode) {
    MhwAllySelfObs selfCopy = selfObs;
    selfCopy.structSize = static_cast<std::uint32_t>(sizeof(MhwAllySelfObs));

    AcquireSRWLockExclusive(&lock);
    snapshot.structSize  = static_cast<std::uint32_t>(sizeof(MhwAllyObservation));
    snapshot.valid       = 1U;
    snapshot.frameSeq    = frameSeq;
    snapshot.simTimeSec  = simTimeSec;
    snapshot.dtSec       = dtSec;
    snapshot.areaId      = areaId;
    snapshot.controlMode = static_cast<std::uint32_t>(controlMode);
    snapshot.self        = selfCopy;
    ReleaseSRWLockExclusive(&lock);
}

bool PlayerObservationState::CopyLatestObservation(MhwAllyObservation& outObs) const {
    AcquireSRWLockShared(&lock);
    outObs = snapshot;
    ReleaseSRWLockShared(&lock);
    outObs.structSize = static_cast<std::uint32_t>(sizeof(MhwAllyObservation));
    outObs.self.structSize = static_cast<std::uint32_t>(sizeof(MhwAllySelfObs));
    return outObs.valid != 0U;
}

void PlayerObservationState::ClearObservation() {
    AcquireSRWLockExclusive(&lock);
    std::memset(&snapshot, 0, sizeof(snapshot));
    snapshot.structSize = static_cast<std::uint32_t>(sizeof(MhwAllyObservation));
    snapshot.self.structSize = static_cast<std::uint32_t>(sizeof(MhwAllySelfObs));
    ReleaseSRWLockExclusive(&lock);
}

bool ShadowControlSave::EnsureInit() {
    AcquireSRWLockExclusive(&lock_);
    if (base_) {
        ReleaseSRWLockExclusive(&lock_);
        return true;
    }
    void* base = VirtualAlloc(nullptr, kSizeCUserData, MEM_RESERVE, PAGE_NOACCESS);
    if (!base) {
        ReleaseSRWLockExclusive(&lock_);
        Logf("[HOOK] VirtualAlloc reserve for shadow ctrl save failed (err=%lu).",
             static_cast<unsigned long>(GetLastError()));
        return false;
    }
    auto* pageAddr = reinterpret_cast<std::uint8_t*>(base) + 0x140000U;
    void* committed = VirtualAlloc(pageAddr, 0x1000U, MEM_COMMIT, PAGE_READWRITE);
    if (!committed) {
        ReleaseSRWLockExclusive(&lock_);
        Logf("[HOOK] VirtualAlloc commit for shadow ctrl save page failed (err=%lu).",
             static_cast<unsigned long>(GetLastError()));
        VirtualFree(base, 0, MEM_RELEASE);
        return false;
    }
    std::memset(committed, 0, 0x1000U);
    base_ = base;
    synced_gen_.store(0ULL, std::memory_order_release);
    ReleaseSRWLockExclusive(&lock_);
    return true;
}

void* ShadowControlSave::GetSynced(const PlayerInventoryState& inv) {
    AcquireSRWLockShared(&inv.profile_lock);
    const std::uint64_t curGen = inv.GetProfileGeneration();
    const MhwAllyControlProfile& p = inv.profile;
    AcquireSRWLockExclusive(&lock_);
    if (base_ && curGen != synced_gen_.load(std::memory_order_relaxed)) {
        auto* dst = reinterpret_cast<std::uint8_t*>(base_);
        dst[0x1403DAU] = p.r1Shortcut;
        dst[0x1403DBU] = p.slingerAimReticle;
        dst[0x1403DDU] = p.rStickCam;
        dst[0x1403DEU] = p.dashControl;
        dst[0x1403E1U] = p.targetCam;
        dst[0x1403EBU] = p.actionStartFacing;
        dst[0x1403EEU] = p.slingerAimAssist;
        dst[0x1403F0U] = p.autoSheathe;
        dst[0x1403F1U] = p.directionalType;
        dst[0x140430U] = p.meleeAimToggle;
        dst[0x140431U] = p.rangedAimToggle;
        synced_gen_.store(curGen, std::memory_order_release);
    }
    void* save = base_;
    ReleaseSRWLockExclusive(&lock_);
    ReleaseSRWLockShared(&inv.profile_lock);
    return save;
}

void ShadowControlSave::Release() {
    AcquireSRWLockExclusive(&lock_);
    if (base_) {
        VirtualFree(base_, 0, MEM_RELEASE);
        base_ = nullptr;
        synced_gen_.store(0ULL, std::memory_order_release);
    }
    ReleaseSRWLockExclusive(&lock_);
}


namespace {

struct ThreadSimState {
    static constexpr std::size_t kMaxDepth = 16U;
    struct SimFrame {
        LocalPlayerContext* ctx = nullptr;
        std::uint32_t flags = kSimFlagNone;
        float virtual_cam_yaw = 0.0f;
    };

    SimFrame stack[kMaxDepth]{};
    std::size_t depth = 0U;
    LocalPlayerContext* move_ctx = nullptr;
    int stime_suppress_depth = 0;
    LocalPlayerContext* shell_dmg_source = nullptr;
};

thread_local ThreadSimState sim;

LocalPlayerContext* ResolveFocus(std::uint32_t slot) noexcept {
    if (slot > kHostSlotId && slot < kMaxLocalPlayers && g_players.Slot(slot).IsActive()) {
        return &g_players.Slot(slot);
    }
    return &g_players.Host();
}

} // namespace

LocalPlayerRegistry::LocalPlayerRegistry() {
    Host().identity.is_host = true;
    Host().input.driver_kind.store(static_cast<std::int32_t>(PlayerDriverKind::HostNative));
    ForEachAlly([this](LocalPlayerContext& ctx) {
        const auto slot = static_cast<std::uint32_t>(&ctx - contexts_);
        ctx.identity.slot_id = slot;
        ctx.identity.synthetic_steam_id = kAllyFakeSteamId + (slot - kPrimaryAllySlotId);
        ctx.interact.rng_state ^= static_cast<std::uint64_t>(slot) * 0x9E3779B97F4A7C15ULL;
    });
}

void LocalPlayerRegistry::SyncHostHandles(void* mainPl, void* mainCtrl, void* mainCam) {
    auto& id = Host().identity;
    id.player.store(mainPl, std::memory_order_release);
    id.ctrl.store(mainCtrl, std::memory_order_release);
    id.cam.store(mainCam, std::memory_order_release);
    id.state.store(mainPl ? kStateActive : kStateIdle, std::memory_order_release);
}

LocalPlayerContext* LocalPlayerRegistry::FindByPlayer(const void* handle) noexcept {
    if (!handle) return nullptr;
    for (std::size_t i = kHostSlotId; i < kMaxLocalPlayers; ++i) {
        auto& ctx = contexts_[i];
        if (ctx.identity.player.load(std::memory_order_acquire) == handle) return &ctx;
    }
    return nullptr;
}

LocalPlayerContext* LocalPlayerRegistry::FindAllyByPlayer(const void* handle) noexcept {
    if (!handle) return nullptr;
    for (std::size_t i = kPrimaryAllySlotId; i < kMaxLocalPlayers; ++i) {
        auto& ctx = contexts_[i];
        if (ctx.identity.player.load(std::memory_order_acquire) == handle) return &ctx;
    }
    return nullptr;
}

LocalPlayerContext* LocalPlayerRegistry::FindActiveAllyByPlayer(const void* handle) noexcept {
    if (!handle) return nullptr;
    for (std::size_t i = kPrimaryAllySlotId; i < kMaxLocalPlayers; ++i) {
        auto& ctx = contexts_[i];
        if (ctx.IsActive() && ctx.identity.player.load(std::memory_order_acquire) == handle) return &ctx;
    }
    return nullptr;
}

LocalPlayerContext* LocalPlayerRegistry::FindByCtrl(const void* handle) noexcept {
    if (!handle) return nullptr;
    for (std::size_t i = kHostSlotId; i < kMaxLocalPlayers; ++i) {
        auto& ctx = contexts_[i];
        if (ctx.identity.ctrl.load(std::memory_order_acquire) == handle) return &ctx;
    }
    return nullptr;
}

LocalPlayerContext* LocalPlayerRegistry::FindAllyByCtrl(const void* handle) noexcept {
    if (!handle) return nullptr;
    for (std::size_t i = kPrimaryAllySlotId; i < kMaxLocalPlayers; ++i) {
        auto& ctx = contexts_[i];
        if (ctx.identity.ctrl.load(std::memory_order_acquire) == handle) return &ctx;
    }
    return nullptr;
}

LocalPlayerContext* LocalPlayerRegistry::FindByCam(const void* handle) noexcept {
    if (!handle) return nullptr;
    for (std::size_t i = kHostSlotId; i < kMaxLocalPlayers; ++i) {
        auto& ctx = contexts_[i];
        if (ctx.identity.cam.load(std::memory_order_acquire) == handle) return &ctx;
    }
    return nullptr;
}

LocalPlayerContext* LocalPlayerRegistry::FindAllyByCam(const void* handle) noexcept {
    if (!handle) return nullptr;
    for (std::size_t i = kPrimaryAllySlotId; i < kMaxLocalPlayers; ++i) {
        auto& ctx = contexts_[i];
        if (ctx.identity.cam.load(std::memory_order_acquire) == handle) return &ctx;
    }
    return nullptr;
}

LocalPlayerContext* LocalPlayerRegistry::FindAllyByObjColl(const void* objColl) noexcept {
    if (!objColl) return nullptr;
    for (std::size_t slot = kPrimaryAllySlotId; slot < kMaxLocalPlayers; ++slot) {
        auto& ctx = contexts_[slot];
        if (ctx.cam_col.obj_coll.load(std::memory_order_acquire) == objColl) return &ctx;
    }
    return nullptr;
}

LocalPlayerContext* LocalPlayerRegistry::FindActiveAllyByCam(const void* handle) noexcept {
    if (!handle) return nullptr;
    for (std::size_t i = kPrimaryAllySlotId; i < kMaxLocalPlayers; ++i) {
        auto& ctx = contexts_[i];
        if (ctx.IsActive() && ctx.identity.cam.load(std::memory_order_acquire) == handle) return &ctx;
    }
    return nullptr;
}

LocalPlayerContext* LocalPlayerRegistry::FindAllyByWeapon(const void* weapon) noexcept {
    return weapon && AnyActiveAlly()
        ? FindActiveAllyByPlayer(CRefAt<void*>(weapon, kOffWeaponOwnerPtr)) : nullptr;
}

LocalPlayerContext* LocalPlayerRegistry::FindAllyByOwnedUnit(const void* unit) noexcept {
    if (!unit) return nullptr;
    for (std::size_t i = kPrimaryAllySlotId; i < kMaxLocalPlayers; ++i) {
        auto& ctx = contexts_[i];
        if (!ctx.IsActive()) continue;
        void* ally = ctx.identity.player.load(std::memory_order_acquire);
        if (!ally || !IsUnitLive(ally)) continue;
        if (unit == ally) {
            return &ctx;
        }
        void* curWp = CRefAt<void*>(ally, kOffUPlayerCurWeapon);
        if (curWp && unit == curWp) {
            return &ctx;
        }
        const std::uint64_t grp = CRefAt<std::uint64_t>(unit, 0x40U);
        if ((grp & 0x100000000ULL) != 0ULL) {
            if (CRefAt<void*>(unit, kOffUShellOwnerPlayer) == ally) return &ctx;
            continue;
        }
        if (curWp && IsUnitLive(curWp)) {
            if ((CRefAt<std::uint32_t>(unit, 0x10U) & 0xFFU) == 0x0FU &&
                EngineFn<FnUPlayerGetWpType_t>(g_base, kRvaFnUPlayerGetWeaponType)(ally) == 10) {
                if (CRefAt<void*>(curWp, kOffUWp10KinsectPtr) == unit) return &ctx;
                continue;
            }
            if ((grp & 0x20000ULL) != 0ULL) {
                if (CRefAt<void*>(curWp, kOffUWeaponSubUnitPtr) == unit) return &ctx;
            }
        }
    }
    return nullptr;
}

bool LocalPlayerRegistry::IsSyntheticSteamId(std::uint64_t id) const noexcept {
    return id >= kAllyFakeSteamId && id - kAllyFakeSteamId < kMaxLocalPlayers - 1U;
}

PendingDtorPair* LocalPlayerRegistry::BeginPendingDtor(void* ctrl) noexcept {
    for (std::size_t slot = kPrimaryAllySlotId; slot < kMaxLocalPlayers; ++slot) {
        auto& ctx = contexts_[slot];
        for (auto& pair : ctx.identity.pending_dtors) {
            if (pair.ctrl.load(std::memory_order_acquire) == ctrl &&
                pair.pl.exchange(nullptr, std::memory_order_acq_rel)) {
                void* activeCtrl = ctrl;
                ctx.identity.ctrl.compare_exchange_strong(activeCtrl, nullptr, std::memory_order_acq_rel);
                return &pair;
            }
        }
    }
    return nullptr;
}

bool LocalPlayerRegistry::AnyActiveAlly() const noexcept {
    for (std::size_t i = kPrimaryAllySlotId; i < kMaxLocalPlayers; ++i) {
        if (contexts_[i].IsActive()) return true;
    }
    return false;
}

bool LocalPlayerRegistry::AnyNonIdleAlly() const noexcept {
    for (std::size_t i = kPrimaryAllySlotId; i < kMaxLocalPlayers; ++i) {
        if (contexts_[i].IsNonIdle()) return true;
    }
    return false;
}

bool LocalPlayerRegistry::InitAllyShadowSaves() {
    for (std::size_t i = kPrimaryAllySlotId; i < kMaxLocalPlayers; ++i) {
        if (!contexts_[i].inventory.shadow_save.EnsureInit()) {
            ReleaseAllShadowSaves();
            return false;
        }
    }
    return true;
}

void LocalPlayerRegistry::ReleaseAllShadowSaves() {
    ForEachAlly([](LocalPlayerContext& ctx) { ctx.inventory.shadow_save.Release(); });
}

LocalPlayerContext* FocusState::GetViewFocusContext() const noexcept {
    return ResolveFocus(GetViewFocusSlot());
}

LocalPlayerContext* FocusState::GetControlFocusContext() const noexcept {
    return ResolveFocus(GetControlFocusSlot());
}

bool FocusState::IsViewingAlly() const noexcept {
    return GetViewFocusContext() != &g_players.Host();
}

bool FocusState::IsControllingAlly() const noexcept {
    return GetControlFocusContext() != &g_players.Host();
}

void FocusState::ClearIfSlot(std::uint32_t slotId) noexcept {
    auto expected = slotId;
    view_focus_slot.compare_exchange_strong(expected, kHostSlotId);
    expected = slotId;
    control_focus_slot.compare_exchange_strong(expected, kHostSlotId);
}

void FocusState::ResetToHost() noexcept {
    SetFocusSlot(kHostSlotId);
}

bool IsSlotUsingLiveHostInput(const LocalPlayerContext& ctx) noexcept {
    return !ctx.IsHost() && ctx.IsActive() && g_focus.GetControlFocusSlot() == ctx.identity.slot_id;
}

bool IsSuppressingHostInput() noexcept {
    if (sim.depth == 0U) return false;
    const auto& frame = sim.stack[sim.depth - 1U];
    return frame.ctx->IsHost() && (frame.flags & kSimFlagSuppressHostInput) != 0U;
}

LocalPlayerContext* CurrentSimContext() noexcept {
    return sim.depth ? sim.stack[sim.depth - 1U].ctx : sim.move_ctx;
}

LocalPlayerContext* CurrentAllyContext() noexcept {
    auto* ctx = CurrentSimContext();
    return ctx && !ctx->IsHost() ? ctx : nullptr;
}

bool IsInHudFocusScope() noexcept {
    return sim.depth > 0U && (sim.stack[sim.depth - 1U].flags & kSimFlagHudFocus) != 0U;
}

LocalPlayerContext* CurrentHudFocusContext() noexcept {
    return IsInHudFocusScope() ? sim.stack[sim.depth - 1U].ctx : nullptr;
}

bool IsCurrentContextViewFocus() noexcept {
    const auto* viewCtx = g_focus.GetViewFocusContext();
    return CurrentAllyContext() == (viewCtx->IsHost() ? nullptr : viewCtx);
}

bool IsCurrentContextControlFocus() noexcept {
    const auto* ctrlCtx = g_focus.GetControlFocusContext();
    return CurrentAllyContext() == (ctrlCtx->IsHost() ? nullptr : ctrlCtx);
}

SimContextScope::SimContextScope(LocalPlayerContext* ctx, std::uint32_t flags,
                                 float virtualCamYaw) noexcept
    : pushed_(ctx && sim.depth < ThreadSimState::kMaxDepth) {
    if (pushed_) sim.stack[sim.depth++] = {ctx, flags, virtualCamYaw};
}

SimContextScope::~SimContextScope() {
    if (pushed_) --sim.depth;
}

HostSimContextScope::HostSimContextScope() noexcept
    : scope_(sim.depth < ThreadSimState::kMaxDepth ? &g_players.Host() : nullptr) {
    // At capacity, mask the top frame in place until this scope exits.
    if (sim.depth == ThreadSimState::kMaxDepth && !sim.stack[sim.depth - 1U].ctx->IsHost()) {
        auto& frame = sim.stack[sim.depth - 1U];
        masked_ctx_ = frame.ctx;
        frame.ctx = &g_players.Host();
    }
}

HostSimContextScope::~HostSimContextScope() {
    if (masked_ctx_) sim.stack[sim.depth - 1U].ctx = masked_ctx_;
}

VirtualCamSimScope::VirtualCamSimScope(bool active, float yawRad) noexcept
    : scope_(active ? CurrentAllyContext() : nullptr, kSimFlagUseVirtualCam, yawRad) {}

STimeSuppressScope::STimeSuppressScope() noexcept { ++sim.stime_suppress_depth; }
STimeSuppressScope::~STimeSuppressScope() { --sim.stime_suppress_depth; }

void SetMoveSimContext(LocalPlayerContext* ctx) noexcept { sim.move_ctx = ctx; }
void ClearMoveSimContext() noexcept { sim.move_ctx = nullptr; }
LocalPlayerContext* CurrentMoveSimContext() noexcept { return sim.move_ctx; }
bool IsSuppressingSTimeKill() noexcept { return sim.stime_suppress_depth > 0; }

bool GetCurrentVirtualCamYaw(float& outYawRad) noexcept {
    if (!CurrentAllyContext()) return false;
    for (std::size_t i = sim.depth; i > 0U; --i) {
        const auto& frame = sim.stack[i - 1U];
        if (frame.ctx->IsHost()) break;
        if ((frame.flags & kSimFlagUseVirtualCam) != 0U) {
            outYawRad = frame.virtual_cam_yaw;
            return true;
        }
    }
    return false;
}

void SetShellDamageSourceContext(LocalPlayerContext* ctx) noexcept { sim.shell_dmg_source = ctx; }
LocalPlayerContext* GetShellDamageSourceContext() noexcept { return sim.shell_dmg_source; }

} // namespace mhw_ally
