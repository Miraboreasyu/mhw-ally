#pragma once

// ============================================================================
//  Global Engine Hook Registry & Installer (97 Sites)
// ============================================================================

namespace mhw_ally {

void  WaitForGameCodeReady();
bool  InstallAllHooks();
void  UninstallAllHooks();
void InvokeOrigPlMasterReadPad(void* ctrl);
void* GetHostMainPlayer(void* sPl);
bool  IsHostMainPlayer(void* sPl, const void* pl);
bool  IsUMhCameraDti(void* cam);
void  InvokeOrigUPlayerOnMessage(void* pl, void* msg);
void  ResetMpMissTracer();

} // namespace mhw_ally
