// ============================================================================
//  mhw_ally.dll — MHW:I 15.23 (Steam Build 421810 / 15539686)
//  Offline AI Support Hunter / Independent 2nd uPlayer (v0.8.0)
// ============================================================================

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "ally_api.h"
#include "ally_hud.h"
#include "ally_lifecycle.h"
#include "ally_state.h"
#include "game_hooks.h"
#include "log.h"
#include "overlay_ui.h"

#include <atomic>

namespace mhw_ally {
namespace {

std::atomic<HANDLE> g_init_thread{nullptr};
std::atomic<DWORD>  g_init_thread_id{0};
std::atomic<bool>   g_init_thread_done{false};
std::atomic<bool>   g_shutdown_started{false};

struct InitDoneGuard {
    ~InitDoneGuard() noexcept {
        g_init_thread_done.store(true, std::memory_order_release);
    }
};

DWORD WINAPI InitThreadProc(LPVOID) {
    g_init_thread_id.store(GetCurrentThreadId(), std::memory_order_release);
    InitDoneGuard doneGuard;

    if (g_shutting_down.load(std::memory_order_acquire)) {
        return 0;
    }

    OpenLog(g_self_mod);
    g_base = reinterpret_cast<std::uintptr_t>(GetModuleHandleW(nullptr));
    Logf("[INIT] mhw_ally.dll v0.8.0 starting (base=0x%llX).", static_cast<unsigned long long>(g_base));

    WaitForGameCodeReady();

    if (!g_shutting_down.load(std::memory_order_acquire)) {
        if (InstallAllHooks()) {
            Logf("[INIT] All hooks installed cleanly.");
        } else {
            Logf("[INIT] Hook installation failed (wrong game version?).");
        }
    }

    for (int i = 0; i < 300 && !g_shutting_down.load(std::memory_order_acquire); ++i) {
        if (TryRegisterOverlayTab()) {
            break;
        }
        Sleep(200);
    }
    return 0;
}

void ShutdownCleanExternal() {
    g_shutting_down.store(true, std::memory_order_release);
    if (g_shutdown_started.exchange(true, std::memory_order_acq_rel)) {
        return;
    }

    HANDLE hThread = g_init_thread.exchange(nullptr, std::memory_order_acq_rel);
    if (hThread) {
        const DWORD initTid = g_init_thread_id.load(std::memory_order_acquire);
        if (initTid != GetCurrentThreadId()) {
            WaitForSingleObject(hThread, 5000U);
        }
        CloseHandle(hThread);
    }

    ShutdownAllyApi();
    UnregisterOverlayTab();
    RestoreAllAllyVtablesForUnload();
    RebindAllTrackedHudToHost();
    UninstallAllHooks();
    RestoreMoveLine10Threading();

    if (g_init_thread_done.load(std::memory_order_acquire)) {
        Logf("[EXIT] mhw_ally.dll shut down cleanly.");
        CloseLog();
    }
}

void ShutdownLoaderLockSafe() {
    // Runs inside DllMain(DLL_PROCESS_DETACH, lpReserved == nullptr) under OS Loader Lock.
    // Avoids WaitForSingleObject(g_init_thread), Sleep, cross-DLL UnregisterOverlayTab,
    // VirtualFree/UninstallAllHooks, and CloseLog/fclose to prevent loader-lock deadlocks/races.
    g_shutting_down.store(true, std::memory_order_release);
    ClearTrackedHudUnits();
    if (!g_shutdown_started.exchange(true, std::memory_order_acq_rel)) {
        RestoreAllAllyVtablesForUnload();
        RestoreMoveLine10Threading();
    }
    if (HANDLE hThread = g_init_thread.exchange(nullptr, std::memory_order_acq_rel)) {
        CloseHandle(hThread);
    }
}

} // namespace
} // namespace mhw_ally

// Explicit pre-unload teardown entry point (call outside OS Loader Lock before FreeLibrary).
extern "C" __declspec(dllexport) void MhwAlly_Shutdown() {
    mhw_ally::ShutdownCleanExternal();
}

BOOL WINAPI DllMain(HINSTANCE hinstDLL, DWORD fdwReason, LPVOID lpReserved) {
    if (fdwReason == DLL_PROCESS_ATTACH) {
        mhw_ally::g_self_mod = hinstDLL;
        DisableThreadLibraryCalls(hinstDLL);
        DWORD tid = 0;
        HANDLE hThread = CreateThread(nullptr, 0, &mhw_ally::InitThreadProc, nullptr, 0, &tid);
        if (hThread) {
            mhw_ally::g_init_thread_id.store(tid, std::memory_order_release);
            mhw_ally::g_init_thread.store(hThread, std::memory_order_release);
        } else {
            mhw_ally::g_init_thread_done.store(true, std::memory_order_release);
        }
    } else if (fdwReason == DLL_PROCESS_DETACH) {
        mhw_ally::g_shutting_down.store(true, std::memory_order_release);
        if (lpReserved == nullptr) {
            mhw_ally::ShutdownLoaderLockSafe();
        }
        // When lpReserved != nullptr (process termination), do minimal/no teardown under Loader Lock.
    }
    return TRUE;
}
