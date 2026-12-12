#include "mhw_ally/gameplay/ally_input.h"
#include "mhw_ally/gameplay/ally_input_internal.h"

#include "mhw_ally/core/ally_state.h"
#include "mhw_ally/core/player_banks.h"
#include "mhw_ally/core/player_context.h"
#include "mhw_ally/engine/functions.h"
#include "mhw_ally/engine/globals.h"
#include "mhw_ally/engine/memory.h"
#include "mhw_ally/engine/offsets.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace mhw_ally {
namespace {

// ---- Built-in Input Providers ----

class StandbyInputProvider final : public IAllyInputProvider {
public:
    const char* Name() const override { return "Standby"; }

    void Sample(const AllyInputContext& ctx, AllyFrameInput& out) override {
        out = AllyFrameInput{};
        out.auto_sheathe_enabled = ctx.ctx->policy.allow_auto_sheathe.load(std::memory_order_relaxed);
    }
};

class BasicMoveInputProvider final : public IAllyInputProvider {
public:
    const char* Name() const override { return "BasicMove"; }

    void Sample(const AllyInputContext& ctx, AllyFrameInput& out) override {
        out = AllyFrameInput{};
        out.auto_sheathe_enabled = ctx.ctx->policy.allow_auto_sheathe.load(std::memory_order_relaxed);
        if (ctx.is_dead || !ctx.ally) return;

        const std::int32_t pat = ctx.ctx->policy.basic_pattern.load(std::memory_order_relaxed);
        const bool sprint      = ctx.ctx->policy.basic_sprint.load(std::memory_order_relaxed);

        if (pat == kBasicFollowWalk && ctx.main_pl) {
            const float dx = CRefAt<float>(ctx.main_pl, kOffUPlayerPos + 0U)
                           - CRefAt<float>(ctx.ally,    kOffUPlayerPos + 0U);
            const float dz = CRefAt<float>(ctx.main_pl, kOffUPlayerPos + 8U)
                           - CRefAt<float>(ctx.ally,    kOffUPlayerPos + 8U);
            const float dist = std::sqrt(dx * dx + dz * dz);
            if (dist > 200.0f) {
                out.lx = dx / dist;
                out.ly = dz / dist;
                if (sprint || dist > 450.0f) {
                    out.vpad_bits |= (1ULL << 5);
                }
            }
        } else if (pat == kBasicOrbit) {
            ctx.ctx->input.orbit_angle += ctx.dt * 1.15f;
            if (ctx.ctx->input.orbit_angle > kInputTwoPi) ctx.ctx->input.orbit_angle -= kInputTwoPi;
            out.lx = std::cos(ctx.ctx->input.orbit_angle);
            out.ly = std::sin(ctx.ctx->input.orbit_angle);
            if (sprint) out.vpad_bits |= (1ULL << 5);
        } else if (pat == kBasicManualStick) {
            out.lx = std::clamp(ctx.ctx->policy.manual_lx.load(std::memory_order_relaxed), -1.0f, 1.0f);
            out.ly = std::clamp(ctx.ctx->policy.manual_ly.load(std::memory_order_relaxed), -1.0f, 1.0f);
            if (sprint) out.vpad_bits |= (1ULL << 5);
        }
    }
};

class MirrorInputProvider final : public IAllyInputProvider {
public:
    const char* Name() const override { return "Mirror"; }

    void Sample(const AllyInputContext& ctx, AllyFrameInput& out) override {
        out = AllyFrameInput{};
        out.is_mirror = true;

        void* sUserData = ReadGlobalPtr(g_base, kRvaGlobalSUserData);
        void* save = sUserData
            ? EngineFn<FnSUserDataGetSave_t>(g_base, kRvaFnSUserDataGetSave)(sUserData)
            : nullptr;
        out.auto_sheathe_enabled = (!save || CRefAt<std::uint8_t>(save, 0x1403F0U) != 1U);

        if (ctx.is_dead || !ctx.main_pl) {
            return;
        }

        out.use_host_aim = true;
        out.use_host_dt = !ctx.pulse_active;
        out.sync_pad_buttons_from_host = (ctx.main_ctrl != nullptr && !ctx.pulse_active);

        if (ctx.main_ctrl) {
            out.vpad_bits      = CRefAt<std::uint64_t>(ctx.main_ctrl, kOffPlMasterVPadBits);
            out.lx             = CRefAt<float>(ctx.main_ctrl, kOffPlMasterVPadLStickX);
            out.ly             = CRefAt<float>(ctx.main_ctrl, kOffPlMasterVPadLStickY);
            out.rx             = CRefAt<float>(ctx.main_ctrl, kOffPlMasterVPadRStickX);
            out.ry             = CRefAt<float>(ctx.main_ctrl, kOffPlMasterVPadRStickY);
            out.cam_rel        = CRefAt<std::uint8_t>(ctx.main_ctrl, kOffPlMasterCamRelative);
            out.menu_block_9f1 = CRefAt<std::uint8_t>(ctx.main_ctrl, 0x9F1U);
            out.allow_ctrl_9f2 = CRefAt<std::uint8_t>(ctx.main_ctrl, 0x9F2U);

            if (void* sGui = ReadGlobalPtr(g_base, kRvaGlobalSMhGui)) {
                if ((CRefAt<std::uint8_t>(sGui, 0x146D5U) != 0U ||
                     CRefAt<std::uint8_t>(sGui, 0x146EAU) != 0U) &&
                    CRefAt<std::uint8_t>(sGui, 0x146EBU) == 0U) {
                    out.menu_block_9f1 = 1U;
                }
            }

            if (void* sPad = ReadGlobalPtr(g_base, kRvaGlobalSMhPad)) {
                const std::uint32_t m0 = CRefAt<std::uint32_t>(sPad, kOffSMhPadMenuBlockA);
                const std::uint32_t m1 = CRefAt<std::uint32_t>(sPad, kOffSMhPadMenuBlockB);
                if (((m0 | m1) & 0x43U) == 0U) {
                    out.menu_block_4baa = 0U;
                    if ((ctx.ctrl && CRefAt<std::uint8_t>(ctx.ctrl, 0x4BAAU) != 0U) ||
                        (ctx.main_ctrl && CRefAt<std::uint8_t>(ctx.main_ctrl, 0x9F8U) != 0U)) {
                        out.menu_9f8 = 1U;
                    }
                } else {
                    out.menu_block_4baa = 1U;
                }
            } else if (ctx.ctrl) {
                out.menu_block_4baa = CRefAt<std::uint8_t>(ctx.ctrl, 0x4BAAU);
            }
        }
    }
};

struct XInputGamepad {
    WORD buttons;
    BYTE left_trigger;
    BYTE right_trigger;
    SHORT lx, ly, rx, ry;
};

struct XInputState {
    DWORD packet_number;
    XInputGamepad gamepad;
};

using XInputGetStateFn = DWORD(WINAPI*)(DWORD, XInputState*);
static_assert(sizeof(XInputState) == 16U);

XInputGetStateFn LoadXInputGetState() {
    for (const auto* dll : {L"xinput1_4.dll", L"xinput9_1_0.dll"}) {
        if (HMODULE module = LoadLibraryW(dll)) {
            if (auto proc = GetProcAddress(module, "XInputGetState")) {
                XInputGetStateFn fn;
                static_assert(sizeof(fn) == sizeof(proc));
                std::memcpy(&fn, &proc, sizeof(fn));
                return fn;
            }
            FreeLibrary(module);
        }
    }
    return nullptr;
}

void NormalizeStick(SHORT x, SHORT y, float deadzone, float& outX, float& outY) {
    const float fx = static_cast<float>(x);
    const float fy = static_cast<float>(y);
    const float length = std::sqrt(fx * fx + fy * fy);
    if (length <= deadzone) return;
    const float scale = (std::min(length, 32767.0f) - deadzone) / ((32767.0f - deadzone) * length);
    outX = fx * scale;
    outY = fy * scale;
}

class GamepadInputProvider final : public IAllyInputProvider {
public:
    const char* Name() const override { return "Gamepad"; }

    void Sample(const AllyInputContext& ctx, AllyFrameInput& out) override {
        out = AllyFrameInput{};
        std::uint8_t directionalType = 0U;
        if (ctx.ctx && ctx.ctx->inventory.IsProfileOverrideEnabled()) {
            MhwAllyControlProfile prof{};
            ctx.ctx->inventory.GetControlProfile(prof);
            directionalType = prof.directionalType;
        } else if (void* sUserData = ReadGlobalPtr(g_base, kRvaGlobalSUserData)) {
            if (const void* save = EngineFn<FnSUserDataGetSave_t>(g_base, kRvaFnSUserDataGetSave)(sUserData)) {
                directionalType = CRefAt<std::uint8_t>(save, 0x1403F1U);
            }
        }
        out.cam_rel = (directionalType == 0U) ? 1U : 0U;
        if (ctx.is_dead) return;

        static const auto getState = LoadXInputGetState();
        const auto padIndex = static_cast<DWORD>(
            std::clamp(ctx.ctx->input.gamepad_index.load(std::memory_order_relaxed), 0, 3));
        XInputState state{};
        if (!getState || getState(padIndex, &state) != ERROR_SUCCESS) return;

        const auto& pad = state.gamepad;
        constexpr std::uint32_t rawByButton[] = {
            0x0010U, 0x0040U, 0x0080U, 0x0020U, 0x0008U, 0x0001U, 0x0002U, 0x0004U,
            0x0100U, 0x0200U, 0U, 0U, 0x4000U, 0x2000U, 0x8000U, 0x1000U
        };
        std::uint32_t rawBits = 0U;
        for (std::size_t i = 0; i < 16U; ++i) {
            if ((pad.buttons & (1U << i)) != 0U) rawBits |= rawByButton[i];
        }
        if (pad.left_trigger > 30U) rawBits |= 0x0400U;
        if (pad.right_trigger > 30U) rawBits |= 0x0800U;
        const auto stickBits = [](SHORT x, SHORT y, std::uint32_t base) {
            constexpr SHORT threshold = 16384;
            std::uint32_t bits = 0U;
            if (y > threshold) bits |= base;
            if (x > threshold) bits |= base << 1U;
            if (y < -threshold) bits |= base << 2U;
            if (x < -threshold) bits |= base << 3U;
            return bits;
        };
        rawBits |= stickBits(pad.lx, pad.ly, 0x10000U) | stickBits(pad.rx, pad.ry, 0x100000U);
        if (const void* sPad = ReadGlobalPtr(g_base, kRvaGlobalSMhPad)) {
            for (std::size_t i = 0; i < 46U; ++i) {
                const auto bind = CRefAt<std::uint32_t>(sPad, 0xE90U + i * 4U);
                if ((bind & 0xFFFFU) != 0xFFFFU && (rawBits & bind) != 0U) out.vpad_bits |= 1ULL << i;
            }
        }
        NormalizeStick(pad.lx, pad.ly, 7849.0f, out.lx, out.ly);
        NormalizeStick(pad.rx, pad.ry, 8689.0f, out.rx, out.ry);
        out.auto_sheathe_enabled = ctx.ctx->policy.allow_auto_sheathe.load(std::memory_order_relaxed);
    }
};

class RecordedInputProvider final : public IAllyInputProvider {
public:
    const char* Name() const override { return "Replay"; }

    void Sample(const AllyInputContext& ctx, AllyFrameInput& out) override {
        SampleRecordedInput(ctx, out);
    }
};

StandbyInputProvider   g_standby_provider;
BasicMoveInputProvider g_basic_provider;
MirrorInputProvider    g_mirror_provider;
RecordedInputProvider  g_replay_provider;
GamepadInputProvider   g_gamepad_provider;

SRWLOCK                g_provider_lock = SRWLOCK_INIT;
IAllyInputProvider*    g_external_providers[kMaxLocalPlayers] = {};
std::atomic<bool>      g_has_external_providers[kMaxLocalPlayers] = {};

} // namespace

void SetExternalInputProviderForSlot(std::uint32_t slotId, IAllyInputProvider* provider) {
    if (slotId <= kHostSlotId || slotId >= kMaxLocalPlayers) return;
    ExclusiveLockGuard guard(g_provider_lock);
    g_external_providers[slotId] = provider;
    g_has_external_providers[slotId].store(provider != nullptr, std::memory_order_release);
}

void SetExternalInputProvider(IAllyInputProvider* provider) {
    SetExternalInputProviderForSlot(kPrimaryAllySlotId, provider);
}

bool HasExternalInputProviderForSlot(std::uint32_t slotId) {
    if (slotId <= kHostSlotId || slotId >= kMaxLocalPlayers) return false;
    return g_has_external_providers[slotId].load(std::memory_order_acquire);
}

bool HasExternalInputProvider() {
    return HasExternalInputProviderForSlot(kPrimaryAllySlotId);
}

bool IsEffectiveMirrorMode(const LocalPlayerContext& ctx) {
    return !IsSlotUsingLiveHostInput(ctx) &&
           !HasExternalInputProviderForSlot(ctx.identity.slot_id) &&
           ctx.policy.mode.load(std::memory_order_relaxed) == kModeMirror;
}

void SampleAllyInput(std::int32_t mode, const AllyInputContext& ctx, AllyFrameInput& out) {
    SharedLockGuard guard(g_provider_lock);
    const std::uint32_t slotId = ctx.ctx ? ctx.ctx->identity.slot_id : 0U;
    IAllyInputProvider* provider = (slotId > kHostSlotId && slotId < kMaxLocalPlayers)
        ? g_external_providers[slotId]
        : nullptr;
    auto kind = PlayerDriverKind::ExternalC11;
    if (!provider) {
        switch (mode) {
            case kModeMirror:
                provider = &g_mirror_provider;
                kind = PlayerDriverKind::Mirror;
                break;
            case kModeBasicMove:
                provider = &g_basic_provider;
                kind = PlayerDriverKind::BasicMove;
                break;
            case kModeReplay:
                provider = &g_replay_provider;
                kind = PlayerDriverKind::Replay;
                break;
            case kModeGamepad:
                provider = &g_gamepad_provider;
                kind = PlayerDriverKind::HumanGamepad;
                break;
            default:
                provider = &g_standby_provider;
                kind = PlayerDriverKind::Standby;
                break;
        }
    }
    ctx.ctx->input.driver_kind.store(static_cast<std::int32_t>(kind), std::memory_order_relaxed);
    provider->Sample(ctx, out);
}

void MhwAllyFrameInputToInternal(const MhwAllyFrameInput& src, AllyFrameInput& dst) {
    dst = AllyFrameInput{};
    dst.vpad_bits                = src.vpadBits;
    dst.lx                       = std::clamp(SanitizeFloat(src.lx, 0.0f), -1.0f, 1.0f);
    dst.ly                       = std::clamp(SanitizeFloat(src.ly, 0.0f), -1.0f, 1.0f);
    dst.rx                       = std::clamp(SanitizeFloat(src.rx, 0.0f), -1.0f, 1.0f);
    dst.ry                       = std::clamp(SanitizeFloat(src.ry, 0.0f), -1.0f, 1.0f);
    dst.cam_rel                  = src.camRel ? 1U : 0U;
    dst.menu_block_9f1           = src.menuBlock9f1 ? 1U : 0U;
    dst.allow_ctrl_9f2           = src.allowCtrl9f2 ? 1U : 0U;
    dst.menu_block_4baa          = src.menuBlock4baa ? 1U : 0U;
    dst.menu_9f8                 = src.menu9f8 ? 1U : 0U;
    dst.has_virtual_cam          = (src.hasVirtualCam != 0U);
    dst.virtual_cam_yaw          = WrapAnglePi(src.virtualCamYaw);
    dst.virtual_cam_pitch        = std::clamp(SanitizeFloat(src.virtualCamPitch, 0.0f), -kInputPi * 0.5f, kInputPi * 0.5f);
    dst.has_explicit_aim         = (src.hasExplicitAim != 0U);
    dst.use_engine_aim_raycast   = (src.useEngineAimRaycast != 0U);
    for (int i = 0; i < 3; ++i) {
        dst.aim_origin[i]  = SanitizeFloat(src.aimOrigin[i], 0.0f);
        dst.aim_dir[i]     = SanitizeFloat(src.aimDir[i], 0.0f);
        dst.reticle_pos[i] = SanitizeFloat(src.reticlePos[i], 0.0f);
    }
    dst.mash_trigger             = (src.mashTrigger != 0U);
    dst.auto_sheathe_enabled     = (src.autoSheatheEnabled != 0U);
    dst.req_item_id              = src.reqItemId;
    dst.req_item_from_shortcut   = (src.reqItemFromShortcut != 0U);
    dst.req_gesture_id           = src.reqGestureId;
    dst.req_gesture_subflag      = src.reqGestureSubflag;
    dst.req_ammo_item_id         = src.reqAmmoItemId;
    dst.req_special_ammo         = src.reqSpecialAmmo;
    dst.req_coating_cursor       = src.reqCoatingCursor;
    dst.req_coating_direct_equip = (src.reqCoatingDirectEquip != 0U);
    dst.req_craft_recipe_id      = src.reqCraftRecipeId;
    dst.req_craft_result_item_id = src.reqCraftResultItemId;
    dst.req_craft_count          = src.reqCraftCount;
    dst.interact_policy          = src.interactPolicy;
    dst.interact_target_kind     = src.interactTargetKind;
    dst.interact_allow_mask      = src.interactAllowMask;
}

} // namespace mhw_ally
