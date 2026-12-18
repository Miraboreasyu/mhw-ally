#include "mhw_ally/core/hook_engine.h"
#include "mhw_ally/core/log.h"
#include "mhw_hook/detour.h"
#include "mhw_hook/memory.h"

#include <tlhelp32.h>

#include <algorithm>
#include <cstring>
#include <vector>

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

    // Calls GetThreadContext on every suspended thread once (which also synchronizes suspension)
    // and caches every thread's RIP in stack storage. Returns false if any live thread's context
    // could not be read.
    bool CaptureRips() {
        rip_count_ = 0U;
        for (std::size_t i = 0U; i < count_; ++i) {
            alignas(16) CONTEXT ctx{};
            ctx.ContextFlags = CONTEXT_CONTROL;
            if (!GetThreadContext(handles_[i], &ctx)) {
                if (WaitForSingleObject(handles_[i], 0) != WAIT_OBJECT_0) {
                    return false;
                }
                continue;
            }
            rips_[rip_count_++] = static_cast<std::uintptr_t>(ctx.Rip);
        }
        return true;
    }

    bool HasCapturedRipInRange(std::uintptr_t rangeStart, std::size_t rangeLen) const {
        const std::uintptr_t rangeEnd = rangeStart + rangeLen;
        for (std::size_t i = 0U; i < rip_count_; ++i) {
            if (rips_[i] >= rangeStart && rips_[i] < rangeEnd) {
                return true;
            }
        }
        return false;
    }

    // Calls GetThreadContext on every suspended thread (which also synchronizes suspension)
    // and reports whether any thread's RIP currently lies within [rangeStart, rangeStart + rangeLen).
    bool HasRipInRange(std::uintptr_t rangeStart, std::size_t rangeLen) {
        if (!CaptureRips()) {
            return true;
        }
        return HasCapturedRipInRange(rangeStart, rangeLen);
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
        rip_count_ = 0U;
    }

private:
    HANDLE         handles_[kMaxThreads] = {};
    std::uintptr_t rips_[kMaxThreads] = {};
    std::size_t    count_ = 0U;
    std::size_t    rip_count_ = 0U;
};

enum class PendingKind : std::uint8_t {
    TrampolineClean,
    TrampolineChained,
    DirectReplace,
    CallSite,
};

enum class BatchPatchState : std::uint8_t {
    Pending,
    Committed,
    RipConflict,
    ContentChanged,
    Failed,
};

struct PendingInstall {
    InlineHook*         hook = nullptr;
    PendingKind         kind = PendingKind::TrampolineClean;
    HookArena*          arena = nullptr;
    const std::uint8_t* expected_orig = nullptr;
    std::size_t         copy_len = 0U;
    void*               detour = nullptr;
    void**              out_orig = nullptr;
    std::size_t         rel32_offset = 0U;
    const char*         chain_tag = nullptr;
    std::uintptr_t      chain_target = 0U;
    BatchPatchState     state = BatchPatchState::Pending;
};

struct PendingRemove {
    InlineHook*     hook = nullptr;
    BatchPatchState state = BatchPatchState::Pending;
};

bool                        g_install_batch_active = false;
ULONGLONG                   g_install_batch_start_ms = 0ULL;
std::vector<PendingInstall> g_pending_installs;

bool                        g_remove_batch_active = false;
ULONGLONG                   g_remove_batch_start_ms = 0ULL;
std::vector<PendingRemove>  g_pending_removes;

void StageInstallEntry(InlineHook& h, PendingKind kind, HookArena* arena,
                       const std::uint8_t* expectedOrig, std::size_t copyLen,
                       void* detour, void** outOrig, std::size_t rel32Offset,
                       const char* chainTag = nullptr, std::uintptr_t chainTarget = 0U) {
    PendingInstall entry{};
    entry.hook = &h;
    entry.kind = kind;
    entry.arena = arena;
    entry.expected_orig = expectedOrig;
    entry.copy_len = copyLen;
    entry.detour = detour;
    entry.out_orig = outOrig;
    entry.rel32_offset = rel32Offset;
    entry.chain_tag = chainTag;
    entry.chain_target = chainTarget;
    entry.state = BatchPatchState::Pending;
    g_pending_installs.push_back(entry);
}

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
    mhw_hook::EmitAbsJmp14(dst, target);
}

bool TryMakeRel32Jmp(std::uintptr_t site, std::uintptr_t target, std::int32_t& outRel32) {
    if (!mhw_hook::InRel32(site + 5U, target)) {
        return false;
    }
    outRel32 = static_cast<std::int32_t>(
        static_cast<std::int64_t>(target) - static_cast<std::int64_t>(site + 5U));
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
                                       void** out_orig, const char* kindTag,
                                       const std::uint8_t* expectedOrig, std::size_t copyLen,
                                       std::size_t rel32Offset) {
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

    if (g_install_batch_active) {
        StageInstallEntry(h, PendingKind::TrampolineChained, &arena, expectedOrig, copyLen,
                          detour, out_orig, rel32Offset, kindTag, prevTarget);
        return ChainAttempt::Ok;
    }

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

bool HookArena::AllocateChunk(std::size_t min_size) {
    const std::size_t alloc_size = (std::max)(chunk_size_, (min_size + 0xFFFU) & ~std::size_t(0xFFFU));
    std::uintptr_t mem = 0U;
    if (mod_base_ != 0U && mod_end_ > mod_base_) {
        mem = mhw_hook::ReserveNearModule(
            mod_base_, mod_end_, alloc_size, /*commit=*/true, /*executable=*/true);
    }
    if (!mem) {
        void* p = VirtualAlloc(nullptr, alloc_size, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
        mem = reinterpret_cast<std::uintptr_t>(p);
    }
    if (!mem) return false;
    Chunk ch{};
    ch.base = reinterpret_cast<std::uint8_t*>(mem);
    ch.cap  = alloc_size;
    ch.used = 0U;
    chunks_.push_back(ch);
    return true;
}

bool HookArena::Init(std::uintptr_t mod_base, std::size_t size) {
    if (size == 0U) return false;
    if (!chunks_.empty()) return true;

    chunk_size_ = (size + 0xFFFU) & ~std::size_t(0xFFFU);
    mod_base_   = mod_base;
    mod_end_    = (mod_base != 0U) ? (mod_base + 0x05600000ULL) : 0U;
    if (mod_base != 0U) {
        std::uintptr_t resolvedBase = mod_base;
        std::uintptr_t resolvedEnd  = mod_end_;
        if (mhw_hook::GetModuleBounds(reinterpret_cast<void*>(mod_base), resolvedBase, resolvedEnd) &&
            resolvedEnd > resolvedBase) {
            mod_base_ = resolvedBase;
            mod_end_  = resolvedEnd;
        }
    }
    return AllocateChunk(chunk_size_);
}

std::uint8_t* HookArena::Alloc(std::size_t n) {
    if (n == 0U) return nullptr;
    for (Chunk& ch : chunks_) {
        const std::size_t aligned = (ch.used + 15U) & ~std::size_t(15U);
        if (ch.base && aligned <= ch.cap && n <= ch.cap - aligned) {
            std::uint8_t* p = ch.base + aligned;
            ch.used = aligned + n;
            return p;
        }
    }
    if (!AllocateChunk(n)) return nullptr;
    Chunk& ch = chunks_.back();
    std::uint8_t* p = ch.base;
    ch.used = n;
    return p;
}

void HookArena::Shutdown() {
    for (Chunk& ch : chunks_) {
        if (ch.base) {
            mhw_hook::ReleaseRegion(reinterpret_cast<std::uintptr_t>(ch.base));
        }
    }
    chunks_.clear();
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
            const std::size_t trampReserve = copy_len + 32U;
            std::uint8_t* tramp = arena.Alloc(trampReserve);
            std::uint8_t* relay = arena.Alloc(14U);
            if (!tramp || !relay) {
                Logf("[HOOK] Arena alloc failed for %s", name);
                return false;
            }
            std::size_t emittedLen = copy_len;
            if (rel32Offset != 0U) {
                std::memcpy(tramp, h.orig, copy_len);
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
            } else {
                const std::size_t relocLen = mhw_hook::RelocatePrologueX64(
                    site, h.orig, copy_len,
                    reinterpret_cast<std::uintptr_t>(tramp), tramp, trampReserve - 14U);
                if (relocLen > 0U) {
                    emittedLen = relocLen;
                } else {
                    std::memcpy(tramp, h.orig, copy_len);
                }
            }
            EmitAbsJmp(tramp + emittedLen, site + copy_len);
            EmitAbsJmp(relay, reinterpret_cast<std::uintptr_t>(detour));
            FlushInstructionCache(GetCurrentProcess(), tramp, emittedLen + 14U);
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

            if (g_install_batch_active) {
                StageInstallEntry(h, PendingKind::TrampolineClean, &arena, expected, copy_len,
                                  detour, out_orig, rel32Offset);
                return true;
            }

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

            if (g_install_batch_active) {
                StageInstallEntry(h, PendingKind::TrampolineChained, &arena, expected, copy_len,
                                  detour, out_orig, rel32Offset, "E9", prevTarget);
                return true;
            }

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

            if (g_install_batch_active) {
                StageInstallEntry(h, PendingKind::TrampolineChained, &arena, expected, copy_len,
                                  detour, out_orig, rel32Offset, "FF25", prevTarget);
                return true;
            }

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
            if (!mhw_hook::TryReadPtrSEH(slotAddr, prevTarget) || !mhw_hook::IsCanonicalUserPtr(prevTarget)) {
                Logf("[HOOK] FF25-rel chain invalid target slot 0x%llX for %s @ 0x%llX",
                     static_cast<unsigned long long>(slotAddr), name, static_cast<unsigned long long>(site));
                return false;
            }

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

            if (g_install_batch_active) {
                StageInstallEntry(h, PendingKind::TrampolineChained, &arena, expected, copy_len,
                                  detour, out_orig, rel32Offset, "FF25-rel", prevTarget);
                return true;
            }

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
            if (!mhw_hook::TryReadPtrSEH(slotAddr, prevTarget) || !mhw_hook::IsCanonicalUserPtr(prevTarget)) {
                Logf("[HOOK] FF2425 chain invalid target slot 0x%llX for %s @ 0x%llX",
                     static_cast<unsigned long long>(slotAddr), name, static_cast<unsigned long long>(site));
                return false;
            }
            const ChainAttempt res = TryChainRel32OverExternal(
                arena, h, name, site, 7U, prevTarget, detour, out_orig, "FF2425",
                expected, copy_len, rel32Offset);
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
                arena, h, name, site, 12U, prevTarget, detour, out_orig, "MOVRAX",
                expected, copy_len, rel32Offset);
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

    if (g_install_batch_active) {
        StageInstallEntry(h, PendingKind::DirectReplace, nullptr, expected, verify_len, detour, nullptr, 0U);
        return true;
    }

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

    h.name = name;
    h.site = site;
    h.patch_len = length;
    h.relay = relay;
    std::memcpy(h.orig, expected, length);
    std::memcpy(h.written, patch, length);
    h.trampoline = original;
    h.installed = false;

    if (g_install_batch_active) {
        StageInstallEntry(h, PendingKind::CallSite, &arena, expected, length, detour, nullptr, 0U);
        return true;
    }

    if (WriteExecMemChecked(site, expected, patch, length) != WriteExecResult::Ok) {
        h.patch_len = 0U;
        h.relay = nullptr;
        h.trampoline = nullptr;
        Logf("[HOOK] Could not patch the rel32 dispatch for %s", name);
        return false;
    }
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

    if (g_remove_batch_active) {
        g_pending_removes.push_back(PendingRemove{&h, BatchPatchState::Pending});
        return true;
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

void BeginHookInstallBatch() {
    g_pending_installs.clear();
    g_pending_installs.reserve(1024U);
    g_install_batch_start_ms = GetTickCount64();
    g_install_batch_active = true;
}

void AbortHookInstallBatch() {
    g_install_batch_active = false;
    for (auto& entry : g_pending_installs) {
        if (entry.hook && !entry.hook->installed) {
            entry.hook->patch_len = 0U;
            entry.hook->trampoline = nullptr;
            entry.hook->relay = nullptr;
            if (entry.out_orig) *entry.out_orig = nullptr;
        }
    }
    g_pending_installs.clear();
}

bool CommitHookInstallBatch() {
    g_install_batch_active = false;
    if (g_pending_installs.empty()) {
        return true;
    }

    const ULONGLONG commitStartMs = GetTickCount64();
    const ULONGLONG stageMs = commitStartMs - g_install_batch_start_ms;

    // Sort by virtual address before suspending threads so VirtualProtect can coalesce
    // hooks sharing the same 4 KB page with zero heap allocations inside the suspended window.
    std::vector<std::size_t> order(g_pending_installs.size());
    for (std::size_t i = 0U; i < order.size(); ++i) {
        order[i] = i;
    }
    std::sort(order.begin(), order.end(), [](std::size_t a, std::size_t b) {
        return g_pending_installs[a].hook->site < g_pending_installs[b].hook->site;
    });

    constexpr int kMaxAttempts = 16;
    std::size_t ripRetries = 0U;

    for (int attempt = 0; attempt < kMaxAttempts; ++attempt) {
        std::size_t ripConflictCount = 0U;
        bool wroteAny = false;
        {
            ScopedSuspendOtherThreads suspender;
            const bool suspended = suspender.SuspendAll();
            const bool ripsOk = !suspended || suspender.CaptureRips();

            if (!ripsOk) {
                for (std::size_t idx : order) {
                    auto& e = g_pending_installs[idx];
                    if (e.state == BatchPatchState::Pending || e.state == BatchPatchState::RipConflict) {
                        e.state = BatchPatchState::RipConflict;
                        ++ripConflictCount;
                    }
                }
            } else {
                // Pass 1: check RIP conflicts and concurrent modifications before changing page protections.
                for (std::size_t idx : order) {
                    auto& e = g_pending_installs[idx];
                    if (e.state != BatchPatchState::Pending && e.state != BatchPatchState::RipConflict) {
                        continue;
                    }
                    InlineHook& h = *e.hook;
                    if (suspended && suspender.HasCapturedRipInRange(h.site, h.patch_len)) {
                        e.state = BatchPatchState::RipConflict;
                        ++ripConflictCount;
                        continue;
                    }
                    if (std::memcmp(reinterpret_cast<const void*>(h.site), h.orig, h.patch_len) != 0) {
                        e.state = BatchPatchState::ContentChanged;
                        continue;
                    }
                    e.state = BatchPatchState::Pending;
                }

                // Pass 2: write all ready patches in ascending address order with page-coalesced VirtualProtect.
                std::uintptr_t curStart = 0U;
                std::uintptr_t curEnd = 0U;
                DWORD curOldProt = 0U;

                for (std::size_t idx : order) {
                    auto& e = g_pending_installs[idx];
                    if (e.state != BatchPatchState::Pending) {
                        continue;
                    }
                    InlineHook& h = *e.hook;
                    const std::uintptr_t pStart = h.site & ~std::uintptr_t(0xFFFU);
                    const std::uintptr_t pEnd = ((h.site + h.patch_len - 1U) & ~std::uintptr_t(0xFFFU)) + 0x1000U;

                    if (curStart != 0U && (pStart < curStart || pEnd > curEnd)) {
                        DWORD dummy = 0U;
                        VirtualProtect(reinterpret_cast<void*>(curStart), curEnd - curStart, curOldProt, &dummy);
                        curStart = 0U;
                        curEnd = 0U;
                    }
                    if (curStart == 0U) {
                        if (!VirtualProtect(reinterpret_cast<void*>(pStart), pEnd - pStart,
                                            PAGE_EXECUTE_READWRITE, &curOldProt)) {
                            e.state = BatchPatchState::Failed;
                            continue;
                        }
                        curStart = pStart;
                        curEnd = pEnd;
                    }

                    std::memcpy(reinterpret_cast<void*>(h.site), h.written, h.patch_len);
                    h.installed = true;
                    e.state = BatchPatchState::Committed;
                    wroteAny = true;
                }

                if (curStart != 0U) {
                    DWORD dummy = 0U;
                    VirtualProtect(reinterpret_cast<void*>(curStart), curEnd - curStart, curOldProt, &dummy);
                }
                if (wroteAny) {
                    FlushInstructionCache(GetCurrentProcess(), nullptr, 0U);
                }
            }
        }

        if (ripConflictCount == 0U) {
            break;
        }
        ++ripRetries;
        SwitchToThread();
    }

    // Threads are now resumed; handle any rare concurrent changes, failures, and logging.
    bool allOk = true;
    std::size_t cleanCount = 0U;
    std::size_t chainedCount = 0U;
    std::size_t directCount = 0U;
    std::size_t callsiteCount = 0U;
    std::size_t contentRetries = 0U;

    for (auto& e : g_pending_installs) {
        InlineHook& h = *e.hook;
        if (e.state == BatchPatchState::Committed) {
            switch (e.kind) {
            case PendingKind::TrampolineClean:
                ++cleanCount;
                break;
            case PendingKind::TrampolineChained:
                ++chainedCount;
                Logf("[HOOK] Chained %s @ 0x%llX (%s -> 0x%llX)",
                     h.name ? h.name : "<unnamed>",
                     static_cast<unsigned long long>(h.site),
                     e.chain_tag ? e.chain_tag : "ext",
                     static_cast<unsigned long long>(e.chain_target));
                break;
            case PendingKind::DirectReplace:
                ++directCount;
                break;
            case PendingKind::CallSite:
                ++callsiteCount;
                break;
            }
            continue;
        }

        if (e.state == BatchPatchState::ContentChanged &&
            (e.kind == PendingKind::TrampolineClean || e.kind == PendingKind::TrampolineChained) &&
            e.arena && e.expected_orig && e.detour) {
            ++contentRetries;
            Logf("[HOOK] Site 0x%llX changed concurrently during batch for %s; re-chaining...",
                 static_cast<unsigned long long>(h.site), h.name ? h.name : "<unnamed>");
            if (InstallTrampolineHook(*e.arena, h, h.name, h.site, e.expected_orig, e.copy_len,
                                      e.detour, e.out_orig, e.rel32_offset)) {
                e.state = BatchPatchState::Committed;
                ++chainedCount;
                continue;
            }
            e.state = BatchPatchState::Failed;
        }

        allOk = false;
        if (e.state == BatchPatchState::RipConflict) {
            Logf("[HOOK] Batch WriteExecMem aborted after %d RIP-conflict retries for %s @ 0x%llX (len=%zu)",
                 kMaxAttempts, h.name ? h.name : "<unnamed>",
                 static_cast<unsigned long long>(h.site), h.patch_len);
        } else if (e.state == BatchPatchState::ContentChanged) {
            Logf("[HOOK] Batch WriteExecMem detected concurrent modification for %s @ 0x%llX",
                 h.name ? h.name : "<unnamed>", static_cast<unsigned long long>(h.site));
        } else {
            Logf("[HOOK] Batch WriteExecMem failed for %s @ 0x%llX",
                 h.name ? h.name : "<unnamed>", static_cast<unsigned long long>(h.site));
        }

        if (!h.installed) {
            h.patch_len = 0U;
            h.trampoline = nullptr;
            h.relay = nullptr;
            if (e.out_orig) *e.out_orig = nullptr;
        }
    }

    const ULONGLONG nowMs = GetTickCount64();
    const ULONGLONG commitMs = nowMs - commitStartMs;
    const ULONGLONG totalMs = nowMs - g_install_batch_start_ms;
    const std::size_t committedTotal = cleanCount + chainedCount + directCount + callsiteCount;

    Logf("[HOOK] Batch installed %zu/%zu hooks in %llu ms (stage=%llu ms, commit=%llu ms, clean=%zu, chained=%zu, direct=%zu, callsite=%zu, ripRetries=%zu, contentRetries=%zu)",
         committedTotal, g_pending_installs.size(),
         static_cast<unsigned long long>(totalMs),
         static_cast<unsigned long long>(stageMs),
         static_cast<unsigned long long>(commitMs),
         cleanCount, chainedCount, directCount, callsiteCount,
         ripRetries, contentRetries);

    g_pending_installs.clear();
    return allOk;
}

void BeginHookRemoveBatch() {
    g_pending_removes.clear();
    g_pending_removes.reserve(1024U);
    g_remove_batch_start_ms = GetTickCount64();
    g_remove_batch_active = true;
}

bool CommitHookRemoveBatch() {
    g_remove_batch_active = false;
    if (g_pending_removes.empty()) {
        return true;
    }

    std::vector<std::size_t> order(g_pending_removes.size());
    for (std::size_t i = 0U; i < order.size(); ++i) {
        order[i] = i;
    }
    std::sort(order.begin(), order.end(), [](std::size_t a, std::size_t b) {
        return g_pending_removes[a].hook->site < g_pending_removes[b].hook->site;
    });

    constexpr int kMaxAttempts = 16;
    for (int attempt = 0; attempt < kMaxAttempts; ++attempt) {
        std::size_t ripConflictCount = 0U;
        bool wroteAny = false;
        {
            ScopedSuspendOtherThreads suspender;
            const bool suspended = suspender.SuspendAll();
            const bool ripsOk = !suspended || suspender.CaptureRips();

            if (!ripsOk) {
                for (std::size_t idx : order) {
                    auto& e = g_pending_removes[idx];
                    if (e.state == BatchPatchState::Pending || e.state == BatchPatchState::RipConflict) {
                        e.state = BatchPatchState::RipConflict;
                        ++ripConflictCount;
                    }
                }
            } else {
                for (std::size_t idx : order) {
                    auto& e = g_pending_removes[idx];
                    if (e.state != BatchPatchState::Pending && e.state != BatchPatchState::RipConflict) {
                        continue;
                    }
                    InlineHook& h = *e.hook;
                    if (!h.installed) {
                        e.state = BatchPatchState::Committed;
                        continue;
                    }
                    if (suspended && suspender.HasCapturedRipInRange(h.site, h.patch_len)) {
                        e.state = BatchPatchState::RipConflict;
                        ++ripConflictCount;
                        continue;
                    }
                    if (std::memcmp(reinterpret_cast<const void*>(h.site), h.written, h.patch_len) != 0) {
                        e.state = BatchPatchState::ContentChanged;
                        continue;
                    }
                    e.state = BatchPatchState::Pending;
                }

                std::uintptr_t curStart = 0U;
                std::uintptr_t curEnd = 0U;
                DWORD curOldProt = 0U;

                for (std::size_t idx : order) {
                    auto& e = g_pending_removes[idx];
                    if (e.state != BatchPatchState::Pending) {
                        continue;
                    }
                    InlineHook& h = *e.hook;
                    const std::uintptr_t pStart = h.site & ~std::uintptr_t(0xFFFU);
                    const std::uintptr_t pEnd = ((h.site + h.patch_len - 1U) & ~std::uintptr_t(0xFFFU)) + 0x1000U;

                    if (curStart != 0U && (pStart < curStart || pEnd > curEnd)) {
                        DWORD dummy = 0U;
                        VirtualProtect(reinterpret_cast<void*>(curStart), curEnd - curStart, curOldProt, &dummy);
                        curStart = 0U;
                        curEnd = 0U;
                    }
                    if (curStart == 0U) {
                        if (!VirtualProtect(reinterpret_cast<void*>(pStart), pEnd - pStart,
                                            PAGE_EXECUTE_READWRITE, &curOldProt)) {
                            e.state = BatchPatchState::Failed;
                            continue;
                        }
                        curStart = pStart;
                        curEnd = pEnd;
                    }

                    std::memcpy(reinterpret_cast<void*>(h.site), h.orig, h.patch_len);
                    h.installed = false;
                    e.state = BatchPatchState::Committed;
                    wroteAny = true;
                }

                if (curStart != 0U) {
                    DWORD dummy = 0U;
                    VirtualProtect(reinterpret_cast<void*>(curStart), curEnd - curStart, curOldProt, &dummy);
                }
                if (wroteAny) {
                    FlushInstructionCache(GetCurrentProcess(), nullptr, 0U);
                }
            }
        }

        if (ripConflictCount == 0U) {
            break;
        }
        SwitchToThread();
    }

    bool allRestored = true;
    std::size_t restoredCount = 0U;
    std::size_t bypassedCount = 0U;
    for (auto& e : g_pending_removes) {
        InlineHook& h = *e.hook;
        if (e.state == BatchPatchState::Committed) {
            ++restoredCount;
            continue;
        }
        if (e.state == BatchPatchState::ContentChanged) {
            allRestored = false;
            if (h.relay && h.trampoline) {
                std::uint8_t bypass[14] = {};
                EmitAbsJmp(bypass, reinterpret_cast<std::uintptr_t>(h.trampoline));
                if (WriteExecMem(reinterpret_cast<std::uintptr_t>(h.relay), bypass, sizeof(bypass))) {
                    h.installed = false;
                    ++bypassedCount;
                    Logf("[HOOK] Bypassed externally-chained %s @ 0x%llX via relay (keeping arena mapped).",
                         h.name ? h.name : "<unnamed>", static_cast<unsigned long long>(h.site));
                    continue;
                }
            }
            Logf("[HOOK] Skipped restoring externally-modified %s @ 0x%llX (keeping arena mapped).",
                 h.name ? h.name : "<unnamed>", static_cast<unsigned long long>(h.site));
            continue;
        }
        allRestored = false;
        Logf("[HOOK] Batch WriteExecMem failed removing %s @ 0x%llX",
             h.name ? h.name : "<unnamed>", static_cast<unsigned long long>(h.site));
    }

    const ULONGLONG elapsedMs = GetTickCount64() - g_remove_batch_start_ms;
    Logf("[HOOK] Batch removed %zu/%zu hooks in %llu ms (bypassed=%zu)",
         restoredCount, g_pending_removes.size(),
         static_cast<unsigned long long>(elapsedMs), bypassedCount);

    g_pending_removes.clear();
    return allRestored;
}

} // namespace mhw_ally
