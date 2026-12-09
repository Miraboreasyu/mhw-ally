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

#include "../include/mhw_ally_api.h"

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace mhw_ally {

class AllyVirtualPouch {
public:
    static constexpr std::size_t kMaxEntries = 256U;

    void SnapshotFromHost(std::uintptr_t base);
    void LoadCustomItems(const MhwAllyPouchItem* items, std::uint32_t count);
    void Clear();

    std::uint32_t GetCount(std::uint32_t itemId) const;
    std::int32_t  Modify(std::uint32_t itemId, std::int32_t delta, std::uint32_t* outStatus = nullptr);
    std::int32_t  CraftByRecipe(std::uint32_t recipeIdx, std::int32_t count);
    std::int32_t  CraftByResultItem(std::uint32_t resultItemId, std::int32_t count);
    std::uint32_t EntryCount() const;

    std::uint32_t SlotCount() const noexcept { return slot_count_.load(std::memory_order_relaxed); }
    std::uint64_t ConsumeCount() const noexcept { return consume_count_.load(std::memory_order_relaxed); }
    void ResetTelemetry() noexcept {
        slot_count_.store(0U, std::memory_order_relaxed);
        consume_count_.store(0ULL, std::memory_order_relaxed);
    }

private:
    std::atomic<std::uint32_t> slot_count_{0};
    std::atomic<std::uint64_t> consume_count_{0};

    struct Entry {
        std::uint32_t item_id = 0U;
        std::int32_t  count   = 0;
    };

    mutable SRWLOCK lock_ = SRWLOCK_INIT;
    Entry           entries_[kMaxEntries] = {};
    std::size_t     count_ = 0U;
};

} // namespace mhw_ally
