#pragma once

// ============================================================================
//  Global Engine Hook Registry & Installer
// ============================================================================

namespace mhw_ally {

struct LocalPlayerContext;

void  WaitForGameCodeReady();
bool  InstallAllHooks();
void  UninstallAllHooks();
void* GetHostMainPlayer(void* sPl);
bool  IsHostMainPlayer(void* sPl, const void* pl);
bool  ShouldForceHostFocus();
void  SyncAudioFocusPlayer(void* excludingPl = nullptr);
void  SnapViewportToHostCamera();
void  EnsureAllyCameraColIsolated(LocalPlayerContext& ctx, void* cam);
void  ReleaseAllyCameraCol(LocalPlayerContext& ctx, void* cam);
void  ReleaseGlobalCameraRefs(void* dyingCam);
bool  IsUMhCameraDti(void* cam);

} // namespace mhw_ally
