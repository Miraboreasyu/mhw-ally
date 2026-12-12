#include "mhw_ally/core/ally_state.h"
#include "mhw_ally/engine/offsets.h"

namespace mhw_ally {

EngineConfig g_engine_cfg;
bool g_saved_line10_mt_bit = false;
void*             g_allyPlMasterVft[kPlMasterVftCloneCount] = {};
std::atomic<bool> g_allyPlMasterVftReady{false};

HMODULE           g_self_mod = nullptr;
std::uintptr_t    g_base = 0;
std::atomic<bool> g_hooks_ok{false};
std::atomic<bool> g_retiring_for_unload{false};
std::atomic<std::uint64_t> g_game_tick_seq{0};
std::atomic<DWORD> g_game_main_tid{0};
std::atomic<bool> g_shutting_down{false};

} // namespace mhw_ally
