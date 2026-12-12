#pragma once

// ============================================================================
//  MHW:I 15.23 Low-Level Memory & Engine Lookup Helpers
// ============================================================================

#include "mhw_ally/engine/globals.h"
#include "mhw_ally/engine/offsets.h"
#include <cstddef>
#include <cstdint>

namespace mhw_ally {

// Low-level memory & engine lookup helpers
template <typename T>
inline T& RefAt(void* base, std::size_t off) {
    return *reinterpret_cast<T*>(reinterpret_cast<std::uint8_t*>(base) + off);
}

template <typename T>
inline const T& CRefAt(const void* base, std::size_t off) {
    return *reinterpret_cast<const T*>(reinterpret_cast<const std::uint8_t*>(base) + off);
}

inline void* ReadGlobalPtr(std::uintptr_t base, std::uintptr_t rva) {
    if (!base) return nullptr;
    return *reinterpret_cast<void* const*>(base + rva);
}

template <typename Fn>
inline Fn EngineFn(std::uintptr_t base, std::uintptr_t rva) {
    return reinterpret_cast<Fn>(base + rva);
}

inline bool IsUnitLive(const void* unit) {
    if (!unit) return false;
    return (CRefAt<std::uint8_t>(unit, kOffUnitFlags) & 0x0EU) != 0;
}

inline std::int32_t GetCurrentAreaId(std::uintptr_t base) {
    void* area = ReadGlobalPtr(base, kRvaGlobalSMhArea);
    if (!area) return -1;
    return CRefAt<std::int32_t>(area, kOffSMhAreaAreaId);
}

inline bool IsQuestExiting(std::uintptr_t base) {
    const void* sQuest = ReadGlobalPtr(base, kRvaGlobalSQuest);
    if (!sQuest) return false;
    const auto gen = CRefAt<std::uint32_t>(sQuest, kOffSQuestGeneralState);
    return (gen >= 4U && gen <= 0xCU) || gen == 0xEU || gen == 0x11U || gen == 0x14U ||
           (gen == 2U && CRefAt<std::uint32_t>(sQuest, kOffSQuestState) >= 3U);
}

inline std::uint32_t GetEventDemoState(std::uintptr_t base) {
    void* demo = ReadGlobalPtr(base, kRvaGlobalSEventDemo);
    if (!demo) return 0U;
    return CRefAt<std::uint32_t>(demo, 0x58U);
}

// Safely look up a registered uPlayer* in sPlayer's 24-slot table without dereferencing pl.
inline void* FindRegisteredPlayerBySteamId(const void* sPl, std::uint64_t steamId) {
    if (!sPl) return nullptr;
    for (std::size_t i = 0; i < 24U; ++i) {
        const auto* slot = reinterpret_cast<const std::uint8_t*>(sPl) + 0x50U + i * 0x740U;
        if (CRefAt<std::int32_t>(slot, 0U) >= 0 || CRefAt<std::int32_t>(slot, 4U) >= 0) {
            if (CRefAt<std::uint64_t>(slot - 8, 0U) == steamId) {
                return CRefAt<void*>(slot, 8U);
            }
        }
    }
    return nullptr;
}


} // namespace mhw_ally
