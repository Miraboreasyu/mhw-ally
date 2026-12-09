#pragma once

// ============================================================================
//  Global Engine Hook Registry & Installer
// ============================================================================

namespace mhw_ally {

struct LocalPlayerContext;

void  WaitForGameCodeReady();
bool  InstallAllHooks();
void  UninstallAllHooks();
void InvokeOrigPlMasterReadPad(void* ctrl);
void* GetHostMainPlayer(void* sPl);
bool  IsHostMainPlayer(void* sPl, const void* pl);
void  SyncAudioFocusPlayer(void* excludingPl = nullptr);
void  SyncViewFocusFilterUnits(void* excludingPl = nullptr);
void  ResetActiveFilterCtrlCache() noexcept;
void  EnsureAllyCameraColIsolated(LocalPlayerContext& ctx, void* cam);
void  ReleaseAllyCameraCol(LocalPlayerContext& ctx, void* cam);
void  ReleaseGlobalCameraRefs(void* dyingCam);
bool  IsUMhCameraDti(void* cam);
void  InvokeOrigUPlayerOnMessage(void* pl, void* msg);
void  ResetMpMissTracer();

} // namespace mhw_ally
