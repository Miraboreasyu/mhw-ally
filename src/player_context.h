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

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <mutex>
#include <memory>
#include <unordered_map>

namespace mhw_ally {

bool IsUnitByDti(const void* unit, std::uintptr_t targetDtiRva) noexcept;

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

struct InputBank {
    std::array<std::uint8_t, 0x14F8U - 0xBACU> pad{};
    std::array<std::uint8_t, 0x27D0U - 0x13E0U> keyboard{};
    std::array<std::uint8_t, 0x1550U - 0x108U> mouse{};
    std::array<std::uint8_t, 0x15070U - 0x146C8U> gui{};
    std::uint64_t frame = ~std::uint64_t{0};
    bool initialized = false;
    bool mash_phase = false;
    bool lost_physical_focus = false;
};

struct PlayerTransientBank {
    std::uint32_t controller_update_latch = 0;
    std::int32_t sequences[6] = {-1, -1, -1, -1, -1, -1};
    std::uint8_t latch = 0;
    std::uint8_t pending = 0;
    float timers[3] = {};
    float mount_stamina = 0.0f;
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
    kSimFlagHudFocus = 1U << 2
};

struct PlayerIdentityState {
    std::uint32_t slot_id = kHostSlotId;
    bool is_host = false;
    std::uint64_t synthetic_steam_id = 0ULL;
    std::int32_t member_idx = -1;
    std::uint64_t last_applied_revive_count = 0ULL;
    std::atomic<bool> awaiting_respawn{false};
    bool initial_reset_pending = false;
    bool clear_initial_spawn_override_on_reset = false;
    std::atomic<std::int32_t>  state{kStateIdle};
    std::atomic<std::uint64_t> generation{0};
    std::atomic<void*>    player{nullptr};
    std::atomic<void*>    ctrl{nullptr};
    std::atomic<void*>    cam{nullptr};
    std::atomic<void*>    dummy_parent{nullptr};
    std::atomic<void**>   orig_vft{nullptr};
    PendingDtorPair       pending_dtors[kMaxPendingDtors]{};
    std::int32_t               ticket_wait_frames = 0;
    std::int32_t               spawn_area_id = -1;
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
    float playback_speed = 1.0f;
    bool loop_enabled = false;
    bool align_start_pos = true;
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
    InputBank bank;
};

constexpr std::size_t kOffQuestStatRecord = 0x17088U;

struct QuestStatBank {
    std::mutex mutex;
    std::array<std::uint8_t, 0x17138U - kOffQuestStatRecord> record{};
};

struct PlayerInventoryState;

class WorkingSave {
public:
    class Access {
    public:
        explicit Access(const WorkingSave& save);
        ~Access();
        Access(const Access&) = delete;
        Access& operator=(const Access&) = delete;
        void* Get() const noexcept { return base_; }
    private:
        const WorkingSave& save_;
        void* base_;
    };

    WorkingSave() = default;
    WorkingSave(const WorkingSave&) = delete;
    WorkingSave& operator=(const WorkingSave&) = delete;

    bool EnsureInit();
    void* GetSynced(const void* hostSave, LocalPlayerContext& ctx);
    void RefreshPouchFrom(const void* hostSave);
    bool Owns(const void* save) const noexcept { return save && save == base_.load(std::memory_order_acquire); }
    void Reset();
    void Release();

private:
    void ResetLocked();
    mutable SRWLOCK lock_ = SRWLOCK_INIT;
    std::atomic<void*> base_{nullptr};
    bool constructed_ = false;
    std::atomic<bool> profile_overridden_{false};
    std::uint64_t synced_gen_ = 0;
};

struct PlayerInventoryState {
    WorkingSave working_save;
    AllyVirtualPouch pouch;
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

struct NativePickData {
    alignas(8) std::array<std::uint8_t, 0xF0U> data{};
};

struct LocalPickData {
    NativePickData pick;
    std::uint64_t generation = 0U;
    std::uint32_t flags = 0;
    std::uint32_t result = 0;
    std::uint32_t animation = 0;
};

struct PlayerInteractState {
    std::mutex loot_mutex;
    std::unordered_map<const void*, std::shared_ptr<LocalPickData>> loot;
    std::array<std::uint32_t, 4> loot_seed{};
    std::uint64_t loot_seed_generation = 0U;
    bool has_picked_slinger = false;
    bool prev_wedge_beetle = false;
    bool prev_wingdrake = false;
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
    std::atomic<bool>    use_virtual_pouch{true};
    std::atomic<bool>     allow_auto_sheathe{false};
    std::atomic<bool>     enable_scene_interact{true};
    std::atomic<bool>     enable_engine_aim_raycast{true};
    std::atomic<bool>     enable_farcaster_warp{true};
    std::atomic<std::uint32_t> interact_allow_mask{MHW_ALLY_INTERACT_MASK_ALL};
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
    std::atomic<std::uint64_t> combat_states_received{0};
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
    std::int32_t item_bar_cursor = 0;
    std::int32_t ammo_bar_cursor = 0;
    std::int32_t coating_bar_cursor = -1;
    std::uint32_t ballista_ammo_id = 0xCAU;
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

struct PlayerCapabilities {
    bool persistent_save_write = false;
    bool uses_isolated_save = false;
    bool network_authority = false;
    bool world_authority = false;
    bool world_service_interact = false;
    bool resident_in_native_singletons = false;
    bool runtime_ticket_spawned = false;
};

struct LocalPlayerContext {
    PlayerIdentityState identity;
    PlayerCapabilities caps;
    PlayerInputState input;
    PlayerTransientBank transient;
    QuestStatBank quest_stats;
    PlayerInventoryState inventory;
    PlayerCameraState camera;
    PlayerCamColClone cam_col;
    PlayerInteractState interact;
    PlayerPolicyState policy;
    PlayerHudSnapshot hud;
    PlayerObservationState obs;
    PlayerTelemetry telemetry;

    bool IsHost() const noexcept { return identity.is_host; }
    bool CanWritePersistentSave() const noexcept { return caps.persistent_save_write; }
    bool UsesIsolatedSave() const noexcept { return caps.uses_isolated_save; }
    bool HasNetworkAuthority() const noexcept { return caps.network_authority; }
    bool HasWorldAuthority() const noexcept { return caps.world_authority; }
    bool CanInteractWorldServices() const noexcept { return caps.world_service_interact; }
    bool ResidesInNativeSingletons() const noexcept { return caps.resident_in_native_singletons; }
    bool IsRuntimeTicketSpawned() const noexcept { return caps.runtime_ticket_spawned; }
    bool UsesNativeHardwareDriver() const noexcept {
        return input.driver_kind.load(std::memory_order_relaxed) == static_cast<std::int32_t>(PlayerDriverKind::HostNative);
    }
    bool IsActive() const noexcept { return identity.state.load(std::memory_order_acquire) == kStateActive; }
    bool IsNonIdle() const noexcept { return identity.state.load(std::memory_order_acquire) != kStateIdle; }
    void ResetTransientState();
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
    LocalPlayerContext* FindOwnerContext(const void* unit) noexcept;
    LocalPlayerContext* FindByOwnedUnit(const void* unit) noexcept;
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
    bool AllocateAllyWorkingSaves();
    void ReleaseAllWorkingSaves();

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
    void SetViewFocusSlot(std::uint32_t slot) noexcept;
    void SetControlFocusSlot(std::uint32_t slot) noexcept;
    void SetFocusSlot(std::uint32_t slot) noexcept {
        SetViewFocusSlot(slot);
        SetControlFocusSlot(slot);
    }
    bool IsViewingAlly() const noexcept;
    bool IsControllingAlly() const noexcept;
    bool ClearIfSlot(std::uint32_t slotId) noexcept;
    void ResetToHost() noexcept;
    LocalPlayerContext* GetViewFocusContext() const noexcept;
    LocalPlayerContext* GetControlFocusContext() const noexcept;
};

bool IsSlotUsingLiveHostInput(const LocalPlayerContext& ctx) noexcept;
LocalPlayerContext* CurrentSimContext() noexcept;
LocalPlayerContext* CurrentSimSlot() noexcept;
void* ResolveLocalPlMaster(LocalPlayerContext& owner, const void* player) noexcept;
inline LocalPlayerContext* CurrentProjectedContext() noexcept {
    auto* ctx = CurrentSimContext();
    return ctx && !ctx->ResidesInNativeSingletons() ? ctx : nullptr;
}
inline LocalPlayerContext* CurrentIsolatedSaveContext() noexcept {
    auto* ctx = CurrentSimContext();
    return ctx && ctx->UsesIsolatedSave() ? ctx : nullptr;
}
inline bool CurrentContextHasWorldAuthority() noexcept {
    const auto* ctx = CurrentSimContext();
    return !ctx || ctx->HasWorldAuthority();
}
inline bool CurrentContextCanWritePersistentSave() noexcept {
    const auto* ctx = CurrentSimContext();
    return !ctx || ctx->CanWritePersistentSave();
}
LocalPlayerContext* CurrentRecipientContext() noexcept;
LocalPlayerContext* CurrentSourceContext() noexcept;
LocalPlayerContext* CurrentViewFocusContext() noexcept;
LocalPlayerContext* CurrentControlFocusContext() noexcept;

bool IsInHudFocusScope() noexcept;
LocalPlayerContext* CurrentHudFocusContext() noexcept;
bool IsCurrentContextViewFocus() noexcept;
bool IsCurrentContextControlFocus() noexcept;

class PlayerContextRef {
public:
    PlayerContextRef() noexcept = default;
    explicit PlayerContextRef(LocalPlayerContext* ctx) noexcept;
    LocalPlayerContext* Get() const noexcept;
    LocalPlayerContext* Slot() const noexcept { return ctx_; }

private:
    LocalPlayerContext* ctx_ = nullptr;
    std::uint64_t generation_ = 0;
};

class SimContextScope {
public:
    explicit SimContextScope(LocalPlayerContext* ctx, std::uint32_t flags = kSimFlagNone,
                             float virtualCamYaw = 0.0f, bool enabled = true) noexcept;
    ~SimContextScope();
    SimContextScope(const SimContextScope&) = delete;
    SimContextScope& operator=(const SimContextScope&) = delete;

private:
    friend LocalPlayerContext* CurrentSimContext() noexcept;
    friend LocalPlayerContext* CurrentSimSlot() noexcept;
    friend LocalPlayerContext* CurrentHudFocusContext() noexcept;
    friend bool IsInHudFocusScope() noexcept;
    friend bool GetCurrentVirtualCamYaw(float& outYawRad) noexcept;

    SimContextScope* previous_;
    PlayerContextRef executor_;
    std::uint32_t flags_;
    float virtual_cam_yaw_;
    bool enabled_;
    PlayerBankScope banks_;
};

class SourceContextScope {
public:
    explicit SourceContextScope(LocalPlayerContext* source, bool enabled = true) noexcept;
    ~SourceContextScope();
    SourceContextScope(const SourceContextScope&) = delete;
    SourceContextScope& operator=(const SourceContextScope&) = delete;

private:
    PlayerContextRef previous_;
    bool enabled_;
};

class MessageContextScope {
public:
    explicit MessageContextScope(LocalPlayerContext* recipient, LocalPlayerContext* source = nullptr) noexcept;
    ~MessageContextScope();
    MessageContextScope(const MessageContextScope&) = delete;
    MessageContextScope& operator=(const MessageContextScope&) = delete;

private:
    PlayerContextRef previous_recipient_;
    SourceContextScope source_scope_;
};

class HudFocusScope {
public:
    explicit HudFocusScope(LocalPlayerContext* ctx) noexcept : scope_(ctx, kSimFlagHudFocus, 0.0f, ctx != nullptr) {}
    HudFocusScope(const HudFocusScope&) = delete;
    HudFocusScope& operator=(const HudFocusScope&) = delete;

private:
    SimContextScope scope_;
};

class HostSimContextScope {
public:
    HostSimContextScope() noexcept;
    HostSimContextScope(const HostSimContextScope&) = delete;
    HostSimContextScope& operator=(const HostSimContextScope&) = delete;

private:
    SimContextScope scope_;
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
LocalPlayerContext* GetShellDamageSourceContext() noexcept;

class ShellDamageSourceScope {
public:
    explicit ShellDamageSourceScope(LocalPlayerContext* ctx) noexcept;
    ~ShellDamageSourceScope();
    ShellDamageSourceScope(const ShellDamageSourceScope&) = delete;
    ShellDamageSourceScope& operator=(const ShellDamageSourceScope&) = delete;

private:
    PlayerContextRef previous_;
    SourceContextScope source_scope_;
};

extern LocalPlayerRegistry g_players;
extern FocusState g_focus;

} // namespace mhw_ally
