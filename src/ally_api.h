#pragma once

// ============================================================================
//  Pure-C11 ABI v1 Bridge & External Callback Lifecycle (Layer 5)
// ============================================================================

#include "../include/mhw_ally_api.h"

namespace mhw_ally {

// Drain & clear any registered external C11 input callback.
// Must be called outside OS Loader Lock during clean external teardown (before hook removal).
void ShutdownAllyApi();

// True if an external C11 input callback is currently registered via MhwAllyApiV1::SetInputCallback.
bool HasC11InputCallback();

} // namespace mhw_ally
