#include "mhw_ally/core/hook_engine.h"
#include "mhw_ally/core/log.h"

#include <tlhelp32.h>

#include <cstring>

namespace mhw_ally {

std::atomic<std::int32_t> g_active_detours{0};

bool WaitForDetoursToDrain(std::uint32_t timeoutMs) {
    if (g_active_detours.load(std::memory_order_acquire) <= 0) {
        return true;
    }
    if (timeoutMs == 0U) {
        return false;
    }
    const ULONGLONG deadline = GetTickCount64() + static_cast<ULONGLONG>(timeoutMs);
    for (;;) {
        if (g_active_detours.load(std::memory_order_acquire) <= 0) {
            return true;
        }
        if (GetTickCount64() >= deadline) {
            return g_active_detours.load(std::memory_order_acquire) <= 0;
        }
        Sleep(1);
    }
}

namespace {

bool WriteExecMemRaw(std::uintptr_t addr, const void* src, std::size_t n) {
    DWORD old_prot = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(addr), n, PAGE_EXECUTE_READWRITE, &old_prot)) {
        return false;
    }
    std::memcpy(reinterpret_cast<void*>(addr), src, n);
    DWORD dummy = 0;
    VirtualProtect(reinterpret_cast<void*>(addr), n, old_prot, &dummy);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(addr), n);
    return true;
}

class ScopedSuspendOtherThreads {
public:
    static constexpr std::size_t kMaxThreads = 512U;

    ScopedSuspendOtherThreads() = default;
    ~ScopedSuspendOtherThreads() { ResumeAll(); }

    ScopedSuspendOtherThreads(const ScopedSuspendOtherThreads&) = delete;
    ScopedSuspendOtherThreads& operator=(const ScopedSuspendOtherThreads&) = delete;

    // Snapshots sibling thread IDs before suspending anything, then suspends using
    // stack-only storage (zero heap allocations or CRT/log locks while suspended).
    bool SuspendAll() {
        ResumeAll();

        const DWORD selfPid = GetCurrentProcessId();
        const DWORD selfTid = GetCurrentThreadId();

        DWORD tids[kMaxThreads] = {};
        std::size_t tidCount = 0U;

        HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
        if (snap == INVALID_HANDLE_VALUE) {
            return false;
        }

        THREADENTRY32 te{};
        te.dwSize = sizeof(te);
        if (Thread32First(snap, &te)) {
            constexpr DWORD kMinTeSize =
                static_cast<DWORD>(offsetof(THREADENTRY32, th32OwnerProcessID) + sizeof(te.th32OwnerProcessID));
            do {
                if (te.dwSize >= kMinTeSize &&
                    te.th32OwnerProcessID == selfPid &&
                    te.th32ThreadID != selfTid) {
                    if (tidCount < kMaxThreads) {
                        tids[tidCount++] = te.th32ThreadID;
                    }
                }
                te.dwSize = sizeof(te);
            } while (Thread32Next(snap, &te));
        }
        CloseHandle(snap);

        for (std::size_t i = 0U; i < tidCount; ++i) {
            HANDLE hThread = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | SYNCHRONIZE, FALSE, tids[i]);
            if (!hThread) {
                continue;
            }
            if (SuspendThread(hThread) == static_cast<DWORD>(-1)) {
                CloseHandle(hThread);
                continue;
            }
            handles_[count_++] = hThread;
        }
        return true;
    }

    // Calls GetThreadContext on every suspended thread (which also synchronizes suspension)
    // and reports whether any thread's RIP currently lies within [rangeStart, rangeStart + rangeLen).
    bool HasRipInRange(std::uintptr_t rangeStart, std::size_t rangeLen) const {
        const std::uintptr_t rangeEnd = rangeStart + rangeLen;
        for (std::size_t i = 0U; i < count_; ++i) {
            alignas(16) CONTEXT ctx{};
            ctx.ContextFlags = CONTEXT_CONTROL;
            if (!GetThreadContext(handles_[i], &ctx)) {
                if (WaitForSingleObject(handles_[i], 0) != WAIT_OBJECT_0) {
                    return true;
                }
                continue;
            }
            const std::uintptr_t rip = static_cast<std::uintptr_t>(ctx.Rip);
            if (rip >= rangeStart && rip < rangeEnd) {
                return true;
            }
        }
        return false;
    }

    void ResumeAll() {
        for (std::size_t i = 0U; i < count_; ++i) {
            if (handles_[i]) {
                ResumeThread(handles_[i]);
                CloseHandle(handles_[i]);
                handles_[i] = nullptr;
            }
        }
        count_ = 0U;
    }

private:
    HANDLE      handles_[kMaxThreads] = {};
    std::size_t count_ = 0U;
};

enum class WriteExecResult {
    Ok,
    ContentChanged,
    Failed,
};

WriteExecResult WriteExecMemChecked(std::uintptr_t addr, const void* expected,
                                    const void* src, std::size_t n) {
    if (!addr || !src || n == 0U) {
        return WriteExecResult::Failed;
    }

    constexpr int kMaxAttempts = 16;
    for (int attempt = 0; attempt < kMaxAttempts; ++attempt) {
        ScopedSuspendOtherThreads suspender;
        if (!suspender.SuspendAll()) {
            if (expected && std::memcmp(reinterpret_cast<const void*>(addr), expected, n) != 0) {
                return WriteExecResult::ContentChanged;
            }
            return WriteExecMemRaw(addr, src, n) ? WriteExecResult::Ok : WriteExecResult::Failed;
        }
        if (!suspender.HasRipInRange(addr, n)) {
            if (expected && std::memcmp(reinterpret_cast<const void*>(addr), expected, n) != 0) {
                return WriteExecResult::ContentChanged;
            }
            return WriteExecMemRaw(addr, src, n) ? WriteExecResult::Ok : WriteExecResult::Failed;
        }
        suspender.ResumeAll();
        SwitchToThread();
    }

    Logf("[HOOK] WriteExecMem aborted after %d RIP-conflict retries @ 0x%llX (len=%zu)",
         kMaxAttempts, static_cast<unsigned long long>(addr), n);
    return WriteExecResult::Failed;
}

bool WriteExecMem(std::uintptr_t addr, const void* src, std::size_t n) {
    return WriteExecMemChecked(addr, nullptr, src, n) == WriteExecResult::Ok;
}

void EmitAbsJmp(std::uint8_t* dst, std::uintptr_t target) {
    dst[0] = 0xFF; dst[1] = 0x25;
    dst[2] = 0x00; dst[3] = 0x00; dst[4] = 0x00; dst[5] = 0x00;
    std::memcpy(dst + 6, &target, sizeof(target));
}

bool TryMakeRel32Jmp(std::uintptr_t site, std::uintptr_t target, std::int32_t& outRel32) {
    const std::intptr_t rel = static_cast<std::intptr_t>(target) - static_cast<std::intptr_t>(site + 5U);
    if (rel < static_cast<std::intptr_t>(INT32_MIN) || rel > static_cast<std::intptr_t>(INT32_MAX)) {
        return false;
    }
    outRel32 = static_cast<std::int32_t>(rel);
    return true;
}

void LogPrologueMismatchBytes(const char* name, std::uintptr_t site, const std::uint8_t* code) {
    Logf("[HOOK] Prologue mismatch on %s @ 0x%llX (got: %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X %02X)",
         name, static_cast<unsigned long long>(site),
         code[0], code[1], code[2], code[3], code[4], code[5], code[6],
         code[7], code[8], code[9], code[10], code[11], code[12], code[13]);
}

enum class ChainAttempt {
    Ok,
    Retry,
    Failed,
};

ChainAttempt TryChainRel32OverExternal(HookArena& arena, InlineHook& h, const char* name,
                                       std::uintptr_t site, std::size_t patchLen,
                                       std::uintptr_t prevTarget, void* detour,
                                       void** out_orig, const char* kindTag) {
    std::uint8_t* tramp = arena.Alloc(14U);
    std::uint8_t* relay = arena.Alloc(14U);
    std::int32_t newRel = 0;
    if (!tramp || !relay || !TryMakeRel32Jmp(site, reinterpret_cast<std::uintptr_t>(relay), newRel)) {
        Logf("[HOOK] %s chain alloc/range failed for %s @ 0x%llX",
             kindTag, name, static_cast<unsigned long long>(site));
        return ChainAttempt::Failed;
    }

    EmitAbsJmp(tramp, prevTarget);
    EmitAbsJmp(relay, reinterpret_cast<std::uintptr_t>(detour));
    FlushInstructionCache(GetCurrentProcess(), tramp, 14U);
    FlushInstructionCache(GetCurrentProcess(), relay, 14U);

    std::uint8_t patch[sizeof(h.written)] = {};
    std::memset(patch, 0x90, patchLen);
    patch[0] = 0xE9U;
    std::memcpy(patch + 1, &newRel, sizeof(newRel));

    std::memcpy(h.written, patch, patchLen);
    h.patch_len = patchLen;
    h.trampoline = tramp;
    h.relay = relay;
    if (out_orig) *out_orig = tramp;

    const WriteExecResult wr = WriteExecMemChecked(site, h.orig, patch, patchLen);
    if (wr == WriteExecResult::ContentChanged) {
        Logf("[HOOK] Site 0x%llX changed concurrently while chaining %s %s",
             static_cast<unsigned long long>(site), kindTag, name);
        return ChainAttempt::Retry;
    }
    if (wr != WriteExecResult::Ok) {
        h.patch_len = 0U;
        h.trampoline = nullptr;
        h.relay = nullptr;
        h.installed = false;
        if (out_orig) *out_orig = nullptr;
        Logf("[HOOK] WriteExecMem failed chaining %s %s", kindTag, name);
        return ChainAttempt::Failed;
    }

    h.installed = true;
    Logf("[HOOK] Chained %s @ 0x%llX (%s -> 0x%llX)",
         name, static_cast<unsigned long long>(site), kindTag, static_cast<unsigned long long>(prevTarget));
    return ChainAttempt::Ok;
}

} // namespace

bool HookArena::Init(std::uintptr_t mod_base, std::size_t size) {
    if (size == 0U) return false;
    if (base_) return true;

    SYSTEM_INFO si{};
    GetSystemInfo(&si);
    const std::uintptr_t gran = si.dwAllocationGranularity ? si.dwAllocationGranularity : 0x10000ULL;

    // Prefer ±2GB locality near mod_base, but fall back to any address since 14-byte FF 25 is absolute.
    if (mod_base != 0U) {
        const std::uintptr_t min_addr = (mod_base > 0x70000000ULL) ? (mod_base - 0x70000000ULL) : gran;
        const std::uintptr_t max_addr = mod_base + 0x70000000ULL;

        for (std::uintptr_t probe = (mod_base + 0x08000000ULL) & ~(gran - 1U);
             probe < max_addr; probe += gran) {
            void* p = VirtualAlloc(reinterpret_cast<void*>(probe), size,
                                   MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
            if (p) { base_ = static_cast<std::uint8_t*>(p); cap_ = size; used_ = 0; return true; }
        }
        if (mod_base > gran) {
            for (std::uintptr_t probe = (mod_base - gran) & ~(gran - 1U);
                 probe > min_addr; probe -= gran) {
                void* p = VirtualAlloc(reinterpret_cast<void*>(probe), size,
                                       MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
                if (p) { base_ = static_cast<std::uint8_t*>(p); cap_ = size; used_ = 0; return true; }
            }
        }
    }

    void* p = VirtualAlloc(nullptr, size, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (p) {
        base_ = static_cast<std::uint8_t*>(p);
        cap_  = size;
        used_ = 0;
        return true;
    }
    return false;
}

std::uint8_t* HookArena::Alloc(std::size_t n) {
    const std::size_t aligned = (used_ + 15U) & ~std::size_t(15U);
    if (!base_ || aligned + n > cap_) return nullptr;
    std::uint8_t* p = base_ + aligned;
    used_ = aligned + n;
    return p;
}

void HookArena::Shutdown() {
    if (base_) {
        VirtualFree(base_, 0, MEM_RELEASE);
        base_ = nullptr;
        cap_ = used_ = 0;
    }
}

bool InstallTrampolineHook(HookArena& arena, InlineHook& h, const char* name, std::uintptr_t site,
                           const std::uint8_t* expected, std::size_t copy_len,
                           void* detour, void** out_orig, std::size_t rel32Offset) {
    auto resetHook = [&]() {
        h.name = name;
        h.site = site;
        h.patch_len = 0U;
        h.trampoline = nullptr;
        h.relay = nullptr;
        h.installed = false;
        if (out_orig) *out_orig = nullptr;
    };
    resetHook();

    if (!name || !site || !expected || !detour) {
        Logf("[HOOK] Invalid null parameter for %s", name ? name : "<null>");
        return false;
    }
    if (copy_len < 14U || copy_len > sizeof(h.orig)) {
        Logf("[HOOK] Invalid copy_len=%zu for %s (valid: 14..%zu)", copy_len, name, sizeof(h.orig));
        return false;
    }
    if (rel32Offset != 0U && rel32Offset + sizeof(std::int32_t) > copy_len) return false;

    const auto* code = reinterpret_cast<const std::uint8_t*>(site);
    constexpr int kMaxRaceRetries = 4;

    for (int raceAttempt = 0; raceAttempt < kMaxRaceRetries; ++raceAttempt) {
        resetHook();

        // Case 1: Clean game prologue -> build trampoline executing original bytes + jump to site+copy_len.
        // Prefer a 5-byte E9 rel32 -> 14-byte arena relay (padded to copy_len with NOPs) so other mods
        // loading after us can chain cleanly onto our E9, falling back to 14-byte FF 25 -> relay if >2GB away.
        if (std::memcmp(code, expected, copy_len) == 0) {
            std::memcpy(h.orig, code, copy_len);
            std::uint8_t* tramp = arena.Alloc(copy_len + 14U);
            std::uint8_t* relay = arena.Alloc(14U);
            if (!tramp || !relay) {
                Logf("[HOOK] Arena alloc failed for %s", name);
                return false;
            }
            std::memcpy(tramp, h.orig, copy_len);
            if (rel32Offset != 0U) {
                std::int32_t displacement;
                std::memcpy(&displacement, expected + rel32Offset, sizeof(displacement));
                const auto relocated = static_cast<std::intptr_t>(site) -
                    reinterpret_cast<std::intptr_t>(tramp) + displacement;
                if (relocated < INT32_MIN || relocated > INT32_MAX) {
                    Logf("[HOOK] Relative operand out of trampoline range for %s", name);
                    return false;
                }
                displacement = static_cast<std::int32_t>(relocated);
                std::memcpy(tramp + rel32Offset, &displacement, sizeof(displacement));
            }
            EmitAbsJmp(tramp + copy_len, site + copy_len);
            EmitAbsJmp(relay, reinterpret_cast<std::uintptr_t>(detour));
            FlushInstructionCache(GetCurrentProcess(), tramp, copy_len + 14U);
            FlushInstructionCache(GetCurrentProcess(), relay, 14U);

            std::uint8_t patch[sizeof(h.orig)] = {};
            std::memset(patch, 0x90, copy_len);

            bool usedRel5 = false;
            std::int32_t rel32 = 0;
            if (TryMakeRel32Jmp(site, reinterpret_cast<std::uintptr_t>(relay), rel32)) {
                patch[0] = 0xE9U;
                std::memcpy(patch + 1, &rel32, sizeof(rel32));
                usedRel5 = true;
            } else {
                EmitAbsJmp(patch, reinterpret_cast<std::uintptr_t>(relay));
            }

            std::memcpy(h.written, patch, copy_len);
            h.patch_len = copy_len;
            h.trampoline = tramp;
            h.relay = relay;
            if (out_orig) *out_orig = tramp;

            const WriteExecResult wr = WriteExecMemChecked(site, h.orig, patch, copy_len);
            if (wr == WriteExecResult::ContentChanged) {
                Logf("[HOOK] Site 0x%llX changed concurrently while hooking %s; retrying (%d/%d)...",
                     static_cast<unsigned long long>(site), name, raceAttempt + 1, kMaxRaceRetries);
                continue;
            }
            if (wr != WriteExecResult::Ok) {
                resetHook();
                Logf("[HOOK] WriteExecMem failed for %s", name);
                return false;
            }
            h.installed = true;
            Logf("[HOOK] Installed %s @ 0x%llX (clean, %zuB, %s)",
                 name, static_cast<unsigned long long>(site), copy_len, usedRel5 ? "E9" : "FF25");
            return true;
        }

        // Case 2: Already hooked by another plugin with 5-byte E9 rel32 (e.g., mhw_rescache / MinHook / SPL).
        // Patch ONLY 5 bytes (E9 -> our relay) so we never clobber the earlier mod's continuation bytes (e.g. site+9).
        if (code[0] == 0xE9U) {
            std::memcpy(h.orig, code, 5U);
            std::int32_t prevRel = 0;
            std::memcpy(&prevRel, h.orig + 1, sizeof(prevRel));
            const std::uintptr_t prevTarget = static_cast<std::uintptr_t>(
                static_cast<std::intptr_t>(site + 5U) + static_cast<std::intptr_t>(prevRel));

            std::uint8_t* tramp = arena.Alloc(14U);
            std::uint8_t* relay = arena.Alloc(14U);
            std::int32_t newRel = 0;
            if (!tramp || !relay || !TryMakeRel32Jmp(site, reinterpret_cast<std::uintptr_t>(relay), newRel)) {
                Logf("[HOOK] E9 chain alloc/range failed for %s @ 0x%llX", name, static_cast<unsigned long long>(site));
                return false;
            }
            EmitAbsJmp(tramp, prevTarget);
            EmitAbsJmp(relay, reinterpret_cast<std::uintptr_t>(detour));
            FlushInstructionCache(GetCurrentProcess(), tramp, 14U);
            FlushInstructionCache(GetCurrentProcess(), relay, 14U);

            std::uint8_t patch[5] = {};
            patch[0] = 0xE9U;
            std::memcpy(patch + 1, &newRel, sizeof(newRel));

            std::memcpy(h.written, patch, 5U);
            h.patch_len = 5U;
            h.trampoline = tramp;
            h.relay = relay;
            if (out_orig) *out_orig = tramp;

            const WriteExecResult wr = WriteExecMemChecked(site, h.orig, patch, 5U);
            if (wr == WriteExecResult::ContentChanged) {
                Logf("[HOOK] Site 0x%llX changed concurrently while chaining E9 %s; retrying (%d/%d)...",
                     static_cast<unsigned long long>(site), name, raceAttempt + 1, kMaxRaceRetries);
                continue;
            }
            if (wr != WriteExecResult::Ok) {
                resetHook();
                Logf("[HOOK] WriteExecMem failed chaining E9 %s", name);
                return false;
            }
            h.installed = true;
            Logf("[HOOK] Chained %s @ 0x%llX (E9 -> 0x%llX)",
                 name, static_cast<unsigned long long>(site), static_cast<unsigned long long>(prevTarget));
            return true;
        }

        // Case 3: Already hooked by another plugin with 14-byte FF 25 00 00 00 00 <abs64>.
        if (code[0] == 0xFFU && code[1] == 0x25U &&
            code[2] == 0x00U && code[3] == 0x00U && code[4] == 0x00U && code[5] == 0x00U) {
            std::memcpy(h.orig, code, 14U);
            std::uintptr_t prevTarget = 0U;
            std::memcpy(&prevTarget, h.orig + 6, sizeof(prevTarget));

            std::uint8_t* tramp = arena.Alloc(14U);
            std::uint8_t* relay = arena.Alloc(14U);
            if (!tramp || !relay) {
                Logf("[HOOK] FF25 chain alloc failed for %s", name);
                return false;
            }
            EmitAbsJmp(tramp, prevTarget);
            EmitAbsJmp(relay, reinterpret_cast<std::uintptr_t>(detour));
            FlushInstructionCache(GetCurrentProcess(), tramp, 14U);
            FlushInstructionCache(GetCurrentProcess(), relay, 14U);

            std::uint8_t patch[14] = {};
            EmitAbsJmp(patch, reinterpret_cast<std::uintptr_t>(relay));

            std::memcpy(h.written, patch, 14U);
            h.patch_len = 14U;
            h.trampoline = tramp;
            h.relay = relay;
            if (out_orig) *out_orig = tramp;

            const WriteExecResult wr = WriteExecMemChecked(site, h.orig, patch, 14U);
            if (wr == WriteExecResult::ContentChanged) {
                Logf("[HOOK] Site 0x%llX changed concurrently while chaining FF25 %s; retrying (%d/%d)...",
                     static_cast<unsigned long long>(site), name, raceAttempt + 1, kMaxRaceRetries);
                continue;
            }
            if (wr != WriteExecResult::Ok) {
                resetHook();
                Logf("[HOOK] WriteExecMem failed chaining FF25 %s", name);
                return false;
            }
            h.installed = true;
            Logf("[HOOK] Chained %s @ 0x%llX (FF25 -> 0x%llX)",
                 name, static_cast<unsigned long long>(site), static_cast<unsigned long long>(prevTarget));
            return true;
        }

        // Case 4: Already hooked with 6-byte RIP-relative indirect jmp FF 25 <disp32>.
        if (code[0] == 0xFFU && code[1] == 0x25U) {
            std::memcpy(h.orig, code, 6U);
            std::int32_t disp32 = 0;
            std::memcpy(&disp32, h.orig + 2, sizeof(disp32));
            const std::uintptr_t slotAddr = static_cast<std::uintptr_t>(
                static_cast<std::intptr_t>(site + 6U) + static_cast<std::intptr_t>(disp32));
            std::uintptr_t prevTarget = 0U;
            std::memcpy(&prevTarget, reinterpret_cast<const void*>(slotAddr), sizeof(prevTarget));

            std::uint8_t* tramp = arena.Alloc(14U);
            std::uint8_t* relay = arena.Alloc(14U);
            std::int32_t newRel = 0;
            if (!tramp || !relay || !TryMakeRel32Jmp(site, reinterpret_cast<std::uintptr_t>(relay), newRel)) {
                Logf("[HOOK] FF25-rel chain alloc/range failed for %s @ 0x%llX",
                     name, static_cast<unsigned long long>(site));
                return false;
            }
            EmitAbsJmp(tramp, prevTarget);
            EmitAbsJmp(relay, reinterpret_cast<std::uintptr_t>(detour));
            FlushInstructionCache(GetCurrentProcess(), tramp, 14U);
            FlushInstructionCache(GetCurrentProcess(), relay, 14U);

            std::uint8_t patch[6] = {};
            patch[0] = 0xE9U;
            std::memcpy(patch + 1, &newRel, sizeof(newRel));
            patch[5] = 0x90U;

            std::memcpy(h.written, patch, 6U);
            h.patch_len = 6U;
            h.trampoline = tramp;
            h.relay = relay;
            if (out_orig) *out_orig = tramp;

            const WriteExecResult wr = WriteExecMemChecked(site, h.orig, patch, 6U);
            if (wr == WriteExecResult::ContentChanged) {
                Logf("[HOOK] Site 0x%llX changed concurrently while chaining FF25-rel %s; retrying (%d/%d)...",
                     static_cast<unsigned long long>(site), name, raceAttempt + 1, kMaxRaceRetries);
                continue;
            }
            if (wr != WriteExecResult::Ok) {
                resetHook();
                Logf("[HOOK] WriteExecMem failed chaining FF25-rel %s", name);
                return false;
            }
            h.installed = true;
            Logf("[HOOK] Chained %s @ 0x%llX (FF25-rel -> 0x%llX)",
                 name, static_cast<unsigned long long>(site), static_cast<unsigned long long>(prevTarget));
            return true;
        }

        // Case 5: Already hooked with 7-byte absolute indirect jmp FF 24 25 <disp32>.
        if (code[0] == 0xFFU && code[1] == 0x24U && code[2] == 0x25U) {
            std::memcpy(h.orig, code, 7U);
            std::int32_t disp32 = 0;
            std::memcpy(&disp32, h.orig + 3, sizeof(disp32));
            const std::uintptr_t slotAddr = static_cast<std::uintptr_t>(static_cast<std::intptr_t>(disp32));
            if (!slotAddr) {
                Logf("[HOOK] FF2425 chain null slot address for %s @ 0x%llX",
                     name, static_cast<unsigned long long>(site));
                return false;
            }
            std::uintptr_t prevTarget = 0U;
            std::memcpy(&prevTarget, reinterpret_cast<const void*>(slotAddr), sizeof(prevTarget));
            if (!prevTarget) {
                Logf("[HOOK] FF2425 chain null target for %s @ 0x%llX",
                     name, static_cast<unsigned long long>(site));
                return false;
            }
            const ChainAttempt res = TryChainRel32OverExternal(
                arena, h, name, site, 7U, prevTarget, detour, out_orig, "FF2425");
            if (res == ChainAttempt::Ok) return true;
            if (res == ChainAttempt::Retry) continue;
            return false;
        }

        // Case 6: Already hooked with 12-byte mov rax, imm64; jmp rax (48 B8 <imm64> FF E0).
        if (code[0] == 0x48U && code[1] == 0xB8U && code[10] == 0xFFU && code[11] == 0xE0U) {
            std::memcpy(h.orig, code, 12U);
            std::uintptr_t prevTarget = 0U;
            std::memcpy(&prevTarget, h.orig + 2, sizeof(prevTarget));
            if (!prevTarget) {
                Logf("[HOOK] MOVRAX chain null target for %s @ 0x%llX",
                     name, static_cast<unsigned long long>(site));
                return false;
            }
            const ChainAttempt res = TryChainRel32OverExternal(
                arena, h, name, site, 12U, prevTarget, detour, out_orig, "MOVRAX");
            if (res == ChainAttempt::Ok) return true;
            if (res == ChainAttempt::Retry) continue;
            return false;
        }

        LogPrologueMismatchBytes(name, site, code);
        return false;
    }

    Logf("[HOOK] Exhausted %d concurrent-modification retries for %s @ 0x%llX",
         kMaxRaceRetries, name, static_cast<unsigned long long>(site));
    return false;
}

bool InstallDirectReplaceHook(InlineHook& h, const char* name, std::uintptr_t site,
                              const std::uint8_t* expected, std::size_t verify_len,
                              void* detour) {
    constexpr std::size_t kDirectPatchLen = 14U;
    static_assert(kDirectPatchLen <= sizeof(h.orig), "InlineHook::orig must fit 14-byte abs jmp");

    h.name = name;
    h.site = site;
    h.patch_len = 0U;
    h.trampoline = nullptr;
    h.relay = nullptr;
    h.installed = false;

    if (!name || !site || !expected || !detour) {
        Logf("[HOOK] Invalid null parameter for direct %s", name ? name : "<null>");
        return false;
    }
    if (verify_len == 0U || verify_len > sizeof(h.orig)) {
        Logf("[HOOK] Invalid verify_len=%zu for direct %s (valid: 1..%zu)", verify_len, name, sizeof(h.orig));
        return false;
    }

    const auto* code = reinterpret_cast<const std::uint8_t*>(site);
    if (std::memcmp(code, expected, verify_len) != 0) {
        LogPrologueMismatchBytes(name, site, code);
        return false;
    }
    std::memcpy(h.orig, code, kDirectPatchLen);

    std::uint8_t patch[kDirectPatchLen] = {};
    EmitAbsJmp(patch, reinterpret_cast<std::uintptr_t>(detour));
    std::memcpy(h.written, patch, kDirectPatchLen);
    h.patch_len = kDirectPatchLen;

    const WriteExecResult wr = WriteExecMemChecked(site, h.orig, patch, kDirectPatchLen);
    if (wr != WriteExecResult::Ok) {
        h.patch_len = 0U;
        Logf("[HOOK] WriteExecMem %s for direct %s",
             (wr == WriteExecResult::ContentChanged) ? "detected concurrent modification" : "failed", name);
        return false;
    }
    h.installed = true;
    Logf("[HOOK] Installed direct %s @ 0x%llX", name, static_cast<unsigned long long>(site));
    return true;
}

static bool InstallCallSiteHook(HookArena& arena, InlineHook& h, const char* name, std::uintptr_t site,
                                const std::uint8_t* expected, std::size_t length, void* detour,
                                void* original, std::uint8_t opcode = 0xE8U) {
    if (std::memcmp(reinterpret_cast<const void*>(site), expected, length) != 0) {
        Logf("[HOOK] Call mismatch for %s @ 0x%llX", name, static_cast<unsigned long long>(site));
        return false;
    }

    auto* relay = arena.Alloc(14U);
    std::int32_t displacement = 0;
    if (!relay || !TryMakeRel32Jmp(site, reinterpret_cast<std::uintptr_t>(relay), displacement)) {
        Logf("[HOOK] Could not allocate a rel32 relay for %s", name);
        return false;
    }
    EmitAbsJmp(relay, reinterpret_cast<std::uintptr_t>(detour));
    FlushInstructionCache(GetCurrentProcess(), relay, 14U);

    std::uint8_t patch[sizeof(h.written)];
    std::memset(patch, 0x90, length);
    patch[0] = opcode;
    std::memcpy(patch + 1, &displacement, sizeof(displacement));
    if (WriteExecMemChecked(site, expected, patch, length) != WriteExecResult::Ok) {
        Logf("[HOOK] Could not patch the rel32 dispatch for %s", name);
        return false;
    }
    h.name = name;
    h.site = site;
    h.patch_len = length;
    h.relay = relay;
    std::memcpy(h.orig, expected, length);
    std::memcpy(h.written, patch, length);
    h.trampoline = original;
    h.installed = true;
    Logf("[HOOK] Installed rel32 dispatch %s @ 0x%llX", name, static_cast<unsigned long long>(site));
    return true;
}

bool InstallRelativeCallHook(HookArena& arena, InlineHook& h, const char* name, std::uintptr_t site,
                             const std::uint8_t* expected, std::size_t verify_len, void* detour) {
    if (verify_len != 5U || expected[0] != 0xE8) return false;
    std::int32_t displacement;
    std::memcpy(&displacement, expected + 1, sizeof(displacement));
    return InstallCallSiteHook(arena, h, name, site, expected, verify_len, detour,
                               reinterpret_cast<void*>(site + verify_len + displacement));
}

bool InstallVirtualCallHook(HookArena& arena, InlineHook& h, const char* name, std::uintptr_t site,
                            const std::uint8_t* expected, std::size_t verify_len, void* detour) {
    constexpr std::uint8_t kCall[] = {0x41, 0xFF, 0x90, 0xA0, 0, 0, 0};
    constexpr std::uint8_t kTailCall[] = {0x41, 0xFF, 0xA0, 0xA0, 0, 0, 0};
    if (verify_len != sizeof(kCall) || std::memcmp(expected, kCall, sizeof(kCall)) != 0) return false;
    auto* original = arena.Alloc(sizeof(kTailCall));
    if (!original) return false;
    std::memcpy(original, kTailCall, sizeof(kTailCall));
    FlushInstructionCache(GetCurrentProcess(), original, sizeof(kTailCall));
    return InstallCallSiteHook(arena, h, name, site, expected, verify_len, detour, original);
}

bool InstallByteCompareHook(HookArena& arena, InlineHook& h, const char* name, std::uintptr_t site,
                            const std::uint8_t* expected, std::size_t verify_len, void* detour) {
    if (verify_len != 7U || expected[0] != 0x80U || expected[1] != 0xB8U || expected[6] != 0U) return false;
    auto* original = arena.Alloc(verify_len + 1U);
    if (!original) return false;
    std::memcpy(original, expected, verify_len);
    original[verify_len] = 0xC3U;
    FlushInstructionCache(GetCurrentProcess(), original, verify_len + 1U);
    return InstallCallSiteHook(arena, h, name, site, expected, verify_len, detour, original);
}

bool InstallInstructionCallHook(HookArena& arena, InlineHook& h, const char* name, std::uintptr_t site,
                                const std::uint8_t* expected, std::size_t verify_len, void* detour) {
    if (verify_len < 5U || verify_len > sizeof(h.written)) return false;
    auto* original = arena.Alloc(verify_len + 1U);
    if (!original) return false;
    std::memcpy(original, expected, verify_len);
    original[verify_len] = 0xC3U;
    FlushInstructionCache(GetCurrentProcess(), original, verify_len + 1U);
    return InstallCallSiteHook(arena, h, name, site, expected, verify_len, detour, original);
}

bool InstallPointerLoadHook(HookArena& arena, InlineHook& h, const char* name, std::uintptr_t site,
                            const std::uint8_t* expected, std::size_t verify_len, void* detour) {
    if (verify_len != 7U || expected[0] != 0x48U || expected[1] != 0x8BU ||
        (expected[2] != 0x05U && expected[2] != 0x0DU && expected[2] != 0x15U)) return false;
    // Bypass after unhooking uses the original address even if the arena is out of RIP range.
    const auto reg = (expected[2] >> 3U) & 7U;
    std::uint8_t load[] = {0x48, 0xA1, 0, 0, 0, 0, 0, 0, 0, 0, 0xC3, 0, 0, 0};
    if (reg != 0U) {
        load[1] = static_cast<std::uint8_t>(0xB8U + reg);
        load[10] = 0x48U;
        load[11] = 0x8BU;
        load[12] = static_cast<std::uint8_t>(reg * 9U);
        load[13] = 0xC3U;
    }
    std::int32_t displacement;
    std::memcpy(&displacement, expected + 3U, sizeof(displacement));
    const auto address = site + verify_len + displacement;
    std::memcpy(load + 2U, &address, sizeof(address));
    auto* original = arena.Alloc(sizeof(load));
    if (!original) return false;
    std::memcpy(original, load, sizeof(load));
    FlushInstructionCache(GetCurrentProcess(), original, sizeof(load));
    return InstallCallSiteHook(arena, h, name, site, expected, verify_len, detour, original);
}

bool InstallDrawDispatchHook(HookArena& arena, InlineHook& h, const char* name, std::uintptr_t site,
                             const std::uint8_t* expected, std::size_t verify_len, void* detour) {
    constexpr std::uint8_t kDispatch[] = {0x49, 0x8B, 0xC8, 0x48, 0xFF, 0x60, 0x60};
    if (verify_len != sizeof(kDispatch) || std::memcmp(expected, kDispatch, sizeof(kDispatch)) != 0) return false;
    auto* original = arena.Alloc(sizeof(kDispatch));
    if (!original) return false;
    std::memcpy(original, kDispatch, sizeof(kDispatch));
    FlushInstructionCache(GetCurrentProcess(), original, sizeof(kDispatch));
    return InstallCallSiteHook(arena, h, name, site, expected, verify_len, detour, original, 0xE9U);
}

bool RemoveHook(InlineHook& h) {
    if (!h.installed) {
        return true;
    }
    if (!h.site || h.patch_len < 5U || h.patch_len > sizeof(h.orig)) {
        return false;
    }

    const WriteExecResult wr = WriteExecMemChecked(h.site, h.written, h.orig, h.patch_len);
    if (wr == WriteExecResult::Ok) {
        h.installed = false;
        return true;
    }

    if (wr == WriteExecResult::ContentChanged) {
        // Another plugin chained on top of our hook after we installed it.
        // Do not overwrite their site patch; instead bypass our detour via relay and keep HookArena mapped.
        if (h.relay && h.trampoline) {
            std::uint8_t bypass[14] = {};
            EmitAbsJmp(bypass, reinterpret_cast<std::uintptr_t>(h.trampoline));
            if (WriteExecMem(reinterpret_cast<std::uintptr_t>(h.relay), bypass, sizeof(bypass))) {
                h.installed = false;
                Logf("[HOOK] Bypassed externally-chained %s @ 0x%llX via relay (keeping arena mapped).",
                     h.name ? h.name : "<unnamed>", static_cast<unsigned long long>(h.site));
                return false;
            }
        }
        Logf("[HOOK] Skipped restoring externally-modified %s @ 0x%llX (keeping arena mapped).",
             h.name ? h.name : "<unnamed>", static_cast<unsigned long long>(h.site));
        return false;
    }

    Logf("[HOOK] WriteExecMem failed removing %s @ 0x%llX",
         h.name ? h.name : "<unnamed>", static_cast<unsigned long long>(h.site));
    return false;
}

} // namespace mhw_ally
