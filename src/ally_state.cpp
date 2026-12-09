#include "ally_state.h"

#include <cstring>

namespace mhw_ally {

namespace {

struct ProfileStore {
    SRWLOCK lock = SRWLOCK_INIT;
    MhwAllyControlProfile profile{};
    std::atomic<bool> override_fast{false};
    std::atomic<std::uint64_t> generation{1ULL};

    ProfileStore() {
        MhwAlly_InitControlProfile(&profile);
    }
};

struct LoadoutStore {
    SRWLOCK lock = SRWLOCK_INIT;
    MhwAllyLoadoutSpec spec{};

    LoadoutStore() {
        MhwAlly_InitLoadoutSpec(&spec);
    }
};

struct ObservationStore {
    SRWLOCK lock = SRWLOCK_INIT;
    MhwAllyObservation obs{};

    ObservationStore() {
        std::memset(&obs, 0, sizeof(obs));
        obs.structSize = static_cast<std::uint32_t>(sizeof(MhwAllyObservation));
        obs.self.structSize = static_cast<std::uint32_t>(sizeof(MhwAllySelfObs));
    }
};

ProfileStore     g_profile_store;
LoadoutStore     g_loadout_store;
ObservationStore g_obs_store;

} // namespace

AllyConfig        g_cfg;
AllyRuntime       g_ally;
void*             g_allyPlMasterVft[kPlMasterVftCloneCount] = {};

HMODULE           g_self_mod = nullptr;
std::uintptr_t    g_base = 0;
std::atomic<bool> g_hooks_ok{false};
std::atomic<bool> g_shutting_down{false};

void ResetAllyTelemetry() {
    g_ally.ally_ticks.store(0, std::memory_order_relaxed);
    g_ally.post_ticks.store(0, std::memory_order_relaxed);
    g_ally.late_ticks.store(0, std::memory_order_relaxed);
    g_ally.trans_ticks.store(0, std::memory_order_relaxed);
    g_ally.cam_ticks.store(0, std::memory_order_relaxed);
    g_ally.logged_input_diag.store(false, std::memory_order_relaxed);
    g_ally.hitstop_triggers.store(0, std::memory_order_relaxed);
    g_ally.dmg_auth_allows.store(0, std::memory_order_relaxed);
    g_ally.dmg_react_count.store(0, std::memory_order_relaxed);
    g_ally.last_dmg_react_id.store(0, std::memory_order_relaxed);
    g_ally.last_flags_8938.store(0, std::memory_order_relaxed);
    g_ally.last_flags_893c.store(0, std::memory_order_relaxed);
    g_ally.last_slinger_id.store(0x1EU, std::memory_order_relaxed);
    g_ally.last_slinger_cnt.store(0, std::memory_order_relaxed);
    g_ally.emote_syncs.store(0, std::memory_order_relaxed);
    g_ally.last_emote_id.store(0, std::memory_order_relaxed);
    g_ally.item_syncs.store(0, std::memory_order_relaxed);
    g_ally.last_item_id.store(0, std::memory_order_relaxed);
    g_ally.revive_count.store(0, std::memory_order_relaxed);
    g_ally.wide_range_heals.store(0, std::memory_order_relaxed);
    g_ally.health_aug_procs.store(0, std::memory_order_relaxed);
    g_ally.mash_pulses.store(0, std::memory_order_relaxed);
    g_ally.pouch_slot_count.store(0, std::memory_order_relaxed);
    g_ally.pouch_consumes.store(0, std::memory_order_relaxed);
    g_ally.last_interact_kind.store(0, std::memory_order_relaxed);
    g_ally.scene_pickups.store(0, std::memory_order_relaxed);
    g_ally.scene_carves.store(0, std::memory_order_relaxed);
    g_ally.scene_wingdrake_rides.store(0, std::memory_order_relaxed);
    g_ally.scene_camp_wingdrakes.store(0, std::memory_order_relaxed);
    g_ally.scene_wedge_beetles.store(0, std::memory_order_relaxed);
    g_ally.scene_farcaster_warps.store(0, std::memory_order_relaxed);
    g_ally.farcaster_host_warps_blocked.store(0, std::memory_order_relaxed);
    g_ally.craft_syncs.store(0, std::memory_order_relaxed);
    g_ally.independent_aggro_syncs.store(0, std::memory_order_relaxed);
    g_ally.aim_raycasts.store(0, std::memory_order_relaxed);
    g_ally.meal_applies.store(0, std::memory_order_relaxed);
    g_ally.api_callbacks.store(0, std::memory_order_relaxed);
    g_ally.shadow_save_hits.store(0, std::memory_order_relaxed);
    g_ally.mp_trace_hits.store(0, std::memory_order_relaxed);
    g_ally.last_action_set.store(0, std::memory_order_relaxed);
    g_ally.last_action_id.store(0, std::memory_order_relaxed);
    g_ally.last_hitstop_state.store(-1, std::memory_order_relaxed);
    g_ally.last_hp.store(0.0f, std::memory_order_relaxed);
    g_ally.last_max_hp.store(0.0f, std::memory_order_relaxed);
    g_ally.last_pos_x.store(0.0f, std::memory_order_relaxed);
    g_ally.last_pos_y.store(0.0f, std::memory_order_relaxed);
    g_ally.last_pos_z.store(0.0f, std::memory_order_relaxed);
    g_ally.last_vpad_bits.store(0, std::memory_order_relaxed);
    g_ally.last_vpad_lx.store(0.0f, std::memory_order_relaxed);
    g_ally.last_vpad_ly.store(0.0f, std::memory_order_relaxed);
    ClearAllyObservation();
}

bool SetAllyControlProfile(const MhwAllyControlProfile& profile) {
    if (profile.structSize != static_cast<std::uint32_t>(sizeof(MhwAllyControlProfile))) {
        return false;
    }
    MhwAllyControlProfile sanitized = profile;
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

    AcquireSRWLockExclusive(&g_profile_store.lock);
    g_profile_store.profile = sanitized;
    g_profile_store.override_fast.store(sanitized.overrideEnabled != 0U, std::memory_order_release);
    g_profile_store.generation.fetch_add(1ULL, std::memory_order_acq_rel);
    ReleaseSRWLockExclusive(&g_profile_store.lock);
    return true;
}

void GetAllyControlProfile(MhwAllyControlProfile& outProfile) {
    AcquireSRWLockShared(&g_profile_store.lock);
    outProfile = g_profile_store.profile;
    ReleaseSRWLockShared(&g_profile_store.lock);
    outProfile.structSize = static_cast<std::uint32_t>(sizeof(MhwAllyControlProfile));
}

bool IsAllyControlProfileOverrideEnabled() {
    return g_profile_store.override_fast.load(std::memory_order_acquire);
}

std::uint64_t GetAllyControlProfileGeneration() {
    return g_profile_store.generation.load(std::memory_order_acquire);
}

bool SetAllyLoadoutSpec(const MhwAllyLoadoutSpec& spec) {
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

    AcquireSRWLockExclusive(&g_loadout_store.lock);
    g_loadout_store.spec = sanitized;
    ReleaseSRWLockExclusive(&g_loadout_store.lock);
    return true;
}

void GetAllyLoadoutSpec(MhwAllyLoadoutSpec& outSpec) {
    AcquireSRWLockShared(&g_loadout_store.lock);
    outSpec = g_loadout_store.spec;
    ReleaseSRWLockShared(&g_loadout_store.lock);
    outSpec.structSize = static_cast<std::uint32_t>(sizeof(MhwAllyLoadoutSpec));
    outSpec.meal.structSize = static_cast<std::uint32_t>(sizeof(MhwAllyMealSpec));
}

void ClearAllyLoadoutSpec() {
    AcquireSRWLockExclusive(&g_loadout_store.lock);
    MhwAlly_InitLoadoutSpec(&g_loadout_store.spec);
    ReleaseSRWLockExclusive(&g_loadout_store.lock);
}

void PublishAllyObservation(const MhwAllyObservation& obs) {
    MhwAllyObservation copy = obs;
    copy.structSize = static_cast<std::uint32_t>(sizeof(MhwAllyObservation));
    copy.self.structSize = static_cast<std::uint32_t>(sizeof(MhwAllySelfObs));
    if (copy.monsterCount > MHW_ALLY_MAX_MONSTERS) {
        copy.monsterCount = MHW_ALLY_MAX_MONSTERS;
    }
    for (std::uint32_t i = 0; i < copy.monsterCount; ++i) {
        copy.monsters[i].structSize = static_cast<std::uint32_t>(sizeof(MhwAllyMonsterObs));
    }

    AcquireSRWLockExclusive(&g_obs_store.lock);
    g_obs_store.obs = copy;
    ReleaseSRWLockExclusive(&g_obs_store.lock);
}

void PublishAllySelfObservation(
    const MhwAllySelfObs& selfObs,
    std::uint64_t frameSeq,
    float simTimeSec,
    float dtSec,
    std::int32_t areaId,
    std::int32_t controlMode) {
    MhwAllySelfObs selfCopy = selfObs;
    selfCopy.structSize = static_cast<std::uint32_t>(sizeof(MhwAllySelfObs));

    AcquireSRWLockExclusive(&g_obs_store.lock);
    g_obs_store.obs.structSize  = static_cast<std::uint32_t>(sizeof(MhwAllyObservation));
    g_obs_store.obs.valid       = 1U;
    g_obs_store.obs.frameSeq    = frameSeq;
    g_obs_store.obs.simTimeSec  = simTimeSec;
    g_obs_store.obs.dtSec       = dtSec;
    g_obs_store.obs.areaId      = areaId;
    g_obs_store.obs.controlMode = static_cast<std::uint32_t>(controlMode);
    g_obs_store.obs.self        = selfCopy;
    ReleaseSRWLockExclusive(&g_obs_store.lock);
}

bool CopyLatestObservation(MhwAllyObservation& outObs) {
    AcquireSRWLockShared(&g_obs_store.lock);
    outObs = g_obs_store.obs;
    ReleaseSRWLockShared(&g_obs_store.lock);
    outObs.structSize = static_cast<std::uint32_t>(sizeof(MhwAllyObservation));
    outObs.self.structSize = static_cast<std::uint32_t>(sizeof(MhwAllySelfObs));
    return outObs.valid != 0U;
}

void ClearAllyObservation() {
    AcquireSRWLockExclusive(&g_obs_store.lock);
    std::memset(&g_obs_store.obs, 0, sizeof(g_obs_store.obs));
    g_obs_store.obs.structSize = static_cast<std::uint32_t>(sizeof(MhwAllyObservation));
    g_obs_store.obs.self.structSize = static_cast<std::uint32_t>(sizeof(MhwAllySelfObs));
    ReleaseSRWLockExclusive(&g_obs_store.lock);
}

} // namespace mhw_ally
