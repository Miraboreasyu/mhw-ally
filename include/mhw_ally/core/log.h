#pragma once

// ============================================================================
//  Thread-Safe Unbuffered File Logger for mhw_ally.dll
// ============================================================================

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

namespace mhw_ally {

void OpenLog(HMODULE selfMod);
void CloseLog();
void Logf(const char* fmt, ...);

} // namespace mhw_ally
