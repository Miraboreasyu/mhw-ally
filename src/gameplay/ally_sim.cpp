#include "mhw_ally/gameplay/ally_sim.h"
#include "mhw_ally/gameplay/ally_sim_internal.h"

#include "mhw_ally/gameplay/ally_input.h"
#include "mhw_ally/gameplay/ally_lifecycle.h"
#include "mhw_ally/gameplay/ally_interact.h"
#include "mhw_ally/core/ally_state.h"
#include "mhw_ally/core/log.h"
#include "mhw_ally/engine/functions.h"
#include "mhw_ally/engine/globals.h"
#include "mhw_ally/engine/hooks/interact_world_rvas.h"
#include "mhw_ally/engine/memory.h"
#include "mhw_ally/engine/offsets.h"
#include "mhw_ally/hooks/game_hooks.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <utility>

namespace mhw_ally {
namespace {

std::atomic<FnRequestItem_t>     g_orig_request_item{nullptr};
std::atomic<FnRequestGesture_t>  g_orig_request_gesture{nullptr};

void InvokeOrigRequestItem(void* ctrl, std::uint32_t itemId) {
    if (!ctrl || itemId == 0U) return;
    FnRequestItem_t fn = g_orig_request_item.load(std::memory_order_acquire);
    if (!fn) {
        fn = EngineFn<FnRequestItem_t>(g_base, kRvaHookRequestItem);
    }
    fn(ctrl, itemId);
}

void InvokeOrigRequestGesture(void* pl, std::uint32_t gestureId, std::uint8_t subFlag) {
    if (!pl) return;
    FnRequestGesture_t fn = g_orig_request_gesture.load(std::memory_order_acquire);
    if (!fn) {
        fn = EngineFn<FnRequestGesture_t>(g_base, kRvaHookRequestGesture);
    }
    fn(pl, gestureId, subFlag);
}

void ResetAllyMashGacha(LocalPlayerContext& ctx, void* ctrl) {
    ctx.input.bank.mash_phase = false;
    RefAt<std::uint8_t>(ctrl, 0x4B10U) = 0U;
    RefAt<std::uint8_t>(ctrl, 0x4B11U) = 0U;
    RefAt<float>(ctrl, 0x4B18U) = 0.0f;
    RefAt<std::uint8_t>(ctrl, 0x4B38U) = 0U;
    RefAt<std::uint8_t>(ctrl, 0x4B39U) = 0U;
    EngineFn<FnVoidPtr_t>(g_base, kRvaFnPlMasterInitMashGacha)(
        reinterpret_cast<std::uint8_t*>(ctrl) + 0x4B30U);
}

void SynthesizeAllyAimFromInput(LocalPlayerContext& ctx, void* ally, const AllyFrameInput& in,
                                const MhwAllyControlProfile* ctrlProf) {
    if (!ally) return;
    const float px = CRefAt<float>(ally, kOffUPlayerPos + 0U);
    const float py = CRefAt<float>(ally, kOffUPlayerPos + 4U);
    const float pz = CRefAt<float>(ally, kOffUPlayerPos + 8U);

    float dx = 0.0f, dy = 0.0f, dz = 1.0f;
    float ox = px, oy = py + 140.0f, oz = pz;
    float rx = 0.0f, ry = 0.0f, rz = 0.0f;
    bool hasExplicitReticle = false;

    if (in.has_explicit_aim) {
        const float len2 = in.aim_dir[0] * in.aim_dir[0]
                         + in.aim_dir[1] * in.aim_dir[1]
                         + in.aim_dir[2] * in.aim_dir[2];
        if (len2 > 1e-6f) {
            const float inv = 1.0f / std::sqrt(len2);
            dx = in.aim_dir[0] * inv;
            dy = in.aim_dir[1] * inv;
            dz = in.aim_dir[2] * inv;
        }
        if (in.aim_origin[0] != 0.0f || in.aim_origin[1] != 0.0f || in.aim_origin[2] != 0.0f) {
            ox = in.aim_origin[0];
            oy = in.aim_origin[1];
            oz = in.aim_origin[2];
        }
        if (in.reticle_pos[0] != 0.0f || in.reticle_pos[1] != 0.0f || in.reticle_pos[2] != 0.0f) {
            rx = in.reticle_pos[0];
            ry = in.reticle_pos[1];
            rz = in.reticle_pos[2];
            hasExplicitReticle = true;
        }
    } else if (in.has_virtual_cam) {
        const float cp = std::cos(in.virtual_cam_pitch);
        dx = cp * std::sin(in.virtual_cam_yaw);
        dy = std::sin(in.virtual_cam_pitch);
        dz = cp * std::cos(in.virtual_cam_yaw);
        const float len2 = dx * dx + dy * dy + dz * dz;
        if (len2 > 1e-6f) {
            const float inv = 1.0f / std::sqrt(len2);
            dx *= inv;
            dy *= inv;
            dz *= inv;
        }
    } else {
        const float fx = CRefAt<float>(ally, kOffUPlayerForward + 0U);
        const float fy = CRefAt<float>(ally, kOffUPlayerForward + 4U);
        const float fz = CRefAt<float>(ally, kOffUPlayerForward + 8U);
        const float len2 = fx * fx + fy * fy + fz * fz;
        if (len2 > 1e-6f) {
            const float inv = 1.0f / std::sqrt(len2);
            dx = fx * inv;
            dy = fy * inv;
            dz = fz * inv;
        }
    }

    // Update aim mode (+0x128F0), ray origin (+0x13620), and aim unit vectors (+0x7DB0/7DC0/7DD0).
    RefAt<std::int32_t>(ally, kOffUPlayerAimMode) =
        EngineFn<FnUPlayerGetWpType_t>(g_base, kRvaFnUPlayerGetAimMode)(ally);

    RefAt<float>(ally, kOffUPlayerReticlePos + 0U)  = ox;
    RefAt<float>(ally, kOffUPlayerReticlePos + 4U)  = oy;
    RefAt<float>(ally, kOffUPlayerReticlePos + 8U)  = oz;
    RefAt<float>(ally, kOffUPlayerReticlePos + 12U) = 0.0f;

    RefAt<float>(ally, kOffUPlayerAimVec3D + 0U)  = dx;
    RefAt<float>(ally, kOffUPlayerAimVec3D + 4U)  = dy;
    RefAt<float>(ally, kOffUPlayerAimVec3D + 8U)  = dz;
    RefAt<float>(ally, kOffUPlayerAimVec3D + 12U) = 0.0f;

    float xzx = dx, xzz = dz;
    const float xz2 = dx * dx + dz * dz;
    if (xz2 > 1e-6f) {
        const float invXz = 1.0f / std::sqrt(xz2);
        xzx = dx * invXz;
        xzz = dz * invXz;
    } else {
        xzx = 0.0f;
        xzz = 1.0f;
    }
    RefAt<float>(ally, kOffUPlayerAimVec3D + 16U) = xzx;
    RefAt<float>(ally, kOffUPlayerAimVec3D + 20U) = 0.0f;
    RefAt<float>(ally, kOffUPlayerAimVec3D + 24U) = xzz;
    RefAt<float>(ally, kOffUPlayerAimVec3D + 28U) = 0.0f;

    RefAt<float>(ally, kOffUPlayerAimVec3D + 32U) = dx;
    RefAt<float>(ally, kOffUPlayerAimVec3D + 36U) = dy;
    RefAt<float>(ally, kOffUPlayerAimVec3D + 40U) = dz;
    RefAt<float>(ally, kOffUPlayerAimVec3D + 44U) = 0.0f;

    // Clear stale aimed target cUnitPtrs (+0x7DF0 and +0x13600) via engine refcount helper.
    auto* targetSlot     = reinterpret_cast<void**>(reinterpret_cast<std::uint8_t*>(ally) + kOffUPlayerAimTargetUnit);
    auto* clawTargetSlot = reinterpret_cast<void**>(reinterpret_cast<std::uint8_t*>(ally) + kOffUPlayerClawTargetUnit);
    void* csMgr = EngineFn<FnCUnitRefGetMgr_t>(g_base, kRvaFnCUnitRefGetMgr)();
    if (csMgr) {
        if (*targetSlot != nullptr) {
            EngineFn<FnCUnitRefAssign_t>(g_base, kRvaFnCUnitRefAssign)(csMgr, nullptr, targetSlot);
        }
        if (*clawTargetSlot != nullptr) {
            EngineFn<FnCUnitRefAssign_t>(g_base, kRvaFnCUnitRefAssign)(csMgr, nullptr, clawTargetSlot);
        }
    }
    RefAt<std::int32_t>(ally, kOffUPlayerAimTargetIdx)   = -1;
    RefAt<std::uint8_t>(ally, kOffUPlayerClawTargetValid) = 0U;
    RefAt<std::uint8_t>(ally, kOffUPlayerAimRefinedFlag)  = 0U;

    const bool isAiming = (((CRefAt<std::uint32_t>(ally, kOffUPlayerSpecialFlags1) >> 3) & 1U) != 0U);

    // P0.2 + Bug 2: Run embedded camera-free engine aim raycaster (uPlayer + 0x12700 -> 0x141320960)
    // AND UnitGroup 0x22 cpObjCollision hurtbox refinement (even when Aim Assist is OFF!).
    bool raycastSucceeded = false;
    if (!hasExplicitReticle &&
        in.use_engine_aim_raycast &&
        ctx.policy.enable_engine_aim_raycast.load(std::memory_order_relaxed)) {
        void* aimRay = reinterpret_cast<std::uint8_t*>(ally) + kOffUPlayerAimRay;
        float maxRange = 4000.0f;
        if (void* pPlParam = ReadGlobalPtr(g_base, kRvaGlobalPlParam)) {
            const std::int32_t cat = EngineFn<FnGetCurrentActionSet_t>(g_base, kRvaFnUPlayerGetActionCat)(ally, 0U);
            const float r = CRefAt<float>(pPlParam, (cat == 0x20) ? 0x314U : 0x310U);
            if (r > 10.0f && std::isfinite(r)) {
                maxRange = r;
            }
        }

        const bool aimRayReady = (CRefAt<std::uint32_t>(aimRay, 0x08U) == 0U);
        void* aimRayHitUnit = nullptr;
        float terrainDist = maxRange;

        if (aimRayReady) {
            std::uint8_t aimAssistOff = 0U;
            if (ctrlProf) {
                aimAssistOff = (ctrlProf->slingerAimAssist == 1U) ? 1U : 0U;
            } else {
                void* sUserData = ReadGlobalPtr(g_base, kRvaGlobalSUserData);
                void* save = sUserData
                    ? EngineFn<FnSUserDataGetSave_t>(g_base, kRvaFnSUserDataGetSave)(sUserData)
                    : nullptr;
                if (save && CRefAt<std::uint8_t>(save, 0x1403EEU) == 1U) {
                    aimAssistOff = 1U;
                }
            }

            std::uint8_t checkTargets = 0U;
            if (aimAssistOff == 0U) {
                checkTargets = isAiming ? 1U : 0U;
                const std::int32_t wpType = EngineFn<FnUPlayerGetWpType_t>(g_base, kRvaFnUPlayerGetWeaponType)(ally);
                if (CRefAt<std::uint8_t>(ally, kOffUPlayerWpDrawn) != 0U &&
                    wpType != 1 && wpType >= 10 && wpType <= 13) {
                    if (EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUPlayerIsRangedSlingerAim)(ally) == 0U) {
                        checkTargets = 0U;
                    }
                }
                if (((CRefAt<std::uint32_t>(ally, 0x12620U) >> 25) & 1U) != 0U) {
                    checkTargets = 0U;
                }
            }

            ConfigureAllyAimRayRanges(ally, aimRay, checkTargets);

            RefAt<std::uint8_t>(aimRay, 0x195U) = 1U; // checkTerrain
            RefAt<float>(aimRay, 0x170U) = ox;
            RefAt<float>(aimRay, 0x174U) = oy;
            RefAt<float>(aimRay, 0x178U) = oz;
            RefAt<float>(aimRay, 0x17CU) = 0.0f;
            RefAt<float>(aimRay, 0x180U) = dx;
            RefAt<float>(aimRay, 0x184U) = dy;
            RefAt<float>(aimRay, 0x188U) = dz;
            RefAt<float>(aimRay, 0x18CU) = 0.0f;
            RefAt<std::uint8_t>(aimRay, 0x194U) = checkTargets;
            RefAt<float>(aimRay, 0x190U) = maxRange;

            // ASM-verified ABI: void __fastcall(void* aimRay, float dt) (XMM1).
            EngineFn<FnAimRayUpdate_t>(g_base, kRvaFnAimRayUpdate)(aimRay, CRefAt<float>(ally, kOffUnitDeltaSec));

            const float hx = CRefAt<float>(aimRay, 0x150U);
            const float hy = CRefAt<float>(aimRay, 0x154U);
            const float hz = CRefAt<float>(aimRay, 0x158U);
            if (std::isfinite(hx) && std::isfinite(hy) && std::isfinite(hz) &&
                (hx != 0.0f || hy != 0.0f || hz != 0.0f)) {
                rx = hx;
                ry = hy;
                rz = hz;
                raycastSucceeded = true;
                const float ddx = hx - ox;
                const float ddy = hy - oy;
                const float ddz = hz - oz;
                terrainDist = std::clamp(std::sqrt(ddx * ddx + ddy * ddy + ddz * ddz), 5.0f, maxRange);
            }

            aimRayHitUnit = CRefAt<void*>(aimRay, 0x130U);
            if (aimRayHitUnit && csMgr) {
                EngineFn<FnCUnitRefAssign_t>(g_base, kRvaFnCUnitRefAssign)(csMgr, aimRayHitUnit, targetSlot);
            }
            RefAt<std::int32_t>(ally, kOffUPlayerAimTargetIdx) = CRefAt<std::int32_t>(aimRay, 0x148U);
            ctx.telemetry.aim_raycasts.fetch_add(1, std::memory_order_relaxed);
        }

        // Exact UnitGroup 0x22 cpObjCollision hurtbox raycast (mirrors 0x14203D000 refinement;
        // runs even when Aim Assist is OFF so bow/bowgun/clutch claw/slinger hit monsters & st504 targets).
        const float hurtboxMaxT = (raycastSucceeded && aimRayHitUnit == nullptr)
            ? std::min(maxRange, terrainDist)
            : maxRange;
        float hitT = hurtboxMaxT;
        void* hitUnit = nullptr;
        bool hitIsMonster = false;
        if (RaycastUnitGroup22Hurtboxes(
                ally, ox, oy, oz, dx, dy, dz, hurtboxMaxT, hitT, hitUnit, hitIsMonster)) {
            rx = ox + dx * hitT;
            ry = oy + dy * hitT;
            rz = oz + dz * hitT;
            raycastSucceeded = true;

            if (csMgr) {
                EngineFn<FnCUnitRefAssign_t>(g_base, kRvaFnCUnitRefAssign)(csMgr, hitUnit, clawTargetSlot);
                if (*targetSlot == nullptr) {
                    EngineFn<FnCUnitRefAssign_t>(g_base, kRvaFnCUnitRefAssign)(csMgr, hitUnit, targetSlot);
                }
            }
            RefAt<std::uint8_t>(ally, kOffUPlayerClawTargetValid) = 1U;
            RefAt<std::uint8_t>(ally, kOffUPlayerAimRefinedFlag)  = 1U;

            if (aimRayReady) {
                const float hitPos3[3] = {rx, ry, rz};
                EngineFn<FnAimRaySetTargetHint_t>(g_base, kRvaFnAimRaySetTargetHint)(
                    aimRay, hitPos3, hitIsMonster ? 1U : 0U);
            }
        }
    }

    if (!hasExplicitReticle && !raycastSucceeded) {
        rx = ox + dx * 1500.0f;
        ry = oy + dy * 1500.0f;
        rz = oz + dz * 1500.0f;
    }

    // Write live aim points (0x7D30/0x7D40). NEVER clobber action-driven slot selectors 0x82D0/0x82D8.
    RefAt<float>(ally, kOffUPlayerAimHitPos0 + 0U)  = rx;
    RefAt<float>(ally, kOffUPlayerAimHitPos0 + 4U)  = ry;
    RefAt<float>(ally, kOffUPlayerAimHitPos0 + 8U)  = rz;
    RefAt<float>(ally, kOffUPlayerAimHitPos0 + 12U) = 0.0f;

    RefAt<float>(ally, kOffUPlayerAimHitPos1 + 0U)  = rx;
    RefAt<float>(ally, kOffUPlayerAimHitPos1 + 4U)  = ry;
    RefAt<float>(ally, kOffUPlayerAimHitPos1 + 8U)  = rz;
    RefAt<float>(ally, kOffUPlayerAimHitPos1 + 12U) = 1.0f;

    // Keep latched aim slots (0x7D70..0x7DA0) synced whenever slots are unlocked OR Ally is
    // actively aiming (specialFlags1 bit 3) so uHumanClaw::shoot (0x140ADB120 -> 0x141F62510)
    // never reads stale coordinates when selectors 0x82D0/0x82D8 are non-zero.
    const bool slotsUnlocked =
        (CRefAt<std::int32_t>(ally, kOffUPlayerAimSlotSel0) == 0 &&
         CRefAt<std::int32_t>(ally, kOffUPlayerAimSlotSel1) == 0);
    if (slotsUnlocked || isAiming) {
        constexpr std::size_t kLatchedOffs[4] = {0x7D70U, 0x7D80U, 0x7D90U, 0x7DA0U};
        for (std::size_t off : kLatchedOffs) {
            RefAt<float>(ally, off + 0U)  = rx;
            RefAt<float>(ally, off + 4U)  = ry;
            RefAt<float>(ally, off + 8U)  = rz;
            RefAt<float>(ally, off + 12U) = 0.0f;
        }
    }

    RefAt<std::uint8_t>(ally, kOffUPlayerAimLerpFlag) = 0U;
    RefAt<std::uint8_t>(ally, 0x7D60U) = 0U;
}

void ResetAllyReplayTransientState(LocalPlayerContext& ctx, void* ctrl, void* ally, void* cmdCtrl) {
    if (!ctrl || !ally || !cmdCtrl || !IsUnitLive(ally)) {
        return;
    }

    ResetAllyInteractQuotas(ctx);

    // Clear lingering gesture, auto-sheathe item/gesture queue, and toggle latches.
    RefAt<std::int32_t>(ally, kOffUPlayerGestureId)      = -1;
    RefAt<std::uint8_t>(ally, kOffUPlayerGestureSubFlag) = 0U;
    RefAt<std::uint32_t>(ally, 0x12620U) &= ~0x2000U;
    RefAt<std::uint32_t>(ally, 0x12634U) &= ~0x2000U;
    RefAt<std::uint32_t>(ally, 0x12624U) &= ~0x01000000U;
    RefAt<std::uint32_t>(ally, 0x12638U) &= ~0x01000000U;

    RefAt<std::uint32_t>(ctrl, 0x1380U)                     = 0U;
    RefAt<std::uint32_t>(ctrl, 0x1384U)                     = 0U;
    RefAt<std::int32_t>(ctrl, kOffPlMasterItemQueueState)   = 0;
    RefAt<std::uint8_t>(ctrl, 0x138CU)                      = 0U;
    RefAt<std::uint8_t>(ctrl, 0x138DU)                      = 0U;
    RefAt<std::int32_t>(ctrl, kOffPlMasterQueuedGestureId)  = -1;
    RefAt<std::uint8_t>(ctrl, 0x4BA8U)                      = 0U;
    RefAt<std::uint8_t>(ctrl, 0x4BA9U)                      = 0U;
    RefAt<std::uint8_t>(ctrl, 0x4BAAU)                      = 0U;

    // Reset cPadButton[46] transient press/hold timers (preserve +0x00..+0x07 vtable!).
    auto* padBase = reinterpret_cast<std::uint8_t*>(cmdCtrl) + kOffCmdCtrlPadButtons;
    for (std::size_t i = 0U; i < 46U; ++i) {
        std::memset(padBase + i * 0x28U + 0x08U, 0, 0x20U);
    }

    // Clear the 6 input/buffered mCmds bitsets (20 bytes each; preserve +0x778+i*0x20 vfts & allowed masks).
    constexpr std::size_t kInputCmdSlotBases[6] = {0x780U, 0x7C0U, 0x7E0U, 0x800U, 0x820U, 0x840U};
    for (std::size_t baseOff : kInputCmdSlotBases) {
        std::memset(reinterpret_cast<std::uint8_t*>(cmdCtrl) + baseOff, 0, 20U);
    }

    ResetAllyMashGacha(ctx, ctrl);

    // Reset active weapon charge timers so loop restarts don't inherit mid-charge state.
    if (void* wp = CRefAt<void*>(ally, kOffUPlayerCurWeapon); wp && IsUnitLive(wp)) {
        const std::int32_t wpType = EngineFn<FnUPlayerGetWpType_t>(g_base, kRvaFnUPlayerGetWeaponType)(ally);
        if (wpType == 0) { // Great Sword
            RefAt<float>(wp, 0x2350U)        = 0.0f;
            RefAt<std::int32_t>(wp, 0x2358U) = 0;
            RefAt<std::int32_t>(wp, 0x2360U) = -1;
            RefAt<std::int32_t>(wp, 0x2364U) = -1;
        } else if (wpType == 4) { // Hammer
            RefAt<float>(wp, 0x2358U)        = 0.0f;
            RefAt<std::int32_t>(wp, 0x235CU) = 0;
            RefAt<std::int32_t>(wp, 0x236CU) = 0;
        } else if (wpType == 11) { // Bow
            RefAt<float>(wp, 0x23B0U)                    = 0.0f;
            RefAt<std::int32_t>(wp, kOffUWpBowChargeLevel) = 0;
        }
    }

    if (HasLiveAllyCamera(ctx)) {
        void* camActCtrl = reinterpret_cast<std::uint8_t*>(ctrl) + kOffPlMasterCamCtrl + kOffPlCamCtrlActCtrl;
        const ActionInfoPod camDefaultAct{0, 0};
        EngineFn<FnActionCtrlDoAction_t>(g_base, kRvaFnActionCtrlDoAction)(camActCtrl, &camDefaultAct);
        std::memset(
            reinterpret_cast<std::uint8_t*>(ctrl) + kOffPlMasterCamCtrl + kOffPlCamCtrlMouseStart,
            0, 0x28U);
        if (void* allyCam = ctx.identity.cam.load(std::memory_order_acquire); allyCam && IsUnitLive(allyCam)) {
            RefAt<float>(allyCam, 0xA78U) = 0.0f;
            RefAt<float>(allyCam, 0xA7CU) = 0.0f;
            RefAt<float>(allyCam, 0xA90U) = 0.0f;
            RefAt<float>(allyCam, 0xA94U) = 0.0f;
        }
    }
}

class ScopedVirtualCommandInput {
public:
    ScopedVirtualCommandInput()
        : gui_(ReadGlobalPtr(g_base, kRvaGlobalSMhGui)),
          pad_(ReadGlobalPtr(g_base, kRvaGlobalSMhPad)) {
        if (gui_) {
            guiRStickBlock_ = std::exchange(RefAt<std::uint8_t>(gui_, kOffSMhGuiRStickBlock), std::uint8_t{0});
        }
        if (pad_) {
            auto& rawChord = RefAt<std::uint32_t>(pad_, kOffSMhPadRawChord);
            padRawChord_ = rawChord;
            rawChord &= ~0xC00U;
        }
    }

    ~ScopedVirtualCommandInput() {
        if (pad_) {
            RefAt<std::uint32_t>(pad_, kOffSMhPadRawChord) = padRawChord_;
        }
        if (gui_) {
            RefAt<std::uint8_t>(gui_, kOffSMhGuiRStickBlock) = guiRStickBlock_;
        }
    }

    ScopedVirtualCommandInput(const ScopedVirtualCommandInput&) = delete;
    ScopedVirtualCommandInput& operator=(const ScopedVirtualCommandInput&) = delete;

private:
    void* const gui_;
    void* const pad_;
    std::uint8_t guiRStickBlock_ = 0U;
    std::uint32_t padRawChord_ = 0U;
};

void PublishAllyTelemetry(LocalPlayerContext& ctx, void* ctrl, void* ally, void* mainPl, void* mainCtrl,
                          void* cmdCtrl, std::uint64_t vpadBits, float lx, float ly,
                          std::uint8_t camRel, int32_t mode) {
    const std::uint64_t tickNum = ctx.telemetry.ally_ticks.fetch_add(1, std::memory_order_relaxed) + 1;
    const int32_t aSet = CRefAt<int32_t>(ally, kOffUPlayerActionSet);
    const int32_t aId  = CRefAt<int32_t>(ally, kOffUPlayerActionId);
    ctx.telemetry.last_action_set.store(aSet, std::memory_order_relaxed);
    ctx.telemetry.last_action_id.store(aId, std::memory_order_relaxed);

    const bool hasInput = (vpadBits != 0) || (std::fabs(lx) > 0.1f) || (std::fabs(ly) > 0.1f);
    if (hasInput && !ctx.telemetry.logged_input_diag.exchange(true, std::memory_order_acq_rel)) {
        const int32_t hSet = mainPl ? CRefAt<int32_t>(mainPl, kOffUPlayerActionSet) : -99;
        const int32_t hId  = mainPl ? CRefAt<int32_t>(mainPl, kOffUPlayerActionId) : -99;
        void* mainCmd  = mainCtrl ? (reinterpret_cast<std::uint8_t*>(mainCtrl) + kOffPlMasterCmdCtrl) : nullptr;
        const std::uint32_t aCmd0 = CRefAt<std::uint32_t>(cmdCtrl, 0x780U);
        const std::uint32_t aCmd3 = CRefAt<std::uint32_t>(cmdCtrl, 0x78CU);
        const std::uint32_t aCmd4 = CRefAt<std::uint32_t>(cmdCtrl, 0x790U);
        const std::uint8_t  aStk  = CRefAt<std::uint8_t>(cmdCtrl, 0x958U);
        const std::uint32_t hCmd0 = mainCmd ? CRefAt<std::uint32_t>(mainCmd, 0x780U) : 0U;
        const std::uint32_t hCmd3 = mainCmd ? CRefAt<std::uint32_t>(mainCmd, 0x78CU) : 0U;
        const std::uint32_t hCmd4 = mainCmd ? CRefAt<std::uint32_t>(mainCmd, 0x790U) : 0U;
        const std::uint8_t  hStk  = mainCmd ? CRefAt<std::uint8_t>(mainCmd, 0x958U) : 0U;
        void* blk7658 = CRefAt<void*>(ally, 0x7658U);
        const unsigned bA4 = blk7658 ? CRefAt<std::uint8_t>(blk7658, 0xA4U) : 9U;
        const unsigned bA5 = blk7658 ? CRefAt<std::uint8_t>(blk7658, 0xA5U) : 9U;
        const unsigned bA6 = blk7658 ? CRefAt<std::uint8_t>(blk7658, 0xA6U) : 9U;
        void* status7d20 = CRefAt<void*>(ally, 0x7D20U);
        const unsigned b661 = status7d20 ? CRefAt<std::uint8_t>(status7d20, 0x661U) : 9U;
        const unsigned bE44C = CRefAt<std::uint8_t>(ally, 0xE44CU);
        void* trArr1 = CRefAt<void*>(ctrl, 0xA00U + 0xD0U); // (1 + 0xC) * 0x10 = 0xD0
        const std::uint32_t trArr1Cnt = CRefAt<std::uint32_t>(ctrl, 0xA00U + 0xD8U);
        void* tr10 = (trArr1 && trArr1Cnt > 10U) ? reinterpret_cast<void**>(trArr1)[10] : nullptr;
        void* tr10Pl  = tr10 ? CRefAt<void*>(tr10, 0x10U) : nullptr;
        void* tr10Cmd = tr10 ? CRefAt<void*>(tr10, 0x20U) : nullptr;
        Logf("[DIAG-IN] tick=%llu tid=%lu mode=%d vpad=0x%llX L=(%.2f,%.2f) camRel=%u | ally=(set=%d,id=%d,stk=%u,c0=0x%X,c3=0x%X,c4=0x%X) host=(set=%d,id=%d,stk=%u,c0=0x%X,c3=0x%X,c4=0x%X)",
             static_cast<unsigned long long>(tickNum), static_cast<unsigned long>(GetCurrentThreadId()), mode,
             static_cast<unsigned long long>(vpadBits), lx, ly, static_cast<unsigned>(camRel),
             aSet, aId, static_cast<unsigned>(aStk), aCmd0, aCmd3, aCmd4,
             hSet, hId, static_cast<unsigned>(hStk), hCmd0, hCmd3, hCmd4);
        Logf("[DIAG-IN2] postTicks=%llu transTicks=%llu blk=(%u,%u,%u) st661=%u e44c=%u tr10=(%p pl=%p cmd=%p expectCmd=%p) dir=(%.2f,%.2f)",
             static_cast<unsigned long long>(ctx.telemetry.post_ticks.load(std::memory_order_relaxed)),
             static_cast<unsigned long long>(ctx.telemetry.trans_ticks.load(std::memory_order_relaxed)),
             bA4, bA5, bA6, b661, bE44C, tr10, tr10Pl, tr10Cmd, cmdCtrl,
             CRefAt<float>(ally, 0x1510U), CRefAt<float>(ally, 0x1518U));
    }

    ctx.telemetry.last_hitstop_state.store(CRefAt<int32_t>(ally, kOffUPlayerHitstopState), std::memory_order_relaxed);
    ctx.telemetry.last_pos_x.store(CRefAt<float>(ally, kOffUPlayerPos + 0), std::memory_order_relaxed);
    ctx.telemetry.last_pos_y.store(CRefAt<float>(ally, kOffUPlayerPos + 4), std::memory_order_relaxed);
    ctx.telemetry.last_pos_z.store(CRefAt<float>(ally, kOffUPlayerPos + 8), std::memory_order_relaxed);
    ctx.telemetry.last_vpad_bits.store(vpadBits, std::memory_order_relaxed);
    ctx.telemetry.last_vpad_lx.store(lx, std::memory_order_relaxed);
    ctx.telemetry.last_vpad_ly.store(ly, std::memory_order_relaxed);
    if (void* hpMgr = CRefAt<void*>(ally, kOffUPlayerHealthMgr)) {
        ctx.telemetry.last_max_hp.store(CRefAt<float>(hpMgr, 0x60U), std::memory_order_relaxed);
        ctx.telemetry.last_hp.store(CRefAt<float>(hpMgr, 0x64U), std::memory_order_relaxed);
    }
    ctx.telemetry.last_flags_8938.store(CRefAt<std::uint32_t>(ally, kOffUPlayerSpecialFlags0), std::memory_order_relaxed);
    ctx.telemetry.last_flags_893c.store(CRefAt<std::uint32_t>(ally, kOffUPlayerSpecialFlags1), std::memory_order_relaxed);
    {
        const auto* slHolder = reinterpret_cast<const std::uint8_t*>(ally) + kOffUPlayerSlingerHolder;
        const std::uint32_t slId = CRefAt<std::uint32_t>(slHolder, 0x3F8U);
        const std::uint32_t slCnt = (slId < 0x1EU)
            ? CRefAt<std::uint32_t>(slHolder, 0x10U + static_cast<std::size_t>(slId) * 0x18U)
            : 0U;
        ctx.telemetry.last_slinger_id.store(slId, std::memory_order_relaxed);
        ctx.telemetry.last_slinger_cnt.store(slCnt, std::memory_order_relaxed);
    }
}

thread_local void* g_pre_move_pad_controller = nullptr;

class PreMovePadScope {
public:
    explicit PreMovePadScope(void* ctrl) noexcept : previous_(std::exchange(g_pre_move_pad_controller, ctrl)) {}
    ~PreMovePadScope() { g_pre_move_pad_controller = previous_; }

private:
    void* previous_;
};

AllyFrameInput BuildAllyFrameInput(LocalPlayerContext& ctx, void* ctrl, void* ally,
                                   void* mainPl, void* mainCtrl,
                                   std::int32_t mode, float dt, float timelineDt,
                                   bool isDead, bool pulseActive, bool liveHostInput) {
    void* cmdCtrl = reinterpret_cast<std::uint8_t*>(ctrl) + kOffPlMasterCmdCtrl;
    AllyInputContext inputCtx{};
    inputCtx.ctx          = &ctx;
    inputCtx.ally         = ally;
    inputCtx.ctrl         = ctrl;
    inputCtx.main_pl      = mainPl;
    inputCtx.main_ctrl    = mainCtrl;
    inputCtx.dt           = timelineDt;
    inputCtx.is_dead      = isDead;
    inputCtx.pulse_active = pulseActive;

    // P1.4: Refresh Ally self-observation right before invoking an external C11 AI/TAS callback.
    if (!liveHostInput && HasExternalInputProviderForSlot(ctx.identity.slot_id)) {
        MhwAllySelfObs freshSelf{};
        if (SafeCaptureSelfObsImpl(ctx, ally, ctrl, &freshSelf)) {
            ctx.obs.PublishSelfObservation(
                freshSelf, ctx.obs.frame_seq, ctx.obs.sim_time_sec, dt, GetCurrentAreaId(g_base), mode);
        }
    }

    if (!liveHostInput && ConsumeReplayStartResetRequest(ctx)) {
        ResetAllyReplayTransientState(ctx, ctrl, ally, cmdCtrl);
    }

    AllyFrameInput in{};
    if (liveHostInput) {
        in.auto_sheathe_enabled = ctx.policy.allow_auto_sheathe.load(std::memory_order_relaxed);
        ctx.input.driver_kind.store(static_cast<std::int32_t>(PlayerDriverKind::LiveHostInput),
                                    std::memory_order_relaxed);
    } else {
        SampleAllyInput(mode, inputCtx, in);
    }

    if (pulseActive) {
        in.vpad_bits |= (1ULL << static_cast<std::uint32_t>(ctx.input.active_pulse_bit));
        --ctx.input.active_pulse_rem;
        if (ctx.input.active_pulse_rem == 0) {
            ctx.input.active_pulse_bit = -1;
        }
    }

    if (!liveHostInput) AdvanceVirtualInput(ctx, in, timelineDt);
    const std::uint32_t padMask = ReadInputBlockMask();
    if ((padMask & 0x3U) != 0U) in.vpad_bits = 0ULL;
    if ((padMask & 0x5U) != 0U) { in.lx = 0.0f; in.ly = 0.0f; }
    if ((padMask & 0x9U) != 0U) { in.rx = 0.0f; in.ry = 0.0f; }

    ctx.input.last_frame_input = in;
    ctx.camera.has_virtual_cam = in.has_virtual_cam;
    ctx.camera.virtual_cam_yaw = in.virtual_cam_yaw;
    ctx.camera.virtual_cam_pitch = in.virtual_cam_pitch;
    ctx.camera.has_explicit_aim = in.has_explicit_aim;
    std::memcpy(ctx.camera.aim_origin, in.aim_origin, sizeof(in.aim_origin));
    std::memcpy(ctx.camera.aim_dir, in.aim_dir, sizeof(in.aim_dir));
    std::memcpy(ctx.camera.reticle_pos, in.reticle_pos, sizeof(in.reticle_pos));
    return in;
}

} // namespace

void SyncAllyHurtbox(void* ally, bool enable) {
    if (!ally || !IsUnitLive(ally)) return;
    void* objColl = CRefAt<void*>(ally, kOffUPlayerObjColl);
    if (!objColl) return;
    auto createNode = EngineFn<FnCollCreateNodeFromIdx_t>(g_base, kRvaFnCollCreateNodeFromIdx);
    if (!enable) {
        createNode(objColl, 5U, 0x19U, 0U, 0U);
        createNode(objColl, 5U, 0x1AU, 0U, 0U);
        createNode(objColl, 5U, 0x1BU, 0U, 0U);
        return;
    }
    const bool crouch = (EngineFn<FnUHumanIsCrouchHurtbox_t>(g_base, kRvaFnUHumanIsCrouchHurtbox)(ally, 0) != 0);
    if (crouch) {
        createNode(objColl, 5U, 0x19U, 0U, 0U);
        createNode(objColl, 5U, 0x1AU, 1U, 0U);
        createNode(objColl, 5U, 0x1BU, 0U, 0U);
    } else if (((CRefAt<std::uint32_t>(ally, kOffUPlayerSpecialFlags7) >> 30) & 1U) != 0) {
        createNode(objColl, 5U, 0x19U, 0U, 0U);
        createNode(objColl, 5U, 0x1AU, 0U, 0U);
        createNode(objColl, 5U, 0x1BU, 1U, 0U);
    } else {
        createNode(objColl, 5U, 0x19U, 1U, 0U);
        createNode(objColl, 5U, 0x1AU, 0U, 0U);
        createNode(objColl, 5U, 0x1BU, 0U, 0U);
    }
}

void SyncAllySlingerFromHost(LocalPlayerContext& ctx, void* ally, void* mainPl) {
    if (!ally || !mainPl || !IsUnitLive(ally) || !IsUnitLive(mainPl)) return;
    if (CRefAt<char>(ally, kOffUPlayerIsHubMode) != 0) return;
    if (!CRefAt<void*>(ally, kOffUPlayerSlingerEquip)) return;

    const auto* mainHolder = reinterpret_cast<const std::uint8_t*>(mainPl) + kOffUPlayerSlingerHolder;
    auto*       allyHolder = reinterpret_cast<std::uint8_t*>(ally) + kOffUPlayerSlingerHolder;

    const std::uint32_t mainId  = CRefAt<std::uint32_t>(mainHolder, 0x3F8U);
    const std::uint32_t allyId  = CRefAt<std::uint32_t>(allyHolder, 0x3F8U);
    const std::uint32_t mainCnt = (mainId < 0x1EU)
        ? CRefAt<std::uint32_t>(mainHolder, 0x10U + static_cast<std::size_t>(mainId) * 0x18U)
        : 0U;
    const std::uint32_t allyCnt = (allyId < 0x1EU)
        ? CRefAt<std::uint32_t>(allyHolder, 0x10U + static_cast<std::size_t>(allyId) * 0x18U)
        : 0U;

    const bool hostTypeChanged = (ctx.policy.prev_host_slinger_id == 0xFFFFFFFFU)
                              || (mainId != ctx.policy.prev_host_slinger_id);
    ctx.policy.prev_host_slinger_id  = mainId;
    ctx.policy.prev_host_slinger_cnt = mainCnt;

    if (ctx.policy.enable_scene_interact.load(std::memory_order_relaxed)) {
        // Never overwrite while Ally is mid gather/pickup animation (cButtonMessage slot 1 active).
        if (CRefAt<std::int32_t>(ally, kOffUPlayerBtnMsg + kOffCBtnMsgSlot1State) == 2) {
            return;
        }
        if (ctx.interact.has_picked_slinger) {
            if (allyId >= 0x1EU || allyCnt == 0U || hostTypeChanged) {
                ctx.interact.has_picked_slinger = false;
            } else {
                return; // Keep ally's independently picked pod until ally depletes it or host switches pod type.
            }
        }
    } else {
        ctx.interact.has_picked_slinger = false;
    }

    // Mirror backup/stashed slinger slot (+0x474 id, +0x478 count, +0x47C equipType) so stashing field
    // pods behind pouch pods (e.g. Flash Pod) restores identically on Ally (PlMaster::slingerPouchSync 0x1411A8980).
    RefAt<std::uint32_t>(allyHolder, 0x474U) = CRefAt<std::uint32_t>(mainHolder, 0x474U);
    RefAt<std::uint32_t>(allyHolder, 0x478U) = CRefAt<std::uint32_t>(mainHolder, 0x478U);
    RefAt<std::uint32_t>(allyHolder, 0x47CU) = CRefAt<std::uint32_t>(mainHolder, 0x47CU);

    if (mainId < 0x1EU && mainCnt > 0U) {
        const bool typeOrEmptyChanged = (allyId != mainId) || (allyCnt == 0U);
        if (typeOrEmptyChanged || allyCnt != mainCnt) {
            EngineFn<FnSlingerSetAmmo_t>(g_base, kRvaFnSlingerSetAmmo)(allyHolder, mainId, mainCnt, 0U);
            if (typeOrEmptyChanged) {
                // Match vanilla PlSlave::sync (0x1411B3AA0) / act_pickup (0x141747BA0) / restoreBackup (0x1411A8980):
                // load 3D pod model/VFX & arm constraint (0x141F57EC0) and set arm visual flag pl+0xE16E=1 (0x141F6F490).
                struct SlingerMdlArg {
                    std::uint32_t ammoId;
                    std::uint8_t  flag;
                    std::uint8_t  pad[3];
                };
                const SlingerMdlArg arg{mainId, 1U, {0U, 0U, 0U}};
                EngineFn<FnUPlayerLoadSlingerMdl_t>(g_base, kRvaFnUPlayerLoadSlingerMdl)(ally, &arg);
                EngineFn<FnVoidPtr_t>(g_base, kRvaFnUPlayerShowSlingerArm)(ally);
                Logf("[SLNG] Synced slinger from host: id=%u x%u (prev id=%u x%u, backup=%u x%u).",
                     static_cast<unsigned>(mainId), static_cast<unsigned>(mainCnt),
                     static_cast<unsigned>(allyId), static_cast<unsigned>(allyCnt),
                     static_cast<unsigned>(CRefAt<std::uint32_t>(allyHolder, 0x474U)),
                     static_cast<unsigned>(CRefAt<std::uint32_t>(allyHolder, 0x478U)));
            }
        }
    } else if (allyId < 0x1EU) {
        EngineFn<FnSlingerClearAmmo_t>(g_base, kRvaFnSlingerClearAmmo)(allyHolder);
        EngineFn<FnVoidPtr_t>(g_base, kRvaFnUPlayerHideSlingerArm)(ally);
        Logf("[SLNG] Cleared ally slinger to match host (prev id=%u x%u).",
             static_cast<unsigned>(allyId), static_cast<unsigned>(allyCnt));
    }

    const std::uint32_t newId  = CRefAt<std::uint32_t>(allyHolder, 0x3F8U);
    const std::uint32_t newCnt = (newId < 0x1EU)
        ? CRefAt<std::uint32_t>(allyHolder, 0x10U + static_cast<std::size_t>(newId) * 0x18U)
        : 0U;
    ctx.telemetry.last_slinger_id.store(newId, std::memory_order_relaxed);
    ctx.telemetry.last_slinger_cnt.store(newCnt, std::memory_order_relaxed);
}

void SyncAllyAimFromHost(LocalPlayerContext& ctx, void* ally, const void* mainPl, bool useConfiguredOffset) {
    if (!ally || !mainPl) return;
    const float dx = useConfiguredOffset
        ? ctx.policy.mirror_offset_x.load(std::memory_order_relaxed)
        : (CRefAt<float>(ally, kOffUPlayerPos + 0) - CRefAt<float>(mainPl, kOffUPlayerPos + 0));
    const float dy = useConfiguredOffset
        ? 0.0f
        : (CRefAt<float>(ally, kOffUPlayerPos + 4) - CRefAt<float>(mainPl, kOffUPlayerPos + 4));
    const float dz = useConfiguredOffset
        ? ctx.policy.mirror_offset_z.load(std::memory_order_relaxed)
        : (CRefAt<float>(ally, kOffUPlayerPos + 8) - CRefAt<float>(mainPl, kOffUPlayerPos + 8));

    constexpr std::size_t kTargetPointOffs[7] = {
        0x7D30U, 0x7D40U, 0x7D70U, 0x7D80U, 0x7D90U, 0x7DA0U, kOffUPlayerReticlePos
    };
    for (std::size_t off : kTargetPointOffs) {
        RefAt<float>(ally, off + 0U)  = CRefAt<float>(mainPl, off + 0U) + dx;
        RefAt<float>(ally, off + 4U)  = CRefAt<float>(mainPl, off + 4U) + dy;
        RefAt<float>(ally, off + 8U)  = CRefAt<float>(mainPl, off + 8U) + dz;
        RefAt<float>(ally, off + 12U) = CRefAt<float>(mainPl, off + 12U);
    }

    std::memcpy(reinterpret_cast<std::uint8_t*>(ally) + kOffUPlayerAimVec3D,
                reinterpret_cast<const std::uint8_t*>(mainPl) + kOffUPlayerAimVec3D, 48U);
    RefAt<std::int32_t>(ally, 0x82D0U) = CRefAt<std::int32_t>(mainPl, 0x82D0U);
    RefAt<std::int32_t>(ally, 0x82D8U) = CRefAt<std::int32_t>(mainPl, 0x82D8U);
    RefAt<std::uint8_t>(ally, kOffUPlayerAimLerpFlag) = 0U;
    RefAt<std::uint8_t>(ally, 0x7D60U) = 0U;
}

void SyncAllyRangedWeaponState(LocalPlayerContext& ctx, void* ally, void* mainPl, bool mirrorMode,
                               std::uint32_t reqAmmoItemId,
                               std::int32_t reqCoatingCursor,
                               bool isInitialSpawn,
                               std::int8_t reqSpecialAmmo,
                               bool reqCoatingDirectEquip) {
    if (!ally || !IsUnitLive(ally)) return;
    void* allyWp = CRefAt<void*>(ally, kOffUPlayerCurWeapon);
    if (!allyWp || !IsUnitLive(allyWp)) return;

    SimContextScope pouchScope(&ctx);

    auto getWpType = EngineFn<FnUPlayerGetWpType_t>(g_base, kRvaFnUPlayerGetWeaponType);
    const std::int32_t allyWpType = getWpType(ally);
    if (allyWpType < 11 || allyWpType > 13) return;

    void* mainWp = (mirrorMode && mainPl && IsUnitLive(mainPl))
        ? CRefAt<void*>(mainPl, kOffUPlayerCurWeapon)
        : nullptr;
    if (mainWp && (!IsUnitLive(mainWp) || getWpType(mainPl) != allyWpType)) {
        mainWp = nullptr;
    }

    if (allyWpType == 11) { // Bow (uWp11)
        if (mainWp) {
            const std::int32_t  hostActive   = CRefAt<std::int32_t>(mainWp, kOffUWpBowActiveCoatingIdx);
            const std::uint32_t hostSelItem  = CRefAt<std::uint32_t>(mainWp, kOffUWpBowSelectedCoatingItem);
            RefAt<std::int32_t>(allyWp, kOffUWpBowActiveCoatingIdx) = hostActive;
            RefAt<std::uint32_t>(allyWp, kOffUWpBowSelectedCoatingItem) = hostSelItem;
        } else if (reqCoatingCursor == -1) {
            RefAt<std::uint32_t>(allyWp, kOffUWpBowSelectedCoatingItem) = 0U;
            RefAt<std::int32_t>(allyWp, kOffUWpBowActiveCoatingIdx)     = -1;
        } else if (reqCoatingCursor >= 0 && reqCoatingCursor <= 5) {
            const bool allowed = (EngineFn<FnWeaponU8U32_t>(g_base, kRvaFnBowIsCoatingAllowed)(
                allyWp, static_cast<std::uint32_t>(reqCoatingCursor)) != 0U);
            if (allowed) {
                const std::uint32_t itemId = EngineFn<FnBowCoatingIdxToItemId_t>(
                    g_base, kRvaFnBowCoatingIdxToItemId)(reqCoatingCursor);
                const bool haveItem = (itemId != 0U) &&
                    (EngineFn<FnItemIsInfinite_t>(g_base, kRvaFnItemIsInfinite)(itemId) != 0U ||
                     EngineFn<FnItemGetPouchCount_t>(g_base, kRvaFnItemGetPouchCount)(itemId, 0U) > 0);
                if (haveItem) {
                    // +0x23CC is the selected cursor item ID consumed by vanilla Y/Triangle apply (0x140F123D0).
                    RefAt<std::uint32_t>(allyWp, kOffUWpBowSelectedCoatingItem) = itemId;
                    if (reqCoatingDirectEquip) {
                        RefAt<std::int32_t>(allyWp, kOffUWpBowActiveCoatingIdx) = reqCoatingCursor;
                    }
                }
            }
        }
        return;
    }

    // Heavy Bowgun (12) / Light Bowgun (13)
    if (mainWp) {
        RefAt<std::uint32_t>(allyWp, kOffUWpGunSelAmmoItemId) = CRefAt<std::uint32_t>(mainWp, kOffUWpGunSelAmmoItemId);
    } else {
        // P0.3: Handle explicit HBG special ammo (Wyvernheart/Wyvernsnipe) load/unload via host-safe 0x14214EC40.
        // 0x14214EC40 is HBG-only (LBG inherits uWpGun +0x2354=1 and must NOT switch to HBG slot 0x25).
        if (allyWpType == 12 && (reqSpecialAmmo == 1 || reqSpecialAmmo == 0)) {
            const std::uint8_t curSpec = CRefAt<std::uint8_t>(allyWp, kOffUWpGunSpecialLoaded);
            if (reqSpecialAmmo == 1 && curSpec == 0U) {
                if (EngineFn<FnUPlayerU8_t>(g_base, kRvaFnBowgunHasSpecialAmmo)(allyWp) != 0U) {
                    EngineFn<FnBowgunSetSpecialAmmo_t>(g_base, kRvaFnBowgunSetSpecialAmmo)(allyWp, 1U);
                }
            } else if (reqSpecialAmmo == 0 && curSpec != 0U) {
                EngineFn<FnBowgunSetSpecialAmmo_t>(g_base, kRvaFnBowgunSetSpecialAmmo)(allyWp, 0U);
            }
        }

        const auto* ammoTable = reinterpret_cast<const std::uint32_t*>(g_base + kRvaDataBowgunAmmoTable);
        auto isSupported = EngineFn<FnWeaponU8U32_t>(g_base, kRvaFnBowgunIsAmmoSupported);
        auto findSupportedSlot = [&](std::uint32_t itemId) -> std::uint32_t {
            if (itemId == 0U) return 0xFFU;
            for (std::uint32_t i = 0U; i < 0x29U; ++i) {
                if (ammoTable[i] != itemId) continue;
                const std::int32_t cap = CRefAt<std::int32_t>(
                    allyWp, kOffUWpGunAmmoArray + static_cast<std::size_t>(i) * kStrideUWpGunAmmo + 0x10U);
                if (cap > 0 && isSupported(allyWp, i) != 0U) {
                    return i;
                }
            }
            return 0xFFU;
        };

        std::uint32_t targetId  = CRefAt<std::uint32_t>(allyWp, kOffUWpGunSelAmmoItemId);
        std::uint32_t targetIdx = 0xFFU;

        if (reqAmmoItemId != 0U) {
            const std::uint32_t slot = findSupportedSlot(reqAmmoItemId);
            if (slot < 0x29U) {
                targetId  = reqAmmoItemId;
                targetIdx = slot;
            }
        }
        if (targetIdx >= 0x29U && targetId != 0U) {
            targetIdx = findSupportedSlot(targetId);
        }
        if (targetIdx >= 0x29U) {
            auto getPouch = EngineFn<FnItemGetPouchCount_t>(g_base, kRvaFnItemGetPouchCount);
            targetId  = ammoTable[0]; // Normal 1 fallback (always infinite)
            targetIdx = 0U;
            for (std::uint32_t i = 1U; i < 0x29U; ++i) {
                const std::uint32_t candidateId = ammoTable[i];
                if (candidateId == 0U) continue;
                const std::int32_t cap = CRefAt<std::int32_t>(
                    allyWp, kOffUWpGunAmmoArray + static_cast<std::size_t>(i) * kStrideUWpGunAmmo + 0x10U);
                if (cap > 0 && isSupported(allyWp, i) != 0U && getPouch(candidateId, 0U) > 0) {
                    targetId  = candidateId;
                    targetIdx = i;
                    break;
                }
            }
        }

        // Write BOTH +0x27DC (selected itemId) AND +0x27C8 (mCurrentAmmoIdx) immediately PreMove
        // when not in special ammo mode, eliminating 1-frame stale index lag on same-frame switch+fire.
        // Never overwrite +0x27D0 (mShotAmmoIdx) or +0x27D4 (mReloadAmmoIdx) while mid-action.
        RefAt<std::uint32_t>(allyWp, kOffUWpGunSelAmmoItemId) = targetId;
        if (CRefAt<std::uint8_t>(allyWp, kOffUWpGunSpecialLoaded) == 0U && targetIdx < 0x29U) {
            RefAt<std::uint32_t>(allyWp, kOffUWpGunCurAmmoIdx) = targetIdx;
        }
    }

    // Per-frame uWpGun::updateMagazine (0x14214E1E0) now runs once per frame inside Detour_UWpBowgunMove
    // (avoid double-ticking HBG Wyvernheart/Wyvernsnipe recharge). Only invoke it here on initial spawn.
    if (isInitialSpawn) {
        const std::uint32_t saved893c = CRefAt<std::uint32_t>(ally, kOffUPlayerSpecialFlags1);
        RefAt<std::uint32_t>(ally, kOffUPlayerSpecialFlags1) = saved893c | 4U;
        EngineFn<FnVoidPtr_t>(g_base, kRvaFnBowgunUpdateMagazine)(allyWp);
        RefAt<std::uint32_t>(ally, kOffUPlayerSpecialFlags1) = saved893c;
    }

    if (mainWp) {
        for (std::size_t i = 0; i < 0x29U; ++i) {
            const std::size_t off = kOffUWpGunAmmoArray + i * kStrideUWpGunAmmo;
            RefAt<std::int32_t>(allyWp, off + 0x08U) = CRefAt<std::int32_t>(mainWp, off + 0x08U);
            RefAt<std::int32_t>(allyWp, off + 0x0CU) = CRefAt<std::int32_t>(mainWp, off + 0x0CU);
            RefAt<std::int32_t>(allyWp, off + 0x10U) = CRefAt<std::int32_t>(mainWp, off + 0x10U);
        }
        RefAt<std::uint32_t>(allyWp, kOffUWpGunCurAmmoIdx)  = CRefAt<std::uint32_t>(mainWp, kOffUWpGunCurAmmoIdx);
        RefAt<std::uint32_t>(allyWp, kOffUWpGunShotAmmoIdx) = CRefAt<std::uint32_t>(mainWp, kOffUWpGunShotAmmoIdx);
        RefAt<std::uint8_t>(allyWp,  kOffUWpGunSpecialLoaded) = CRefAt<std::uint8_t>(mainWp, kOffUWpGunSpecialLoaded);
        if (allyWpType == 12) { // HBG: Wyvernheart gauge + Wyvernsnipe count & recharge timer
            RefAt<float>(allyWp,        kOffUWpGunSpecialGauge) = CRefAt<float>(mainWp,        kOffUWpGunSpecialGauge);
            RefAt<std::int32_t>(allyWp, kOffUWpGunSpecialStock) = CRefAt<std::int32_t>(mainWp, kOffUWpGunSpecialStock);
            RefAt<float>(allyWp,        0x2360U)                = CRefAt<float>(mainWp,        0x2360U);
        } else if (allyWpType == 13) { // LBG: Wyvernblast charges (0..3) & recharge timer
            RefAt<std::int32_t>(allyWp, kOffUWpLbgWyvernblastStock) = CRefAt<std::int32_t>(mainWp, kOffUWpLbgWyvernblastStock);
            RefAt<float>(allyWp,        kOffUWpLbgWyvernblastTimer) = CRefAt<float>(mainWp,        kOffUWpLbgWyvernblastTimer);
        }
    }
}

void SyncAllyTransformFromHost(LocalPlayerContext& ctx, void* ally, const void* mainPl) {
    if (!ally || !mainPl) return;
    if (ctx.policy.mirror_copy_pos.load(std::memory_order_relaxed)) {
        const float ox = ctx.policy.mirror_offset_x.load(std::memory_order_relaxed);
        const float oz = ctx.policy.mirror_offset_z.load(std::memory_order_relaxed);

        RefAt<float>(ally, kOffUPlayerPos + 0)     = CRefAt<float>(mainPl, kOffUPlayerPos + 0) + ox;
        RefAt<float>(ally, kOffUPlayerPos + 4)     = CRefAt<float>(mainPl, kOffUPlayerPos + 4);
        RefAt<float>(ally, kOffUPlayerPos + 8)     = CRefAt<float>(mainPl, kOffUPlayerPos + 8) + oz;
        RefAt<float>(ally, kOffUPlayerCollPos + 0) = CRefAt<float>(mainPl, kOffUPlayerCollPos + 0) + ox;
        RefAt<float>(ally, kOffUPlayerCollPos + 4) = CRefAt<float>(mainPl, kOffUPlayerCollPos + 4);
        RefAt<float>(ally, kOffUPlayerCollPos + 8) = CRefAt<float>(mainPl, kOffUPlayerCollPos + 8) + oz;
        RefAt<float>(ally, kOffUPlayerPrevPos + 0) = CRefAt<float>(mainPl, kOffUPlayerPrevPos + 0) + ox;
        RefAt<float>(ally, kOffUPlayerPrevPos + 4) = CRefAt<float>(mainPl, kOffUPlayerPrevPos + 4);
        RefAt<float>(ally, kOffUPlayerPrevPos + 8) = CRefAt<float>(mainPl, kOffUPlayerPrevPos + 8) + oz;
    }
    if (ctx.policy.mirror_copy_rot.load(std::memory_order_relaxed)) {
        std::memcpy(reinterpret_cast<std::uint8_t*>(ally) + kOffUPlayerQuat,
                    reinterpret_cast<const std::uint8_t*>(mainPl) + kOffUPlayerQuat, 16U);
        std::memcpy(reinterpret_cast<std::uint8_t*>(ally) + kOffUPlayerForward,
                    reinterpret_cast<const std::uint8_t*>(mainPl) + kOffUPlayerForward, 16U);
    }
}

void DestroyPlMasterWithSTimeGuard(void* ctrl) {
    if (!ctrl) return;
    void** vft = CRefAt<void**>(ctrl, 0);
    if (!vft || !vft[0]) return;
    STimeSuppressScope guard;
    reinterpret_cast<FnPlMasterDtor_t>(vft[0])(ctrl, 1ULL);
}

void SetOrigRequestItemFn(FnRequestItem_t fn) {
    g_orig_request_item.store(fn, std::memory_order_release);
}

void SetOrigRequestGestureFn(FnRequestGesture_t fn) {
    g_orig_request_gesture.store(fn, std::memory_order_release);
}

void RunNativePlayerPreMove(void* ctrl, FnVoidPtr_t original) {
    auto* owner = g_players.FindByCtrl(ctrl);
    SimContextScope scope(owner);
    auto* player = owner ? owner->identity.player.load(std::memory_order_acquire) : nullptr;
    if (!owner || owner->UsesNativeHardwareDriver() || ResolveLocalPlMaster(*owner, player) != ctrl) {
        original(ctrl);
        return;
    }

    auto& ctx = *owner;
    auto* ally = player;
    void* cmdCtrl = static_cast<std::uint8_t*>(ctrl) + kOffPlMasterCmdCtrl;
    if (void* dmgCheck = CRefAt<void*>(ally, kOffUPlayerDmgCheck)) {
        const int32_t reactId = CRefAt<int32_t>(dmgCheck, 0x6CU);
        if (reactId != 0 && reactId != ctx.identity.prev_dmg_react_id) {
            ctx.telemetry.dmg_react_count.fetch_add(1, std::memory_order_relaxed);
            ctx.telemetry.last_dmg_react_id.store(reactId, std::memory_order_relaxed);
            Logf("[HIT ] Ally damage reaction=%d (flags0=0x%X, act=%d:%d)",
                 reactId, CRefAt<std::uint32_t>(ally, kOffUPlayerSpecialFlags0),
                 CRefAt<int32_t>(ally, kOffUPlayerActionSet), CRefAt<int32_t>(ally, kOffUPlayerActionId));
        }
        ctx.identity.prev_dmg_react_id = reactId;
    }

    void* sPl = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
    auto* leaderCtx = CurrentControlFocusContext();
    void* mainPl = (leaderCtx && !leaderCtx->IsHost())
        ? leaderCtx->identity.player.load(std::memory_order_acquire)
        : (sPl ? GetHostMainPlayer(sPl) : nullptr);
    if ((!mainPl || !IsUnitLive(mainPl) || mainPl == ally) && sPl) {
        mainPl = GetHostMainPlayer(sPl);
    }
    if (mainPl && (!IsUnitLive(mainPl) || mainPl == ally)) {
        mainPl = nullptr;
    }
    void* mainCtrl = mainPl ? CRefAt<void*>(mainPl, kOffUPlayerHmCtrl) : nullptr;

    const int32_t reqBit = ctx.identity.req_pulse_bit.exchange(-1, std::memory_order_acq_rel);
    if (reqBit >= 0 && reqBit < 46) {
        ctx.input.active_pulse_bit = reqBit;
        ctx.input.active_pulse_rem = std::max<int32_t>(1, ctx.identity.req_pulse_frames.load(std::memory_order_relaxed));
    }

    const int32_t mode = ctx.policy.mode.load(std::memory_order_relaxed);
    const float dt = std::clamp(CRefAt<float>(ally, kOffUnitDeltaSec), 0.0f, 0.1f);
    // Use unscaled MoveLine[10].mDeltaSec (sMhUnit + 0xA54) for input/replay timeline advancement
    // so Replay matches RecordHostTick's hitstop-free clock even when Host vs Ally hitstop differs.
    float timelineDt = dt;
    if (void* sUnit = ReadGlobalPtr(g_base, kRvaGlobalSMhUnit)) {
        const float unscaled = CRefAt<float>(sUnit, kOffSMhUnitMoveLine10DeltaSec);
        if (std::isfinite(unscaled) && unscaled > 0.0f) {
            timelineDt = std::clamp(unscaled, 0.0f, 0.1f);
        }
    }

    const bool isDead = EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUPlayerIsDead)(ally) != 0U;
    const bool pulseActive = !isDead && ctx.input.active_pulse_rem > 0;
    const bool liveHostInput = !isDead && IsSlotUsingLiveHostInput(ctx);
    const AllyFrameInput in = BuildAllyFrameInput(ctx, ctrl, ally, mainPl, mainCtrl,
                                                mode, dt, timelineDt, isDead, pulseActive, liveHostInput);

    SyncAllyHurtbox(ally, ctx.policy.enable_hurtbox.load(std::memory_order_relaxed));
    // P0.1: Independent virtual-pouch crafting (runs before ranged weapon & item latch so freshly
    // crafted ammo/coatings/potions are immediately usable on the same frame).
    if (!isDead && in.req_craft_count != 0) {
        if (in.req_craft_recipe_id >= 0) {
            ctx.CraftByRecipe(
                static_cast<std::uint32_t>(in.req_craft_recipe_id), in.req_craft_count);
        } else if (in.req_craft_result_item_id != 0U) {
            ctx.CraftByResultItem(in.req_craft_result_item_id, in.req_craft_count);
        }
    }

    if (!in.is_mirror) {
        SyncAllyRangedWeaponState(ctx, ally, nullptr, false,
                                  in.req_ammo_item_id, in.req_coating_cursor, false,
                                  in.req_special_ammo, in.req_coating_direct_equip);
    }

    if (ctx.policy.keep_hp_full.load(std::memory_order_relaxed)) {
        if (void* hpMgr = CRefAt<void*>(ally, kOffUPlayerHealthMgr)) {
            const float maxHp = CRefAt<float>(hpMgr, 0x60U);
            if (maxHp > 0.0f) RefAt<float>(hpMgr, 0x64U) = maxHp;
        }
    }

    if (in.req_item_id != 0U) {
        RefAt<std::uint8_t>(ctrl, 0x138DU) = in.req_item_from_shortcut ? 1U : 0U;
        InvokeOrigRequestItem(ctrl, in.req_item_id);
    }
    if (in.req_gesture_id >= 0) {
        InvokeOrigRequestGesture(ally, static_cast<std::uint32_t>(in.req_gesture_id), in.req_gesture_subflag);
    }
    if (ctx.policy.pending_mirror_item_frames > 0 && ctx.policy.pending_mirror_item_id != 0U) {
        const std::uint32_t pendingId = ctx.policy.pending_mirror_item_id;
        if (!in.is_mirror || isDead || !ctx.policy.mirror_sync_items.load(std::memory_order_relaxed) ||
            CRefAt<std::uint32_t>(ctrl, 0x1380U) == pendingId ||
            CRefAt<std::uint32_t>(ctrl, 0x1384U) == pendingId ||
            CRefAt<std::int32_t>(ctrl, 0x1388U) == 1 ||
            CRefAt<std::uint32_t>(ally, 0x7C48U) == pendingId) {
            ctx.policy.pending_mirror_item_id     = 0U;
            ctx.policy.pending_mirror_item_frames = 0;
        } else {
            --ctx.policy.pending_mirror_item_frames;
            RefAt<std::uint8_t>(ctrl, 0x138DU) = ctx.policy.pending_mirror_item_shortcut;
            InvokeOrigRequestItem(ctrl, pendingId);
            if (ctx.policy.pending_mirror_item_frames == 0) {
                ctx.policy.pending_mirror_item_id = 0U;
            }
        }
    }
    const PlayerContextRef generation(owner);
    {
        PreMovePadScope padScope(ctrl);
        original(ctrl);
    }
    if (generation.Get() != owner || ResolveLocalPlMaster(*owner, player) != ctrl) return;

    if (in.use_host_aim && mainPl) {
        if (!HasLiveAllyCamera(ctx)) {
            SyncAllyAimFromHost(ctx, ally, mainPl, ctx.policy.mirror_copy_pos.load(std::memory_order_relaxed));
        }
        SyncAllyRangedCursorFromHost(ally, mainPl);
    } else if ((!HasLiveAllyCamera(ctx) || (in.has_explicit_aim && !in.has_virtual_cam)) && !in.is_mirror) {
        MhwAllyControlProfile profile{};
        ctx.inventory.GetControlProfile(profile);
        SynthesizeAllyAimFromInput(ctx, ally, in, profile.overrideEnabled ? &profile : nullptr);
    }

    if (in.is_mirror && mainCtrl && !pulseActive && !isDead) {
        RefAt<std::uint8_t>(ctrl, 0x4BA8U) = CRefAt<std::uint8_t>(mainCtrl, 0x4BA8U);
        RefAt<std::uint8_t>(ctrl, 0x4BA9U) = CRefAt<std::uint8_t>(mainCtrl, 0x4BA9U);
        if (CRefAt<std::uint8_t>(ctrl, 0x4BA8U)) EngineFn<FnVoidPtr_t>(g_base, kRvaFnCmdSet87)(cmdCtrl);
        if (CRefAt<std::uint8_t>(ctrl, 0x4BA9U)) EngineFn<FnVoidPtr_t>(g_base, kRvaFnCmdSet83)(cmdCtrl);
    }
    const auto& sampled = ctx.input.last_frame_input;
    PublishAllyTelemetry(ctx, ctrl, ally, mainPl, mainCtrl, cmdCtrl,
                         sampled.vpad_bits, sampled.lx, sampled.ly, sampled.cam_rel, mode);
    SetMoveSimContext(owner);
}

void ReadPlayerPad(void* ctrl, LocalPlayerContext* owner, FnVoidPtr_t original) {
    SimContextScope scope(owner);
    original(ctrl);
    if (ctrl != g_pre_move_pad_controller || !owner || owner->UsesNativeHardwareDriver() || !owner->IsActive()) return;
    auto& input = owner->input.last_frame_input;
    if (IsSlotUsingLiveHostInput(*owner) || input.has_raw_pad) {
        auto& buttons = RefAt<std::uint64_t>(ctrl, kOffPlMasterVPadBits);
        buttons |= input.vpad_bits;
        input.vpad_bits = buttons;
        input.lx = CRefAt<float>(ctrl, kOffPlMasterVPadLStickX);
        input.ly = CRefAt<float>(ctrl, kOffPlMasterVPadLStickY);
        input.rx = CRefAt<float>(ctrl, kOffPlMasterVPadRStickX);
        input.ry = CRefAt<float>(ctrl, kOffPlMasterVPadRStickY);
        input.cam_rel = CRefAt<std::uint8_t>(ctrl, kOffPlMasterCamRelative);
        return;
    }
    RefAt<std::uint64_t>(ctrl, kOffPlMasterVPadBits) = input.vpad_bits;
    RefAt<float>(ctrl, kOffPlMasterVPadLStickX) = input.lx;
    RefAt<float>(ctrl, kOffPlMasterVPadLStickY) = input.ly;
    RefAt<float>(ctrl, kOffPlMasterVPadRStickX) = input.rx;
    RefAt<float>(ctrl, kOffPlMasterVPadRStickY) = input.ry;
    RefAt<std::uint8_t>(ctrl, kOffPlMasterCamRelative) = input.cam_rel;
    if (input.is_mirror) {
        RefAt<std::uint8_t>(ctrl, 0x9F1U) = input.menu_block_9f1;
        RefAt<std::uint8_t>(ctrl, 0x9F2U) = input.allow_ctrl_9f2;
        RefAt<std::uint8_t>(ctrl, 0x9F8U) = input.menu_9f8;
        RefAt<std::uint8_t>(ctrl, 0x4BAAU) = input.menu_block_4baa;
    }
}

void RunNativePlayerReset(void* player, std::uint8_t isInit, FnUPlayerResetState_t original) {
    auto* owner = g_players.FindByPlayer(player);
    const PlayerContextRef generation(owner);
    SimContextScope scope(owner);
    const bool active = owner && owner->IsActive();
    const bool wasDead = active && !isInit &&
        (owner->identity.awaiting_respawn.exchange(false, std::memory_order_acq_rel) ||
         EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUPlayerIsDead)(player) != 0U);
    if (owner && isInit) PreparePlayerInitialReset(*owner, player);
    original(player, isInit);
    if (auto* ctx = generation.Get(); ctx && isInit) {
        ClearPlayerInitialSpawnOverride(*ctx, player);
    }
    if (!generation.Get() || !active || isInit) return;
    owner->input.last_frame_input = {};
    owner->camera = {};
    if (wasDead) owner->telemetry.revive_count.fetch_add(1, std::memory_order_release);
}

void RunNativeCommandUpdate(void* command) {
    const auto update = EngineFn<FnCmdCtrlUpdate_t>(g_base, kRvaFnCmdCtrlUpdate);
    auto* owner = CurrentSimContext();
    auto* ctrl = static_cast<std::uint8_t*>(command) - kOffPlMasterCmdCtrl;
    if (!owner || owner->UsesNativeHardwareDriver() || owner->identity.ctrl.load(std::memory_order_acquire) != ctrl) {
        update(command);
        return;
    }

    const auto& input = owner->input.last_frame_input;
    auto* ally = CRefAt<void*>(ctrl, kOffPlMasterParentPtr);
    auto* leaderCtx = CurrentControlFocusContext();
    if (!leaderCtx || leaderCtx == owner || !IsUnitLive(leaderCtx->identity.player.load(std::memory_order_acquire))) {
        leaderCtx = &g_players.Host();
    }
    const auto* host = leaderCtx->identity.player.load(std::memory_order_acquire);
    const auto* hostCtrl = leaderCtx->identity.ctrl.load(std::memory_order_acquire);
    if (input.sync_pad_buttons_from_host && host != ally && IsUnitLive(host) && hostCtrl) {
        auto& delta = RefAt<float>(ally, kOffUnitDeltaSec);
        const float saved = delta;
        if (input.use_host_dt) delta = CRefAt<float>(host, kOffUnitDeltaSec);
        update(command);
        delta = saved;
        std::memcpy(ctrl + kOffPlMasterPadButtons,
                    static_cast<const std::uint8_t*>(hostCtrl) + kOffPlMasterPadButtons, kSizePlMasterPadButtons);
        return;
    }

    if (input.is_mirror || input.has_raw_pad || IsSlotUsingLiveHostInput(*owner)) {
        update(command);
        return;
    }
    ScopedVirtualCommandInput virtualInput;
    VirtualCamSimScope camera(
        input.cam_rel != 0U && input.has_virtual_cam && !input.use_host_aim,
        input.virtual_cam_yaw);
    update(command);
}

void RunNativePlayerPostMove(void* ctrl, FnVoidPtr_t original) {
    auto* owner = g_players.FindByCtrl(ctrl);
    if (!owner) {
        original(ctrl);
        return;
    }

    const PlayerContextRef generation(owner);
    SimContextScope scope(owner);
    const auto* player = owner->identity.player.load(std::memory_order_acquire);
    if (generation.Get() != owner || ResolveLocalPlMaster(*owner, player) != ctrl) {
        if (!owner->IsRuntimeTicketSpawned()) original(ctrl);
        return;
    }
    if (owner->IsRuntimeTicketSpawned()) {
        ClearMoveSimContext();
        owner->telemetry.post_ticks.fetch_add(1, std::memory_order_relaxed);
    }
    original(ctrl);
}

void RunAllyPostLateMove(LocalPlayerContext& ctx, void* ally) {
    // Runs every normal gameplay frame right after uPlayer::lateMove (0x1420402D0) returns:
    // - Both mainPl & ally have finished Pass 1 (uPlayer::move) and ally has finished PlMaster::postMove
    //   AND cButtonMessage::resetPerFrame (0x14179F4B0).
    ClearMoveSimContext();
    if (!ally || g_shutting_down.load(std::memory_order_acquire) || !IsUnitLive(ally)) {
        return;
    }
    if (ally != ctx.identity.player.load(std::memory_order_acquire)) {
        return;
    }
    void* ctrl = CRefAt<void*>(ally, kOffUPlayerHmCtrl);
    if (!ctrl || ctrl != ctx.identity.ctrl.load(std::memory_order_acquire)) {
        return;
    }

    SimContextScope pouchScope(&ctx);
    const std::uint64_t lateTick = ctx.telemetry.late_ticks.fetch_add(1, std::memory_order_relaxed) + 1ULL;
    if (lateTick == 1ULL) {
        Logf("[ALLY] PostLateMove active (pl=%p, ctrl=%p, mirror=%d, sceneInteract=%d, syncSlinger=%d).",
             ally, ctrl, IsEffectiveMirrorMode(ctx) ? 1 : 0,
             ctx.policy.enable_scene_interact.load(std::memory_order_relaxed) ? 1 : 0,
             ctx.policy.mirror_sync_slinger.load(std::memory_order_relaxed) ? 1 : 0);
    }

    ObserveInteractionActions(ctx, ally);

    // Mirror post-lateMove state alignment after both leader & ally complete this frame's move
    if (IsEffectiveMirrorMode(ctx)) {
        void* sPl = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
        auto* leaderCtx = g_focus.GetControlFocusContext();
        void* mainPl = (leaderCtx && !leaderCtx->IsHost())
            ? leaderCtx->identity.player.load(std::memory_order_acquire)
            : (sPl ? GetHostMainPlayer(sPl) : nullptr);
        if ((!mainPl || !IsUnitLive(mainPl) || mainPl == ally) && sPl) {
            mainPl = GetHostMainPlayer(sPl);
        }
        if (mainPl && mainPl != ally && IsUnitLive(mainPl)) {
            auto isWingdrakeOrTravel = [](const void* pl) -> bool {
                return pl != nullptr &&
                       (CRefAt<std::int32_t>(pl, kOffUPlayerFastTravelMode) >= 0 ||
                        CRefAt<std::int32_t>(pl, kOffUPlayerBtnMsgSlot2State) == 2 ||
                        IsUnitLive(CRefAt<void*>(pl, kOffUPlayerYokuryuUnit)) ||
                        IsUnitLive(CRefAt<void*>(pl, kOffUPlayerLifeRideEm)));
            };
            if (EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUPlayerIsDead)(ally) == 0U &&
                !isWingdrakeOrTravel(ally) && !isWingdrakeOrTravel(mainPl)) {
                SyncAllyTransformFromHost(ctx, ally, mainPl);
            }
            if (ctx.policy.mirror_sync_slinger.load(std::memory_order_relaxed)) {
                SyncAllySlingerFromHost(ctx, ally, mainPl);
            }
            SyncAllyRangedWeaponState(ctx, ally, mainPl, true);
        }
    }

    // P1.4: Publish full thread-safe Observation snapshot (self + nearest 8 large monsters) under SEH.
    PublishFullAllyObservation(ctx, ally, ctrl, CRefAt<float>(ally, kOffUnitDeltaSec));
}

void __fastcall Detour_AllyPlMasterOnActionStart(void* ctrl, const std::int32_t* action) {
    if (!ctrl || !action || g_shutting_down.load(std::memory_order_acquire)) return;
    auto* slot = g_players.FindAllyByCtrl(ctrl);
    if (!slot) return;
    auto& ctx = *slot;
    void* ally = CRefAt<void*>(ctrl, kOffPlMasterPlayerPtr);
    if (!ally || ally != ctx.identity.player.load(std::memory_order_acquire) || !IsUnitLive(ally)) {
        return;
    }

    SimContextScope execScope(&ctx);
    EngineFn<FnPlBaseOnActionStart_t>(g_base, kRvaFnPlMasterVftOnActionStart)(ctrl, action);
}

void __fastcall Detour_AllyPlMasterOnActionEnd(void* ctrl, const std::int32_t* action) {
    if (!ctrl || !action || g_shutting_down.load(std::memory_order_acquire)) return;
    auto* slot = g_players.FindAllyByCtrl(ctrl);
    if (!slot) return;
    auto& ctx = *slot;
    void* ally = CRefAt<void*>(ctrl, kOffPlMasterPlayerPtr);
    if (!ally || ally != ctx.identity.player.load(std::memory_order_acquire) || !IsUnitLive(ally)) {
        return;
    }

    SimContextScope execScope(&ctx);
    EngineFn<FnPlBaseOnActionStart_t>(g_base, kRvaFnPlMasterVftOnActionEnd)(ctrl, action);
}

bool HasLiveAllyCamera(LocalPlayerContext& ctx) {
    void* ally = ctx.identity.player.load(std::memory_order_acquire);
    void* cam  = ctx.identity.cam.load(std::memory_order_acquire);
    return ally && cam && IsUnitLive(ally) && IsUnitLive(cam) &&
           CRefAt<void*>(ally, kOffUPlayerCamera) == cam;
}

void PrepareAllyCameraBeforeMove(LocalPlayerContext& ctx, void* ally, void* ctrl, void* cam) {
    if (!ally || !ctrl || !cam || !IsUnitLive(ally) || !IsUnitLive(cam)) return;

    if (ctx.input.last_frame_input.use_host_aim) {
        void* hostCam = nullptr;
        if (void* sPl = ReadGlobalPtr(g_base, kRvaGlobalSPlayer)) {
            if (void* mainPl = GetHostMainPlayer(sPl); mainPl && mainPl != ally && IsUnitLive(mainPl)) {
                hostCam = CRefAt<void*>(mainPl, kOffUPlayerCamera);
            }
        }
        if (!hostCam || !IsUnitLive(hostCam) || !IsUMhCameraDti(hostCam)) {
            if (void* sCam = ReadGlobalPtr(g_base, kRvaGlobalSMhCamera)) {
                void* cand = CRefAt<void*>(sCam, kOffSMhCameraActive);
                if (cand && IsUnitLive(cand) && IsUMhCameraDti(cand)) {
                    hostCam = cand;
                }
            }
        }
        if (hostCam && hostCam != cam && IsUnitLive(hostCam) && IsUMhCameraDti(hostCam)) {
            const float hp = CRefAt<float>(hostCam, kOffUMhCamPitchDeg);
            const float hy = CRefAt<float>(hostCam, kOffUMhCamYawDeg);
            if (std::isfinite(hp) && std::isfinite(hy)) {
                RefAt<std::uint8_t>(cam, kOffUMhCamAutoTerrainPitch) = 0U;
                RefAt<float>(cam, kOffUMhCamForcePitchDeg)           = std::clamp(hp, -85.0f, 85.0f);
                RefAt<float>(cam, kOffUMhCamForceYawDeg)             = hy;
                RefAt<std::uint8_t>(cam, kOffUMhCamForceReq)         = 1U;
            }
        }
    } else if (ctx.camera.has_virtual_cam) {
        constexpr float kRadToDeg = 180.0f / 3.14159265358979323846f;
        float yawDeg = std::fmod(ctx.camera.virtual_cam_yaw * kRadToDeg + 180.0f, 360.0f);
        if (yawDeg < 0.0f) yawDeg += 360.0f;
        yawDeg -= 180.0f;
        const float pitchDeg = std::clamp(-ctx.camera.virtual_cam_pitch * kRadToDeg, -85.0f, 85.0f);
        if (std::isfinite(yawDeg) && std::isfinite(pitchDeg)) {
            RefAt<std::uint8_t>(cam, kOffUMhCamAutoTerrainPitch) = 0U;
            RefAt<float>(cam, kOffUMhCamForcePitchDeg)           = pitchDeg;
            RefAt<float>(cam, kOffUMhCamForceYawDeg)             = yawDeg;
            RefAt<std::uint8_t>(cam, kOffUMhCamForceReq)         = 1U;
        }
    }
}

void PostAllyCameraMove(LocalPlayerContext& ctx, void* ally, void* ctrl, void* cam) {
    (void)ctrl;
    if (!ally || !cam || !IsUnitLive(cam)) return;

    const std::uint64_t camTick = ctx.telemetry.cam_ticks.fetch_add(1ULL, std::memory_order_relaxed) + 1ULL;
    if (camTick == 1ULL) {
        Logf("[CAM  ] Native Ally uMhCamera::move active (cam=%p, pl=%p, col=%p, pitch=%.1f, yaw=%.1f).",
             cam, ally, CRefAt<void*>(cam, kOffUMhCamObjColl),
             CRefAt<float>(cam, kOffUMhCamPitchDeg),
             CRefAt<float>(cam, kOffUMhCamYawDeg));
    }

    if (ctx.camera.has_explicit_aim &&
        !ctx.camera.has_virtual_cam &&
        !ctx.input.last_frame_input.use_host_aim) {
        SynthesizeAllyAimFromInput(ctx, ally, ctx.input.last_frame_input, nullptr);
    }
}

} // namespace mhw_ally
