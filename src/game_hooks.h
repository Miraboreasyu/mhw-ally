#pragma once

// ============================================================================
//  Global Engine Hook Registry & Installer (88 Sites)
// ============================================================================

namespace mhw_ally {

void  WaitForGameCodeReady();
bool  InstallAllHooks();
void  UninstallAllHooks();
void  ReleaseShadowControlSave();
void* GetHostMainPlayer(void* sPl);
bool  IsHostMainPlayer(void* sPl, const void* pl);
bool  IsUMhCameraDti(void* cam);
void  InvokeOrigUPlayerOnMessage(void* pl, void* msg);
void  ResetMpMissTracer();

} // namespace mhw_ally
