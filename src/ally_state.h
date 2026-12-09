#pragma once

// ============================================================================
//  Shared Ally Configuration, Lifecycle State & Live Telemetry
// ============================================================================

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "engine_1523.h"
#include "../include/mhw_ally_api.h"

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace mhw_ally {

enum AllyLifecycleState : int32_t {
    kStateIdle = 0,
    kStateLoadingTickets = 1,
    kStateWaitingInit = 2,
    kStateActive = 3
};

enum AllyControlMode : int32_t {
    kModeStandby   = 0,
    kModeBasicMove = 1,
    kModeMirror    = 2,
    kModeReplay    = 3
};

enum BasicMovePattern : int32_t {
    kBasicFollowWalk  = 0,
    kBasicOrbit       = 1,
    kBasicManualStick = 2
};

struct AllyConfig {
    std::atomic<int32_t> mode{kModeMirror};
    std::atomic<int32_t> basic_pattern{kBasicFollowWalk};
    std::atomic<bool>    basic_sprint{false};
    std::atomic<float>   manual_lx{0.0f};
    std::atomic<float>   manual_ly{0.0f};

    std::atomic<bool>    mirror_copy_pos{true};
    std::atomic<bool>    mirror_copy_rot{true};
    std::atomic<bool>    mirror_sync_slinger{true};
    std::atomic<bool>    mirror_sync_emotes{true};
    std::atomic<bool>    mirror_sync_items{true};
    std::atomic<float>   mirror_offset_x{0.0f}; // cm (0 = exact position copy)
    std::atomic<float>   mirror_offset_z{0.0f}; // cm

    std::atomic<bool>    enable_hitstop{true};
    std::atomic<bool>    enable_online_dmg_auth{true};
    std::atomic<bool>    enable_hurtbox{true};
    std::atomic<bool>    keep_hp_full{false};
    std::atomic<bool>    auto_revive{true};
    std::atomic<bool>    use_virtual_pouch{true};
    std::atomic<bool>     allow_auto_sheathe{false};
    std::atomic<bool>     enable_scene_interact{true};
    std::atomic<bool>     enable_independent_aggro{true};
    std::atomic<bool>     enable_engine_aim_raycast{true};
    std::atomic<bool>     enable_farcaster_warp{true};
    std::atomic<uint32_t> interact_allow_mask{MHW_ALLY_INTERACT_MASK_DEFAULT_SAFE};
    std::atomic<bool>     trace_mp_misses{false};
};

struct PendingDtorPair {
    std::atomic<void*> pl{nullptr};
    std::atomic<void*> ctrl{nullptr};
};

constexpr std::size_t kMaxPendingDtors = 8U;

struct AllyRuntime {
    std::atomic<int32_t>  state{kStateIdle};
    std::atomic<void*>    player{nullptr};
    std::atomic<void*>    ctrl{nullptr};
    std::atomic<void*>    cam{nullptr};
    std::atomic<void**>   orig_vft{nullptr};
    PendingDtorPair       pending_dtors[kMaxPendingDtors];
    int32_t               ticket_wait_frames = 0;
    int32_t               spawn_area_id = -1;
    float                 orbit_angle = 0.0f;
    float                 dead_elapsed_sec = 0.0f;
    bool                  saved_line10_mt_bit = false;

    // Cross-thread requests (UI -> game main thread)
    std::atomic<bool>     req_spawn{false};
    std::atomic<bool>     req_despawn{false};
    std::atomic<bool>     req_teleport{false};
    std::atomic<bool>     req_refill_pouch{false};
    std::atomic<bool>     req_apply_meal{false};
    std::atomic<int32_t>  req_pulse_bit{-1};
    std::atomic<int32_t>  req_pulse_frames{0};

    // Active pulse countdown & mash detection state (main thread only)
    int32_t               active_pulse_bit = -1;
    int32_t               active_pulse_rem = 0;
    int32_t               prev_dmg_react_id = 0;
    std::uint64_t         prev_mash_vpad_bits = 0ULL;
    float                 prev_mash_lx = 0.0f;
    float                 prev_mash_ly = 0.0f;
    int32_t               mash_cooldown_frames = 0; // sustain timer (frames remaining while mash-gacha holds active)
    float                 prev_mash_angle = 0.0f;
    bool                  has_prev_mash_angle = false;
    float                 mash_wiggle_accum = 0.0f;
    std::uint32_t         prev_host_slinger_id = 0xFFFFFFFFU;
    std::uint32_t         prev_host_slinger_cnt = 0U;
    bool                  ally_has_picked_slinger = false;
    bool                  ally_used_gm063_intro = false;
    bool                  prev_ally_wingdrake = false;
    std::uint32_t         pending_mirror_item_id = 0U;
    std::uint8_t          pending_mirror_item_shortcut = 0U;
    std::int32_t          pending_mirror_item_frames = 0;

    // Telemetry counters
    std::atomic<uint64_t> ally_ticks{0};
    std::atomic<uint64_t> post_ticks{0};
    std::atomic<uint64_t> late_ticks{0};
    std::atomic<uint64_t> trans_ticks{0};
    std::atomic<uint64_t> cam_ticks{0};
    std::atomic<bool>     logged_input_diag{false};
    std::atomic<uint64_t> hitstop_triggers{0};
    std::atomic<uint64_t> dmg_auth_allows{0};
    std::atomic<uint64_t> dmg_react_count{0};
    std::atomic<int32_t>  last_dmg_react_id{0};
    std::atomic<uint32_t> last_flags_8938{0};
    std::atomic<uint32_t> last_flags_893c{0};
    std::atomic<uint32_t> last_slinger_id{0x1EU};
    std::atomic<uint32_t> last_slinger_cnt{0};
    std::atomic<uint64_t> emote_syncs{0};
    std::atomic<uint32_t> last_emote_id{0};
    std::atomic<uint64_t> item_syncs{0};
    std::atomic<uint32_t> last_item_id{0};
    std::atomic<uint64_t> revive_count{0};
    std::atomic<uint64_t> wide_range_heals{0};
    std::atomic<uint64_t> health_aug_procs{0};
    std::atomic<uint64_t> mash_pulses{0};
    std::atomic<uint32_t> pouch_slot_count{0};
    std::atomic<uint64_t> pouch_consumes{0};
    std::atomic<int32_t>  last_interact_kind{0}; // 0=None, 1=Gather/Slinger, 2=Wingdrake, 3=Carve, 4=CampWingdrake, 5=WedgeBeetle
    std::atomic<uint64_t> scene_pickups{0};
    std::atomic<uint64_t> scene_carves{0};
    std::atomic<uint64_t> scene_wingdrake_rides{0};
    std::atomic<uint64_t> scene_camp_wingdrakes{0};
    std::atomic<uint64_t> scene_wedge_beetles{0};
    std::atomic<uint64_t> scene_farcaster_warps{0};
    std::atomic<uint64_t> farcaster_host_warps_blocked{0};
    std::atomic<uint64_t> craft_syncs{0};
    std::atomic<uint64_t> independent_aggro_syncs{0};
    std::atomic<uint64_t> aim_raycasts{0};
    std::atomic<uint64_t> meal_applies{0};
    std::atomic<uint64_t> api_callbacks{0};
    std::atomic<uint64_t> shadow_save_hits{0};
    std::atomic<uint64_t> mp_trace_hits{0};
    std::atomic<int32_t>  last_action_set{0};
    std::atomic<int32_t>  last_action_id{0};
    std::atomic<int32_t>  last_hitstop_state{-1};
    std::atomic<float>    last_hp{0.0f};
    std::atomic<float>    last_max_hp{0.0f};
    std::atomic<float>    last_pos_x{0.0f};
    std::atomic<float>    last_pos_y{0.0f};
    std::atomic<float>    last_pos_z{0.0f};
    std::atomic<uint64_t> last_vpad_bits{0};
    std::atomic<float>    last_vpad_lx{0.0f};
    std::atomic<float>    last_vpad_ly{0.0f};
};

extern AllyConfig        g_cfg;
extern AllyRuntime       g_ally;
extern void*             g_allyPlMasterVft[kPlMasterVftCloneCount];

extern HMODULE           g_self_mod;
extern std::uintptr_t    g_base;
extern std::atomic<bool> g_hooks_ok;
extern std::atomic<bool> g_shutting_down;

void ResetAllyTelemetry();

// SRWLOCK-guarded v0.4.0 Control Profile & Loadout/Meal configuration
bool SetAllyControlProfile(const MhwAllyControlProfile& profile);
void GetAllyControlProfile(MhwAllyControlProfile& outProfile);
bool IsAllyControlProfileOverrideEnabled();
std::uint64_t GetAllyControlProfileGeneration();

bool SetAllyLoadoutSpec(const MhwAllyLoadoutSpec& spec);
void GetAllyLoadoutSpec(MhwAllyLoadoutSpec& outSpec);
void ClearAllyLoadoutSpec();

// SRWLOCK-guarded thread-safe Observation snapshot buffer (main thread -> C11 API / render thread)
void PublishAllyObservation(const MhwAllyObservation& obs);
void PublishAllySelfObservation(
    const MhwAllySelfObs& selfObs,
    std::uint64_t frameSeq,
    float simTimeSec,
    float dtSec,
    std::int32_t areaId,
    std::int32_t controlMode);
bool CopyLatestObservation(MhwAllyObservation& outObs);
void ClearAllyObservation();

} // namespace mhw_ally
