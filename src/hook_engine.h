#pragma once

// ============================================================================
//  x64 Inline Hook Engine (Chain-Safe E9 / FF 25 Trampoline, No MHW-specific deps)
// ============================================================================

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <atomic>
#include <cstddef>
#include <cstdint>

namespace mhw_ally {

// In-flight detour counter & RAII guard for safe hook teardown before HookArena::Shutdown().
extern std::atomic<std::int32_t> g_active_detours;

struct DetourActiveGuard {
    DetourActiveGuard() noexcept {
        g_active_detours.fetch_add(1, std::memory_order_acq_rel);
    }
    ~DetourActiveGuard() noexcept {
        g_active_detours.fetch_sub(1, std::memory_order_release);
    }
    DetourActiveGuard(const DetourActiveGuard&) = delete;
    DetourActiveGuard& operator=(const DetourActiveGuard&) = delete;
};

inline std::int32_t ActiveDetourCount() noexcept {
    return g_active_detours.load(std::memory_order_acquire);
}

// Waits until ActiveDetourCount() == 0 or timeoutMs elapses. Returns true if drained.
// Do NOT call under OS Loader Lock with timeoutMs > 0.
bool WaitForDetoursToDrain(std::uint32_t timeoutMs = 200U);

class HookArena {
public:
    bool Init(std::uintptr_t mod_base, std::size_t size = 0x4000);
    std::uint8_t* Alloc(std::size_t n);
    void Shutdown();

private:
    std::uint8_t* base_ = nullptr;
    std::size_t   cap_  = 0;
    std::size_t   used_ = 0;
};

struct InlineHook {
    const char*    name       = nullptr;
    std::uintptr_t site       = 0;
    std::size_t    patch_len  = 0;
    std::uint8_t   orig[24]   = {};
    std::uint8_t   written[24] = {};
    void*          trampoline = nullptr;
    std::uint8_t*  relay      = nullptr;
    bool           installed  = false;
};

bool InstallTrampolineHook(HookArena& arena, InlineHook& h, const char* name, std::uintptr_t site,
                           const std::uint8_t* expected, std::size_t copy_len,
                           void* detour, void** out_orig);

// Direct replacement hook (no trampoline needed — used for compact leaf getters/gates)
bool InstallDirectReplaceHook(InlineHook& h, const char* name, std::uintptr_t site,
                              const std::uint8_t* expected, std::size_t verify_len,
                              void* detour);

bool InstallRelativeCallHook(HookArena& arena, InlineHook& h, const char* name, std::uintptr_t site,
                             const std::uint8_t* expected, std::size_t verify_len, void* detour);

// Returns true if the site was cleanly restored (or was never installed).
// Returns false if another plugin chained on top of this hook (bypassed via relay) or
// restore failed; callers must keep HookArena mapped whenever any RemoveHook returns false.
bool RemoveHook(InlineHook& h);

} // namespace mhw_ally
