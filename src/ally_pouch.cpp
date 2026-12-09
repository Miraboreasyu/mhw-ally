#include "ally_pouch.h"

#include "ally_state.h"
#include "engine_1523.h"

#include <algorithm>

namespace mhw_ally {
namespace {

thread_local int  tl_ally_exec_depth   = 0;
thread_local bool tl_ally_move_pouch   = false;

constexpr std::int32_t kMaxStackPerItem    = 999;
constexpr std::int32_t kFallbackMaxStack   = 99;

class ExclusiveSrwLockGuard {
public:
    explicit ExclusiveSrwLockGuard(SRWLOCK& lock) : lock_(lock) { AcquireSRWLockExclusive(&lock_); }
    ~ExclusiveSrwLockGuard() { ReleaseSRWLockExclusive(&lock_); }
    ExclusiveSrwLockGuard(const ExclusiveSrwLockGuard&) = delete;
    ExclusiveSrwLockGuard& operator=(const ExclusiveSrwLockGuard&) = delete;
private:
    SRWLOCK& lock_;
};

class SharedSrwLockGuard {
public:
    explicit SharedSrwLockGuard(SRWLOCK& lock) : lock_(lock) { AcquireSRWLockShared(&lock_); }
    ~SharedSrwLockGuard() { ReleaseSRWLockShared(&lock_); }
    SharedSrwLockGuard(const SharedSrwLockGuard&) = delete;
    SharedSrwLockGuard& operator=(const SharedSrwLockGuard&) = delete;
private:
    SRWLOCK& lock_;
};

} // namespace

AllyVirtualPouch g_ally_pouch;

void AllyVirtualPouch::SnapshotFromHost(std::uintptr_t base) {
    std::uint32_t totalSlots = 0U;
    {
        ExclusiveSrwLockGuard guard(lock_);
        count_ = 0U;

        void* sUserData = ReadGlobalPtr(base, kRvaGlobalSUserData);
        void* save = sUserData
            ? EngineFn<FnSUserDataGetSave_t>(base, kRvaFnSUserDataGetSave)(sUserData)
            : nullptr;
        if (save) {
            auto getSize = EngineFn<FnUserDataGetPouchSize_t>(base, kRvaFnUserDataGetPouchSize);
            auto getSlot = EngineFn<FnUserDataGetPouchSlot_t>(base, kRvaFnUserDataGetPouchSlot);
            for (std::int32_t pouchType = 0; pouchType < 4; ++pouchType) {
                const std::uint32_t slotCount = getSize(save, pouchType);
                for (std::uint32_t idx = 0U; idx < slotCount; ++idx) {
                    void* slot = getSlot(save, pouchType, idx);
                    if (!slot) continue;
                    const std::uint32_t itemId = CRefAt<std::uint32_t>(slot, 8U);
                    const std::int32_t  amount = CRefAt<std::int32_t>(slot, 0x0CU);
                    if (itemId == 0U || amount <= 0) continue;

                    bool found = false;
                    for (std::size_t i = 0U; i < count_; ++i) {
                        if (entries_[i].item_id == itemId) {
                            entries_[i].count = std::min<std::int32_t>(
                                kMaxStackPerItem, entries_[i].count + amount);
                            found = true;
                            break;
                        }
                    }
                    if (!found && count_ < kMaxEntries) {
                        entries_[count_].item_id = itemId;
                        entries_[count_].count   = std::min<std::int32_t>(kMaxStackPerItem, amount);
                        ++count_;
                    }
                }
            }
        }

        totalSlots = static_cast<std::uint32_t>(count_);
    }
    g_ally.pouch_slot_count.store(totalSlots, std::memory_order_relaxed);
}

void AllyVirtualPouch::LoadCustomItems(const MhwAllyPouchItem* items, std::uint32_t count) {
    std::uint32_t totalSlots = 0U;
    const std::uint32_t clampedCount = (items != nullptr)
        ? std::min<std::uint32_t>(count, static_cast<std::uint32_t>(kMaxEntries))
        : 0U;

    // Query maxStack per unique item before acquiring exclusive lock.
    std::int32_t maxStacks[kMaxEntries] = {};
    auto getMaxFn = (g_base != 0U)
        ? EngineFn<FnItemGetMaxStack_t>(g_base, kRvaFnItemGetMaxStack)
        : nullptr;
    for (std::uint32_t i = 0U; i < clampedCount; ++i) {
        const std::uint32_t itemId = items[i].itemId;
        if (itemId == 0U || itemId == 0xFFFFFFFFU || items[i].count <= 0) {
            maxStacks[i] = kFallbackMaxStack;
            continue;
        }
        const std::int32_t queried = getMaxFn ? getMaxFn(itemId) : 0;
        maxStacks[i] = (queried > 0)
            ? std::clamp<std::int32_t>(queried, 1, kMaxStackPerItem)
            : kFallbackMaxStack;
    }

    {
        ExclusiveSrwLockGuard guard(lock_);
        count_ = 0U;
        for (std::uint32_t i = 0U; i < clampedCount; ++i) {
            const std::uint32_t itemId = items[i].itemId;
            const std::int32_t  amount = items[i].count;
            if (itemId == 0U || itemId == 0xFFFFFFFFU || amount <= 0) continue;

            const std::int32_t maxStack = maxStacks[i];
            bool found = false;
            for (std::size_t j = 0U; j < count_; ++j) {
                if (entries_[j].item_id == itemId) {
                    const std::int64_t sum = static_cast<std::int64_t>(entries_[j].count) +
                                             static_cast<std::int64_t>(amount);
                    entries_[j].count = static_cast<std::int32_t>(
                        std::min<std::int64_t>(static_cast<std::int64_t>(maxStack), sum));
                    found = true;
                    break;
                }
            }
            if (!found && count_ < kMaxEntries) {
                entries_[count_].item_id = itemId;
                entries_[count_].count   = std::min<std::int32_t>(maxStack, amount);
                ++count_;
            }
        }
        totalSlots = static_cast<std::uint32_t>(count_);
    }
    g_ally.pouch_slot_count.store(totalSlots, std::memory_order_relaxed);
}

void AllyVirtualPouch::Clear() {
    {
        ExclusiveSrwLockGuard guard(lock_);
        count_ = 0U;
    }
    g_ally.pouch_slot_count.store(0U, std::memory_order_relaxed);
}

std::uint32_t AllyVirtualPouch::GetCount(std::uint32_t itemId) const {
    if (itemId == 0U || itemId == 0xFFFFFFFFU) return 0U;
    SharedSrwLockGuard guard(lock_);
    for (std::size_t i = 0U; i < count_; ++i) {
        if (entries_[i].item_id == itemId) {
            return (entries_[i].count > 0) ? static_cast<std::uint32_t>(entries_[i].count) : 0U;
        }
    }
    return 0U;
}

std::int32_t AllyVirtualPouch::Modify(std::uint32_t itemId, std::int32_t delta, std::uint32_t* outStatus) {
    if (itemId == 0U || itemId == 0xFFFFFFFFU) {
        if (outStatus) *outStatus = 0U;
        return delta;
    }
    if (delta == 0) {
        if (outStatus) *outStatus = 1U;
        return 0;
    }

    // Match vanilla 0x1418951E0 -> 0x141895930: infinite items are never decremented and return delta.
    if (delta < 0 && g_base != 0U &&
        EngineFn<FnItemIsInfinite_t>(g_base, kRvaFnItemIsInfinite)(itemId) != 0U) {
        if (outStatus) *outStatus = 1U;
        return delta;
    }

    std::int32_t maxStack = kFallbackMaxStack;
    if (delta > 0) {
        const std::int32_t queried = (g_base != 0U)
            ? EngineFn<FnItemGetMaxStack_t>(g_base, kRvaFnItemGetMaxStack)(itemId)
            : 0;
        if (queried > 0) {
            maxStack = std::clamp<std::int32_t>(queried, 1, kMaxStackPerItem);
        }
    }

    std::int32_t  applied    = 0;
    std::uint32_t status     = 1U;
    std::uint32_t totalSlots = 0U;

    {
        ExclusiveSrwLockGuard guard(lock_);
        std::size_t foundIdx = count_;
        for (std::size_t i = 0U; i < count_; ++i) {
            if (entries_[i].item_id == itemId) {
                foundIdx = i;
                break;
            }
        }

        if (delta > 0) {
            if (foundIdx < count_) {
                const std::int32_t cur    = entries_[foundIdx].count;
                const std::int32_t cap    = std::max<std::int32_t>(cur, maxStack);
                const std::int64_t rawSum = static_cast<std::int64_t>(cur) + static_cast<std::int64_t>(delta);
                const std::int32_t target = static_cast<std::int32_t>(
                    std::min<std::int64_t>(static_cast<std::int64_t>(cap), rawSum));
                applied = target - cur;
                entries_[foundIdx].count = target;
                status = (applied < delta) ? 2U : 1U;
            } else if (count_ < kMaxEntries) {
                const std::int32_t target = std::min<std::int32_t>(maxStack, delta);
                applied = target;
                entries_[count_].item_id = itemId;
                entries_[count_].count   = target;
                ++count_;
                status = (applied < delta) ? 2U : 1U;
            } else {
                applied = 0;
                status = 2U;
            }
        } else {
            if (foundIdx < count_) {
                const std::int32_t cur    = entries_[foundIdx].count;
                const std::int64_t rawSum = static_cast<std::int64_t>(cur) + static_cast<std::int64_t>(delta);
                const std::int32_t target = static_cast<std::int32_t>(
                    std::max<std::int64_t>(0, rawSum));
                applied = target - cur;
                if (target > 0) {
                    entries_[foundIdx].count = target;
                } else {
                    entries_[foundIdx] = entries_[count_ - 1U];
                    --count_;
                }
                status = 1U;
            } else {
                applied = 0;
                status = (count_ < kMaxEntries) ? 1U : 2U;
            }
        }

        totalSlots = static_cast<std::uint32_t>(count_);
    }

    g_ally.pouch_slot_count.store(totalSlots, std::memory_order_relaxed);
    if (applied < 0) {
        g_ally.pouch_consumes.fetch_add(1, std::memory_order_relaxed);
    }
    if (outStatus) {
        *outStatus = status;
    }
    return static_cast<std::int32_t>(
        static_cast<std::int64_t>(delta) - static_cast<std::int64_t>(applied));
}

std::int32_t AllyVirtualPouch::CraftByRecipe(std::uint32_t recipeIdx, std::int32_t count) {
    if (count == 0 || g_base == 0U) {
        return 0;
    }

    const std::uint32_t totalRecipes = EngineFn<FnItemMakeGetCount_t>(g_base, kRvaFnItemMakeGetCount)();
    if (recipeIdx >= totalRecipes) {
        return 0;
    }

    const void* entry = EngineFn<FnItemMakeGetEntry_t>(g_base, kRvaFnItemMakeGetEntry)(recipeIdx);
    if (!entry) {
        return 0;
    }

    // Verified cItemMake layout (0x1411CE390 / 0x141898220 / 0x1410BC890):
    // +0x0C ing1, +0x10 ing2 (0 = 1-ingredient), +0x14 resultId, +0x20 qtyPerCraft.
    const std::uint32_t ing1        = CRefAt<std::uint32_t>(entry, 0x0CU);
    const std::uint32_t ing2        = CRefAt<std::uint32_t>(entry, 0x10U);
    const std::uint32_t resId       = CRefAt<std::uint32_t>(entry, 0x14U);
    const std::int32_t  qtyPerCraft = std::max<std::int32_t>(1, CRefAt<std::int32_t>(entry, 0x20U));

    if (ing1 == 0U || ing1 == 0xFFFFFFFFU || resId == 0U || resId == 0xFFFFFFFFU) {
        return 0;
    }

    auto isInfFn  = EngineFn<FnItemIsInfinite_t>(g_base, kRvaFnItemIsInfinite);
    auto getMaxFn = EngineFn<FnItemGetMaxStack_t>(g_base, kRvaFnItemGetMaxStack);

    const bool ing1Inf     = (isInfFn(ing1) != 0U);
    const bool ing2Present = (ing2 != 0U && ing2 != 0xFFFFFFFFU);
    const bool ing2Inf     = !ing2Present || (isInfFn(ing2) != 0U);
    const std::int32_t queriedMax = getMaxFn(resId);
    const std::int32_t maxStack   = (queriedMax > 0)
        ? std::clamp<std::int32_t>(queriedMax, 1, kMaxStackPerItem)
        : kFallbackMaxStack;

    const std::int32_t maxWanted = (count < 0 || count == 0x7FFFFFFF)
        ? kMaxStackPerItem
        : std::min<std::int32_t>(count, kMaxStackPerItem);

    std::int32_t  crafted    = 0;
    std::uint32_t totalSlots = 0U;

    {
        ExclusiveSrwLockGuard guard(lock_);

        auto findIdx = [&](std::uint32_t id) -> std::size_t {
            for (std::size_t i = 0U; i < count_; ++i) {
                if (entries_[i].item_id == id) {
                    return i;
                }
            }
            return count_;
        };

        auto decEntry = [&](std::uint32_t id, std::int32_t amount) {
            const std::size_t idx = findIdx(id);
            if (idx >= count_) return;
            entries_[idx].count -= amount;
            if (entries_[idx].count <= 0) {
                entries_[idx] = entries_[count_ - 1U];
                --count_;
            }
        };

        for (std::int32_t step = 0; step < maxWanted; ++step) {
            const std::size_t resIdx = findIdx(resId);
            const std::int32_t curRes = (resIdx < count_) ? entries_[resIdx].count : 0;
            if (curRes >= maxStack) {
                break;
            }

            std::size_t freedSlots = 0U;
            if (ing2Present && ing1 == ing2) {
                if (!ing1Inf) {
                    const std::size_t i1 = findIdx(ing1);
                    if (i1 >= count_ || entries_[i1].count < 2) {
                        break;
                    }
                    if (entries_[i1].count == 2) {
                        ++freedSlots;
                    }
                }
            } else {
                if (!ing1Inf) {
                    const std::size_t i1 = findIdx(ing1);
                    if (i1 >= count_ || entries_[i1].count < 1) {
                        break;
                    }
                    if (entries_[i1].count == 1) {
                        ++freedSlots;
                    }
                }
                if (ing2Present && !ing2Inf) {
                    const std::size_t i2 = findIdx(ing2);
                    if (i2 >= count_ || entries_[i2].count < 1) {
                        break;
                    }
                    if (entries_[i2].count == 1) {
                        ++freedSlots;
                    }
                }
            }

            if (resIdx >= count_ && (count_ - freedSlots) >= kMaxEntries) {
                break;
            }

            if (ing2Present && ing1 == ing2) {
                if (!ing1Inf) {
                    decEntry(ing1, 2);
                }
            } else {
                if (!ing1Inf) {
                    decEntry(ing1, 1);
                }
                if (ing2Present && !ing2Inf) {
                    decEntry(ing2, 1);
                }
            }

            const std::size_t postResIdx = findIdx(resId);
            if (postResIdx < count_) {
                const std::int64_t nextCnt = static_cast<std::int64_t>(entries_[postResIdx].count) +
                                             static_cast<std::int64_t>(qtyPerCraft);
                entries_[postResIdx].count = static_cast<std::int32_t>(
                    std::min<std::int64_t>(static_cast<std::int64_t>(maxStack), nextCnt));
            } else if (count_ < kMaxEntries) {
                entries_[count_].item_id = resId;
                entries_[count_].count   = std::min<std::int32_t>(maxStack, qtyPerCraft);
                ++count_;
            } else {
                break;
            }

            ++crafted;
        }

        totalSlots = static_cast<std::uint32_t>(count_);
    }

    g_ally.pouch_slot_count.store(totalSlots, std::memory_order_relaxed);
    if (crafted > 0) {
        g_ally.craft_syncs.fetch_add(static_cast<std::uint64_t>(crafted), std::memory_order_relaxed);
    }
    return crafted;
}

std::int32_t AllyVirtualPouch::CraftByResultItem(std::uint32_t resultItemId, std::int32_t count) {
    if (resultItemId == 0U || resultItemId == 0xFFFFFFFFU || count == 0 || g_base == 0U) {
        return 0;
    }

    const std::uint32_t totalRecipes = EngineFn<FnItemMakeGetCount_t>(g_base, kRvaFnItemMakeGetCount)();
    if (totalRecipes == 0U) {
        return 0;
    }

    auto getEntry = EngineFn<FnItemMakeGetEntry_t>(g_base, kRvaFnItemMakeGetEntry);
    const bool craftAll = (count < 0 || count == 0x7FFFFFFF);
    std::int32_t totalCrafted = 0;

    for (std::uint32_t idx = 0U; idx < totalRecipes; ++idx) {
        const void* entry = getEntry(idx);
        if (!entry) continue;
        if (CRefAt<std::uint32_t>(entry, 0x14U) != resultItemId) continue;

        const std::int32_t rem = craftAll ? -1 : (count - totalCrafted);
        if (!craftAll && rem <= 0) {
            break;
        }
        const std::int32_t done = CraftByRecipe(idx, rem);
        totalCrafted += done;
        if (!craftAll && totalCrafted >= count) {
            break;
        }
    }

    return totalCrafted;
}

std::uint32_t AllyVirtualPouch::EntryCount() const {
    SharedSrwLockGuard guard(lock_);
    return static_cast<std::uint32_t>(count_);
}

AllyExecContextScope::AllyExecContextScope(bool active) : active_(active) {
    if (active_) {
        ++tl_ally_exec_depth;
    }
}

AllyExecContextScope::~AllyExecContextScope() {
    if (active_ && tl_ally_exec_depth > 0) {
        --tl_ally_exec_depth;
    }
}

HostExecContextScope::HostExecContextScope()
    : allyExecDepth_(tl_ally_exec_depth), allyMovePouch_(tl_ally_move_pouch) {
    tl_ally_exec_depth = 0;
    tl_ally_move_pouch = false;
}

HostExecContextScope::~HostExecContextScope() {
    tl_ally_exec_depth = allyExecDepth_;
    tl_ally_move_pouch = allyMovePouch_;
}

void SetAllyMovePouchFlag(bool active) {
    tl_ally_move_pouch = active;
}

bool IsInAllyExecContext() {
    return tl_ally_exec_depth > 0 || tl_ally_move_pouch;
}

bool IsInAllyPouchContext() {
    return IsInAllyExecContext();
}

} // namespace mhw_ally
