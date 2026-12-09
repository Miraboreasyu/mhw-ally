#include "ally_interact.h"

#include "ally_input.h"
#include "ally_pouch.h"
#include "ally_sim.h"
#include "ally_state.h"
#include "engine_1523.h"
#include "game_hooks.h"
#include "log.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <mutex>
#include <optional>
#include <unordered_map>
#include <utility>
#include <vector>

namespace mhw_ally {
namespace {

std::unordered_map<const void*, std::int32_t> g_wedge_scores[kMaxLocalPlayers];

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

struct FastTravelMsg48 {
    void*         vft;         // +0x00: kRvaVftMsgFastTravel48 (0x30BBCF8U)
    std::uint64_t unk08;       // +0x08: 0
    float         destPos[4];  // +0x10: x, y, z, 0
    float         destQuat[4]; // +0x20: x, y, z, w
    std::int32_t  mode;        // +0x30: 7 = Farcaster camp, 5 = st202
    std::uint32_t pad34;       // +0x34: 0
};
static_assert(sizeof(FastTravelMsg48) == 0x38U, "FastTravelMsg48 layout mismatch");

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

void ResetSActBtnHistoryLocked(LocalPlayerContext& ctx) {
    RefAt<std::uint64_t>(ctx.interact.sactbtn_tail.regionA, kOffSActBtnPrevCount - kOffSActBtnPerPlayerA) = 0;
    RefAt<void*>(ctx.interact.sactbtn_tail.regionA, kOffSActBtnPrevSelected - kOffSActBtnPerPlayerA) = nullptr;
    ++ctx.interact.sactbtn_history_gen;
}

void ResetAllySActBtnHistory(LocalPlayerContext& ctx) {
    std::lock_guard<std::mutex> lock(ctx.interact.push_mutex);
    ResetSActBtnHistoryLocked(ctx);
}

void ClearSActBtnSelection(LocalPlayerContext& ctx, bool keepKind = false) {
    ResetAllySActBtnHistory(ctx);
    if (!keepKind) ctx.telemetry.last_interact_kind.store(kInteractNone, std::memory_order_relaxed);
}

void HideSActBtnHudForViewedAlly(const LocalPlayerContext& ctx, const void* sActBtn) {
    if (&ctx != g_focus.GetViewFocusContext() || !g_focus.IsViewingAlly()) return;
    void* hud = CRefAt<void*>(sActBtn, kOffSActBtnHud);
    void* unit = hud ? CRefAt<void*>(hud, 0x30U) : nullptr;
    if (IsUnitLive(unit)) RefAt<std::uint32_t>(unit, 0x14U) &= ~0x10U;
}

std::uint32_t NextPrivateRand32Locked(LocalPlayerContext& ctx, const void* saltPtr) {
    // Decode the stored state so Slot 1 keeps its original random sequence.
    constexpr std::uint64_t kStateMask = 0x9E3779B97F4A7C15ULL;
    const auto salt = reinterpret_cast<std::uintptr_t>(saltPtr) + kStateMask;
    std::uint64_t x = ctx.interact.rng_state ^ kStateMask ^ salt;
    if (x == 0ULL) {
        x = 0xD1B54A32D192ED03ULL;
    }
    x ^= x >> 12;
    x ^= x << 25;
    x ^= x >> 27;
    ctx.interact.rng_state = x ^ kStateMask;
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

bool IsUnitWedgeBeetle(const void* unit) {
    return IsUnitByDti(unit, kRvaDtiUAnimal036);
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

LocalPlayerContext* FindInteractionSender(const void* msg, std::uint32_t msgId) {
    if (msgId == 0x2EU) {
        const void* hitInfo = CRefAt<void*>(msg, 0x10U);
        if (!hitInfo) return nullptr;
        const void* overlap = CRefAt<void*>(hitInfo, 0x20U);
        if (auto* ctx = g_players.FindAllyByPlayer(overlap)) return ctx;
        auto* ctx = g_players.FindAllyByCam(overlap);
        return ctx && IsUnitLive(overlap) ? ctx : nullptr;
    }
    if (msgId == 0x0DU || msgId == 0x0EU || msgId == 0x0FU || msgId == 0x46U) {
        return g_players.FindAllyByPlayer(CRefAt<void*>(msg, 8U));
    }
    return nullptr;
}

void CheckAllyPassiveObjectSafe(LocalPlayerContext& ctx, const void* livePo, bool forceActive = false) {
    alignas(16) std::uint8_t poCopy[0x80U];
    std::memcpy(poCopy, livePo, sizeof(poCopy));
    if (forceActive) poCopy[0x78U] = 1U;
    std::memset(poCopy + 0x20U, 0, 0x10U);
    poCopy[0x7AU] = 0U;
    poCopy[0x7BU] = 0U;

    SimContextScope execScope(&ctx);
    EngineFn<FnVoidPtr_t>(g_base, kRvaFnPassiveObjectCheck)(poCopy);
}

std::uint64_t CarvePassiveObjectCount(const void* hag) {
    return std::min<std::uint64_t>(CRefAt<std::uint64_t>(hag, 0xA10U), 16ULL);
}

const std::uint8_t* CarvePassiveObject(const void* hag, std::uint64_t index) {
    return static_cast<const std::uint8_t*>(hag) + 0x20U + index * 0xA0U;
}

void CheckAllyEmPopHolderSafe(LocalPlayerContext& ctx, const void* hag, std::uint32_t carveType) {
    if (EngineFn<FnEmPopHolderCanCarve_t>(g_base, kRvaFnEmPopHolderCanCarve)(
            const_cast<void*>(hag), carveType) == 0U) {
        return;
    }
    const auto count = CarvePassiveObjectCount(hag);
    for (std::uint64_t i = 0; i < count; ++i) {
        const auto* po = CarvePassiveObject(hag, i);
        if (CRefAt<std::uint32_t>(po, 0x80U) == carveType) CheckAllyPassiveObjectSafe(ctx, po);
    }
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

void SnapshotPopPickDataLocked(NodeQuota& quota, const void* popPickData,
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

bool RollItemLotteryPrivateLocked(LocalPlayerContext& ctx, const void* lottery, const void* saltPtr,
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
    const std::uint32_t roll = NextPrivateRand32Locked(ctx, saltPtr) % totalWeight;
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

bool EnsureAndCheckQuota(LocalPlayerContext& ctx, std::unordered_map<const void*, NodeQuota>& map,
                         const void* key,
                         const void* popPickData,
                         std::int32_t remOverride,
                         std::uint8_t infOverride,
                         bool hostActiveNow,
                         bool allowRespawnRefresh,
                         float respawnSec = 0.0f) {
    std::lock_guard<std::mutex> lock(ctx.interact.quota_mutex);
    auto it = map.find(key);
    if (it == map.end()) {
        if (!hostActiveNow) {
            return false;
        }
        NodeQuota q{};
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

bool TryConsumePrivateQuotaAndResolveItem(LocalPlayerContext& ctx, std::unordered_map<const void*, NodeQuota>& map,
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

    std::lock_guard<std::mutex> lock(ctx.interact.quota_mutex);
    auto [it, inserted] = map.emplace(key, NodeQuota{});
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
        if (lottery && RollItemLotteryPrivateLocked(ctx, lottery, key, outItemId, outCount)) {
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

void CommitAllyUGm000Pickup(LocalPlayerContext& ctx, void* gm) {
    const void* popPick   = reinterpret_cast<const std::uint8_t*>(gm) + kOffUGm000PopPickData;
    const float respawnSec = ReadUGm000RespawnSec(gm);
    std::uint32_t itemId  = 0U;
    std::uint32_t itemCnt = 0U;
    std::int32_t  rem     = 0;
    if (!TryConsumePrivateQuotaAndResolveItem(ctx, ctx.interact.gm_quotas, gm, popPick, 0, 0U, itemId, itemCnt, rem, respawnSec)) {
        return;
    }

    const bool isSlinger = IsUGm000SlingerNode(gm);
    if (isSlinger) {
        ctx.interact.has_picked_slinger = true;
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
        if (itemId > 0U && itemCnt > 0U && ctx.policy.use_virtual_pouch.load(std::memory_order_relaxed)) {
            ctx.inventory.pouch.Modify(itemId, static_cast<std::int32_t>(itemCnt));
        }
        Logf("[INTERACT] Ally gathered item=%u x%u from uGm000=%p (allyRem=%d; host untouched).",
             static_cast<unsigned>(itemId), static_cast<unsigned>(itemCnt), gm, rem);
    } else {
        Logf("[INTERACT] Ally picked special node uGm000=%p (allyRem=%d; host untouched).", gm, rem);
    }
    ctx.telemetry.scene_pickups.fetch_add(1, std::memory_order_relaxed);
}

bool HandleAllyCarveUnitOnMessage(void* unit, std::size_t hagOff, const char* unitTag, void* msg) {
    if (!unit || !msg) return false;
    const std::uint32_t msgId = GetUnitMsgId(msg);
    auto* sender = FindInteractionSender(msg, msgId);
    if (!sender) return false;
    auto& ctx = *sender;
    if (msgId == 0x0DU) {
        // 0x0D = hover HUD; pass through only when the sender Ally is the viewed player.
        return !(sender == g_focus.GetViewFocusContext() && CurrentAllyContext() == sender);
    }
    if (msgId == 0x0FU || msgId == 0x46U) {
        return true;
    }

    if (msgId == 0x0EU) {
        const std::uint8_t* hag     = reinterpret_cast<const std::uint8_t*>(unit) + hagOff;
        const std::uint8_t* popPick = hag + 0xA20U;
        const std::int32_t  remCarv = CRefAt<std::int32_t>(hag, 0xAFCU);
        const std::uint8_t  infCarv = CRefAt<std::uint8_t>(hag, 0xB00U);
        std::uint32_t itemId  = 0U;
        std::uint32_t itemCnt = 0U;
        std::int32_t  rem     = 0;
        if (TryConsumePrivateQuotaAndResolveItem(ctx, ctx.interact.carve_quotas, unit, popPick, remCarv, infCarv,
                                                 itemId, itemCnt, rem)) {
            if (itemId > 0U && itemCnt > 0U && ctx.policy.use_virtual_pouch.load(std::memory_order_relaxed)) {
                ctx.inventory.pouch.Modify(itemId, static_cast<std::int32_t>(itemCnt));
            }
            ctx.telemetry.scene_carves.fetch_add(1, std::memory_order_relaxed);
            Logf("[INTERACT] Ally carved item=%u x%u from %s=%p (allyRem=%d; host untouched).",
                 static_cast<unsigned>(itemId), static_cast<unsigned>(itemCnt), unitTag, unit, rem);
        }
        return true;
    }

    if (msgId == 0x2EU) {
        const auto* hag = static_cast<const std::uint8_t*>(unit) + hagOff;
        const auto* hitInfo = CRefAt<void*>(msg, 0x10U);
        const auto* srcNode = hitInfo ? CRefAt<void*>(hitInfo, 0x80U) : nullptr;
        const auto tag = srcNode ? CRefAt<std::uint32_t>(srcNode, 0x28U) : 0U;
        if (hagOff == kOffUEmDetachHagitori) {
            CheckAllyEmPopHolderSafe(ctx, hag, 0U);
        } else if (tag == 1U) {
            CheckAllyPassiveObjectSafe(ctx, static_cast<const std::uint8_t*>(unit) + kOffUEnemyLifeRideMgr + 0x40U);
        } else {
            CheckAllyEmPopHolderSafe(ctx, hag, (tag >= 2U && tag <= 4U) ? tag : 0U);
        }
        return true;
    }
    return false;
}

struct InteractPolicy {
    std::uint32_t mask;
    std::int32_t preferKind = kInteractNone;

    bool Allows(std::uint32_t bit) const { return (mask & bit) != 0U; }
};

InteractPolicy ResolveInteractPolicy(LocalPlayerContext& ctx, const AllyFrameInput& input) {
    if (input.is_mirror) {
        const void* pad = ReadGlobalPtr(g_base, kRvaGlobalSMhPad);
        if (pad && ((CRefAt<std::uint32_t>(pad, 0xE68U) | CRefAt<std::uint32_t>(pad, 0xE88U)) & 2U) != 0U) {
            return {0U};
        }
    }

    const auto globalMask = ctx.policy.interact_allow_mask.load(std::memory_order_relaxed);
    switch (input.interact_policy) {
    case MHW_ALLY_INTERACT_POLICY_SUPPRESS_ALL:
        return {0U};
    case MHW_ALLY_INTERACT_POLICY_ALLOW_MASK:
        return {input.interact_allow_mask};
    case MHW_ALLY_INTERACT_POLICY_PREFER_KIND:
        return {input.interact_allow_mask != 0U ? input.interact_allow_mask : globalMask,
                input.interact_target_kind};
    default:
        return {ctx.policy.enable_scene_interact.load(std::memory_order_relaxed)
                    ? globalMask & input.interact_allow_mask : 0U};
    }
}

struct InteractAim {
    float pos[3];
    const void* currentBeetle;
};

InteractAim ReadInteractAim(const void* ally) {
    InteractAim aim{};
    ReadWorldPosWithFallback(nullptr, ally, aim.pos);
    aim.currentBeetle = CRefAt<std::uint32_t>(ally, 0xE5C0U) != 0U ? CRefAt<void*>(ally, 0xE4F0U) : nullptr;
    return aim;
}

bool IsWithinSupplementRange(const float pos[3], const InteractAim& aim, float maxXZ, float maxY) {
    const float dx = pos[0] - aim.pos[0];
    const float dz = pos[2] - aim.pos[2];
    return dx * dx + dz * dz <= maxXZ * maxXZ && std::fabs(pos[1] - aim.pos[1]) <= maxY;
}

struct TrackedOwners {
    const void* owners[32]{};
    std::size_t count = 0;

    bool Contains(const void* owner) const {
        return std::find(owners, owners + count, owner) != owners + count;
    }
};

TrackedOwners SnapshotTrackedOwners(LocalPlayerContext& ctx) {
    TrackedOwners tracked{};
    std::lock_guard<std::mutex> lock(ctx.interact.quota_mutex);
    for (const auto* quotas : {&ctx.interact.gm_quotas, &ctx.interact.carve_quotas}) {
        for (const auto& [owner, quota] : *quotas) {
            if (tracked.count == std::size(tracked.owners)) return tracked;
            if (quota.remaining != 0 && !tracked.Contains(owner)) tracked.owners[tracked.count++] = owner;
        }
    }
    return tracked;
}

struct SceneCandidate {
    std::uint32_t entryId = 0;
    void* owner = nullptr;
    const std::uint8_t* hag = nullptr;
    AllyInteractKind kind = kInteractNone;
    bool hostActive = false;
    float pos[3]{};
};

const std::uint8_t* FindCarvePassiveObject(const void* hag, std::uint32_t entryId) {
    const auto count = CarvePassiveObjectCount(hag);
    for (std::uint64_t i = 0; i < count; ++i) {
        const auto* po = CarvePassiveObject(hag, i);
        if (CRefAt<std::uint32_t>(po, 0x70U) == entryId) return po;
    }
    return nullptr;
}

bool EnemyIsDead(void* enemy) {
    return EngineFn<FnUEnemyIsDead_t>(g_base, kRvaFnUEnemyIsDead)(enemy) != 0U;
}

bool CanUseCampWingdrake(const void* owner) {
    const auto stageGate = CRefAt<std::int32_t>(owner, kOffUGm063QuestStageGate);
    const void* quest = ReadGlobalPtr(g_base, kRvaGlobalSQuest);
    return stageGate < 0 || !quest || stageGate < CRefAt<std::int32_t>(quest, 0x2A340U);
}

bool ClassifyCandidate(const void* entry, const PushedCand* pushed, const InteractPolicy& policy,
                       const InteractAim& aim, const TrackedOwners& tracked, const void* ally,
                       SceneCandidate& candidate) {
    void* owner = CRefAt<void*>(entry, 0x40U);
    if (!owner || owner == ally || !IsUnitLive(owner)) return false;
    const auto msgType = CRefAt<std::uint32_t>(entry, 0x88U);
    const auto prio = CRefAt<std::uint32_t>(entry, 0x80U);
    const auto* unit = static_cast<const std::uint8_t*>(owner);
    candidate.owner = owner;
    candidate.entryId = CRefAt<std::uint32_t>(entry, 0x8CU);

    if (pushed) std::copy_n(pushed->pos, 3, candidate.pos);
    if (msgType == 5U && prio == 0x0BU && pushed && policy.Allows(MHW_ALLY_INTERACT_MASK_WINGDRAKE) &&
        IsUnitEnemy(owner) &&
        IsWingdrakeMonsterId(EngineFn<FnMonsterGetId_t>(g_base, kRvaFnMonsterGetId)(owner)) &&
        !EnemyIsDead(owner) && !IsUnitLive(CRefAt<void*>(owner, kOffUEnemyLifeRideMgr + 0x20U))) {
        candidate.kind = kInteractWingdrake;
        return true;
    }

    if (msgType == 3U && !IsUnitEnemy(owner)) {
        if (pushed && policy.Allows(MHW_ALLY_INTERACT_MASK_CAMP_WINGDRAKE) && IsUnitUGm063(owner) &&
            CRefAt<std::uint32_t>(owner, kOffUGimmickSpecialType) == 0xA8U && CanUseCampWingdrake(owner)) {
            candidate.kind = kInteractCampWingdrake;
            return true;
        }
        if (pushed && policy.Allows(MHW_ALLY_INTERACT_MASK_WEDGE_BEETLE) &&
            owner != aim.currentBeetle && IsUnitWedgeBeetle(owner)) {
            candidate.kind = kInteractWedgeBeetle;
            return true;
        }
        return false;
    }

    if (msgType != 2U || (!pushed && !tracked.Contains(owner))) return false;

    if (prio != 1U && IsUnitUGm000(owner)) {
        const auto requiredMask = IsUGm000SlingerNode(owner) ? MHW_ALLY_INTERACT_MASK_SLINGER
                                                             : MHW_ALLY_INTERACT_MASK_GATHER;
        const auto* po = unit + kOffUGimmickPassiveObj;
        if (!policy.Allows(requiredMask) || (CRefAt<std::uint32_t>(owner, kOffUGm000FlagsE14) & 0x2000U) != 0U ||
            CRefAt<std::uint8_t>(po, 0x79U) == 0U) {
            return false;
        }
        const bool poActive = CRefAt<std::uint8_t>(po, 0x78U) != 0U;
        if (!pushed) {
            if (poActive) return false;
            ReadWorldPosWithFallback(po + 0x50U, owner, candidate.pos);
            if (!IsWithinSupplementRange(candidate.pos, aim, 265.0f, 200.0f)) return false;
        }
        candidate.kind = kInteractGather;
        candidate.hostActive = poActive && HasUGm000HostDrops(owner);
        return true;
    }

    if (!policy.Allows(MHW_ALLY_INTERACT_MASK_CARVE) || (prio != 3U && prio != 7U && prio != 8U)) return false;
    const bool isEnemy = IsUnitEnemy(owner);
    if (!isEnemy && !IsUnitUEmDetachParts(owner)) return false;
    const std::uint32_t carveType = prio == 3U ? 0U : (prio == 8U ? 2U : 3U);
    const auto* hag = unit + (isEnemy ? kOffUEnemyHagitori : kOffUEmDetachHagitori);
    const bool activeBit = ((CRefAt<std::uint32_t>(hag, 0xB18U) >> carveType) & 1U) != 0U;
    if (carveType == 0U ? (isEnemy && !EnemyIsDead(owner)) : !activeBit) return false;
    const auto* po = FindCarvePassiveObject(hag, candidate.entryId);
    if (!po || CRefAt<std::uint8_t>(po, 0x79U) == 0U) return false;
    const bool poActive = CRefAt<std::uint8_t>(po, 0x78U) != 0U;
    const bool hostHasCarves = CRefAt<std::uint8_t>(hag, 0xB00U) != 0U || CRefAt<std::int32_t>(hag, 0xAFCU) > 0;
    if (!pushed) {
        if (poActive && hostHasCarves) return false;
        ReadWorldPosWithFallback(po + 0x50U, owner, candidate.pos);
        if (!IsWithinSupplementRange(candidate.pos, aim, 400.0f, 220.0f)) return false;
    }
    candidate.kind = kInteractCarve;
    candidate.hag = hag;
    candidate.hostActive = poActive && hostHasCarves;
    return true;
}

class ActBtnEntries {
public:
    explicit ActBtnEntries(void* actBtn)
        : entries_(static_cast<std::uint8_t*>(actBtn) + kOffSActBtnEntries),
          count_(std::min<std::uint64_t>(CRefAt<std::uint64_t>(actBtn, kOffSActBtnCount), kMaxSActBtnEntries)) {}

    std::uint8_t* operator[](std::uint64_t i) const { return entries_ + i * kStrideSActBtnEntry; }
    std::uint64_t Count() const { return count_; }

    std::uint8_t* Find(std::uint32_t entryId) const {
        for (std::uint64_t i = 0; i < count_; ++i) {
            auto* entry = (*this)[i];
            if (CRefAt<std::uint32_t>(entry, 0x8CU) == entryId) return entry;
        }
        return nullptr;
    }

private:
    std::uint8_t* entries_;
    std::uint64_t count_;
};

LPCRITICAL_SECTION ActBtnCriticalSection(void* actBtn) {
    return reinterpret_cast<LPCRITICAL_SECTION>(static_cast<std::uint8_t*>(actBtn) + kOffSActBtnCS);
}

std::vector<SceneCandidate> CollectSceneCandidates(void* actBtn, const PushedCand* raw, std::size_t rawCount,
                                                   const InteractPolicy& policy, const InteractAim& aim,
                                                   const TrackedOwners& tracked, const void* ally) {
    std::vector<SceneCandidate> candidates;
    candidates.reserve(kMaxSActBtnCandidates);
    CriticalSectionGuard guard(ActBtnCriticalSection(actBtn));
    const ActBtnEntries entries(actBtn);
    for (std::size_t i = 0; i < rawCount; ++i) {
        const void* entry = entries.Find(raw[i].entryId);
        SceneCandidate candidate{};
        if (entry && ClassifyCandidate(entry, &raw[i], policy, aim, tracked, ally, candidate)) {
            candidates.push_back(candidate);
        }
    }
    if (tracked.count == 0) return candidates;
    const auto resolvedCount = candidates.size();
    for (std::uint64_t i = 0; i < entries.Count(); ++i) {
        const auto* entry = entries[i];
        const auto id = CRefAt<std::uint32_t>(entry, 0x8CU);
        const auto resolvedEnd = candidates.begin() + static_cast<std::ptrdiff_t>(resolvedCount);
        if (std::any_of(candidates.begin(), resolvedEnd, [id](const SceneCandidate& c) { return c.entryId == id; })) {
            continue;
        }
        SceneCandidate candidate{};
        if (ClassifyCandidate(entry, nullptr, policy, aim, tracked, ally, candidate)) candidates.push_back(candidate);
    }
    return candidates;
}

bool HasAllyQuota(LocalPlayerContext& ctx, const SceneCandidate& candidate) {
    if (!IsUnitLive(candidate.owner)) return false;
    if (candidate.kind == kInteractGather) {
        const auto* popPick = static_cast<const std::uint8_t*>(candidate.owner) + kOffUGm000PopPickData;
        return EnsureAndCheckQuota(ctx, ctx.interact.gm_quotas, candidate.owner, popPick, 0, 0U, candidate.hostActive,
                                   true, ReadUGm000RespawnSec(candidate.owner));
    }
    if (candidate.kind == kInteractCarve) {
        const auto* hag = candidate.hag;
        return EnsureAndCheckQuota(ctx, ctx.interact.carve_quotas, candidate.owner, hag + 0xA20U,
                                   CRefAt<std::int32_t>(hag, 0xAFCU), CRefAt<std::uint8_t>(hag, 0xB00U),
                                   candidate.hostActive, false);
    }
    return true;
}

void ReadSActBtnTail(const void* actBtn, SActBtnTail& tail) {
    const auto* bytes = static_cast<const std::uint8_t*>(actBtn);
    std::memcpy(tail.regionA, bytes + kOffSActBtnPerPlayerA, sizeof(tail.regionA));
    std::memcpy(tail.regionB, bytes + kOffSActBtnPerPlayerB, sizeof(tail.regionB));
}

void WriteSActBtnTail(void* actBtn, const SActBtnTail& tail) {
    auto* bytes = static_cast<std::uint8_t*>(actBtn);
    std::memcpy(bytes + kOffSActBtnPerPlayerA, tail.regionA, sizeof(tail.regionA));
    std::memcpy(bytes + kOffSActBtnPerPlayerB, tail.regionB, sizeof(tail.regionB));
}

class ScopedAllySActBtn {
public:
    ScopedAllySActBtn(void* actBtn, void* sPlayer, SActBtnTail& allyTail,
                     const std::vector<SceneCandidate>& candidates)
        : actBtn_(actBtn), sPlayer_(sPlayer), allyTail_(allyTail),
          suppressA_(CRefAt<float>(sPlayer, kOffSPlayerInteractSuppressA)),
          suppressB_(CRefAt<float>(sPlayer, kOffSPlayerInteractSuppressB)) {
        CriticalSectionGuard guard(ActBtnCriticalSection(actBtn_));
        ReadSActBtnTail(actBtn_, hostTail_);
        WriteSActBtnTail(actBtn_, allyTail_);
        LoadCandidates(candidates);
        RefAt<float>(sPlayer_, kOffSPlayerInteractSuppressA) = 0.0f;
        RefAt<float>(sPlayer_, kOffSPlayerInteractSuppressB) = 0.0f;
    }

    ~ScopedAllySActBtn() {
        CriticalSectionGuard guard(ActBtnCriticalSection(actBtn_));
        ReadSActBtnTail(actBtn_, allyTail_);
        WriteSActBtnTail(actBtn_, hostTail_);
        RefAt<float>(sPlayer_, kOffSPlayerInteractSuppressA) = suppressA_;
        RefAt<float>(sPlayer_, kOffSPlayerInteractSuppressB) = suppressB_;
        const ActBtnEntries entries(actBtn_);
        for (std::size_t i = entryCount_; i > 0; --i) {
            const auto& saved = savedEntries_[i - 1];
            if (auto* entry = entries.Find(saved.id)) {
                std::memcpy(entry + 0x60U, saved.vectors, sizeof(saved.vectors));
                RefAt<std::uint32_t>(entry, 0x84U) = saved.sortPriority;
                RefAt<std::uint8_t>(entry, 0x90U) = saved.queued;
            }
        }
        for (std::size_t i = gatherCount_; i > 0; --i) {
            const auto& saved = savedGather_[i - 1];
            RefAt<std::uint32_t>(saved.owner, kOffUGm000FlagsE14) = saved.flags;
            RefAt<std::uint32_t>(saved.owner, kOffUGm000PickCacheE04) = saved.pickCache;
        }
    }

    ScopedAllySActBtn(const ScopedAllySActBtn&) = delete;
    ScopedAllySActBtn& operator=(const ScopedAllySActBtn&) = delete;

    bool HasCandidates() const { return entryCount_ != 0; }

    AllyInteractKind SelectedKind() const {
        const void* selected = CRefAt<void*>(actBtn_, kOffSActBtnPrevSelected);
        for (std::size_t i = 0; i < entryCount_; ++i) {
            if (savedEntries_[i].entry == selected) return savedEntries_[i].kind;
        }
        return kInteractNone;
    }

private:
    void LoadCandidates(const std::vector<SceneCandidate>& candidates) {
        const ActBtnEntries entries(actBtn_);
        auto* slots = &RefAt<void*>(actBtn_, kOffSActBtnCandidates);
        for (const auto& candidate : candidates) {
            if (entryCount_ == kMaxSActBtnCandidates) break;
            auto* entry = entries.Find(candidate.entryId);
            if (!entry || CRefAt<void*>(entry, 0x40U) != candidate.owner || !IsUnitLive(candidate.owner)) continue;

            auto& saved = savedEntries_[entryCount_];
            saved.id = candidate.entryId;
            saved.entry = entry;
            saved.kind = candidate.kind;
            // move also writes player facing and sort priority into the shared entry.
            std::memcpy(saved.vectors, entry + 0x60U, sizeof(saved.vectors));
            saved.sortPriority = CRefAt<std::uint32_t>(entry, 0x84U);
            saved.queued = CRefAt<std::uint8_t>(entry, 0x90U);
            std::memcpy(entry + 0x60U, candidate.pos, sizeof(candidate.pos));
            RefAt<std::uint32_t>(entry, 0x6CU) = 0U;
            RefAt<std::uint8_t>(entry, 0x90U) = 1U;
            slots[entryCount_++] = entry;
            if (candidate.kind == kInteractGather) SaveGather(candidate.owner);
        }
        RefAt<std::uint64_t>(actBtn_, kOffSActBtnCandidateCount) = entryCount_;
    }

    void SaveGather(void* owner) {
        for (std::size_t i = 0; i < gatherCount_; ++i) {
            if (savedGather_[i].owner == owner) return;
        }
        savedGather_[gatherCount_++] = {owner, CRefAt<std::uint32_t>(owner, kOffUGm000FlagsE14),
                                       CRefAt<std::uint32_t>(owner, kOffUGm000PickCacheE04)};
    }

    struct SavedEntry {
        std::uint32_t id;
        void* entry;
        AllyInteractKind kind;
        std::uint8_t vectors[0x20U];
        std::uint32_t sortPriority;
        std::uint8_t queued;
    };

    struct SavedGather {
        void* owner;
        std::uint32_t flags;
        std::uint32_t pickCache;
    };

    void* actBtn_;
    void* sPlayer_;
    SActBtnTail& allyTail_;
    SActBtnTail hostTail_{};
    float suppressA_;
    float suppressB_;
    SavedEntry savedEntries_[kMaxSActBtnCandidates]{};
    SavedGather savedGather_[kMaxSActBtnCandidates]{};
    std::size_t entryCount_ = 0;
    std::size_t gatherCount_ = 0;
};

} // namespace

void ResetAllyInteractQuotas(LocalPlayerContext& ctx) {
    std::lock_guard<std::mutex> lock(ctx.interact.quota_mutex);
    ctx.interact.gm_quotas.clear();
    ctx.interact.carve_quotas.clear();
}

void ResetAllyInteractState(LocalPlayerContext& ctx) {
    ResetAllyInteractQuotas(ctx);
    {
        std::lock_guard<std::mutex> lock(ctx.interact.push_mutex);
        ResetSActBtnHistoryLocked(ctx);
        ctx.interact.pushed_count = 0;
        ctx.interact.frame_input = {};
        g_wedge_scores[ctx.identity.slot_id].clear();
    }
    ctx.interact.used_gm063_intro = false;
    ctx.interact.prev_wedge_beetle = false;
}

void OnSActBtnUnregister(void* passiveObj) {
    if (!passiveObj) return;
    const void* owner = CRefAt<const void*>(passiveObj, 0x08U);
    g_players.ForEachAlly([&](LocalPlayerContext& ctx) {
        {
            std::lock_guard<std::mutex> lock(ctx.interact.push_mutex);
            ResetSActBtnHistoryLocked(ctx);
            const auto id = CRefAt<std::uint32_t>(passiveObj, 0x70U);
            auto* end = std::remove_if(ctx.interact.pushed_cands, ctx.interact.pushed_cands + ctx.interact.pushed_count,
                                       [id](const PushedCand& c) { return c.entryId == id; });
            ctx.interact.pushed_count = static_cast<std::size_t>(end - ctx.interact.pushed_cands);
            g_wedge_scores[ctx.identity.slot_id].erase(owner);
        }

        std::lock_guard<std::mutex> lock(ctx.interact.quota_mutex);
        ctx.interact.gm_quotas.erase(owner);
        ctx.interact.carve_quotas.erase(owner);
    });
}

void PrepareAllyInteractFrame(LocalPlayerContext& ctx, void* ally, const AllyFrameInput* frameInput) {
    {
        std::lock_guard<std::mutex> lock(ctx.interact.push_mutex);
        ctx.interact.frame_input = frameInput ? *frameInput : AllyFrameInput{};
    }
    if (!ally || !IsUnitLive(ally) || CRefAt<char>(ally, kOffUPlayerIsHubMode) != 0 ||
        EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUPlayerIsDead)(ally) != 0U) {
        return;
    }

    // Track Wingdrake hitch & Wedge Beetle grapple rising-edge telemetry regardless of policy.
    void* lifeRideEm = CRefAt<void*>(ally, kOffUPlayerLifeRideEm);
    const bool ridingWingdrake = IsUnitLive(lifeRideEm);
    if (ridingWingdrake && !ctx.interact.prev_wingdrake) {
        ctx.telemetry.scene_wingdrake_rides.fetch_add(1, std::memory_order_relaxed);
        Logf("[INTERACT] Ally hitched onto Wingdrake (%p)!", lifeRideEm);
    }
    ctx.interact.prev_wingdrake = ridingWingdrake;

    const std::uint32_t curTarzanMode = CRefAt<std::uint32_t>(ally, 0xE5C0U);
    void* curTarzanGm = CRefAt<void*>(ally, 0xE4F0U);
    const bool swingingBeetle = (curTarzanMode == 1U) && IsUnitLive(curTarzanGm);
    if (swingingBeetle && !ctx.interact.prev_wedge_beetle) {
        ctx.telemetry.scene_wedge_beetles.fetch_add(1, std::memory_order_relaxed);
        Logf("[INTERACT] Ally grappled Wedge Beetle (%p)!", curTarzanGm);
    }
    ctx.interact.prev_wedge_beetle = swingingBeetle;
}

void CaptureAllyActBtnCandidate(LocalPlayerContext& ctx, void* passiveObj, const float* pos3) {
    std::lock_guard<std::mutex> lock(ctx.interact.push_mutex);
    const auto entryId = CRefAt<std::uint32_t>(passiveObj, 0x70U);
    if (ctx.interact.pushed_count == kMaxSActBtnCandidates) return;
    if (std::any_of(ctx.interact.pushed_cands, ctx.interact.pushed_cands + ctx.interact.pushed_count,
                    [entryId](const PushedCand& c) { return c.entryId == entryId; })) return;
    ctx.interact.pushed_cands[ctx.interact.pushed_count++] = {entryId, {pos3[0], pos3[1], pos3[2]}};
}

void RunAllySActBtnMove(LocalPlayerContext& ctx, void* sActBtn, FnVoidPtr_t origMove) {
    if (!sActBtn || !origMove || g_shutting_down.load(std::memory_order_acquire)) return;

    PushedCand rawCands[kMaxSActBtnCandidates];
    std::size_t rawCount;
    AllyFrameInput frameInput;
    std::uint64_t historyGeneration;
    {
        std::lock_guard<std::mutex> lock(ctx.interact.push_mutex);
        rawCount = ctx.interact.pushed_count;
        std::copy_n(ctx.interact.pushed_cands, rawCount, rawCands);
        ctx.interact.pushed_count = 0;
        frameInput = ctx.interact.frame_input;
        historyGeneration = ctx.interact.sactbtn_history_gen;
    }

    void* ally = ctx.identity.player.load(std::memory_order_acquire);
    if (!IsUnitLive(ally)) {
        ClearSActBtnSelection(ctx);
        return;
    }
    const bool ridingWingdrake = IsUnitLive(CRefAt<void*>(ally, kOffUPlayerLifeRideEm));
    const auto* btnMsg = static_cast<const std::uint8_t*>(ally) + kOffUPlayerBtnMsg;
    bool committing = false;
    for (std::size_t slot = 0; slot < 5U; ++slot) {
        committing |= CRefAt<std::int32_t>(btnMsg, 0x230U + slot * 4U) == 2;
    }
    const auto policy = ResolveInteractPolicy(ctx, frameInput);
    void* sPlayer = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
    if (committing || ridingWingdrake || policy.mask == 0U || !sPlayer ||
        !CRefAt<void*>(ally, kOffUPlayerHmCtrl) || CRefAt<char>(ally, kOffUPlayerIsHubMode) != 0 ||
        EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUPlayerIsDead)(ally) != 0U ||
        CRefAt<std::int32_t>(ally, kOffUPlayerFastTravelMode) >= 0 ||
        EngineFn<FnUPlayerU8U32_t>(g_base, kRvaFnUPlayerIsMounted)(ally, 0U) != 0U) {
        ClearSActBtnSelection(ctx, committing || ridingWingdrake);
        return;
    }

    const auto tracked = SnapshotTrackedOwners(ctx);
    const auto aim = ReadInteractAim(ally);
    auto candidates = CollectSceneCandidates(sActBtn, rawCands, rawCount, policy, aim, tracked, ally);
    candidates.erase(std::remove_if(candidates.begin(), candidates.end(),
                                    [&ctx](const SceneCandidate& c) { return !HasAllyQuota(ctx, c); }),
                     candidates.end());
    const auto preferred = [&policy](const SceneCandidate& c) { return c.kind == policy.preferKind; };
    if (std::any_of(candidates.begin(), candidates.end(), preferred)) {
        candidates.erase(std::remove_if(candidates.begin(), candidates.end(),
                                        [&preferred](const SceneCandidate& c) { return !preferred(c); }),
                         candidates.end());
    }
    if (candidates.empty()) {
        HideSActBtnHudForViewedAlly(ctx, sActBtn);
        ClearSActBtnSelection(ctx);
        return;
    }

    SActBtnTail allyTail;
    {
        std::lock_guard<std::mutex> lock(ctx.interact.push_mutex);
        if (historyGeneration != ctx.interact.sactbtn_history_gen) return;
        allyTail = ctx.interact.sactbtn_tail;
    }

    AllyInteractKind selectedKind = kInteractNone;
    bool ranNativeMove = false;
    {
        ScopedAllySActBtn borrowed(sActBtn, sPlayer, allyTail, candidates);
        if (borrowed.HasCandidates()) {
            // Native dispatch can enter the message handlers and take their locks.
            SimContextScope execScope(&ctx);
            std::optional<AllyHostMenuBlockScope> menuScope;
            if (!frameInput.is_mirror && !IsSlotUsingLiveHostInput(ctx)) menuScope.emplace(false);
            origMove(sActBtn);
            selectedKind = borrowed.SelectedKind();
            ranNativeMove = true;
        }
    }
    if (!ranNativeMove) {
        HideSActBtnHudForViewedAlly(ctx, sActBtn);
        ClearSActBtnSelection(ctx);
        return;
    }

    std::lock_guard<std::mutex> lock(ctx.interact.push_mutex);
    if (historyGeneration == ctx.interact.sactbtn_history_gen) {
        ctx.interact.sactbtn_tail = allyTail;
        ctx.telemetry.last_interact_kind.store(selectedKind, std::memory_order_relaxed);
    }
}

bool HandleAllyUGm000OnMessage(void* gm, void* msg) {
    if (!gm || !msg) return false;
    const std::uint32_t msgId = GetUnitMsgId(msg);
    auto* sender = FindInteractionSender(msg, msgId);
    if (!sender) {
        if (msgId == 0x0DU && !IsCurrentContextViewFocus()) return true;
        return false;
    }
    auto& ctx = *sender;
    if (msgId == 0x0DU) {
        // 0x0D = hover HUD; pass through only when the sender Ally is the viewed player.
        return !(sender == g_focus.GetViewFocusContext() && CurrentAllyContext() == sender);
    }
    if (msgId == 0x0FU || msgId == 0x46U) {
        // 0x0F = gather/pickup START, 0x46 = CANCEL (0x141CF31C0 clears gm+0xE14 bit 4 unconditionally!)
        return true;
    }

    if (msgId == 0x0EU) {
        // 0x0E = gather/pickup COMMIT (sent by 0x14179FBB0)
        CommitAllyUGm000Pickup(ctx, gm);
        return true;
    }

    if (msgId == 0x2EU) {
        CheckAllyPassiveObjectSafe(ctx, static_cast<const std::uint8_t*>(gm) + kOffUGimmickPassiveObj);
        return true;
    }
    return false;
}

bool HandleAllyWedgeBeetleOnMessage(void* beetle, void* msg, FnUnitOnMessage_t origOnMessage) {
    const auto msgId = GetUnitMsgId(msg);
    if (msgId == 0x2EU) {
        auto* ctx = FindInteractionSender(msg, msgId);
        if (!ctx) {
            void* host = GetHostMainPlayer(ReadGlobalPtr(g_base, kRvaGlobalSPlayer));
            return IsUnitLive(host) && (CRefAt<std::uint32_t>(host, kOffUPlayerSpecialFlags1) & 8U) == 0U;
        }
        void* ally = ctx->identity.player.load(std::memory_order_acquire);
        if (!IsUnitLive(ally) || (CRefAt<std::uint32_t>(ally, kOffUPlayerSpecialFlags1) & 8U) == 0U) return true;

        auto& score = RefAt<std::int32_t>(beetle, kOffUAnimal036Score);
        const auto hostScore = score;
        SimContextScope execScope(ctx);
        origOnMessage(beetle, msg);
        const auto allyScore = std::exchange(score, hostScore);
        std::lock_guard<std::mutex> lock(ctx->interact.push_mutex);
        g_wedge_scores[ctx->identity.slot_id][beetle] = allyScore;
        return true;
    }
    if (msgId != 0U) return false;
    auto* ctx = CurrentAllyContext();
    if (!ctx) return false;

    std::lock_guard<std::mutex> lock(ctx->interact.push_mutex);
    const auto& scores = g_wedge_scores[ctx->identity.slot_id];
    const auto it = scores.find(beetle);
    if (it == scores.end()) return false;
    RefAt<std::int32_t>(msg, 0x30U) = 100 - it->second;
    return true;
}

bool HandleAllyGimmickOnMessage(void* gm, void* msg) {
    if (!gm || !msg) return false;
    const std::uint32_t msgId = GetUnitMsgId(msg);
    auto* sender = FindInteractionSender(msg, msgId);
    if (!sender) {
        if (msgId == 0x0DU && !IsCurrentContextViewFocus()) return true;
        return false;
    }
    auto& ctx = *sender;
    if (msgId == 0x0DU) {
        // 0x0D = hover HUD; pass through only when the sender Ally is the viewed player.
        return !(sender == g_focus.GetViewFocusContext() && CurrentAllyContext() == sender);
    }
    if (msgId == 0x0FU || msgId == 0x46U) {
        return true;
    }

    if (msgId == 0x0EU) {
        // Defense-in-depth if uGimmick::onMessage is reached directly on a uGm000
        if (IsUnitUGm000(gm)) {
            CommitAllyUGm000Pickup(ctx, gm);
        }
        return true;
    }

    if (msgId == 0x2EU) {
        const auto specialType = CRefAt<std::uint32_t>(gm, kOffUGimmickSpecialType);
        if (IsUnitUGm000(gm) || (IsUnitUGm063(gm) && specialType == 0xA8U) || IsUnitWedgeBeetle(gm)) {
            CheckAllyPassiveObjectSafe(ctx, static_cast<const std::uint8_t*>(gm) + kOffUGimmickPassiveObj);
        }
        return true;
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
    if (!g_players.FindAllyByPlayer(player)) return false;
    void* ally = player;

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
    void* ally = CRefAt<void*>(btnMsg, kOffCBtnMsgPlayerPtr);
    auto* slot = g_players.FindAllyByPlayer(ally);
    if (!slot) return false;

    // Replicate cButtonMessage::cancelSlot1 (0x14179F400) for ally WITHOUT calling 0x141AD94B0(sMhGUI::Instance)
    // unless this Ally currently owns the view focus.
    if (CRefAt<std::int32_t>(btnMsg, kOffCBtnMsgSlot1State) == 2) {
        if (slot == g_focus.GetViewFocusContext()) {
            if (void* sGui = ReadGlobalPtr(g_base, kRvaGlobalSMhGui)) {
                EngineFn<FnVoidPtr_t>(g_base, kRvaHookSMhGuiHidePopIcon)(sGui);
            }
        }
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

bool BeginAllyYokuryuWarpOnEnter(void* transObj, LocalPlayerContext*& outCtx, void*& outGm, std::uint8_t& outSavedD10) {
    outGm       = nullptr;
    outSavedD10 = 0U;
    if (!transObj || !g_base) return false;

    auto* slot = g_players.FindAllyByPlayer(CRefAt<void*>(transObj, 0x10U));
    if (!slot) slot = g_players.FindAllyByPlayer(CRefAt<void*>(transObj, 0x28U));
    if (!slot) return false;
    auto& ctx = *slot;
    void* ally = ctx.identity.player.load(std::memory_order_acquire);

    void* gm = CRefAt<void*>(ally, kOffUPlayerBtnMsgSlot2Owner);
    if (!IsUnitLive(gm)) {
        return false;
    }

    ctx.telemetry.scene_camp_wingdrakes.fetch_add(1, std::memory_order_relaxed);
    const bool isIntro200 = IsUnitUGm063_200(gm);
    Logf("[INTERACT] Ally triggered Camp Wingdrake uGm063=%p (uGm063_200=%u).",
         gm, isIntro200 ? 1U : 0U);

    if (isIntro200) {
        // Isolate uGm063_200 +0xD10 (intro drop used flag) so Ally riding before Host
        // never clobbers Host's mode=0xC Castle Schrade / Safi / Alatreon intro drop.
        outCtx      = slot;
        outGm       = gm;
        outSavedD10 = CRefAt<std::uint8_t>(gm, kOffUGm063IntroUsedFlag);
        RefAt<std::uint8_t>(gm, kOffUGm063IntroUsedFlag) = ctx.interact.used_gm063_intro ? 1U : 0U;
        return true;
    }
    return false;
}

void EndAllyYokuryuWarpOnEnter(LocalPlayerContext* slot, void* gm, std::uint8_t savedD10, bool didSwap) {
    if (!didSwap || !gm || !IsUnitLive(gm)) {
        return;
    }
    auto& ctx = *slot;
    ctx.interact.used_gm063_intro = (CRefAt<std::uint8_t>(gm, kOffUGm063IntroUsedFlag) != 0U);
    RefAt<std::uint8_t>(gm, kOffUGm063IntroUsedFlag) = savedD10;
}

bool HandleAllyModoridamaUpdate(void* act, bool origRes) {
    if (origRes || !act || !g_base) {
        return origRes;
    }
    void* ally = CRefAt<void*>(act, 0x28U);
    auto* slot = g_players.FindAllyByPlayer(ally);
    if (!slot || !IsUnitLive(ally)) {
        return origRes;
    }
    auto& ctx = *slot;

    // Exact fade-wait stall point in cActUseItemModoridama::onUpdate (0x1417A8040):
    // case 4 -> sets act+0x34 = 5, act+0x80 = 1; case 5/6 ticks act+0x84 down to <= 0.0f,
    // then 0x1417A8940..0x1417A8987 polls global Host screen-fade byte DAT_14500DED0+0x204 forever.
    const std::int32_t state = CRefAt<std::int32_t>(act, 0x34U);
    const std::uint8_t lifted = CRefAt<std::uint8_t>(act, 0x80U);
    const float timer = CRefAt<float>(act, 0x84U);
    if (state < 5 || lifted == 0U || timer > 0.0f) {
        return false;
    }

    if (!ctx.policy.enable_farcaster_warp.load(std::memory_order_relaxed)) {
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

    ctx.telemetry.scene_farcaster_warps.fetch_add(1, std::memory_order_relaxed);
    Logf("[INTERACT] Ally Farcaster fast-travel dispatched (area=0x%X, mode=%d, dest=%.1f, %.1f, %.1f).",
         static_cast<unsigned>(areaId), msg.mode, msg.destPos[0], msg.destPos[1], msg.destPos[2]);
    return true;
}

} // namespace mhw_ally
