#include "ally_interact.h"

#include "ally_input.h"
#include "ally_pouch.h"
#include "ally_state.h"
#include "engine_1523.h"
#include "log.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <unordered_map>

namespace mhw_ally {
namespace {

// Verified from uGimmick::getDti (0x141CEA8F0: lea rax, [rip+0x333E179] -> 0x145028A70).
constexpr std::uintptr_t kRvaDtiUGimmickLocal = 0x5028A70U;

struct SnapshotItem {
    std::uint32_t item_id = 0U;
    std::uint32_t count   = 0U;
};

struct AllyNodeQuota {
    std::int32_t  remaining         = 0;     // -1 = infinite, >= 0 = remaining ally picks/carves
    std::uint32_t picks_done        = 0U;
    std::uint32_t snapshot_count    = 0U;    // 0..16 finite ring-buffer entries snapshotted on first sight
    SnapshotItem  snapshot_items[16] = {};
    bool          saw_host_depleted = false; // tracks node depletion -> respawn refresh for uGm000
    double        depleted_time_sec = -1.0;  // monotonic time when ally exhausted finite uGm000 quota
    float         respawn_sec       = 0.0f;  // uGm000+0x8E8 (>0 = respawning node, 0 = one-shot drop)
};

// Fallback center-to-center threshold when gm lacks live cpObjCollision data.
// Vanilla uPlayer::ButtonHit_0 (hm_common.col CLGM[5]) is a vertical capsule at
// local (0, 0..100, +50) with r=50cm; uGm000 Button spheres vary (gm000_000 r=200cm -> 300cm fwd).
constexpr float kUGm000FallbackMaxXZ   = 265.0f;
constexpr float kUGm000FallbackMaxY    = 200.0f;
constexpr float kUGm000BroadPhaseMaxXZ = 900.0f;
constexpr float kUGm000BroadPhaseMaxY  = 500.0f;
constexpr float kButtonHitFwdOffset    = 50.0f;
constexpr float kButtonHitYMin         = 0.0f;
constexpr float kButtonHitYMax         = 100.0f;
constexpr float kButtonHitRadius       = 50.0f;
constexpr float kUGm000DiagRadiusXZ    = 450.0f;
constexpr float kUGm000DiagRadiusY     = 300.0f;
constexpr std::uint64_t kInteractDiagIntervalMs = 2000ULL;

struct NearbyUGm000Diag {
    const void*   gm            = nullptr;
    const char*   reason        = nullptr;
    float         dist_xz       = 1e30f;
    float         dy            = 0.0f;
    float         gap_cm        = 1e30f;
    bool          used_live_col = false;
    std::uint32_t slinger_id    = 0U;
    std::uint32_t prio_id       = 0U;
    std::uint32_t flags_e14     = 0U;
    std::uint8_t  po78          = 0U;
    std::uint8_t  po79          = 0U;
    bool          is_slinger    = false;
    bool          host_active   = false;
    float         respawn_sec   = 0.0f;
};

struct PendingArmedDiag {
    bool          pending       = false;
    const void*   gm            = nullptr;
    float         dist_cm       = 0.0f;
    float         gap_cm        = 0.0f;
    bool          used_live_col = false;
    std::uint32_t slinger_id    = 0U;
    std::uint32_t prio          = 0U;
    std::uint32_t pick_mot      = 0U;
    std::uint32_t pick_item     = 0U;
    std::uint8_t  is_full       = 0U;
};

double GetMonotonicSec() {
    return static_cast<double>(GetTickCount64()) * 0.001;
}

float ReadUGm000RespawnSec(const void* gm) {
    if (!gm) return 0.0f;
    // Verified from uGm000::PostInit (0x141CF20C0) & uGm000_246 (0x1404E7640):
    // gm+0x8E8 holds pop_base.ppm respawn duration (1.0s in st504, 60-300s in field; 0.0f on one-shot drops).
    const float raw = CRefAt<float>(gm, 0x8E8U);
    if (!std::isfinite(raw) || raw <= 0.0f) {
        return 0.0f;
    }
    return std::clamp(raw, 0.5f, 300.0f);
}

bool IsAlignedInteractPtr(const void* ptr) noexcept {
    const std::uintptr_t v = reinterpret_cast<std::uintptr_t>(ptr);
    return v >= 0x10000ULL && v < 0x00007FFFFFFFFFFFULL && (v & 0x7ULL) == 0ULL;
}

float DistVertSegToPoint(float px, float py, float pz,
                         float sx, float sy0, float sy1, float sz) noexcept {
    const float cy = (py < sy0) ? sy0 : ((py > sy1) ? sy1 : py);
    const float dx = px - sx;
    const float dy = py - cy;
    const float dz = pz - sz;
    return std::sqrt(dx * dx + dy * dy + dz * dz);
}

float DistSegToVertSeg(float ax, float ay, float az,
                       float bx, float by, float bz,
                       float sx, float sy0, float sy1, float sz) noexcept {
    const float d1x = bx - ax;
    const float d1y = by - ay;
    const float d1z = bz - az;
    const float a   = d1x * d1x + d1y * d1y + d1z * d1z;
    if (a <= 1e-6f) {
        return DistVertSegToPoint(ax, ay, az, sx, sy0, sy1, sz);
    }
    const float d2y = sy1 - sy0;
    const float e   = d2y * d2y;
    const float rx  = ax - sx;
    const float ry  = ay - sy0;
    const float rz  = az - sz;
    const float c   = d1x * rx + d1y * ry + d1z * rz;
    const float f   = d2y * ry;
    const float b   = d1y * d2y;
    const float denom = a * e - b * b;

    float s = 0.0f;
    if (denom > 1e-6f || denom < -1e-6f) {
        s = std::clamp((b * f - c * e) / denom, 0.0f, 1.0f);
    }
    float t = (b * s + f) / e;
    if (t < 0.0f) {
        t = 0.0f;
        s = std::clamp(-c / a, 0.0f, 1.0f);
    } else if (t > 1.0f) {
        t = 1.0f;
        s = std::clamp((b - c) / a, 0.0f, 1.0f);
    }
    const float cpx = (ax + d1x * s) - sx;
    const float cpy = (ay + d1y * s) - (sy0 + d2y * t);
    const float cpz = (az + d1z * s) - sz;
    return std::sqrt(cpx * cpx + cpy * cpy + cpz * cpz);
}

void* ResolveCpObjCollGetDtiSEH(const void* ally) noexcept {
    __try {
        if (!IsAlignedInteractPtr(ally)) return nullptr;
        void* allyColl = *reinterpret_cast<void* const*>(
            reinterpret_cast<const std::uint8_t*>(ally) + kOffUPlayerObjColl);
        if (!IsAlignedInteractPtr(allyColl)) return nullptr;
        void* const* vft = *reinterpret_cast<void* const* const*>(allyColl);
        return IsAlignedInteractPtr(vft) ? vft[4] : nullptr;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

// Measures edge-to-edge gap between uPlayer::ButtonHit_0 capsule (hm_common.col CLGM[5]:
// local (0, 0..100, +50) r=50) and uGm000's live world-space cpObjCollision shapes.
// Pure POD + SEH only (safe under sActBtn->mCS); returns true if >=1 active shape tested.
bool TestUGm000LiveCollOverlapSEH(const void* owner,
                                  const void* cpObjCollGetDti,
                                  float sx, float sy0, float sy1, float sz,
                                  bool& outOverlap,
                                  float& outMinGapCm) noexcept {
    outOverlap  = false;
    outMinGapCm = 1e30f;
    if (!cpObjCollGetDti || !IsAlignedInteractPtr(owner)) {
        return false;
    }
    bool anyGeom = false;
    __try {
        void* comp = *reinterpret_cast<void* const*>(
            reinterpret_cast<const std::uint8_t*>(owner) + 0x78U);
        for (std::uint32_t guard = 0U; guard < 64U && IsAlignedInteractPtr(comp); ++guard) {
            void* nextComp = *reinterpret_cast<void* const*>(
                reinterpret_cast<const std::uint8_t*>(comp) + 0x08U);
            void* const* compVft = *reinterpret_cast<void* const* const*>(comp);
            if (IsAlignedInteractPtr(compVft) && compVft[4] == cpObjCollGetDti) {
                const auto* compBytes = reinterpret_cast<const std::uint8_t*>(comp);
                const std::uint32_t rawNodes = *reinterpret_cast<const std::uint32_t*>(
                    compBytes + kOffObjCollNodeCount);
                void* const* nodeArr = *reinterpret_cast<void* const* const*>(
                    compBytes + kOffObjCollNodeArray);
                const std::uint32_t nodeCount =
                    (IsAlignedInteractPtr(nodeArr) && rawNodes > 0U)
                    ? ((rawNodes < 64U) ? rawNodes : 64U)
                    : 0U;
                for (std::uint32_t ni = 0U; ni < nodeCount; ++ni) {
                    void* node = nodeArr[ni];
                    if (!IsAlignedInteractPtr(node)) continue;
                    const auto* nb = reinterpret_cast<const std::uint8_t*>(node);
                    if (nb[kOffCollNodeDestroyReq] != 0U || nb[kOffCollNodeEnabled] == 0U) {
                        continue;
                    }
                    const std::uint32_t rawGeoms = *reinterpret_cast<const std::uint32_t*>(
                        nb + kOffCollNodeGeomCount);
                    void* const* geomArr = *reinterpret_cast<void* const* const*>(
                        nb + kOffCollNodeGeomArray);
                    const std::uint32_t geomCount =
                        (IsAlignedInteractPtr(geomArr) && rawGeoms > 0U)
                        ? ((rawGeoms < 64U) ? rawGeoms : 64U)
                        : 0U;
                    for (std::uint32_t gi = 0U; gi < geomCount; ++gi) {
                        void* geom = geomArr[gi];
                        if (!IsAlignedInteractPtr(geom)) continue;
                        const auto* gb = reinterpret_cast<const std::uint8_t*>(geom);
                        if (gb[kOffCollGeomPartActive] == 0U) continue;
                        void* shape = *reinterpret_cast<void* const*>(gb + kOffCollGeomShape);
                        if (!IsAlignedInteractPtr(shape)) continue;
                        const auto* sb = reinterpret_cast<const std::uint8_t*>(shape);
                        const std::int32_t stype = *reinterpret_cast<const std::int32_t*>(sb + 0x08U);
                        float gap = 1e30f;
                        bool validShape = false;
                        if (stype == 5) {
                            const float cx = *reinterpret_cast<const float*>(sb + 0x20U);
                            const float cy = *reinterpret_cast<const float*>(sb + 0x24U);
                            const float cz = *reinterpret_cast<const float*>(sb + 0x28U);
                            const float r  = *reinterpret_cast<const float*>(sb + 0x2CU);
                            if (std::isfinite(cx) && std::isfinite(cy) && std::isfinite(cz) &&
                                std::isfinite(r) && r > 0.0f && r <= 2000.0f) {
                                gap = DistVertSegToPoint(cx, cy, cz, sx, sy0, sy1, sz)
                                    - (kButtonHitRadius + r);
                                validShape = true;
                            }
                        } else if (stype == 6 || stype == 9 || stype == 19) {
                            const float ax = *reinterpret_cast<const float*>(sb + 0x20U);
                            const float ay = *reinterpret_cast<const float*>(sb + 0x24U);
                            const float az = *reinterpret_cast<const float*>(sb + 0x28U);
                            const float bx = *reinterpret_cast<const float*>(sb + 0x30U);
                            const float by = *reinterpret_cast<const float*>(sb + 0x34U);
                            const float bz = *reinterpret_cast<const float*>(sb + 0x38U);
                            const float r  = *reinterpret_cast<const float*>(sb + 0x40U);
                            if (std::isfinite(ax) && std::isfinite(ay) && std::isfinite(az) &&
                                std::isfinite(bx) && std::isfinite(by) && std::isfinite(bz) &&
                                std::isfinite(r) && r > 0.0f && r <= 2000.0f) {
                                gap = DistSegToVertSeg(ax, ay, az, bx, by, bz, sx, sy0, sy1, sz)
                                    - (kButtonHitRadius + r);
                                validShape = true;
                            }
                        }
                        if (validShape) {
                            anyGeom = true;
                            if (gap < outMinGapCm) {
                                outMinGapCm = gap;
                            }
                        }
                    }
                }
            }
            comp = nextComp;
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
    outOverlap = anyGeom && (outMinGapCm <= 0.0f);
    return anyGeom;
}

struct ActBtnMsg2 {
    void*         vft;
    void*         owner;
    std::uint32_t f10;
    std::uint32_t f14;
    std::uint32_t f18;
    std::uint32_t f1c;
    std::uint32_t f20;
    std::uint8_t  f24;
    std::uint8_t  pad[3];
};

struct ActBtnMsg3 {
    void*         vft;
    void*         owner;
    std::uint32_t f10; // *(u32*)(gm + 0x8D8): 0xA8 = uGm063/uGm063_200, 0x24 = Wedge Beetle
    std::uint32_t f14; // *(u32*)(gm + 0x910) prioId
    std::uint32_t f18;
    std::uint32_t f1c;
    std::uint32_t f20;
    std::uint32_t f24;
    std::uint8_t  f28;
    std::uint8_t  pad[7];
};
static_assert(sizeof(ActBtnMsg3) == 0x30U, "ActBtnMsg3 layout mismatch");

struct ActBtnMsg5 {
    void* vft;
    void* owner;
};

struct FastTravelMsg48 {
    void*         vft;         // +0x00: kRvaVftMsgFastTravel48 (0x30BBCF8U)
    std::uint64_t unk08;       // +0x08: 0
    float         destPos[4];  // +0x10: x, y, z, 0
    float         destQuat[4]; // +0x20: x, y, z, w
    std::int32_t  mode;        // +0x30: 7 = Farcaster camp, 5 = st202
    std::uint32_t pad34;       // +0x34: 0
};
static_assert(sizeof(FastTravelMsg48) == 0x38U, "FastTravelMsg48 layout mismatch");

struct ScannedCandidate {
    void*         owner           = nullptr;
    std::uint32_t msg_type        = 0U;
    std::uint32_t prio_id         = 0U;
    std::int32_t  kind            = kInteractNone;
    std::int32_t  rank            = 99;
    float         dist_sq         = 1e30f;
    float         gap_cm          = 1e30f;
    bool          used_live_col   = false;
    bool          is_detach       = false;
    bool          host_active     = false; // host currently reports node active/available
    std::uint32_t carve_type      = 0U;    // cEmPopHolder bitmask index: 0 (prio 3), 2 (prio 8), 3 (prio 7)
    std::uint32_t gm_special_type = 0U;    // msgType 3: *(u32*)(gm + 0x8D8)
    std::uint32_t gm_prio_910     = 0U;    // msgType 3: *(u32*)(gm + 0x910)
};

struct CriticalSectionGuard {
    LPCRITICAL_SECTION cs = nullptr;
    explicit CriticalSectionGuard(LPCRITICAL_SECTION c) : cs(c) {
        if (cs) {
            EnterCriticalSection(cs);
        }
    }
    ~CriticalSectionGuard() {
        if (cs) {
            LeaveCriticalSection(cs);
        }
    }
    CriticalSectionGuard(const CriticalSectionGuard&) = delete;
    CriticalSectionGuard& operator=(const CriticalSectionGuard&) = delete;
};

std::mutex g_quota_mutex;
std::unordered_map<const void*, AllyNodeQuota> g_gm_quotas;
std::unordered_map<const void*, AllyNodeQuota> g_carve_quotas;
std::uint64_t g_interact_rng_state = 0x9E3779B97F4A7C15ULL;
bool g_prev_ally_wedge_beetle = false;
std::uint64_t g_last_diag_log_ms = 0ULL;
PendingArmedDiag g_pending_armed_diag{};

std::uint32_t NextPrivateRand32Locked(const void* saltPtr) {
    g_interact_rng_state ^= reinterpret_cast<std::uintptr_t>(saltPtr) + 0x9E3779B97F4A7C15ULL;
    std::uint64_t x = g_interact_rng_state;
    if (x == 0ULL) {
        x = 0xD1B54A32D192ED03ULL;
    }
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    g_interact_rng_state = x;
    return static_cast<std::uint32_t>((x * 0x2545F4914F6CDD1DULL) >> 32);
}

std::uint32_t GetUnitMsgId(const void* msg) {
    if (!msg) return 0xFFFFFFFFU;
    void** vft = CRefAt<void**>(msg, 0U);
    if (!vft || !vft[1]) return 0xFFFFFFFFU;
    using FnGetMsgId_t = std::uint32_t(__fastcall*)(const void*);
    return reinterpret_cast<FnGetMsgId_t>(vft[1])(msg);
}

bool IsUnitByDti(const void* unit, std::uintptr_t targetDtiRva) {
    if (!unit || !g_base) return false;
    void** vft = CRefAt<void**>(unit, 0U);
    if (!vft || !vft[4]) return false;
    using FnGetDti_t = void*(__fastcall*)(const void*);
    void* dti = reinterpret_cast<FnGetDti_t>(vft[4])(unit);
    const void* targetDti = reinterpret_cast<const void*>(g_base + targetDtiRva);
    for (int hop = 0; dti && hop < 16; ++hop, dti = CRefAt<void*>(dti, 0x20U)) {
        if (dti == targetDti) {
            return true;
        }
    }
    return false;
}

bool IsUnitGimmick(const void* unit) {
    return IsUnitByDti(unit, kRvaDtiUGimmickLocal);
}

bool IsUnitUGm000(const void* unit) {
    return IsUnitByDti(unit, kRvaDtiUGm000);
}

bool IsUnitUGm063(const void* unit) {
    if (!unit || !g_base) return false;
    const void* vft = CRefAt<const void*>(unit, 0U);
    if (vft == reinterpret_cast<const void*>(g_base + kRvaVftUGm063) ||
        vft == reinterpret_cast<const void*>(g_base + kRvaVftUGm063_200)) {
        return true;
    }
    return IsUnitByDti(unit, kRvaDtiUGm063);
}

bool IsUnitUGm063_200(const void* unit) {
    if (!unit || !g_base) return false;
    if (CRefAt<const void*>(unit, 0U) == reinterpret_cast<const void*>(g_base + kRvaVftUGm063_200)) {
        return true;
    }
    return IsUnitByDti(unit, kRvaDtiUGm063_200);
}

bool IsUnitUEmDetachParts(const void* unit) {
    if (!unit || !g_base) return false;
    if (CRefAt<const void*>(unit, 0U) == reinterpret_cast<const void*>(g_base + kRvaVftUEmDetachParts)) {
        return true;
    }
    return IsUnitByDti(unit, kRvaDtiUEmDetachParts);
}

bool IsUnitEnemy(const void* unit) {
    return unit && ((CRefAt<std::uint8_t>(unit, kOffUnitTagBit) >> 1) & 1U) != 0U;
}

bool IsWingdrakeMonsterId(std::int32_t emId) {
    // Matches cPopEm::checkMsg5 (0x140EF4E40): Mernos(0x2D), Noios(0x2F), Raphinos(0x31), Barnos(0x35), Cortos(0x55)
    const std::uint32_t shifted = static_cast<std::uint32_t>(emId - 0x2D);
    return shifted < 0x29U && ((0x10000000115ULL >> shifted) & 1ULL) != 0ULL;
}

bool IsCase2EFromAlly(const void* msg, const void* ally) {
    if (!msg || !ally) return false;
    // 0x1412DA870 (chunk_090.c:44452-44462): msg+0x10 = cObjHitInfo*, hitInfo+0x08 = receiver, hitInfo+0x20 = overlapping uPlayer*
    void* hitInfo = CRefAt<void*>(msg, 0x10U);
    if (!hitInfo) return false;
    return CRefAt<void*>(hitInfo, 0x20U) == ally;
}

std::int32_t ReadPopPickDataInitialQuota(const void* popPickData, std::int32_t remOverride, std::uint8_t infOverride) {
    const std::uint8_t isInf = (infOverride != 0U) ? infOverride : CRefAt<std::uint8_t>(popPickData, 0xE0U);
    if (isInf != 0U) {
        return -1;
    }
    std::int32_t rem = (remOverride > 0) ? remOverride : CRefAt<std::int32_t>(popPickData, 0xDCU);
    if (rem <= 0) {
        const std::uint64_t ringCnt = CRefAt<std::uint64_t>(popPickData, 0xD0U);
        rem = (ringCnt > 0ULL && ringCnt <= 16ULL) ? static_cast<std::int32_t>(ringCnt) : 1;
    }
    return rem;
}

void SnapshotPopPickDataLocked(AllyNodeQuota& quota, const void* popPickData,
                               std::int32_t remOverride, std::uint8_t infOverride,
                               float respawnSec = 0.0f) {
    quota.remaining         = ReadPopPickDataInitialQuota(popPickData, remOverride, infOverride);
    quota.picks_done        = 0U;
    quota.snapshot_count    = 0U;
    quota.saw_host_depleted = false;
    quota.depleted_time_sec = -1.0;
    quota.respawn_sec       = respawnSec;

    if (!popPickData || CRefAt<std::uint8_t>(popPickData, 0xE0U) != 0U) {
        return;
    }
    const std::uint64_t ringCnt = CRefAt<std::uint64_t>(popPickData, 0xD0U);
    const std::uint64_t head    = CRefAt<std::uint64_t>(popPickData, 0xC8U);
    if (ringCnt > 0ULL && ringCnt <= 16ULL && head < 16ULL) {
        std::uint32_t n = 0U;
        for (std::uint64_t k = 0ULL; k < ringCnt && n < 16U; ++k) {
            const std::uint64_t slot = (head + k) % 16ULL;
            const std::size_t   off  = 0x08U + static_cast<std::size_t>(slot) * 0x0CU;
            const std::int32_t  id   = CRefAt<std::int32_t>(popPickData, off + 0U);
            const std::uint32_t cnt  = CRefAt<std::uint32_t>(popPickData, off + 4U);
            if (id > 0 && cnt > 0U) {
                quota.snapshot_items[n].item_id = static_cast<std::uint32_t>(id);
                quota.snapshot_items[n].count   = cnt;
                ++n;
            }
        }
        quota.snapshot_count = n;
    }
}

bool RollItemLotteryPrivateLocked(const void* lottery, const void* saltPtr,
                                  std::uint32_t& outItemId, std::uint32_t& outCount) {
    if (!lottery) return false;
    // Verified layout from cItemLottery::getRandomEntry (0x1418988B0):
    //   +0x08: uint16_t mItemIds[10]
    //   +0x1C: uint8_t  mCounts[10]
    //   +0x26: uint8_t  mWeights[10]
    //   +0x30: uint8_t  mCarveAnims[10]
    std::uint32_t weights[10] = {};
    std::uint32_t totalWeight = 0U;
    for (std::size_t i = 0; i < 10U; ++i) {
        weights[i]   = CRefAt<std::uint8_t>(lottery, 0x26U + i);
        totalWeight += weights[i];
    }
    if (totalWeight == 0U) {
        return false;
    }
    const std::uint32_t roll = NextPrivateRand32Locked(saltPtr) % totalWeight;
    std::size_t chosen = 0U;
    std::uint32_t accum = 0U;
    for (std::size_t i = 0; i < 10U; ++i) {
        accum += weights[i];
        if (roll < accum) {
            chosen = i;
            break;
        }
    }
    const std::uint32_t itemId = CRefAt<std::uint16_t>(lottery, 0x08U + chosen * 2U);
    const std::uint32_t count  = CRefAt<std::uint8_t>(lottery, 0x1CU + chosen);
    if (itemId > 0U && count > 0U) {
        outItemId = itemId;
        outCount  = count;
        return true;
    }
    return false;
}

bool EnsureAndCheckQuota(std::unordered_map<const void*, AllyNodeQuota>& map,
                         const void* key,
                         const void* popPickData,
                         std::int32_t remOverride,
                         std::uint8_t infOverride,
                         bool hostActiveNow,
                         bool allowRespawnRefresh,
                         float respawnSec = 0.0f) {
    std::lock_guard<std::mutex> lock(g_quota_mutex);
    auto it = map.find(key);
    if (it == map.end()) {
        if (!hostActiveNow) {
            return false;
        }
        AllyNodeQuota q{};
        SnapshotPopPickDataLocked(q, popPickData, remOverride, infOverride, respawnSec);
        map.emplace(key, q);
        return q.remaining != 0;
    }
    if (!hostActiveNow) {
        it->second.saw_host_depleted = true;
    } else if (allowRespawnRefresh) {
        bool shouldRefresh = it->second.saw_host_depleted;
        if (!shouldRefresh && it->second.remaining == 0) {
            const float effRespawn = (it->second.respawn_sec > 0.0f) ? it->second.respawn_sec : respawnSec;
            if (effRespawn > 0.0f) {
                const double nowSec = GetMonotonicSec();
                if (it->second.depleted_time_sec < 0.0) {
                    it->second.depleted_time_sec = nowSec;
                    it->second.respawn_sec       = effRespawn;
                } else if ((nowSec - it->second.depleted_time_sec) >= static_cast<double>(effRespawn)) {
                    shouldRefresh = true;
                }
            }
        }
        if (shouldRefresh) {
            // Gathering/slinger node respawned (either host-observed or independent ally respawn timer) -> refresh quota.
            SnapshotPopPickDataLocked(it->second, popPickData, remOverride, infOverride, respawnSec);
        }
    }
    return it->second.remaining != 0;
}

bool TryConsumePrivateQuotaAndResolveItem(std::unordered_map<const void*, AllyNodeQuota>& map,
                                          const void* key,
                                          const void* popPickData,
                                          std::int32_t remOverride,
                                          std::uint8_t infOverride,
                                          std::uint32_t& outItemId,
                                          std::uint32_t& outCount,
                                          std::int32_t& outRemaining,
                                          float respawnSec = 0.0f) {
    outItemId    = 0U;
    outCount     = 0U;
    outRemaining = 0;

    std::lock_guard<std::mutex> lock(g_quota_mutex);
    auto [it, inserted] = map.emplace(key, AllyNodeQuota{});
    if (inserted) {
        SnapshotPopPickDataLocked(it->second, popPickData, remOverride, infOverride, respawnSec);
    }
    if (it->second.remaining == 0) {
        return false;
    }

    const std::uint32_t pickIdx = it->second.picks_done++;
    if (it->second.remaining > 0) {
        --it->second.remaining;
        if (it->second.remaining == 0) {
            it->second.depleted_time_sec = GetMonotonicSec();
            it->second.respawn_sec       = (respawnSec > 0.0f) ? respawnSec : it->second.respawn_sec;
        }
    }
    outRemaining = it->second.remaining;

    // 1) Infinite lottery node (popPick+0xE0 != 0 && *(cItemLottery**)(popPick+0xE8) != nullptr)
    if (popPickData && CRefAt<std::uint8_t>(popPickData, 0xE0U) != 0U) {
        const void* lottery = CRefAt<const void*>(popPickData, 0xE8U);
        if (lottery && RollItemLotteryPrivateLocked(lottery, key, outItemId, outCount)) {
            return true;
        }
        return true;
    }

    // 2) Finite snapshotted ring buffer (immune to host pops shifting head/ringCnt)
    if (it->second.snapshot_count > 0U) {
        const std::size_t idx = static_cast<std::size_t>(pickIdx % it->second.snapshot_count);
        outItemId = it->second.snapshot_items[idx].item_id;
        outCount  = it->second.snapshot_items[idx].count;
        return true;
    }

    // 3) Live ring-buffer fallback (if inserted late while host still has entries)
    if (popPickData) {
        const std::uint64_t ringCnt = CRefAt<std::uint64_t>(popPickData, 0xD0U);
        const std::uint64_t head    = CRefAt<std::uint64_t>(popPickData, 0xC8U);
        if (ringCnt > 0ULL && ringCnt <= 16ULL && head < 16ULL) {
            const std::uint64_t slot = (head + (static_cast<std::uint64_t>(pickIdx) % ringCnt)) % 16ULL;
            const std::size_t   off  = 0x08U + static_cast<std::size_t>(slot) * 0x0CU;
            const std::int32_t  id   = CRefAt<std::int32_t>(popPickData, off + 0U);
            const std::uint32_t cnt  = CRefAt<std::uint32_t>(popPickData, off + 4U);
            if (id > 0 && cnt > 0U) {
                outItemId = static_cast<std::uint32_t>(id);
                outCount  = cnt;
            }
        }
    }
    return true;
}

void ReadWorldPosWithFallback(const void* primaryVec, const void* ownerUnit, float outPos[3]) {
    if (primaryVec) {
        const float x = CRefAt<float>(primaryVec, 0U);
        const float y = CRefAt<float>(primaryVec, 4U);
        const float z = CRefAt<float>(primaryVec, 8U);
        if (x != 0.0f || y != 0.0f || z != 0.0f) {
            outPos[0] = x;
            outPos[1] = y;
            outPos[2] = z;
            return;
        }
    }
    outPos[0] = CRefAt<float>(ownerUnit, kOffUPlayerPos + 0U);
    outPos[1] = CRefAt<float>(ownerUnit, kOffUPlayerPos + 4U);
    outPos[2] = CRefAt<float>(ownerUnit, kOffUPlayerPos + 8U);
}

bool PassesPassiveAngleCheck(const void* passiveObj, const float allyPos[3],
                             const float allyFwdXZ[2], const float objPos[3]) {
    const std::int32_t angleMode = CRefAt<std::int32_t>(passiveObj, 0x40U);
    if (angleMode != 1 && angleMode != 2) {
        return true;
    }
    const float angleDeg = CRefAt<float>(passiveObj, 0x74U);
    if (angleDeg <= 0.0f || angleDeg >= 179.5f) {
        return true;
    }

    const float dx   = allyPos[0] - objPos[0];
    const float dz   = allyPos[2] - objPos[2];
    const float dist = std::sqrt(dx * dx + dz * dz);
    if (dist < 35.0f) {
        return true;
    }

    const float invDist   = 1.0f / dist;
    const float nx        = dx * invDist;
    const float nz        = dz * invDist;
    const float cosThresh = std::cos(angleDeg * 0.0174532925f);

    if (angleMode == 1) {
        const float fx  = CRefAt<float>(passiveObj, 0x60U);
        const float fz  = CRefAt<float>(passiveObj, 0x68U);
        const float fl2 = fx * fx + fz * fz;
        if (fl2 <= 1e-6f) return true;
        const float invF = 1.0f / std::sqrt(fl2);
        const float dot  = (fx * invF) * nx + (fz * invF) * nz;
        return dot >= cosThresh;
    }

    // angleMode == 2: player XZ forward vs direction toward object (-nx, -nz)
    const float dot = allyFwdXZ[0] * (-nx) + allyFwdXZ[1] * (-nz);
    return dot >= cosThresh;
}

bool IsUGm000SpecialNonPouch(const void* gm) {
    const std::int32_t pickItem = CRefAt<std::int32_t>(gm, kOffUGm000PickItem);
    return (static_cast<std::uint32_t>(pickItem - 0x290) < 3U)
        || pickItem == 0x702
        || pickItem == 0xCC
        || pickItem == 0x6F5
        || CRefAt<std::uint32_t>(gm, kOffUGimmickSpecialType) == 0x84U;
}

bool IsUGm000SlingerNode(const void* gm) {
    // Verified from uGm000 init (0x141CF1390) & uGm000::onMessage (0x141CF31C0):
    // gm+0x281 (field511_0x268.field_0x19) == 1 exclusively marks slinger stone/pod nodes
    // (+0xDC0 = slinger ammo ID 0..0x1D, +0xDD8 = count).
    return CRefAt<std::uint8_t>(gm, 0x281U) == 1U && CRefAt<std::uint32_t>(gm, 0xDC0U) < 0x1EU;
}

bool HasUGm000HostDrops(const void* gm) {
    const std::uint8_t* popPick = reinterpret_cast<const std::uint8_t*>(gm) + kOffUGm000PopPickData;
    if (CRefAt<std::uint8_t>(popPick, 0xE0U) != 0U ||
        CRefAt<std::int32_t>(popPick, 0xDCU) > 0 ||
        CRefAt<std::uint64_t>(popPick, 0xD0U) > 0ULL) {
        return true;
    }
    // Non-mPopPickData uGm000 fallback (matches 0x141CF37E0 L213-224: regular mPickItem>0 or slinger mGetNum>0)
    const std::int32_t  pickItem = CRefAt<std::int32_t>(gm, kOffUGm000PickItem);
    const std::uint32_t getNum   = CRefAt<std::uint32_t>(gm, kOffUGm000GetNum);
    if (pickItem > 0 && getNum > 0U) {
        return true;
    }
    return IsUGm000SlingerNode(gm);
}

void BasisRowsToQuaternion(const float rx[3], const float ry[3], const float rz[3], float outQ[4]) {
    // Convert orthonormal row-basis (X=rx, Y=ry, Z=rz) to unit quaternion (x, y, z, w).
    // Matches MT Framework row-vector convention used by 0x14028DFC0.
    const float m00 = rx[0], m01 = rx[1], m02 = rx[2];
    const float m10 = ry[0], m11 = ry[1], m12 = ry[2];
    const float m20 = rz[0], m21 = rz[1], m22 = rz[2];
    const float trace = m00 + m11 + m22;
    float qx = 0.0f, qy = 0.0f, qz = 0.0f, qw = 1.0f;

    if (trace > 0.0f) {
        const float s = std::sqrt(trace + 1.0f) * 2.0f;
        qw = 0.25f * s;
        qx = (m12 - m21) / s;
        qy = (m20 - m02) / s;
        qz = (m01 - m10) / s;
    } else if (m00 > m11 && m00 > m22) {
        const float s = std::sqrt(std::max(1e-6f, 1.0f + m00 - m11 - m22)) * 2.0f;
        qw = (m12 - m21) / s;
        qx = 0.25f * s;
        qy = (m01 + m10) / s;
        qz = (m20 + m02) / s;
    } else if (m11 > m22) {
        const float s = std::sqrt(std::max(1e-6f, 1.0f + m11 - m00 - m22)) * 2.0f;
        qw = (m20 - m02) / s;
        qx = (m01 + m10) / s;
        qy = 0.25f * s;
        qz = (m12 + m21) / s;
    } else {
        const float s = std::sqrt(std::max(1e-6f, 1.0f + m22 - m00 - m11)) * 2.0f;
        qw = (m01 - m10) / s;
        qx = (m20 + m02) / s;
        qy = (m12 + m21) / s;
        qz = 0.25f * s;
    }

    const float lenSq = qx * qx + qy * qy + qz * qz + qw * qw;
    if (lenSq > 1e-6f) {
        const float invL = 1.0f / std::sqrt(lenSq);
        outQ[0] = qx * invL;
        outQ[1] = qy * invL;
        outQ[2] = qz * invL;
        outQ[3] = qw * invL;
    } else {
        outQ[0] = 0.0f;
        outQ[1] = 0.0f;
        outQ[2] = 0.0f;
        outQ[3] = 1.0f;
    }
}

void BuildActBtnMsg2ReadOnly(const void* ally, const ScannedCandidate& cand, ActBtnMsg2& msg) {
    msg = ActBtnMsg2{};
    msg.vft   = reinterpret_cast<void*>(g_base + kRvaVftActBtnMsg2);
    msg.owner = cand.owner;
    msg.f10   = 0x21U;
    msg.f14   = 0x1FU;
    msg.f18   = 8U;

    if (cand.kind == kInteractGather) {
        // Pure read-only replica of uGm000::vft[0x1F8] (0x141CF2C10) — zero gm+0xE14/0xE04 mutation,
        // zero host sUserData pouch or host Botanist/Honey Hunter reads.
        // For slinger nodes with (gm+0xE14 >> 6) & 1 != 0, apply Ally's own Slinger Capacity skill bonus
        // via FUN_1411C2670(ally->mHumStatusManager, slingerId) matching FUN_141CF1250 L11-18.
        const void* gm = cand.owner;
        msg.f10 = CRefAt<std::uint32_t>(gm, 0x910U);
        msg.f14 = CRefAt<std::uint32_t>(gm, 0xDC0U);
        msg.f18 = CRefAt<std::uint32_t>(gm, 0xDE8U);
        const std::int32_t  pickItem = CRefAt<std::int32_t>(gm, kOffUGm000PickItem);
        const std::uint32_t getNum   = CRefAt<std::uint32_t>(gm, kOffUGm000GetNum);
        std::uint32_t slingerCapBonus = 0U;
        if (IsUGm000SlingerNode(gm) &&
            ((CRefAt<std::uint32_t>(gm, kOffUGm000FlagsE14) >> 6) & 1U) != 0U && ally) {
            if (void* statusMgr = CRefAt<void*>(ally, kOffUPlayerStatusMgr)) {
                slingerCapBonus = EngineFn<FnStatusMgrSlingerCapBonus_t>(
                    g_base, kRvaFnStatusMgrSlingerCapBonus)(statusMgr, msg.f14);
            }
        }
        msg.f1c = static_cast<std::uint32_t>(pickItem);
        msg.f20 = getNum + slingerCapBonus;
        msg.f24 = 0U;

        if (pickItem > 0 && !IsUGm000SpecialNonPouch(gm) &&
            g_cfg.use_virtual_pouch.load(std::memory_order_relaxed)) {
            const std::int32_t maxStack =
                EngineFn<FnItemGetMaxStack_t>(g_base, kRvaFnItemGetMaxStack)(static_cast<std::uint32_t>(pickItem));
            if (maxStack > 0 && g_ally_pouch.GetCount(static_cast<std::uint32_t>(pickItem)) >= static_cast<std::uint32_t>(maxStack)) {
                msg.f24 = 1U;
            }
        }
    } else if (cand.kind == kInteractCarve) {
        // Exact constants from cEmPopHolder callbacks 0x140AFE070 / 0x140AFE090 / 0x140AFE0B0
        if (cand.prio_id == 3U) {
            msg.f10 = 3U;
            msg.f14 = 0U;
            msg.f18 = 5U;
            msg.f1c = 0U;
            msg.f20 = 1U;
        } else if (cand.prio_id == 8U) {
            msg.f10 = 8U;
            msg.f14 = 0U;
            msg.f18 = 4U;
            msg.f1c = 0U;
            msg.f20 = 1U;
        } else if (cand.prio_id == 7U) {
            msg.f10 = 7U;
            msg.f14 = 0U;
            msg.f18 = 2U;
            msg.f1c = 0U;
            msg.f20 = 1U;
        }
    }
}

void BuildActBtnMsg3ReadOnly(const ScannedCandidate& cand, ActBtnMsg3& msg) {
    // Pure read-only replica of PTR_FUN_143454340 callback (0x140A983B0) for msgType == 3:
    // Both uGm063/uGm063_200 and Wedge Beetle (0x24) have no-op vft[0x1F8], zero side effects.
    msg = ActBtnMsg3{};
    msg.vft   = reinterpret_cast<void*>(g_base + kRvaVftActBtnMsg3);
    msg.owner = cand.owner;
    msg.f10   = cand.gm_special_type; // *(u32*)(gm + 0x8D8): 0xA8 or 0x24
    msg.f14   = cand.gm_prio_910;     // *(u32*)(gm + 0x910)
}

bool DispatchActBtnMsg2Direct(void* ally, void* ctrl, const ActBtnMsg2& msg) {
    // Direct equivalent of uPlayer::vft[0x438] (0x142040F90) msgType 2 branch:
    // skips host sPlayer+0xB008/0xB00C, host sMhPad+0xE68/+0xE88, and 0x0D host HUD sends.
    if ((CRefAt<std::uint32_t>(ally, kOffUPlayerSpecialFlags7) & 0x7000U) != 0U) {
        return false;
    }
    void* btnMsgPtr = reinterpret_cast<std::uint8_t*>(ally) + kOffUPlayerBtnMsg;
    if (CRefAt<std::int32_t>(btnMsgPtr, kOffCBtnMsgSlot1State) == 2) {
        return false;
    }

    auto setSlot1 = EngineFn<FnCBtnMsgSet_t>(g_base, kRvaFnCBtnMsgSet1);
    const std::uint8_t bypassTrans = static_cast<std::uint8_t>((CRefAt<std::uint32_t>(ally, 0x8948U) >> 5) & 1U);
    bool matched = false;

    if (bypassTrans != 0U) {
        const void* statusMgr = CRefAt<const void*>(ally, kOffUPlayerStatusMgr);
        bool blocked = false;
        if (statusMgr &&
            (CRefAt<std::uint8_t>(statusMgr, 0x660U) != 0U ||
             CRefAt<std::uint8_t>(statusMgr, 0x661U) != 0U ||
             CRefAt<std::uint8_t>(statusMgr, 0x662U) != 0U)) {
            if (msg.f18 != 8U && (((msg.f18 - 2U) & 0xFFFFFFF9U) == 0U)) {
                blocked = true;
            }
        }
        if (!blocked) {
            setSlot1(btnMsgPtr, &msg);
            matched = true;
        }
    } else {
        const std::uint64_t cnt = std::min<std::uint64_t>(CRefAt<std::uint64_t>(ctrl, 0x4E60U), 10ULL);
        auto** arr = reinterpret_cast<std::uint8_t**>(reinterpret_cast<std::uint8_t*>(ctrl) + 0x4E10U);
        auto matchFn = EngineFn<FnTransPopMatch_t>(g_base, kRvaFnTransPopPickupMatch);
        for (std::uint64_t i = 0ULL; i < cnt; ++i) {
            if (!arr[i]) continue;
            const std::uint8_t res = matchFn(arr[i], &msg);
            if (res == 1U) {
                arr[i][0x34U] = 1U;
                setSlot1(btnMsgPtr, &msg);
                matched = true;
            } else if (res == 2U) {
                setSlot1(btnMsgPtr, &msg);
                matched = true;
            }
        }
    }

    if (matched) {
        RefAt<std::uint32_t>(ally, 0x1262CU) |= 0x10U;
        RefAt<std::uint32_t>(ally, 0x12640U) |= 0x10U;
    }
    return matched;
}

void DispatchActBtnMsg3Direct(void* ally, void* ctrl, const ActBtnMsg3& msg) {
    // Direct equivalent of uPlayer::vft[0x438] (0x14204138E..0x1420414CA) msgType 3 branch:
    // skips host sPlayer+0xB008/0xB00C, host sMhPad, and 0x0D host HUD sends.
    if ((CRefAt<std::uint32_t>(ally, kOffUPlayerSpecialFlags7) & 0x7000U) != 0U) {
        return;
    }
    void* btnMsgPtr = reinterpret_cast<std::uint8_t*>(ally) + kOffUPlayerBtnMsg;
    if (CRefAt<std::int32_t>(btnMsgPtr, kOffCBtnMsgSlot2State) == 2) {
        return;
    }

    auto setSlot2 = EngineFn<FnCBtnMsgSet_t>(g_base, kRvaFnCBtnMsgSet2);
    const std::uint8_t bypassTrans = static_cast<std::uint8_t>((CRefAt<std::uint32_t>(ally, 0x8948U) >> 5) & 1U);
    bool matched = false;

    if (bypassTrans != 0U) {
        if (EngineFn<FnCanBypassMsg3_t>(g_base, kRvaFnCanBypassMsg3)(ally, &msg) != 0U) {
            setSlot2(btnMsgPtr, &msg);
            matched = true;
        }
    } else {
        const std::uint64_t cnt = std::min<std::uint64_t>(CRefAt<std::uint64_t>(ctrl, 0x4DE0U), 40ULL);
        auto** arr = reinterpret_cast<std::uint8_t**>(reinterpret_cast<std::uint8_t*>(ctrl) + 0x4CA0U);
        for (std::uint64_t i = 0ULL; i < cnt; ++i) {
            if (!arr[i]) continue;
            void** transVft = CRefAt<void**>(arr[i], 0U);
            if (!transVft || !transVft[0x48U / 8U]) continue;
            const std::uint8_t res =
                reinterpret_cast<FnTransPopMatch_t>(transVft[0x48U / 8U])(arr[i], &msg);
            if (res == 1U) {
                arr[i][0x34U] = 1U;
                setSlot2(btnMsgPtr, &msg);
                matched = true;
            } else if (res == 2U) {
                setSlot2(btnMsgPtr, &msg);
                matched = true;
            }
        }
    }

    if (matched) {
        RefAt<std::uint32_t>(ally, 0x1262CU) |= 0x10U;
        RefAt<std::uint32_t>(ally, 0x12640U) |= 0x10U;
    }
}

void DispatchActBtnMsg5Direct(void* ally, void* ctrl, const ActBtnMsg5& msg) {
    // Direct equivalent of uPlayer::vft[0x438] (0x142040F90) msgType 5 branch:
    // skips host sPlayer+0xB008/0xB00C, host sMhPad, 0x141B37640 Palico popup, and 0x0D HUD sends.
    if ((CRefAt<std::uint32_t>(ally, kOffUPlayerSpecialFlags7) & 0x7000U) != 0U) {
        return;
    }
    void* btnMsgPtr = reinterpret_cast<std::uint8_t*>(ally) + kOffUPlayerBtnMsg;
    if (CRefAt<std::int32_t>(btnMsgPtr, kOffCBtnMsgSlot4State) == 2) {
        return;
    }

    auto setSlot4 = EngineFn<FnCBtnMsgSet_t>(g_base, kRvaFnCBtnMsgSet4);
    const std::uint8_t bypassTrans = static_cast<std::uint8_t>((CRefAt<std::uint32_t>(ally, 0x8948U) >> 5) & 1U);
    bool matched = false;

    if (bypassTrans != 0U) {
        const void* statusMgr = CRefAt<const void*>(ally, kOffUPlayerStatusMgr);
        const bool blocked = statusMgr &&
            (CRefAt<std::uint8_t>(statusMgr, 0x660U) != 0U ||
             CRefAt<std::uint8_t>(statusMgr, 0x661U) != 0U ||
             CRefAt<std::uint8_t>(statusMgr, 0x662U) != 0U);
        if (!blocked) {
            setSlot4(btnMsgPtr, &msg);
            matched = true;
        }
    } else {
        const std::uint64_t cnt = std::min<std::uint64_t>(CRefAt<std::uint64_t>(ctrl, 0x4EA8U), 8ULL);
        auto** arr = reinterpret_cast<std::uint8_t**>(reinterpret_cast<std::uint8_t*>(ctrl) + 0x4E68U);
        auto matchFn = EngineFn<FnTransPopMatch_t>(g_base, kRvaFnTransPopEmMatch);
        for (std::uint64_t i = 0ULL; i < cnt; ++i) {
            if (!arr[i]) continue;
            const std::uint8_t res = matchFn(arr[i], &msg);
            if (res == 1U) {
                arr[i][0x34U] = 1U;
                setSlot4(btnMsgPtr, &msg);
                matched = true;
            } else if (res == 2U) {
                setSlot4(btnMsgPtr, &msg);
                matched = true;
            }
        }
    }

    if (matched) {
        RefAt<std::uint32_t>(ally, 0x1262CU) |= 0x10U;
        RefAt<std::uint32_t>(ally, 0x12640U) |= 0x10U;
    }
}

void CommitAllyUGm000Pickup(void* gm) {
    const void* popPick   = reinterpret_cast<const std::uint8_t*>(gm) + kOffUGm000PopPickData;
    const float respawnSec = ReadUGm000RespawnSec(gm);
    std::uint32_t itemId  = 0U;
    std::uint32_t itemCnt = 0U;
    std::int32_t  rem     = 0;
    if (!TryConsumePrivateQuotaAndResolveItem(g_gm_quotas, gm, popPick, 0, 0U, itemId, itemCnt, rem, respawnSec)) {
        return;
    }

    const bool isSlinger = IsUGm000SlingerNode(gm);
    if (isSlinger) {
        g_ally.ally_has_picked_slinger = true;
        Logf("[INTERACT] Ally picked slinger node uGm000=%p (slingerId=%u, allyRem=%d; host untouched).",
             gm, static_cast<unsigned>(CRefAt<std::uint32_t>(gm, 0xDC0U)), rem);
    } else if (!IsUGm000SpecialNonPouch(gm)) {
        if (itemId == 0U || itemCnt == 0U) {
            const std::int32_t  pickItem = CRefAt<std::int32_t>(gm, kOffUGm000PickItem);
            const std::uint32_t getNum   = CRefAt<std::uint32_t>(gm, kOffUGm000GetNum);
            if (pickItem > 0 && getNum > 0U) {
                itemId  = static_cast<std::uint32_t>(pickItem);
                itemCnt = getNum;
            }
        }
        if (itemId > 0U && itemCnt > 0U && g_cfg.use_virtual_pouch.load(std::memory_order_relaxed)) {
            g_ally_pouch.Modify(itemId, static_cast<std::int32_t>(itemCnt));
        }
        Logf("[INTERACT] Ally gathered item=%u x%u from uGm000=%p (allyRem=%d; host untouched).",
             static_cast<unsigned>(itemId), static_cast<unsigned>(itemCnt), gm, rem);
    } else {
        Logf("[INTERACT] Ally picked special node uGm000=%p (allyRem=%d; host untouched).", gm, rem);
    }
    g_ally.scene_pickups.fetch_add(1, std::memory_order_relaxed);
}

bool HandleAllyCarveUnitOnMessage(void* unit, std::size_t hagOff, const char* unitTag, void* msg) {
    if (!unit || !msg) return false;
    void* ally = g_ally.player.load(std::memory_order_acquire);
    if (!ally) return false;

    const std::uint32_t msgId = GetUnitMsgId(msg);
    if (msgId == 0x0DU || msgId == 0x0FU || msgId == 0x46U) {
        return CRefAt<void*>(msg, 8U) == ally;
    }

    if (msgId == 0x0EU) {
        if (CRefAt<void*>(msg, 8U) != ally) {
            return false;
        }
        const std::uint8_t* hag     = reinterpret_cast<const std::uint8_t*>(unit) + hagOff;
        const std::uint8_t* popPick = hag + 0xA20U;
        const std::int32_t  remCarv = CRefAt<std::int32_t>(hag, 0xAFCU);
        const std::uint8_t  infCarv = CRefAt<std::uint8_t>(hag, 0xB00U);
        std::uint32_t itemId  = 0U;
        std::uint32_t itemCnt = 0U;
        std::int32_t  rem     = 0;
        if (TryConsumePrivateQuotaAndResolveItem(g_carve_quotas, unit, popPick, remCarv, infCarv,
                                                 itemId, itemCnt, rem)) {
            if (itemId > 0U && itemCnt > 0U && g_cfg.use_virtual_pouch.load(std::memory_order_relaxed)) {
                g_ally_pouch.Modify(itemId, static_cast<std::int32_t>(itemCnt));
            }
            g_ally.scene_carves.fetch_add(1, std::memory_order_relaxed);
            Logf("[INTERACT] Ally carved item=%u x%u from %s=%p (allyRem=%d; host untouched).",
                 static_cast<unsigned>(itemId), static_cast<unsigned>(itemCnt), unitTag, unit, rem);
        }
        return true;
    }

    if (msgId == 0x2EU) {
        return IsCase2EFromAlly(msg, ally);
    }
    return false;
}

} // namespace

void ResetAllyInteractQuotas() {
    {
        std::lock_guard<std::mutex> lock(g_quota_mutex);
        g_gm_quotas.clear();
        g_carve_quotas.clear();
    }
    g_last_diag_log_ms = 0ULL;
    g_pending_armed_diag = PendingArmedDiag{};
}

void ResetAllyInteractState() {
    ResetAllyInteractQuotas();
    g_ally.ally_used_gm063_intro = false;
    g_prev_ally_wedge_beetle     = false;
}

void OnSActBtnUnregister(void* passiveObj) {
    if (!passiveObj) return;
    // PassiveObject+0x08 holds cUnit* owner before PassiveObject::dtor releases the handle.
    // Used strictly as an opaque map key (never dereferenced).
    const void* owner = CRefAt<const void*>(passiveObj, 0x08U);
    if (!owner) return;
    std::lock_guard<std::mutex> lock(g_quota_mutex);
    g_gm_quotas.erase(owner);
    g_carve_quotas.erase(owner);
}

void TickAllySceneInteract(void* ally, void* ctrl, const AllyFrameInput* frameInput) {
    if (!ally || !ctrl || !g_base || !IsUnitLive(ally) || CRefAt<char>(ally, kOffUPlayerIsHubMode) != 0 ||
        EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUPlayerIsDead)(ally) != 0U) {
        g_ally.last_interact_kind.store(kInteractNone, std::memory_order_relaxed);
        return;
    }

    // Track Wingdrake hitch & Wedge Beetle grapple rising-edge telemetry regardless of policy.
    void* lifeRideEm = CRefAt<void*>(ally, kOffUPlayerLifeRideEm);
    const bool ridingWingdrake = IsUnitLive(lifeRideEm);
    if (ridingWingdrake && !g_ally.prev_ally_wingdrake) {
        g_ally.scene_wingdrake_rides.fetch_add(1, std::memory_order_relaxed);
        Logf("[INTERACT] Ally hitched onto Wingdrake (%p)!", lifeRideEm);
    }
    g_ally.prev_ally_wingdrake = ridingWingdrake;

    const std::uint32_t curTarzanMode = CRefAt<std::uint32_t>(ally, 0xE5C0U);
    void* curTarzanGm = CRefAt<void*>(ally, 0xE4F0U);
    const bool swingingBeetle = (curTarzanMode == 1U) && IsUnitLive(curTarzanGm);
    if (swingingBeetle && !g_prev_ally_wedge_beetle) {
        g_ally.scene_wedge_beetles.fetch_add(1, std::memory_order_relaxed);
        Logf("[INTERACT] Ally grappled Wedge Beetle (%p)!", curTarzanGm);
    }
    g_prev_ally_wedge_beetle = swingingBeetle;

    // Resolve effective interaction policy from per-frame AllyFrameInput + persistent AllyConfig.
    const bool globalEnabled = g_cfg.enable_scene_interact.load(std::memory_order_relaxed);
    const std::uint32_t globalMask = g_cfg.interact_allow_mask.load(std::memory_order_relaxed);
    const std::uint8_t policy = frameInput
        ? frameInput->interact_policy
        : static_cast<std::uint8_t>(MHW_ALLY_INTERACT_POLICY_DEFAULT);
    const std::int32_t preferKind = frameInput
        ? static_cast<std::int32_t>(frameInput->interact_target_kind)
        : MHW_ALLY_INTERACT_KIND_NONE;
    const std::uint32_t frameMask = frameInput
        ? frameInput->interact_allow_mask
        : MHW_ALLY_INTERACT_MASK_ALL;

    bool effectiveEnabled = false;
    std::uint32_t allowMask = 0U;
    bool usePreferKind = false;

    if (policy == MHW_ALLY_INTERACT_POLICY_SUPPRESS_ALL) {
        effectiveEnabled = false;
        allowMask = 0U;
    } else if (policy == MHW_ALLY_INTERACT_POLICY_ALLOW_MASK) {
        allowMask = frameMask;
        effectiveEnabled = (allowMask != 0U);
    } else if (policy == MHW_ALLY_INTERACT_POLICY_PREFER_KIND) {
        allowMask = (frameMask != 0U) ? frameMask : globalMask;
        effectiveEnabled = (allowMask != 0U);
        usePreferKind = (preferKind > kInteractNone && preferKind <= kInteractWedgeBeetle);
    } else {
        // MHW_ALLY_INTERACT_POLICY_DEFAULT (0): inherit persistent config & allow mask.
        allowMask = globalMask & frameMask;
        effectiveEnabled = globalEnabled && (allowMask != 0U);
    }

    if (!effectiveEnabled) {
        g_ally.last_interact_kind.store(kInteractNone, std::memory_order_relaxed);
        return;
    }

    const auto* btnMsg = reinterpret_cast<const std::uint8_t*>(ally) + kOffUPlayerBtnMsg;
    if (g_pending_armed_diag.pending) {
        const std::int32_t slot1After = CRefAt<std::int32_t>(btnMsg, kOffCBtnMsgSlot1State);
        if (slot1After != 2) {
            g_last_diag_log_ms = GetTickCount64();
            Logf("[INTERACT-DIAG] B armed uGm000=%p did not enter slot1State==2 "
                 "(slot1=%d, act=%d:%d, dist=%.1fcm, gap=%.1fcm, liveCol=%u, slingerId=%u, "
                 "prio=%u, mot=%u, item=%u, full=%u, sf1=0x%X, sf7=0x%X, bypass=%u).",
                 g_pending_armed_diag.gm, slot1After,
                 CRefAt<std::int32_t>(ally, kOffUPlayerActionSet),
                 CRefAt<std::int32_t>(ally, kOffUPlayerActionId),
                 g_pending_armed_diag.dist_cm, g_pending_armed_diag.gap_cm,
                 g_pending_armed_diag.used_live_col ? 1U : 0U,
                 static_cast<unsigned>(g_pending_armed_diag.slinger_id),
                 static_cast<unsigned>(g_pending_armed_diag.prio),
                 static_cast<unsigned>(g_pending_armed_diag.pick_mot),
                 static_cast<unsigned>(g_pending_armed_diag.pick_item),
                 static_cast<unsigned>(g_pending_armed_diag.is_full),
                 static_cast<unsigned>(CRefAt<std::uint32_t>(ally, kOffUPlayerSpecialFlags1)),
                 static_cast<unsigned>(CRefAt<std::uint32_t>(ally, kOffUPlayerSpecialFlags7)),
                 static_cast<unsigned>((CRefAt<std::uint32_t>(ally, 0x8948U) >> 5) & 1U));
        }
        g_pending_armed_diag.pending = false;
    }

    if (frameInput && frameInput->is_mirror) {
        if (void* sPad = ReadGlobalPtr(g_base, kRvaGlobalSMhPad)) {
            const std::uint32_t m0 = CRefAt<std::uint32_t>(sPad, 0xE68U);
            const std::uint32_t m1 = CRefAt<std::uint32_t>(sPad, 0xE88U);
            if ((((m0 | m1) >> 1) & 1U) != 0U) {
                g_ally.last_interact_kind.store(kInteractNone, std::memory_order_relaxed);
                return;
            }
        }
    }

    if (ridingWingdrake ||
        CRefAt<std::int32_t>(ally, kOffUPlayerFastTravelMode) >= 0 ||
        EngineFn<FnUPlayerU8U32_t>(g_base, kRvaFnUPlayerIsMounted)(ally, 0U) != 0U) {
        g_ally.last_interact_kind.store(kInteractNone, std::memory_order_relaxed);
        return;
    }

    for (std::size_t s = 0; s < 5U; ++s) {
        if (CRefAt<std::int32_t>(btnMsg, 0x230U + s * 4U) == 2) {
            return; // Keep active interaction lock intact while start->commit animation runs.
        }
    }

    void* sActBtn = ReadGlobalPtr(g_base, kRvaGlobalSActBtn);
    if (!sActBtn) {
        g_ally.last_interact_kind.store(kInteractNone, std::memory_order_relaxed);
        return;
    }

    const float allyPos[3] = {
        CRefAt<float>(ally, kOffUPlayerPos + 0U),
        CRefAt<float>(ally, kOffUPlayerPos + 4U),
        CRefAt<float>(ally, kOffUPlayerPos + 8U)
    };
    float allyFwdXZ[2] = {0.0f, 1.0f};
    {
        const float fx  = CRefAt<float>(ally, kOffUPlayerForward + 0U);
        const float fz  = CRefAt<float>(ally, kOffUPlayerForward + 8U);
        const float fl2 = fx * fx + fz * fz;
        if (fl2 > 1e-6f) {
            const float invF = 1.0f / std::sqrt(fl2);
            allyFwdXZ[0] = fx * invF;
            allyFwdXZ[1] = fz * invF;
        }
    }

    // Prepare aim direction & aimed target for Wedge Beetle (0x24) synergy with P0.2 AimRayUpdate.
    void* aimedTargetUnit = CRefAt<void*>(ally, kOffUPlayerAimTargetUnit);
    if (!IsUnitLive(aimedTargetUnit)) {
        aimedTargetUnit = nullptr;
    }
    const bool allyAimingNow =
        (((CRefAt<std::uint32_t>(ally, kOffUPlayerSpecialFlags1) >> 3) & 1U) != 0U) ||
        (CRefAt<std::int32_t>(ally, kOffUPlayerAimMode) > 0);
    float allyAimDir[3] = {allyFwdXZ[0], 0.0f, allyFwdXZ[1]};
    {
        float ax = 0.0f, ay = 0.0f, az = 0.0f;
        if (frameInput && frameInput->has_explicit_aim) {
            ax = frameInput->aim_dir[0];
            ay = frameInput->aim_dir[1];
            az = frameInput->aim_dir[2];
        } else {
            ax = CRefAt<float>(ally, kOffUPlayerAimVec3D + 0U);
            ay = CRefAt<float>(ally, kOffUPlayerAimVec3D + 4U);
            az = CRefAt<float>(ally, kOffUPlayerAimVec3D + 8U);
        }
        const float al2 = ax * ax + ay * ay + az * az;
        if (al2 > 1e-6f) {
            const float invA = 1.0f / std::sqrt(al2);
            allyAimDir[0] = ax * invA;
            allyAimDir[1] = ay * invA;
            allyAimDir[2] = az * invA;
        }
    }

    void* sQuest = ReadGlobalPtr(g_base, kRvaGlobalSQuest);

    constexpr std::size_t kMaxScannedCands = 16U;
    ScannedCandidate cands[kMaxScannedCands] = {};
    std::size_t candCount = 0U;

    auto pushCandidate = [&](ScannedCandidate c) {
        if (usePreferKind && c.kind == preferKind) {
            c.rank = -1;
        }
        if (candCount < kMaxScannedCands) {
            cands[candCount++] = c;
            return;
        }
        // Replace worst entry if this candidate has better rank or closer distance.
        std::size_t worstIdx = 0U;
        for (std::size_t k = 1U; k < kMaxScannedCands; ++k) {
            if (cands[k].rank > cands[worstIdx].rank ||
                (cands[k].rank == cands[worstIdx].rank && cands[k].dist_sq > cands[worstIdx].dist_sq)) {
                worstIdx = k;
            }
        }
        if (c.rank < cands[worstIdx].rank ||
            (c.rank == cands[worstIdx].rank && c.dist_sq < cands[worstIdx].dist_sq)) {
            cands[worstIdx] = c;
        }
    };

    auto fnEnemyIsDead  = EngineFn<FnUEnemyIsDead_t>(g_base, kRvaFnUEnemyIsDead);
    auto fnMonsterGetId = EngineFn<FnMonsterGetId_t>(g_base, kRvaFnMonsterGetId);

    const bool allowWingdrake     = (allowMask & MHW_ALLY_INTERACT_MASK_WINGDRAKE) != 0U;
    const bool allowGather        = (allowMask & MHW_ALLY_INTERACT_MASK_GATHER) != 0U;
    const bool allowSlinger       = (allowMask & MHW_ALLY_INTERACT_MASK_SLINGER) != 0U;
    const bool allowCarve         = (allowMask & MHW_ALLY_INTERACT_MASK_CARVE) != 0U;
    const bool allowCampWingdrake = (allowMask & MHW_ALLY_INTERACT_MASK_CAMP_WINGDRAKE) != 0U;
    const bool allowWedgeBeetle   = (allowMask & MHW_ALLY_INTERACT_MASK_WEDGE_BEETLE) != 0U;

    // Rate-limited diagnostic capture: only active when Ally presses Interact (cmd 2 or 3 in mCmds[0].mBit[0])
    // and >= 2s have elapsed since last diagnostic log. Zero steady-state cost otherwise.
    const std::uint64_t nowMs = GetTickCount64();
    const std::uint32_t cmdBits0 =
        CRefAt<std::uint32_t>(reinterpret_cast<const std::uint8_t*>(ctrl) + kOffPlMasterCmdCtrl, 0x780U);
    const bool wantInteractDiag =
        ((cmdBits0 & 0xCU) != 0U) &&
        (g_last_diag_log_ms == 0ULL || (nowMs - g_last_diag_log_ms) >= kInteractDiagIntervalMs);
    NearbyUGm000Diag nearDiag{};
    auto recordNearDiag = [&](const void* gm, const char* reason, float distXZ, float dyVal,
                              float gapVal, bool liveColVal, std::uint32_t prioIdVal,
                              bool isSlingerVal, bool hostActVal, std::uint8_t po78Val,
                              std::uint8_t po79Val, std::uint32_t flagsE14Val, float respSecVal) {
        if (!wantInteractDiag || distXZ > kUGm000DiagRadiusXZ || std::fabs(dyVal) > kUGm000DiagRadiusY) {
            return;
        }
        if (!nearDiag.gm || distXZ < nearDiag.dist_xz) {
            nearDiag.gm            = gm;
            nearDiag.reason        = reason;
            nearDiag.dist_xz       = distXZ;
            nearDiag.dy            = dyVal;
            nearDiag.gap_cm        = gapVal;
            nearDiag.used_live_col = liveColVal;
            nearDiag.slinger_id    = CRefAt<std::uint32_t>(gm, 0xDC0U);
            nearDiag.prio_id       = prioIdVal;
            nearDiag.flags_e14     = flagsE14Val;
            nearDiag.po78          = po78Val;
            nearDiag.po79          = po79Val;
            nearDiag.is_slinger    = isSlingerVal;
            nearDiag.host_active   = hostActVal;
            nearDiag.respawn_sec   = respSecVal;
        }
    };

    const void* cpObjCollGetDti = ResolveCpObjCollGetDtiSEH(ally);
    const float btnSx  = allyPos[0] + allyFwdXZ[0] * kButtonHitFwdOffset;
    const float btnSz  = allyPos[2] + allyFwdXZ[1] * kButtonHitFwdOffset;
    const float btnSy0 = allyPos[1] + kButtonHitYMin;
    const float btnSy1 = allyPos[1] + kButtonHitYMax;

    // Phase 1: Lock ONLY sActBtn->mCS (never nested with g_quota_mutex) and collect nearby candidates.
    {
        auto* sActBtnCs = reinterpret_cast<LPCRITICAL_SECTION>(
            reinterpret_cast<std::uint8_t*>(sActBtn) + kOffSActBtnCS);
        CriticalSectionGuard csGuard(sActBtnCs);

        const std::uint64_t count =
            std::min<std::uint64_t>(CRefAt<std::uint64_t>(sActBtn, kOffSActBtnCount), kMaxSActBtnEntries);

        for (std::uint64_t i = 0ULL; i < count; ++i) {
            const std::uint8_t* entry = reinterpret_cast<const std::uint8_t*>(sActBtn)
                                      + kOffSActBtnEntries + static_cast<std::size_t>(i) * kStrideSActBtnEntry;
            void* owner = CRefAt<void*>(entry, 0x40U);
            if (!owner || owner == ally || !IsUnitLive(owner)) {
                continue;
            }

            const std::uint32_t prioId  = CRefAt<std::uint32_t>(entry, 0x80U);
            const std::uint32_t msgType = CRefAt<std::uint32_t>(entry, 0x88U);
            const std::uint32_t entryId = CRefAt<std::uint32_t>(entry, 0x8CU);

            ScannedCandidate c{};
            c.owner    = owner;
            c.msg_type = msgType;
            c.prio_id  = prioId;
            float objPos[3] = {};

            if (msgType == 5U && prioId == 0x0BU && allowWingdrake && IsUnitEnemy(owner)) {
                // Field Wingdrake hitch: strict Monster::GetID filter (Mernos/Noios/Raphinos/Barnos/Cortos)
                if (!IsWingdrakeMonsterId(fnMonsterGetId(owner))) {
                    continue;
                }
                if (fnEnemyIsDead(owner) != 0U) {
                    continue;
                }
                void* rider = CRefAt<void*>(owner, kOffUEnemyLifeRideMgr + 0x20U);
                if (IsUnitLive(rider)) {
                    continue;
                }
                const std::uint8_t* po = reinterpret_cast<const std::uint8_t*>(owner) + kOffUEnemyLifeRideMgr + 0x40U;
                if (CRefAt<std::uint8_t>(po, 0x78U) == 0U || CRefAt<std::uint8_t>(po, 0x79U) == 0U) {
                    continue;
                }
                ReadWorldPosWithFallback(po + 0x50U, owner, objPos);
                const float dx = objPos[0] - allyPos[0];
                const float dy = objPos[1] - allyPos[1];
                const float dz = objPos[2] - allyPos[2];
                if (dx * dx + dz * dz > 550.0f * 550.0f || dy < -200.0f || dy > 750.0f) {
                    continue;
                }
                c.kind        = kInteractWingdrake;
                c.rank        = 0;
                c.host_active = true;
                c.dist_sq     = dx * dx + dy * dy + dz * dz;
                pushCandidate(c);
            } else if (msgType == 3U && (allowCampWingdrake || allowWedgeBeetle) && !IsUnitEnemy(owner)) {
                if (allowCampWingdrake && IsUnitUGm063(owner) &&
                    CRefAt<std::uint32_t>(owner, kOffUGimmickSpecialType) == 0xA8U) {
                    // Camp Transport Wingdrake (uGm063 / uGm063_200)
                    const std::uint8_t* po = reinterpret_cast<const std::uint8_t*>(owner) + kOffUGimmickPassiveObj;
                    if (CRefAt<std::uint8_t>(po, 0x78U) == 0U || CRefAt<std::uint8_t>(po, 0x79U) == 0U) {
                        continue;
                    }
                    // Quest-stage gate from uGm063::onMessage (0x1410236E0)
                    const std::int32_t stageGate = CRefAt<std::int32_t>(owner, kOffUGm063QuestStageGate);
                    if (stageGate >= 0 && sQuest && stageGate >= CRefAt<std::int32_t>(sQuest, 0x2A340U)) {
                        continue;
                    }
                    ReadWorldPosWithFallback(po + 0x50U, owner, objPos);
                    const float dx = objPos[0] - allyPos[0];
                    const float dy = objPos[1] - allyPos[1];
                    const float dz = objPos[2] - allyPos[2];
                    if (dx * dx + dz * dz > 420.0f * 420.0f || std::fabs(dy) > 300.0f) {
                        continue;
                    }
                    if (!PassesPassiveAngleCheck(po, allyPos, allyFwdXZ, objPos)) {
                        continue;
                    }
                    c.kind            = kInteractCampWingdrake;
                    c.rank            = 1;
                    c.host_active     = true;
                    c.dist_sq         = dx * dx + dy * dy + dz * dz;
                    c.gm_special_type = 0xA8U;
                    c.gm_prio_910     = CRefAt<std::uint32_t>(owner, 0x910U);
                    pushCandidate(c);
                } else if (allowWedgeBeetle && IsUnitGimmick(owner) &&
                           CRefAt<std::uint32_t>(owner, kOffUGimmickSpecialType) == 0x24U) {
                    // Wedge Beetle (uGimmick specialType == 0x24, msgType == 3 -> cRopeToTarzan / cWponRopeToTarzan)
                    if (curTarzanMode != 0U && owner == curTarzanGm) {
                        continue; // Avoid re-arming the beetle ally is already hanging from.
                    }
                    const std::uint8_t* po = reinterpret_cast<const std::uint8_t*>(owner) + kOffUGimmickPassiveObj;
                    if (CRefAt<std::uint8_t>(po, 0x78U) == 0U || CRefAt<std::uint8_t>(po, 0x79U) == 0U) {
                        continue;
                    }
                    ReadWorldPosWithFallback(po + 0x50U, owner, objPos);
                    const float dx = objPos[0] - allyPos[0];
                    const float dy = objPos[1] - (allyPos[1] + 130.0f);
                    const float dz = objPos[2] - allyPos[2];
                    const float distSq = dx * dx + dy * dy + dz * dz;
                    const bool exactAimMatch = (aimedTargetUnit != nullptr && owner == aimedTargetUnit);

                    bool beetleInAim = false;
                    if (exactAimMatch) {
                        beetleInAim = (distSq <= 2600.0f * 2600.0f);
                    } else if (allyAimingNow && distSq > 1.0f && distSq <= 2200.0f * 2200.0f) {
                        const float invDist = 1.0f / std::sqrt(distSq);
                        const float dot = (dx * invDist) * allyAimDir[0]
                                        + (dy * invDist) * allyAimDir[1]
                                        + (dz * invDist) * allyAimDir[2];
                        beetleInAim = (dot >= 0.85f);
                    }
                    if (!beetleInAim) {
                        continue;
                    }
                    c.kind            = kInteractWedgeBeetle;
                    c.rank            = exactAimMatch ? 0 : 1;
                    c.host_active     = true;
                    c.dist_sq         = distSq;
                    c.gm_special_type = 0x24U;
                    c.gm_prio_910     = CRefAt<std::uint32_t>(owner, 0x910U);
                    pushCandidate(c);
                }
            } else if (msgType == 2U && prioId != 1U && (allowGather || allowSlinger || wantInteractDiag) && IsUnitUGm000(owner)) {
                const bool isSlinger        = IsUGm000SlingerNode(owner);
                const std::uint32_t flagsE14 = CRefAt<std::uint32_t>(owner, kOffUGm000FlagsE14);
                const std::uint8_t* po      = reinterpret_cast<const std::uint8_t*>(owner) + kOffUGimmickPassiveObj;
                const std::uint8_t po78     = CRefAt<std::uint8_t>(po, 0x78U);
                const std::uint8_t po79     = CRefAt<std::uint8_t>(po, 0x79U);
                const bool hostActiveNow    = (po78 != 0U) && HasUGm000HostDrops(owner);
                const float respSec         = ReadUGm000RespawnSec(owner);
                ReadWorldPosWithFallback(po + 0x50U, owner, objPos);
                const float dx      = objPos[0] - allyPos[0];
                const float dy      = objPos[1] - allyPos[1];
                const float dz      = objPos[2] - allyPos[2];
                const float distXZ2 = dx * dx + dz * dz;

                if (isSlinger ? !allowSlinger : !allowGather) {
                    if (wantInteractDiag) {
                        recordNearDiag(owner, "policy", std::sqrt(distXZ2), dy, 1e30f, false, prioId,
                                       isSlinger, hostActiveNow, po78, po79, flagsE14, respSec);
                    }
                    continue;
                }
                if ((flagsE14 & 0x2000U) != 0U) {
                    if (wantInteractDiag) {
                        recordNearDiag(owner, "e14_disabled", std::sqrt(distXZ2), dy, 1e30f, false, prioId,
                                       isSlinger, hostActiveNow, po78, po79, flagsE14, respSec);
                    }
                    continue;
                }
                if (po79 == 0U) {
                    if (wantInteractDiag) {
                        recordNearDiag(owner, "po_inactive", std::sqrt(distXZ2), dy, 1e30f, false, prioId,
                                       isSlinger, hostActiveNow, po78, po79, flagsE14, respSec);
                    }
                    continue;
                }
                if (distXZ2 > kUGm000BroadPhaseMaxXZ * kUGm000BroadPhaseMaxXZ ||
                    std::fabs(dy) > kUGm000BroadPhaseMaxY) {
                    if (wantInteractDiag) {
                        recordNearDiag(owner, "range", std::sqrt(distXZ2), dy, 1e30f, false, prioId,
                                       isSlinger, hostActiveNow, po78, po79, flagsE14, respSec);
                    }
                    continue;
                }
                bool  collOverlap = false;
                float collGapCm   = 1e30f;
                const bool usedLiveCol = TestUGm000LiveCollOverlapSEH(
                    owner, cpObjCollGetDti, btnSx, btnSy0, btnSy1, btnSz, collOverlap, collGapCm);
                const bool inRange = usedLiveCol
                    ? collOverlap
                    : (distXZ2 <= kUGm000FallbackMaxXZ * kUGm000FallbackMaxXZ &&
                       std::fabs(dy) <= kUGm000FallbackMaxY);
                if (!inRange) {
                    if (wantInteractDiag) {
                        recordNearDiag(owner, "range", std::sqrt(distXZ2), dy, collGapCm, usedLiveCol, prioId,
                                       isSlinger, hostActiveNow, po78, po79, flagsE14, respSec);
                    }
                    continue;
                }
                if (!PassesPassiveAngleCheck(po, allyPos, allyFwdXZ, objPos)) {
                    if (wantInteractDiag) {
                        recordNearDiag(owner, "angle", std::sqrt(distXZ2), dy, collGapCm, usedLiveCol, prioId,
                                       isSlinger, hostActiveNow, po78, po79, flagsE14, respSec);
                    }
                    continue;
                }
                c.kind          = kInteractGather;
                c.rank          = 1;
                c.host_active   = hostActiveNow;
                c.dist_sq       = distXZ2 + dy * dy;
                c.gap_cm        = collGapCm;
                c.used_live_col = usedLiveCol;
                pushCandidate(c);
            } else if (msgType == 2U && allowCarve && (prioId == 3U || prioId == 7U || prioId == 8U)) {
                const bool isEnemy  = IsUnitEnemy(owner);
                const bool isDetach = !isEnemy && IsUnitUEmDetachParts(owner);
                if (!isEnemy && !isDetach) {
                    continue;
                }
                const std::uint32_t carveType = (prioId == 3U) ? 0U : ((prioId == 8U) ? 2U : 3U);
                if (isEnemy && carveType == 0U && fnEnemyIsDead(owner) == 0U) {
                    continue; // Main body carve requires dead monster (0x140AFE450)
                }

                const std::size_t hagOff = isDetach ? kOffUEmDetachHagitori : kOffUEnemyHagitori;
                const std::uint8_t* hag  = reinterpret_cast<const std::uint8_t*>(owner) + hagOff;

                const bool activeBit = ((CRefAt<std::uint32_t>(hag, 0xB18U) >> carveType) & 1U) != 0U;
                if ((carveType == 2U || carveType == 3U) && !activeBit) {
                    continue; // Live back-mine / back-net requires active knockdown window bit
                }

                const bool hostHasCarves = (CRefAt<std::uint8_t>(hag, 0xB00U) != 0U) ||
                                           (CRefAt<std::int32_t>(hag, 0xAFCU) > 0);
                const bool hostActiveNow = activeBit && hostHasCarves;

                // Match cEmPopHolder PassiveObject by entryId (hag+0x20 + p*0xA0, po+0x70 == entry+0x8C)
                const std::uint64_t poCount = std::min<std::uint64_t>(CRefAt<std::uint64_t>(hag, 0xA10U), 16ULL);
                const std::uint8_t* matchedPo = nullptr;
                for (std::uint64_t p = 0ULL; p < poCount; ++p) {
                    const std::uint8_t* candPo = hag + 0x20U + static_cast<std::size_t>(p) * 0xA0U;
                    if (CRefAt<std::uint32_t>(candPo, 0x70U) == entryId) {
                        matchedPo = candPo;
                        break;
                    }
                }
                if (matchedPo && (CRefAt<std::uint8_t>(matchedPo, 0x78U) == 0U ||
                                  CRefAt<std::uint8_t>(matchedPo, 0x79U) == 0U)) {
                    continue;
                }
                ReadWorldPosWithFallback(matchedPo ? (matchedPo + 0x50U) : nullptr, owner, objPos);
                const float dx = objPos[0] - allyPos[0];
                const float dy = objPos[1] - allyPos[1];
                const float dz = objPos[2] - allyPos[2];
                if (dx * dx + dz * dz > 400.0f * 400.0f || std::fabs(dy) > 220.0f) {
                    continue;
                }
                c.kind        = kInteractCarve;
                c.rank        = 2;
                c.is_detach   = isDetach;
                c.host_active = hostActiveNow;
                c.carve_type  = carveType;
                c.dist_sq     = dx * dx + dy * dy + dz * dz;
                pushCandidate(c);
            }
        }
    }

    if (candCount == 0U) {
        if (wantInteractDiag && nearDiag.gm != nullptr) {
            g_last_diag_log_ms = nowMs;
            Logf("[INTERACT-DIAG] B pressed (cmd0=0x%X, act=%d:%d) near uGm000=%p rejected=%s "
                 "(distXZ=%.1fcm, dy=%.1fcm, slinger=%u id=%u, prio=%u, po=%u/%u, e14=0x%X, hostAct=%u, resp=%.1fs, trans4E60=%llu).",
                 static_cast<unsigned>(cmdBits0),
                 CRefAt<std::int32_t>(ally, kOffUPlayerActionSet),
                 CRefAt<std::int32_t>(ally, kOffUPlayerActionId),
                 nearDiag.gm, nearDiag.reason, nearDiag.dist_xz, nearDiag.dy,
                 nearDiag.is_slinger ? 1U : 0U, static_cast<unsigned>(nearDiag.slinger_id),
                 static_cast<unsigned>(nearDiag.prio_id),
                 static_cast<unsigned>(nearDiag.po78), static_cast<unsigned>(nearDiag.po79),
                 static_cast<unsigned>(nearDiag.flags_e14), nearDiag.host_active ? 1U : 0U,
                 nearDiag.respawn_sec,
                 static_cast<unsigned long long>(CRefAt<std::uint64_t>(ctrl, 0x4E60U)));
        }
        g_ally.last_interact_kind.store(kInteractNone, std::memory_order_relaxed);
        return;
    }

    // Phase 2: Outside sActBtn->mCS, validate liveness & per-ally quota/snapshots and select best candidate.
    const ScannedCandidate* best = nullptr;
    for (std::size_t i = 0U; i < candCount; ++i) {
        const ScannedCandidate& c = cands[i];
        if (!c.owner || !IsUnitLive(c.owner)) {
            continue;
        }
        bool allowed = true;
        if (c.kind == kInteractGather) {
            const void* popPick    = reinterpret_cast<const std::uint8_t*>(c.owner) + kOffUGm000PopPickData;
            const float respawnSec = ReadUGm000RespawnSec(c.owner);
            allowed = EnsureAndCheckQuota(g_gm_quotas, c.owner, popPick, 0, 0U, c.host_active, true, respawnSec);
            if (!allowed && wantInteractDiag) {
                const std::uint8_t* po = reinterpret_cast<const std::uint8_t*>(c.owner) + kOffUGimmickPassiveObj;
                float gmPos[3] = {};
                ReadWorldPosWithFallback(po + 0x50U, c.owner, gmPos);
                const float dx = gmPos[0] - allyPos[0];
                const float dy = gmPos[1] - allyPos[1];
                const float dz = gmPos[2] - allyPos[2];
                recordNearDiag(c.owner, "quota", std::sqrt(dx * dx + dz * dz), dy,
                               c.gap_cm, c.used_live_col, c.prio_id,
                               IsUGm000SlingerNode(c.owner), c.host_active,
                               CRefAt<std::uint8_t>(po, 0x78U), CRefAt<std::uint8_t>(po, 0x79U),
                               CRefAt<std::uint32_t>(c.owner, kOffUGm000FlagsE14), respawnSec);
            }
        } else if (c.kind == kInteractCarve) {
            const std::size_t hagOff = c.is_detach ? kOffUEmDetachHagitori : kOffUEnemyHagitori;
            const std::uint8_t* hag  = reinterpret_cast<const std::uint8_t*>(c.owner) + hagOff;
            const void* popPick      = hag + 0xA20U;
            const std::int32_t  rem  = CRefAt<std::int32_t>(hag, 0xAFCU);
            const std::uint8_t  inf  = CRefAt<std::uint8_t>(hag, 0xB00U);
            allowed = EnsureAndCheckQuota(g_carve_quotas, c.owner, popPick, rem, inf, c.host_active, false);
        }
        if (!allowed) {
            continue;
        }
        if (!best || c.rank < best->rank || (c.rank == best->rank && c.dist_sq < best->dist_sq)) {
            best = &c;
        }
    }

    if (!best) {
        if (wantInteractDiag && nearDiag.gm != nullptr) {
            g_last_diag_log_ms = nowMs;
            Logf("[INTERACT-DIAG] B pressed (cmd0=0x%X, act=%d:%d) near uGm000=%p rejected=%s "
                 "(distXZ=%.1fcm, dy=%.1fcm, gap=%.1fcm, liveCol=%u, slinger=%u id=%u, hostAct=%u, resp=%.1fs, trans4E60=%llu).",
                 static_cast<unsigned>(cmdBits0),
                 CRefAt<std::int32_t>(ally, kOffUPlayerActionSet),
                 CRefAt<std::int32_t>(ally, kOffUPlayerActionId),
                 nearDiag.gm, nearDiag.reason, nearDiag.dist_xz, nearDiag.dy,
                 nearDiag.gap_cm, nearDiag.used_live_col ? 1U : 0U,
                 nearDiag.is_slinger ? 1U : 0U, static_cast<unsigned>(nearDiag.slinger_id),
                 nearDiag.host_active ? 1U : 0U, nearDiag.respawn_sec,
                 static_cast<unsigned long long>(CRefAt<std::uint64_t>(ctrl, 0x4E60U)));
        }
        g_ally.last_interact_kind.store(kInteractNone, std::memory_order_relaxed);
        return;
    }

    g_ally.last_interact_kind.store(best->kind, std::memory_order_relaxed);

    // Phase 3: Build read-only message and arm ally's transition caches + cButtonMessage directly.
    if (best->msg_type == 2U) {
        ActBtnMsg2 msg{};
        BuildActBtnMsg2ReadOnly(ally, *best, msg);
        const bool armed = DispatchActBtnMsg2Direct(ally, ctrl, msg);
        if (wantInteractDiag && best->kind == kInteractGather) {
            if (!armed) {
                g_last_diag_log_ms = nowMs;
                const std::uint8_t* btnMsgDiag = reinterpret_cast<const std::uint8_t*>(ally) + kOffUPlayerBtnMsg;
                Logf("[INTERACT-DIAG] B pressed (cmd0=0x%X, act=%d:%d) uGm000=%p dispatch_no_match "
                     "(dist=%.1fcm, gap=%.1fcm, liveCol=%u, prio=%u, slingerId=%u, pickMot=%u, pickItem=%u, full=%u, trans4E60=%llu, "
                     "slot1=%d, sf1=0x%X, sf7=0x%X, bypass=%u).",
                     static_cast<unsigned>(cmdBits0),
                     CRefAt<std::int32_t>(ally, kOffUPlayerActionSet),
                     CRefAt<std::int32_t>(ally, kOffUPlayerActionId),
                     best->owner, std::sqrt(best->dist_sq), best->gap_cm,
                     best->used_live_col ? 1U : 0U,
                     static_cast<unsigned>(msg.f10), static_cast<unsigned>(msg.f14),
                     static_cast<unsigned>(msg.f18), static_cast<unsigned>(msg.f1c),
                     static_cast<unsigned>(msg.f24),
                     static_cast<unsigned long long>(CRefAt<std::uint64_t>(ctrl, 0x4E60U)),
                     CRefAt<std::int32_t>(btnMsgDiag, kOffCBtnMsgSlot1State),
                     static_cast<unsigned>(CRefAt<std::uint32_t>(ally, kOffUPlayerSpecialFlags1)),
                     static_cast<unsigned>(CRefAt<std::uint32_t>(ally, kOffUPlayerSpecialFlags7)),
                     static_cast<unsigned>((CRefAt<std::uint32_t>(ally, 0x8948U) >> 5) & 1U));
            } else {
                g_pending_armed_diag.pending       = true;
                g_pending_armed_diag.gm            = best->owner;
                g_pending_armed_diag.dist_cm       = std::sqrt(best->dist_sq);
                g_pending_armed_diag.gap_cm        = best->gap_cm;
                g_pending_armed_diag.used_live_col = best->used_live_col;
                g_pending_armed_diag.slinger_id    = msg.f14;
                g_pending_armed_diag.prio          = msg.f10;
                g_pending_armed_diag.pick_mot      = msg.f18;
                g_pending_armed_diag.pick_item     = msg.f1c;
                g_pending_armed_diag.is_full       = msg.f24;
            }
        }
    } else if (best->msg_type == 3U) {
        ActBtnMsg3 msg{};
        BuildActBtnMsg3ReadOnly(*best, msg);
        DispatchActBtnMsg3Direct(ally, ctrl, msg);
    } else if (best->msg_type == 5U) {
        ActBtnMsg5 msg{};
        msg.vft   = reinterpret_cast<void*>(g_base + kRvaVftActBtnMsg5);
        msg.owner = best->owner;
        DispatchActBtnMsg5Direct(ally, ctrl, msg);
    }
}

bool HandleAllyUGm000OnMessage(void* gm, void* msg) {
    if (!gm || !msg) return false;
    void* ally = g_ally.player.load(std::memory_order_acquire);
    if (!ally) return false;

    const std::uint32_t msgId = GetUnitMsgId(msg);
    if (msgId == 0x0DU || msgId == 0x0FU || msgId == 0x46U) {
        // 0x0D = hover HUD, 0x0F = gather/pickup START, 0x46 = CANCEL (0x141CF31C0 clears gm+0xE14 bit 4 unconditionally!)
        return CRefAt<void*>(msg, 8U) == ally;
    }

    if (msgId == 0x0EU) {
        // 0x0E = gather/pickup COMMIT (sent by 0x14179FBB0)
        if (CRefAt<void*>(msg, 8U) != ally) {
            return false;
        }
        CommitAllyUGm000Pickup(gm);
        return true;
    }

    if (msgId == 0x2EU) {
        return IsCase2EFromAlly(msg, ally);
    }
    return false;
}

bool HandleAllyGimmickOnMessage(void* gm, void* msg) {
    if (!gm || !msg) return false;
    void* ally = g_ally.player.load(std::memory_order_acquire);
    if (!ally) return false;

    const std::uint32_t msgId = GetUnitMsgId(msg);
    if (msgId == 0x0DU || msgId == 0x0FU || msgId == 0x46U) {
        return CRefAt<void*>(msg, 8U) == ally;
    }

    if (msgId == 0x0EU) {
        if (CRefAt<void*>(msg, 8U) != ally) {
            return false;
        }
        // Defense-in-depth if uGimmick::onMessage is reached directly on a uGm000
        if (IsUnitUGm000(gm)) {
            CommitAllyUGm000Pickup(gm);
        }
        return true;
    }

    if (msgId == 0x2EU) {
        return IsCase2EFromAlly(msg, ally);
    }
    return false;
}

bool HandleAllyEnemyOnMessage(void* enemy, void* msg) {
    return HandleAllyCarveUnitOnMessage(enemy, kOffUEnemyHagitori, "uEnemy", msg);
}

bool HandleAllyDetachPartsOnMessage(void* part, void* msg) {
    return HandleAllyCarveUnitOnMessage(part, kOffUEmDetachHagitori, "uEmDetachParts", msg);
}

bool HandleAllyLifeRideRequest(void* enemy, void* player) {
    if (!enemy || !player || !g_base) return false;
    void* ally = g_ally.player.load(std::memory_order_acquire);
    if (!ally || player != ally) {
        return false;
    }

    // Replicate local Wingdrake hitch from 0x141CC6980 WITHOUT sMhNetwork broadcast or host kick.
    if ((CRefAt<std::uint8_t>(ally, kOffUnitTagBit) & 1U) != 0U) {
        void* mgr = reinterpret_cast<std::uint8_t*>(enemy) + kOffUEnemyLifeRideMgr;
        void* curRider = EngineFn<FnLifeRideGetRider_t>(g_base, kRvaFnLifeRideGetRider)(mgr);
        if (!curRider) {
            EngineFn<FnLifeRideAttach_t>(g_base, kRvaFnLifeRideAttach)(mgr, ally);
        }
    }
    return true;
}

bool HandleAllyCancelSlot1(void* btnMsg) {
    if (!btnMsg || !g_base) return false;
    void* ally = g_ally.player.load(std::memory_order_acquire);
    if (!ally || CRefAt<void*>(btnMsg, kOffCBtnMsgPlayerPtr) != ally) {
        return false;
    }

    // Replicate cButtonMessage::cancelSlot1 (0x14179F400) for ally WITHOUT calling 0x141AD94B0(sMhGUI::Instance).
    if (CRefAt<std::int32_t>(btnMsg, kOffCBtnMsgSlot1State) == 2) {
        void* owner = CRefAt<void*>(btnMsg, kOffCBtnMsgOwnerSlot1);
        if (owner && IsUnitLive(owner)) {
            void** ownerVft = CRefAt<void**>(owner, 0U);
            if (ownerVft && ownerVft[0xA0U / 8U]) {
                struct CancelMsg {
                    void* vft;
                    void* player;
                };
                CancelMsg msg{};
                msg.vft    = reinterpret_cast<void*>(g_base + kRvaVftActBtnMsgCancel);
                msg.player = ally;
                reinterpret_cast<FnUnitOnMessage_t>(ownerVft[0xA0U / 8U])(owner, &msg);
            }
        }
        RefAt<std::int32_t>(btnMsg, kOffCBtnMsgSlot1State) = 0;
    }
    return true;
}

bool BeginAllyYokuryuWarpOnEnter(void* transObj, void*& outGm, std::uint8_t& outSavedD10) {
    outGm       = nullptr;
    outSavedD10 = 0U;
    if (!transObj || !g_base) return false;

    void* ally = g_ally.player.load(std::memory_order_acquire);
    if (!ally) return false;

    void* pl10 = CRefAt<void*>(transObj, 0x10U);
    void* pl28 = CRefAt<void*>(transObj, 0x28U);
    if (pl10 != ally && pl28 != ally) {
        return false;
    }

    void* gm = CRefAt<void*>(ally, kOffUPlayerBtnMsgSlot2Owner);
    if (!IsUnitLive(gm)) {
        return false;
    }

    g_ally.scene_camp_wingdrakes.fetch_add(1, std::memory_order_relaxed);
    const bool isIntro200 = IsUnitUGm063_200(gm);
    Logf("[INTERACT] Ally triggered Camp Wingdrake uGm063=%p (uGm063_200=%u).",
         gm, isIntro200 ? 1U : 0U);

    if (isIntro200) {
        // Isolate uGm063_200 +0xD10 (intro drop used flag) so Ally riding before Host
        // never clobbers Host's mode=0xC Castle Schrade / Safi / Alatreon intro drop.
        outGm       = gm;
        outSavedD10 = CRefAt<std::uint8_t>(gm, kOffUGm063IntroUsedFlag);
        RefAt<std::uint8_t>(gm, kOffUGm063IntroUsedFlag) = g_ally.ally_used_gm063_intro ? 1U : 0U;
        return true;
    }
    return false;
}

void EndAllyYokuryuWarpOnEnter(void* gm, std::uint8_t savedD10, bool didSwap) {
    if (!didSwap || !gm || !IsUnitLive(gm)) {
        return;
    }
    g_ally.ally_used_gm063_intro = (CRefAt<std::uint8_t>(gm, kOffUGm063IntroUsedFlag) != 0U);
    RefAt<std::uint8_t>(gm, kOffUGm063IntroUsedFlag) = savedD10;
}

bool HandleAllyModoridamaUpdate(void* act, bool origRes) {
    if (origRes || !act || !g_base) {
        return origRes;
    }
    void* ally = g_ally.player.load(std::memory_order_acquire);
    if (!ally || CRefAt<void*>(act, 0x28U) != ally || !IsUnitLive(ally)) {
        return origRes;
    }

    // Exact fade-wait stall point in cActUseItemModoridama::onUpdate (0x1417A8040):
    // case 4 -> sets act+0x34 = 5, act+0x80 = 1; case 5/6 ticks act+0x84 down to <= 0.0f,
    // then 0x1417A8940..0x1417A8987 polls global Host screen-fade byte DAT_14500DED0+0x204 forever.
    const std::int32_t state = CRefAt<std::int32_t>(act, 0x34U);
    const std::uint8_t lifted = CRefAt<std::uint8_t>(act, 0x80U);
    const float timer = CRefAt<float>(act, 0x84U);
    if (state < 5 || lifted == 0U || timer > 0.0f) {
        return false;
    }

    if (!g_cfg.enable_farcaster_warp.load(std::memory_order_relaxed)) {
        Logf("[INTERACT] Ally Farcaster warp disabled; ending Modoridama action cleanly without softlock.");
        return true;
    }

    FastTravelMsg48 msg{};
    msg.vft         = reinterpret_cast<void*>(g_base + kRvaVftMsgFastTravel48);
    msg.unk08       = 0ULL;
    msg.destQuat[3] = 1.0f;
    msg.mode        = 7;

    void* sArea = ReadGlobalPtr(g_base, kRvaGlobalSMhArea);
    const std::int32_t areaId = sArea ? CRefAt<std::int32_t>(sArea, kOffSMhAreaAreaId) : -1;
    if (areaId == 0xCA) {
        msg.mode = 5; // st202 Special Arena
    }

    if (areaId == kAreaIdTrainingArea) {
        // Exact st504 branch (0x1417A8A25..0x1417A8A8C)
        msg.destPos[0]  = CRefAt<float>(ally, 0x13C80U);
        msg.destPos[1]  = CRefAt<float>(ally, 0x13C84U);
        msg.destPos[2]  = CRefAt<float>(ally, 0x13C88U);
        msg.destPos[3]  = 0.0f;
        msg.destQuat[0] = CRefAt<float>(ally, 0x13C90U);
        msg.destQuat[1] = CRefAt<float>(ally, 0x13C94U);
        msg.destQuat[2] = CRefAt<float>(ally, 0x13C98U);
        msg.destQuat[3] = CRefAt<float>(ally, 0x13C9CU);
    } else {
        // Exact nearest unlocked camp lookup (0x1417A8A9A..0x1417A8C67)
        const std::int32_t sessIdx =
            EngineFn<FnUPlayerGetIndexInSession_t>(g_base, kRvaFnUPlayerGetIndexInSession)(ally, 0x80U);
        std::int32_t campSlot =
            EngineFn<FnSessionToCampSlot_t>(g_base, kRvaFnSessionToCampSlot)(sessIdx);
        if (campSlot < 0 || campSlot >= 4) {
            campSlot = 0;
        }

        void* sCampList = ReadGlobalPtr(g_base, kRvaGlobalSCampList);
        void* bestCampInfo = nullptr;
        float bestDistSq   = 1e30f;

        if (sCampList && sArea) {
            const float ax = CRefAt<float>(ally, kOffUPlayerPos + 0U);
            const float ay = CRefAt<float>(ally, kOffUPlayerPos + 4U);
            const float az = CRefAt<float>(ally, kOffUPlayerPos + 8U);
            auto fnCampUnlocked = EngineFn<FnUPlayerU8_t>(g_base, kRvaFnCampIsUnlocked);
            auto fnGetCampSpawn = EngineFn<FnAreaGetCampSpawn_t>(g_base, kRvaFnAreaGetCampSpawn);
            const std::size_t slotOff = static_cast<std::size_t>(campSlot) * 0x10U;

            for (std::size_t i = 0U; i < kMaxSCampListEntries; ++i) {
                void* campGm = CRefAt<void*>(sCampList, kOffSCampListEntries + i * kStrideSCampListEntry);
                if (!IsUnitLive(campGm) || fnCampUnlocked(campGm) == 0U) {
                    continue;
                }
                std::int32_t campIdx = CRefAt<std::int32_t>(campGm, 0xC24U);
                if (campIdx == -1) {
                    campIdx = 0;
                }
                if (campIdx < 0) {
                    continue;
                }
                void* campInfo = fnGetCampSpawn(sArea, static_cast<std::uint32_t>(campIdx));
                if (!campInfo) {
                    continue;
                }
                const float cx     = CRefAt<float>(campInfo, slotOff + 0U);
                const float cy     = CRefAt<float>(campInfo, slotOff + 4U);
                const float cz     = CRefAt<float>(campInfo, slotOff + 8U);
                const float yawDeg = CRefAt<float>(campInfo, 0x100U);
                if (cx == 0.0f && cy == 0.0f && cz == 0.0f && yawDeg == 0.0f) {
                    continue;
                }
                const float dx = ax - cx;
                const float dy = ay - cy;
                const float dz = az - cz;
                const float d2 = dx * dx + dy * dy + dz * dz;
                if (d2 < bestDistSq) {
                    bestDistSq   = d2;
                    bestCampInfo = campInfo;
                }
            }
        }

        if (bestCampInfo) {
            const std::size_t slotOff = static_cast<std::size_t>(campSlot) * 0x10U;
            msg.destPos[0] = CRefAt<float>(bestCampInfo, slotOff + 0U);
            msg.destPos[1] = CRefAt<float>(bestCampInfo, slotOff + 4U);
            msg.destPos[2] = CRefAt<float>(bestCampInfo, slotOff + 8U);
            msg.destPos[3] = 0.0f;
            const float halfRad = CRefAt<float>(bestCampInfo, 0x100U) * 0.0174532925f * 0.5f;
            msg.destQuat[0] = 0.0f;
            msg.destQuat[1] = std::sin(halfRad);
            msg.destQuat[2] = 0.0f;
            msg.destQuat[3] = std::cos(halfRad);
        } else {
            // Exact fallback (0x1417A8CCE): return to saved launch transform (act+0x70, negated X/Z basis).
            msg.destPos[0] = CRefAt<float>(act, 0x70U);
            msg.destPos[1] = CRefAt<float>(act, 0x74U);
            msg.destPos[2] = CRefAt<float>(act, 0x78U);
            msg.destPos[3] = 0.0f;
            const float rx[3] = {-CRefAt<float>(act, 0x40U), -CRefAt<float>(act, 0x44U), -CRefAt<float>(act, 0x48U)};
            const float ry[3] = { CRefAt<float>(act, 0x50U),  CRefAt<float>(act, 0x54U),  CRefAt<float>(act, 0x58U)};
            const float rz[3] = {-CRefAt<float>(act, 0x60U), -CRefAt<float>(act, 0x64U), -CRefAt<float>(act, 0x68U)};
            BasisRowsToQuaternion(rx, ry, rz, msg.destQuat);
        }
    }

    void** allyVft = CRefAt<void**>(ally, 0U);
    if (allyVft && allyVft[0xA0U / 8U]) {
        reinterpret_cast<FnUnitOnMessage_t>(allyVft[0xA0U / 8U])(ally, &msg);
    }

    g_ally.scene_farcaster_warps.fetch_add(1, std::memory_order_relaxed);
    Logf("[INTERACT] Ally Farcaster fast-travel dispatched (area=0x%X, mode=%d, dest=%.1f, %.1f, %.1f).",
         static_cast<unsigned>(areaId), msg.mode, msg.destPos[0], msg.destPos[1], msg.destPos[2]);
    return true;
}

} // namespace mhw_ally
