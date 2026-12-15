#pragma once

// ============================================================================
//  MHW:I 15.23 Hook RVAs — Camera, Render, Fade, Audio & Time
// ============================================================================

#include <cstdint>

namespace mhw_ally {

constexpr std::uintptr_t kRvaHookPlayerRenderFade = 0x11A2CE6U;
constexpr std::uintptr_t kRvaHookCameraEventParticipant = 0x11A9B75U;
constexpr std::uintptr_t kRvaHookRespawnAudioEvent = 0x1B97737U;
constexpr std::uintptr_t kRvaHookRespawnAudioTransition = 0x1B9776BU;
constexpr std::uintptr_t kRvaHookPreMoveRenderOrigin = 0x11A42DDU;
constexpr std::uintptr_t kRvaHookPreMoveRenderPosition = 0x11A4336U;
constexpr std::uintptr_t kRvaHookPlayerInitLightOutput = 0x203878EU;
constexpr std::uintptr_t kRvaHookPlayerLightOutput = 0x203A87CU;
constexpr std::uintptr_t kRvaHookPlayerLightScaleOutput = 0x203A95FU;
constexpr std::uintptr_t kRvaHookCameraEventRenderOutput = 0x585B51U;
constexpr std::uintptr_t kRvaHookCameraEventDirtyStart = 0x585C5BU;
constexpr std::uintptr_t kRvaHookCameraEventDirtyEnd = 0x585B34U;
constexpr std::uintptr_t kRvaHookCameraEventTransition = 0x585B45U;
constexpr std::uintptr_t kRvaHookCameraLensFallback = 0x129F848U;
constexpr std::uintptr_t kRvaHookCameraLensActive = 0x129F879U;
constexpr std::uintptr_t kRvaHookFadeArrival = 0x17A641FU;
constexpr std::uintptr_t kRvaHookFadeTravelStart = 0x17A693FU;
constexpr std::uintptr_t kRvaHookFadeTravelRestart = 0x17A69D8U;
constexpr std::uintptr_t kRvaHookFadeFarcasterStart = 0x17A8925U;
constexpr std::uintptr_t kRvaHookFadeFarcasterState = 0x17A8940U;
constexpr std::uintptr_t kRvaHookFadeEventStart = 0x585CB5U;
constexpr std::uintptr_t kRvaHookFadePreMove = 0x11A2CB2U;
constexpr std::uintptr_t kRvaHookCameraShakeAdd = 0x289D40U;
constexpr std::uintptr_t kRvaHookCameraShakeSelect = 0x1AC4582U;
constexpr std::uintptr_t kRvaHookCameraEventCompanion = 0x11A9B4BU;
constexpr std::uintptr_t kRvaHookCameraEventOtherCompanions = 0x11A9B57U;
constexpr std::uintptr_t kRvaHookTimeEffectUpdate = 0x1B82E80U;
constexpr std::uintptr_t kRvaHookTimeEffectReset = 0x1193ACCU;
constexpr std::uintptr_t kRvaHookTimeEffectsClearRequest = 0x12597CEU;
constexpr std::uintptr_t kRvaHookTimeEffectsStartRequest = 0x12598A1U;
constexpr std::uintptr_t kRvaHookTimeEffectsStartLatch = 0x12598ACU;
constexpr std::uintptr_t kRvaHookTimeEffectsEventRequest = 0x125A50FU;
constexpr std::uintptr_t kRvaHookTimeEffectsEventLatch = 0x125A51AU;
constexpr std::uintptr_t kRvaHookInterpolationCameraMove = 0x1F7E1F0U;
constexpr std::uintptr_t kRvaHookPlayerCameraRequest = 0x1AC3A90U;
constexpr std::uintptr_t kRvaHookInterpolationCameraMatrix = 0x1F7E061U;
constexpr std::uintptr_t kRvaHookPlayerCameraLens = 0x129F800U;
constexpr std::uintptr_t kRvaHookTravelTimeEffectReset = 0x17AB30BU;
constexpr std::uintptr_t kRvaHookTravelRenderFade = 0x17639A2U;
constexpr std::uintptr_t kRvaHookPlayerCameraFadeRequest = 0x1AC3A10U;
constexpr std::uintptr_t kRvaHookPlayerCameraRestoreRequest = 0x1AC51E0U;
constexpr std::uintptr_t kRvaHookPlayerInitTimeEffects = 0x11A148AU;
constexpr std::uintptr_t kRvaHookPlayerInitSoundOutput = 0x2037E3CU;
constexpr std::uintptr_t kRvaHookActiveCameraForOwner = 0x1AC3CC0U;
constexpr std::uintptr_t kRvaHookActorBgm = 0x1742952U;
constexpr std::uintptr_t kRvaHookFadeTravelWait = 0x17A6A8BU;
constexpr std::uintptr_t kRvaHookFadeEventPhaseFirst = 0x2038AB0U;
constexpr std::uintptr_t kRvaHookFadeEventPhaseSecond = 0x2038ADEU;
constexpr std::uintptr_t kRvaHookFadeEventPhaseThird = 0x2038B1DU;
constexpr std::uintptr_t kRvaHookFadeEventPhaseFourth = 0x2038B3FU;
constexpr std::uintptr_t kRvaHookFadeEventEnable = 0x1FB1337U;
constexpr std::uintptr_t kRvaHookFadeEventDisable = 0x1FB1256U;
constexpr std::uintptr_t kRvaHookEventActiveCameraOutput = 0x1FB1C77U;
constexpr std::uintptr_t kRvaHookEventRenderPosition    = 0x1196CAEU;
constexpr std::uintptr_t kRvaHookEventRenderReload      = 0x1196CFFU;

// Hook sites (153 total, 131 Trampoline and 22 DirectReplace)
// MoveLine 0x16 cUnit::draw (vft+0x60)
constexpr std::uintptr_t kRvaHookUNewDofFilterDraw        = 0x24233B0U; // void(void* fUnit, void* drawCtx) (draws vignette CBVignetting + DOF)
constexpr std::uintptr_t kRvaHookUDepthColorFilterDraw    = 0x1C27A40U; // void(void* fUnit, void* drawCtx)

constexpr std::uintptr_t kRvaHookSCameraSetActiveCamRaw       = 0x0245CE0U; // void(void* sCam, int32_t vpIdx, void* cam)
constexpr std::uintptr_t kRvaHookSMhCameraBlendToCam          = 0x1AC3840U; // void(void* sMhCam, void* targetCam, const void* blendParam)
constexpr std::uintptr_t kRvaHookSMhCameraReturnToMain        = 0x1AC38D0U; // void(void* sMhCam, const void* blendParam)
constexpr std::uintptr_t kRvaHookSMhCameraReturnToMain2       = 0x1AC4CE0U; // void(void* sMhCam, const void* blendParam)
constexpr std::uintptr_t kRvaHookSMhCameraReturnToMainInstant = 0x1AC4DD0U; // void(void* sMhCam)
constexpr std::uintptr_t kRvaHookSWwiseBgmManagerMove         = 0x1B96DA0U; // void(void* sWwiseBgmMgr) (vtable-only)
constexpr std::uintptr_t kRvaHookSWwiseSpacialDataMove        = 0x1B9DF60U; // void(void* sWwiseSpacial)
constexpr std::uintptr_t kRvaHookCCamShakeMgrUpdate       = 0x028A300U; // void(void* shakeMgr)
constexpr std::uintptr_t kRvaHookSCameraWorldToScreen     = 0x13A5AD0U; // void*(void* outXY, const float* worldPos, int32_t viewportIdx)
constexpr std::uintptr_t kRvaHookSMhWwiseUpdateListener   = 0x1B20A10U; // void(void* sMhWwiseMgr)
constexpr std::uintptr_t kRvaHookPlMasterAimFadeCall     = 0x11A6AB2U;
constexpr std::uintptr_t kRvaHookCameraEventEndMonsterCall = 0x0585BA9U;
constexpr std::uintptr_t kRvaHookSTimeKillEffects        = 0x1B83340U; // void(sTime*) (suppress during ally PlMaster dtor)
// Screen fade methods on the cFade objects at sFade+0x38/+0x1E8.
constexpr std::uintptr_t kRvaHookSScreenBlurSetA         = 0x0FCC4C0U; // void(cFade*, float p2, u32 p3)
constexpr std::uintptr_t kRvaHookSScreenBlurSetB         = 0x0FCC500U; // void(cFade*, float p2, u32 p3)
constexpr std::uintptr_t kRvaHookCFadeStart             = 0x0FCC550U;
constexpr std::uintptr_t kRvaHookCActDieUpdate           = 0x1750D60U;
constexpr std::uintptr_t kRvaHookCActDieCompareFade      = 0x1750E37U;
constexpr std::uintptr_t kRvaHookSFadeStopChannelCall    = 0x1A8A919U;
constexpr std::uintptr_t kRvaHookSFadeAdvanceChannelCall = 0x1A8A933U;
constexpr std::uintptr_t kRvaHookUImagePlaneFilterDraw   = 0x244C3E0U;
constexpr std::uintptr_t kRvaHookCUnitFilterDrawDispatch = 0x2228E15U;
constexpr std::uintptr_t kRvaHookCampFoodSit = 0x0EECF90U;
constexpr std::uintptr_t kRvaHookCampFoodEat = 0x0EED340U;
constexpr std::uintptr_t kRvaHookCampFoodSitActor = 0x0EED02DU;
constexpr std::uintptr_t kRvaHookCampFoodEatActor = 0x0EED382U;
constexpr std::uintptr_t kRvaHookCampFoodControllerActor = 0x0EED3A2U;
constexpr std::uintptr_t kRvaHookCampFoodHint = 0x0EED078U;
constexpr std::uintptr_t kRvaHookWeaponListenerActor = 0x1F5A76BU;
constexpr std::uintptr_t kRvaHookPlayerSoundEquip = 0x2041700U;
constexpr std::uintptr_t kRvaHookSoundEquipActor = 0x20417B1U;
constexpr std::uintptr_t kRvaHookActorSoundPublish = 0x20417BAU;
constexpr std::uintptr_t kRvaHookQuestSoundOverride = 0x204180AU;
constexpr std::uintptr_t kRvaHookInstancingActionActor = 0x173966AU;
constexpr std::uintptr_t kRvaHookActInstancingPublish = 0x173967AU;
constexpr std::uintptr_t kRvaHookActionStartListener = 0x12190DBU;
constexpr std::uintptr_t kRvaHookActionEndListener = 0x121EE4CU;
constexpr std::uintptr_t kRvaHookAreaBeginListener = 0x173CF14U;
constexpr std::uintptr_t kRvaHookAreaEndListener = 0x173CFDAU;
constexpr std::uintptr_t kRvaHookActionResetListener = 0x18908EBU;
constexpr std::uintptr_t kRvaHookWeaponStatusListener = 0x1F778F0U;
constexpr std::uintptr_t kRvaHookTimelineCampSelectActor = 0x125A239U;
constexpr std::uintptr_t kRvaHookCampSelectionOperand = 0x125A246U;
constexpr std::uintptr_t kRvaHookSoundWriter = 0x1B1B940U;
constexpr std::uintptr_t kRvaHookWorldCampOperation = 0x125A1E0U;
constexpr std::uintptr_t kRvaHookPlayerPartsScene = 0x203C780U;
constexpr std::uintptr_t kRvaHookSecondaryPartsScene = 0x204D4A0U;
constexpr std::uintptr_t kRvaHookMusicStopView = 0x177493BU;
constexpr std::uintptr_t kRvaHookMusicFourthView = 0x1774959U;
constexpr std::uintptr_t kRvaHookMusicThirdView = 0x17749A2U;
constexpr std::uintptr_t kRvaHookMusicSecondView = 0x17749E8U;
constexpr std::uintptr_t kRvaHookMusicFirstView = 0x1774A1FU;
constexpr std::uintptr_t kRvaHookClawSceneView = 0x0AD9BF3U;
constexpr std::uintptr_t kRvaHookDeathUpdateInput = 0x1750DDCU;
constexpr std::uintptr_t kRvaHookDeathUpdateFade = 0x1750E03U;
constexpr std::uintptr_t kRvaHookDeathEndInput = 0x175151CU;
constexpr std::uintptr_t kRvaHookDeathEndFade = 0x17515A4U;
constexpr std::uintptr_t kRvaHookPlayerUnitSceneView = 0x203C7A1U;
constexpr std::uintptr_t kRvaHookPlayerSecondarySceneView = 0x204D4EBU;
constexpr std::uintptr_t kRvaHookWeaponSceneView = 0x210E91EU;
constexpr std::uintptr_t kRvaHookWeaponChildSceneView = 0x211FEE6U;
constexpr std::uintptr_t kRvaHookKinsectSceneView = 0x213CAF2U;
constexpr std::uintptr_t kRvaHookCameraEffectViewActor = 0x1216594U;
constexpr std::uintptr_t kRvaHookLightingEffectController = 0x0B42346U;
constexpr std::uintptr_t kRvaHookLightingResetController = 0x0B4272DU;
constexpr std::uintptr_t kRvaHookMusicActionLightingController = 0x1774B0BU;
constexpr std::uintptr_t kRvaHookRespawnLightingController = 0x2035611U;
constexpr std::uintptr_t kRvaHookPlayerInitLightingController = 0x20380DEU;
constexpr std::uintptr_t kRvaHookQuestExitCameraActor = 0x2042E26U;
constexpr std::uintptr_t kRvaHookQuestExitCameraController = 0x2042E32U;
constexpr std::uintptr_t kRvaHookResetCameraActor = 0x1AC39C0U;
constexpr std::uintptr_t kRvaHookPlayerInitWorldLighting = 0x20380B9U;
constexpr std::uintptr_t kRvaHookStageCameraWorldActor = 0x128ED8CU;
constexpr std::uintptr_t kRvaHookStageCameraWorldParticipant = 0x11A6D1CU;
constexpr std::uintptr_t kRvaHookActorCameraGeometry = 0x176A112U;
constexpr std::uintptr_t kRvaHookRendererViewController1B19A30 = 0x1B19A48U;
constexpr std::uintptr_t kRvaHookRendererViewController1B19B40 = 0x1B19B58U;
constexpr std::uintptr_t kRvaHookRendererViewController1B19C60 = 0x1B19C78U;
constexpr std::uintptr_t kRvaHookRendererViewController1B19D00 = 0x1B19D25U;
constexpr std::uintptr_t kRvaHookRendererViewController1B19DA0 = 0x1B19DC5U;
constexpr std::uintptr_t kRvaHookWeaponSceneMove = 0x210E8C0U;
constexpr std::uintptr_t kRvaHookLightBowgunMove = 0x21487F0U;
constexpr std::uintptr_t kRvaHookDeathEndAction = 0x17514D0U;
constexpr std::uintptr_t kRvaHookStageMusicAction = 0x1774900U;
constexpr std::uintptr_t kRvaHookDeathEndFadeCompletion = 0x175154FU;
constexpr std::uintptr_t kRvaHookActorCleanupSceneFlag = 0x1754475U;
constexpr std::uintptr_t kRvaHookSceneSetWeaponMode = 0x1B1A8F0U;
constexpr std::uintptr_t kRvaHookSceneUpdateWeaponMode = 0x1B1A6D0U;
constexpr std::uintptr_t kRvaHookSceneCopyWeapon = 0x1B1AAE0U;
constexpr std::uintptr_t kRvaHookSceneCopyPlayer = 0x1B1AA70U;
constexpr std::uintptr_t kRvaHookSceneCopyPlayerFields = 0x1B1A620U;
constexpr std::uintptr_t kRvaHookCCamShakeMgrStop         = 0x028A240U; // void(void* shakeMgr, int32_t idx) (14B clean)
constexpr std::uintptr_t kRvaHookPlCamCtrlSub99B50        = 0x1299B50U; // void(void* camCtrl) (17B clean)
constexpr std::uintptr_t kRvaHookPlCamCtrlMove             = 0x12A0530U;
constexpr std::uintptr_t kRvaHookPlCamCtrlUpdateAutoTarget = 0x12A30D0U; // void(void* camCtrl) (18B clean)
constexpr std::uintptr_t kRvaHookPlCamCtrlReadMouseDelta  = 0x12AB750U; // float*(void* camCtrl, float* outVec2) (15B clean)
constexpr std::uintptr_t kRvaHookPlCamCtrlUpdateRenderDof = 0x12ABAC0U; // void(void* camCtrl) (16B clean)
constexpr std::uintptr_t kRvaHookDofFarOutput = 0x12ACAAEU;
constexpr std::uintptr_t kRvaHookDofNearOutput = 0x12ACABDU;
constexpr std::uintptr_t kRvaHookDofFarScaleOutput = 0x12ACAD1U;
constexpr std::uintptr_t kRvaHookDofNearScaleOutput = 0x12ACAE5U;
constexpr std::uintptr_t kRvaHookDofResetFarOutput = 0x1FB1DDCU;
constexpr std::uintptr_t kRvaHookDofResetNearOutput = 0x1FB1DEDU;
constexpr std::uintptr_t kRvaHookDofResetFarScaleOutput = 0x1FB1DFEU;
constexpr std::uintptr_t kRvaHookDofResetNearScaleOutput = 0x1FB1E0FU;
constexpr std::uintptr_t kRvaHookSMhCamClearAllShakes     = 0x1AC4EF0U; // void(void* sMhCam) (15B clean)
constexpr std::uintptr_t kRvaHookSMhCamAddShake           = 0x1AC5010U; // uint32_t(void* sMhCam, const void* param, const float* pos) (15B clean)
constexpr std::uintptr_t kRvaHookUMhCameraMove            = 0x1FA11A0U; // void(void* uMhCam) (15B clean; vtable MoveLine 0x10)

// Foundation Batch 1 virtual pad reads and native PlMaster side-effect isolation
constexpr std::uintptr_t kRvaHookSMhCameraMove = 0x1AC42F0U;
constexpr std::uintptr_t kRvaHookSCameraDraw = 0x228E770U;
constexpr std::uintptr_t kRvaHookSMhRenderResolveDisplay = 0x22979F0U;
constexpr std::uintptr_t kRvaHookRenderDevicePresent = 0x23AA290U;
constexpr std::uintptr_t kRvaHookSMhTelemetryRecord       = 0x2738590U;
constexpr std::uintptr_t kRvaHookPlMasterPhase2CamAndFilter = 0x11A9AB0U; // void(PlMaster*)

} // namespace mhw_ally
