#pragma once

// ============================================================================
//  Decoupled Per-Frame Input Interface & Built-In Providers (Mirror / Basic / AI / TAS Ready)
// ============================================================================

#include "mhw_ally_api.h"

#include <cstdint>

namespace mhw_ally {

std::int32_t ReadScopeMouseWheel(void* mouse);

struct AllyFrameInput {
    std::uint64_t vpad_bits = 0ULL;
    float         lx = 0.0f;
    float         ly = 0.0f;
    float         rx = 0.0f;
    float         ry = 0.0f;
    std::uint8_t  cam_rel = 0U;
    std::uint8_t  menu_block_9f1 = 0U;
    std::uint8_t  allow_ctrl_9f2 = 1U;
    std::uint8_t  menu_block_4baa = 0U;
    std::uint8_t  menu_9f8 = 0U;

    bool          is_mirror = false;
    bool          has_raw_pad = false;
    std::uint32_t raw_pad_bits = 0U;
    float         l_trigger = 0.0f;
    float         r_trigger = 0.0f;
    bool          sync_pad_buttons_from_host = false;
    bool          use_host_dt = false;
    bool          use_host_aim = false;

    bool          has_explicit_aim = false;
    bool          use_engine_aim_raycast = true;
    float         aim_origin[3]  = {0.0f, 0.0f, 0.0f};
    float         aim_dir[3]     = {0.0f, 0.0f, 1.0f};
    float         reticle_pos[3] = {0.0f, 0.0f, 0.0f};

    bool          has_virtual_cam = false;
    float         virtual_cam_yaw = 0.0f;    // radians: 0 = +Z, +pi/2 = +X
    float         virtual_cam_pitch = 0.0f;  // radians

    bool          mash_trigger = false;
    bool          auto_sheathe_enabled = false;
    std::uint32_t req_item_id = 0U;          // 0 = none
    bool          req_item_from_shortcut = false;
    std::int32_t  req_gesture_id = -1;       // < 0 = none
    std::uint8_t  req_gesture_subflag = 0U;  // pose/gesture sub-variant flag (pl+0x13CCC)
    std::uint32_t req_ammo_item_id = 0U;     // 0 = keep current / auto-select
    std::int8_t   req_special_ammo = -1;     // -1 = unchanged, 0 = unload, 1 = load
    std::int32_t  req_coating_cursor = -2;   // -2 = unchanged, -1 = none, 0..5 = coating slot
    bool          req_coating_direct_equip = false;

    std::int32_t  req_craft_recipe_id = -1;      // < 0 = none; >= 0 = rItemMake recipe index
    std::uint32_t req_craft_result_item_id = 0U; // 0 = none; used when req_craft_recipe_id < 0
    std::int32_t  req_craft_count = 0;           // 0 = none, > 0 = exact crafts, < 0 = craft all

    std::uint8_t  interact_policy = MHW_ALLY_INTERACT_POLICY_DEFAULT;
    std::uint8_t  interact_target_kind = MHW_ALLY_INTERACT_KIND_NONE;
    std::uint32_t interact_allow_mask = MHW_ALLY_INTERACT_MASK_ALL;
};

struct LocalPlayerContext;

struct InputBank;
struct PlayerTransientBank;

class PlayerBankScope {
public:
    PlayerBankScope() = default;
    ~PlayerBankScope() { Leave(); }
    PlayerBankScope(const PlayerBankScope&) = delete;
    PlayerBankScope& operator=(const PlayerBankScope&) = delete;
    void Enter(LocalPlayerContext* owner, LocalPlayerContext* controlFocus, bool inputQuery = false) noexcept;
    void Leave() noexcept;

private:
    InputBank* previous_input_ = nullptr;
    PlayerTransientBank* previous_player_ = nullptr;
    bool entered_ = false;
};

class InputQueryScope {
public:
    InputQueryScope() noexcept;
    ~InputQueryScope();

private:
    PlayerBankScope banks_;
};

void TickPhysicalInput(void* pad, void(__fastcall* move)(void*));
void TickPhysicalKeyboard(void* keyboard, void(__fastcall* move)(void*));
void AdvanceVirtualInput(LocalPlayerContext& ctx, const AllyFrameInput& input, float dt);
std::uint32_t ReadInputBlockMask() noexcept;
void TickLocalPlayerTransients();

struct AllyInputContext {
    LocalPlayerContext* ctx = nullptr;
    void*  ally         = nullptr;
    void*  ctrl         = nullptr;
    void*  main_pl      = nullptr;
    void*  main_ctrl    = nullptr;
    float  dt           = 0.0f;
    bool   is_dead      = false;
    bool   pulse_active = false;
};

class IAllyInputProvider {
public:
    virtual ~IAllyInputProvider() = default;
    virtual const char* Name() const = 0;
    virtual void Sample(const AllyInputContext& ctx, AllyFrameInput& out) = 0;
};

void SetExternalInputProvider(IAllyInputProvider* provider);
void SetExternalInputProviderForSlot(std::uint32_t slotId, IAllyInputProvider* provider);
bool HasExternalInputProvider();
bool HasExternalInputProviderForSlot(std::uint32_t slotId);
bool IsEffectiveMirrorMode(const LocalPlayerContext& ctx);
void SampleAllyInput(std::int32_t mode, const AllyInputContext& ctx, AllyFrameInput& out);
void MhwAllyFrameInputToInternal(const MhwAllyFrameInput& src, AllyFrameInput& dst);

// P1.3 Input Recorder & FPS-Agnostic Replayer (.mha v1/v2 binary format)
bool StartInputRecording();
void StopInputRecording();
bool StartInputReplayForSlot(LocalPlayerContext& ctx, bool resetCursor = true);
void StopInputReplayForSlot(LocalPlayerContext& ctx);
bool ConsumeReplayStartResetRequest(LocalPlayerContext& ctx);
void SetReplayOptionsForSlot(LocalPlayerContext& ctx, float speed, bool loopEnabled, bool alignStartPos);
void GetInputRecorderStatusForSlot(const LocalPlayerContext& ctx, MhwAllyRecorderStatus& outStatus);
bool StartInputReplay(bool resetCursor = true);
void StopInputReplay();
bool SaveInputRecording(const char* pathUtf8);
bool LoadInputRecording(const char* pathUtf8);
void SetReplayOptions(float speed, bool loopEnabled, bool alignStartPos);
void GetInputRecorderStatus(MhwAllyRecorderStatus& outStatus);
bool ConsumeReplayStartResetRequest();

// Main-thread Host capture feed (called from game_hooks.cpp)
bool IsInputRecordingActive();
void RecordHostPreCamTick(void* mainPl, void* mainCtrl, float dt);
void CommitHostPostCamTick(float pitchDeg, float yawDeg);
void RecordHostItemRequest(std::uint32_t itemId, bool fromShortcut);
void RecordHostGestureRequest(std::uint32_t gestureId, std::uint8_t subFlag = 0U);
void RecordHostCraftRequest(std::uint32_t resultItemId, std::int32_t count);

} // namespace mhw_ally
