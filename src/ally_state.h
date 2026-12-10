#pragma once

#include "player_context.h"

namespace mhw_ally {

struct EngineConfig {
    std::atomic<bool> enable_online_dmg_auth{true};
    std::atomic<bool> trace_mp_misses{false};
};

struct EngineTelemetry {
    std::atomic<std::uint64_t> mp_trace_hits{0};
};

extern EngineConfig g_engine_cfg;
extern EngineTelemetry g_engine_telemetry;
extern bool g_saved_line10_mt_bit;
extern void*             g_allyPlMasterVft[kPlMasterVftCloneCount];
extern std::atomic<bool> g_allyPlMasterVftReady;

extern HMODULE           g_self_mod;
extern std::uintptr_t    g_base;
extern std::atomic<bool> g_hooks_ok;
extern std::atomic<bool> g_retiring_for_unload;
extern std::atomic<std::uint64_t> g_game_tick_seq;
extern std::atomic<DWORD> g_game_main_tid;
extern std::atomic<bool> g_shutting_down;

} // namespace mhw_ally
