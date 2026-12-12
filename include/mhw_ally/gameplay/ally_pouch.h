#pragma once

// ============================================================================
//  Per-Ally Virtual Item/Ammo Pouch
// ============================================================================

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "mhw_ally/engine/functions.h"
#include "mhw_ally_api.h"

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace mhw_ally {

struct LocalPlayerContext;
LocalPlayerContext* PinnedPouchContext() noexcept;
void* PinnedPouchSave(const LocalPlayerContext& owner) noexcept;
using NativeLootGrant = void*(__fastcall*)(void*, std::uint32_t, std::uint32_t);

struct NativePouchRegion { std::size_t offset; std::size_t slots; };
inline constexpr NativePouchRegion kNativePouchRegions[]{
    {0x38080U, 24U}, {0x38200U, 24U}, {0x38380U, 24U}, {0x38500U, 5U},
};
inline constexpr std::size_t kNativePouchSlotCount = 3U * 24U + 5U;

class AllyVirtualPouch {
public:
    static constexpr std::size_t kMaxEntries = 256U;

    void Bind(LocalPlayerContext& owner) noexcept { owner_ = &owner; }
    void SnapshotFromHost(std::uintptr_t base);
    void LoadCustomItems(const MhwAllyPouchItem* items, std::uint32_t count, bool preserveStaged = false);
    void StageLoadoutIfIdle(const MhwAllyLoadoutSpec& spec);
    void Clear();

    std::uint32_t GetCount(std::uint32_t itemId) const;
    std::int32_t  Modify(std::uint32_t itemId, std::int32_t delta, std::uint32_t* outStatus = nullptr);
    std::int32_t  CraftByRecipe(std::uint32_t recipeIdx, std::int32_t count);
    std::int32_t  CraftRecipe(const void* recipe, std::int32_t count);
    std::int32_t  CraftByResultItem(std::uint32_t resultItemId, std::int32_t count);
    std::uint32_t EntryCount() const;
    void OnActorSkillsReady();
    void ApplyStagedTo(void* save);
    void* GrantNative(void* result, std::uint32_t item, std::uint32_t quantity, NativeLootGrant original);
    std::int32_t ModifyNative(std::uint32_t itemId, std::int32_t delta, std::int32_t mode,
                              std::uint64_t status, FnModifyItemPouch_t original);

    std::uint32_t SlotCount() const;
    std::uint64_t ConsumeCount() const noexcept { return consume_count_.load(std::memory_order_relaxed); }
    void ResetTelemetry() noexcept {
        consume_count_.store(0ULL, std::memory_order_relaxed);
    }

private:
    LocalPlayerContext* owner_ = nullptr;
    std::atomic<bool> actor_ready_{false};
    std::atomic<std::uint64_t> consume_count_{0};

    struct Entry {
        std::uint32_t item_id = 0U;
        std::int32_t  count   = 0;
    };

    std::uint32_t CountLocked(const void* save, std::uint32_t item) const;
    std::uint32_t CountEntries(bool distinct) const;
    std::int32_t ModifyLocked(void* save, std::uint32_t item, std::int32_t delta, std::uint32_t* status,
                              bool trackConsumption = true);
    void ReplaceNative(void* save, const Entry* items, std::size_t count);
    void StageItemsLocked(const MhwAllyPouchItem* items, std::uint32_t count);
    void SeedStagedFromNativeLocked(const void* save);
    bool CanMutateNativeLocked() const noexcept;

    mutable SRWLOCK staging_lock_ = SRWLOCK_INIT;
    Entry staged_[kMaxEntries]{};
    std::size_t staged_count_ = 0;
    bool replace_on_seed_ = false;
    bool staged_from_loadout_ = false;
};

} // namespace mhw_ally
