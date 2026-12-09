#include "ally_sim.h"

#include "ally_input.h"
#include "ally_interact.h"
#include "ally_pouch.h"
#include "ally_state.h"
#include "engine_1523.h"
#include "game_hooks.h"
#include "log.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>

namespace mhw_ally {
namespace {

std::atomic<void*>               g_orig_plmaster_dtor{nullptr};
std::atomic<FnRequestItem_t>     g_orig_request_item{nullptr};
std::atomic<FnRequestGesture_t>  g_orig_request_gesture{nullptr};
thread_local int   tl_stime_suppress  = 0;
thread_local bool  tl_in_ally_move    = false;
thread_local bool  tl_use_virtual_cam = false;
thread_local float tl_virtual_cam_yaw = 0.0f;

// Main-thread per-frame cached input (consumed in RunAllyPostLateMove for TickAllySceneInteract)
// and monotonic observation sequence / sim time.
AllyFrameInput g_last_frame_input{};
std::uint64_t  g_obs_frame_seq    = 0ULL;
float          g_obs_sim_time_sec = 0.0f;

struct VirtualCamScope {
    bool  prev_use;
    float prev_yaw;
    VirtualCamScope(bool use, float yaw)
        : prev_use(tl_use_virtual_cam), prev_yaw(tl_virtual_cam_yaw) {
        tl_use_virtual_cam = use;
        tl_virtual_cam_yaw = yaw;
    }
    ~VirtualCamScope() {
        tl_use_virtual_cam = prev_use;
        tl_virtual_cam_yaw = prev_yaw;
    }
    VirtualCamScope(const VirtualCamScope&) = delete;
    VirtualCamScope& operator=(const VirtualCamScope&) = delete;
};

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

struct STimeSuppressGuard {
    STimeSuppressGuard() { ++tl_stime_suppress; }
    ~STimeSuppressGuard() { --tl_stime_suppress; }
    STimeSuppressGuard(const STimeSuppressGuard&) = delete;
    STimeSuppressGuard& operator=(const STimeSuppressGuard&) = delete;
};

void ReviveAllyInPlace(void* ctrl, void* ally, void* mainPl) {
    if (!ctrl || !ally || !IsUnitLive(ally)) return;

    if (void* dmgCheck = CRefAt<void*>(ally, kOffUPlayerDmgCheck)) {
        EngineFn<FnVoidPtr_t>(g_base, kRvaFnDmgCheckReset)(dmgCheck);
        RefAt<std::int32_t>(dmgCheck, 0x68U) = 0;
        RefAt<std::int32_t>(dmgCheck, 0x6CU) = 0;
    }
    g_ally.prev_dmg_react_id = 0;

    if (void* statusMgr = CRefAt<void*>(ally, 0x7D20U)) {
        EngineFn<FnStatusMgrClearU8_t>(g_base, kRvaFnStatusMgrClearAilments)(statusMgr, 0U);
        EngineFn<FnVoidPtr_t>(g_base, kRvaFnStatusMgrClearBlight)(statusMgr);
        EngineFn<FnStatusMgrClearU8_t>(g_base, kRvaFnStatusMgrClearDebuff)(statusMgr, 1U);
    }

    float maxHp = 0.0f;
    if (void* hpMgr = CRefAt<void*>(ally, kOffUPlayerHealthMgr)) {
        maxHp = CRefAt<float>(hpMgr, 0x60U);
        if (maxHp > 0.0f) {
            EngineFn<FnUPlayerSetHp_t>(g_base, kRvaFnUPlayerSetHp)(ally, maxHp);
        }
    }
    if (void* stamMgr = CRefAt<void*>(ally, kOffUPlayerStaminaMgr)) {
        const float maxStam = CRefAt<float>(stamMgr, kOffStamMgrRuntimeMax);
        if (maxStam > 0.0f) {
            RefAt<float>(stamMgr, 0x6CU) = maxStam;
        }
    }

    RefAt<std::uint8_t>(ctrl, 0x4BA8U)  = 0U;
    RefAt<std::uint8_t>(ctrl, 0x4BA9U)  = 0U;
    RefAt<std::uint8_t>(ctrl, 0x4B10U)  = 0U;
    RefAt<std::uint8_t>(ctrl, 0x4B11U)  = 0U;
    RefAt<std::uint8_t>(ctrl, 0x4B38U)  = 0U;
    RefAt<std::uint8_t>(ctrl, 0x4B39U)  = 0U;
    RefAt<std::uint64_t>(ctrl, 0x4FC4U) = 0ULL;
    RefAt<std::uint8_t>(ctrl, 0x4FCCU)  = 0U;
    RefAt<float>(ctrl, 0x5018U)         = 0.0f;
    RefAt<std::uint8_t>(ctrl, 0x501DU)  = 0U;
    RefAt<std::uint32_t>(ctrl, 0x1380U) = 0U;
    RefAt<std::uint32_t>(ctrl, 0x1384U) = 0U;
    RefAt<std::int32_t>(ctrl, 0x1388U)  = 0;
    RefAt<std::uint8_t>(ctrl, 0x138CU)  = 0U;
    RefAt<std::int32_t>(ctrl, 0x4C84U)  = 0;
    g_ally.prev_mash_vpad_bits = 0ULL;
    g_ally.prev_mash_lx = 0.0f;
    g_ally.prev_mash_ly = 0.0f;
    g_ally.mash_cooldown_frames = 0;
    g_ally.prev_mash_angle = 0.0f;
    g_ally.has_prev_mash_angle = false;
    g_ally.mash_wiggle_accum = 0.0f;
    g_ally.pending_mirror_item_id = 0U;
    g_ally.pending_mirror_item_shortcut = 0U;
    g_ally.pending_mirror_item_frames = 0;

    void* actCtrl = reinterpret_cast<std::uint8_t*>(ally) + kOffUPlayerActionCtrl;
    RefAt<std::uint8_t>(ally, kOffUPlayerActionEnabled) = 1;
    const ActionInfoPod idleAction{1, 0};
    EngineFn<FnActionCtrlDoAction_t>(g_base, kRvaFnActionCtrlDoAction)(actCtrl, &idleAction);
    EngineFn<FnTransitionSyncCurrent_t>(g_base, kRvaFnTransitionSyncCurrent)(
        reinterpret_cast<std::uint8_t*>(ctrl) + 0xA00U, actCtrl);

    if (mainPl && mainPl != ally && IsUnitLive(mainPl)) {
        const bool mirror = IsEffectiveMirrorMode();
        const float ox = mirror ? g_cfg.mirror_offset_x.load(std::memory_order_relaxed) : 150.0f;
        const float oz = mirror ? g_cfg.mirror_offset_z.load(std::memory_order_relaxed) : 0.0f;
        const float pos[3] = {
            CRefAt<float>(mainPl, kOffUPlayerPos + 0) + ox,
            CRefAt<float>(mainPl, kOffUPlayerPos + 4),
            CRefAt<float>(mainPl, kOffUPlayerPos + 8) + oz
        };
        const float* quat = &CRefAt<float>(mainPl, kOffUPlayerQuat);
        EngineFn<FnSPlayerSetPosRot_t>(g_base, kRvaFnSPlayerSetPosRot)(ally, pos, quat);
        if (mirror) {
            SyncAllyCombatTargetsFromHost(ally, mainPl);
        }
    }

    g_ally.dead_elapsed_sec = 0.0f;
    const std::uint64_t revN = g_ally.revive_count.fetch_add(1, std::memory_order_relaxed) + 1;
    Logf("[ALLY] Auto-revived ally after fainting (revives=%llu, hp=%.0f).",
         static_cast<unsigned long long>(revN), maxHp);
}

bool IsBowgunEvadeReloadKeepActionStart(std::int32_t wpType, const std::int32_t* action) {
    if (!action || action[0] != 3) return false;
    const std::int32_t id = action[1];
    if (wpType == 13) { // Weapon_LightBowgun
        switch (id) {
            case 0: case 1: case 2: case 3: case 4: case 5: case 7: case 8:
            case 0x0B: case 0x0C: case 0x0D: case 0x0E: case 0x0F: case 0x10:
            case 0x41: case 0x42: case 0x43: case 0x45: case 0x47:
            case 0x4E: case 0x4F: case 0x52: case 0x53: case 0x54: case 0x55:
            case 0x65: case 0x66: case 0x67: case 0x6C: case 0x6D: case 0x77:
                return true;
            default:
                return false;
        }
    }
    if (wpType == 12) { // Weapon_HeavyBowgun
        switch (id) {
            case 0: case 1: case 2: case 3: case 4: case 5: case 7: case 8:
            case 0x0B: case 0x0C: case 0x0D: case 0x0E: case 0x0F: case 0x10:
            case 0x41: case 0x42: case 0x43: case 0x45: case 0x47:
            case 0x4E: case 0x4F: case 0x51: case 0x52: case 0x53:
            case 0x5E: case 0x5F: case 0x60: case 0x72: case 0x73:
                return true;
            default:
                return false;
        }
    }
    return true;
}

void LatchRequestedItem(void* ctrl, void* ally, void* cmdCtrl) {
    std::uint8_t canBuf = EngineFn<FnCmdQuery_t>(g_base, kRvaFnCmdIsBufferable)(cmdCtrl, 7U);
    if (canBuf != 0U) {
        void* mi2 = EngineFn<FnUPlayerGetMotionInput_t>(g_base, kRvaFnUPlayerGetMotionInput2)(ally);
        if (mi2 && ((CRefAt<std::uint32_t>(mi2, 0x18U) >> 7) & 1U) != 0U) {
            canBuf = 0U;
        }
    }
    if (CRefAt<std::int32_t>(ctrl, 0x1388U) == 0 && CRefAt<std::uint8_t>(ctrl, 0x138CU) == 0U) {
        RefAt<std::uint32_t>(ctrl, 0x1384U) = 0U;
    }
    const std::uint32_t reqItem = CRefAt<std::uint32_t>(ctrl, 0x1380U);
    if (reqItem != 0U) {
        const std::int32_t cnt = EngineFn<FnItemGetPouchCount_t>(g_base, kRvaFnItemGetPouchCount)(reqItem, 0U);
        const std::uint8_t inf = EngineFn<FnItemIsInfinite_t>(g_base, kRvaFnItemIsInfinite)(reqItem);
        if (inf != 0U || cnt != 0) {
            RefAt<std::uint32_t>(ctrl, 0x1384U) = reqItem;
            if (canBuf != 0U) {
                RefAt<std::uint8_t>(ctrl, 0x138CU) = 1U;
            }
        }
    }
    if (canBuf == 0U) {
        RefAt<std::uint8_t>(ctrl, 0x138CU) = 0U;
    }
    RefAt<std::uint32_t>(ctrl, 0x1380U) = 0U;
}

void DecayAutoSheatheItemQueue(void* ctrl, void* ally, void* cmdCtrl) {
    const std::int32_t qState = CRefAt<std::int32_t>(ctrl, 0x1388U);
    if (qState == 0) {
        RefAt<std::uint32_t>(ctrl, 0x5EF8U) = 0xFFFFFFFFU;
        return;
    }
    if (qState == 2) {
        if (EngineFn<FnCmdQuery_t>(g_base, kRvaFnCmdQueryMark)(cmdCtrl, 0x86U) != 0U) {
            const std::int32_t curGest = CRefAt<std::int32_t>(ally, kOffUPlayerGestureId);
            const std::int32_t queued  = CRefAt<std::int32_t>(ctrl, kOffPlMasterQueuedGestureId);
            if (curGest < 0 || curGest == queued) {
                const std::uint8_t subFlag = CRefAt<std::uint8_t>(ally, kOffUPlayerGestureSubFlag);
                InvokeOrigRequestGesture(ally, static_cast<std::uint32_t>(queued), subFlag);
            }
        } else {
            RefAt<std::int32_t>(ctrl, kOffPlMasterItemQueueState)  = 0;
            RefAt<std::int32_t>(ctrl, kOffPlMasterQueuedGestureId) = -1;
            return;
        }
    }

    if (qState != 1 && qState != 2) {
        return;
    }

    const int32_t curSet = CRefAt<int32_t>(ally, kOffUPlayerActionSet);
    const int32_t curId  = CRefAt<int32_t>(ally, kOffUPlayerActionId);
    bool keepQueue = true;
    if (curSet == 1) {
        const std::uint32_t uid = static_cast<std::uint32_t>(curId);
        if (uid > 0x0FU || ((0xFFB1U >> (uid & 0x1FU)) & 1U) == 0U) {
            keepQueue = false;
        }
    } else if (curSet == 3) {
        if (curId < 0 || (curId > 4 && curId != 6 && static_cast<std::uint32_t>(curId - 9) > 1U)) {
            keepQueue = false;
        }
    }
    if (!keepQueue) {
        RefAt<std::int32_t>(ctrl, 0x1388U) = 0;
        RefAt<std::uint32_t>(ctrl, 0x5EF8U) = 0xFFFFFFFFU;
    }
}

void ConfigureAllyAimRayRanges(void* ally, void* aimRay, std::uint8_t& checkTargets) {
    void* pPlParam = ReadGlobalPtr(g_base, kRvaGlobalPlParam);
    if (!pPlParam) return;

    auto setPrimary   = EngineFn<FnAimRaySetRange_t>(g_base, kRvaFnAimRaySetPrimary);
    auto setSecondary = EngineFn<FnAimRaySetRange_t>(g_base, kRvaFnAimRaySetSecondary);

    std::uint8_t primaryEn = 1U;
    const std::int32_t slingerKind = EngineFn<FnSlingerGetKind_t>(g_base, kRvaFnSlingerGetKind)(
        reinterpret_cast<std::uint8_t*>(ally) + kOffUPlayerSlingerHolder, 0U);
    if (((static_cast<std::uint32_t>(slingerKind) - 0x14U) & 0xFFFFFFFCU) == 0U && slingerKind != 0x16) {
        checkTargets = 0U;
        primaryEn    = 0U;
    }

    const bool isClaw   = (EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUPlayerIsClawAim)(ally) != 0U);
    const std::int32_t wpType = EngineFn<FnUPlayerGetWpType_t>(g_base, kRvaFnUPlayerGetWeaponType)(ally);
    const auto* paramBase = reinterpret_cast<const std::uint8_t*>(pPlParam);

    const void* rangeSec = nullptr;
    if (wpType == 12 || wpType == 13) {
        rangeSec = paramBase + (isClaw ? 0x34B0U : 0x34C8U);
    } else {
        rangeSec = paramBase + (isClaw ? 0x3480U : 0x3498U);
    }

    const std::uint32_t slingerId = CRefAt<std::uint32_t>(ally, 0x8208U);
    const std::int32_t  slingerCnt = (slingerId < 0x1EU)
        ? CRefAt<std::int32_t>(ally, kOffUPlayerSlingerHolder + 0x10U + static_cast<std::size_t>(slingerId) * 0x18U)
        : 0;

    if (slingerCnt < 1) {
        std::uint32_t mode = 2U;
        if (EngineFn<FnUHumanIsCrouchHurtbox_t>(g_base, kRvaFnUHumanIsCrouchHurtbox)(ally, 0) != 0U) {
            checkTargets = 0U;
            rangeSec     = nullptr;
            mode         = 0U;
        }
        setPrimary(aimRay, rangeSec, mode, 1U);
        setSecondary(aimRay, nullptr, 0U, 1U);
        return;
    }

    const void* rangePrim = nullptr;
    if (((CRefAt<std::uint32_t>(ally, 0x895CU) >> 10) & 1U) == 0U) {
        if (EngineFn<FnUHumanIsCrouchHurtbox_t>(g_base, kRvaFnUHumanIsCrouchHurtbox)(ally, 0) != 0U) {
            const void* crouchRange = paramBase + (isClaw ? 0x3450U : 0x3468U);
            setPrimary(aimRay, crouchRange, 1U, primaryEn);
            setSecondary(aimRay, nullptr, 0U, 1U);
            return;
        }
        rangePrim = paramBase + (isClaw ? 0x3420U : 0x3438U);
    } else {
        std::size_t off = isClaw ? 0x34E0U : 0x34F8U;
        switch (slingerId) {
            case 2U:  off = isClaw ? 0x3510U : 0x3528U; break;
            case 3U: case 0x1AU: off = isClaw ? 0x3540U : 0x3558U; break;
            case 4U: case 5U: case 6U: case 7U: case 8U:
            case 0x12U: case 0x13U: case 0x14U: case 0x15U: case 0x16U:
                off = isClaw ? 0x3570U : 0x3588U; break;
            case 9U:  off = isClaw ? 0x35A0U : 0x35B8U; break;
            case 10U: case 0x17U: off = isClaw ? 0x35D0U : 0x35E8U; break;
            case 0x0EU: off = isClaw ? 0x3600U : 0x3618U; break;
            case 0x0FU: off = isClaw ? 0x3630U : 0x3648U; break;
            case 0x10U: off = isClaw ? 0x3660U : 0x3678U; break;
            case 0x11U: off = isClaw ? 0x3690U : 0x36A8U; break;
            case 0x1BU: case 0x1DU: off = isClaw ? 0x36C0U : 0x36D8U; break;
            default: break;
        }
        rangePrim = paramBase + off;
        if (CRefAt<float>(rangePrim, 8U) <= CRefAt<float>(rangeSec, 8U)) {
            setSecondary(aimRay, rangePrim, 1U, primaryEn);
            setPrimary(aimRay, rangeSec, 2U, 1U);
            return;
        }
    }

    setPrimary(aimRay, rangePrim, 1U, primaryEn);
    setSecondary(aimRay, rangeSec, 2U, 1U);
}

// ---- Pure-POD Hurtbox Raycast Helpers (called inside __try; zero C++ destructors) ----

inline bool IsFinite3(float x, float y, float z) {
    return std::isfinite(x) && std::isfinite(y) && std::isfinite(z);
}

inline bool IntersectRaySphere(float ox, float oy, float oz,
                               float dx, float dy, float dz,
                               float cx, float cy, float cz, float r,
                               float tMin, float maxT, float& outT) {
    if (!IsFinite3(cx, cy, cz) || !std::isfinite(r) || r <= 0.5f || r >= 25000.0f) {
        return false;
    }
    if (std::fabs(cx) < 0.01f && std::fabs(cy) < 0.01f && std::fabs(cz) < 0.01f) {
        return false;
    }
    const float mx = ox - cx;
    const float my = oy - cy;
    const float mz = oz - cz;
    const float b = mx * dx + my * dy + mz * dz;
    const float c = mx * mx + my * my + mz * mz - r * r;
    if (c > 0.0f && b > 0.0f) {
        return false;
    }
    const float disc = b * b - c;
    if (disc < 0.0f) {
        return false;
    }
    const float sd = std::sqrt(disc);
    const float t0 = -b - sd;
    const float t1 = -b + sd;
    if (t1 < tMin) {
        return false;
    }
    const float tHit = (t0 >= tMin) ? t0 : tMin;
    if (tHit >= maxT) {
        return false;
    }
    outT = tHit;
    return true;
}

inline bool IntersectRayCapsule(float ox, float oy, float oz,
                                float dx, float dy, float dz,
                                float ax, float ay, float az,
                                float bx, float by, float bz, float r,
                                float tMin, float maxT, float& outT) {
    if (!IsFinite3(ax, ay, az) || !IsFinite3(bx, by, bz) ||
        !std::isfinite(r) || r <= 0.5f || r >= 25000.0f) {
        return false;
    }
    if (std::fabs(ax) < 0.01f && std::fabs(ay) < 0.01f && std::fabs(az) < 0.01f &&
        std::fabs(bx) < 0.01f && std::fabs(by) < 0.01f && std::fabs(bz) < 0.01f) {
        return false;
    }
    const float abx = bx - ax;
    const float aby = by - ay;
    const float abz = bz - az;
    const float abLen2 = abx * abx + aby * aby + abz * abz;
    if (abLen2 <= 1e-6f) {
        return IntersectRaySphere(ox, oy, oz, dx, dy, dz, ax, ay, az, r, tMin, maxT, outT);
    }

    const float abLen = std::sqrt(abLen2);
    const float invL  = 1.0f / abLen;
    const float ux = abx * invL;
    const float uy = aby * invL;
    const float uz = abz * invL;

    const float mx = ox - ax;
    const float my = oy - ay;
    const float mz = oz - az;

    const float dDotU = dx * ux + dy * uy + dz * uz;
    const float mDotU = mx * ux + my * uy + mz * uz;

    const float dpx = dx - ux * dDotU;
    const float dpy = dy - uy * dDotU;
    const float dpz = dz - uz * dDotU;

    const float mpx = mx - ux * mDotU;
    const float mpy = my - uy * mDotU;
    const float mpz = mz - uz * mDotU;

    const float qa = dpx * dpx + dpy * dpy + dpz * dpz;
    const float qb = mpx * dpx + mpy * dpy + mpz * dpz;
    const float qc = mpx * mpx + mpy * mpy + mpz * mpz - r * r;

    float bestLocal = maxT;
    bool hit = false;

    if (qa > 1e-8f) {
        const float disc = qb * qb - qa * qc;
        if (disc >= 0.0f) {
            const float sd = std::sqrt(disc);
            const float t0 = (-qb - sd) / qa;
            const float t1 = (-qb + sd) / qa;
            if (t1 >= tMin) {
                const float tCand = (t0 >= tMin) ? t0 : tMin;
                const float s = mDotU + tCand * dDotU;
                if (s >= 0.0f && s <= abLen && tCand < bestLocal) {
                    bestLocal = tCand;
                    hit = true;
                }
            }
        }
    } else if (qc <= 0.0f) {
        const float sMin = mDotU + tMin * dDotU;
        if (sMin >= 0.0f && sMin <= abLen && tMin < bestLocal) {
            bestLocal = tMin;
            hit = true;
        }
    }

    float capT = 0.0f;
    if (IntersectRaySphere(ox, oy, oz, dx, dy, dz, ax, ay, az, r, tMin, bestLocal, capT)) {
        bestLocal = capT;
        hit = true;
    }
    if (IntersectRaySphere(ox, oy, oz, dx, dy, dz, bx, by, bz, r, tMin, bestLocal, capT)) {
        bestLocal = capT;
        hit = true;
    }
    if (hit) {
        outT = bestLocal;
    }
    return hit;
}

inline bool IntersectRayObb(float ox, float oy, float oz,
                            float dx, float dy, float dz,
                            const void* shape,
                            float tMin, float maxT, float& outT) {
    const float cx = CRefAt<float>(shape, 0x50U);
    const float cy = CRefAt<float>(shape, 0x54U);
    const float cz = CRefAt<float>(shape, 0x58U);
    const float hx = CRefAt<float>(shape, 0x60U);
    const float hy = CRefAt<float>(shape, 0x64U);
    const float hz = CRefAt<float>(shape, 0x68U);
    if (!IsFinite3(cx, cy, cz) || !IsFinite3(hx, hy, hz) ||
        hx <= 0.5f || hy <= 0.5f || hz <= 0.5f ||
        hx >= 25000.0f || hy >= 25000.0f || hz >= 25000.0f) {
        return false;
    }
    if (std::fabs(cx) < 0.01f && std::fabs(cy) < 0.01f && std::fabs(cz) < 0.01f) {
        return false;
    }

    const float px = cx - ox;
    const float py = cy - oy;
    const float pz = cz - oz;
    const float halfArr[3] = {hx, hy, hz};

    float tEnter = -1e30f;
    float tExit  =  1e30f;

    for (std::size_t i = 0U; i < 3U; ++i) {
        const std::size_t axOff = 0x20U + i * 0x10U;
        const float rawX = CRefAt<float>(shape, axOff + 0U);
        const float rawY = CRefAt<float>(shape, axOff + 4U);
        const float rawZ = CRefAt<float>(shape, axOff + 8U);
        if (!IsFinite3(rawX, rawY, rawZ)) {
            return false;
        }
        const float len2 = rawX * rawX + rawY * rawY + rawZ * rawZ;
        if (len2 <= 1e-10f) {
            return false;
        }
        const float len  = std::sqrt(len2);
        const float invL = 1.0f / len;
        const float ux = rawX * invL;
        const float uy = rawY * invL;
        const float uz = rawZ * invL;
        const float h  = halfArr[i] * len;

        const float e = ux * px + uy * py + uz * pz;
        const float f = ux * dx + uy * dy + uz * dz;
        if (std::fabs(f) > 1e-6f) {
            float t1 = (e - h) / f;
            float t2 = (e + h) / f;
            if (t1 > t2) {
                const float tmp = t1;
                t1 = t2;
                t2 = tmp;
            }
            if (t1 > tEnter) tEnter = t1;
            if (t2 < tExit)  tExit  = t2;
            if (tEnter > tExit || tExit < tMin) {
                return false;
            }
        } else {
            if (std::fabs(e) > h) {
                return false;
            }
        }
    }

    const float tHit = (tEnter >= tMin) ? tEnter : tMin;
    if (tHit >= maxT) {
        return false;
    }
    outT = tHit;
    return true;
}

inline bool IsAlignedNonNullPtr(const void* p) {
    const auto addr = reinterpret_cast<std::uintptr_t>(p);
    return addr >= 0x10000ULL && (addr & 7ULL) == 0ULL;
}

void RaycastCpObjCollisionHurtboxes(void* objColl, void* ownerUnit, bool isMonster,
                                    float ox, float oy, float oz,
                                    float dx, float dy, float dz,
                                    float kRayTMin,
                                    std::uint32_t& ioTestedGeoms,
                                    float& ioBestT,
                                    void*& ioBestUnit,
                                    bool& ioBestIsMonster) {
    if (!IsAlignedNonNullPtr(objColl)) {
        return;
    }
    if ((CRefAt<std::uint8_t>(objColl, 0x5CU) & 1U) == 0U) {
        return;
    }
    const std::uint32_t rawNodes = CRefAt<std::uint32_t>(objColl, kOffObjCollNodeCount);
    void* const* nodeArr = CRefAt<void* const*>(objColl, kOffObjCollNodeArray);
    const std::uint32_t nodeCount = (IsAlignedNonNullPtr(nodeArr) && rawNodes > 0U)
        ? ((rawNodes < 256U) ? rawNodes : 256U)
        : 0U;

    const void* const dtiCollNodeEm = reinterpret_cast<const void*>(g_base + kRvaDtiCollNodeEm);
    using FnGetDti_t = const void*(__fastcall*)(const void*);

    for (std::uint32_t ni = 0U; ni < nodeCount; ++ni) {
        void* node = nodeArr[ni];
        if (!IsAlignedNonNullPtr(node)) {
            continue;
        }
        if (CRefAt<std::uint8_t>(node, kOffCollNodeDestroyReq) != 0U ||
            CRefAt<std::uint8_t>(node, kOffCollNodeEnabled) == 0U) {
            continue;
        }
        // Attack hitboxes carry non-null mpAttackParam (+0xA8); hurtboxes have null.
        if (CRefAt<void*>(node, kOffCollNodeAttackParam) != nullptr) {
            continue;
        }
        // Check sCollision::NodeObject::nodeAttr (+0x80 -> +0x98):
        // bit 0x01 = damage/hurtbox, bit 0x02 = attack, bits 0x30 = pushbox.
        if (void* snode = CRefAt<void*>(node, kOffCollNodeSCollNode); IsAlignedNonNullPtr(snode)) {
            const std::uint32_t nodeAttr = CRefAt<std::uint32_t>(snode, kOffNodeObjAttr);
            if ((nodeAttr & 0x02U) != 0U && (nodeAttr & 0x01U) == 0U) {
                continue;
            }
            if ((nodeAttr & 0x30U) != 0U && (nodeAttr & 0x03U) == 0U) {
                continue;
            }
        }
        // On monsters, skip cCollNodeEm IGNORE_HIT (0x80) giant invisible sensor/lock-on spheres.
        if (isMonster) {
            void* resCollNode = CRefAt<void*>(node, kOffCollNodeResCollNode);
            if (IsAlignedNonNullPtr(resCollNode)) {
                void* const* resVft = CRefAt<void* const*>(resCollNode, 0U);
                if (IsAlignedNonNullPtr(resVft) && resVft[4] != nullptr) {
                    const void* dti = reinterpret_cast<FnGetDti_t>(resVft[4])(resCollNode);
                    if (dti == dtiCollNodeEm &&
                        (CRefAt<std::uint32_t>(resCollNode, kOffCollEmAttr) & 0x80U) != 0U) {
                        continue;
                    }
                }
            }
        }

        const std::uint32_t rawGeoms = CRefAt<std::uint32_t>(node, kOffCollNodeGeomCount);
        void* const* geomArr = CRefAt<void* const*>(node, kOffCollNodeGeomArray);
        const std::uint32_t geomCount = (IsAlignedNonNullPtr(geomArr) && rawGeoms > 0U)
            ? ((rawGeoms < 64U) ? rawGeoms : 64U)
            : 0U;

        for (std::uint32_t gi = 0U; gi < geomCount; ++gi) {
            void* geom = geomArr[gi];
            if (!IsAlignedNonNullPtr(geom) ||
                CRefAt<std::uint8_t>(geom, kOffCollGeomPartActive) == 0U) {
                continue;
            }
            void* shape = CRefAt<void*>(geom, kOffCollGeomShape);
            if (!IsAlignedNonNullPtr(shape)) {
                continue;
            }
            // Canonical MtGeometry type ID at shape + 0x08:
            // 5 = Sphere, 6 = Capsule, 8 = OBB, 9 = Cylinder, 19 = LineSweptSphere.
            const std::int32_t shapeType = CRefAt<std::int32_t>(shape, 0x08U);
            float hitT = 0.0f;
            bool hit = false;
            if (shapeType == 5) {
                ++ioTestedGeoms;
                hit = IntersectRaySphere(
                    ox, oy, oz, dx, dy, dz,
                    CRefAt<float>(shape, 0x20U),
                    CRefAt<float>(shape, 0x24U),
                    CRefAt<float>(shape, 0x28U),
                    CRefAt<float>(shape, 0x2CU),
                    kRayTMin, ioBestT, hitT);
            } else if (shapeType == 6 || shapeType == 9 || shapeType == 19) {
                ++ioTestedGeoms;
                hit = IntersectRayCapsule(
                    ox, oy, oz, dx, dy, dz,
                    CRefAt<float>(shape, 0x20U),
                    CRefAt<float>(shape, 0x24U),
                    CRefAt<float>(shape, 0x28U),
                    CRefAt<float>(shape, 0x30U),
                    CRefAt<float>(shape, 0x34U),
                    CRefAt<float>(shape, 0x38U),
                    CRefAt<float>(shape, 0x40U),
                    kRayTMin, ioBestT, hitT);
            } else if (shapeType == 8) {
                ++ioTestedGeoms;
                hit = IntersectRayObb(
                    ox, oy, oz, dx, dy, dz, shape, kRayTMin, ioBestT, hitT);
            }
            if (hit && hitT < ioBestT) {
                ioBestT         = hitT;
                ioBestUnit      = ownerUnit;
                ioBestIsMonster = isMonster;
            }
        }
    }
}

bool RaycastUnitGroup22Hurtboxes(void* ally,
                                 float ox, float oy, float oz,
                                 float dx, float dy, float dz,
                                 float maxT,
                                 float& outBestT,
                                 void*& outHitUnit,
                                 bool& outIsMonster) {
    outBestT     = maxT;
    outHitUnit   = nullptr;
    outIsMonster = false;
    if (!ally || maxT <= 5.0f) {
        return false;
    }

    __try {
        void* sUnit = ReadGlobalPtr(g_base, kRvaGlobalSMhUnit);
        if (!sUnit) {
            return false;
        }
        void* group = EngineFn<FnSMhUnitGetGroup_t>(g_base, kRvaFnSMhUnitGetGroup)(
            sUnit, kUnitGroupAimTargets);
        if (!group) {
            return false;
        }

        const std::uint32_t rawCount = CRefAt<std::uint32_t>(group, kOffUnitGroupCount);
        void* const* units = CRefAt<void* const*>(group, kOffUnitGroupUnits);
        if (!IsAlignedNonNullPtr(units) || rawCount == 0U) {
            return false;
        }
        const std::uint32_t unitCount = (rawCount < 256U) ? rawCount : 256U;
        auto isEmDead = EngineFn<FnUEnemyIsDead_t>(g_base, kRvaFnUEnemyIsDead);

        // Borrow cpObjCollision::vft[4] (getDti) from Ally's own verified cpObjCollision (+0x6A8)
        // so we can discover cpObjCollision components safely across BOTH uEnemy (+0x6A8) and
        // uGimmick / uGm training pole / barrels (+0x868) via cUnit's component list (+0x78).
        void* cpObjCollGetDti = nullptr;
        if (void* allyColl = CRefAt<void*>(ally, kOffUPlayerObjColl); IsAlignedNonNullPtr(allyColl)) {
            void* const* allyCollVft = CRefAt<void* const*>(allyColl, 0U);
            if (IsAlignedNonNullPtr(allyCollVft)) {
                cpObjCollGetDti = allyCollVft[4];
            }
        }

        constexpr float kRayTMin = 5.0f;
        float bestT = maxT;
        void* bestUnit = nullptr;
        bool bestIsMonster = false;

        for (std::uint32_t ui = 0U; ui < unitCount; ++ui) {
            void* u = units[ui];
            if (!IsAlignedNonNullPtr(u) || u == ally || !IsUnitLive(u)) {
                continue;
            }
            if ((CRefAt<std::uint32_t>(u, 0x14U) & 0x12U) != 0x12U) {
                continue;
            }
            const std::uint64_t tagBit = CRefAt<std::uint64_t>(u, kOffUnitTagBit);
            if ((tagBit & 1ULL) != 0ULL) {
                // Never snap aim onto Host or another player unit.
                continue;
            }
            const bool isMonster = ((tagBit >> 1) & 1ULL) != 0ULL;
            if (isMonster && isEmDead(u) != 0U) {
                continue;
            }

            std::uint32_t testedGeoms = 0U;
            std::uint32_t testedColls = 0U;

            if (cpObjCollGetDti != nullptr) {
                void* comp = CRefAt<void*>(u, 0x78U);
                for (std::uint32_t guard = 0U; guard < 64U && IsAlignedNonNullPtr(comp); ++guard) {
                    void* nextComp = CRefAt<void*>(comp, 0x08U);
                    void* const* compVft = CRefAt<void* const*>(comp, 0U);
                    if (IsAlignedNonNullPtr(compVft) && compVft[4] == cpObjCollGetDti) {
                        ++testedColls;
                        RaycastCpObjCollisionHurtboxes(
                            comp, u, isMonster, ox, oy, oz, dx, dy, dz,
                            kRayTMin, testedGeoms, bestT, bestUnit, bestIsMonster);
                    }
                    comp = nextComp;
                }
            }

            if (testedColls == 0U && isMonster) {
                void* objColl = CRefAt<void*>(u, kOffUPlayerObjColl);
                if (IsAlignedNonNullPtr(objColl)) {
                    void* const* collVft = CRefAt<void* const*>(objColl, 0U);
                    if (cpObjCollGetDti == nullptr ||
                        (IsAlignedNonNullPtr(collVft) && collVft[4] == cpObjCollGetDti)) {
                        RaycastCpObjCollisionHurtboxes(
                            objColl, u, isMonster, ox, oy, oz, dx, dy, dz,
                            kRayTMin, testedGeoms, bestT, bestUnit, bestIsMonster);
                    }
                }
            }

            // Fallback torso sphere for eligible monsters with no active hurtbox geometry.
            if (isMonster && testedGeoms == 0U) {
                float hitT = 0.0f;
                if (IntersectRaySphere(
                        ox, oy, oz, dx, dy, dz,
                        CRefAt<float>(u, kOffUPlayerPos + 0U),
                        CRefAt<float>(u, kOffUPlayerPos + 4U) + 100.0f,
                        CRefAt<float>(u, kOffUPlayerPos + 8U),
                        90.0f, kRayTMin, bestT, hitT)) {
                    bestT         = hitT;
                    bestUnit      = u;
                    bestIsMonster = true;
                }
            }
        }

        if (bestUnit != nullptr) {
            outBestT     = bestT;
            outHitUnit   = bestUnit;
            outIsMonster = bestIsMonster;
            return true;
        }
        return false;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        outBestT     = maxT;
        outHitUnit   = nullptr;
        outIsMonster = false;
        return false;
    }
}

void SynthesizeAllyAimFromInput(void* ally, const AllyFrameInput& in,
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
        g_cfg.enable_engine_aim_raycast.load(std::memory_order_relaxed)) {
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
            g_ally.aim_raycasts.fetch_add(1, std::memory_order_relaxed);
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

void ResetAllyReplayTransientState(void* ctrl, void* ally, void* cmdCtrl) {
    if (!ctrl || !ally || !cmdCtrl || !IsUnitLive(ally)) {
        return;
    }

    ResetAllyInteractQuotas();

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

    // Reset mash/gacha transient accumulators.
    g_ally.prev_mash_vpad_bits  = 0ULL;
    g_ally.prev_mash_lx         = 0.0f;
    g_ally.prev_mash_ly         = 0.0f;
    g_ally.mash_cooldown_frames = 0;
    g_ally.prev_mash_angle      = 0.0f;
    g_ally.has_prev_mash_angle  = false;
    g_ally.mash_wiggle_accum    = 0.0f;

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

    if (HasLiveAllyCamera()) {
        void* camActCtrl = reinterpret_cast<std::uint8_t*>(ctrl) + kOffPlMasterCamCtrl + kOffPlCamCtrlActCtrl;
        const ActionInfoPod camDefaultAct{0, 0};
        EngineFn<FnActionCtrlDoAction_t>(g_base, kRvaFnActionCtrlDoAction)(camActCtrl, &camDefaultAct);
        std::memset(
            reinterpret_cast<std::uint8_t*>(ctrl) + kOffPlMasterCamCtrl + kOffPlCamCtrlMouseStart,
            0, 0x28U);
        if (void* allyCam = g_ally.cam.load(std::memory_order_acquire); allyCam && IsUnitLive(allyCam)) {
            RefAt<float>(allyCam, 0xA78U) = 0.0f;
            RefAt<float>(allyCam, 0xA7CU) = 0.0f;
            RefAt<float>(allyCam, 0xA90U) = 0.0f;
            RefAt<float>(allyCam, 0xA94U) = 0.0f;
        }
    }
}

void UpdateAllyMashGacha(void* ctrl, void* ally, const AllyFrameInput& in) {
    const std::uint64_t risingButtons = (in.vpad_bits & ~g_ally.prev_mash_vpad_bits);
    const float dotStick = in.lx * g_ally.prev_mash_lx + in.ly * g_ally.prev_mash_ly;
    const float stickMag = std::sqrt(in.lx * in.lx + in.ly * in.ly);

    bool stickWiggle = false;
    if (stickMag > 0.35f) {
        constexpr float kPi = 3.14159265358979323846f;
        const float ang = std::atan2(in.ly, in.lx);
        if (g_ally.has_prev_mash_angle) {
            float dAng = std::fabs(ang - g_ally.prev_mash_angle);
            if (dAng > kPi) {
                dAng = 2.0f * kPi - dAng;
            }
            g_ally.mash_wiggle_accum += dAng;
            if (g_ally.mash_wiggle_accum >= 1.2f) {
                stickWiggle = true;
                g_ally.mash_wiggle_accum = std::fmod(g_ally.mash_wiggle_accum, 1.2f);
            }
        }
        g_ally.prev_mash_angle = ang;
        g_ally.has_prev_mash_angle = true;
    } else if (stickMag < 0.20f) {
        g_ally.has_prev_mash_angle = false;
    }

    const bool mashPulse = in.mash_trigger || (risingButtons != 0ULL) || (dotStick < -0.25f) || stickWiggle;

    g_ally.prev_mash_vpad_bits = in.vpad_bits;
    g_ally.prev_mash_lx        = in.lx;
    g_ally.prev_mash_ly        = in.ly;

    const bool isStun1 = (EngineFn<FnUPlayerU8U32_t>(g_base, kRvaFnUPlayerIsStunned1)(ally, 0U) != 0U);
    const bool isStun2 = !isStun1 &&
        (EngineFn<FnUPlayerU8U32_t>(g_base, kRvaFnUPlayerIsStunned2)(ally, 0U) != 0U);
    const bool isBoundOrMounted =
        (EngineFn<FnUPlayerU8U32_t>(g_base, kRvaFnUPlayerIsBoundOrMounted)(ally, 0U) != 0U);

    if (isStun1 || isStun2 || isBoundOrMounted) {
        if (mashPulse) {
            g_ally.mash_cooldown_frames = 14;
        } else if (g_ally.mash_cooldown_frames > 0) {
            --g_ally.mash_cooldown_frames;
        }
    } else {
        g_ally.mash_cooldown_frames = 0;
        g_ally.mash_wiggle_accum = 0.0f;
    }

    const bool sustainedActive = (g_ally.mash_cooldown_frames > 0);

    RefAt<std::uint8_t>(ctrl, 0x4B11U) = 0U;
    RefAt<std::uint8_t>(ctrl, 0x4B10U) = 0U;
    if (isStun1 || isStun2) {
        RefAt<std::uint8_t>(ctrl, 0x4B11U) = 1U;
        if (sustainedActive) {
            RefAt<std::uint8_t>(ctrl, 0x4B10U) = 1U;
        }
        if (mashPulse) {
            void* pPlParam = ReadGlobalPtr(g_base, kRvaGlobalPlParam);
            void* dmgCheck = CRefAt<void*>(ally, kOffUPlayerDmgCheck);
            if (pPlParam && dmgCheck) {
                const float reduce = CRefAt<float>(pPlParam, isStun1 ? 0x2714U : 0x2760U);
                EngineFn<FnStaminaDecrease_t>(g_base, kRvaFnDmgCheckReduceStun)(dmgCheck, reduce);
                g_ally.mash_pulses.fetch_add(1, std::memory_order_relaxed);
            }
        }
    }

    RefAt<std::uint8_t>(ctrl, 0x4B39U) = 0U;
    RefAt<std::uint8_t>(ctrl, 0x4B38U) = 0U;
    if (isBoundOrMounted) {
        RefAt<std::uint8_t>(ctrl, 0x4B39U) = 1U;
        if (sustainedActive) {
            RefAt<std::uint8_t>(ctrl, 0x4B38U) = 1U;
        }
        if (mashPulse) {
            g_ally.mash_pulses.fetch_add(1, std::memory_order_relaxed);
        }
    }
}

void UpdateAllyAutoSheathe(void* ctrl, void* ally, void* cmdCtrl, bool enabled) {
    void* sArea = ReadGlobalPtr(g_base, kRvaGlobalSMhArea);
    if (!sArea || CRefAt<std::uint8_t>(sArea, 0xD2EFU) != 0U ||
        CRefAt<std::int32_t>(sArea, kOffSMhAreaAreaId) == kAreaIdTrainingArea) {
        return;
    }
    if (!enabled) {
        RefAt<std::uint8_t>(ctrl, 0x4C80U) = 0U;
        RefAt<float>(ctrl, 0x4C7CU) = 0.0f;
        return;
    }

    const bool eligible =
        CRefAt<std::uint8_t>(ally, kOffUPlayerWpDrawn) != 0U &&
        ((CRefAt<std::uint32_t>(ally, 0x8948U) >> 5) & 1U) != 0U &&
        ((CRefAt<std::uint32_t>(ally, kOffUPlayerSpecialFlags1) >> 3) & 1U) == 0U &&
        EngineFn<FnCmdQuery_t>(g_base, kRvaFnCmdIsAllowedA)(cmdCtrl, 8U) != 0U &&
        EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUPlayerCanAutoSheathe)(ally) != 0U;
    if (eligible) {
        const float nextT = CRefAt<float>(ally, kOffUnitDeltaSec) + CRefAt<float>(ctrl, 0x4C7CU);
        RefAt<float>(ctrl, 0x4C7CU) = nextT;
        void* pPlParam = ReadGlobalPtr(g_base, kRvaGlobalPlParam);
        if (pPlParam && CRefAt<float>(pPlParam, 0x44ECU) <= nextT) {
            RefAt<std::uint8_t>(ctrl, 0x4C80U) = 1U;
        }
    } else {
        RefAt<float>(ctrl, 0x4C7CU) = 0.0f;
    }
}

void ClearCmdAllSlots(void* cmdCtrl, std::uint32_t cmdId) {
    const std::size_t wordOff = static_cast<std::size_t>(cmdId >> 5) * 4U;
    const std::uint32_t mask = ~(1U << (cmdId & 31U));
    constexpr std::size_t kSlotBases[6] = {0x780U, 0x7C0U, 0x7E0U, 0x800U, 0x820U, 0x840U};
    for (std::size_t baseOff : kSlotBases) {
        RefAt<std::uint32_t>(cmdCtrl, baseOff + wordOff) &= mask;
    }
}

void UpdateEdgeCmd(void* cmdCtrl, std::uint32_t cmdId, std::uint32_t btnIdx) {
    const auto* btn = reinterpret_cast<const std::uint8_t*>(cmdCtrl)
                    + kOffCmdCtrlPadButtons + static_cast<std::size_t>(btnIdx) * 0x28U;
    if (CRefAt<std::uint8_t>(btn, 0x0AU) != 0U) {
        EngineFn<FnCmdApplyBuffered_t>(g_base, kRvaFnCmdApplyBuffered1)(cmdCtrl, static_cast<std::int32_t>(cmdId), 0);
    }
    if (CRefAt<std::uint8_t>(btn, 0x23U) != 0U) {
        EngineFn<FnCmdApplyBuffered_t>(g_base, kRvaFnCmdApplyBuffered2)(cmdCtrl, static_cast<std::int32_t>(cmdId), 0);
    }
}

void UpdateHoldCmd(void* cmdCtrl, std::uint32_t cmdId, std::uint32_t btnIdx) {
    const auto* btn = reinterpret_cast<const std::uint8_t*>(cmdCtrl)
                    + kOffCmdCtrlPadButtons + static_cast<std::size_t>(btnIdx) * 0x28U;
    const std::size_t wordOff = 0x780U + static_cast<std::size_t>(cmdId >> 5) * 4U;
    const std::uint32_t bit = (1U << (cmdId & 31U));
    if (CRefAt<std::uint8_t>(btn, 0x22U) != 0U || CRefAt<std::uint8_t>(btn, 0x20U) != 0U) {
        RefAt<std::uint32_t>(cmdCtrl, wordOff) |= bit;
    } else {
        RefAt<std::uint32_t>(cmdCtrl, wordOff) &= ~bit;
    }
}

void IsolateCmdCtrlHostPeripherals(void* ally, void* cmdCtrl,
                                   const std::uint8_t* savedBtnE,
                                   const std::uint8_t* savedRStick,
                                   const AllyFrameInput& in, float dt) {
    // 1. Re-run mCmdRStick cleanly from ally virtual rx/ry without host sMhGUI/save/keyboard pollution.
    void* rStick = reinterpret_cast<std::uint8_t*>(cmdCtrl) + 0x978U;
    if (savedRStick) {
        std::memcpy(rStick, savedRStick, 0x38U);
    }
    RefAt<std::uint8_t>(cmdCtrl, kOffCmdCtrlRStickEn) = 1U;
    RefAt<float>(rStick, 0x18U) = in.rx;
    RefAt<float>(rStick, 0x1CU) = in.ry;
    RefAt<float>(rStick, 0x28U) = 0.0f;
    RefAt<float>(rStick, 0x2CU) = 0.0f;
    void** rStickVft = CRefAt<void**>(rStick, 0U);
    if (rStickVft && rStickVft[5]) {
        reinterpret_cast<FnVoidPtr_t>(rStickVft[5])(rStick);
    }

    // Respect uPlayer+0x8A00 bit 13 gate from cPlayerCommandController::update (0x141230BB0 L367).
    if (((CRefAt<std::uint32_t>(ally, kOffUPlayerSlaveFlags) >> 13) & 1U) != 0U) {
        return;
    }

    const std::uint32_t oldBit4 = CRefAt<std::uint32_t>(cmdCtrl, kOffCmdCtrlBit4);

    // 2. Re-run cPadButton::update (0x1411EDC90) on savedBtnE with vpad bit 0xE so host sMhPad bit 0x16
    //    never suppresses press/release, then drive cmd 0x85 strictly from btnE[0x24] (release edge).
    void* btnE = reinterpret_cast<std::uint8_t*>(cmdCtrl) + kOffCmdCtrlPadButtons + 0x0EU * 0x28U;
    if (savedBtnE) {
        std::memcpy(btnE, savedBtnE, 0x28U);
        RefAt<std::uint8_t>(btnE, 0x08U) = (((in.vpad_bits >> 0x0EU) & 1ULL) != 0ULL) ? 1U : 0U;
        EngineFn<FnPadButtonUpdate_t>(g_base, kRvaFnPadButtonUpdate)(btnE, dt);
    }
    if (CRefAt<std::uint8_t>(btnE, 0x24U) != 0U) {
        EngineFn<FnCmdApplyBuffered_t>(g_base, kRvaFnCmdApplyBuffered1)(cmdCtrl, 0x85, 0);
        EngineFn<FnCmdApplyBuffered_t>(g_base, kRvaFnCmdApplyBuffered2)(cmdCtrl, 0x85, 0);
    } else {
        ClearCmdAllSlots(cmdCtrl, 0x85U);
    }

    // 3. Recompute cmd 0x8E (mBit[4] & 0x4000) purely from ally mPadButtons[0xD].field_0x23.
    void* btnD = reinterpret_cast<std::uint8_t*>(cmdCtrl) + kOffCmdCtrlPadButtons + 0x0DU * 0x28U;
    if (CRefAt<std::uint8_t>(btnD, 0x23U) != 0U) {
        RefAt<std::uint32_t>(cmdCtrl, kOffCmdCtrlBit4) |= 0x4000U;
    } else {
        ClearCmdAllSlots(cmdCtrl, 0x8EU);
    }

    // 4. Re-evaluate cmd 2/3/4/5 if cmd 0x85 (0x20) or cmd 0x8E (0x4000) changed (cf. 0x141230BB0 L916-935).
    const std::uint32_t newBit4 = CRefAt<std::uint32_t>(cmdCtrl, kOffCmdCtrlBit4);
    if (((oldBit4 ^ newBit4) & 0x4020U) != 0U) {
        if ((newBit4 & 0x4020U) == 0U) {
            UpdateEdgeCmd(cmdCtrl, 2U, 0U);
            UpdateHoldCmd(cmdCtrl, 3U, 0U);
            UpdateEdgeCmd(cmdCtrl, 4U, 1U);
            UpdateHoldCmd(cmdCtrl, 5U, 1U);
        } else {
            ClearCmdAllSlots(cmdCtrl, 2U);
            ClearCmdAllSlots(cmdCtrl, 3U);
            ClearCmdAllSlots(cmdCtrl, 4U);
            ClearCmdAllSlots(cmdCtrl, 5U);
        }
    }

    // 5. Protect cmd 0x91 (mBit[4] & 0x20000) from host keyboard key 6 clear (correct float/u8 ABI!).
    EngineFn<FnCmdUpdateButtonCmd_t>(g_base, kRvaFnCmdUpdateButtonCmd)(cmdCtrl, 0x91U, 0x15U, 0.0f, 0U);
}

void UpdateAllyToggleSprintLocal(void* ctrl, void* ally, void* cmdCtrl,
                                 const MhwAllyControlProfile* ctrlProf) {
    // Pure local mirror of PlMaster::toggleSprint (0x1411A9920) honoring MhwAllyControlProfile::dashControl.
    // dashControl == 1 (R1 only) gates L3 cmd 0x89 only; cmd 0x9A still latches ctrl+0x4BA8 = 1.
    bool keepSprintAct = false;
    const std::int32_t curSet = CRefAt<std::int32_t>(ally, kOffUPlayerActionSet);
    const std::int32_t curId  = CRefAt<std::int32_t>(ally, kOffUPlayerActionId);
    if (curSet == 1) {
        if (CRefAt<char>(ally, kOffUPlayerIsHubMode) == 0) {
            const bool flag15 = (((CRefAt<std::uint32_t>(ally, 0x8938U) >> 15) & 1U) != 0U) ||
                                (((CRefAt<std::uint32_t>(ally, 0x8998U) >> 15) & 1U) != 0U);
            if (curId == 4 || curId == 0x14) {
                keepSprintAct = flag15;
            } else if (curId == 8 || curId == 9 || curId == 0x65 ||
                       curId == 0x95 || curId == 0x9B || curId == 0xBB) {
                keepSprintAct = true;
            } else if (curId == 0x26A) {
                void* mc = EngineFn<FnUPlayerGetMotionInput_t>(g_base, kRvaFnUPlayerGetMotionCommon)(ally);
                keepSprintAct = (mc != nullptr && CRefAt<std::int32_t>(mc, 0x108U) == 1);
            }
        } else {
            const bool flag15 = (((CRefAt<std::uint32_t>(ally, 0x8938U) >> 15) & 1U) != 0U) ||
                                (((CRefAt<std::uint32_t>(ally, 0x8998U) >> 15) & 1U) != 0U);
            if (curId == 2) {
                keepSprintAct = flag15;
            } else if (curId == 6) {
                keepSprintAct = true;
            }
        }
    }

    if (CRefAt<std::uint8_t>(ctrl, 0x4BA8U) != 0U) {
        const auto actFlags = reinterpret_cast<std::uintptr_t>(
            EngineFn<FnGetCurrentActionFlags_t>(g_base, kRvaFnGetCurrentActionFlags)(ally, 0U));
        const float lStickMag = CRefAt<float>(cmdCtrl, 0x960U);
        if ((!keepSprintAct && (actFlags & 0x800000ULL) == 0ULL) || lStickMag <= 0.4f) {
            RefAt<std::uint8_t>(ctrl, 0x4BA8U) = 0U;
        }
    }
    auto queryMark = EngineFn<FnCmdQuery_t>(g_base, kRvaFnCmdQueryMark);
    const bool allowL3Toggle = (!ctrlProf || ctrlProf->dashControl != 1U);
    if (queryMark(cmdCtrl, 0x9AU) != 0U || (allowL3Toggle && queryMark(cmdCtrl, 0x89U) != 0U)) {
        RefAt<std::uint8_t>(ctrl, 0x4BA8U) = 1U;
    }
    if (CRefAt<std::uint8_t>(ctrl, 0x4BA8U) != 0U) {
        EngineFn<FnCmdCtrlUpdate_t>(g_base, kRvaFnCmdSet87)(cmdCtrl);
    }
}

void UpdateAllyToggleAimLocal(void* ctrl, void* ally, void* cmdCtrl,
                              const MhwAllyControlProfile* ctrlProf) {
    // Pure local mirror of PlMaster::toggleAim (0x1411A9580) honoring MhwAllyControlProfile
    // meleeAimToggle / rangedAimToggle (0 = Hold only, 1 = Toggle).
    const std::int32_t wpType = EngineFn<FnUPlayerGetWpType_t>(g_base, kRvaFnUPlayerGetWeaponType)(ally);
    if (ctrlProf) {
        const bool isRanged = (wpType >= 11 && wpType <= 13);
        const bool toggleAllowed = isRanged ? (ctrlProf->rangedAimToggle != 0U)
                                            : (ctrlProf->meleeAimToggle != 0U);
        if (!toggleAllowed) {
            RefAt<std::uint8_t>(ctrl, 0x4BA9U) = 0U;
            return;
        }
    }

    bool forceCancel =
        (EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUPlayerIsDead)(ally) != 0U) ||
        (((CRefAt<std::uint32_t>(ally, 0x8940U) >> 1) & 1U) != 0U) ||
        (((CRefAt<std::uint32_t>(ally, 0x8964U) >> 25) & 1U) != 0U);

    if (!forceCancel && CRefAt<std::uint8_t>(ally, kOffUPlayerWpDrawn) != 0U &&
        CRefAt<std::uint8_t>(ctrl, 0x4BA9U) == 1U) {
        const std::int32_t aid    = EngineFn<FnGetCurrentActionSet_t>(g_base, kRvaFnGetCurrentActionId)(ally, 0U);
        switch (wpType) {
            case 1: // SwordAndShield
                switch (aid) {
                    case 0x41: case 0x42: case 0x43: case 0x44:
                    case 0x69: case 0x6B: case 0x7B: case 0x7C:
                        forceCancel = true;
                        break;
                    default: break;
                }
                break;
            case 2: // DualBlades
                if (static_cast<std::uint32_t>(aid - 0x8D) <= 4U) forceCancel = true;
                break;
            case 5: // HuntingHorn
                if (aid == 0x4A) forceCancel = true;
                break;
            case 6: // Lance
                if (aid == 0x54 || aid == 0x9B || static_cast<std::uint32_t>(aid - 0xA2) <= 2U) forceCancel = true;
                break;
            case 7: // Gunlance
                if (aid == 0xA7) forceCancel = true;
                break;
            case 8: // SwitchAxe
                if ((aid >= 0x83 && aid <= 0x84) || static_cast<std::uint32_t>(aid - 0x8A) <= 4U) forceCancel = true;
                break;
            case 9: // ChargeBlade
                if (aid == 0x94) forceCancel = true;
                break;
            case 10: // InsectGlaive
                if (aid == 0x81 || aid == 0x85) forceCancel = true;
                break;
            default:
                break;
        }
    }

    if (forceCancel) {
        RefAt<std::uint8_t>(ctrl, 0x4BA9U) = 0U;
    } else if (EngineFn<FnCmdQuery_t>(g_base, kRvaFnCmdQueryMark)(cmdCtrl, 0x98U) != 0U) {
        RefAt<std::uint8_t>(ctrl, 0x4BA9U) = (CRefAt<std::uint8_t>(ctrl, 0x4BA9U) == 0U) ? 1U : 0U;
    }
    if (CRefAt<std::uint8_t>(ctrl, 0x4BA9U) != 0U) {
        EngineFn<FnCmdCtrlUpdate_t>(g_base, kRvaFnCmdSet83)(cmdCtrl);
    }
}

bool ShouldSetAllyFlag11B(void* ally) {
    // Camera-free mirror of 0x141198470 + 0x141194C10: flag 0x11B is true when NO eligible
    // large monster lies within the forward cone/range (running away -> Superman Dive eligible).
    void* sEnemy   = ReadGlobalPtr(g_base, kRvaGlobalSEnemy);
    void* pPlParam = ReadGlobalPtr(g_base, kRvaGlobalPlParam);
    if (!sEnemy || !pPlParam) return true;

    const float eyeX = CRefAt<float>(ally, kOffUPlayerPos + 0U);
    const float eyeY = CRefAt<float>(ally, kOffUPlayerPos + 4U) + 140.0f;
    const float eyeZ = CRefAt<float>(ally, kOffUPlayerPos + 8U);

    float mdlX = CRefAt<float>(ally, 0x240U);
    float mdlY = CRefAt<float>(ally, 0x244U);
    float mdlZ = CRefAt<float>(ally, 0x248U);
    if (mdlX == 0.0f && mdlY == 0.0f && mdlZ == 0.0f) {
        mdlX = eyeX;
        mdlY = eyeY - 140.0f;
        mdlZ = eyeZ;
    }

    float aimX = CRefAt<float>(ally, kOffUPlayerAimVec3D + 0U);
    float aimY = CRefAt<float>(ally, kOffUPlayerAimVec3D + 4U);
    float aimZ = CRefAt<float>(ally, kOffUPlayerAimVec3D + 8U);
    const float aimLen2 = aimX * aimX + aimY * aimY + aimZ * aimZ;
    if (aimLen2 > 1e-6f) {
        const float inv = 1.0f / std::sqrt(aimLen2);
        aimX *= inv;
        aimY *= inv;
        aimZ *= inv;
    } else {
        aimX = CRefAt<float>(ally, kOffUPlayerForward + 0U);
        aimY = CRefAt<float>(ally, kOffUPlayerForward + 4U);
        aimZ = CRefAt<float>(ally, kOffUPlayerForward + 8U);
        const float fLen2 = aimX * aimX + aimY * aimY + aimZ * aimZ;
        if (fLen2 > 1e-6f) {
            const float inv = 1.0f / std::sqrt(fLen2);
            aimX *= inv;
            aimY *= inv;
            aimZ *= inv;
        }
    }

    auto hasInitParent  = EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUAiEmHasInitParent);
    auto getParent      = EngineFn<FnUAiEmGetParent_t>(g_base, kRvaFnUAiEmGetParent);
    auto getParentId    = EngineFn<FnUAiEmGetParentId_t>(g_base, kRvaFnUAiEmGetParentId);
    auto isLargeMonster = EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUAiEmIsLargeMonster);
    auto isEmDead       = EngineFn<FnUEnemyIsDead_t>(g_base, kRvaFnUEnemyIsDead);
    auto getMonsterId   = EngineFn<FnMonsterGetId_t>(g_base, kRvaFnMonsterGetId);
    auto is11BMonster   = EngineFn<FnIsFlag11BMonster_t>(g_base, kRvaFnIsFlag11BMonster);

    auto** aiList = reinterpret_cast<void**>(reinterpret_cast<std::uint8_t*>(sEnemy) + kOffSEnemyAiList);
    constexpr float kDegToRad = 0.0174532924f;
    constexpr float kFltEps   = 1.1920929e-7f;

    for (std::size_t i = 0; i < kMaxSEnemyAiSlots; ++i) {
        void* ai = aiList[i];
        if (!ai || !IsUnitLive(ai) || hasInitParent(ai) == 0U) continue;
        void* em = getParent(ai);
        if (!em || !IsUnitLive(em) || CRefAt<std::uint8_t>(ai, 0x878U) == 0U) continue;
        const std::uint32_t pid = getParentId(ai);
        if (pid != 0x62U && isLargeMonster(ai) == 0U) continue;
        if (isEmDead(em) != 0U) continue;

        const std::int32_t mId = getMonsterId(em);
        if (mId < 0 || is11BMonster(static_cast<std::uint32_t>(mId)) == 0U) continue;

        const bool is62 = (mId == 0x62);
        const float maxDist   = CRefAt<float>(pPlParam, is62 ? 0x6690U : 0x6684U);
        const float maxAngRad = CRefAt<float>(pPlParam, is62 ? 0x668CU : 0x6680U) * kDegToRad;

        float tx = CRefAt<float>(em, 0x240U);
        float ty = CRefAt<float>(em, 0x244U);
        float tz = CRefAt<float>(em, 0x248U);
        const auto* jMap   = CRefAt<const std::uint8_t*>(em, 0x4B0U);
        const auto* joints = CRefAt<const std::uint8_t*>(em, 0x4A8U);
        if (jMap && jMap[0] != 0xFFU && joints) {
            const auto* j = joints + static_cast<std::size_t>(jMap[0]) * 0xC0U;
            tx = CRefAt<float>(j, 0x50U);
            ty = CRefAt<float>(j, 0x54U);
            tz = CRefAt<float>(j, 0x58U);
        }

        const float vx = tx - eyeX;
        const float vy = ty - eyeY;
        const float vz = tz - eyeZ;
        const float distEye2 = vx * vx + vy * vy + vz * vz;
        if (distEye2 <= kFltEps) {
            return false;
        }
        const float inv = 1.0f / std::sqrt(distEye2);
        const float dot = std::clamp(aimX * (vx * inv) + aimY * (vy * inv) + aimZ * (vz * inv), -1.0f, 1.0f);
        if (std::acos(dot) < maxAngRad) {
            const float dx = tx - mdlX;
            const float dy = is62 ? 0.0f : (ty - mdlY);
            const float dz = tz - mdlZ;
            if (std::sqrt(dx * dx + dy * dy + dz * dz) < maxDist) {
                return false;
            }
        }
    }
    return true;
}

void FanOutWideRangeFromAlly(void* ally) {
    // Mirror PlMaster::wideRangeFanout (0x14119F9D0) + receiver (0x1411B3630) for ally -> host & Palicos,
    // without touching sChat, sQuest, or sMhNetwork.
    if (!ally || !IsUnitLive(ally)) return;
    const std::uint32_t itemId = CRefAt<std::uint32_t>(ally, 0x7C48U);
    if (itemId == 0U) return;

    float radius = 0.0f;
    float mult   = 0.0f;
    EngineFn<FnWideRangeGetParam_t>(g_base, kRvaFnWideRangeGetParam)(ally, itemId, &radius, &mult);
    if (radius <= 0.0f || mult <= 0.0f) return;

    const float r2 = radius * radius;
    const std::int32_t allyArea = CRefAt<std::int32_t>(ally, 0x7890U);
    const float ax = CRefAt<float>(ally, kOffUPlayerPos + 0U);
    const float ay = CRefAt<float>(ally, kOffUPlayerPos + 4U);
    const float az = CRefAt<float>(ally, kOffUPlayerPos + 8U);

    auto checkFlag = EngineFn<FnWideRangeCheckFlag_t>(g_base, kRvaFnWideRangeCheckFlag);
    auto checkArea = EngineFn<FnWideRangeCheckArea_t>(g_base, kRvaFnWideRangeCheckArea);

    // 1. Ally -> Host mainPlayer
    if (void* sPl = ReadGlobalPtr(g_base, kRvaGlobalSPlayer)) {
        void* mainPl = GetHostMainPlayer(sPl);
        if (mainPl && mainPl != ally && IsUnitLive(mainPl) &&
            EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUPlayerIsRiding)(mainPl) == 0U &&
            EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUPlayerIsDead)(mainPl) == 0U) {
            const std::uint8_t sameReq = checkFlag(ally, mainPl, 0x7EU);
            const std::int32_t hostArea = CRefAt<std::int32_t>(mainPl, 0x7890U);
            if (checkArea(allyArea, hostArea, sameReq) != 0U) {
                const float dx = ax - CRefAt<float>(mainPl, kOffUPlayerPos + 0U);
                const float dy = ay - CRefAt<float>(mainPl, kOffUPlayerPos + 4U);
                const float dz = az - CRefAt<float>(mainPl, kOffUPlayerPos + 8U);
                if (dx * dx + dy * dy + dz * dz <= r2) {
                    const std::int32_t allyIdx = EngineFn<FnUPlayerGetIndexInSession_t>(
                        g_base, kRvaFnUPlayerGetIndexInSession)(ally, 0x80U);
                    EngineFn<FnUPlayerUseHealingItem_t>(g_base, kRvaFnUPlayerUseHealingItem)(
                        mainPl, itemId, allyIdx >= 0 ? allyIdx : 0, mult, nullptr);
                    g_ally.wide_range_heals.fetch_add(1, std::memory_order_relaxed);
                }
            }
        }
    }

    // 2. Ally -> Palicos & Tailraiders
    if (void* sOtomo = ReadGlobalPtr(g_base, kRvaGlobalSOtomo)) {
        auto getPalicoAt  = EngineFn<FnSOtomoGetPalicoAt_t>(g_base, kRvaFnSOtomoGetPalicoAt);
        auto getOwner     = EngineFn<FnUOtomoGetOwner_t>(g_base, kRvaFnUOtomoGetOwner);
        auto getOtomoArea = EngineFn<FnUOtomoGetAreaId_t>(g_base, kRvaFnUOtomoGetAreaId);
        auto otomoUseItem = EngineFn<FnUOtomoUseItem_t>(g_base, kRvaFnUOtomoUseItem);
        for (std::uint32_t i = 0; i < 2U; ++i) {
            void* palico = getPalicoAt(sOtomo, i);
            if (!palico || !IsUnitLive(palico)) continue;
            void** ownerSlot = getOwner(palico);
            void* owner = (ownerSlot && *ownerSlot && IsUnitLive(*ownerSlot)) ? *ownerSlot : nullptr;
            const std::uint8_t sameReq = checkFlag(ally, owner, 0x7EU);
            if (checkArea(allyArea, getOtomoArea(palico), sameReq) != 0U) {
                const float dx = ax - CRefAt<float>(palico, kOffUPlayerPos + 0U);
                const float dy = ay - CRefAt<float>(palico, kOffUPlayerPos + 4U);
                const float dz = az - CRefAt<float>(palico, kOffUPlayerPos + 8U);
                if (dx * dx + dy * dy + dz * dz <= r2) {
                    otomoUseItem(palico, itemId, mult);
                }
            }
        }
        EngineFn<FnSOtomoWideRangeTailraider_t>(g_base, kRvaFnSOtomoWideRangeTailraider)(
            sOtomo, itemId, &CRefAt<float>(ally, kOffUPlayerPos), radius, mult);
    }
}

void PostMoveAllyFlagsAndOob(void* ctrl, void* ally) {
    auto setFlag = EngineFn<FnUHumanSetSpecialFlag_t>(g_base, kRvaFnUHumanSetSpecialFlag);
    if (ShouldSetAllyFlag11B(ally)) {
        setFlag(ally, 0x11BU);
    }

    const float t5018 = CRefAt<float>(ctrl, 0x5018U) - CRefAt<float>(ally, kOffUnitDeltaSec);
    if (t5018 > 0.0f) {
        RefAt<float>(ctrl, 0x5018U) = t5018;
        setFlag(ally, 0x11FU);
    } else {
        RefAt<float>(ctrl, 0x5018U) = 0.0f;
    }

    if (CRefAt<std::uint8_t>(ctrl, 0x501DU) != 0U) {
        setFlag(ally, 0x121U);
    }

    if (CRefAt<std::uint8_t>(ctrl, 0x4FB4U) != 0U) {
        RefAt<std::uint8_t>(ctrl, 0x4FB4U) = 0U;
        void** vft = CRefAt<void**>(ally, 0);
        if (vft && vft[0x3A8U / 8U]) {
            EngineFn<FnVoidPtr_t>(0, reinterpret_cast<std::uintptr_t>(vft[0x3A8U / 8U]))(ally);
        }
    }

    bool forceOobTp = false;
    if (0.0f <= CRefAt<float>(ctrl, 0x4FC4U)) {
        bool allowOob = true;
        if (CRefAt<std::int32_t>(ally, kOffUPlayerActionSet) == 1) {
            const std::int32_t aid = CRefAt<std::int32_t>(ally, kOffUPlayerActionId);
            const std::uint32_t uaid = static_cast<std::uint32_t>(aid);
            if ((uaid - 0x2BFU) < 2U || aid == 0x124 ||
                static_cast<std::uint32_t>(aid - 0x140) < 2U || aid == 0x2C2) {
                allowOob = false;
            }
        }
        const float fallThresh = CRefAt<float>(reinterpret_cast<const void*>(g_base), kRvaFloatOobFallSpeed);
        if (fallThresh <= CRefAt<float>(ally, 0x14A4U) || !allowOob) {
            RefAt<std::uint8_t>(ctrl, 0x4FCCU)  = 0U;
            RefAt<std::uint64_t>(ctrl, 0x4FC4U) = 0ULL;
        } else {
            const float waitLim = (CRefAt<std::uint8_t>(ally, 0x13B18U) != 0U)
                ? 0.0f
                : CRefAt<float>(reinterpret_cast<const void*>(g_base), kRvaFloatOobWaitSec);
            const float nextWait = CRefAt<float>(ally, kOffUnitDeltaSec) + CRefAt<float>(ctrl, 0x4FC8U);
            RefAt<float>(ctrl, 0x4FC8U) = nextWait;
            if (waitLim < nextWait) {
                const std::uint8_t st = CRefAt<std::uint8_t>(ctrl, 0x4FCCU);
                if (st == 0U) {
                    if (void* dmgCheck = CRefAt<void*>(ally, kOffUPlayerDmgCheck)) {
                        EngineFn<FnVoidPtr_t>(g_base, kRvaFnDmgCheckOobTrigger)(dmgCheck);
                    }
                    RefAt<float>(ctrl, 0x4FC8U) = 0.0f;
                    RefAt<float>(ctrl, 0x4FC4U) = -1.0f;
                    RefAt<std::uint8_t>(ctrl, 0x4FCCU) = 1U;
                } else if (st == 1U) {
                    forceOobTp = true;
                    RefAt<std::uint8_t>(ctrl, 0x4FCCU)  = 0U;
                    RefAt<std::uint64_t>(ctrl, 0x4FC4U) = 0ULL;
                }
            }
        }
    } else {
        RefAt<float>(ctrl, 0x4FC4U) += CRefAt<float>(ally, kOffUnitDeltaSec);
    }

    const float minY = CRefAt<float>(reinterpret_cast<const void*>(g_base), kRvaFloatOobMinY);
    if (CRefAt<float>(ally, kOffUPlayerPos + 4U) < minY || forceOobTp) {
        const auto* zeroCheck = reinterpret_cast<const float*>(g_base + kRvaFloatOobZeroCheckX);
        const float* tpTarget = &CRefAt<float>(ally, 0x13CA0U);
        float fallbackPos[4] = {};
        if (tpTarget[0] == zeroCheck[0] && tpTarget[1] == zeroCheck[1] && tpTarget[2] == zeroCheck[2]) {
            const auto* fbOff = reinterpret_cast<const float*>(g_base + kRvaFloatOobFallbackX);
            const float scale = CRefAt<float>(reinterpret_cast<const void*>(g_base), kRvaFloatOobStepScale);
            fallbackPos[0] = fbOff[0] * scale + CRefAt<float>(ally, 0x13CB0U);
            fallbackPos[1] = fbOff[1] * scale + CRefAt<float>(ally, 0x13CB4U);
            fallbackPos[2] = fbOff[2] * scale + CRefAt<float>(ally, 0x13CB8U);
            fallbackPos[3] = 0.0f;
            tpTarget = fallbackPos;
        }
        void** vft = CRefAt<void**>(ally, 0);
        if (vft && vft[0x270U / 8U]) {
            using FnOobTp_t = void(__fastcall*)(void*, const float*, std::uint64_t);
            reinterpret_cast<FnOobTp_t>(vft[0x270U / 8U])(ally, tpTarget, 0ULL);
        }
    }
}

void PostMoveAllyMountStamina(void* ally) {
    if (EngineFn<FnUPlayerU8U32_t>(g_base, kRvaFnUPlayerIsMounted)(ally, 0U) == 0U) {
        return;
    }
    EngineFn<FnUHumanSetSpecialFlag_t>(g_base, kRvaFnUHumanSetSpecialFlag)(ally, 0x79U);
    if (((CRefAt<std::uint32_t>(ally, 0x8950U) >> 1) & 1U) != 0U) {
        return;
    }

    void* mountEm = CRefAt<void*>(ally, 0x78E8U);
    if (!mountEm || !IsUnitLive(mountEm)) return;

    const std::int32_t st = EngineFn<FnMountEmGetState_t>(g_base, kRvaFnMountEmGetState)(
        mountEm, CRefAt<std::uint32_t>(ally, 0x7900U));
    if (st != 2 && st != 3) return;

    const std::uint32_t mtype = EngineFn<FnMountEmGetType_t>(g_base, kRvaFnMountEmGetType)(mountEm);
    void* pPlParam = ReadGlobalPtr(g_base, kRvaGlobalPlParam);
    if (mtype == 0xFFFFFFFFU || !pPlParam) return;

    float drain = CRefAt<float>(pPlParam, 0x670U + static_cast<std::size_t>(mtype) * 0x18U);
    if (st == 2) {
        void* actFlags = EngineFn<FnGetCurrentActionFlags_t>(g_base, kRvaFnGetCurrentActionFlags)(ally, 0U);
        if (actFlags &&
            EngineFn<FnCheckActionFlagInList_t>(g_base, kRvaFnCheckActionFlagInList)(
                actFlags, reinterpret_cast<const void*>(g_base + kRvaDataMountActFlags), 3U) != 0U) {
            drain *= CRefAt<float>(pPlParam, 0x360U);
        }
    }
    if (static_cast<std::int32_t>(mtype) < 3) {
        void* statusMgr = CRefAt<void*>(ally, 0x7D20U);
        const float mult = statusMgr
            ? EngineFn<FnStatusMgrMountStamMult_t>(g_base, kRvaFnStatusMgrMountStamMult)(statusMgr)
            : 1.0f;
        drain = mult * drain * CRefAt<float>(ally, kOffUnitDeltaSec);
    }
    if (void* stamMgr = CRefAt<void*>(ally, kOffUPlayerStaminaMgr)) {
        EngineFn<FnStaminaDecrease_t>(g_base, kRvaFnStaminaDecrease)(stamMgr, drain);
    }
}

void PublishAllyTelemetry(void* ctrl, void* ally, void* mainPl, void* mainCtrl,
                          void* cmdCtrl, std::uint64_t vpadBits, float lx, float ly,
                          std::uint8_t camRel, int32_t mode) {
    const std::uint64_t tickNum = g_ally.ally_ticks.fetch_add(1, std::memory_order_relaxed) + 1;
    const int32_t aSet = CRefAt<int32_t>(ally, kOffUPlayerActionSet);
    const int32_t aId  = CRefAt<int32_t>(ally, kOffUPlayerActionId);
    g_ally.last_action_set.store(aSet, std::memory_order_relaxed);
    g_ally.last_action_id.store(aId, std::memory_order_relaxed);

    const bool hasInput = (vpadBits != 0) || (std::fabs(lx) > 0.1f) || (std::fabs(ly) > 0.1f);
    if (hasInput && !g_ally.logged_input_diag.exchange(true, std::memory_order_acq_rel)) {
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
             static_cast<unsigned long long>(g_ally.post_ticks.load(std::memory_order_relaxed)),
             static_cast<unsigned long long>(g_ally.trans_ticks.load(std::memory_order_relaxed)),
             bA4, bA5, bA6, b661, bE44C, tr10, tr10Pl, tr10Cmd, cmdCtrl,
             CRefAt<float>(ally, 0x1510U), CRefAt<float>(ally, 0x1518U));
    }

    g_ally.last_hitstop_state.store(CRefAt<int32_t>(ally, kOffUPlayerHitstopState), std::memory_order_relaxed);
    g_ally.last_pos_x.store(CRefAt<float>(ally, kOffUPlayerPos + 0), std::memory_order_relaxed);
    g_ally.last_pos_y.store(CRefAt<float>(ally, kOffUPlayerPos + 4), std::memory_order_relaxed);
    g_ally.last_pos_z.store(CRefAt<float>(ally, kOffUPlayerPos + 8), std::memory_order_relaxed);
    g_ally.last_vpad_bits.store(vpadBits, std::memory_order_relaxed);
    g_ally.last_vpad_lx.store(lx, std::memory_order_relaxed);
    g_ally.last_vpad_ly.store(ly, std::memory_order_relaxed);
    if (void* hpMgr = CRefAt<void*>(ally, kOffUPlayerHealthMgr)) {
        g_ally.last_max_hp.store(CRefAt<float>(hpMgr, 0x60U), std::memory_order_relaxed);
        g_ally.last_hp.store(CRefAt<float>(hpMgr, 0x64U), std::memory_order_relaxed);
    }
    g_ally.last_flags_8938.store(CRefAt<std::uint32_t>(ally, kOffUPlayerSpecialFlags0), std::memory_order_relaxed);
    g_ally.last_flags_893c.store(CRefAt<std::uint32_t>(ally, kOffUPlayerSpecialFlags1), std::memory_order_relaxed);
    {
        const auto* slHolder = reinterpret_cast<const std::uint8_t*>(ally) + kOffUPlayerSlingerHolder;
        const std::uint32_t slId = CRefAt<std::uint32_t>(slHolder, 0x3F8U);
        const std::uint32_t slCnt = (slId < 0x1EU)
            ? CRefAt<std::uint32_t>(slHolder, 0x10U + static_cast<std::size_t>(slId) * 0x18U)
            : 0U;
        g_ally.last_slinger_id.store(slId, std::memory_order_relaxed);
        g_ally.last_slinger_cnt.store(slCnt, std::memory_order_relaxed);
    }
}

void SyncAllyIndependentCombatState(void* ally) {
    // P0.4: Derive Ally's combat aggro independently from uEnemy::mCombatManager (0x12298)
    // and uAiEm::getTarget (0x141BAE000), dispatching synthesized msg 0x16 directly to ally.
    if (!ally || !IsUnitLive(ally)) return;
    if (EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUPlayerIsDead)(ally) != 0U) return;

    void* sEnemy = ReadGlobalPtr(g_base, kRvaGlobalSEnemy);
    if (!sEnemy) return;

    const std::int32_t allyIdx = EngineFn<FnUPlayerGetIndexInSession_t>(
        g_base, kRvaFnUPlayerGetIndexInSession)(ally, 0x80U);

    // 1. Collect currently active uAiEm* entries in ally's mTargetedEmInfo list (+0x129D8).
    void* activeAiEms[64] = {};
    std::size_t activeCount = 0U;
    const std::uint64_t listCnt = std::min<std::uint64_t>(
        CRefAt<std::uint64_t>(ally, kOffUPlayerTargetedEmCount), 64ULL);
    for (std::uint64_t i = 0ULL; i < listCnt; ++i) {
        const auto* entry = reinterpret_cast<const std::uint8_t*>(ally) +
                            kOffUPlayerTargetedEmList + static_cast<std::size_t>(i) * 0x30U;
        void* aiEm = CRefAt<void*>(entry, 0x08U);
        const std::int32_t  curState    = CRefAt<std::int32_t>(entry, 0x20U);
        const std::uint32_t removeStage = CRefAt<std::uint32_t>(entry, 0x2CU);
        const bool isActiveState = ((curState >= 1 && curState <= 3) || curState == 6 || curState == 7);
        if (aiEm && IsUnitLive(aiEm) && removeStage == 0U && isActiveState && activeCount < 64U) {
            activeAiEms[activeCount++] = aiEm;
        }
    }

    auto hasInitParent  = EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUAiEmHasInitParent);
    auto getParent      = EngineFn<FnUAiEmGetParent_t>(g_base, kRvaFnUAiEmGetParent);
    auto isLargeMonster = EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUAiEmIsLargeMonster);
    auto isEmDead       = EngineFn<FnUEnemyIsDead_t>(g_base, kRvaFnUEnemyIsDead);
    auto isInCombat     = EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUAiEmIsInCombat);
    auto getTarget      = EngineFn<FnUAiEmGetTarget_t>(g_base, kRvaFnUAiEmGetTarget);

    struct MsgCombatState16 {
        void*        vft;
        void*        ai_em_1;
        void*        ai_em_2;
        std::int32_t state;
        std::int32_t pad;
    };

    auto containsPtr = [](void* const* arr, std::size_t n, void* p) -> bool {
        for (std::size_t i = 0U; i < n; ++i) {
            if (arr[i] == p) return true;
        }
        return false;
    };

    // 2. Scan live large monsters and determine which ones are actively engaged with Ally.
    void* engagedAiEms[64] = {};
    std::size_t engagedCount = 0U;
    auto** aiList = reinterpret_cast<void**>(reinterpret_cast<std::uint8_t*>(sEnemy) + kOffSEnemyAiList);

    for (std::size_t i = 0U; i < kMaxSEnemyAiSlots; ++i) {
        void* ai = aiList[i];
        if (!ai || !IsUnitLive(ai) || hasInitParent(ai) == 0U || isLargeMonster(ai) == 0U) {
            continue;
        }
        void* em = getParent(ai);
        if (!em || !IsUnitLive(em) || isEmDead(em) != 0U) {
            continue;
        }
        if (isInCombat(ai) == 0U) {
            continue;
        }

        bool engaged = (getTarget(ai) == ally);
        if (!engaged && allyIdx >= 0 && allyIdx < 4) {
            const auto* cm = reinterpret_cast<const std::uint8_t*>(em) + kOffUEnemyCombatMgr;
            const auto* slot = cm + kOffCombatMgrTargetList +
                               static_cast<std::size_t>(allyIdx) * kStrideCombatTarget;
            const bool stealth = (CRefAt<std::uint8_t>(slot, 0x40U) != 0U) ||
                                 (CRefAt<std::uint8_t>(slot, 0x41U) != 0U);
            if (!stealth) {
                const float detectThresh = CRefAt<float>(em, kOffUEnemyDetectThreshold);
                const float aggroGauge   = CRefAt<float>(slot, 0x0CU);
                engaged = (CRefAt<std::uint8_t>(slot, 0x08U) != 0U) ||
                          (CRefAt<std::uint8_t>(slot, 0x10U) != 0U) ||
                          (CRefAt<std::uint8_t>(slot, 0x44U) != 0U) ||
                          (detectThresh > 0.0f && aggroGauge >= detectThresh);
            }
        }

        if (engaged && engagedCount < 64U) {
            engagedAiEms[engagedCount++] = ai;
            if (!containsPtr(activeAiEms, activeCount, ai)) {
                MsgCombatState16 m{};
                m.vft     = reinterpret_cast<void*>(g_base + kRvaVftMsgCombatState16);
                m.ai_em_1 = ai;
                m.ai_em_2 = ai;
                m.state   = 1; // Engaged
                InvokeOrigUPlayerOnMessage(ally, &m);
                g_ally.independent_aggro_syncs.fetch_add(1, std::memory_order_relaxed);
            }
        }
    }

    // 3. Disengage any previously tracked live monster that is no longer aggroed on Ally.
    for (std::size_t i = 0U; i < activeCount; ++i) {
        void* ai = activeAiEms[i];
        if (ai && IsUnitLive(ai) && !containsPtr(engagedAiEms, engagedCount, ai)) {
            MsgCombatState16 m{};
            m.vft     = reinterpret_cast<void*>(g_base + kRvaVftMsgCombatState16);
            m.ai_em_1 = ai;
            m.ai_em_2 = ai;
            m.state   = 4; // Disengaged -> marks removeStage = 1
            InvokeOrigUPlayerOnMessage(ally, &m);
            g_ally.independent_aggro_syncs.fetch_add(1, std::memory_order_relaxed);
        }
    }
}

// ---- P1.4 SEH-Guarded POD-Only Observation Capture Helpers (zero C++ dtors inside __try) ----

bool SafeCaptureSelfObsImpl(void* ally, void* ctrl, MhwAllySelfObs* outSelf) {
    if (!ally || !outSelf) return false;
    __try {
        std::memset(outSelf, 0, sizeof(*outSelf));
        outSelf->structSize          = static_cast<std::uint32_t>(sizeof(*outSelf));
        outSelf->weaponType          = -1;
        outSelf->sharpnessLevel      = MHW_ALLY_SHARPNESS_NONE;
        outSelf->equippedMantleIds[0] = -1;
        outSelf->equippedMantleIds[1] = -1;
        outSelf->activeMantleId      = -1;
        outSelf->slingerId           = 0x1EU;
        outSelf->bowgunAmmoSlotIdx   = 0xFFU;
        outSelf->bowActiveCoatingIdx = -1;

        if (!IsUnitLive(ally)) return false;

        std::uint32_t flags = 0U;
        if (EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUPlayerIsDead)(ally) != 0U) {
            flags |= MHW_ALLY_SELF_FLAG_DEAD;
        }
        if (CRefAt<std::uint8_t>(ally, kOffUPlayerWpDrawn) != 0U) {
            flags |= MHW_ALLY_SELF_FLAG_WEAPON_DRAWN;
        }
        if (IsUnitLive(CRefAt<void*>(ally, kOffUPlayerLifeRideEm)) ||
            IsUnitLive(CRefAt<void*>(ally, kOffUPlayerYokuryuUnit))) {
            flags |= MHW_ALLY_SELF_FLAG_WINGDRAKE_RIDING;
        }

        if (void* hpMgr = CRefAt<void*>(ally, kOffUPlayerHealthMgr)) {
            outSelf->maxHp = CRefAt<float>(hpMgr, 0x60U);
            outSelf->hp    = CRefAt<float>(hpMgr, 0x64U);
        }
        if (void* stamMgr = CRefAt<void*>(ally, kOffUPlayerStaminaMgr)) {
            outSelf->stamina           = CRefAt<float>(stamMgr, 0x6CU);
            outSelf->baseMaxStamina    = CRefAt<float>(stamMgr, 0x70U);
            outSelf->runtimeMaxStamina = CRefAt<float>(stamMgr, kOffStamMgrRuntimeMax);
        }

        outSelf->pos[0]     = CRefAt<float>(ally, kOffUPlayerPos + 0U);
        outSelf->pos[1]     = CRefAt<float>(ally, kOffUPlayerPos + 4U);
        outSelf->pos[2]     = CRefAt<float>(ally, kOffUPlayerPos + 8U);
        outSelf->quat[0]    = CRefAt<float>(ally, kOffUPlayerQuat + 0U);
        outSelf->quat[1]    = CRefAt<float>(ally, kOffUPlayerQuat + 4U);
        outSelf->quat[2]    = CRefAt<float>(ally, kOffUPlayerQuat + 8U);
        outSelf->quat[3]    = CRefAt<float>(ally, kOffUPlayerQuat + 12U);
        outSelf->forward[0] = CRefAt<float>(ally, kOffUPlayerForward + 0U);
        outSelf->forward[1] = CRefAt<float>(ally, kOffUPlayerForward + 4U);
        outSelf->forward[2] = CRefAt<float>(ally, kOffUPlayerForward + 8U);

        outSelf->actionSet = CRefAt<std::int32_t>(ally, kOffUPlayerActionSet);
        outSelf->actionId  = CRefAt<std::int32_t>(ally, kOffUPlayerActionId);
        void* actCtrl = reinterpret_cast<std::uint8_t*>(ally) + kOffUPlayerActionCtrl;
        outSelf->actionTimeSec = EngineFn<FnFloatPtr_t>(g_base, kRvaFnActionCtrlGetCurTime)(actCtrl);

        if (void* motion = EngineFn<FnUModelGetMotion_t>(g_base, kRvaFnUModelGetMotion)(ally, 0U)) {
            const float mf  = CRefAt<float>(motion, kOffMotionCurFrame);
            const float mfm = CRefAt<float>(motion, kOffMotionMaxFrame);
            outSelf->motionFrame    = mf;
            outSelf->motionFrameMax = mfm;
            if (mfm > 1e-5f) {
                float nt = mf / mfm;
                if (nt < 0.0f) nt = 0.0f;
                else if (nt > 1.0f) nt = 1.0f;
                outSelf->normalizedTime = nt;
            }
        }

        const std::int32_t wpType = EngineFn<FnUPlayerGetWpType_t>(g_base, kRvaFnUPlayerGetWeaponType)(ally);
        outSelf->weaponType = wpType;

        if (void* wp = CRefAt<void*>(ally, kOffUPlayerCurWeapon); wp && IsUnitLive(wp)) {
            if (wpType >= 0 && wpType <= 10) {
                flags |= MHW_ALLY_SELF_FLAG_SHARPNESS_VALID;
                outSelf->sharpnessCur   = CRefAt<std::int32_t>(wp, kOffUWeaponSharpnessCur);
                outSelf->sharpnessMax   = EngineFn<FnWeaponGetSharpnessMax_t>(g_base, kRvaFnWeaponGetSharpnessMax)(wp);
                outSelf->sharpnessLevel = EngineFn<FnWeaponGetSharpnessLevel_t>(g_base, kRvaFnWeaponGetSharpnessLevel)(wp);
            } else if (wpType == 11) {
                flags |= MHW_ALLY_SELF_FLAG_RANGED_BOW;
                outSelf->bowActiveCoatingIdx      = CRefAt<std::int32_t>(wp, kOffUWpBowActiveCoatingIdx);
                outSelf->bowSelectedCoatingItemId = CRefAt<std::uint32_t>(wp, kOffUWpBowSelectedCoatingItem);
                outSelf->bowChargeLevel           = CRefAt<std::int32_t>(wp, kOffUWpBowChargeLevel);
                outSelf->bowChargeMax             = CRefAt<std::int32_t>(wp, kOffUWpBowChargeMax);
            } else if (wpType == 12 || wpType == 13) {
                flags |= MHW_ALLY_SELF_FLAG_RANGED_BOWGUN;
                outSelf->bowgunAmmoItemId  = CRefAt<std::uint32_t>(wp, kOffUWpGunSelAmmoItemId);
                outSelf->bowgunAmmoSlotIdx = CRefAt<std::uint32_t>(wp, kOffUWpGunCurAmmoIdx);
                if (outSelf->bowgunAmmoSlotIdx < 0x29U) {
                    const std::size_t off = kOffUWpGunAmmoArray +
                        static_cast<std::size_t>(outSelf->bowgunAmmoSlotIdx) * kStrideUWpGunAmmo;
                    outSelf->bowgunMagLoaded    = CRefAt<std::int32_t>(wp, off + 0x08U);
                    outSelf->bowgunPouchReserve = CRefAt<std::int32_t>(wp, off + 0x0CU);
                    outSelf->bowgunMagCapacity  = CRefAt<std::int32_t>(wp, off + 0x10U);
                }
                outSelf->bowgunSpecialActive = CRefAt<std::uint8_t>(wp, kOffUWpGunSpecialLoaded);
                if (wpType == 12) {
                    outSelf->bowgunSpecialType  = CRefAt<std::int32_t>(wp, kOffUWpGunSpecialType);
                    outSelf->bowgunSpecialGauge = CRefAt<float>(wp, kOffUWpGunSpecialGauge);
                    outSelf->bowgunSpecialStock = CRefAt<std::int32_t>(wp, kOffUWpGunSpecialStock);
                } else {
                    outSelf->bowgunSpecialType  = 3; // Wyvernblast
                    outSelf->bowgunSpecialStock = CRefAt<std::int32_t>(wp, kOffUWpLbgWyvernblastStock);
                    outSelf->bowgunSpecialGauge = CRefAt<float>(wp, kOffUWpLbgWyvernblastTimer);
                }
            }
        }

        // Mantles (equipped slots from cPlayerCreateInfo; active timers & cooldowns from PlMaster)
        const auto* ci = reinterpret_cast<const std::uint8_t*>(ally) + kOffUPlayerCreateInfo;
        outSelf->equippedMantleIds[0]  = CRefAt<std::int32_t>(ci, kOffCreateInfoMantleIds + 0U);
        outSelf->equippedMantleIds[1]  = CRefAt<std::int32_t>(ci, kOffCreateInfoMantleIds + 4U);
        outSelf->equippedMantlePlus[0] = CRefAt<std::uint8_t>(ci, kOffCreateInfoMantleIsPlus + 0U);
        outSelf->equippedMantlePlus[1] = CRefAt<std::uint8_t>(ci, kOffCreateInfoMantleIsPlus + 1U);
        if (ctrl) {
            const std::int32_t actM = EngineFn<FnPlMasterGetActiveMantle_t>(g_base, kRvaFnPlMasterGetActiveMantle)(ctrl);
            if (actM >= 0 && actM < 20) {
                const float timer = CRefAt<float>(ctrl, kOffPlMasterMantleTimers + static_cast<std::size_t>(actM) * 4U);
                if (timer > 0.0f) {
                    outSelf->activeMantleId       = actM;
                    outSelf->activeMantleTimer    = timer;
                    outSelf->activeMantleMaxTimer = EngineFn<FnPlMasterGetMantleMaxTime_t>(
                        g_base, kRvaFnPlMasterGetMantleMaxTime)(ctrl, actM);
                }
            }
            for (int s = 0; s < 2; ++s) {
                const std::int32_t mid = outSelf->equippedMantleIds[s];
                if (mid >= 0 && mid < 20) {
                    outSelf->mantleCooldown[s] = CRefAt<float>(
                        ctrl, kOffPlMasterMantleCooldowns + static_cast<std::size_t>(mid) * 4U);
                }
            }
        }

        // Slinger
        const auto* slHolder = reinterpret_cast<const std::uint8_t*>(ally) + kOffUPlayerSlingerHolder;
        const std::uint32_t slId = CRefAt<std::uint32_t>(slHolder, 0x3F8U);
        outSelf->slingerId = slId;
        if (slId < 0x1EU) {
            outSelf->slingerCount = CRefAt<std::uint32_t>(slHolder, 0x10U + static_cast<std::size_t>(slId) * 0x18U);
        }

        // Combat & Special Flags
        outSelf->specialFlags0     = CRefAt<std::uint32_t>(ally, kOffUPlayerSpecialFlags0);
        outSelf->specialFlags1     = CRefAt<std::uint32_t>(ally, kOffUPlayerSpecialFlags1);
        outSelf->combatTargetCount = static_cast<std::uint32_t>(
            CRefAt<std::uint64_t>(ally, kOffUPlayerTargetedEmActiveCount));
        if (outSelf->combatTargetCount > 0U || ((outSelf->specialFlags0 >> 18) & 1U) != 0U) {
            flags |= MHW_ALLY_SELF_FLAG_IN_COMBAT;
        }
        if (((outSelf->specialFlags1 >> 3) & 1U) != 0U) {
            flags |= MHW_ALLY_SELF_FLAG_AIMING;
        }
        outSelf->lastInteractKind = g_ally.last_interact_kind.load(std::memory_order_relaxed);
        outSelf->flags            = flags;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool SafeCaptureMonstersObsImpl(void* ally, MhwAllyMonsterObs* outArr, std::uint32_t* outCount) {
    if (!outArr || !outCount) return false;
    *outCount = 0U;
    if (!ally) return false;

    __try {
        void* sEnemy = ReadGlobalPtr(g_base, kRvaGlobalSEnemy);
        if (!sEnemy || !IsUnitLive(ally)) return true;

        const float ax = CRefAt<float>(ally, kOffUPlayerPos + 0U);
        const float ay = CRefAt<float>(ally, kOffUPlayerPos + 4U);
        const float az = CRefAt<float>(ally, kOffUPlayerPos + 8U);

        auto hasInitParent  = EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUAiEmHasInitParent);
        auto getParent      = EngineFn<FnUAiEmGetParent_t>(g_base, kRvaFnUAiEmGetParent);
        auto isLargeMonster = EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUAiEmIsLargeMonster);
        auto isEmDead       = EngineFn<FnUEnemyIsDead_t>(g_base, kRvaFnUEnemyIsDead);
        auto getCurAction   = EngineFn<FnActionCtrlGetCurAction_t>(g_base, kRvaFnActionCtrlGetCurAction);
        auto getMotion      = EngineFn<FnUModelGetMotion_t>(g_base, kRvaFnUModelGetMotion);
        auto getRider       = EngineFn<FnLifeRideGetRider_t>(g_base, kRvaFnLifeRideGetRider);
        auto isCondActive   = EngineFn<FnUEnemyIsConditionActive_t>(g_base, kRvaFnUEnemyIsConditionActive);

        MhwAllyMonsterObs tmp[32];
        std::uint32_t found = 0U;
        auto** aiList = reinterpret_cast<void**>(reinterpret_cast<std::uint8_t*>(sEnemy) + kOffSEnemyAiList);

        for (std::size_t i = 0U; i < kMaxSEnemyAiSlots && found < 32U; ++i) {
            void* ai = aiList[i];
            if (!ai || !IsUnitLive(ai) || hasInitParent(ai) == 0U || isLargeMonster(ai) == 0U) {
                continue;
            }
            void* em = getParent(ai);
            if (!em || !IsUnitLive(em)) continue;

            // Avoid duplicate parent pointers across AI slots
            const std::uint64_t handle = reinterpret_cast<std::uint64_t>(em);
            bool dup = false;
            for (std::uint32_t k = 0U; k < found; ++k) {
                if (tmp[k].enemyHandle == handle) {
                    dup = true;
                    break;
                }
            }
            if (dup) continue;

            MhwAllyMonsterObs& m = tmp[found];
            std::memset(&m, 0, sizeof(m));
            m.structSize  = static_cast<std::uint32_t>(sizeof(m));
            m.enemyHandle = handle;
            m.monsterId   = CRefAt<std::int32_t>(em, kOffUEnemyMonsterId);
            m.subId       = CRefAt<std::int32_t>(em, kOffUEnemySubId);

            std::uint32_t mFlags = MHW_ALLY_MONSTER_FLAG_LARGE;
            if (void* hpMgr = CRefAt<void*>(em, kOffUEnemyHealthMgr)) {
                m.maxHp = CRefAt<float>(hpMgr, 0x60U);
                m.hp    = CRefAt<float>(hpMgr, 0x64U);
            }
            if (m.hp <= 0.0f || isEmDead(em) != 0U ||
                ((CRefAt<std::uint32_t>(em, kOffUEnemyDeadFlags) >> 10) & 1U) != 0U) {
                mFlags |= MHW_ALLY_MONSTER_FLAG_DEAD;
            }

            m.pos[0]     = CRefAt<float>(em, kOffUPlayerPos + 0U);
            m.pos[1]     = CRefAt<float>(em, kOffUPlayerPos + 4U);
            m.pos[2]     = CRefAt<float>(em, kOffUPlayerPos + 8U);
            m.quat[0]    = CRefAt<float>(em, kOffUPlayerQuat + 0U);
            m.quat[1]    = CRefAt<float>(em, kOffUPlayerQuat + 4U);
            m.quat[2]    = CRefAt<float>(em, kOffUPlayerQuat + 8U);
            m.quat[3]    = CRefAt<float>(em, kOffUPlayerQuat + 12U);
            m.forward[0] = CRefAt<float>(em, kOffUPlayerForward + 0U);
            m.forward[1] = CRefAt<float>(em, kOffUPlayerForward + 4U);
            m.forward[2] = CRefAt<float>(em, kOffUPlayerForward + 8U);

            const float dx = m.pos[0] - ax;
            const float dy = m.pos[1] - ay;
            const float dz = m.pos[2] - az;
            m.distanceToAlly = std::sqrt(dx * dx + dy * dy + dz * dz);

            if (CRefAt<std::int32_t>(em, kOffUEnemyAngryState) == 1) {
                mFlags |= MHW_ALLY_MONSTER_FLAG_ENRAGED;
                const float rem = CRefAt<float>(em, kOffUEnemyAngryDurA) +
                                  CRefAt<float>(em, kOffUEnemyAngryDurB) -
                                  CRefAt<float>(em, kOffUEnemyAngryTimer);
                m.enrageRemainingSec = (rem > 0.0f) ? rem : 0.0f;
            }

            m.actionSet = CRefAt<std::int32_t>(em, kOffUPlayerActionSet);
            m.actionId  = CRefAt<std::int32_t>(em, kOffUPlayerActionId);
            if (void* curAct = getCurAction(reinterpret_cast<std::uint8_t*>(em) + kOffUPlayerActionCtrl)) {
                const std::uint32_t f68 = CRefAt<std::uint32_t>(curAct, 0x68U);
                m.actionFlags68 = f68;
                const bool downed = ((f68 >> 1) & 1U) != 0U;
                if (downed) {
                    mFlags |= MHW_ALLY_MONSTER_FLAG_DOWNED;
                } else if ((f68 & 1U) != 0U) {
                    mFlags |= MHW_ALLY_MONSTER_FLAG_STAGGERED;
                }
                if (((f68 >> 11) & 1U) != 0U) {
                    mFlags |= MHW_ALLY_MONSTER_FLAG_FLYING;
                }
                if (((f68 >> 29) & 1U) != 0U) {
                    mFlags |= MHW_ALLY_MONSTER_FLAG_CAPTURED;
                }
            }
            if (void* motion = getMotion(em, 0U)) {
                m.motionFrame    = CRefAt<float>(motion, kOffMotionCurFrame);
                m.motionFrameMax = CRefAt<float>(motion, kOffMotionMaxFrame);
            }
            if (void* rider = getRider(reinterpret_cast<std::uint8_t*>(em) + kOffUEnemyMountMgr)) {
                if (IsUnitLive(rider)) {
                    mFlags |= MHW_ALLY_MONSTER_FLAG_MOUNTED;
                }
            }

            std::uint32_t condMask = 0U;
            for (std::int32_t c = 0; c < 25; ++c) {
                if (isCondActive(em, c) != 0U) {
                    condMask |= (1U << static_cast<std::uint32_t>(c));
                }
            }
            m.conditionActiveMask = condMask;
            m.flags = mFlags;
            ++found;
        }

        // Insertion-sort ascending by distanceToAlly (POD-only, no STL dtors inside __try).
        for (std::uint32_t i = 1U; i < found; ++i) {
            MhwAllyMonsterObs key = tmp[i];
            std::uint32_t j = i;
            while (j > 0U && tmp[j - 1U].distanceToAlly > key.distanceToAlly) {
                tmp[j] = tmp[j - 1U];
                --j;
            }
            tmp[j] = key;
        }

        const std::uint32_t keep = (found < MHW_ALLY_MAX_MONSTERS) ? found : MHW_ALLY_MAX_MONSTERS;
        for (std::uint32_t i = 0U; i < keep; ++i) {
            outArr[i] = tmp[i];
        }
        *outCount = keep;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        *outCount = 0U;
        return false;
    }
}

void PublishFullAllyObservation(void* ally, void* ctrl, float dt) {
    ++g_obs_frame_seq;
    g_obs_sim_time_sec += std::clamp(dt, 0.0f, 0.1f);

    MhwAllyObservation obs{};
    obs.structSize  = static_cast<std::uint32_t>(sizeof(obs));
    obs.frameSeq    = g_obs_frame_seq;
    obs.simTimeSec  = g_obs_sim_time_sec;
    obs.dtSec       = dt;
    obs.areaId      = GetCurrentAreaId(g_base);
    obs.controlMode = static_cast<std::uint32_t>(g_cfg.mode.load(std::memory_order_relaxed));

    if (!SafeCaptureSelfObsImpl(ally, ctrl, &obs.self)) {
        return;
    }
    SafeCaptureMonstersObsImpl(ally, obs.monsters, &obs.monsterCount);
    obs.valid = 1U;
    PublishAllyObservation(obs);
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

void SyncAllySlingerFromHost(void* ally, void* mainPl) {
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

    const bool hostTypeChanged = (g_ally.prev_host_slinger_id == 0xFFFFFFFFU)
                              || (mainId != g_ally.prev_host_slinger_id);
    g_ally.prev_host_slinger_id  = mainId;
    g_ally.prev_host_slinger_cnt = mainCnt;

    if (g_cfg.enable_scene_interact.load(std::memory_order_relaxed)) {
        // Never overwrite while Ally is mid gather/pickup animation (cButtonMessage slot 1 active).
        if (CRefAt<std::int32_t>(ally, kOffUPlayerBtnMsg + kOffCBtnMsgSlot1State) == 2) {
            return;
        }
        if (g_ally.ally_has_picked_slinger) {
            if (allyId >= 0x1EU || allyCnt == 0U || hostTypeChanged) {
                g_ally.ally_has_picked_slinger = false;
            } else {
                return; // Keep ally's independently picked pod until ally depletes it or host switches pod type.
            }
        }
    } else {
        g_ally.ally_has_picked_slinger = false;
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
    g_ally.last_slinger_id.store(newId, std::memory_order_relaxed);
    g_ally.last_slinger_cnt.store(newCnt, std::memory_order_relaxed);
}

void SyncAllyAimFromHost(void* ally, const void* mainPl, bool useConfiguredOffset) {
    if (!ally || !mainPl) return;
    const float dx = useConfiguredOffset
        ? g_cfg.mirror_offset_x.load(std::memory_order_relaxed)
        : (CRefAt<float>(ally, kOffUPlayerPos + 0) - CRefAt<float>(mainPl, kOffUPlayerPos + 0));
    const float dy = useConfiguredOffset
        ? 0.0f
        : (CRefAt<float>(ally, kOffUPlayerPos + 4) - CRefAt<float>(mainPl, kOffUPlayerPos + 4));
    const float dz = useConfiguredOffset
        ? g_cfg.mirror_offset_z.load(std::memory_order_relaxed)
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

void SyncAllyRangedCursorFromHost(void* ally, void* mainPl) {
    if (!ally || !mainPl || ally == mainPl || !IsUnitLive(ally) || !IsUnitLive(mainPl)) return;
    void* allyWp = CRefAt<void*>(ally, kOffUPlayerCurWeapon);
    void* mainWp = CRefAt<void*>(mainPl, kOffUPlayerCurWeapon);
    if (!allyWp || !mainWp || !IsUnitLive(allyWp) || !IsUnitLive(mainWp)) return;

    auto getWpType = EngineFn<FnUPlayerGetWpType_t>(g_base, kRvaFnUPlayerGetWeaponType);
    const std::int32_t wpType = getWpType(ally);
    if (wpType < 11 || wpType > 13 || getWpType(mainPl) != wpType) return;

    if (wpType == 11) { // Bow (uWp11): +0x23C8 active coating idx (-1..5), +0x23CC cursor coating itemId
        RefAt<std::uint32_t>(allyWp, kOffUWpBowSelectedCoatingItem) =
            CRefAt<std::uint32_t>(mainWp, kOffUWpBowSelectedCoatingItem);
        RefAt<std::int32_t>(allyWp, kOffUWpBowActiveCoatingIdx) =
            CRefAt<std::int32_t>(mainWp, kOffUWpBowActiveCoatingIdx);
        return;
    }

    // HBG / LBG: align selected ammo cursor preMove so same-frame scroll+shoot/reload matches host.
    RefAt<std::uint32_t>(allyWp, 0x27DCU) = CRefAt<std::uint32_t>(mainWp, 0x27DCU);
    if (CRefAt<std::uint8_t>(allyWp, 0x2350U) == CRefAt<std::uint8_t>(mainWp, 0x2350U)) {
        RefAt<std::uint32_t>(allyWp, 0x27C8U) = CRefAt<std::uint32_t>(mainWp, 0x27C8U);
        RefAt<std::uint32_t>(allyWp, 0x27D0U) = CRefAt<std::uint32_t>(mainWp, 0x27D0U);
        const std::uint32_t hostReloadIdx = CRefAt<std::uint32_t>(mainWp, 0x27D4U);
        if (hostReloadIdx != 0xFFU) {
            RefAt<std::uint32_t>(allyWp, 0x27D4U) = hostReloadIdx;
        }
    }
}

void SyncAllyRangedWeaponState(void* ally, void* mainPl, bool mirrorMode,
                               std::uint32_t reqAmmoItemId,
                               std::int32_t reqCoatingCursor,
                               bool isInitialSpawn,
                               std::int8_t reqSpecialAmmo,
                               bool reqCoatingDirectEquip) {
    if (!ally || !IsUnitLive(ally)) return;
    void* allyWp = CRefAt<void*>(ally, kOffUPlayerCurWeapon);
    if (!allyWp || !IsUnitLive(allyWp)) return;

    AllyPouchContextScope pouchScope;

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

void SyncAllyTransformFromHost(void* ally, const void* mainPl) {
    if (!ally || !mainPl) return;
    if (g_cfg.mirror_copy_pos.load(std::memory_order_relaxed)) {
        const float ox = g_cfg.mirror_offset_x.load(std::memory_order_relaxed);
        const float oz = g_cfg.mirror_offset_z.load(std::memory_order_relaxed);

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
    if (g_cfg.mirror_copy_rot.load(std::memory_order_relaxed)) {
        std::memcpy(reinterpret_cast<std::uint8_t*>(ally) + kOffUPlayerQuat,
                    reinterpret_cast<const std::uint8_t*>(mainPl) + kOffUPlayerQuat, 16U);
        std::memcpy(reinterpret_cast<std::uint8_t*>(ally) + kOffUPlayerForward,
                    reinterpret_cast<const std::uint8_t*>(mainPl) + kOffUPlayerForward, 16U);
    }
}

void SyncAllyCombatTargetsFromHost(void* ally, void* mainPl) {
    if (!ally || !mainPl || ally == mainPl || !IsUnitLive(ally) || !IsUnitLive(mainPl)) {
        return;
    }
    if (EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUPlayerIsDead)(ally) != 0U) {
        return;
    }
    const std::uint64_t cnt = std::min<std::uint64_t>(
        CRefAt<std::uint64_t>(mainPl, kOffUPlayerTargetedEmCount), 64ULL);
    if (cnt == 0ULL) {
        return;
    }
    struct MsgCombatState16 {
        void*        vft;
        void*        ai_em_1;
        void*        ai_em_2;
        std::int32_t state;
        std::int32_t pad;
    };
    AllyExecContextScope execScope(true);
    for (std::uint64_t i = 0ULL; i < cnt; ++i) {
        const auto* entry = reinterpret_cast<const std::uint8_t*>(mainPl) +
                            kOffUPlayerTargetedEmList + static_cast<std::size_t>(i) * 0x30U;
        void* aiEm = CRefAt<void*>(entry, 0x08U);
        const std::int32_t state = CRefAt<std::int32_t>(entry, 0x20U);
        if (aiEm && IsUnitLive(aiEm) && ((state >= 1 && state <= 3) || state == 6 || state == 7)) {
            MsgCombatState16 m{};
            m.vft     = reinterpret_cast<void*>(g_base + kRvaVftMsgCombatState16);
            m.ai_em_1 = aiEm;
            m.ai_em_2 = aiEm;
            m.state   = state;
            InvokeOrigUPlayerOnMessage(ally, &m);
        }
    }
}

void TickAllyLocalSimHelpers(void* ally) {
    if (!ally || !IsUnitLive(ally)) return;

    EngineFn<FnVoidPtr_t>(g_base, kRvaFnUPlayerUpdateMaxHp)(ally);

    if (void* wpGauge = CRefAt<void*>(ally, 0xEEB8U)) {
        EngineFn<FnWeaponGaugeUpdate_t>(g_base, kRvaFnWeaponGaugeUpdate)(
            wpGauge, CRefAt<float>(ally, kOffUnitDeltaSec));
    }

    if (CRefAt<char>(ally, kOffUPlayerIsHubMode) == 0 &&
        CRefAt<void*>(ally, kOffUPlayerSlingerEquip) &&
        CRefAt<std::uint32_t>(ally, 0x8208U) < 0x1EU) {
        EngineFn<FnVoidPtr_t>(g_base, kRvaFnSlingerUpdateCap)(
            reinterpret_cast<std::uint8_t*>(ally) + kOffUPlayerSlingerHolder);
    }

    if (void* statusMgr = CRefAt<void*>(ally, 0x7D20U)) {
        // PlMaster::preMove L886-905: sync statusMgr+0x630 tier bits to uPlayer+0x12628/0x1263C before syncPrev.
        const std::uint32_t tier = CRefAt<std::uint32_t>(statusMgr, 0x630U);
        std::uint32_t tierBit = 0x4000U;
        if (tier == 1U) {
            tierBit = 0x8000U;
        } else if (tier == 2U) {
            tierBit = 0x10000U;
        } else if ((tier - 3U) < 2U) {
            tierBit = 0x20000U;
        }
        RefAt<std::uint32_t>(ally, 0x12628U) |= tierBit;
        RefAt<std::uint32_t>(ally, 0x1263CU) |= tierBit;

        EngineFn<FnVoidPtr_t>(g_base, kRvaFnStatusMgrSyncPrev)(statusMgr);
        EngineFn<FnVoidPtr_t>(g_base, kRvaFnStatusMgrTickProlonger)(statusMgr);
    }

    if (CRefAt<std::int32_t>(ally, 0x8208U) == 0xB) {
        auto getId = EngineFn<FnGetCurrentActionSet_t>(g_base, kRvaFnGetCurrentActionId);
        if (getId(ally, 1U) == 0) {
            switch (getId(ally, 0U)) {
                case 0: case 4: case 5: case 6: case 7: case 8:
                case 10: case 11: case 12: case 13: case 14: case 15: case 16:
                case 17: case 18: case 19: case 20: case 21: case 22: case 23: case 24:
                case 0x5E: case 0x5F: case 99: case 100: case 0x65:
                    EngineFn<FnUHumanSetSpecialFlag_t>(g_base, kRvaFnUHumanSetSpecialFlag)(ally, 0xEAU);
                    break;
                default:
                    break;
            }
        }
    }
}

void UpdateAllySlingerAimFlags(void* ctrl, void* ally) {
    void* cmdCtrl = reinterpret_cast<std::uint8_t*>(ctrl) + kOffPlMasterCmdCtrl;
    if (EngineFn<FnCmdQuery_t>(g_base, kRvaFnCmdQueryMark)(cmdCtrl, 0x83U) == 0U) {
        return;
    }
    if (CRefAt<char>(ally, kOffUPlayerIsHubMode) != 0) return;
    if (EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUPlayerIsRiding)(ally) != 0U) return;
    if (EngineFn<FnGetCurrentActionSet_t>(g_base, kRvaFnUPlayerGetActionCat)(ally, 0U) == 0x26) return;
    if (EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUPlayerIsAimBlocked)(ally) != 0U) return;
    if (((CRefAt<std::uint32_t>(ally, 0x8944U) >> 14) & 1U) != 0U) return;
    if (((CRefAt<std::uint32_t>(ally, 0x8950U) >> 12) & 1U) != 0U) {
        RefAt<std::uint8_t>(ctrl, 0x4BA9U) = 0U;
        return;
    }

    void* mc = EngineFn<FnUPlayerGetMotionInput_t>(g_base, kRvaFnUPlayerGetMotionCommon)(ally);
    void* rider = CRefAt<void*>(ally, 0xE350U);
    if (!IsUnitLive(rider)) rider = nullptr;

    const std::uint8_t wpDrawn = CRefAt<std::uint8_t>(ally, kOffUPlayerWpDrawn);
    const std::int32_t wpType  = EngineFn<FnUPlayerGetWpType_t>(g_base, kRvaFnUPlayerGetWeaponType)(ally);
    auto getSet = EngineFn<FnGetCurrentActionSet_t>(g_base, kRvaFnGetCurrentActionSet);
    auto getId  = EngineFn<FnGetCurrentActionSet_t>(g_base, kRvaFnGetCurrentActionId);

    bool allowAim = true;
    if (wpDrawn == 0U) {
        if (wpType == 3 && getSet(ally, 0U) == 3) { // Weapon_LongSword
            const std::uint32_t aid = static_cast<std::uint32_t>(getId(ally, 0U));
            if (aid - 0x62U < 2U) {
                allowAim = false;
            }
        }
    } else if (wpType != 1) { // not SwordAndShield
        bool needBurstGate = false;
        if (wpType == 9) { // ChargeBlade
            if (getSet(ally, 0U) == 3) {
                switch (getId(ally, 0U)) {
                    case 0x46: case 0x47: case 0x4C: case 0x4D: case 0x4E:
                    case 0x4F: case 0x6A: case 0x6D: case 0x94:
                        allowAim = false;
                        break;
                    default:
                        break;
                }
            }
            needBurstGate = true;
        } else if (wpType == 10) { // InsectGlaive
            allowAim = (CRefAt<std::int32_t>(ally, 0x1128U) != 1);
        } else if (static_cast<std::uint32_t>(wpType - 11) > 2U) { // not Bow/HBG/LBG (11..13)
            needBurstGate = true;
        }

        if (needBurstGate) {
            const std::uint32_t f894c = CRefAt<std::uint32_t>(ally, 0x894CU);
            const std::uint32_t f8958 = CRefAt<std::uint32_t>(ally, 0x8958U);
            const std::uint32_t mcF1  = mc ? CRefAt<std::uint32_t>(mc, 0x0CU) : 0U;
            const bool burstWindow =
                (((f894c >> 3) & 1U) != 0U) ||
                (((f894c >> 4) & 1U) != 0U) ||
                (((mcF1  >> 30) & 1U) != 0U) ||
                (((f8958 >> 20) & 1U) != 0U) ||
                (((f8958 >> 21) & 1U) != 0U);
            if (!burstWindow || ((f894c >> 7) & 1U) != 0U) {
                allowAim = false;
            }
        }
    }

    if (getSet(ally, 0U) == 3 && wpType == 7 && getId(ally, 0U) == 0xA7) { // Gunlance
        allowAim = false;
    }

    bool finalAllow = allowAim;
    if (getSet(ally, 0U) == 1) {
        const std::uint32_t aid = static_cast<std::uint32_t>(getId(ally, 0U));
        if (aid - 0x238U < 0x0DU) {
            finalAllow = false;
        }
    }
    if (rider && CRefAt<std::int32_t>(rider, 0x0CU) == 8 &&
        (CRefAt<std::uint8_t>(rider, 0x14U) & 0x12U) == 0x12U) {
        finalAllow = false;
    }

    const std::uint32_t hubSub = CRefAt<std::uint32_t>(ctrl, 0x3388U);
    if (hubSub == 0x13U || hubSub == 0x48U || !finalAllow) {
        if (allowAim) {
            RefAt<std::uint8_t>(ctrl, 0x4BA9U) = 0U;
        }
        return;
    }

    auto setFlag = EngineFn<FnUHumanSetSpecialFlag_t>(g_base, kRvaFnUHumanSetSpecialFlag);
    setFlag(ally, 0x23U);
    // Note: rider==8/(flags&0x12)==0x12 is already guaranteed false by the early return above.
    if (EngineFn<FnUPlayerU8U32_t>(g_base, kRvaFnUPlayerIsAimSpecial24)(ally, 0U) != 0U) {
        setFlag(ally, 0x24U);
    }
    if (CRefAt<std::int32_t>(ally, 0x128F0U) == 2) {
        setFlag(ally, 0x25U);
    }
    if (wpDrawn != 0U && (((CRefAt<std::uint32_t>(ally, 0x8958U) >> 20) & 1U) == 0U)) {
        bool skip24 = false;
        switch (wpType) {
            case 1: { // SwordAndShield
                switch (getId(ally, 0U)) {
                    case 0: case 1: case 2: case 3: case 4: case 6:
                    case 0x29: case 0x5E: case 0x5F: case 0x71: case 0x73:
                        skip24 = true;
                        break;
                    default:
                        break;
                }
                break;
            }
            case 2: { // DualBlades
                void* dlcMgr = ReadGlobalPtr(g_base, kRvaGlobalSDlcMgr);
                if (dlcMgr && EngineFn<FnUPlayerU8U32_t>(g_base, kRvaFnDlcHasFlag)(dlcMgr, 1U) != 0U) {
                    skip24 = true;
                }
                break;
            }
            case 6: // Lance
                if (getId(ally, 0U) == 0x9C) skip24 = true;
                break;
            case 10: // InsectGlaive
                if (CRefAt<std::int32_t>(ally, 0x1128U) == 0) skip24 = true;
                break;
            case 11: case 12: case 13: // Bow / HBG / LBG
                skip24 = true;
                break;
            default:
                break;
        }
        if (!skip24) {
            setFlag(ally, 0x24U);
        }
    }
}

void ResetAllyPlMasterSafe(void* ctrl) {
    if (!ctrl) return;
    RefAt<std::uint32_t>(ctrl, 0x1370U) = 0U;
    RefAt<std::int32_t>(ctrl, 0x1374U)  = -1;
    RefAt<std::uint32_t>(ctrl, 0x1380U) = 0U;
    RefAt<std::uint32_t>(ctrl, 0x1384U) = 0U;
    RefAt<std::int32_t>(ctrl, 0x1388U)  = 0;
    RefAt<std::uint8_t>(ctrl, 0x138CU)  = 0U;
    RefAt<std::uint64_t>(ctrl, 0x49D0U) = 0ULL;
    RefAt<std::uint8_t>(ctrl, 0x49D8U)  = 0xFFU;
    RefAt<std::uint32_t>(ctrl, 0x49E0U) = 0U;
    RefAt<std::uint32_t>(ctrl, 0x4A30U) = 0U;
    RefAt<std::uint8_t>(ctrl, 0x4A45U)  = 1U;
    RefAt<std::uint8_t>(ctrl, 0x4A46U)  = 1U;
    RefAt<std::uint32_t>(ctrl, 0x4A48U) = 0U;
    RefAt<std::uint32_t>(ctrl, 0x4AF4U) = 0U;
    RefAt<std::uint64_t>(ctrl, 0x4AFCU) = 0ULL;
    RefAt<std::uint8_t>(ctrl, 0x4BA8U)  = 0U;
    RefAt<std::uint8_t>(ctrl, 0x4BA9U)  = 0U;
    RefAt<std::uint8_t>(ctrl, 0x4BAAU)  = 0U;
    RefAt<std::uint8_t>(ctrl, 0x4C78U)  = 0U;
    RefAt<std::uint8_t>(ctrl, 0x4C7BU)  = 1U;
    RefAt<std::int32_t>(ctrl, 0x4C84U)  = 0;
    RefAt<std::uint64_t>(ctrl, 0x4EFCU) = 0ULL;
    RefAt<std::uint64_t>(ctrl, 0x4F04U) = 0ULL;
    RefAt<std::uint32_t>(ctrl, 0x4F0CU) = 0U;
    RefAt<std::uint32_t>(ctrl, 0x4F80U) = 0U;
    RefAt<std::uint32_t>(ctrl, 0x4FBCU) = 0U;
    RefAt<std::uint8_t>(ctrl, 0x4FC0U)  = 0U;
    RefAt<std::uint64_t>(ctrl, 0x4FC4U) = 0ULL;
    RefAt<std::uint8_t>(ctrl, 0x4FCCU)  = 0U;
    RefAt<std::uint32_t>(ctrl, 0x4FDCU) = 0U;
    RefAt<std::uint8_t>(ctrl, 0x4FF0U)  = 0U;
    RefAt<std::uint32_t>(ctrl, 0x4FF4U) = 0U;
    RefAt<std::uint8_t>(ctrl, 0x501EU)  = 0U;
    RefAt<float>(ctrl, 0x5EECU)         = 0.0f;
    RefAt<std::uint16_t>(ctrl, 0x5EF4U) = 0U;
    RefAt<std::uint8_t>(ctrl, 0x5EF6U)  = 0U;
    RefAt<std::uint32_t>(ctrl, 0x5EF8U) = 0xFFFFFFFFU;
    RefAt<std::uint8_t>(ctrl, 0x5EFCU)  = 0U;
    RefAt<std::uint8_t>(ctrl, 0x5F10U)  = 0U;
}

void ResetAllyStateSafe(void* pl) {
    // Pure-local subset of uPlayer::resetState (0x142045350): skips Living Quarters mpCamera/0x12608+0x32D8
    // null derefs, sWwiseBgmManager, and sMhCamera singleton leaks.
    if (!pl || !IsUnitLive(pl)) return;

    RefAt<std::uint8_t>(pl, 0x13A10U) = 1U;
    if (void* statusMgr = CRefAt<void*>(pl, kOffUPlayerStatusMgr)) {
        RefAt<std::uint8_t>(statusMgr, kOffStatusMgrFatalisBoost) = 0U;
    }

    void* stamMgr  = CRefAt<void*>(pl, kOffUPlayerStaminaMgr);
    void* pPlParam = ReadGlobalPtr(g_base, kRvaGlobalPlParam);
    const std::int32_t fatalisLvl = EngineFn<FnUPlayerGetSkillParamI32_t>(
        g_base, kRvaFnUPlayerGetSkillParamI32)(pl, kSkillIdFatalisLegend, 1U, 0U);

    float targetMaxStam = 0.0f;
    if (fatalisLvl > 0 && CRefAt<char>(pl, kOffUPlayerIsHubMode) == 0 && pPlParam) {
        if (void* statusMgr = CRefAt<void*>(pl, kOffUPlayerStatusMgr)) {
            RefAt<std::uint8_t>(statusMgr, kOffStatusMgrFatalisBoost) = 1U;
        }
        EngineFn<FnUPlayerSetHp_t>(g_base, kRvaFnUPlayerSetBaseMaxHp)(pl, CRefAt<float>(pPlParam, 0x31CU));
        targetMaxStam = stamMgr ? EngineFn<FnFloatPtr_t>(g_base, kRvaFnStamMgrGetCap)(stamMgr) : 200.0f;
    } else {
        void* sQuest = ReadGlobalPtr(g_base, kRvaGlobalSQuest);
        const bool preserve = (sQuest != nullptr) &&
            (EngineFn<FnUPlayerU8_t>(g_base, kRvaFnSQuestIsPreservingStam)(sQuest) != 0U);
        const float defStam = EngineFn<FnFloatVoid_t>(g_base, kRvaFnGetDefaultBaseStamina)();
        if (!preserve) {
            const float defHp = EngineFn<FnFloatVoid_t>(g_base, kRvaFnGetDefaultBaseHp)();
            EngineFn<FnUPlayerSetHp_t>(g_base, kRvaFnUPlayerSetBaseMaxHp)(pl, defHp);
            targetMaxStam = defStam;
        } else {
            const float curRuntimeMax = stamMgr
                ? EngineFn<FnFloatPtr_t>(g_base, kRvaFnStamMgrGetRuntimeMax)(stamMgr)
                : 0.0f;
            targetMaxStam = std::max(defStam, curRuntimeMax);
        }
    }
    if (stamMgr) {
        EngineFn<FnStaminaDecrease_t>(g_base, kRvaFnStamMgrSetMaxStamina)(stamMgr, targetMaxStam);
    }

    EngineFn<FnVoidPtr_t>(g_base, kRvaFnUPlayerRefreshQuestMotion)(pl);

    RefAt<std::uint8_t>(pl, 0x13A10U)  = 0U;
    RefAt<std::int32_t>(pl, 0x139B8U)  = -1;
    RefAt<std::uint16_t>(pl, 0x13A15U) = 0U;
    RefAt<std::uint8_t>(pl, 0x13A14U)  = 0U;

    EngineFn<FnVoidPtr_t>(g_base, kRvaFnUPlayerUpdateMaxHp)(pl);
    EngineFn<FnUPlayerSetHp_t>(g_base, kRvaFnUPlayerSetHpRatio)(pl, 1.0f);
    if (stamMgr) {
        EngineFn<FnStamMgrResetHunger_t>(g_base, kRvaFnStamMgrResetHunger)(stamMgr, 1.0f, 1U);
        EngineFn<FnStaminaDecrease_t>(g_base, kRvaFnStamMgrSetStamina)(
            stamMgr, CRefAt<float>(stamMgr, kOffStamMgrRuntimeMax));
    }

    RefAt<std::uint32_t>(pl, 0x12620U) &= ~0x2000U;
    RefAt<std::uint32_t>(pl, 0x12634U) &= ~0x2000U;

    if (void* sPl = ReadGlobalPtr(g_base, kRvaGlobalSPlayer)) {
        EngineFn<FnSPlayerMarkSlotReset_t>(g_base, kRvaFnSPlayerMarkSlotReset)(sPl, pl);
    }

    ResetAllyPlMasterSafe(CRefAt<void*>(pl, kOffUPlayerHmCtrl));

    EngineFn<FnVoidPtr_t>(g_base, kRvaFnUPlayerRefreshAreaFlags)(pl);
    if (void* dmgCheck = CRefAt<void*>(pl, kOffUPlayerDmgCheck)) {
        RefAt<std::int32_t>(dmgCheck, 0x6CU) = 0;
    }
    if (IsEffectiveMirrorMode()) {
        if (void* sPl = ReadGlobalPtr(g_base, kRvaGlobalSPlayer)) {
            if (void* mainPl = GetHostMainPlayer(sPl); mainPl && mainPl != pl && IsUnitLive(mainPl)) {
                SyncAllyCombatTargetsFromHost(pl, mainPl);
            }
        }
    }
    g_last_frame_input = AllyFrameInput{};
}

void FanOutWideRangeFromHostToAlly(void* hostCtrl, void* hostPl) {
    // Called after PlMaster::wideRangeFanout (0x14119F9D0) for host mainPlayer -> fan out to ally.
    if (!hostCtrl || !hostPl || !IsUnitLive(hostPl)) return;
    void* ally = g_ally.player.load(std::memory_order_acquire);
    if (!ally || ally == hostPl || !IsUnitLive(ally)) return;
    if (EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUPlayerIsRiding)(ally) != 0U) return;
    if (EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUPlayerIsDead)(ally) != 0U) return;

    const std::uint32_t itemId = CRefAt<std::uint32_t>(hostPl, 0x7C48U);
    if (itemId == 0U) return;

    float radius = 0.0f;
    float mult   = 0.0f;
    EngineFn<FnWideRangeGetParam_t>(g_base, kRvaFnWideRangeGetParam)(hostPl, itemId, &radius, &mult);
    if (radius <= 0.0f || mult <= 0.0f) return;

    const std::uint8_t sameReq = EngineFn<FnWideRangeCheckFlag_t>(g_base, kRvaFnWideRangeCheckFlag)(
        hostPl, ally, 0x7EU);
    const std::int32_t hostArea = CRefAt<std::int32_t>(hostPl, 0x7890U);
    const std::int32_t allyArea = CRefAt<std::int32_t>(ally, 0x7890U);
    if (EngineFn<FnWideRangeCheckArea_t>(g_base, kRvaFnWideRangeCheckArea)(hostArea, allyArea, sameReq) == 0U) {
        return;
    }

    const float dx = CRefAt<float>(hostPl, kOffUPlayerPos + 0U) - CRefAt<float>(ally, kOffUPlayerPos + 0U);
    const float dy = CRefAt<float>(hostPl, kOffUPlayerPos + 4U) - CRefAt<float>(ally, kOffUPlayerPos + 4U);
    const float dz = CRefAt<float>(hostPl, kOffUPlayerPos + 8U) - CRefAt<float>(ally, kOffUPlayerPos + 8U);
    if (dx * dx + dy * dy + dz * dz > radius * radius) return;

    const std::int32_t hostIdx = EngineFn<FnUPlayerGetIndexInSession_t>(
        g_base, kRvaFnUPlayerGetIndexInSession)(hostPl, 0x80U);
    AllyPouchContextScope pouchScope;
    EngineFn<FnUPlayerUseHealingItem_t>(g_base, kRvaFnUPlayerUseHealingItem)(
        ally, itemId, hostIdx >= 0 ? hostIdx : 0, mult, nullptr);
    g_ally.wide_range_heals.fetch_add(1, std::memory_order_relaxed);
}

void HandleAllyConsumeItem(void* ally, std::int32_t count) {
    // Replicate uPlayer::consumeItem (0x141F7BEE0) for ally inside AllyPouchContextScope,
    // raising Wide-Range trigger 0x4000 while skipping sQuest::incItemUsed (0x141B4D920).
    if (!ally || !IsUnitLive(ally)) return;

    std::int32_t casterIdx = 0;
    if ((CRefAt<std::uint8_t>(ally, kOffUnitTagBit) & 1U) != 0U) {
        casterIdx = EngineFn<FnUPlayerGetIndexInSession_t>(
            g_base, kRvaFnUPlayerGetIndexInSession)(ally, 0x80U);
        if (casterIdx < 0) return;
    }

    std::uint32_t effItemId = CRefAt<std::uint32_t>(ally, 0x7C4CU);
    if (effItemId == 0U) {
        effItemId = CRefAt<std::uint32_t>(ally, 0x7C48U);
    }

    AllyPouchContextScope pouchScope;
    std::uint8_t wideEligible = 0U;
    const std::uint8_t used = EngineFn<FnUPlayerUseHealingItem_t>(g_base, kRvaFnUPlayerUseHealingItem)(
        ally, effItemId, casterIdx, 1.0f, &wideEligible);
    RefAt<std::uint32_t>(ally, 0x7C4CU) = 0U;

    if (used != 0U && count > 0) {
        const std::uint32_t baseItemId = CRefAt<std::uint32_t>(ally, 0x7C48U);
        if (baseItemId != 0U) {
            EngineFn<FnUPlayerConsumePouchItem_t>(g_base, kRvaFnUPlayerConsumePouchItem)(
                ally, baseItemId, count);
        }
    }
    if (wideEligible != 0U &&
        EngineFn<FnUPlayerHasSkill_t>(g_base, kRvaFnUPlayerHasSkill)(ally, kSkillIdWideRange) != 0U) {
        RefAt<std::uint32_t>(ally, 0x8948U) |= 0x4000U;
        RefAt<std::uint32_t>(ally, 0x8978U) |= 0x4000U;
    }
}

void DestroyPlMasterWithSTimeGuard(void* ctrl) {
    if (!ctrl) return;
    void** vft = CRefAt<void**>(ctrl, 0);
    if (!vft || !vft[0]) return;
    STimeSuppressGuard guard;
    reinterpret_cast<FnPlMasterDtor_t>(vft[0])(ctrl, 1ULL);
}

bool IsInAllyMove() {
    return tl_in_ally_move;
}

void ClearAllyMoveFlag() {
    tl_in_ally_move = false;
    SetAllyMovePouchFlag(false);
}

bool IsSuppressingSTimeKill() {
    return tl_stime_suppress > 0;
}

bool GetAllyVirtualCamContext(float& outYawRad) {
    if (!tl_use_virtual_cam) {
        return false;
    }
    outYawRad = tl_virtual_cam_yaw;
    return true;
}

void SetOrigPlMasterDtor(void* fn) {
    if (!fn) return; // Never wipe once cached; older despawned units in sMhUnit queue still need it.
    g_orig_plmaster_dtor.store(fn, std::memory_order_release);
}

void SetOrigRequestItemFn(FnRequestItem_t fn) {
    g_orig_request_item.store(fn, std::memory_order_release);
}

void SetOrigRequestGestureFn(FnRequestGesture_t fn) {
    g_orig_request_gesture.store(fn, std::memory_order_release);
}

void* __fastcall Detour_AllyPlMasterDtor(void* ctrl, std::uint64_t flags) {
    if (ctrl) {
        for (std::size_t i = 0; i < kMaxPendingDtors; ++i) {
            if (g_ally.pending_dtors[i].ctrl.load(std::memory_order_acquire) == ctrl) {
                g_ally.pending_dtors[i].ctrl.store(nullptr, std::memory_order_release);
                g_ally.pending_dtors[i].pl.store(nullptr, std::memory_order_release);
            }
        }
    }
    void* origFn = g_orig_plmaster_dtor.load(std::memory_order_acquire);
    if (!origFn) return ctrl;
    STimeSuppressGuard guard;
    return reinterpret_cast<FnPlMasterDtor_t>(origFn)(ctrl, flags);
}

void __fastcall Detour_AllyPlMasterUpdate(void* ctrl) {
    if (!ctrl || g_shutting_down.load(std::memory_order_acquire)) return;

    void* ally = CRefAt<void*>(ctrl, kOffPlMasterPlayerPtr);
    if (!ally || ally != g_ally.player.load(std::memory_order_acquire) || !IsUnitLive(ally)) {
        return;
    }

    AllyPouchContextScope pouchScope;

    EngineFn<FnUHumanSetSpecialFlag_t>(g_base, kRvaFnUHumanSetSpecialFlag)(ally, 0U);

    RefAt<std::uint8_t>(ctrl, 0xDC0U)   = 1U;
    RefAt<std::int32_t>(ctrl, 0x4918U)  = 0; // Suppress sMhGUI toast 0x85 while allowing transition 0x141933830
    RefAt<std::uint8_t>(ctrl, 0x4F8CU)  = 0U;
    RefAt<std::uint8_t>(ctrl, 0x4EF4U)  = 0U;
    RefAt<std::uint8_t>(ctrl, 0x4A46U)  = 1U;
    RefAt<std::uint32_t>(ctrl, 0x49E0U) = 0U;
    RefAt<std::uint32_t>(ctrl, 0x4A10U) = 0U;
    RefAt<std::uint32_t>(ctrl, 0x4A30U) = 0U;
    RefAt<std::uint64_t>(ctrl, 0x4C98U) = 0ULL;
    RefAt<std::uint64_t>(ctrl, 0x4DE0U) = 0ULL;
    RefAt<std::uint64_t>(ctrl, 0x4E08U) = 0ULL;
    RefAt<std::uint64_t>(ctrl, 0x4E60U) = 0ULL;
    RefAt<std::uint64_t>(ctrl, 0x4EA8U) = 0ULL;
    for (std::size_t i = 0; i < 8U; ++i) {
        RefAt<std::uint32_t>(ctrl, 0x4EB0U + i * 4U) &= RefAt<std::uint32_t>(ctrl, 0x4ED0U + i * 4U);
        RefAt<std::uint32_t>(ctrl, 0x4ED0U + i * 4U) = 0U;
    }
    if (void* pEec0 = CRefAt<void*>(ally, kOffUPlayerSlingerEquip)) {
        RefAt<std::uint32_t>(pEec0, 8U) = 0U;
    }

    if (void* stamMgr = CRefAt<void*>(ally, kOffUPlayerStaminaMgr)) {
        void* sQuest = ReadGlobalPtr(g_base, kRvaGlobalSQuest);
        const bool questInfStam = (sQuest != nullptr) &&
            ((CRefAt<std::uint32_t>(sQuest, kOffSQuestIconId) & 0x400U) != 0U);
        const bool isHub    = (CRefAt<char>(ally, kOffUPlayerIsHubMode) != 0);
        const bool isRiding = (EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUPlayerIsRiding)(ally) != 0U);
        const bool inTraining = (GetCurrentAreaId(g_base) == kAreaIdTrainingArea);
        if (questInfStam || isHub || isRiding || CRefAt<std::uint8_t>(ally, 0x561U) != 0U) {
            RefAt<std::uint8_t>(stamMgr, 0x69U) = 0U;
            auto setFlag = EngineFn<FnUHumanSetSpecialFlag_t>(g_base, kRvaFnUHumanSetSpecialFlag);
            setFlag(ally, 0x9CU);
            setFlag(ally, 0x7AU);
            setFlag(ally, 0x9EU);
        } else {
            RefAt<std::uint8_t>(stamMgr, 0x69U) = inTraining ? 0U : 1U;
        }
        if (inTraining) {
            const float maxStam = CRefAt<float>(stamMgr, kOffStamMgrRuntimeMax);
            if (maxStam > 0.0f) RefAt<float>(stamMgr, 0x6CU) = maxStam;
        }
    }

    if (void* dmgCheck = CRefAt<void*>(ally, kOffUPlayerDmgCheck)) {
        const int32_t reactId = CRefAt<int32_t>(dmgCheck, 0x6CU);
        if (reactId != 0 && reactId != g_ally.prev_dmg_react_id) {
            g_ally.dmg_react_count.fetch_add(1, std::memory_order_relaxed);
            g_ally.last_dmg_react_id.store(reactId, std::memory_order_relaxed);
            Logf("[HIT ] Ally damage reaction=%d (flags0=0x%X, act=%d:%d)",
                 reactId, CRefAt<std::uint32_t>(ally, kOffUPlayerSpecialFlags0),
                 CRefAt<int32_t>(ally, kOffUPlayerActionSet), CRefAt<int32_t>(ally, kOffUPlayerActionId));
        }
        g_ally.prev_dmg_react_id = reactId;
    }

    void* sPl = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
    void* mainPl = sPl ? GetHostMainPlayer(sPl) : nullptr;
    if (mainPl && (!IsUnitLive(mainPl) || mainPl == ally)) {
        mainPl = nullptr;
    }
    void* mainCtrl = mainPl ? CRefAt<void*>(mainPl, kOffUPlayerHmCtrl) : nullptr;

    const int32_t reqBit = g_ally.req_pulse_bit.exchange(-1, std::memory_order_acq_rel);
    if (reqBit >= 0 && reqBit < 46) {
        g_ally.active_pulse_bit = reqBit;
        g_ally.active_pulse_rem = std::max<int32_t>(1, g_ally.req_pulse_frames.load(std::memory_order_relaxed));
    }

    const int32_t mode = g_cfg.mode.load(std::memory_order_relaxed);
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

    bool isDead = (EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUPlayerIsDead)(ally) != 0U);
    if (isDead) {
        if (g_cfg.auto_revive.load(std::memory_order_relaxed)) {
            g_ally.dead_elapsed_sec += dt;
            if (g_ally.dead_elapsed_sec >= 3.0f) {
                ReviveAllyInPlace(ctrl, ally, mainPl);
                isDead = (EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUPlayerIsDead)(ally) != 0U);
            }
        }
    } else {
        g_ally.dead_elapsed_sec = 0.0f;
    }

    const bool pulseActive =
        (!isDead && g_ally.active_pulse_rem > 0 &&
         g_ally.active_pulse_bit >= 0 && g_ally.active_pulse_bit < 46);

    AllyInputContext inputCtx{};
    inputCtx.ally         = ally;
    inputCtx.ctrl         = ctrl;
    inputCtx.main_pl      = mainPl;
    inputCtx.main_ctrl    = mainCtrl;
    inputCtx.dt           = timelineDt;
    inputCtx.is_dead      = isDead;
    inputCtx.pulse_active = pulseActive;

    // P1.4: Refresh Ally self-observation right before invoking an external C11 AI/TAS callback.
    if (HasExternalInputProvider()) {
        MhwAllySelfObs freshSelf{};
        if (SafeCaptureSelfObsImpl(ally, ctrl, &freshSelf)) {
            PublishAllySelfObservation(
                freshSelf, g_obs_frame_seq, g_obs_sim_time_sec, dt, GetCurrentAreaId(g_base), mode);
        }
    }

    void* cmdCtrl = reinterpret_cast<std::uint8_t*>(ctrl) + kOffPlMasterCmdCtrl;
    if (ConsumeReplayStartResetRequest()) {
        ResetAllyReplayTransientState(ctrl, ally, cmdCtrl);
    }

    AllyFrameInput in{};
    SampleAllyInput(mode, inputCtx, in);

    if (pulseActive) {
        in.vpad_bits |= (1ULL << static_cast<std::uint32_t>(g_ally.active_pulse_bit));
        --g_ally.active_pulse_rem;
        if (g_ally.active_pulse_rem == 0) {
            g_ally.active_pulse_bit = -1;
        }
    }

    g_last_frame_input = in;

    MhwAllyControlProfile ctrlProf{};
    const MhwAllyControlProfile* ctrlProfPtr = nullptr;
    if (!in.is_mirror && IsAllyControlProfileOverrideEnabled()) {
        GetAllyControlProfile(ctrlProf);
        if (ctrlProf.overrideEnabled != 0U) {
            ctrlProfPtr = &ctrlProf;
        }
    }

    RefAt<std::uint64_t>(ctrl, kOffPlMasterVPadBits)   = in.vpad_bits;
    RefAt<float>(ctrl, kOffPlMasterVPadLStickX)        = in.lx;
    RefAt<float>(ctrl, kOffPlMasterVPadLStickY)        = in.ly;
    RefAt<float>(ctrl, kOffPlMasterVPadRStickX)        = in.rx;
    RefAt<float>(ctrl, kOffPlMasterVPadRStickY)        = in.ry;
    RefAt<std::uint8_t>(ctrl, kOffPlMasterCamRelative) = in.cam_rel;
    RefAt<std::uint8_t>(ctrl, 0x9F1U)                  = in.menu_block_9f1;
    RefAt<std::uint8_t>(ctrl, 0x9F2U)                  = in.allow_ctrl_9f2;
    if (in.is_mirror) {
        RefAt<std::uint8_t>(ctrl, 0x4BAAU) = in.menu_block_4baa;
    } else {
        RefAt<std::uint8_t>(ctrl, 0x4BAAU) = 0U;
    }
    if (in.menu_9f8 != 0U) {
        RefAt<std::uint8_t>(ctrl, 0x9F8U) = in.menu_9f8;
    }

    const bool hasLiveCam = HasLiveAllyCamera();
    RefAt<std::uint8_t>(ally, kOffUPlayerRumbleFlag) = 1U;

    if (in.use_host_aim && mainPl) {
        if (!hasLiveCam) {
            SyncAllyAimFromHost(ally, mainPl, g_cfg.mirror_copy_pos.load(std::memory_order_relaxed));
        }
        SyncAllyRangedCursorFromHost(ally, mainPl);
    }

    SyncAllyHurtbox(ally, g_cfg.enable_hurtbox.load(std::memory_order_relaxed));
    TickAllyLocalSimHelpers(ally);
    if (CRefAt<char>(ally, kOffUPlayerIsHubMode) == 0 &&
        CRefAt<void*>(ally, kOffUPlayerSlingerEquip) != nullptr) {
        EngineFn<FnVoidPtr_t>(g_base, kRvaFnPlMasterSlingerPouchSync)(ctrl);
    }

    // P0.4: Independent combat aggro evaluation in non-mirror modes.
    if (!in.is_mirror && !isDead && g_cfg.enable_independent_aggro.load(std::memory_order_relaxed)) {
        SyncAllyIndependentCombatState(ally);
    }

    // P0.1: Independent virtual-pouch crafting (runs before ranged weapon & item latch so freshly
    // crafted ammo/coatings/potions are immediately usable on the same frame).
    if (!isDead && in.req_craft_count != 0) {
        if (in.req_craft_recipe_id >= 0) {
            g_ally_pouch.CraftByRecipe(
                static_cast<std::uint32_t>(in.req_craft_recipe_id), in.req_craft_count);
        } else if (in.req_craft_result_item_id != 0U) {
            g_ally_pouch.CraftByResultItem(in.req_craft_result_item_id, in.req_craft_count);
        }
    }

    if (!in.is_mirror) {
        SyncAllyRangedWeaponState(ally, nullptr, false,
                                  in.req_ammo_item_id, in.req_coating_cursor, false,
                                  in.req_special_ammo, in.req_coating_direct_equip);
    }

    if (g_cfg.keep_hp_full.load(std::memory_order_relaxed)) {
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
    if (g_ally.pending_mirror_item_frames > 0 && g_ally.pending_mirror_item_id != 0U) {
        const std::uint32_t pendingId = g_ally.pending_mirror_item_id;
        if (!in.is_mirror || isDead || !g_cfg.mirror_sync_items.load(std::memory_order_relaxed) ||
            CRefAt<std::uint32_t>(ctrl, 0x1380U) == pendingId ||
            CRefAt<std::uint32_t>(ctrl, 0x1384U) == pendingId ||
            CRefAt<std::int32_t>(ctrl, 0x1388U) == 1 ||
            CRefAt<std::uint32_t>(ally, 0x7C48U) == pendingId) {
            g_ally.pending_mirror_item_id     = 0U;
            g_ally.pending_mirror_item_frames = 0;
        } else {
            --g_ally.pending_mirror_item_frames;
            RefAt<std::uint8_t>(ctrl, 0x138DU) = g_ally.pending_mirror_item_shortcut;
            InvokeOrigRequestItem(ctrl, pendingId);
            if (g_ally.pending_mirror_item_frames == 0) {
                g_ally.pending_mirror_item_id = 0U;
            }
        }
    }
    LatchRequestedItem(ctrl, ally, cmdCtrl);

    // Protect host sMhGUI ghillie indicator (+0x14779) while ticking ally mantle timers (0x141190B90).
    void* sGuiTimers = ReadGlobalPtr(g_base, kRvaGlobalSMhGui);
    const std::uint8_t savedGhillieGui = sGuiTimers ? CRefAt<std::uint8_t>(sGuiTimers, kOffSMhGuiGhillieFlag) : 0U;
    EngineFn<FnPlMasterUpdateTimers_t>(g_base, kRvaFnPlMasterUpdateTimers)(ctrl);
    if (sGuiTimers) {
        RefAt<std::uint8_t>(sGuiTimers, kOffSMhGuiGhillieFlag) = savedGhillieGui;
    }

    UpdateAllyMashGacha(ctrl, ally, in);

    if (void* wpParam = CRefAt<void*>(ally, kOffUPlayerWpParam)) {
        RefAt<std::uint32_t>(cmdCtrl, 0x9D0U) = CRefAt<std::uint32_t>(wpParam, 0x338U);
        RefAt<std::uint32_t>(cmdCtrl, 0x9D4U) = CRefAt<std::uint32_t>(wpParam, 0x33CU);
        RefAt<std::uint32_t>(cmdCtrl, 0x9D8U) = CRefAt<std::uint32_t>(wpParam, 0x340U);
        RefAt<std::uint32_t>(cmdCtrl, 0x9DCU) = CRefAt<std::uint32_t>(wpParam, 0x344U);
    }

    if (in.sync_pad_buttons_from_host && mainPl && mainCtrl) {
        const float savedAllyDt = RefAt<float>(ally, kOffUnitDeltaSec);
        if (in.use_host_dt) {
            RefAt<float>(ally, kOffUnitDeltaSec) = CRefAt<float>(mainPl, kOffUnitDeltaSec);
        }
        EngineFn<FnCmdCtrlUpdate_t>(g_base, kRvaFnCmdCtrlUpdate)(cmdCtrl);
        RefAt<float>(ally, kOffUnitDeltaSec) = savedAllyDt;
        std::memcpy(reinterpret_cast<std::uint8_t*>(ctrl) + kOffPlMasterPadButtons,
                    reinterpret_cast<const std::uint8_t*>(mainCtrl) + kOffPlMasterPadButtons,
                    kSizePlMasterPadButtons);
    } else {
        std::uint8_t savedBtnE[0x28U] = {};
        std::uint8_t savedRStick[0x38U] = {};
        if (!in.is_mirror) {
            std::memcpy(savedBtnE,
                        reinterpret_cast<const std::uint8_t*>(cmdCtrl) + kOffCmdCtrlPadButtons + 0x0EU * 0x28U,
                        sizeof(savedBtnE));
            std::memcpy(savedRStick,
                        reinterpret_cast<const std::uint8_t*>(cmdCtrl) + 0x978U,
                        sizeof(savedRStick));
        }
        {
            VirtualCamScope vcamScope(
                !in.is_mirror && in.cam_rel != 0U && in.has_virtual_cam &&
                    (HasExternalInputProvider() || !hasLiveCam),
                in.virtual_cam_yaw);
            EngineFn<FnCmdCtrlUpdate_t>(g_base, kRvaFnCmdCtrlUpdate)(cmdCtrl);
        }
        if (!in.is_mirror) {
            IsolateCmdCtrlHostPeripherals(ally, cmdCtrl, savedBtnE, savedRStick, in,
                                          CRefAt<float>(ally, kOffUnitDeltaSec));
        }
    }

    EngineFn<FnPlMasterPostCmd_t>(g_base, kRvaFnPlMasterPostCmd)(ctrl);

    // Mirror 0x1411A7410 L75-77: Bowgun Evade Reload per-frame !cmd 0x74 counter reset.
    if (CRefAt<std::int32_t>(ctrl, 0x4C84U) != 0) {
        const std::int32_t wpType = EngineFn<FnUPlayerGetWpType_t>(g_base, kRvaFnUPlayerGetWeaponType)(ally);
        if ((wpType == 12 || wpType == 13) &&
            EngineFn<FnCmdQuery_t>(g_base, kRvaFnCmdQueryMark)(cmdCtrl, 0x74U) == 0U) {
            RefAt<std::int32_t>(ctrl, 0x4C84U) = 0;
        }
    }

    // Mirror PlMaster::preMove L474-478: sprint-cancel/dash condition bit 3 on uCharacterModel (+0x6158).
    {
        const auto actFlags = reinterpret_cast<std::uintptr_t>(
            EngineFn<FnGetCurrentActionFlags_t>(g_base, kRvaFnGetCurrentActionFlags)(ally, 0U));
        const std::uint64_t sprintMask = CRefAt<std::uint64_t>(
            reinterpret_cast<const void*>(g_base), kRvaDataSprintCancelActFlags);
        if ((actFlags & sprintMask) != 0ULL &&
            EngineFn<FnCanSprintCancel_t>(g_base, kRvaFnCanSprintCancel)(ally, cmdCtrl) != 0U) {
            EngineFn<FnSetCharMdlFlagBit_t>(g_base, kRvaFnSetCharMdlFlagBit)(ally, 3U);
        }
    }

    // Mirror PlMaster::preMove L482: ctrl + 0x137C = cmdQueryMark(cmdCtrl, 7)
    RefAt<std::uint32_t>(ctrl, 0x137CU) =
        (EngineFn<FnCmdQuery_t>(g_base, kRvaFnCmdQueryMark)(cmdCtrl, 7U) != 0U) ? 1U : 0U;

    // In Mirror Mode copy host sprint/aim toggle latches directly BEFORE CmdSet87/83;
    // in non-mirror mode run pure-local toggle logic (zero host keyboard/pad/GUI/save reads).
    if (!isDead && in.is_mirror && mainCtrl && !pulseActive) {
        const std::uint8_t hostSprint = CRefAt<std::uint8_t>(mainCtrl, 0x4BA8U);
        RefAt<std::uint8_t>(ctrl, 0x4BA8U) = hostSprint;
        if (hostSprint != 0U) {
            EngineFn<FnCmdCtrlUpdate_t>(g_base, kRvaFnCmdSet87)(cmdCtrl);
        }
        const std::uint8_t hostAim = CRefAt<std::uint8_t>(mainCtrl, 0x4BA9U);
        RefAt<std::uint8_t>(ctrl, 0x4BA9U) = hostAim;
        if (hostAim != 0U) {
            EngineFn<FnCmdCtrlUpdate_t>(g_base, kRvaFnCmdSet83)(cmdCtrl);
        }
    } else if (!isDead) {
        UpdateAllyToggleSprintLocal(ctrl, ally, cmdCtrl, ctrlProfPtr);
        UpdateAllyToggleAimLocal(ctrl, ally, cmdCtrl, ctrlProfPtr);
    }
    UpdateAllySlingerAimFlags(ctrl, ally);
    if (!hasLiveCam && !(in.use_host_aim && mainPl)) {
        SynthesizeAllyAimFromInput(ally, in, ctrlProfPtr);
    } else if (hasLiveCam && in.has_explicit_aim && !in.has_virtual_cam && !in.use_host_aim) {
        SynthesizeAllyAimFromInput(ally, in, ctrlProfPtr);
    }
    EngineFn<FnPlMasterPostCmd_t>(g_base, kRvaFnPlMasterDashTurn)(ctrl);

    // Mirror PlMaster::preMove L308-332: auto-sheathe runs AFTER cmdCtrl::update & postCmd!
    const bool effectiveAutoSheathe = ctrlProfPtr
        ? (ctrlProfPtr->autoSheathe == 0U)
        : in.auto_sheathe_enabled;
    UpdateAllyAutoSheathe(ctrl, ally, cmdCtrl, effectiveAutoSheathe);

    if (CRefAt<std::uint8_t>(ally, kOffUPlayerWpDrawn) != 0U &&
        ((CRefAt<std::uint32_t>(ally, kOffUPlayerSpecialFlags1) >> 3) & 1U) != 0U &&
        EngineFn<FnCmdQuery_t>(g_base, kRvaFnCmdQueryPeek)(cmdCtrl, 0x83U) != 0U) {
        std::uint8_t reticleOpt = 0U;
        if (ctrlProfPtr) {
            reticleOpt = ctrlProfPtr->slingerAimReticle;
        } else {
            void* sUserData = ReadGlobalPtr(g_base, kRvaGlobalSUserData);
            void* save = sUserData ? EngineFn<FnSUserDataGetSave_t>(g_base, kRvaFnSUserDataGetSave)(sUserData) : nullptr;
            if (save) {
                reticleOpt = CRefAt<std::uint8_t>(save, 0x1403DBU);
            }
        }
        if (reticleOpt == 1U) {
            RefAt<std::uint32_t>(ally, 0x1261CU) |= 0x40U;
            RefAt<std::uint32_t>(ally, 0x12630U) |= 0x40U;
        } else {
            RefAt<std::uint32_t>(ally, 0x12628U) |= 0x1000000U;
            RefAt<std::uint32_t>(ally, 0x1263CU) |= 0x1000000U;
        }
        RefAt<std::uint32_t>(ally, 0x12620U) |= 0x1000000U;
        RefAt<std::uint32_t>(ally, 0x12634U) |= 0x1000000U;
    }

    // Mirror PlMaster::preMove L768-799: decay ctrl+0x5EEC and raise pl+0x12624 bit 16 (no sChat).
    {
        float t5eec = CRefAt<float>(ctrl, 0x5EECU);
        if (t5eec > 0.0f) {
            t5eec -= CRefAt<float>(ally, kOffUnitDeltaSec);
            if (t5eec < 0.0f) {
                t5eec = 0.0f;
                if (CRefAt<std::uint8_t>(ctrl, 0x5EF4U) != 0U) {
                    RefAt<std::uint8_t>(ctrl, 0x5EF4U) = 0U;
                }
            }
            RefAt<float>(ctrl, 0x5EECU) = t5eec;
        }
        if (t5eec <= 0.0f && ((CRefAt<std::uint32_t>(ally, 0x12624U) >> 15) & 1U) != 0U) {
            RefAt<std::uint32_t>(ally, 0x12624U) |= 0x10000U;
            RefAt<std::uint32_t>(ally, 0x12638U) |= 0x10000U;
        }
    }

    DecayAutoSheatheItemQueue(ctrl, ally, cmdCtrl);
    PublishAllyTelemetry(ctrl, ally, mainPl, mainCtrl, cmdCtrl,
                         in.vpad_bits, in.lx, in.ly, in.cam_rel, mode);
    tl_in_ally_move = true;
    SetAllyMovePouchFlag(true);
}

void __fastcall Detour_AllyPlMasterPostMove(void* ctrl) {
    if (!ctrl || g_shutting_down.load(std::memory_order_acquire)) {
        ClearAllyMoveFlag();
        return;
    }
    void* ally = CRefAt<void*>(ctrl, kOffPlMasterPlayerPtr);
    if (!ally || ally != g_ally.player.load(std::memory_order_acquire) || !IsUnitLive(ally)) {
        ClearAllyMoveFlag();
        return;
    }

    AllyPouchContextScope pouchScope;
    g_ally.post_ticks.fetch_add(1, std::memory_order_relaxed);
    EngineFn<FnPlMasterBasePostMove_t>(g_base, kRvaFnPlMasterBasePostMove)(ctrl);

    // Mirror PlMaster::postMove (0x14119A390) L70-76: re-seed condition RNG on first action after reset,
    // then clear queued action-start/end counters (vanilla FUN_1411988F0 without online network packets).
    if (CRefAt<std::uint8_t>(ctrl, 0x4C7BU) != 0U &&
        (CRefAt<std::uint32_t>(ctrl, 0x49E0U) != 0U || CRefAt<std::uint32_t>(ctrl, 0x4A30U) != 0U)) {
        RefAt<std::uint8_t>(ctrl, 0x4C7BU) = 0U;
        EngineFn<FnVoidPtr_t>(g_base, kRvaFnUPlayerReseedCondRng)(ally);
    }
    RefAt<std::uint32_t>(ctrl, 0x49E0U) = 0U;
    RefAt<std::uint32_t>(ctrl, 0x4A10U) = 0U;
    RefAt<std::uint32_t>(ctrl, 0x4A30U) = 0U;
    RefAt<std::uint8_t>(ctrl,  0x50D8U) = 0U;

    // Mirror PlMaster::postMove (0x14119A390) L77-82: rising bit 14 of +0x8948 triggers Wide-Range/Powder fan-out.
    if (((CRefAt<std::uint32_t>(ally, 0x8948U) >> 14) & 1U) != 0U &&
        ((CRefAt<std::uint32_t>(ally, 0x89A8U) >> 14) & 1U) == 0U) {
        FanOutWideRangeFromAlly(ally);
    }

    PostMoveAllyFlagsAndOob(ctrl, ally);
    PostMoveAllyMountStamina(ally);

    // Mirror PlMaster::postMove (0x14119A390) L256-365: clear arr[i][0x34] = 0 WITHOUT zeroing cntOff
    // so RunAllyPostLateMove's TickAllySceneInteract can match ctrl+0x4E10/0x4E68 transitions cleanly
    // right after uHuman::lateMove calls cButtonMessage::resetPerFrame (0x14179F4B0).
    struct TransCacheDesc { std::size_t arrOff; std::size_t cntOff; std::uint64_t maxCap; };
    constexpr TransCacheDesc kCaches[5] = {
        {0x4C88U, 0x4C98U,  2ULL},
        {0x4CA0U, 0x4DE0U, 40ULL},
        {0x4DE8U, 0x4E08U,  4ULL},
        {0x4E10U, 0x4E60U, 10ULL},
        {0x4E68U, 0x4EA8U,  8ULL},
    };
    for (const TransCacheDesc& c : kCaches) {
        const std::uint64_t cnt = std::min<std::uint64_t>(CRefAt<std::uint64_t>(ctrl, c.cntOff), c.maxCap);
        auto** arr = reinterpret_cast<std::uint8_t**>(reinterpret_cast<std::uint8_t*>(ctrl) + c.arrOff);
        for (std::uint64_t i = 0; i < cnt; ++i) {
            if (arr[i]) {
                arr[i][0x34U] = 0U;
            }
        }
    }
    ClearAllyMoveFlag();
}

void __fastcall Detour_AllyPlMasterEndFrame(void* ctrl) {
    // Note: PlMaster::vft[9] (0x141196A80) is actually PlMaster::eventDemoMove (invoked ONLY during
    // Event Demo / Cutscene ticks via uPlayer::vft[+0x58] = 0x1420388D0). Normal gameplay per-frame
    // post-resetPerFrame work runs in RunAllyPostLateMove() via Detour_UPlayerLateMove (0x1420402D0).
    ClearAllyMoveFlag();
    if (!ctrl || g_shutting_down.load(std::memory_order_acquire)) return;
    void* ally = CRefAt<void*>(ctrl, kOffPlMasterPlayerPtr);
    if (!ally || ally != g_ally.player.load(std::memory_order_acquire) || !IsUnitLive(ally)) {
        return;
    }

    AllyPouchContextScope pouchScope;
    EngineFn<FnPlMasterBaseEndFrame_t>(g_base, kRvaFnPlMasterBaseEndFrame)(ctrl);

    // Port PlMaster::eventDemoMove (0x141196A80) save+0x1403E1 option flag & +0x5EEC timer decay
    std::uint8_t targetCamOpt = 0U;
    bool haveTargetCamOpt = false;
    if (!IsEffectiveMirrorMode() && IsAllyControlProfileOverrideEnabled()) {
        MhwAllyControlProfile prof{};
        GetAllyControlProfile(prof);
        if (prof.overrideEnabled != 0U) {
            targetCamOpt = prof.targetCam;
            haveTargetCamOpt = true;
        }
    }
    if (!haveTargetCamOpt) {
        void* sUserData = ReadGlobalPtr(g_base, kRvaGlobalSUserData);
        void* save = sUserData ? EngineFn<FnSUserDataGetSave_t>(g_base, kRvaFnSUserDataGetSave)(sUserData) : nullptr;
        if (save) {
            targetCamOpt = CRefAt<std::uint8_t>(save, 0x1403E1U);
            haveTargetCamOpt = true;
        }
    }
    if (haveTargetCamOpt && static_cast<std::uint8_t>(targetCamOpt - 1U) < 2U) {
        RefAt<std::uint32_t>(ally, 0x12620U) |= 0x800U;
        RefAt<std::uint32_t>(ally, 0x12634U) |= 0x800U;
    }
    const float t5eec = CRefAt<float>(ctrl, 0x5EECU);
    if (t5eec > 0.0f) {
        float nextT = t5eec - CRefAt<float>(ally, kOffUnitDeltaSec);
        if (nextT < 0.0f) nextT = 0.0f;
        RefAt<float>(ctrl, 0x5EECU) = nextT;
    }

    RefAt<std::uint32_t>(ctrl, 0x49E0U) = 0U;
    RefAt<std::uint32_t>(ctrl, 0x4A10U) = 0U;
    RefAt<std::uint32_t>(ctrl, 0x4A30U) = 0U;
    RefAt<std::uint8_t>(ctrl,  0x4A45U) = 0U;
    RefAt<std::uint8_t>(ctrl,  0x4A46U) = 1U;
    RefAt<std::uint32_t>(ctrl, 0x4A48U) = 0U;
    RefAt<std::uint32_t>(ctrl, 0x4A60U) = 0U;
    RefAt<std::uint32_t>(ctrl, 0x4A64U) = 0U;
    RefAt<std::uint8_t>(ctrl,  0x4A68U) = 0U;
    RefAt<std::uint8_t>(ctrl,  0x50D8U) = 0U;
}

void RunAllyPostLateMove(void* ally) {
    // Runs every normal gameplay frame right after uPlayer::lateMove (0x1420402D0) returns:
    // - Both mainPl & ally have finished Pass 1 (uPlayer::move) and ally has finished PlMaster::postMove
    //   AND cButtonMessage::resetPerFrame (0x14179F4B0).
    // - ctrl+0x4E10/0x4E60 & ctrl+0x4E68/0x4EA8 transition caches are still populated, and any slot1/slot4
    //   state armed by TickAllySceneInteract survives directly into next frame's cActionController update.
    ClearAllyMoveFlag();
    if (!ally || g_shutting_down.load(std::memory_order_acquire) || !IsUnitLive(ally)) {
        return;
    }
    if (ally != g_ally.player.load(std::memory_order_acquire)) {
        return;
    }
    void* ctrl = CRefAt<void*>(ally, kOffUPlayerHmCtrl);
    if (!ctrl || ctrl != g_ally.ctrl.load(std::memory_order_acquire)) {
        return;
    }

    AllyPouchContextScope pouchScope;
    const std::uint64_t lateTick = g_ally.late_ticks.fetch_add(1, std::memory_order_relaxed) + 1ULL;
    if (lateTick == 1ULL) {
        Logf("[ALLY] PostLateMove active (pl=%p, ctrl=%p, mirror=%d, sceneInteract=%d, syncSlinger=%d).",
             ally, ctrl, IsEffectiveMirrorMode() ? 1 : 0,
             g_cfg.enable_scene_interact.load(std::memory_order_relaxed) ? 1 : 0,
             g_cfg.mirror_sync_slinger.load(std::memory_order_relaxed) ? 1 : 0);
    }

    // Stage 2.5 / P0.5: run scene-object interaction AFTER 0x14179F4B0 resetPerFrame while ctrl+0x4E10/0x4E68/0x4CA0
    // transition caches are still populated, and BEFORE Mirror transform/slinger sync.
    TickAllySceneInteract(ally, ctrl, &g_last_frame_input);

    // Tick Ally's native cPlCameraController (0x1412A0530) at MoveLine 0x0A post-late phase,
    // matching Host's 0x142047A70 -> 0x1411A9AB0 order BEFORE MoveLine 0x10 uMhCamera::move.
    if (HasLiveAllyCamera()) {
        AllyExecContextScope execScope(true);
        RefAt<std::uint8_t>(ally, kOffUPlayerRumbleFlag) = 1U;
        std::memset(
            reinterpret_cast<std::uint8_t*>(ctrl) + kOffPlMasterCamCtrl + kOffPlCamCtrlMouseStart,
            0, 0x28U);
        EngineFn<FnVoidPtr_t>(g_base, kRvaFnPlCamCtrlMove)(
            reinterpret_cast<std::uint8_t*>(ctrl) + kOffPlMasterCamCtrl);
    }

    // Mirror post-lateMove state alignment after both host & ally complete this frame's move
    if (IsEffectiveMirrorMode()) {
        void* sPl = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
        void* mainPl = sPl ? GetHostMainPlayer(sPl) : nullptr;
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
                SyncAllyTransformFromHost(ally, mainPl);
            }
            if (g_cfg.mirror_sync_slinger.load(std::memory_order_relaxed)) {
                SyncAllySlingerFromHost(ally, mainPl);
            }
            SyncAllyRangedWeaponState(ally, mainPl, true);
        }
    }

    // P1.4: Publish full thread-safe Observation snapshot (self + nearest 8 large monsters) under SEH.
    PublishFullAllyObservation(ally, ctrl, CRefAt<float>(ally, kOffUnitDeltaSec));
}

void __fastcall Detour_AllyPlMasterOnActionStart(void* ctrl, const std::int32_t* action) {
    if (!ctrl || !action || g_shutting_down.load(std::memory_order_acquire)) return;
    void* ally = CRefAt<void*>(ctrl, kOffPlMasterPlayerPtr);
    if (!ally || ally != g_ally.player.load(std::memory_order_acquire) || !IsUnitLive(ally)) {
        return;
    }

    AllyPouchContextScope pouchScope;

    // Port PlMaster::onActionStart (0x1411959A0) L15-27: Assassin's Hood (0x13) removal & target list
    auto getActiveMantle = EngineFn<FnPlMasterGetActiveMantle_t>(g_base, kRvaFnPlMasterGetActiveMantle);
    const bool stealthMask = ((CRefAt<std::uint32_t>(ally, 0x12624U) >> 13) & 1U) == 0U;
    if (CRefAt<std::uint8_t>(ctrl, 0x5EE8U) != 0U && stealthMask) {
        RefAt<std::uint8_t>(ctrl, 0x5EE8U) = 0U;
        if (getActiveMantle(ctrl) == 0x13) {
            EngineFn<FnVoidPtr_t>(g_base, kRvaFnAssassinListClear)(
                reinterpret_cast<std::uint8_t*>(ctrl) + 0x58E0U);
            EngineFn<FnPlMasterRemoveMantle_t>(g_base, kRvaFnPlMasterRemoveMantle)(ctrl, 0x13);
        }
    }
    if (getActiveMantle(ctrl) == 0x13 && stealthMask) {
        EngineFn<FnAssassinListPopulate_t>(g_base, kRvaFnAssassinListPopulate)(
            reinterpret_cast<std::uint8_t*>(ctrl) + 0x58E0U, ally);
    }

    EngineFn<FnPlBaseOnActionStart_t>(g_base, kRvaFnPlBaseOnActionStart)(ctrl, action);

    // Mirror PlMaster::onActionStart (0x1411959A0) L29-42: record action start history & pos/quat.
    const std::uint32_t startIdx = CRefAt<std::uint32_t>(ctrl, 0x49E0U);
    if (startIdx < 3U) {
        RefAt<std::int32_t>(ctrl, 0x4A14U + static_cast<std::size_t>(startIdx) * 8U) = action[0];
        RefAt<std::int32_t>(ctrl, 0x4A18U + static_cast<std::size_t>(startIdx) * 8U) = action[1];
        RefAt<std::uint32_t>(ctrl, 0x49E0U) = startIdx + 1U;
    }
    RefAt<float>(ctrl, 0x49F0U) = CRefAt<float>(ally, kOffUPlayerPos + 0U);
    RefAt<float>(ctrl, 0x49F4U) = CRefAt<float>(ally, kOffUPlayerPos + 4U);
    RefAt<float>(ctrl, 0x49F8U) = CRefAt<float>(ally, kOffUPlayerPos + 8U);
    RefAt<std::uint32_t>(ctrl, 0x49FCU) = 0U;
    std::memcpy(reinterpret_cast<std::uint8_t*>(ctrl) + 0x4A00U,
                reinterpret_cast<const std::uint8_t*>(ally) + kOffUPlayerQuat, 16U);

    // Mirror PlMaster::onActionStart (0x1411959A0) L48..131: category reset & Bowgun Evade Reload counter
    const std::int32_t cat2 = EngineFn<FnGetCurrentActionSet_t>(g_base, kRvaFnUPlayerGetActionCat2)(ally, 0U);
    if (static_cast<std::uint32_t>(cat2 - 2) < 2U) {
        RefAt<std::uint32_t>(ctrl, 0x4C7CU) = 0U;
        RefAt<std::uint8_t>(ctrl, 0x4C80U) = 0U;
    }
    if (CRefAt<std::int32_t>(ctrl, 0x4C84U) != 0) {
        const std::int32_t wpType = EngineFn<FnUPlayerGetWpType_t>(g_base, kRvaFnUPlayerGetWeaponType)(ally);
        if (!IsBowgunEvadeReloadKeepActionStart(wpType, action)) {
            RefAt<std::int32_t>(ctrl, 0x4C84U) = 0;
        }
    }
    RefAt<std::uint8_t>(ctrl, 0x501DU) = 0U;
}

void __fastcall Detour_AllyPlMasterOnActionEnd(void* ctrl, const std::int32_t* action) {
    if (!ctrl || g_shutting_down.load(std::memory_order_acquire)) return;
    void* ally = CRefAt<void*>(ctrl, kOffPlMasterPlayerPtr);
    if (!ally || ally != g_ally.player.load(std::memory_order_acquire) || !IsUnitLive(ally)) {
        return;
    }

    AllyPouchContextScope pouchScope;
    EngineFn<FnPlBaseOnActionEnd_t>(g_base, kRvaFnPlBaseOnActionEnd)(ctrl);

    // Mirror PlMaster::onActionEnd (0x141195F40) L9-12: record action end history.
    if (action) {
        const std::uint32_t endIdx = CRefAt<std::uint32_t>(ctrl, 0x4A30U);
        if (endIdx < 2U) {
            RefAt<std::int32_t>(ctrl, 0x4A34U + static_cast<std::size_t>(endIdx) * 8U) = action[0];
            RefAt<std::int32_t>(ctrl, 0x4A38U + static_cast<std::size_t>(endIdx) * 8U) = action[1];
            RefAt<std::uint32_t>(ctrl, 0x4A30U) = endIdx + 1U;
        }
    }

    // Mirror PlMaster::onActionEnd (0x141195F40) Bowgun Evade Reload counter reset
    if (CRefAt<std::int32_t>(ctrl, 0x4C84U) != 0) {
        const std::int32_t wpType = EngineFn<FnUPlayerGetWpType_t>(g_base, kRvaFnUPlayerGetWeaponType)(ally);
        if (wpType == 12 || wpType == 13) {
            bool keep = false;
            if (action) {
                if (action[0] == 1 && action[1] == 0) {
                    keep = true;
                } else if (action[0] == 3 && static_cast<std::uint32_t>(action[1] - 0x0E) < 2U) {
                    keep = true;
                }
            }
    if (!keep) {
                RefAt<std::int32_t>(ctrl, 0x4C84U) = 0;
            }
        }
    }
}

bool HasLiveAllyCamera() {
    void* ally = g_ally.player.load(std::memory_order_acquire);
    void* cam  = g_ally.cam.load(std::memory_order_acquire);
    return ally && cam && IsUnitLive(ally) && IsUnitLive(cam) &&
           CRefAt<void*>(ally, kOffUPlayerCamera) == cam;
}

void PrepareAllyCameraBeforeMove(void* ally, void* ctrl, void* cam) {
    if (!ally || !ctrl || !cam || !IsUnitLive(ally) || !IsUnitLive(cam)) return;

    if (g_last_frame_input.use_host_aim) {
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
    } else if (g_last_frame_input.has_virtual_cam) {
        constexpr float kRadToDeg = 180.0f / 3.14159265358979323846f;
        float yawDeg = std::fmod(g_last_frame_input.virtual_cam_yaw * kRadToDeg + 180.0f, 360.0f);
        if (yawDeg < 0.0f) yawDeg += 360.0f;
        yawDeg -= 180.0f;
        const float pitchDeg = std::clamp(-g_last_frame_input.virtual_cam_pitch * kRadToDeg, -85.0f, 85.0f);
        if (std::isfinite(yawDeg) && std::isfinite(pitchDeg)) {
            RefAt<std::uint8_t>(cam, kOffUMhCamAutoTerrainPitch) = 0U;
            RefAt<float>(cam, kOffUMhCamForcePitchDeg)           = pitchDeg;
            RefAt<float>(cam, kOffUMhCamForceYawDeg)             = yawDeg;
            RefAt<std::uint8_t>(cam, kOffUMhCamForceReq)         = 1U;
        }
    }
}

void PostAllyCameraMove(void* ally, void* ctrl, void* cam) {
    (void)ctrl;
    if (!ally || !cam || !IsUnitLive(cam)) return;

    const std::uint64_t camTick = g_ally.cam_ticks.fetch_add(1ULL, std::memory_order_relaxed) + 1ULL;
    if (camTick == 1ULL) {
        Logf("[CAM  ] Native Ally uMhCamera::move active (cam=%p, pl=%p, col=%p, pitch=%.1f, yaw=%.1f).",
             cam, ally, CRefAt<void*>(cam, kOffUMhCamObjColl),
             CRefAt<float>(cam, kOffUMhCamPitchDeg),
             CRefAt<float>(cam, kOffUMhCamYawDeg));
    }

    if (g_last_frame_input.has_explicit_aim &&
        !g_last_frame_input.has_virtual_cam &&
        !g_last_frame_input.use_host_aim) {
        SynthesizeAllyAimFromInput(ally, g_last_frame_input, nullptr);
    }
}

} // namespace mhw_ally
