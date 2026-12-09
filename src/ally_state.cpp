#include "ally_state.h"

namespace mhw_ally {

EngineConfig g_engine_cfg;
EngineTelemetry g_engine_telemetry;
bool g_saved_line10_mt_bit = false;
void*             g_allyPlMasterVft[kPlMasterVftCloneCount] = {};
std::atomic<bool> g_allyPlMasterVftReady{false};

HMODULE           g_self_mod = nullptr;
std::uintptr_t    g_base = 0;
std::atomic<bool> g_hooks_ok{false};
std::atomic<bool> g_shutting_down{false};

} // namespace mhw_ally
