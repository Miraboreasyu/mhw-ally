#include "mhw_ally/core/player_context.h"

#include "mhw_ally/core/ally_state.h"
#include "mhw_ally/hooks/game_hooks.h"
#include "mhw_ally/core/log.h"
#include "mhw_ally/engine/functions.h"
#include "mhw_ally/engine/globals.h"
#include "mhw_ally/engine/memory.h"
#include "mhw_ally/engine/offsets.h"

#include <cstring>

namespace mhw_ally {

LocalPlayerRegistry g_players;
FocusState g_focus;

namespace {

const void* GetUnitDti(const void* unit) noexcept {
    if (!unit || !g_base) return nullptr;
    void** vft = CRefAt<void**>(unit, 0U);
    if (!vft || !vft[4]) return nullptr;
    using FnGetDti_t = const void*(__fastcall*)(const void*);
    return reinterpret_cast<FnGetDti_t>(vft[4])(unit);
}

} // namespace

bool IsUnitByDti(const void* unit, std::uintptr_t targetDtiRva) noexcept {
    const void* targetDti = reinterpret_cast<const void*>(g_base + targetDtiRva);
    auto* dti = GetUnitDti(unit);
    for (int hop = 0; dti && hop < 16; ++hop, dti = CRefAt<const void*>(dti, 0x20U)) {
        if (dti == targetDti) {
            return true;
        }
    }
    return false;
}

PlayerInventoryState::PlayerInventoryState() {
    MhwAlly_InitControlProfile(&profile);
    MhwAlly_InitLoadoutSpec(&loadout);
}

PlayerObservationState::PlayerObservationState() {
    ClearObservation();
}

void LocalPlayerContext::ResetTransientState() {
    input.active_pulse_bit = -1;
    input.active_pulse_rem = 0;
    input.bank = {};
    transient = {};
    std::lock_guard<std::mutex> lock(quest_stats.mutex);
    quest_stats.record.fill(0U);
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
    telemetry.combat_states_received.store(0, std::memory_order_relaxed);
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
    pouch.StageLoadoutIfIdle(loadout);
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
    pouch.StageLoadoutIfIdle(loadout);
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

namespace {

constexpr std::size_t kWorkingSaveBodyOffset = 0x30U;
static_assert(8U + sizeof(CRITICAL_SECTION) == kWorkingSaveBodyOffset);

void CopyPouchLayout(void* dst, const void* src) {
    const auto copy = [dst, src](std::size_t offset, std::size_t size) {
        std::memcpy(static_cast<std::uint8_t*>(dst) + offset,
                    static_cast<const std::uint8_t*>(src) + offset, size);
    };
    copy(kOffSaveItemOrder, 0x3340U);
    copy(kOffSaveQuestShortcuts, 0x384U);
    copy(kOffSaveHubShortcuts, 0x384U);
}

void CopySaveItemSlots(void* dst, const void* src, std::size_t offset, std::size_t count) {
    for (std::size_t index = 0; index < count; ++index) {
        const auto fields = offset + index * 0x10U + 8U;
        RefAt<std::uint32_t>(dst, fields) = CRefAt<std::uint32_t>(src, fields);
        RefAt<std::uint32_t>(dst, fields + 4U) = CRefAt<std::uint32_t>(src, fields + 4U);
    }
}

void SeedWorkingSave(void* dst, const void* src) {
    // cUserData::ctor (0x1413447F0 -> cTreasure::ctor 0x14032D810 at +0x269858) initializes
    // six live CRITICAL_SECTIONs at +0x269878 + i * 0x40 (i = 0..5). Preserve dst's own
    // initialized CRITICAL_SECTIONs so WorkingSave::ResetLocked never DeleteCriticalSections
    // Host's live cTreasure locks or corrupts ntdll!RtlCriticalSectionList.
    static_assert(sizeof(CRITICAL_SECTION) == 0x28U);
    constexpr std::size_t kTreasureLockCount  = 6U;
    constexpr std::size_t kTreasureEntryStride = 0x40U;
    constexpr std::size_t kTreasureFirstLock  = 0x269878U;

    auto* out = static_cast<std::uint8_t*>(dst);
    const auto* in = static_cast<const std::uint8_t*>(src);
    std::size_t cursor = kWorkingSaveBodyOffset;
    for (std::size_t i = 0U; i < kTreasureLockCount; ++i) {
        const std::size_t lockStart = kTreasureFirstLock + i * kTreasureEntryStride;
        if (lockStart > cursor) {
            std::memcpy(out + cursor, in + cursor, lockStart - cursor);
        }
        cursor = lockStart + sizeof(CRITICAL_SECTION);
    }
    if (kSizeCUserData > cursor) {
        std::memcpy(out + cursor, in + cursor, kSizeCUserData - cursor);
    }
}

constexpr std::size_t kControlOptionsStart = 0x1403DAU;
constexpr std::size_t kControlOptionsSize = 0x140431U - kControlOptionsStart + 1U;

void SetWorkingControlProfile(void* dst, const std::uint8_t* hostOptions, const MhwAllyControlProfile& profile,
                              bool enabled) {
    const std::pair<std::size_t, std::uint8_t> options[] = {
        {0x1403DAU, profile.r1Shortcut}, {0x1403DBU, profile.slingerAimReticle},
        {0x1403DDU, profile.rStickCam}, {0x1403DEU, profile.dashControl},
        {0x1403E1U, profile.targetCam}, {0x1403EBU, profile.actionStartFacing},
        {0x1403EEU, profile.slingerAimAssist}, {0x1403F0U, profile.autoSheathe},
        {0x1403F1U, profile.directionalType}, {0x140430U, profile.meleeAimToggle},
        {0x140431U, profile.rangedAimToggle},
    };

    for (const auto& option : options) {
        RefAt<std::uint8_t>(dst, option.first) = enabled ? option.second :
            (hostOptions ? hostOptions[option.first - kControlOptionsStart] : std::uint8_t{0});
    }
}

} // namespace

bool WorkingSave::EnsureInit() {
    AcquireSRWLockExclusive(&lock_);
    auto* base = base_.load(std::memory_order_relaxed);
    if (!base) {
        base = VirtualAlloc(nullptr, kSizeCUserData, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
        base_.store(base, std::memory_order_release);
    }
    ReleaseSRWLockExclusive(&lock_);
    if (base) return true;
    Logf("[HOOK] VirtualAlloc for working save failed (err=%lu).",
         static_cast<unsigned long>(GetLastError()));
    return false;
}

WorkingSave::Access::Access(const WorkingSave& save) : save_(save), base_(nullptr) {
    for (;;) {
        AcquireSRWLockShared(&save_.lock_);
        if (!save_.constructed_) return;
        auto* base = save_.base_.load(std::memory_order_relaxed);
        if (TryEnterCriticalSection(&RefAt<CRITICAL_SECTION>(base, 8U))) {
            base_ = base;
            return;
        }
        ReleaseSRWLockShared(&save_.lock_);
        SwitchToThread();
    }
}

WorkingSave::Access::~Access() {
    if (base_) LeaveCriticalSection(&RefAt<CRITICAL_SECTION>(base_, 8U));
    ReleaseSRWLockShared(&save_.lock_);
}

void WorkingSave::RefreshPouchFrom(const void* hostSave) {
    if (!hostSave) return;
    auto* hostLock = &RefAt<CRITICAL_SECTION>(const_cast<void*>(hostSave), 8U);
    EnterCriticalSection(hostLock);
    {
        const Access save(*this);
        if (auto* dst = save.Get()) {
            for (const auto& region : kNativePouchRegions) CopySaveItemSlots(dst, hostSave, region.offset, region.slots);
            CopyPouchLayout(dst, hostSave);
        }
    }
    LeaveCriticalSection(hostLock);
}

void* WorkingSave::GetSynced(const void* hostSave, LocalPlayerContext& ctx) {
    const auto& inv = ctx.inventory;
    const bool overrideProfile = !IsEffectiveMirrorMode(ctx);
    std::uint8_t hostOptions[kControlOptionsSize];
    const std::uint8_t* restoredOptions = nullptr;
    if (hostSave && profile_overridden_.load(std::memory_order_acquire) &&
        (!overrideProfile || !inv.IsProfileOverrideEnabled())) {
        auto* hostLock = &RefAt<CRITICAL_SECTION>(const_cast<void*>(hostSave), 8U);
        if (TryEnterCriticalSection(hostLock)) {
            std::memcpy(hostOptions, static_cast<const std::uint8_t*>(hostSave) + kControlOptionsStart, sizeof(hostOptions));
            LeaveCriticalSection(hostLock);
            restoredOptions = hostOptions;
        }
    }
    AcquireSRWLockExclusive(&lock_);
    if (!constructed_) {
        ReleaseSRWLockExclusive(&lock_);
        if (!hostSave) return nullptr;
        auto* hostLock = &RefAt<CRITICAL_SECTION>(const_cast<void*>(hostSave), 8U);
        EnterCriticalSection(hostLock);
        AcquireSRWLockExclusive(&lock_);
        auto* base = base_.load(std::memory_order_relaxed);
        const bool seed = base && !constructed_;
        if (seed) {
            EngineFn<FnVoidPtr_t>(g_base, kRvaFnCUserDataCtor)(base);
            auto* saveLock = &RefAt<CRITICAL_SECTION>(base, 8U);
            EnterCriticalSection(saveLock);
            SeedWorkingSave(base, hostSave);
            LeaveCriticalSection(saveLock);
        }
        LeaveCriticalSection(hostLock);
        if (seed) {
            auto* saveLock = &RefAt<CRITICAL_SECTION>(base, 8U);
            EnterCriticalSection(saveLock);
            ctx.inventory.pouch.ApplyStagedTo(base);
            LeaveCriticalSection(saveLock);
            constructed_ = true;
        }
    }
    auto* base = base_.load(std::memory_order_relaxed);
    if (!constructed_) {
        ReleaseSRWLockExclusive(&lock_);
        return nullptr;
    }

    AcquireSRWLockShared(&inv.profile_lock);
    const auto generation = inv.GetProfileGeneration();
    const bool enabled = overrideProfile && inv.profile.overrideEnabled != 0U;
    if ((enabled || !hostSave || restoredOptions) &&
        (enabled != profile_overridden_.load(std::memory_order_relaxed) || (enabled && synced_gen_ != generation))) {
        auto* saveLock = &RefAt<CRITICAL_SECTION>(base, 8U);
        if (TryEnterCriticalSection(saveLock)) {
            SetWorkingControlProfile(base, restoredOptions, inv.profile, enabled);
            synced_gen_ = generation;
            profile_overridden_.store(enabled, std::memory_order_release);
            LeaveCriticalSection(saveLock);
        }
    }
    ReleaseSRWLockShared(&inv.profile_lock);
    ReleaseSRWLockExclusive(&lock_);
    return base;
}

void WorkingSave::Reset() {
    AcquireSRWLockExclusive(&lock_);
    ResetLocked();
    ReleaseSRWLockExclusive(&lock_);
}

void WorkingSave::ResetLocked() {
    if (constructed_) {
        auto* base = base_.load(std::memory_order_relaxed);
        EngineFn<FnVoidPtr_t>(g_base, kRvaFnCUserDataDtor)(base);
        std::memset(static_cast<std::uint8_t*>(base) + kWorkingSaveBodyOffset, 0,
                    kSizeCUserData - kWorkingSaveBodyOffset);
        constructed_ = false;
        profile_overridden_.store(false, std::memory_order_release);
        synced_gen_ = 0;
    }
}

void WorkingSave::Release() {
    AcquireSRWLockExclusive(&lock_);
    ResetLocked();
    if (auto* base = base_.exchange(nullptr, std::memory_order_acq_rel)) VirtualFree(base, 0, MEM_RELEASE);
    ReleaseSRWLockExclusive(&lock_);
}


namespace {

struct ThreadSimState {
    SimContextScope* scope = nullptr;
    PlayerContextRef move_executor;
    PlayerContextRef recipient;
    PlayerContextRef source;
    PlayerContextRef view_focus;
    PlayerContextRef control_focus;
    int stime_suppress_depth = 0;
    PlayerContextRef shell_dmg_source;
};

thread_local ThreadSimState sim;

LocalPlayerContext* ResolveFocus(std::uint32_t slot) noexcept {
    if (slot > kHostSlotId && slot < kMaxLocalPlayers && g_players.Slot(slot).IsActive()) {
        return &g_players.Slot(slot);
    }
    return &g_players.Host();
}

LocalPlayerContext* FindLivePlayerContext(LocalPlayerRegistry& players, const void* player) noexcept {
    auto* ctx = players.FindByPlayer(player);
    return ctx && (!ctx->IsRuntimeTicketSpawned() || ctx->IsNonIdle()) ? ctx : nullptr;
}

LocalPlayerContext* FindShellOwner(LocalPlayerRegistry& players, const void* shell) noexcept {
    if (auto* ctx = FindLivePlayerContext(players, CRefAt<void*>(shell, kOffUShellOwnerPlayer))) return ctx;
    const auto* collision = CRefAt<void*>(shell, kOffUShellObjColl);
    return collision ? FindLivePlayerContext(players, CRefAt<void*>(collision, kOffShellObjCollSource)) : nullptr;
}

} // namespace

LocalPlayerRegistry::LocalPlayerRegistry() {
    Host().identity.is_host = true;
    Host().caps.persistent_save_write = true;
    Host().caps.network_authority = true;
    Host().caps.world_authority = true;
    Host().caps.world_service_interact = true;
    Host().caps.resident_in_native_singletons = true;
    Host().inventory.pouch.Bind(Host());
    Host().input.driver_kind.store(static_cast<std::int32_t>(PlayerDriverKind::HostNative));
    ForEachAlly([this](LocalPlayerContext& ctx) {
        ctx.caps.uses_isolated_save = true;
        ctx.caps.runtime_ticket_spawned = true;
        ctx.inventory.pouch.Bind(ctx);
        const auto slot = static_cast<std::uint32_t>(&ctx - contexts_);
        ctx.identity.slot_id = slot;
        ctx.identity.synthetic_steam_id = kAllyFakeSteamId + (slot - kPrimaryAllySlotId);
    });
}

void LocalPlayerRegistry::SyncHostHandles(void* mainPl, void* mainCtrl, void* mainCam) {
    auto& id = Host().identity;
    if (id.player.load(std::memory_order_acquire) != mainPl) {
        id.generation.fetch_add(1, std::memory_order_acq_rel);
    }
    id.player.store(mainPl, std::memory_order_release);
    id.ctrl.store(mainCtrl, std::memory_order_release);
    id.cam.store(mainCam, std::memory_order_release);
    id.dummy_parent.store(IsUnitByDti(mainCtrl, kRvaDtiPlMaster)
        ? CRefAt<void*>(mainCtrl, kOffPlMasterCamCtrl + kOffPlCamCtrlDummyParent) : nullptr,
        std::memory_order_release);
    id.state.store(mainPl ? kStateActive : kStateIdle, std::memory_order_release);
}

LocalPlayerContext* LocalPlayerRegistry::FindByPlayer(const void* handle) noexcept {
    if (!handle) return nullptr;
    if (Host().identity.player.load(std::memory_order_acquire) == handle ||
        (g_base && IsHostMainPlayer(ReadGlobalPtr(g_base, kRvaGlobalSPlayer), handle))) return &Host();
    return FindAllyByPlayer(handle);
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

LocalPlayerContext* LocalPlayerRegistry::FindByOwnedUnit(const void* unit) noexcept {
    return FindOwnerContext(unit);
}

LocalPlayerContext* LocalPlayerRegistry::FindAllyByOwnedUnit(const void* unit) noexcept {
    auto* ctx = FindOwnerContext(unit);
    return ctx && !ctx->IsHost() ? ctx : nullptr;
}

LocalPlayerContext* LocalPlayerRegistry::FindOwnerContext(const void* unit) noexcept {
    if (!unit) return nullptr;
    const auto group = CRefAt<std::uint64_t>(unit, 0x40U);
    for (auto& ctx : contexts_) {
        if (ctx.IsRuntimeTicketSpawned() && !ctx.IsNonIdle()) continue;
        const auto* player = ctx.identity.player.load(std::memory_order_acquire);
        if (!player && ctx.IsHost()) player = GetHostMainPlayer(ReadGlobalPtr(g_base, kRvaGlobalSPlayer));
        if (unit == player) return &ctx;
        if (unit == ctx.identity.cam.load(std::memory_order_acquire) ||
            unit == ctx.identity.dummy_parent.load(std::memory_order_acquire)) return &ctx;
        if (!IsUnitLive(player)) continue;
        if (unit == CRefAt<void*>(player, kOffUPlayerCamera) ||
            unit == CRefAt<void*>(player, kOffUPlayerYokuryuUnit)) {
            return &ctx;
        }
        const auto* curWp = CRefAt<void*>(player, kOffUPlayerCurWeapon);
        if (unit == curWp) return &ctx;
        if (!IsUnitLive(curWp)) continue;
        if ((group & 0x20000ULL) != 0ULL && CRefAt<void*>(curWp, kOffUWeaponSubUnitPtr) == unit) return &ctx;
        if (CRefAt<std::int32_t>(curWp, kOffUWeaponType) == 10 &&
            CRefAt<void*>(curWp, kOffUWp10KinsectPtr) == unit) return &ctx;
    }

    auto* dti = GetUnitDti(unit);
    for (int hop = 0; dti && hop < 16; ++hop, dti = CRefAt<const void*>(dti, 0x20U)) {
        switch (reinterpret_cast<std::uintptr_t>(dti) - g_base) {
        case kRvaDtiUShellBase:
            return FindShellOwner(*this, unit);
        case kRvaDtiUWeaponMain:
            return FindLivePlayerContext(*this, CRefAt<void*>(unit, kOffWeaponOwnerPtr));
        case kRvaDtiUHumanClaw:
            return FindLivePlayerContext(*this, CRefAt<void*>(unit, kOffHumanClawOwnerPlayer));
        case kRvaDtiUWp10Insect:
            return FindLivePlayerContext(*this, CRefAt<void*>(unit, kOffKinsectOwnerPlayer));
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

bool LocalPlayerRegistry::AllocateAllyWorkingSaves() {
    for (std::size_t i = kPrimaryAllySlotId; i < kMaxLocalPlayers; ++i) {
        if (!contexts_[i].inventory.working_save.EnsureInit()) {
            ReleaseAllWorkingSaves();
            return false;
        }
    }
    return true;
}

void LocalPlayerRegistry::ReleaseAllWorkingSaves() {
    ForEachAlly([](LocalPlayerContext& ctx) { ctx.inventory.working_save.Release(); });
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

void FocusState::SetViewFocusSlot(std::uint32_t slot) noexcept {
    view_focus_slot.store(ResolveFocus(slot)->identity.slot_id, std::memory_order_release);
}

void FocusState::SetControlFocusSlot(std::uint32_t slot) noexcept {
    control_focus_slot.store(ResolveFocus(slot)->identity.slot_id, std::memory_order_release);
}

bool FocusState::ClearIfSlot(std::uint32_t slotId) noexcept {
    auto expected = slotId;
    const bool wasViewed = view_focus_slot.compare_exchange_strong(expected, kHostSlotId);
    expected = slotId;
    const bool wasControlled = control_focus_slot.compare_exchange_strong(expected, kHostSlotId);
    return wasViewed || wasControlled;
}

void FocusState::ResetToHost() noexcept {
    SetFocusSlot(kHostSlotId);
}

bool IsSlotUsingLiveHostInput(const LocalPlayerContext& ctx) noexcept {
    return !ctx.UsesNativeHardwareDriver() && ctx.IsActive() && CurrentControlFocusContext() == &ctx;
}

LocalPlayerContext* CurrentSimContext() noexcept {
    return sim.scope ? sim.scope->executor_.Get() : CurrentMoveSimContext();
}

LocalPlayerContext* CurrentSimSlot() noexcept {
    return sim.scope ? sim.scope->executor_.Slot() : sim.move_executor.Slot();
}

void* ResolveLocalPlMaster(LocalPlayerContext& owner, const void* player) noexcept {
    const PlayerContextRef generation(&owner);
    if (!owner.IsActive() || owner.identity.player.load(std::memory_order_acquire) != player ||
        !IsUnitLive(player)) return nullptr;
    auto* ctrl = owner.identity.ctrl.load(std::memory_order_acquire);
    if (!ctrl || CRefAt<void*>(player, kOffUPlayerHmCtrl) != ctrl ||
        CRefAt<void*>(player, kOffUPlayerHmCtrlDup) != ctrl || !IsUnitByDti(ctrl, kRvaDtiPlMaster) ||
        CRefAt<void*>(ctrl, kOffPlMasterPlayerPtr) != player) return nullptr;
    return generation.Get() == &owner ? ctrl : nullptr;
}

LocalPlayerContext* CurrentRecipientContext() noexcept { return sim.recipient.Get(); }
LocalPlayerContext* CurrentSourceContext() noexcept { return sim.source.Get(); }

LocalPlayerContext* CurrentViewFocusContext() noexcept {
    if (!sim.scope) return g_focus.GetViewFocusContext();
    auto* ctx = sim.view_focus.Get();
    return ctx ? ctx : &g_players.Host();
}

LocalPlayerContext* CurrentControlFocusContext() noexcept {
    if (!sim.scope) return g_focus.GetControlFocusContext();
    auto* ctx = sim.control_focus.Get();
    return ctx ? ctx : &g_players.Host();
}

bool IsInHudFocusScope() noexcept {
    return sim.scope && sim.scope->executor_.Get() && (sim.scope->flags_ & kSimFlagHudFocus) != 0U;
}

LocalPlayerContext* CurrentHudFocusContext() noexcept {
    return IsInHudFocusScope() ? CurrentSimContext() : nullptr;
}

bool IsCurrentContextViewFocus() noexcept {
    const auto* simCtx = CurrentSimContext();
    return !simCtx || simCtx == CurrentViewFocusContext();
}

bool IsCurrentContextControlFocus() noexcept {
    const auto* simCtx = CurrentSimContext();
    return !simCtx || simCtx == CurrentControlFocusContext();
}

PlayerContextRef::PlayerContextRef(LocalPlayerContext* ctx) noexcept
    : ctx_(ctx), generation_(ctx ? ctx->identity.generation.load(std::memory_order_acquire) : 0) {}

LocalPlayerContext* PlayerContextRef::Get() const noexcept {
    if (!ctx_ || (ctx_->IsRuntimeTicketSpawned() && !ctx_->IsNonIdle())) return nullptr;
    return ctx_->identity.generation.load(std::memory_order_acquire) == generation_ ? ctx_ : nullptr;
}

SimContextScope::SimContextScope(LocalPlayerContext* ctx, std::uint32_t flags,
                                 float virtualCamYaw, bool enabled) noexcept
    : previous_(sim.scope), executor_(ctx), flags_(flags), virtual_cam_yaw_(virtualCamYaw), enabled_(enabled) {
    if (!enabled_) return;
    if (!previous_) {
        sim.view_focus = PlayerContextRef(g_focus.GetViewFocusContext());
        sim.control_focus = PlayerContextRef(g_focus.GetControlFocusContext());
    }
    sim.scope = this;
    banks_.Enter(executor_.Get(), sim.control_focus.Get());
}

SimContextScope::~SimContextScope() {
    if (!enabled_) return;
    banks_.Leave();
    sim.scope = previous_;
    if (!previous_) {
        sim.view_focus = {};
        sim.control_focus = {};
    }
}

SourceContextScope::SourceContextScope(LocalPlayerContext* source, bool enabled) noexcept
    : previous_(sim.source), enabled_(enabled) {
    if (enabled_) sim.source = PlayerContextRef(source);
}

SourceContextScope::~SourceContextScope() {
    if (enabled_) sim.source = previous_;
}

MessageContextScope::MessageContextScope(LocalPlayerContext* recipient, LocalPlayerContext* source) noexcept
    : previous_recipient_(sim.recipient),
      source_scope_(source ? source : CurrentSimContext(), source || !CurrentSourceContext()) {
    sim.recipient = PlayerContextRef(recipient);
}

MessageContextScope::~MessageContextScope() { sim.recipient = previous_recipient_; }

HostSimContextScope::HostSimContextScope() noexcept
    : scope_(&g_players.Host()) {}

VirtualCamSimScope::VirtualCamSimScope(bool active, float yawRad) noexcept
    : scope_(CurrentSimContext(), kSimFlagUseVirtualCam, yawRad, active && CurrentSimContext()) {}

STimeSuppressScope::STimeSuppressScope() noexcept { ++sim.stime_suppress_depth; }
STimeSuppressScope::~STimeSuppressScope() { --sim.stime_suppress_depth; }

void SetMoveSimContext(LocalPlayerContext* ctx) noexcept { sim.move_executor = PlayerContextRef(ctx); }
void ClearMoveSimContext() noexcept { sim.move_executor = {}; }
LocalPlayerContext* CurrentMoveSimContext() noexcept { return sim.move_executor.Get(); }
bool IsSuppressingSTimeKill() noexcept { return sim.stime_suppress_depth > 0; }

bool GetCurrentVirtualCamYaw(float& outYawRad) noexcept {
    const auto* ctx = CurrentSimContext();
    if (!ctx) return false;
    for (auto* scope = sim.scope; scope && scope->executor_.Get() == ctx; scope = scope->previous_) {
        if ((scope->flags_ & kSimFlagUseVirtualCam) != 0U) {
            outYawRad = scope->virtual_cam_yaw_;
            return true;
        }
    }
    return false;
}

LocalPlayerContext* GetShellDamageSourceContext() noexcept { return sim.shell_dmg_source.Get(); }

ShellDamageSourceScope::ShellDamageSourceScope(LocalPlayerContext* ctx) noexcept
    : previous_(sim.shell_dmg_source),
      source_scope_(ctx, ctx && (!ctx->HasWorldAuthority() || !CurrentSourceContext())) {
    sim.shell_dmg_source = PlayerContextRef(ctx);
}

ShellDamageSourceScope::~ShellDamageSourceScope() { sim.shell_dmg_source = previous_; }

} // namespace mhw_ally
