#include "mhw_ally/gameplay/ally_sim.h"
#include "mhw_ally/gameplay/ally_sim_internal.h"

#include "mhw_ally/core/ally_state.h"
#include "mhw_ally/engine/functions.h"
#include "mhw_ally/engine/globals.h"
#include "mhw_ally/engine/memory.h"
#include "mhw_ally/engine/offsets.h"

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace mhw_ally {
namespace {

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

} // namespace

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

} // namespace mhw_ally
