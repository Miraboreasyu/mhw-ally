#pragma once

#include "mhw_ally/engine/functions.h"

namespace mhw_ally {

struct LocalPlayerContext;

class PlayerPresentationScope {
public:
    explicit PlayerPresentationScope(LocalPlayerContext* owner, bool worldCamera = false);
    ~PlayerPresentationScope();
    PlayerPresentationScope(const PlayerPresentationScope&) = delete;
    PlayerPresentationScope& operator=(const PlayerPresentationScope&) = delete;

private:
    LocalPlayerContext* previous_;
    bool previous_world_camera_;
    bool locked_;
};

bool ShouldProjectPlayerPresentation(const LocalPlayerContext* owner);
void CommitPlayerRenderState(const LocalPlayerContext& view);
void* QueryViewController(void* nativePlayer);
void SetActorSceneMode(void* scene, std::int32_t mode);
void UpdateActorSceneModes(void* scene, FnVoidPtr_t original);
using FnSceneCopy = void(__fastcall*)(void*, void*, std::uint8_t);
void CopyActorScene(void* scene, void* object, std::uint8_t nativeView, FnSceneCopy original);
void CopyActorSceneFields(void* scene, void* object, FnUnitOnMessage_t original);
void RunActorScene(void* object, void* player, FnVoidPtr_t original);
void PreparePlayerRenderFade(void* render, float amount);
void RetirePlayerPresentation(LocalPlayerContext& owner);
void RestoreHostPresentation();
bool RecordPlayerActiveCamera(void* system, std::int32_t viewport, void* camera);
void* GetPlayerActiveCamera(const LocalPlayerContext& owner);
void* QueryPlayerActiveCamera(void* cameraSystem, FnSPlayerGetMainPlayer_t original);
bool IsOtherPlayerCamera(const void* camera, const LocalPlayerContext& owner);
void BlendPlayerCamera(void* system, void* camera, const void* parameters, FnSMhCameraBlendToCam_t original,
                       bool worldCamera);
void ReturnPlayerCamera(void* system, const void* parameters, FnSMhCameraReturnToMain_t original,
                        bool worldCamera);
void ReturnPlayerCameraInstant(void* system, FnVoidPtr_t original, bool worldCamera);
void MovePlayerInterpolation(void* camera, FnVoidPtr_t original);
using FnPlayerCameraRequest_t = void(__fastcall*)(void*, std::uint32_t, float, float);
void RequestPlayerCamera(void* system, std::uint32_t mode, float blend, float duration, FnPlayerCameraRequest_t original);
using FnCameraFadeRequest_t = void(__fastcall*)(void*, float);
void RequestPlayerCameraFade(void* system, float duration, bool restore, FnCameraFadeRequest_t original);
void CommitPlayerCameraRequests(void* system, const LocalPlayerContext& view, FnPlayerCameraRequest_t original,
                                FnCameraFadeRequest_t fade, FnCameraFadeRequest_t restore);
bool IsPersonalCameraEvent();
using FnAddCameraShake_t = std::uint32_t(__fastcall*)(void*, const void*, const float*);
void ClearPlayerCameraShakes(void* system, FnVoidPtr_t original);
std::uint32_t AddPlayerCameraShake(void* manager, const void* param, const float* position,
                                  FnAddCameraShake_t original);
void StopPlayerCameraShake(void* manager, std::int32_t index, FnCCamShakeMgrStop_t original);
void UpdatePlayerCameraShakes(void* manager, FnVoidPtr_t original);
void* GetPresentedCameraShake(void* manager);
void MoveCameraWithPlayerShakes(void* system, FnVoidPtr_t original);
void* FindOwnedCompanion(void* system, LocalPlayerContext& owner);
std::uint8_t ReadActorCompanionFlag(void* system);
void* ResolvePopupCompanion(void* system, std::int32_t nativeMember);
void SetCameraEventCompanionFlags(void* system, bool otherParticipants);

void UpdatePlayerDof(void* cameraController, LocalPlayerContext* owner, FnVoidPtr_t original);
void CommitPlayerDof(const LocalPlayerContext& view);
void RunNativeControllerEventMove(void* ctrl, LocalPlayerContext* owner, FnVoidPtr_t original);
void CommitPlayerEventPosition(const LocalPlayerContext& view);
void RecordLedRequest(void* device, std::uint32_t id, std::uint32_t argument, bool hasArgument);
void SubmitLedRequests(void* device, FnVoidPtr_t original);
void PublishPresentationView(LocalPlayerContext& view);
void RecordSoundEquip(LocalPlayerContext& actor, const void* player);
extern "C" void StoreSoundOperand();
LocalPlayerContext& PresentationView();
bool IsHiddenPlayerFilter(const void* unit, const LocalPlayerContext& view);
void RetirePlayerFilterUnits(void* ctrl);

extern "C" void LoadPlayerDofOutput();
extern "C" void LoadPlayerDofResetStart();
extern "C" void LoadPlayerDofResetOutput();
extern "C" void LoadPlayerEventRenderOutput();
extern "C" void DispatchFilterDraw();
extern "C" void LoadActorProjectionRax();
extern "C" void LoadActorProjectionRcx();
extern "C" void LoadActorProjectionRdx();
extern "C" void DispatchPlayerSourceLatch();

} // namespace mhw_ally
