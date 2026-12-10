#pragma once

// ============================================================================
//  Local player state, registry, and simulation context
// ============================================================================

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "engine_1523.h"
#include "ally_pouch.h"
#include "ally_input.h"
#include "../include/mhw_ally_api.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <unordered_map>

namespace mhw_ally {

enum AllyLifecycleState : std::int32_t {
    kStateIdle = 0,
    kStateLoadingTickets = 1,
    kStateWaitingInit = 2,
    kStateActive = 3
};

enum AllyControlMode : std::int32_t {
    kModeStandby   = 0,
    kModeBasicMove = 1,
    kModeMirror    = 2,
    kModeReplay    = 3,
    kModeGamepad   = 4
};

enum BasicMovePattern : std::int32_t {
    kBasicFollowWalk  = 0,
    kBasicOrbit       = 1,
    kBasicManualStick = 2
};

struct PendingDtorPair {
    std::atomic<void*> pl{nullptr};
    std::atomic<void*> ctrl{nullptr};
};

constexpr std::size_t kMaxPendingDtors = 8U;

struct AllyVirtualPadState {
    std::uint64_t cur_vpad_bits = 0ULL;
    std::uint64_t trig_vpad_bits = 0ULL;
    float lx = 0.0f;
    float ly = 0.0f;
    float rx = 0.0f;
    float ry = 0.0f;
    bool mash_trigger = false;
    std::uint8_t mash_phase = 0U;
};

constexpr std::size_t kMaxLocalPlayers = 4U;
constexpr std::uint32_t kHostSlotId = 0U;
constexpr std::uint32_t kPrimaryAllySlotId = 1U;

enum class PlayerDriverKind : std::int32_t {
    HostNative = 0, Standby, BasicMove, Mirror, Replay, HumanGamepad, ExternalC11, LiveHostInput
};

enum SimExecFlags : std::uint32_t {
    kSimFlagNone = 0U,
    kSimFlagUseVirtualCam = 1U << 0,
    kSimFlagSuppressHostInput = 1U << 1,
    kSimFlagHudFocus = 1U << 2
};

struct PlayerIdentityState {
    std::uint32_t slot_id = kHostSlotId;
    bool is_host = false;
    std::uint64_t synthetic_steam_id = 0ULL;
    std::int32_t member_idx = -1;
    std::uint64_t last_applied_revive_count = 0ULL;
    std::atomic<std::int32_t>  state{kStateIdle};
    std::atomic<void*>    player{nullptr};
    std::atomic<void*>    ctrl{nullptr};
    std::atomic<void*>    cam{nullptr};
    std::atomic<void*>    dummy_parent{nullptr};
    std::atomic<void**>   orig_vft{nullptr};
    PendingDtorPair       pending_dtors[kMaxPendingDtors]{};
    std::int32_t               ticket_wait_frames = 0;
    std::int32_t               spawn_area_id = -1;
    float                 dead_elapsed_sec = 0.0f;
    std::atomic<bool>     req_spawn{false};
    std::atomic<bool>     req_despawn{false};
    std::atomic<bool>     req_teleport{false};
    std::atomic<bool>     req_refill_pouch{false};
    std::atomic<bool>     req_apply_meal{false};
    std::atomic<std::int32_t>  req_pulse_bit{-1};
    std::atomic<std::int32_t>  req_pulse_frames{0};
    std::int32_t               prev_dmg_react_id = 0;
};

struct PendingItemReq {
    std::uint32_t item_id = 0U;
    bool          from_shortcut = false;
};

struct PendingGestureReq {
    std::int32_t gesture_id = -1;
    std::uint8_t sub_flag   = 0U;
};

struct PendingCraftReq {
    std::int32_t  recipe_id = -1;
    std::uint32_t result_item_id = 0U;
    std::int32_t  count = 0;
};

struct MhaSample;

// Playback timelines share the recorder's lock and immutable loaded samples.
struct PlayerReplayState {
    bool active = false;
    bool first_sample = true;
    bool need_align_start_pos = false;
    std::atomic<bool> need_reset_transient{false};
    std::uint32_t cursor_idx = 0U;
    float playback_t = 0.0f;
    std::uint32_t tail_drain_frames = 0U;
    std::deque<PendingItemReq> fifo_items;
    std::deque<PendingGestureReq> fifo_gestures;
    std::deque<PendingCraftReq> fifo_crafts;
    std::uint32_t fifo_mash_count = 0U;

    void ClearQueues();
    bool HasPendingOneShots() const;
    void EnqueueOneShotsFromSample(const MhaSample& sample);
    bool DrainOneShotsToOutput(AllyFrameInput& out);
    void ResetCursor();
};

struct PlayerInputState {
    std::atomic<std::int32_t> driver_kind{static_cast<std::int32_t>(PlayerDriverKind::Mirror)};
    std::atomic<std::int32_t> gamepad_index{1};
    AllyFrameInput last_frame_input{};
    PlayerReplayState replay;
    float                 orbit_angle = 0.0f;
    std::int32_t               active_pulse_bit = -1;
    std::int32_t               active_pulse_rem = 0;
    AllyVirtualPadState   virtual_pad{};
};

struct PlayerInventoryState;

class ShadowControlSave {
public:
    ShadowControlSave() = default;
    ShadowControlSave(const ShadowControlSave&) = delete;
    ShadowControlSave& operator=(const ShadowControlSave&) = delete;

    bool EnsureInit();
    void* GetSynced(const PlayerInventoryState& inv);
    void Release();

private:
    SRWLOCK lock_ = SRWLOCK_INIT;
    void* base_ = nullptr;
    std::atomic<std::uint64_t> synced_gen_{0ULL};
};

struct PlayerInventoryState {
    AllyVirtualPouch pouch;
    ShadowControlSave shadow_save;
    mutable SRWLOCK profile_lock = SRWLOCK_INIT;
    MhwAllyControlProfile profile{};
    std::atomic<bool> profile_override_fast{false};
    std::atomic<std::uint64_t> profile_gen{1ULL};
    mutable SRWLOCK loadout_lock = SRWLOCK_INIT;
    MhwAllyLoadoutSpec loadout{};

    PlayerInventoryState();
    bool SetControlProfile(const MhwAllyControlProfile& value);
    void GetControlProfile(MhwAllyControlProfile& outProfile) const;
    bool IsProfileOverrideEnabled() const;
    std::uint64_t GetProfileGeneration() const;
    bool SetLoadoutSpec(const MhwAllyLoadoutSpec& spec);
    void GetLoadoutSpec(MhwAllyLoadoutSpec& outSpec) const;
    void ClearLoadoutSpec();
};

struct PlayerCamColClone {
    static constexpr std::size_t kMaxNodes = 4U;
    static constexpr std::size_t kSizeCCollNode = 0x58U;
    static constexpr std::size_t kSizeRCollGeom = 0xC8U;
    static constexpr std::size_t kSizeCCollGeom = 0x70U;

    std::atomic<void*> obj_coll{nullptr};
    std::uint32_t node_count = 0U;
    std::uint32_t patched_node_count = 0U;
    void* orig_node[kMaxNodes] = {};
    void* orig_geom[kMaxNodes] = {};
    void* geom_ptr_slot[kMaxNodes] = {};
    alignas(16) std::uint8_t c_coll_node[kMaxNodes][kSizeCCollNode] = {};
    alignas(16) std::uint8_t r_coll_geom[kMaxNodes][kSizeRCollGeom] = {};
    alignas(16) std::uint8_t c_coll_geom[kMaxNodes][kSizeCCollGeom] = {};
};

struct PlayerCameraState {
    bool has_virtual_cam = false;
    float virtual_cam_yaw = 0.0f;
    float virtual_cam_pitch = 0.0f;
    bool has_explicit_aim = false;
    float aim_origin[3] = {};
    float aim_dir[3] = {0.0f, 0.0f, 1.0f};
    float reticle_pos[3] = {};
};

struct SnapshotItem {
    std::uint32_t item_id = 0U;
    std::uint32_t count   = 0U;
};

struct NodeQuota {
    std::int32_t  remaining         = 0;     // -1 = infinite, >= 0 = remaining ally picks/carves
    std::uint32_t picks_done        = 0U;
    std::uint32_t snapshot_count    = 0U;    // 0..16 finite ring-buffer entries snapshotted on first sight
    SnapshotItem  snapshot_items[16] = {};
    bool          saw_host_depleted = false; // tracks node depletion -> respawn refresh for uGm000
    double        depleted_time_sec = -1.0;  // monotonic time when ally exhausted finite uGm000 quota
    float         respawn_sec       = 0.0f;  // uGm000+0x8E8 (>0 = respawning node, 0 = one-shot drop)
};

struct PushedCand {
    std::uint32_t entryId;
    float pos[3];
};

struct SActBtnTail {
    alignas(8) std::uint8_t regionA[kSizeSActBtnPerPlayerA]{};
    std::uint8_t regionB[kSizeSActBtnPerPlayerB]{};
};

struct PlayerInteractState {
    std::mutex quota_mutex;
    std::unordered_map<const void*, NodeQuota> gm_quotas;
    std::unordered_map<const void*, NodeQuota> carve_quotas;
    std::uint64_t rng_state = 0x9E3779B97F4A7C15ULL;
    bool prev_wedge_beetle = false;
    std::mutex push_mutex;
    PushedCand pushed_cands[kMaxSActBtnCandidates]{};
    std::size_t pushed_count = 0U;
    AllyFrameInput frame_input{};
    SActBtnTail sactbtn_tail{};
    std::uint64_t sactbtn_history_gen = 0ULL;
    bool                  has_picked_slinger = false;
    bool                  used_gm063_intro = false;
    bool                  prev_wingdrake = false;
};

struct PlayerPolicyState {
    std::atomic<std::int32_t> mode{kModeMirror};
    std::atomic<std::int32_t> basic_pattern{kBasicFollowWalk};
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
    std::atomic<bool>    enable_hurtbox{true};
    std::atomic<bool>    keep_hp_full{false};
    std::atomic<bool>    auto_revive{true};
    std::atomic<bool>    use_virtual_pouch{true};
    std::atomic<bool>     allow_auto_sheathe{false};
    std::atomic<bool>     enable_scene_interact{true};
    std::atomic<bool>     enable_independent_aggro{true};
    std::atomic<bool>     enable_engine_aim_raycast{true};
    std::atomic<bool>     enable_farcaster_warp{true};
    std::atomic<std::uint32_t> interact_allow_mask{MHW_ALLY_INTERACT_MASK_DEFAULT_SAFE};
    std::uint32_t         prev_host_slinger_id = 0xFFFFFFFFU;
    std::uint32_t         prev_host_slinger_cnt = 0U;
    std::uint32_t         pending_mirror_item_id = 0U;
    std::uint8_t          pending_mirror_item_shortcut = 0U;
    std::int32_t          pending_mirror_item_frames = 0;
};

struct PlayerTelemetry {
    std::atomic<std::uint64_t> ally_ticks{0};
    std::atomic<std::uint64_t> post_ticks{0};
    std::atomic<std::uint64_t> late_ticks{0};
    std::atomic<std::uint64_t> trans_ticks{0};
    std::atomic<std::uint64_t> cam_ticks{0};
    std::atomic<bool>     logged_input_diag{false};
    std::atomic<std::uint64_t> hitstop_triggers{0};
    std::atomic<std::uint64_t> dmg_auth_allows{0};
    std::atomic<std::uint64_t> dmg_react_count{0};
    std::atomic<std::int32_t>  last_dmg_react_id{0};
    std::atomic<std::uint32_t> last_flags_8938{0};
    std::atomic<std::uint32_t> last_flags_893c{0};
    std::atomic<std::uint32_t> last_slinger_id{0x1EU};
    std::atomic<std::uint32_t> last_slinger_cnt{0};
    std::atomic<std::uint64_t> emote_syncs{0};
    std::atomic<std::uint32_t> last_emote_id{0};
    std::atomic<std::uint64_t> item_syncs{0};
    std::atomic<std::uint32_t> last_item_id{0};
    std::atomic<std::uint64_t> revive_count{0};
    std::atomic<std::uint64_t> wide_range_heals{0};
    std::atomic<std::uint64_t> health_aug_procs{0};
    std::atomic<std::uint64_t> mash_pulses{0};
    std::atomic<std::int32_t>  last_interact_kind{0}; // 0=None, 1=Gather/Slinger, 2=Wingdrake, 3=Carve, 4=CampWingdrake, 5=WedgeBeetle
    std::atomic<std::uint64_t> scene_pickups{0};
    std::atomic<std::uint64_t> scene_carves{0};
    std::atomic<std::uint64_t> scene_wingdrake_rides{0};
    std::atomic<std::uint64_t> scene_camp_wingdrakes{0};
    std::atomic<std::uint64_t> scene_wedge_beetles{0};
    std::atomic<std::uint64_t> scene_farcaster_warps{0};
    std::atomic<std::uint64_t> farcaster_host_warps_blocked{0};
    std::atomic<std::uint64_t> craft_syncs{0};
    std::atomic<std::uint64_t> independent_aggro_syncs{0};
    std::atomic<std::uint64_t> aim_raycasts{0};
    std::atomic<std::uint64_t> meal_applies{0};
    std::atomic<std::uint64_t> api_callbacks{0};
    std::atomic<std::uint64_t> shadow_save_hits{0};
    std::atomic<std::int32_t>  last_action_set{0};
    std::atomic<std::int32_t>  last_action_id{0};
    std::atomic<std::int32_t>  last_hitstop_state{-1};
    std::atomic<float>    last_hp{0.0f};
    std::atomic<float>    last_max_hp{0.0f};
    std::atomic<float>    last_pos_x{0.0f};
    std::atomic<float>    last_pos_y{0.0f};
    std::atomic<float>    last_pos_z{0.0f};
    std::atomic<std::uint64_t> last_vpad_bits{0};
    std::atomic<float>    last_vpad_lx{0.0f};
    std::atomic<float>    last_vpad_ly{0.0f};
};

struct PlayerHudSnapshot {
    bool valid = false;
    std::int32_t item_bar_cursor = 0;
    std::int32_t ammo_bar_cursor = 0;
    std::int32_t coating_bar_cursor = -1;
    std::uint8_t radial_wheel_state = 0U;
    std::uint8_t ghillie_hud_flag = 0U;
    std::uint8_t reticle_hud_flag = 0U;
    std::int32_t last_weapon_type = -1;
};

struct PlayerObservationState {
    mutable SRWLOCK lock = SRWLOCK_INIT;
    MhwAllyObservation snapshot{};
    std::uint64_t frame_seq = 0ULL;
    float sim_time_sec = 0.0f;

    PlayerObservationState();
    void PublishObservation(const MhwAllyObservation& obs);
    void PublishSelfObservation(const MhwAllySelfObs& selfObs, std::uint64_t frameSeq,
                                float simTimeSec, float dtSec, std::int32_t areaId,
                                std::int32_t controlMode);
    bool CopyLatestObservation(MhwAllyObservation& outObs) const;
    void ClearObservation();
};

struct LocalPlayerContext {
    PlayerIdentityState identity;
    PlayerInputState input;
    PlayerInventoryState inventory;
    PlayerCameraState camera;
    PlayerCamColClone cam_col;
    PlayerInteractState interact;
    PlayerPolicyState policy;
    PlayerHudSnapshot hud;
    PlayerObservationState obs;
    PlayerTelemetry telemetry;

    bool IsHost() const noexcept { return identity.is_host; }
    bool IsActive() const noexcept { return identity.state.load(std::memory_order_acquire) == kStateActive; }
    bool IsNonIdle() const noexcept { return identity.state.load(std::memory_order_acquire) != kStateIdle; }
    void ResetTelemetry();
    std::int32_t CraftByRecipe(std::uint32_t recipeIdx, std::int32_t count);
    std::int32_t CraftByResultItem(std::uint32_t resultItemId, std::int32_t count);
};

class LocalPlayerRegistry {
public:
    LocalPlayerRegistry();
    LocalPlayerContext& Host() noexcept { return contexts_[kHostSlotId]; }
    LocalPlayerContext& PrimaryAlly() noexcept { return contexts_[kPrimaryAllySlotId]; }
    LocalPlayerContext& Slot(std::uint32_t idx) noexcept { return contexts_[idx]; }

    void SyncHostHandles(void* mainPl, void* mainCtrl, void* mainCam);
    LocalPlayerContext* FindByPlayer(const void* handle) noexcept;
    LocalPlayerContext* FindByCtrl(const void* handle) noexcept;
    LocalPlayerContext* FindByCam(const void* handle) noexcept;
    LocalPlayerContext* FindAllyByPlayer(const void* handle) noexcept;
    LocalPlayerContext* FindActiveAllyByPlayer(const void* handle) noexcept;
    LocalPlayerContext* FindAllyByCtrl(const void* handle) noexcept;
    LocalPlayerContext* FindAllyByCam(const void* handle) noexcept;
    LocalPlayerContext* FindAllyByObjColl(const void* objColl) noexcept;
    LocalPlayerContext* FindActiveAllyByCam(const void* handle) noexcept;
    LocalPlayerContext* FindAllyByWeapon(const void* handle) noexcept;
    LocalPlayerContext* FindAllyByOwnedUnit(const void* handle) noexcept;

    bool IsSyntheticSteamId(std::uint64_t id) const noexcept;
    PendingDtorPair* BeginPendingDtor(void* ctrl) noexcept;
    bool AnyActiveAlly() const noexcept;
    bool AnyNonIdleAlly() const noexcept;
    bool InitAllyShadowSaves();
    void ReleaseAllShadowSaves();

    template<class Fn>
    void ForEachAlly(Fn&& fn) {
        for (std::size_t i = kPrimaryAllySlotId; i < kMaxLocalPlayers; ++i) {
            fn(contexts_[i]);
        }
    }

    template<class Fn>
    void ForEachActiveAlly(Fn&& fn) {
        ForEachAlly([&](LocalPlayerContext& ctx) {
            if (ctx.IsActive()) fn(ctx);
        });
    }

private:
    LocalPlayerContext contexts_[kMaxLocalPlayers];
};

struct FocusState {
    std::atomic<std::uint32_t> view_focus_slot{kHostSlotId};
    std::atomic<std::uint32_t> control_focus_slot{kHostSlotId};

    std::uint32_t GetViewFocusSlot() const noexcept { return view_focus_slot.load(std::memory_order_acquire); }
    std::uint32_t GetControlFocusSlot() const noexcept { return control_focus_slot.load(std::memory_order_acquire); }
    void SetViewFocusSlot(std::uint32_t slot) noexcept { view_focus_slot.store(slot, std::memory_order_release); }
    void SetControlFocusSlot(std::uint32_t slot) noexcept { control_focus_slot.store(slot, std::memory_order_release); }
    void SetFocusSlot(std::uint32_t slot) noexcept {
        SetViewFocusSlot(slot);
        SetControlFocusSlot(slot);
    }
    bool IsViewingAlly() const noexcept;
    bool IsControllingAlly() const noexcept;
    void ClearIfSlot(std::uint32_t slotId) noexcept;
    void ResetToHost() noexcept;
    LocalPlayerContext* GetViewFocusContext() const noexcept;
    LocalPlayerContext* GetControlFocusContext() const noexcept;
};

bool IsSlotUsingLiveHostInput(const LocalPlayerContext& ctx) noexcept;
bool IsSuppressingHostInput() noexcept;
LocalPlayerContext* CurrentSimContext() noexcept;
LocalPlayerContext* CurrentAllyContext() noexcept;
inline bool IsInAllyExecContext() noexcept { return CurrentAllyContext() != nullptr; }

bool IsInHudFocusScope() noexcept;
LocalPlayerContext* CurrentHudFocusContext() noexcept;
bool IsCurrentContextViewFocus() noexcept;
bool IsCurrentContextControlFocus() noexcept;

class SimContextScope {
public:
    explicit SimContextScope(LocalPlayerContext* ctx, std::uint32_t flags = kSimFlagNone,
                             float virtualCamYaw = 0.0f) noexcept;
    ~SimContextScope();
    SimContextScope(const SimContextScope&) = delete;
    SimContextScope& operator=(const SimContextScope&) = delete;

private:
    bool pushed_;
};

class HudFocusScope {
public:
    explicit HudFocusScope(LocalPlayerContext* ctx) noexcept : scope_(ctx, kSimFlagHudFocus) {}
    HudFocusScope(const HudFocusScope&) = delete;
    HudFocusScope& operator=(const HudFocusScope&) = delete;

private:
    SimContextScope scope_;
};

class HostSimContextScope {
public:
    HostSimContextScope() noexcept;
    ~HostSimContextScope();
    HostSimContextScope(const HostSimContextScope&) = delete;
    HostSimContextScope& operator=(const HostSimContextScope&) = delete;

private:
    SimContextScope scope_;
    LocalPlayerContext* masked_ctx_ = nullptr;
};

class VirtualCamSimScope {
public:
    VirtualCamSimScope(bool active, float yawRad) noexcept;

private:
    SimContextScope scope_;
};

class STimeSuppressScope {
public:
    STimeSuppressScope() noexcept;
    ~STimeSuppressScope();
    STimeSuppressScope(const STimeSuppressScope&) = delete;
    STimeSuppressScope& operator=(const STimeSuppressScope&) = delete;
};

void SetMoveSimContext(LocalPlayerContext* ctx) noexcept;
void ClearMoveSimContext() noexcept;
LocalPlayerContext* CurrentMoveSimContext() noexcept;
bool IsSuppressingSTimeKill() noexcept;
bool GetCurrentVirtualCamYaw(float& outYawRad) noexcept;
void SetShellDamageSourceContext(LocalPlayerContext* ctx) noexcept;
LocalPlayerContext* GetShellDamageSourceContext() noexcept;

extern LocalPlayerRegistry g_players;
extern FocusState g_focus;

} // namespace mhw_ally
