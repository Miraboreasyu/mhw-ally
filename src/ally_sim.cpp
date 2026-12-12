#include "ally_sim.h"

#include "ally_input.h"
#include "ally_lifecycle.h"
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

namespace {

thread_local void* g_pre_move_pad_controller = nullptr;

class PreMovePadScope {
public:
    explicit PreMovePadScope(void* ctrl) noexcept : previous_(std::exchange(g_pre_move_pad_controller, ctrl)) {}
    ~PreMovePadScope() { g_pre_move_pad_controller = previous_; }

private:
    void* previous_;
};

} // namespace

void SetOrigRequestItemFn(FnRequestItem_t fn) {
    g_orig_request_item.store(fn, std::memory_order_release);
}

void SetOrigRequestGestureFn(FnRequestGesture_t fn) {
    g_orig_request_gesture.store(fn, std::memory_order_release);
}

static AllyFrameInput BuildAllyFrameInput(LocalPlayerContext& ctx, void* ctrl, void* ally,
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
    if (IsSlotUsingLiveHostInput(*owner)) {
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

    if (input.is_mirror || IsSlotUsingLiveHostInput(*owner)) {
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
    if (!ctrl || g_shutting_down.load(std::memory_order_acquire)) return;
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
