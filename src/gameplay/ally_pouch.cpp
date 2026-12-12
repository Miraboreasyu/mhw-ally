#include "mhw_ally/gameplay/ally_pouch.h"

#include "mhw_ally/core/ally_state.h"
#include "mhw_ally/engine/functions.h"
#include "mhw_ally/engine/globals.h"
#include "mhw_ally/engine/hooks/interact_world_rvas.h"
#include "mhw_ally/engine/memory.h"
#include "mhw_ally/core/player_context.h"

#include <algorithm>
#include <cstring>
#include <iterator>

namespace mhw_ally {
namespace {

constexpr std::int32_t kMaxStack = 999;
constexpr std::size_t kItemBarDirty = 0x14773U;
using ModifySlots = std::int32_t(__fastcall*)(std::uint32_t, std::int32_t, std::uint32_t*);
using RemovePouchOrderItem = void(__fastcall*)(void*, std::uint32_t);

class StagingLock {
public:
    explicit StagingLock(SRWLOCK& lock, bool needed = true) : lock_(needed ? &lock : nullptr) {
        if (lock_) AcquireSRWLockExclusive(lock_);
    }
    ~StagingLock() { if (lock_) ReleaseSRWLockExclusive(lock_); }
    StagingLock(const StagingLock&) = delete;
    StagingLock& operator=(const StagingLock&) = delete;
private:
    SRWLOCK* lock_;
};

struct PouchProjection;
thread_local const PouchProjection* g_pouch_projection = nullptr;

struct PouchProjection {
    PouchProjection(LocalPlayerContext& actor, void* image) :
        owner(actor), save(image), previous(g_pouch_projection) { g_pouch_projection = this; }
    ~PouchProjection() { g_pouch_projection = previous; }
    PouchProjection(const PouchProjection&) = delete;
    PouchProjection& operator=(const PouchProjection&) = delete;
    LocalPlayerContext& owner;
    void* const save;
    const PouchProjection* const previous;
};

bool ValidItem(std::uint32_t item) { return item != 0U && item != 0xFFFFFFFFU; }

std::int32_t MaxStack(std::uint32_t item, bool staged) {
    const auto cap = g_base ? EngineFn<FnItemGetMaxStack_t>(g_base, kRvaFnItemGetMaxStack)(item) : 0;
    return cap > 0 ? std::min(cap, kMaxStack) : (staged ? 99 : 0);
}

bool InfiniteItem(std::uint32_t item) {
    return g_base && EngineFn<FnItemIsInfinite_t>(g_base, kRvaFnItemIsInfinite)(item) != 0U;
}

std::uint32_t PouchType(std::uint32_t item) {
    return EngineFn<std::uint32_t(__fastcall*)(std::uint32_t)>(g_base, kRvaFnItemGetPouchType)(item);
}

template <typename Visit>
void VisitSlots(const void* live, Visit visit) {
    const auto getSize = EngineFn<FnUserDataGetPouchSize_t>(g_base, kRvaFnUserDataGetPouchSize);
    for (std::size_t type = 0; type < std::size(kNativePouchRegions); ++type) {
        const auto& region = kNativePouchRegions[type];
        const auto slots = live ? std::min<std::size_t>(region.slots,
            getSize(const_cast<void*>(live), static_cast<std::int32_t>(type))) : region.slots;
        for (std::size_t index = 0; index < slots; ++index) visit(region.offset + index * 0x10U);
    }
}

bool HasFreeSlot(void* save, std::uint32_t type) {
    const auto& region = kNativePouchRegions[type];
    const auto getSize = EngineFn<FnUserDataGetPouchSize_t>(g_base, kRvaFnUserDataGetPouchSize);
    const auto getSlot = EngineFn<FnUserDataGetPouchSlot_t>(g_base, kRvaFnUserDataGetPouchSlot);
    const auto pouchType = static_cast<std::int32_t>(type);
    const auto slots = std::min<std::size_t>(region.slots, getSize(save, pouchType));
    for (std::uint32_t index = 0; index < slots; ++index) {
        const auto* slot = getSlot(save, pouchType, index);
        if (slot && CRefAt<std::uint32_t>(slot, 8U) == 0U) return true;
    }
    return false;
}

} // namespace

LocalPlayerContext* PinnedPouchContext() noexcept {
    const auto* projection = g_pouch_projection;
    return projection && &projection->owner == CurrentSimSlot() ? &projection->owner : nullptr;
}

void* PinnedPouchSave(const LocalPlayerContext& owner) noexcept {
    return PinnedPouchContext() == &owner ? g_pouch_projection->save : nullptr;
}

void AllyVirtualPouch::SnapshotFromHost(std::uintptr_t base) {
    HostSimContextScope hostScope;
    void* user = ReadGlobalPtr(base, kRvaGlobalSUserData);
    void* save = user ? EngineFn<FnSUserDataGetSave_t>(base, kRvaFnSUserDataGetSave)(user) : nullptr;
    owner_->inventory.working_save.RefreshPouchFrom(save);
    StagingLock guard(staging_lock_);
    staged_count_ = 0U;
    replace_on_seed_ = false;
    staged_from_loadout_ = false;
}

void AllyVirtualPouch::ReplaceNative(void* save, const Entry* items, std::size_t count) {
    PouchProjection projection(*owner_, save);
    const auto removeFromOrder = EngineFn<RemovePouchOrderItem>(g_base, kRvaHookSaveRecordItemFound);
    std::uint32_t removed[kNativePouchSlotCount]{};
    std::size_t removedCount = 0U;
    VisitSlots(nullptr, [&](std::size_t offset) {
        auto& id = RefAt<std::uint32_t>(save, offset + 8U);
        if (ValidItem(id)) removed[removedCount++] = id;
        id = 0U;
        RefAt<std::int32_t>(save, offset + 0xCU) = 0;
    });
    for (std::size_t index = 0; index < removedCount; ++index) removeFromOrder(save, removed[index]);
    for (std::size_t index = 0; index < count; ++index) {
        ModifyLocked(save, items[index].item_id, items[index].count, nullptr);
    }
}

bool AllyVirtualPouch::CanMutateNativeLocked() const noexcept {
    return !owner_ || !owner_->IsRuntimeTicketSpawned() || actor_ready_.load(std::memory_order_acquire);
}

void AllyVirtualPouch::SeedStagedFromNativeLocked(const void* save) {
    if (replace_on_seed_ || !save) return;
    staged_count_ = 0U;
    replace_on_seed_ = true;
    staged_from_loadout_ = false;
    VisitSlots(save, [&](std::size_t offset) {
        const auto item = CRefAt<std::uint32_t>(save, offset + 8U);
        const auto amount = CRefAt<std::int32_t>(save, offset + 0xCU);
        if (ValidItem(item) && amount > 0) ModifyLocked(nullptr, item, amount, nullptr, false);
    });
}

void AllyVirtualPouch::ApplyStagedTo(void* save) {
    StagingLock guard(staging_lock_);
    if (!CanMutateNativeLocked()) return;
    if (replace_on_seed_) ReplaceNative(save, staged_, staged_count_);
    staged_count_ = 0U;
    replace_on_seed_ = false;
    staged_from_loadout_ = false;
}

void AllyVirtualPouch::OnActorSkillsReady() {
    SimContextScope scope(owner_);
    const WorkingSave::Access access(owner_->inventory.working_save);
    StagingLock guard(staging_lock_);
    actor_ready_.store(true, std::memory_order_release);
    if (auto* save = access.Get()) {
        if (replace_on_seed_) ReplaceNative(save, staged_, staged_count_);
        staged_count_ = 0U;
        replace_on_seed_ = false;
        staged_from_loadout_ = false;
    }
}

void AllyVirtualPouch::StageItemsLocked(const MhwAllyPouchItem* items, std::uint32_t count) {
    staged_count_ = 0U;
    replace_on_seed_ = true;
    for (std::size_t index = 0; items && index < std::min<std::size_t>(count, kMaxEntries); ++index) {
        if (items[index].count > 0) ModifyLocked(nullptr, items[index].itemId, items[index].count, nullptr);
    }
}

void AllyVirtualPouch::StageLoadoutIfIdle(const MhwAllyLoadoutSpec& spec) {
    StagingLock guard(staging_lock_);
    if (!owner_ || owner_->IsNonIdle()) return;
    if ((spec.flags & MHW_ALLY_LOADOUT_FLAG_CUSTOM_POUCH) != 0U && spec.customPouchCount > 0U) {
        StageItemsLocked(spec.customPouch, spec.customPouchCount);
        staged_from_loadout_ = true;
    } else if (staged_from_loadout_) {
        staged_count_ = 0U;
        replace_on_seed_ = false;
        staged_from_loadout_ = false;
    }
}

void AllyVirtualPouch::LoadCustomItems(const MhwAllyPouchItem* items, std::uint32_t count, bool preserveStaged) {
    SimContextScope scope(owner_);
    const WorkingSave::Access access(owner_->inventory.working_save);
    StagingLock guard(staging_lock_);
    if (preserveStaged && replace_on_seed_) return;
    StageItemsLocked(items, count);
    staged_from_loadout_ = false;
    if (auto* save = CanMutateNativeLocked() ? access.Get() : nullptr) {
        ReplaceNative(save, staged_, staged_count_);
        staged_count_ = 0U;
        replace_on_seed_ = false;
    }
}

void AllyVirtualPouch::Clear() {
    StagingLock guard(staging_lock_);
    actor_ready_.store(false, std::memory_order_release);
    staged_count_ = 0U;
    replace_on_seed_ = false;
    staged_from_loadout_ = false;
}

std::uint32_t AllyVirtualPouch::CountLocked(const void* save, std::uint32_t item) const {
    if (!ValidItem(item)) return 0U;
    if (!save) {
        for (std::size_t index = 0; index < staged_count_; ++index) {
            if (staged_[index].item_id == item) return static_cast<std::uint32_t>(staged_[index].count);
        }
        return 0U;
    }
    std::uint32_t count = 0U;
    VisitSlots(save, [&](std::size_t offset) {
        if (CRefAt<std::uint32_t>(save, offset + 8U) == item) {
            count += static_cast<std::uint32_t>(std::max(0, CRefAt<std::int32_t>(save, offset + 0xCU)));
        }
    });
    return count;
}

std::uint32_t AllyVirtualPouch::GetCount(std::uint32_t itemId) const {
    if (auto* pinned = PinnedPouchSave(*owner_)) return CountLocked(pinned, itemId);
    const WorkingSave::Access access(owner_->inventory.working_save);
    StagingLock guard(staging_lock_);
    if (replace_on_seed_) return CountLocked(nullptr, itemId);
    if (auto* save = access.Get()) return CountLocked(save, itemId);
    return CountLocked(nullptr, itemId);
}

std::uint32_t AllyVirtualPouch::CountEntries(bool distinct) const {
    const auto countNative = [distinct](const void* save) {
        std::uint32_t items[kNativePouchSlotCount];
        auto* end = items;
        VisitSlots(save, [&](std::size_t offset) {
            const auto item = CRefAt<std::uint32_t>(save, offset + 8U);
            if (ValidItem(item) && CRefAt<std::int32_t>(save, offset + 0xCU) > 0 &&
                (!distinct || std::find(items, end, item) == end)) *end++ = item;
        });
        return static_cast<std::uint32_t>(end - items);
    };
    if (const auto* pinned = PinnedPouchSave(*owner_)) return countNative(pinned);
    const WorkingSave::Access access(owner_->inventory.working_save);
    StagingLock guard(staging_lock_);
    if (replace_on_seed_) return static_cast<std::uint32_t>(staged_count_);
    if (const auto* save = access.Get()) return countNative(save);
    return static_cast<std::uint32_t>(staged_count_);
}

std::uint32_t AllyVirtualPouch::SlotCount() const { return CountEntries(false); }
std::uint32_t AllyVirtualPouch::EntryCount() const { return CountEntries(true); }

std::int32_t AllyVirtualPouch::ModifyLocked(void* save, std::uint32_t item, std::int32_t delta,
                                           std::uint32_t* status, bool trackConsumption) {
    if (status) *status = ValidItem(item) ? 1U : 0U;
    if (!ValidItem(item) || delta == 0 || (delta < 0 && InfiniteItem(item))) return delta;
    if (save) {
        if (delta > 0 && (MaxStack(item, false) == 0 || PouchType(item) >= std::size(kNativePouchRegions))) {
            if (status) *status = 2U;
            return delta;
        }
        const PouchProjection projection(*owner_, save);
        const auto nativeDelta = std::clamp(delta, -kMaxStack, kMaxStack);
        const auto nativeRemainder = EngineFn<ModifySlots>(g_base, kRvaFnModifyPouchSlots)(item, nativeDelta, status);
        const auto remainder = delta - (nativeDelta - nativeRemainder);
        if (trackConsumption && delta < 0 && remainder > delta) consume_count_.fetch_add(1, std::memory_order_relaxed);
        if (delta > 0 && remainder != 0 && status) *status = 2U;
        return remainder;
    }

    auto* end = staged_ + staged_count_;
    auto* entry = std::find_if(staged_, end, [item](const Entry& candidate) { return candidate.item_id == item; });
    const auto before = entry != end ? entry->count : 0;
    const auto cap = delta > 0 ? std::max(before, MaxStack(item, true)) : before;
    const auto requested = static_cast<std::int64_t>(before) + delta;
    const auto after = static_cast<std::int32_t>(std::clamp<std::int64_t>(requested, 0, cap));
    auto applied = after - before;
    if (entry != end) {
        if (after > 0) entry->count = after;
        else {
            std::move(entry + 1, end, entry);
            --staged_count_;
        }
    } else if (after > 0 && staged_count_ < kMaxEntries) {
        *end = {item, after};
        ++staged_count_;
    } else {
        applied = 0;
    }
    if (applied != 0) replace_on_seed_ = true;
    if (trackConsumption && applied < 0) consume_count_.fetch_add(1, std::memory_order_relaxed);
    if (status && ((delta > 0 && applied < delta) || (entry == end && staged_count_ == kMaxEntries && applied == 0))) {
        *status = 2U;
    }
    return delta - applied;
}

std::int32_t AllyVirtualPouch::Modify(std::uint32_t itemId, std::int32_t delta, std::uint32_t* status) {
    if (auto* pinned = PinnedPouchSave(*owner_)) return ModifyLocked(pinned, itemId, delta, status);
    SimContextScope scope(owner_);
    const WorkingSave::Access access(owner_->inventory.working_save);
    if (CanMutateNativeLocked()) {
        if (auto* save = access.Get()) return ModifyLocked(save, itemId, delta, status);
    }
    StagingLock guard(staging_lock_);
    if (!CanMutateNativeLocked()) SeedStagedFromNativeLocked(access.Get());
    return ModifyLocked(nullptr, itemId, delta, status);
}

std::int32_t AllyVirtualPouch::ModifyNative(std::uint32_t item, std::int32_t delta, std::int32_t mode,
                                           std::uint64_t status, FnModifyItemPouch_t original) {
    const auto modify = [&](void* save) {
        const PouchProjection projection(*owner_, save);
        auto* gui = mode == 0 && owner_ != CurrentControlFocusContext() ? ReadGlobalPtr(g_base, kRvaGlobalSMhGui) : nullptr;
        const auto dirty = gui ? CRefAt<std::uint8_t>(gui, kItemBarDirty) : std::uint8_t{0};
        const auto before = mode == 0 && delta < 0 ? CountLocked(save, item) : 0U;
        const auto remainder = original(item, delta, mode, status);
        if (gui) RefAt<std::uint8_t>(gui, kItemBarDirty) = dirty;
        if (before != 0U && CountLocked(save, item) < before) consume_count_.fetch_add(1, std::memory_order_relaxed);
        return remainder;
    };
    if (auto* pinned = PinnedPouchSave(*owner_)) return modify(pinned);
    SimContextScope scope(owner_);
    const WorkingSave::Access access(owner_->inventory.working_save);
    if (auto* save = access.Get()) return modify(save);
    if (status) *reinterpret_cast<std::uint32_t*>(status) = 1U;
    return delta;
}

void* AllyVirtualPouch::GrantNative(void* result, std::uint32_t item, std::uint32_t quantity, NativeLootGrant original) {
    const auto invoke = [&](void* save) {
        const PouchProjection projection(*owner_, save);
        auto* gui = owner_ != CurrentViewFocusContext() ? ReadGlobalPtr(g_base, kRvaGlobalSMhGui) : nullptr;
        std::uint8_t savedTutorialCategory[6]{};
        std::uint8_t savedTutorialSpecial[2]{};
        if (gui) {
            std::memcpy(savedTutorialCategory, static_cast<const std::uint8_t*>(gui) + 0x14726U,
                        sizeof(savedTutorialCategory));
            std::memcpy(savedTutorialSpecial, static_cast<const std::uint8_t*>(gui) + 0x14731U,
                        sizeof(savedTutorialSpecial));
        }
        void* out = original(result, item, quantity);
        if (gui) {
            std::memcpy(static_cast<std::uint8_t*>(gui) + 0x14726U, savedTutorialCategory,
                        sizeof(savedTutorialCategory));
            std::memcpy(static_cast<std::uint8_t*>(gui) + 0x14731U, savedTutorialSpecial,
                        sizeof(savedTutorialSpecial));
        }
        return out;
    };
    if (auto* pinned = PinnedPouchSave(*owner_)) return invoke(pinned);
    SimContextScope scope(owner_);
    const WorkingSave::Access access(owner_->inventory.working_save);
    if (auto* save = access.Get()) return invoke(save);
    std::memset(result, 0, 0x24U);
    return result;
}

std::int32_t AllyVirtualPouch::CraftByRecipe(std::uint32_t recipeIdx, std::int32_t count) {
    if (!g_base || count == 0 || recipeIdx >= EngineFn<FnItemMakeGetCount_t>(g_base, kRvaFnItemMakeGetCount)()) return 0;
    const auto* recipe = EngineFn<FnItemMakeGetEntry_t>(g_base, kRvaFnItemMakeGetEntry)(recipeIdx);
    return recipe ? CraftRecipe(recipe, count) : 0;
}

std::int32_t AllyVirtualPouch::CraftRecipe(const void* recipe, std::int32_t count) {
    const auto first = CRefAt<std::uint32_t>(recipe, 0xCU);
    const auto second = CRefAt<std::uint32_t>(recipe, 0x10U);
    const auto result = CRefAt<std::uint32_t>(recipe, 0x14U);
    const auto quantity = std::max(1, CRefAt<std::int32_t>(recipe, 0x20U));
    if (!ValidItem(first) || !ValidItem(result)) return 0;
    const auto firstCost = InfiniteItem(first) ? 0 : (first == second ? 2 : 1);
    const auto secondCost = first == second || !ValidItem(second) || InfiniteItem(second) ? 0 : 1;
    const auto limit = count < 0 ? kMaxStack : std::min(count, kMaxStack);

    SimContextScope scope(owner_);
    const WorkingSave::Access access(owner_->inventory.working_save);
    auto* save = CanMutateNativeLocked() ? access.Get() : nullptr;
    StagingLock guard(staging_lock_, !save);
    if (!save) SeedStagedFromNativeLocked(access.Get());
    const auto maxStack = static_cast<std::uint32_t>(MaxStack(result, !save));
    const auto type = save ? PouchType(result) : 0U;
    if (save && type >= std::size(kNativePouchRegions)) return 0;
    std::int32_t crafted = 0;
    while (crafted < limit) {
        const auto firstCount = CountLocked(save, first);
        const auto secondCount = CountLocked(save, second);
        const auto current = CountLocked(save, result);
        if (firstCount < static_cast<std::uint32_t>(firstCost) || secondCount < static_cast<std::uint32_t>(secondCost) ||
            current >= maxStack) break;
        const auto freesSlot = [&](std::uint32_t item, std::uint32_t amount, std::int32_t cost) {
            return cost > 0 && amount == static_cast<std::uint32_t>(cost) && (!save || PouchType(item) == type);
        };
        if (current == 0U && !(save ? HasFreeSlot(save, type) : staged_count_ < kMaxEntries) &&
            !freesSlot(first, firstCount, firstCost) && !freesSlot(second, secondCount, secondCost)) break;
        const auto take = [&](std::uint32_t item, std::int32_t cost) {
            return cost ? cost + ModifyLocked(save, item, -cost, nullptr, false) : 0;
        };
        const auto tookFirst = take(first, firstCost);
        const auto tookSecond = tookFirst == firstCost ? take(second, secondCost) : 0;
        const auto add = std::min(quantity, static_cast<std::int32_t>(maxStack - CountLocked(save, result)));
        if (tookFirst != firstCost || tookSecond != secondCost || ModifyLocked(save, result, add, nullptr) == add) {
            if (tookFirst) ModifyLocked(save, first, tookFirst, nullptr);
            if (tookSecond) ModifyLocked(save, second, tookSecond, nullptr);
            break;
        }
        consume_count_.fetch_add(static_cast<std::uint64_t>((tookFirst != 0) + (tookSecond != 0)),
                                 std::memory_order_relaxed);
        ++crafted;
    }
    return crafted;
}

std::int32_t AllyVirtualPouch::CraftByResultItem(std::uint32_t result, std::int32_t count) {
    if (!g_base || !ValidItem(result) || count == 0) return 0;
    const auto total = EngineFn<FnItemMakeGetCount_t>(g_base, kRvaFnItemMakeGetCount)();
    const auto getEntry = EngineFn<FnItemMakeGetEntry_t>(g_base, kRvaFnItemMakeGetEntry);
    std::int32_t crafted = 0;
    for (std::uint32_t index = 0; index < total && (count < 0 || crafted < count); ++index) {
        const auto* recipe = getEntry(index);
        if (recipe && CRefAt<std::uint32_t>(recipe, 0x14U) == result) {
            crafted += CraftRecipe(recipe, count < 0 ? -1 : count - crafted);
        }
    }
    return crafted;
}

} // namespace mhw_ally
