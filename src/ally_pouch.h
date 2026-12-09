#pragma once

// ============================================================================
//  Per-Ally Virtual Item/Ammo Pouch & Thread-Local Context Scope
// ============================================================================

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "../include/mhw_ally_api.h"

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

private:
    struct Entry {
        std::uint32_t item_id = 0U;
        std::int32_t  count   = 0;
    };

    mutable SRWLOCK lock_ = SRWLOCK_INIT;
    Entry           entries_[kMaxEntries] = {};
    std::size_t     count_ = 0U;
};

class AllyExecContextScope {
public:
    explicit AllyExecContextScope(bool active = true);
    ~AllyExecContextScope();

    AllyExecContextScope(const AllyExecContextScope&) = delete;
    AllyExecContextScope& operator=(const AllyExecContextScope&) = delete;

private:
    bool active_;
};

using AllyPouchContextScope = AllyExecContextScope;

class HostExecContextScope {
public:
    HostExecContextScope();
    ~HostExecContextScope();

    HostExecContextScope(const HostExecContextScope&) = delete;
    HostExecContextScope& operator=(const HostExecContextScope&) = delete;

private:
    const int allyExecDepth_;
    const bool allyMovePouch_;
};

void SetAllyMovePouchFlag(bool active);
bool IsInAllyExecContext();
bool IsInAllyPouchContext();

extern AllyVirtualPouch g_ally_pouch;

} // namespace mhw_ally
