#pragma once

// ============================================================================
//  mhw_overlay.dll Unified Panel UI Registration (SRWLOCK-Serialized)
// ============================================================================

namespace mhw_ally {

// Thread-safe registration / unregistration. Call outside OS Loader Lock.
bool TryRegisterOverlayTab();
void UnregisterOverlayTab();

} // namespace mhw_ally
