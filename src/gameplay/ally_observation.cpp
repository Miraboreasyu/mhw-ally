#include "mhw_ally/gameplay/ally_sim_internal.h"

#include "mhw_ally/core/ally_state.h"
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

// ---- P1.4 SEH-Guarded POD-Only Observation Capture Helpers (zero C++ dtors inside __try) ----

bool SafeCaptureSelfObsImpl(LocalPlayerContext& ctx, void* ally, void* ctrl, MhwAllySelfObs* outSelf) {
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
        outSelf->lastInteractKind = ctx.telemetry.last_interact_kind.load(std::memory_order_relaxed);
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

void PublishFullAllyObservation(LocalPlayerContext& ctx, void* ally, void* ctrl, float dt) {
    ++ctx.obs.frame_seq;
    ctx.obs.sim_time_sec += std::clamp(dt, 0.0f, 0.1f);

    MhwAllyObservation obs{};
    obs.structSize  = static_cast<std::uint32_t>(sizeof(obs));
    obs.frameSeq    = ctx.obs.frame_seq;
    obs.simTimeSec  = ctx.obs.sim_time_sec;
    obs.dtSec       = dt;
    obs.areaId      = GetCurrentAreaId(g_base);
    obs.controlMode = static_cast<std::uint32_t>(ctx.policy.mode.load(std::memory_order_relaxed));

    if (!SafeCaptureSelfObsImpl(ctx, ally, ctrl, &obs.self)) {
        return;
    }
    SafeCaptureMonstersObsImpl(ally, obs.monsters, &obs.monsterCount);
    obs.valid = 1U;
    ctx.obs.PublishObservation(obs);
}

} // namespace mhw_ally
