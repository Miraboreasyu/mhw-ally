#include "game_hooks.h"

#include "ally_fade.h"
#include "ally_hud.h"
#include "ally_input.h"
#include "ally_interact.h"
#include "ally_fishing.h"
#include "ally_lifecycle.h"
#include "ally_loadout.h"
#include "ally_pouch.h"
#include "ally_presentation.h"
#include "ally_time.h"
#include "ally_sim.h"
#include "ally_state.h"
#include "ally_object_scope.h"
#include "engine_1523.h"
#include "hook_engine.h"
#include "log.h"
#include "world_delivery.h"

#include <intrin.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <optional>

namespace mhw_ally {
namespace {

constexpr std::uint8_t kPrologueGuiTransitionCopy[15] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x48, 0x89, 0x7C, 0x24, 0x18};
constexpr std::uint8_t kPrologueTransitionAction[14] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x70, 0x48, 0x8B, 0xD9, 0x48, 0x89, 0x7C, 0x24, 0x68};
constexpr std::uint8_t kPrologueGuiTransitionQueueDefault[5] = {0xE8, 0x23, 0x81, 0xFF, 0xFF};
constexpr std::uint8_t kPrologueGuiTransitionQueueAlternate[5] = {0xE8, 0xCC, 0x82, 0xFF, 0xFF};
constexpr std::uint8_t kPrologueGuiTransitionOpen[5] = {0xE8, 0x22, 0xDF, 0x4D, 0x00};
constexpr std::uint8_t kPrologueTicketCreateInfoExtras[5] = {0xE8, 0x66, 0xFB, 0xE5, 0xFF};
constexpr std::uint8_t kProloguePouchCampHudRefresh[5] = {0xE8, 0xC6, 0xA9, 0x24, 0x00};
constexpr std::uint8_t kProloguePopPickQuestCredit[5] = {0xE8, 0xF4, 0xB1, 0x2D, 0x00};
constexpr std::uint8_t kProloguePopPickPouchFullSwap[5] = {0xE8, 0x6D, 0xBD, 0xFF, 0xFF};
constexpr std::uint8_t kPrologueBountyAdvance[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x6C, 0x24, 0x20, 0x48, 0x89, 0x4C, 0x24, 0x08};
constexpr std::uint8_t kPrologueCarveGuidingLandsLure[5] = {0xE8, 0xA6, 0xB7, 0x84, 0x00};
constexpr std::uint8_t kPrologueNpcServiceUnlockSave[5] = {0xE8, 0x35, 0x2F, 0xBA, 0xFF};
constexpr std::uint8_t kPrologueWeaponInitOwner[5] = {0xE8, 0x2F, 0xCA, 0xA2, 0xFF};
constexpr std::uint8_t kPrologueGimmickCollisionReceiver[5] = {0xE8, 0xAE, 0x56, 0xE4, 0xFF};
constexpr std::uint8_t kPrologueMonsterHitCounterAuthority[5] = {0xE8, 0x1A, 0xCD, 0x67, 0x01};
constexpr std::uint8_t kPrologueMonsterHitTransport[5] = {0xE8, 0x81, 0x5F, 0x7F, 0x01};
constexpr std::uint8_t kPrologueFloatShellTimerController[5] = {0xE8, 0xE8, 0x16, 0x8A, 0xFF};
constexpr std::uint8_t kPrologueWeaponMotionOwner[5] = {0xE8, 0x7B, 0x3C, 0xA3, 0xFF};
constexpr std::uint8_t kPrologueWeaponMotionActor[5] = {0xE8, 0xD7, 0x2E, 0xA3, 0xFF};
constexpr std::uint8_t kProloguePlayerPartsScene[15] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18};
constexpr std::uint8_t kPrologueSecondaryPartsScene[16] = {0x40, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x81, 0xB0, 0x09, 0x00, 0x00, 0x48, 0x8B, 0xF9};
constexpr std::uint8_t kPrologueWp00Message[16] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xDA, 0x48, 0x8B, 0xF9};
constexpr std::uint8_t kPrologueWp01Message[16] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xDA, 0x48, 0x8B, 0xF9};
constexpr std::uint8_t kPrologueWp02Message[16] = {0x48, 0x89, 0x5C, 0x24, 0x18, 0x56, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0x02, 0x48, 0x8B, 0xD9};
constexpr std::uint8_t kPrologueWp03Message[14] = {0x40, 0x53, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x38, 0x48, 0x8B, 0x02, 0x48, 0x8B, 0xD9};
constexpr std::uint8_t kPrologueWp04Message[16] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x02, 0x48, 0x8B, 0xD9};
constexpr std::uint8_t kPrologueSharedWeaponMessage[16] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0x02, 0x48, 0x8B, 0xD9};
constexpr std::uint8_t kPrologueWp06Message[16] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x02, 0x48, 0x8B, 0xD9};
constexpr std::uint8_t kPrologueWp08Message[16] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xDA, 0x48, 0x8B, 0xF9};
constexpr std::uint8_t kPrologueWp09Message[16] = {0x48, 0x89, 0x5C, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xFA, 0x48, 0x8B, 0xD9};
constexpr std::uint8_t kPrologueWp10Message[16] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x81, 0xEC, 0x00, 0x01, 0x00, 0x00, 0x48, 0x8B, 0xFA};
constexpr std::uint8_t kPrologueBowgunMessage[16] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xDA, 0x48, 0x8B, 0xF9};
constexpr std::uint8_t kPrologueArrowMessage[14] = {0x40, 0x53, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x48, 0x48, 0x8B, 0x02, 0x48, 0x8B, 0xD9};
constexpr std::uint8_t kPrologueSlingerMessage[16] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xDA, 0x48, 0x8B, 0xF9};
constexpr std::uint8_t kPrologueGunlanceShellMessage[15] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18};
constexpr std::uint8_t kPrologueKinsectDustMessage[15] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18};
constexpr std::uint8_t kPrologueWideRangeItemPrompt[5] = {0xE8, 0x52, 0xEC, 0x89, 0x00};
constexpr std::uint8_t kPrologueWideRangeItemResult[5] = {0xE8, 0x05, 0x20, 0x8A, 0x00};
constexpr std::uint8_t kPrologueWideRangeItemStat[5] = {0xE8, 0x22, 0xA0, 0x99, 0x00};
constexpr std::uint8_t kPrologueTimelineCompanionFlag[5] = {0xE8, 0x22, 0xA1, 0x8D, 0x00};
constexpr std::uint8_t kPrologueScopeMouseWheelRead[5] = {0xE8, 0xF4, 0x12, 0x34, 0xFE};
constexpr std::uint8_t kPrologueScopeMouseWheelScale[5] = {0xE8, 0x72, 0x12, 0x34, 0xFE};
constexpr std::uint8_t kPrologueWideRangeItemActor[5] = {0xE8, 0x0E, 0xF6, 0x98, 0x00};
constexpr std::uint8_t kPrologueTimelineStageTransaction[5] = {0xE8, 0x8A, 0x8E, 0x8E, 0x00};
constexpr std::uint8_t kPrologueTimelineCompanionEvent[5] = {0xE8, 0x2C, 0x8A, 0x8E, 0x00};
constexpr std::uint8_t kPrologueTimelineCompanionFlags[5] = {0xE8, 0xEB, 0x89, 0x8E, 0x00};
constexpr std::uint8_t kPrologueSiegeAreaRelease[5] = {0xE8, 0x56, 0x47, 0x41, 0x00};
constexpr std::uint8_t kPrologueSiegeAreaEnter[5] = {0xE8, 0x8A, 0x46, 0x41, 0x00};
constexpr std::uint8_t kPrologueStageActorUpdate[5] = {0xE8, 0x27, 0xC6, 0x3F, 0x00};
constexpr std::uint8_t kPrologueLocalActionState[5] = {0xE8, 0xF8, 0xA3, 0x3F, 0x00};
constexpr std::uint8_t kPrologueSiegeAreaRead[5] = {0xE8, 0x10, 0x7A, 0x3F, 0x00};
constexpr std::uint8_t kPrologueActorCleanup[5] = {0xE8, 0xC3, 0xEA, 0x3E, 0x00};
constexpr std::uint8_t kPrologueCompanionDismiss[5] = {0xE8, 0x49, 0xCB, 0x3D, 0x00};
constexpr std::uint8_t kPrologueActorGeometry[5] = {0xE8, 0xD1, 0x8D, 0x3D, 0x00};
constexpr std::uint8_t kPrologueStageAreaRelease[5] = {0xE8, 0xD7, 0xEA, 0x3C, 0x00};
constexpr std::uint8_t kPrologueMusicStopView[5] = {0xE8, 0x60, 0xE4, 0x3C, 0x00};
constexpr std::uint8_t kPrologueMusicFourthView[5] = {0xE8, 0x42, 0xE4, 0x3C, 0x00};
constexpr std::uint8_t kPrologueMusicThirdView[5] = {0xE8, 0xF9, 0xE3, 0x3C, 0x00};
constexpr std::uint8_t kPrologueMusicSecondView[5] = {0xE8, 0xB3, 0xE3, 0x3C, 0x00};
constexpr std::uint8_t kPrologueMusicFirstView[5] = {0xE8, 0x7C, 0xE3, 0x3C, 0x00};
constexpr std::uint8_t kPrologueStageItemAction[5] = {0xE8, 0xF3, 0xE2, 0x3C, 0x00};
constexpr std::uint8_t kPrologueCompanionProgress[5] = {0xE8, 0x1D, 0xBD, 0x3C, 0x00};
constexpr std::uint8_t kPrologueTransitionQueueActor[5] = {0xE8, 0x1C, 0xC0, 0x3B, 0x00};
constexpr std::uint8_t kPrologueStageQuestFlag[5] = {0xE8, 0x50, 0x05, 0x3B, 0x00};
constexpr std::uint8_t kPrologueCompanionExit[5] = {0xE8, 0x9D, 0xA7, 0x3A, 0x00};
constexpr std::uint8_t kProloguePlayerCollisionInitActor[5] = {0xE8, 0x72, 0xAD, 0xB0, 0xFF};
constexpr std::uint8_t kProloguePlayerPartInitActor[5] = {0xE8, 0x4F, 0xAC, 0xB0, 0xFF};
constexpr std::uint8_t kProloguePlayerExpiryActor[5] = {0xE8, 0xEB, 0x8D, 0xB0, 0xFF};
constexpr std::uint8_t kProloguePlayerSuppressActor[5] = {0xE8, 0x27, 0x86, 0xB0, 0xFF};
constexpr std::uint8_t kProloguePlayerStageStateActor[5] = {0xE8, 0xDD, 0xCE, 0xAF, 0xFF};
constexpr std::uint8_t kPrologueHitEffectView[5] = {0xE8, 0xB7, 0x53, 0x88, 0x01};
constexpr std::uint8_t kPrologueClawSceneView[5] = {0xE8, 0xA8, 0x91, 0x06, 0x01};
constexpr std::uint8_t kPrologueControllerValueView[5] = {0xE8, 0xD3, 0x4E, 0x84, 0x00};
constexpr std::uint8_t kPrologueDeathUpdateInput[5] = {0xE8, 0xBF, 0x1F, 0x3F, 0x00};
constexpr std::uint8_t kPrologueDeathUpdateFade[5] = {0xE8, 0x98, 0x1F, 0x3F, 0x00};
constexpr std::uint8_t kPrologueDeathEndInput[5] = {0xE8, 0x7F, 0x18, 0x3F, 0x00};
constexpr std::uint8_t kPrologueDeathEndFade[5] = {0xE8, 0xF7, 0x17, 0x3F, 0x00};
constexpr std::uint8_t kPrologueHealthNotificationView[5] = {0xE8, 0xD8, 0x8F, 0xBC, 0xFF};
constexpr std::uint8_t kProloguePlayerUnitSceneView[5] = {0xE8, 0xFA, 0x65, 0xB0, 0xFF};
constexpr std::uint8_t kProloguePlayerSecondarySceneView[5] = {0xE8, 0xB0, 0x58, 0xAF, 0xFF};
constexpr std::uint8_t kPrologueShellHitView[5] = {0xE8, 0x0A, 0x23, 0xAC, 0xFF};
constexpr std::uint8_t kPrologueWeaponSceneView[5] = {0xE8, 0x7D, 0x44, 0xA3, 0xFF};
constexpr std::uint8_t kPrologueWeaponChildSceneView[5] = {0xE8, 0xB5, 0x2E, 0xA2, 0xFF};
constexpr std::uint8_t kPrologueKinsectSceneView[5] = {0xE8, 0xA9, 0x62, 0xA0, 0xFF};
constexpr std::uint8_t kPrologueEffectViewActor[5] = {0xE8, 0x2E, 0xEF, 0x87, 0x01};
constexpr std::uint8_t kPrologueCameraEffectViewActor[5] = {0xE8, 0x77, 0xBA, 0x92, 0x00};
constexpr std::uint8_t kPrologueEffectHitActor[5] = {0xE8, 0x59, 0x57, 0x88, 0x01};
constexpr std::uint8_t kPrologueLightingEffectController[5] = {0xE8, 0xC5, 0x32, 0xE6, 0x00};
constexpr std::uint8_t kPrologueLightingResetController[5] = {0xE8, 0xDE, 0x2E, 0xE6, 0x00};
constexpr std::uint8_t kPrologueMusicActionLightingController[5] = {0xE8, 0x00, 0x0B, 0x23, 0x00};
constexpr std::uint8_t kPrologueRespawnLightingController[5] = {0xE8, 0xFA, 0xFF, 0x96, 0xFF};
constexpr std::uint8_t kProloguePlayerInitLightingController[5] = {0xE8, 0x2D, 0xD5, 0x96, 0xFF};
constexpr std::uint8_t kPrologueFloatShellRecipient[5] = {0xE8, 0x7F, 0xEC, 0xA3, 0xFF};
constexpr std::uint8_t kPrologueFloatShellSourceController[5] = {0xE8, 0x66, 0x14, 0x8A, 0xFF};
constexpr std::uint8_t kPrologueArrowDeferredSource[5] = {0xE8, 0x01, 0xD0, 0xA5, 0xFF};
constexpr std::uint8_t kPrologueSlingerDeferredSource[5] = {0xE8, 0x61, 0x45, 0xA4, 0xFF};
constexpr std::uint8_t kPrologueQuestExitCameraActor[5] = {0xE8, 0x75, 0xFF, 0xAF, 0xFF};
constexpr std::uint8_t kPrologueQuestExitCameraController[5] = {0xE8, 0xD9, 0x27, 0x96, 0xFF};
constexpr std::uint8_t kPrologueMonsterSearchTarget[5] = {0xE8, 0xB0, 0x98, 0x69, 0x01};
constexpr std::uint8_t kPrologueResetCameraActor[5] = {0xE8, 0x4B, 0xE6, 0x07, 0x00};
constexpr std::uint8_t kProloguePlayerBuildController[5] = {0xE8, 0x1A, 0xB0, 0xB0, 0xFF};
constexpr std::uint8_t kProloguePlayerInitialReset[5] = {0xE8, 0x19, 0xAB, 0xB0, 0xFF};
constexpr std::uint8_t kProloguePlayerRespawnActor[5] = {0xE8, 0xC4, 0xD7, 0xB0, 0xFF};
constexpr std::uint8_t kPrologueControllerPostCommandActor[5] = {0xE8, 0xE0, 0x49, 0x9B, 0x00};
constexpr std::uint8_t kProloguePlayerInitWorldLighting[5] = {0xE8, 0xE2, 0xAC, 0xB0, 0xFF};
constexpr std::uint8_t kPrologueStageCameraWorldActor[5] = {0xE8, 0x0F, 0x40, 0x8B, 0x00};
constexpr std::uint8_t kPrologueStageCameraWorldParticipant[5] = {0xE8, 0x7F, 0xC0, 0x99, 0x00};
constexpr std::uint8_t kProloguePlayerPhaseTwoController[5] = {0xE8, 0x17, 0xD6, 0x95, 0xFF};
constexpr std::uint8_t kProloguePlayerCleanupController[5] = {0xE8, 0x1E, 0x08, 0x97, 0xFF};
constexpr std::uint8_t kPrologueWideRangeRecipientController[5] = {0xE8, 0xCA, 0xD2, 0x96, 0xFF};
constexpr std::uint8_t kProloguePlayerDeathController[5] = {0xE8, 0x0C, 0xDB, 0x96, 0xFF};
constexpr std::uint8_t kPrologueHudStatusController[5] = {0xE8, 0xE3, 0x67, 0xC0, 0xFF};
constexpr std::uint8_t kPrologueHudSelectionController[5] = {0xE8, 0x59, 0x0C, 0xB8, 0xFF};
constexpr std::uint8_t kPrologueSiegeAreaCommit[5] = {0xE8, 0x4B, 0x7E, 0x41, 0x00};
constexpr std::uint8_t kPrologueActorCameraGeometry[5] = {0xE8, 0xD9, 0x35, 0x83, 0x00};
constexpr std::uint8_t kPrologueFloatShellGrant[5] = {0xE8, 0x9E, 0x99, 0x9E, 0xFE};
constexpr std::uint8_t kPrologueRendererViewController1B19A30[5] = {0xE8, 0xC3, 0xBB, 0xE8, 0xFF};
constexpr std::uint8_t kPrologueRendererViewController1B19B40[5] = {0xE8, 0xB3, 0xBA, 0xE8, 0xFF};
constexpr std::uint8_t kPrologueRendererViewController1B19C60[5] = {0xE8, 0x93, 0xB9, 0xE8, 0xFF};
constexpr std::uint8_t kPrologueRendererViewController1B19D00[5] = {0xE8, 0xE6, 0xB8, 0xE8, 0xFF};
constexpr std::uint8_t kPrologueRendererViewController1B19DA0[5] = {0xE8, 0x46, 0xB8, 0xE8, 0xFF};
constexpr std::uint8_t kPrologueQuestExitReceiver1[5] = {0xE8, 0xBB, 0x41, 0xFD, 0xFF};
constexpr std::uint8_t kPrologueQuestExitReceiver2[5] = {0xE8, 0xB5, 0x1A, 0xFD, 0xFF};
constexpr std::uint8_t kPrologueQuestExitReceiver3[5] = {0xE8, 0xC7, 0x15, 0xFD, 0xFF};
constexpr std::uint8_t kPrologueQuestExitReceiver4[5] = {0xE8, 0x47, 0x07, 0xFD, 0xFF};
constexpr std::uint8_t kPrologueQuestExitReceiver5[5] = {0xE8, 0x84, 0x0E, 0xFE, 0xFF};
constexpr std::uint8_t kPrologueHumanUnitPhaseTwo[16] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x80, 0xB9, 0x59, 0x05, 0x00, 0x00, 0x00, 0x48, 0x8B, 0xD9};
constexpr std::uint8_t kPrologueHumanUnitPhaseThree[16] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x80, 0xB9, 0x59, 0x05, 0x00, 0x00, 0x00, 0x48, 0x8B, 0xD9};
constexpr std::uint8_t kPrologueShellPhaseTwo[15] = {0x40, 0x53, 0x48, 0x81, 0xEC, 0x20, 0x01, 0x00, 0x00, 0x48, 0x8B, 0x01, 0x48, 0x8B, 0xD9};
constexpr std::uint8_t kPrologueShellPhaseThree[16] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x80, 0xB9, 0x79, 0x02, 0x00, 0x00, 0x00, 0x48, 0x8B, 0xD9};
constexpr std::uint8_t kPrologueMainWeaponInit[16] = {0x48, 0x8B, 0xC4, 0x56, 0x57, 0x48, 0x81, 0xEC, 0x88, 0x01, 0x00, 0x00, 0x48, 0x89, 0x68, 0x10};
constexpr std::uint8_t kPrologueBowWeaponInit[17] = {0x40, 0x53, 0x57, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x20, 0x4C, 0x8B, 0xF1, 0xE8, 0x6F, 0x24, 0xFD, 0xFF};
constexpr std::uint8_t kPrologueBowgunWeaponInit[15] = {0x48, 0x8B, 0xC4, 0x53, 0x48, 0x83, 0xEC, 0x60, 0x48, 0x89, 0x70, 0x18, 0x48, 0x8B, 0xD9};
constexpr std::uint8_t kPrologueHuntingHornLateMove[16] = {0x40, 0x56, 0x48, 0x83, 0xEC, 0x20, 0x80, 0xB9, 0x6B, 0x26, 0x00, 0x00, 0x00, 0x48, 0x8B, 0xF1};
constexpr std::uint8_t kPrologueGunlanceShellPhaseTwo[14] = {0x40, 0x57, 0x41, 0x54, 0x48, 0x81, 0xEC, 0x98, 0x01, 0x00, 0x00, 0x48, 0x8B, 0xF9};
constexpr std::uint8_t kPrologueGunnerShellPhaseTwo[20] = {0x40, 0x57, 0x48, 0x81, 0xEC, 0x40, 0x01, 0x00, 0x00, 0x48, 0x8B, 0xF9, 0x0F, 0x29, 0xB4, 0x24, 0x30, 0x01, 0x00, 0x00};
constexpr std::uint8_t kPrologueWyvernblastShotHit[15] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18};
constexpr std::uint8_t kPrologueKinsectMarkingHit[18] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x81, 0xEC, 0x00, 0x01, 0x00, 0x00};
constexpr std::uint8_t kPrologueCaptureNetHit[18] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x81, 0xEC, 0x00, 0x01, 0x00, 0x00};
constexpr std::uint8_t kPrologueArrowCreateHitShell[15] = {0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x20};
constexpr std::uint8_t kPrologueSlingerCreateHitShell[15] = {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20};
constexpr std::uint8_t kPrologueSlingerCheckHit[15] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18};
constexpr std::uint8_t kPrologueLongSwordCounterShellMessage[16] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xFA, 0x48, 0x8B, 0xD9};
constexpr std::uint8_t kPrologueSchedulerPlayerAddonApply[17] = {0x48, 0x89, 0x5C, 0x24, 0x20, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0x99, 0x38, 0x01, 0x00, 0x00};
constexpr std::uint8_t kPrologueWeaponSceneMove[17] = {0x48, 0x8B, 0xC4, 0x57, 0x41, 0x54, 0x48, 0x81, 0xEC, 0xA8, 0x00, 0x00, 0x00, 0x48, 0x89, 0x58, 0x08};
constexpr std::uint8_t kPrologueHeavyBowgunMove[18] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0xE8, 0x6E, 0x78, 0x00, 0x00};
constexpr std::uint8_t kPrologueLightBowgunMove[18] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0xD9, 0xE8, 0x9E, 0x57, 0x00, 0x00};
constexpr std::uint8_t kPrologueArrowHitReaction[16] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x60, 0x83, 0xB9, 0x58, 0x34, 0x00, 0x00, 0x00, 0x48, 0x8B, 0xD9};
constexpr std::uint8_t kPrologueSlingerHitReaction[14] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x60, 0x48, 0x8B, 0xD9, 0xE8, 0x92, 0x2C, 0xFF, 0xFF};
constexpr std::uint8_t kPrologueFloatShellMove[14] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0xF3, 0x0F, 0x10, 0x89, 0x20, 0x0E, 0x00, 0x00};
constexpr std::uint8_t kPrologueClawMessage[16] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0x02, 0x48, 0x8B, 0xF9};
constexpr std::uint8_t kPrologueKinsectMessage[16] = {0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0x02, 0x48, 0x8B, 0xD9};
constexpr std::uint8_t kPrologueMonsterCollisionMessage[16] = {0x48, 0x89, 0x5C, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0xDA, 0x48, 0x8B, 0xF9};
constexpr std::uint8_t kPrologueGimmickCollisionMessage[16] = {0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0xDA, 0x48, 0x8B, 0xF9};
constexpr std::uint8_t kPrologueShellBreakableMessage[15] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18};
constexpr std::uint8_t kPrologueWindCollisionMessage[16] = {0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0xFA, 0x48, 0x8B, 0xD9};
constexpr std::uint8_t kPrologueHotWindCollisionMessage[16] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0xDA, 0x48, 0x8B, 0xF9};
constexpr std::uint8_t kPrologueHotWindLaserMessage[16] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0xDA, 0x48, 0x8B, 0xF9};
constexpr std::uint8_t kPrologueDragonEnergyMessage[16] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0x02, 0x48, 0x8B, 0xF9};
constexpr std::uint8_t kPrologueFloatShellMessage[16] = {0x48, 0x89, 0x5C, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0xFA, 0x48, 0x8B, 0xD9};
constexpr std::uint8_t kPrologueMonsterHitCounter[17] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x83, 0xB9, 0x88, 0x0A, 0x02, 0x00, 0x02};
constexpr std::uint8_t kPrologueMonsterHitReaction[15] = {0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x57, 0x48, 0x83, 0xEC, 0x30};
constexpr std::uint8_t kPrologueGunlanceCollisionQuery[17] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x83, 0xB9, 0x1C, 0x34, 0x00, 0x00, 0x21};
constexpr std::uint8_t kPrologueGunlanceCollisionUpdate[16] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x80, 0xB9, 0x02, 0x34, 0x00, 0x00, 0x00, 0x48, 0x8B, 0xDA};
constexpr std::uint8_t kPrologueGunlanceShotMessage[17] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x44, 0x8B, 0x81, 0x1C, 0x34, 0x00, 0x00};
constexpr std::uint8_t kPrologueGunlanceStakeSpawn[16] = {0x40, 0x53, 0x48, 0x81, 0xEC, 0xA0, 0x00, 0x00, 0x00, 0x83, 0xB9, 0x1C, 0x34, 0x00, 0x00, 0x20};
constexpr std::uint8_t kPrologueFloatShellSlotFirst[5] = {0xE8, 0x69, 0x4B, 0xF3, 0xFF};
constexpr std::uint8_t kPrologueFloatShellSlotSecond[5] = {0xE8, 0x54, 0x4B, 0xF3, 0xFF};
constexpr std::uint8_t kPrologueUPlayerStartGradualHeal[15] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x0F, 0x29, 0x74, 0x24, 0x30};
constexpr std::uint8_t kPrologueUPlayerCancelGradualHeal[14] = {0x85, 0xD2, 0x0F, 0x88, 0x87, 0x00, 0x00, 0x00, 0x48, 0x89, 0x5C, 0x24, 0x10, 0x56};
constexpr std::uint8_t kPrologueHornDequeueSongs[15] = {0x48, 0x89, 0x7C, 0x24, 0x10, 0x48, 0x8D, 0xB9, 0xD8, 0x24, 0x00, 0x00, 0x0F, 0xB6, 0x07};
constexpr std::uint8_t kPrologueHornRecitalSelfVfx[5] = {0xE8, 0x6B, 0xA5, 0xA1, 0xFF};
constexpr std::uint8_t kPrologueArrowClosureClone[18] = {0x48, 0x8D, 0x05, 0xC9, 0x51, 0x3E, 0x01, 0x48, 0x89, 0x02, 0x48, 0x8B, 0x41, 0x08, 0x48, 0x89, 0x42, 0x08};
constexpr std::uint8_t kPrologueSlingerClosureClone[18] = {0x48, 0x8D, 0x05, 0x19, 0x19, 0x3D, 0x01, 0x48, 0x89, 0x02, 0x48, 0x8B, 0x41, 0x08, 0x48, 0x89, 0x42, 0x08};
constexpr std::uint8_t kPrologueShellClosureInvoke[16] = {0x4C, 0x8B, 0xD1, 0x45, 0x8B, 0x09, 0x4D, 0x8B, 0x00, 0x48, 0x8B, 0x12, 0x48, 0x8B, 0x49, 0x18};
constexpr std::uint8_t kPrologueDeathEndAction[14] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0xD9, 0xBA, 0x9B, 0x00, 0x00, 0x00};
constexpr std::uint8_t kPrologueCompanionDismissAction[18] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x48, 0x8B, 0x49, 0x28, 0xE8, 0x7E, 0x87, 0x4B, 0xFF};
constexpr std::uint8_t kPrologueCompanionExitAction[14] = {0x40, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xF9, 0xBA, 0x5D, 0x00, 0x00, 0x00};
constexpr std::uint8_t kPrologueCompanionProgressAction[17] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x50, 0x48, 0x8B, 0x05, 0x97, 0xAF, 0x89, 0x03};
constexpr std::uint8_t kPrologueSiegeAreaAction[15] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x50};
constexpr std::uint8_t kPrologueStageMusicAction[14] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x51, 0x28};
constexpr std::uint8_t kPrologueActorCleanupAction[14] = {0x40, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xF9, 0xBA, 0x9B, 0x00, 0x00, 0x00};
constexpr std::uint8_t kPrologueActorGeometryUpdate[16] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0xDA, 0x48, 0x8B, 0xF9};
constexpr std::uint8_t kPrologueDeathEndFadeCompletion[7] = {0x80, 0xB8, 0x00, 0x02, 0x00, 0x00, 0x00};
constexpr std::uint8_t kPrologueActorCleanupSceneFlag[7] = {0x48, 0x8B, 0x05, 0xEC, 0xFE, 0xA6, 0x03};
constexpr std::uint8_t kPrologueSceneSetWeaponMode[18] = {0x48, 0x63, 0x81, 0xDC, 0xEB, 0x00, 0x00, 0x3B, 0xC2, 0x74, 0x1A, 0x4C, 0x8D, 0x0D, 0x5E, 0x1F, 0x8E, 0x01};
constexpr std::uint8_t kPrologueSceneUpdateWeaponMode[15] = {0x8B, 0x81, 0xDC, 0xEB, 0x00, 0x00, 0x48, 0x8B, 0xD1, 0x39, 0x81, 0xE0, 0xEB, 0x00, 0x00};
constexpr std::uint8_t kPrologueSceneCopyWeapon[15] = {0x8B, 0x81, 0xCC, 0xEB, 0x00, 0x00, 0x4C, 0x8B, 0xCA, 0x89, 0x82, 0xC0, 0x02, 0x00, 0x00};
constexpr std::uint8_t kPrologueSceneCopyPlayer[15] = {0x8B, 0x81, 0xC8, 0xEB, 0x00, 0x00, 0x4C, 0x8B, 0xCA, 0x89, 0x82, 0xC0, 0x02, 0x00, 0x00};
constexpr std::uint8_t kPrologueSceneCopyPlayerFields[18] = {0x8B, 0x81, 0xC8, 0xEB, 0x00, 0x00, 0x89, 0x82, 0xC0, 0x02, 0x00, 0x00, 0x8B, 0x81, 0x9C, 0xEB, 0x00, 0x00};

// Verified 15.23 prologues. Trampolines copy raw bytes except for explicitly audited relative operands.
constexpr std::uint8_t kPrologueSMhCameraMove[19] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x20, 0x55, 0x48, 0x8D, 0x68, 0xB8, 0x48, 0x81, 0xEC, 0x40, 0x01, 0x00, 0x00
};
constexpr std::uint8_t kPrologueSCameraDraw[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x56, 0x41, 0x54, 0x41, 0x55
};
constexpr std::uint8_t kPrologueUNewDofFilterDraw[16] = {
    0x40, 0x53, 0x57, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x80, 0xB9, 0xDD, 0x01, 0x00, 0x00, 0x00
};
constexpr std::uint8_t kPrologueURadialBlurFilterDraw[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x30
};
constexpr std::uint8_t kPrologueUDepthColorFilterDraw[18] = {
    0x40, 0x53, 0x55, 0x57, 0x48, 0x81, 0xEC, 0x70, 0x04, 0x00, 0x00, 0x48, 0x8B, 0x9A, 0xD0, 0x01, 0x00, 0x00
};
constexpr std::uint8_t kPrologueSCameraSetActiveCamRaw[18] = {
    0x40, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x80, 0x79, 0x30, 0x00, 0x48, 0x89, 0x5C, 0x24, 0x30, 0x48, 0x8B, 0xD9
};
constexpr std::uint8_t kPrologueSMhCameraBlendToCam[16] = {
    0x48, 0x8B, 0x81, 0xB0, 0x1D, 0x00, 0x00, 0x4C, 0x8B, 0xDA, 0x4C, 0x8B, 0xD1, 0x48, 0x85, 0xC0
};
constexpr std::uint8_t kPrologueSMhCameraReturnToMain[17] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x81, 0xB0, 0x1D, 0x00, 0x00
};
constexpr std::uint8_t kPrologueSMhCameraReturnToMain2[16] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x56, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x48, 0x8B, 0xF2
};
constexpr std::uint8_t kPrologueSMhCameraReturnToMainInstant[14] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x40, 0xF3, 0x0F, 0x10, 0x05, 0x92, 0xB0, 0x38, 0x01
};
constexpr std::uint8_t kProloguePlMasterReadPad[15] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x48, 0x89, 0x68, 0x18, 0x48, 0x89, 0x70, 0x20
};
constexpr std::uint8_t kProloguePlMasterUpdateSlingerAimFlags[14] = {
    0x40, 0x57, 0x48, 0x83, 0xEC, 0x70, 0x48, 0x8B, 0xF9, 0xBA, 0x83, 0x00, 0x00, 0x00
};
constexpr std::uint8_t kPrologueSMhWwiseUpdateListener[18] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x55, 0x48, 0x8D, 0x6C, 0x24, 0xA0, 0x48, 0x81, 0xEC, 0x60, 0x01, 0x00, 0x00
};
constexpr std::uint8_t kPrologueSWwiseBgmManagerMove[16] = {
    0x40, 0x53, 0x56, 0x41, 0x55, 0x48, 0x83, 0xEC, 0x60, 0x48, 0x8B, 0x51, 0x50, 0x4C, 0x8B, 0xE9
};
constexpr std::uint8_t kPrologueSWwiseSpacialDataMove[17] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x80, 0xB9, 0x79, 0x0F, 0x00, 0x00, 0x01
};
constexpr std::uint8_t kPrologueUGuiHudSlingerApplyMsg[20] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20
};
constexpr std::uint8_t kPrologueSCameraWorldToScreen[14] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x55, 0x57, 0x41, 0x56
};
constexpr std::uint8_t kPrologueSMhGuiShowPopIcon[16] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0xD9, 0x48, 0x8B, 0xFA
};
constexpr std::uint8_t kPrologueSMhGuiHidePopIcon[15] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x80, 0x79, 0x30, 0x00, 0x48, 0x8B, 0xD9, 0x75, 0x09
};
constexpr std::uint8_t kPrologueCCamShakeMgrUpdate[17] = {
    0x48, 0x8B, 0xC4, 0x55, 0x41, 0x56, 0x48, 0x81, 0xEC, 0x98, 0x00, 0x00, 0x00, 0x48, 0x89, 0x58, 0x10
};
constexpr std::uint8_t kPrologueUAiEmCalcSearchRate[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x44, 0x89, 0x44, 0x24, 0x18, 0x55, 0x56, 0x57, 0x41, 0x54
};
constexpr std::uint8_t kPrologueRadialCraftCanMake[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kPrologueRadialCraftSetup[16] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xF9, 0x41, 0x8B, 0xD8
};
constexpr std::uint8_t kPrologueRadialCraftRun[15] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x48, 0x89, 0x70, 0x18, 0x55, 0x57, 0x41, 0x56
};

constexpr std::uint8_t kProloguePlMasterPreMove[19] = {
    0x48, 0x8B, 0xC4, 0x55, 0x57, 0x48, 0x8D, 0xA8, 0x08, 0xFF, 0xFF, 0xFF,
    0x48, 0x81, 0xEC, 0xE8, 0x01, 0x00, 0x00,
};

constexpr std::uint8_t kProloguePlayerRespawn[14] = {
    0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x83, 0x49,
    0x14, 0x01,
};
constexpr std::uint8_t kProloguePlayerControllerCleanup[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89,
    0x74, 0x24, 0x18,
};

constexpr std::uint8_t kProloguePlayerRenderFade[5] = {
    0xE8, 0x65, 0x79, 0x97, 0x00,
};
constexpr std::uint8_t kPrologueCopyHudNotification[5] = {
    0xE8, 0xB9, 0x63, 0x76, 0xFE,
};
constexpr std::uint8_t kPrologueReceiveHudNotification[14] = {
    0x48, 0x8B, 0x41, 0x08, 0x48, 0x8B, 0xD1, 0x48, 0x8B, 0x88, 0x90, 0x40,
    0x01, 0x00,
};
constexpr std::uint8_t kPrologueHudEventCode[16] = {
    0x48, 0x8B, 0x81, 0xA0, 0x3F, 0x01, 0x00, 0x48, 0x85, 0xC0, 0x74, 0x0C,
    0xF6, 0x40, 0x0C, 0x0E,
};
constexpr std::uint8_t kPrologueCameraEventParticipant[5] = {
    0xE8, 0xB6, 0x83, 0x99, 0x00,
};
constexpr std::uint8_t kPrologueRespawnAudioEvent[5] = {
    0xE8, 0xC4, 0x91, 0x76, 0x00,
};
constexpr std::uint8_t kPrologueRespawnAudioTransition[5] = {
    0xE8, 0xB0, 0x8C, 0x76, 0x00,
};
constexpr std::uint8_t kProloguePreMoveRenderOrigin[7] = {
    0x48, 0x8B, 0x0D, 0x84, 0x00, 0x02, 0x04,
};
constexpr std::uint8_t kProloguePreMoveRenderPosition[7] = {
    0x48, 0x8B, 0x0D, 0x2B, 0x00, 0x02, 0x04,
};
constexpr std::uint8_t kProloguePlayerInitLightOutput[7] = {
    0x48, 0x8B, 0x05, 0xD3, 0xBB, 0x18, 0x03,
};
constexpr std::uint8_t kProloguePlayerLightOutput[7] = {
    0x48, 0x8B, 0x0D, 0xE5, 0x9A, 0x18, 0x03,
};
constexpr std::uint8_t kProloguePlayerLightScaleOutput[7] = {
    0x48, 0x8B, 0x05, 0x02, 0x9A, 0x18, 0x03,
};
constexpr std::uint8_t kPrologueCameraEventRenderOutput[7] = {
    0x48, 0x8B, 0x05, 0x10, 0xE8, 0xC3, 0x04,
};
constexpr std::uint8_t kPrologueCameraEventDirtyStart[7] = {
    0x48, 0x8B, 0x05, 0x1E, 0x85, 0xA8, 0x04,
};
constexpr std::uint8_t kPrologueCameraEventDirtyEnd[7] = {
    0x48, 0x8B, 0x05, 0x45, 0x86, 0xA8, 0x04,
};
constexpr std::uint8_t kPrologueCameraEventTransition[7] = {
    0x48, 0x8B, 0x0D, 0x24, 0x8F, 0xA8, 0x04,
};
constexpr std::uint8_t kPrologueCameraLensFallback[7] = {
    0x48, 0x8B, 0x05, 0xB1, 0x4B, 0xF2, 0x03,
};
constexpr std::uint8_t kPrologueCameraLensActive[7] = {
    0x48, 0x8B, 0x05, 0x80, 0x4B, 0xF2, 0x03,
};

constexpr std::uint8_t kPrologueFadeArrival[7] = {
    0x48, 0x8B, 0x0D, 0xAA, 0x7A, 0x86, 0x03,
};
constexpr std::uint8_t kPrologueFadeTravelStart[7] = {
    0x48, 0x8B, 0x15, 0x8A, 0x75, 0x86, 0x03,
};
constexpr std::uint8_t kPrologueFadeTravelRestart[7] = {
    0x48, 0x8B, 0x0D, 0xF1, 0x74, 0x86, 0x03,
};
constexpr std::uint8_t kPrologueFadeFarcasterStart[7] = {
    0x48, 0x8B, 0x0D, 0xA4, 0x55, 0x86, 0x03,
};
constexpr std::uint8_t kPrologueFadeFarcasterState[7] = {
    0x48, 0x8B, 0x15, 0x89, 0x55, 0x86, 0x03,
};
constexpr std::uint8_t kPrologueFadeEventStart[7] = {
    0x48, 0x8B, 0x0D, 0x14, 0x82, 0xA8, 0x04,
};
constexpr std::uint8_t kPrologueFadePreMove[7] = {
    0x48, 0x8B, 0x05, 0x17, 0xB2, 0xE6, 0x03,
};

constexpr std::uint8_t kPrologueCameraShakeAdd[15] = {
    0x4C, 0x89, 0x44, 0x24, 0x18, 0x48, 0x89, 0x54, 0x24, 0x10, 0x48, 0x89,
    0x4C, 0x24, 0x08,
};
constexpr std::uint8_t kPrologueCameraShakeSelect[5] = {
    0xE8, 0x19, 0x5D, 0x7C, 0xFE,
};
constexpr std::uint8_t kPrologueCurrentCompanion[14] = {
    0x48, 0x8B, 0x05, 0x31, 0x1D, 0x69, 0x03, 0x80, 0xB8, 0xEA, 0xD2, 0x00,
    0x00, 0x01,
};
constexpr std::uint8_t kPrologueCameraEventCompanion[5] = {
    0xE8, 0xF0, 0xFA, 0x98, 0x00,
};
constexpr std::uint8_t kPrologueCameraEventOtherCompanions[5] = {
    0xE8, 0x14, 0xFC, 0x98, 0x00,
};

constexpr std::uint8_t kPrologueTimeEffectUpdate[19] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x80, 0x79, 0x72, 0x00, 0x48, 0x8B,
    0xD9, 0x0F, 0x84, 0xD5, 0x02, 0x00, 0x00,
};
constexpr std::uint8_t kPrologueTimeEffectReset[5] = {
    0xE8, 0xCF, 0xE2, 0x9E, 0x00,
};
constexpr std::uint8_t kPrologueTimeEffectsClearRequest[7] = {
    0x48, 0x8B, 0x05, 0x5B, 0xA0, 0xDB, 0x03,
};
constexpr std::uint8_t kPrologueTimeEffectsStartRequest[7] = {
    0x48, 0x8B, 0x05, 0x88, 0x9F, 0xDB, 0x03,
};
constexpr std::uint8_t kPrologueTimeEffectsStartLatch[7] = {
    0x48, 0x8B, 0x05, 0x7D, 0x9F, 0xDB, 0x03,
};
constexpr std::uint8_t kPrologueTimeEffectsEventRequest[7] = {
    0x48, 0x8B, 0x05, 0x1A, 0x93, 0xDB, 0x03,
};
constexpr std::uint8_t kPrologueTimeEffectsEventLatch[7] = {
    0x48, 0x8B, 0x05, 0x0F, 0x93, 0xDB, 0x03,
};

constexpr std::uint8_t kPrologueInterpolationCameraMove[18] = {
    0x4C, 0x8B, 0xDC, 0x53, 0x48, 0x81, 0xEC, 0xC0, 0x00, 0x00, 0x00, 0x80,
    0xB9, 0xA0, 0x01, 0x00, 0x00, 0x00,
};
constexpr std::uint8_t kProloguePlayerCameraRequest[15] = {
    0x40, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x80, 0x79, 0x30, 0x00, 0x48, 0x89,
    0x5C, 0x24, 0x50,
};
constexpr std::uint8_t kPrologueWideRangeControllerDelivery[15] = {
    0x40, 0x53, 0x56, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x40, 0x8B, 0x91, 0xBC,
    0x4F, 0x00, 0x00,
};
constexpr std::uint8_t kPrologueWideRangeNativeTarget[5] = {
    0xE8, 0x69, 0x31, 0xDD, 0x00,
};
constexpr std::uint8_t kPrologueResolvePlayerSpawnPosition[5] = {
    0xE8, 0xD9, 0xC1, 0xA7, 0xFF,
};
constexpr std::uint8_t kPrologueInterpolationInstantOutput[7] = {
    0x48, 0x8B, 0x05, 0x29, 0x5C, 0x24, 0x03,
};
constexpr std::uint8_t kPrologueInterpolationDirectOutput[7] = {
    0x48, 0x8B, 0x05, 0xDD, 0x5B, 0x24, 0x03,
};
constexpr std::uint8_t kPrologueInterpolationStartOutput[7] = {
    0x48, 0x8B, 0x05, 0x85, 0x5B, 0x24, 0x03,
};
constexpr std::uint8_t kPrologueInterpolationDirty[7] = {
    0x48, 0x8B, 0x05, 0x3B, 0xF9, 0x08, 0x03,
};
constexpr std::uint8_t kPrologueInterpolationCameraMatrix[7] = {
    0x48, 0x8B, 0x0D, 0x98, 0x63, 0x24, 0x03,
};
constexpr std::uint8_t kPrologueInterpolationStopOutput[7] = {
    0x48, 0x8B, 0x05, 0xDC, 0x5D, 0x24, 0x03,
};
constexpr std::uint8_t kPrologueInterpolationActiveCheck[7] = {
    0x48, 0x8B, 0x0D, 0x0F, 0x5E, 0x24, 0x03,
};

constexpr std::uint8_t kPrologueHudMessage[15] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x02, 0x48, 0x8B, 0xD9,
    0x48, 0x8B, 0xCA,
};
constexpr std::uint8_t kPrologueHudTutorialMessage[16] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B,
    0xDA, 0x48, 0x8B, 0xF9,
};
constexpr std::uint8_t kPrologueHudTutorialPartsMessage[16] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B,
    0xDA, 0x48, 0x8B, 0xF9,
};
constexpr std::uint8_t kPrologueScheduleHudOperation[16] = {
    0x40, 0x53, 0x48, 0x81, 0xEC, 0xE0, 0x00, 0x00, 0x00, 0x80, 0x79, 0x30,
    0x00, 0x48, 0x8B, 0xD9,
};
constexpr std::uint8_t kPrologueHudClose[18] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x55, 0x48, 0x8D, 0x6C, 0x24, 0xD0, 0x48,
    0x81, 0xEC, 0x30, 0x01, 0x00, 0x00,
};

constexpr std::uint8_t kProloguePlayerSourceLatch[5] = {
    0xE8, 0xC0, 0x28, 0x96, 0xFF,
};

constexpr std::uint8_t kProloguePlayerDeath[14] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0xE8, 0x72, 0x78,
    0xF2, 0xFF,
};
constexpr std::uint8_t kProloguePlayerCameraLens[16] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x81, 0x90, 0x1E, 0x00,
    0x00, 0x48, 0x8B, 0xD9,
};
constexpr std::uint8_t kPrologueStagePhaseOwner[5] = {
    0xE8, 0xD6, 0xA6, 0x34, 0x00,
};
constexpr std::uint8_t kPrologueTravelTimeEffectReset[5] = {
    0xE8, 0x90, 0x6A, 0x3D, 0x00,
};
constexpr std::uint8_t kPrologueTravelRenderFade[5] = {
    0xE8, 0xA9, 0x6C, 0x3B, 0x00,
};

constexpr std::uint8_t kProloguePlayerCameraFadeRequest[15] = {
    0x40, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x80, 0x79, 0x30, 0x00, 0x48, 0x89,
    0x5C, 0x24, 0x40,
};
constexpr std::uint8_t kProloguePlayerCameraRestoreRequest[15] = {
    0x40, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x80, 0x79, 0x30, 0x00, 0x48, 0x89,
    0x5C, 0x24, 0x40,
};

constexpr std::uint8_t kPrologueHudIconBarterTick[16] = {
    0x40, 0x56, 0x48, 0x83, 0xEC, 0x50, 0xF7, 0x81, 0x98, 0x22, 0x00, 0x00,
    0x11, 0x00, 0x00, 0x80,
};
constexpr std::uint8_t kPrologueHudPhotoInput[16] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x48, 0x8B, 0x0D,
    0x60, 0xB7, 0xA9, 0x04,
};
constexpr std::uint8_t kPrologueHudItemBaseTick[16] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x80, 0xB9, 0x00, 0x29, 0x00, 0x00,
    0x00, 0x48, 0x8B, 0xD9,
};
constexpr std::uint8_t kPrologueHudTutorialTick[16] = {
    0x48, 0x8B, 0xC4, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x70, 0x83, 0xB9, 0x04,
    0x1D, 0x00, 0x00, 0x00,
};
constexpr std::uint8_t kPrologueHudTutorialPartsTick[16] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x83, 0xB9, 0x04, 0x1D, 0x00, 0x00,
    0x00, 0x48, 0x8B, 0xD9,
};
constexpr std::uint8_t kPrologueHudCharacterModel[20] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xF9, 0x48, 0x8B, 0x0D, 0xAC, 0x23, 0x2B, 0x03
};
constexpr std::uint8_t kPrologueHudSelectWindowTick[14] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0xD9, 0x48, 0x89, 0x74, 0x24, 0x28
};
constexpr std::uint8_t kPrologueHudSelectWindowLoad[14] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x83, 0xB9, 0x38, 0x2C, 0x00, 0x00, 0x00
};
constexpr std::uint8_t kPrologueHudSelectWindowCleanup[15] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x8B, 0x81, 0xA0, 0x29, 0x00, 0x00, 0x48, 0x8B, 0xD9
};
constexpr std::uint8_t kPrologueHudSelectWindowCleanupFade[7] = {
    0x48, 0x8B, 0x0D, 0x62, 0x01, 0x28, 0x03
};
constexpr std::uint8_t kPrologueHudSelectWindowStartFade[7] = {
    0x48, 0x8B, 0x0D, 0xF4, 0xF2, 0x27, 0x03
};
constexpr std::uint8_t kPrologueHudSelectWindowEndFade[7] = {
    0x48, 0x8B, 0x0D, 0xB2, 0xF2, 0x27, 0x03
};
constexpr std::uint8_t kPrologueHudSelectWindowQueue[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kPrologueHudPhotoSetup[14] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x55, 0x57, 0x41, 0x57
};
constexpr std::uint8_t kPrologueHudCustomizeSetup[14] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x6C, 0x24, 0x20, 0x56, 0x57, 0x41, 0x57
};
constexpr std::uint8_t kPrologueHudTalkChoiceSetup[16] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x81, 0xA0, 0x02, 0x00, 0x00, 0x48, 0x8B, 0xD9
};
constexpr std::uint8_t kPrologueHudLoginBonusSetup[16] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8D, 0x15, 0xFF, 0x9D, 0x16, 0x02, 0x48, 0x8B, 0xD9
};
constexpr std::uint8_t kPrologueHudStartMenuIconSetup[17] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x60, 0x48, 0x8D, 0x15, 0x37, 0x89, 0x16, 0x02
};
constexpr std::uint8_t kPrologueHudQuestInfoSetup[15] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x48, 0x89, 0x68, 0x10, 0x48, 0x89, 0x70, 0x18
};
constexpr std::uint8_t kPrologueHudItemBaseSetup[16] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x48, 0x8B, 0x0D, 0x50, 0x7B, 0x1E, 0x03
};
constexpr std::uint8_t kPrologueHudQuestInfoTick[14] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0xE8, 0x52, 0x1E, 0x00, 0x00
};
constexpr std::uint8_t kPrologueHudVoiceChatTick[15] = {
    0x40, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x8B, 0x81, 0x04, 0x1D, 0x00, 0x00,
    0x48, 0x8B, 0xF9,
};
constexpr std::uint8_t kPrologueHudRadarTick[18] = {
    0x48, 0x8B, 0xC4, 0x53, 0x48, 0x81, 0xEC, 0x90, 0x00, 0x00, 0x00, 0x83,
    0xB9, 0x04, 0x1D, 0x00, 0x00, 0x00,
};
constexpr std::uint8_t kPrologueHudPopIconTick[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x6C, 0x24, 0x20, 0x57, 0x48,
    0x83, 0xEC, 0x30,
};
constexpr std::uint8_t kPrologueHudTargetCameraShow[16] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0xC6, 0x81, 0x42,
    0x30, 0x00, 0x00, 0x00,
};
constexpr std::uint8_t kPrologueHudTargetCameraUpdate[16] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x83, 0xB9, 0x20, 0x30, 0x00, 0x00,
    0xFF, 0x48, 0x8B, 0xD9,
};
constexpr std::uint8_t kPrologueHudTargetCameraActivate[20] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B,
    0xD9, 0x48, 0x8B, 0x89, 0xF0, 0x28, 0x00, 0x00,
};
constexpr std::uint8_t kPrologueHudTargetCameraSetup[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x6C, 0x24, 0x20, 0x57, 0x48,
    0x83, 0xEC, 0x20,
};
constexpr std::uint8_t kPrologueHudTutorialInput[20] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B,
    0xF9, 0x48, 0x8B, 0x0D, 0xCC, 0xF4, 0x1A, 0x03,
};

constexpr std::uint8_t kProloguePlayerControllerInit[14] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x56, 0x57,
    0x41, 0x56,
};
constexpr std::uint8_t kProloguePlayerInitTimeEffects[5] = {
    0xE8, 0x11, 0x09, 0x9E, 0x00,
};
constexpr std::uint8_t kProloguePlayerInitSoundOutput[7] = {
    0x48, 0x8B, 0x05, 0xFD, 0x6A, 0xFD, 0x02,
};

constexpr std::uint8_t kPrologueActiveCameraForOwner[17] = {
    0x48, 0x63, 0x05, 0x6D, 0x60, 0xA1, 0x01, 0x4C, 0x8B, 0xC1, 0x48, 0x69,
    0xC0, 0xA0, 0x01, 0x00, 0x00,
};
constexpr std::uint8_t kPrologueActorBgm[5] = {
    0xE8, 0x49, 0x4E, 0x45, 0x00,
};

constexpr std::uint8_t kPrologueFadeTravelWait[7] = {
    0x48, 0x8B, 0x05, 0x3E, 0x74, 0x86, 0x03,
};
constexpr std::uint8_t kPrologueFadeEventPhaseFirst[7] = {
    0x48, 0x8B, 0x05, 0x19, 0x54, 0xFD, 0x02,
};
constexpr std::uint8_t kPrologueFadeEventPhaseSecond[7] = {
    0x48, 0x8B, 0x05, 0xEB, 0x53, 0xFD, 0x02,
};
constexpr std::uint8_t kPrologueFadeEventPhaseThird[7] = {
    0x48, 0x8B, 0x05, 0xAC, 0x53, 0xFD, 0x02,
};
constexpr std::uint8_t kPrologueFadeEventPhaseFourth[7] = {
    0x48, 0x8B, 0x05, 0x8A, 0x53, 0xFD, 0x02,
};
constexpr std::uint8_t kPrologueFadeEventEnable[7] = {
    0x48, 0x8B, 0x05, 0x92, 0xCB, 0x05, 0x03,
};
constexpr std::uint8_t kPrologueFadeEventDisable[7] = {
    0x48, 0x8B, 0x05, 0x73, 0xCC, 0x05, 0x03,
};
constexpr std::uint8_t kPrologueEventActiveCameraOutput[7] = {
    0x48, 0x8B, 0x05, 0x82, 0x27, 0x21, 0x03,
};

constexpr std::uint8_t kPrologueSPlayerTick[15] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x48, 0x89, 0x68, 0x10, 0x48, 0x89, 0x70, 0x18
};
constexpr std::uint8_t kPrologueSPlayerGetMainPlayer[16] = {
    0x45, 0x33, 0xC9, 0x4C, 0x8D, 0x41, 0x50, 0x66, 0x0F, 0x1F, 0x84, 0x00, 0x00, 0x00, 0x00, 0x00
};
constexpr std::uint8_t kPrologueSPlayerIsMainPlayer[14] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xDA, 0x48, 0x85, 0xD2, 0x75, 0x08
};
constexpr std::uint8_t kPrologueUPlayerInit[16] = {
    0x40, 0x57, 0x48, 0x81, 0xEC, 0x80, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x91, 0x00, 0x26, 0x01, 0x00
};
constexpr std::uint8_t kPrologueUPlayerMove[15] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x48, 0x89, 0x68, 0x10, 0x48, 0x89, 0x70, 0x18
};
constexpr std::uint8_t kPrologueUPlayerLateMove[14] = {
    0x48, 0x8B, 0xC4, 0x53, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x68, 0x48, 0x89, 0x78, 0x18
};
constexpr std::uint8_t kPrologueUPlayerOnMessage[20] = {
    0x40, 0x55, 0x56, 0x41, 0x56, 0x48, 0x8D, 0xAC, 0x24, 0xB0,
    0xFE, 0xFF, 0xFF, 0x48, 0x81, 0xEC, 0x50, 0x02, 0x00, 0x00
};
constexpr std::uint8_t kPrologueCUnitExecMovePhase2[14] = {
    0x83, 0x79, 0x0C, 0x08, 0x75, 0x24, 0xF6, 0x41, 0x14, 0x01, 0x74, 0x1E, 0x48, 0x8B
};
constexpr std::uint8_t kPrologueUShellBaseOnMessage[14] = {
    0x40, 0x55, 0x53, 0x57, 0x48, 0x8B, 0xEC, 0x48, 0x83, 0xEC, 0x70, 0x48, 0x8B, 0x02
};
constexpr std::uint8_t kPrologueUGuiCraftExecute[17] = {
    0x48, 0x89, 0x74, 0x24, 0x20, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x80, 0xB9, 0x7D, 0x2B, 0x00, 0x00, 0x00
};
constexpr std::uint8_t kPrologueHitstopTrigger[16] = {
    0x48, 0x89, 0x74, 0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kPrologueEmDamageAuth[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x48, 0x89, 0x7C, 0x24, 0x18
};
constexpr std::uint8_t kPrologueGetHmCtrlIfMain[12] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x48, 0x8B, 0xD1
};
constexpr std::uint8_t kPrologueGetPlSlave[14] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x48, 0x85, 0xC9, 0x74, 0x28
};
constexpr std::uint8_t kPrologueGetPlSlave2[14] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x48, 0x85, 0xC9, 0x74, 0x20
};
constexpr std::uint8_t kPrologueCanEvalTransitions[16] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x91, 0x90, 0x0D, 0x00, 0x00, 0x48, 0x8B, 0xD9
};
constexpr std::uint8_t kPrologueAStageFinalize[14] = {
    0x48, 0x83, 0xEC, 0x28, 0x48, 0x89, 0x5C, 0x24, 0x30, 0x48, 0x89, 0x74, 0x24, 0x40
};
constexpr std::uint8_t kPrologueALobbyFinalize[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kPrologueRequestGesture[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x56, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kPrologueRequestItem[14] = {
    0x4C, 0x8B, 0x81, 0xB0, 0x0D, 0x00, 0x00, 0x41, 0x8B, 0x80, 0x24, 0x26, 0x01, 0x00
};
constexpr std::uint8_t kPrologueSTimeKillEffects[17] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8D, 0x99, 0x90, 0x00, 0x00, 0x00
};
constexpr std::uint8_t kPrologueUPlayerResetState[19] = {
    0x48, 0x8B, 0xC4, 0x55, 0x53, 0x57, 0x41, 0x54, 0x48, 0x8D, 0x68, 0xA1, 0x48, 0x81, 0xEC, 0xE8, 0x00, 0x00, 0x00
};
constexpr std::uint8_t kPrologueUMhGuiMove[15] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x8B, 0x81, 0x04, 0x1D,
    0x00, 0x00, 0x48, 0x8B, 0xD9
};
constexpr std::uint8_t kPrologueUMhGuiMoveAfter[19] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x20, 0x55, 0x48, 0x8D,
    0x68, 0xB8, 0x48, 0x81, 0xEC, 0x40, 0x01, 0x00, 0x00
};
constexpr std::uint8_t kPrologueSMhGuiProcessRadialItem[19] = {
    0x40, 0x57, 0x48, 0x83, 0xEC, 0x50, 0x48, 0x89, 0x5C, 0x24,
    0x68, 0x48, 0x8B, 0xF9, 0x48, 0x89, 0x74, 0x24, 0x48
};
constexpr std::uint8_t kPrologueSMhGuiUpdateItemBar[16] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10,
    0x48, 0x89, 0x74, 0x24, 0x18, 0x57
};
constexpr std::uint8_t kPrologueStatusSideBarLoadStartMenu[15] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x48, 0x89, 0x68,
    0x10, 0x48, 0x89, 0x70, 0x18
};
constexpr std::uint8_t kPrologueStatusSideBarRefresh[16] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x56, 0x57, 0x41, 0x56, 0x48,
    0x83, 0xEC, 0x20, 0x48, 0x8B, 0xF9
};
constexpr std::uint8_t kProloguePouchCampHudRefreshFn[18] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x55, 0x48, 0x8D, 0x6C, 0x24,
    0xA9, 0x48, 0x81, 0xEC, 0xE0, 0x00, 0x00, 0x00
};
constexpr std::uint8_t kPrologueApplyPouchHudRefresh[20] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x41, 0x08,
    0x48, 0x8B, 0xD9, 0x48, 0x8B, 0x88, 0xC0, 0x40, 0x01, 0x00
};
constexpr std::uint8_t kPrologueRadialShortcutRefresh[14] = {
    0x48, 0x81, 0xC1, 0x60, 0x2A, 0x00, 0x00, 0x48, 0x8B, 0x01,
    0x48, 0xFF, 0x60, 0x08
};
constexpr std::uint8_t kPrologueSPlayerOnNetMemberJoin[16] = {
    0x40, 0x56, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x40,
    0x4C, 0x8B, 0xF9, 0x45, 0x8B, 0xF0
};

constexpr std::uint8_t kPrologueSMhGuiSelectAmmo[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x8B, 0xFA, 0x48, 0x8B, 0xD9
};
constexpr std::uint8_t kPrologueHudItemWinPaintAmmo[17] = {
    0x40, 0x53, 0x41, 0x54, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x50, 0x48, 0x8B, 0x81, 0x48, 0x45, 0x00, 0x00
};
constexpr std::uint8_t kPrologueShowDamageNumberRouter[24] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20,
    0x41, 0x56, 0x48, 0x81, 0xEC, 0xD0, 0x00, 0x00, 0x00
};
constexpr std::uint8_t kPrologueUPlayerConsumeItem[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x20, 0x55, 0x48, 0x83, 0xEC, 0x30, 0x8B, 0xEA, 0x48, 0x8B, 0xD9
};
constexpr std::uint8_t kPrologueModifyItemPouch[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18
};
constexpr std::uint8_t kPrologueUWp11Move[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x50
};
constexpr std::uint8_t kPrologueUWp11LateMove[16] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x81, 0xEC, 0xB0, 0x00, 0x00, 0x00, 0x48, 0x8B, 0xD9
};
constexpr std::uint8_t kPrologueUWp12UpdateScopeZoom[16] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x70, 0x8B, 0x81, 0x38, 0x28, 0x00, 0x00
};
constexpr std::uint8_t kPrologueUWpBowgunMove[14] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x89, 0x6C, 0x24, 0x38, 0x48, 0x8B, 0xD9
};
constexpr std::uint8_t kPrologueUGimmickOnMessage[19] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20, 0x55,
    0x48, 0x8D, 0xAC, 0x24, 0x10, 0xFF, 0xFF, 0xFF
};
constexpr std::uint8_t kPrologueUAnimal036UpdateAimCol[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0xF9, 0x32, 0xDB
};
constexpr std::uint8_t kPrologueUAnimal036OnMessage[16] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x02, 0x48, 0x8B, 0xD9
};
constexpr std::uint8_t kPrologueUGm000OnMessage[16] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x02, 0x48, 0x8B, 0xD9
};
constexpr std::uint8_t kPrologueUEnemyOnMessage[16] = {
    0x48, 0x89, 0x74, 0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20, 0x55,
    0x48, 0x8D, 0x6C, 0x24, 0xF0
};
constexpr std::uint8_t kPrologueUEmDetachPartsOnMessage[16] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xDA, 0x48, 0x8B, 0xF9
};
constexpr std::uint8_t kPrologueSPlayerSetAreaSlot[16] = {
    0x45, 0x33, 0xD2, 0x4C, 0x8D, 0x49, 0x50, 0x66, 0x0F, 0x1F, 0x84, 0x00, 0x00, 0x00, 0x00, 0x00
};
constexpr std::uint8_t kPrologueSendShellBreakableDmg[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x60
};
constexpr std::uint8_t kPrologueUEnemyLifeRideRequest[16] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x70, 0xF6, 0x42, 0x60, 0x01
};
constexpr std::uint8_t kPrologueCBtnMsgCancelSlot1[16] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x83, 0xB9, 0x34, 0x02, 0x00, 0x00, 0x02, 0x48, 0x8B, 0xD9
};
constexpr std::uint8_t kPrologueLifeRideClaimPacket[5] = {
    0xE8, 0x62, 0x78, 0xE4, 0xFF
};
constexpr std::uint8_t kPrologueLifeRideNotifyPacket[5] = {
    0xE8, 0x06, 0x78, 0xE4, 0xFF
};
constexpr std::uint8_t kPrologueFarcasterCompleteActor[5] = {
    0xE8, 0x07, 0xA4, 0x39, 0x00
};
constexpr std::uint8_t kPrologueShuffleBagController[5] = {
    0xE8, 0xC1, 0xAD, 0xA4, 0xFF
};
constexpr std::uint8_t kPrologueActBtnPromptController[5] = {
    0xE8, 0xB7, 0x22, 0xF6, 0xFF
};
constexpr std::uint8_t kPrologueGm005OverlapActor[5] = {
    0xE8, 0xCD, 0xDC, 0xE3, 0xFF
};
constexpr std::uint8_t kPrologueGm005OverlapHint[5] = {
    0xE8, 0xCE, 0x01, 0xDE, 0xFF
};
constexpr std::uint8_t kPrologueUGm005OnMessage[16] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xDA, 0x48, 0x8B, 0xF9
};
constexpr std::uint8_t kProloguePassiveCheck[19] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x80, 0x79, 0x78, 0x00, 0x48, 0x8B, 0xD9, 0x0F, 0x84, 0xC4, 0x00, 0x00, 0x00
};
constexpr std::uint8_t kPrologueActBtnResetRegistry[19] = {
    0x33, 0xC0, 0xC7, 0x81, 0x38, 0xAC, 0x03, 0x00, 0x00, 0x00, 0x80, 0xBF, 0x48, 0x89, 0x81, 0xC0, 0xA9, 0x03, 0x00
};
constexpr std::uint8_t kPrologueActBtnRegister[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20
};
constexpr std::uint8_t kPrologueActBtnUpdatePrompt[5] = {
    0xE8, 0xD1, 0x13, 0x2A, 0xFF
};
constexpr std::uint8_t kProloguePassiveRegistrationActor[5] = {
    0xE8, 0x7D, 0x82, 0x8E, 0x00
};
constexpr std::uint8_t kPrologueGm063IntroRead[6] = {
    0x38, 0x83, 0x10, 0x0D, 0x00, 0x00
};
constexpr std::uint8_t kPrologueGm063IntroCommit[7] = {
    0xC6, 0x83, 0x10, 0x0D, 0x00, 0x00, 0x01
};
constexpr std::uint8_t kPrologueGm063IntroReset[7] = {
    0xC6, 0x83, 0x10, 0x0D, 0x00, 0x00, 0x00
};
constexpr std::uint8_t kPrologueWedgeScore[5] = {
    0xE8, 0x6C, 0xF4, 0xFF, 0xFF
};
constexpr std::uint8_t kPrologueGimmickBroadcastRequest[5] = {
    0xE8, 0x38, 0xAB, 0x84, 0x00
};
constexpr std::uint8_t kPrologueGimmickBroadcast[17] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x56, 0x48, 0x83, 0xEC, 0x30, 0x33, 0xF6, 0x48, 0x89, 0x7C, 0x24, 0x40
};
constexpr std::uint8_t kPrologueCampFoodSit[16] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x45, 0x33, 0xC0, 0x48, 0x8B, 0x49, 0x28
};
constexpr std::uint8_t kPrologueCampFoodEat[18] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x48, 0x8B, 0x49, 0x28, 0xE8, 0xDE, 0x53, 0x07, 0x01
};
constexpr std::uint8_t kPrologueHouseBedBegin[18] = {
    0x48, 0x8B, 0xC4, 0x55, 0x56, 0x41, 0x57, 0x48, 0x8D, 0x68, 0xD8, 0x48, 0x81, 0xEC, 0x10, 0x01, 0x00, 0x00
};
constexpr std::uint8_t kPrologueHouseBedEnd[16] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x45, 0x33, 0xC0, 0x48, 0x8B, 0x49, 0x28
};
constexpr std::uint8_t kPrologueCampFoodSitActor[5] = {
    0xE8, 0x6E, 0x5D, 0xC5, 0x00
};
constexpr std::uint8_t kPrologueCampFoodEatActor[5] = {
    0xE8, 0x19, 0x5A, 0xC5, 0x00
};
constexpr std::uint8_t kPrologueCampFoodControllerActor[5] = {
    0xE8, 0xF9, 0x59, 0xC5, 0x00
};
constexpr std::uint8_t kPrologueCampFoodHint[5] = {
    0xE8, 0x83, 0x82, 0xBF, 0x00
};
constexpr std::uint8_t kPrologueHouseBedBeginActor[5] = {
    0xE8, 0x77, 0x37, 0xC5, 0x00
};
constexpr std::uint8_t kPrologueHouseBedEndActor[5] = {
    0xE8, 0xF7, 0x34, 0xC5, 0x00
};
constexpr std::uint8_t kProloguePlayerChangeWeapon[17] = {
    0x48, 0x8B, 0xC4, 0x55, 0x41, 0x54, 0x48, 0x81, 0xEC, 0x38, 0x01, 0x00, 0x00, 0x48, 0x89, 0x70, 0xE8
};
constexpr std::uint8_t kPrologueWeaponListenerActor[5] = {
    0xE8, 0x30, 0x86, 0xBE, 0xFF
};
constexpr std::uint8_t kProloguePlayerSoundEquip[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18
};
constexpr std::uint8_t kPrologueSoundEquipActor[5] = {
    0xE8, 0xEA, 0x15, 0xB0, 0xFF
};
constexpr std::uint8_t kPrologueActorSoundPublish[7] = {
    0x48, 0x8B, 0x05, 0x7F, 0xD1, 0xFC, 0x02
};
constexpr std::uint8_t kPrologueQuestSoundOverride[7] = {
    0x48, 0x8B, 0x05, 0x2F, 0xD1, 0xFC, 0x02
};
constexpr std::uint8_t kPrologueInstancingActionActor[5] = {
    0xE8, 0x31, 0x97, 0x40, 0x00
};
constexpr std::uint8_t kPrologueActInstancingPublish[7] = {
    0x48, 0x8B, 0x05, 0xCF, 0xBA, 0xA8, 0x03
};
constexpr std::uint8_t kPrologueQuestTimeAction[18] = {
    0x48, 0x8B, 0xC4, 0x57, 0x48, 0x81, 0xEC, 0xA0, 0x01, 0x00, 0x00, 0x0F, 0x28, 0x05, 0x7E, 0x4D, 0xC0, 0x01
};
constexpr std::uint8_t kPrologueQuestTimeAuthority[5] = {
    0xE8, 0x47, 0x7A, 0x3E, 0x00
};
constexpr std::uint8_t kPrologueQuestTimeLed[5] = {
    0xE8, 0x1D, 0xD1, 0xFD, 0x00
};
constexpr std::uint8_t kPrologueFishingCast[14] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0xF3, 0x0F, 0x10, 0x81, 0xF0, 0x0D, 0x00, 0x00
};
constexpr std::uint8_t kPrologueFishingRelease[16] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8D, 0x99, 0xC8, 0x0D, 0x00, 0x00, 0x48, 0x8B, 0x13
};
constexpr std::uint8_t kPrologueFishingPrepare[5] = {
    0xE8, 0x88, 0xC0, 0xA4, 0xFF
};
constexpr std::uint8_t kPrologueFishingHooked[5] = {
    0xE8, 0xEB, 0x12, 0x8F, 0x00
};
constexpr std::uint8_t kPrologueFishingBite[16] = {
    0x40, 0x56, 0x48, 0x83, 0xEC, 0x50, 0x48, 0x8B, 0xF1, 0x48, 0x8B, 0x0D, 0xD0, 0x9E, 0x2D, 0x03
};
constexpr std::uint8_t kPrologueFishingReel[16] = {
    0x40, 0x56, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0xF1, 0x48, 0x8B, 0x0D, 0x60, 0x9C, 0x2D, 0x03
};
constexpr std::uint8_t kPrologueFishingPulse[16] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x0D, 0x63, 0x16, 0x58, 0x03, 0x0F, 0xB6, 0xDA
};
constexpr std::uint8_t kPrologueFishingProfile[18] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x0F, 0x57, 0xC0, 0x0F, 0x29, 0x74, 0x24, 0x30
};
constexpr std::uint8_t kPrologueFishingActionController[5] = {
    0xE8, 0x90, 0x0F, 0x25, 0x00
};
constexpr std::uint8_t kPrologueFishingTimingPlayer[5] = {
    0xE8, 0x58, 0x54, 0x0B, 0x00
};
constexpr std::uint8_t kPrologueFishingTimingCtrl[5] = {
    0xE8, 0x4B, 0x8A, 0xF1, 0xFF
};
constexpr std::uint8_t kPrologueFishingPosePlayer[5] = {
    0xE8, 0xE0, 0x51, 0x0B, 0x00
};
constexpr std::uint8_t kPrologueFishingPoseCtrl[5] = {
    0xE8, 0xD3, 0x87, 0xF1, 0xFF
};
constexpr std::uint8_t kPrologueFishingRecoveryPlayer[5] = {
    0xE8, 0xC0, 0x4C, 0x0B, 0x00
};
constexpr std::uint8_t kPrologueFishingRecoveryCtrl[5] = {
    0xE8, 0xB3, 0x82, 0xF1, 0xFF
};
constexpr std::uint8_t kPrologueFishingRodPlayer[5] = {
    0xE8, 0x80, 0x4C, 0x0B, 0x00
};
constexpr std::uint8_t kPrologueFishingRodCtrl[5] = {
    0xE8, 0x73, 0x82, 0xF1, 0xFF
};
constexpr std::uint8_t kPrologueFishingRangePlayer[5] = {
    0xE8, 0x2C, 0x4C, 0x0B, 0x00
};
constexpr std::uint8_t kPrologueFishingRangeCtrl[5] = {
    0xE8, 0x16, 0x82, 0xF1, 0xFF
};
constexpr std::uint8_t kPrologueFishingResetPlayer[5] = {
    0xE8, 0x00, 0x4B, 0x0B, 0x00
};
constexpr std::uint8_t kPrologueFishingResetCtrl[5] = {
    0xE8, 0xF3, 0x80, 0xF1, 0xFF
};
constexpr std::uint8_t kPrologueFishingRumblePlayer[5] = {
    0xE8, 0xCB, 0x49, 0x0B, 0x00
};
constexpr std::uint8_t kPrologueFishingRumbleCtrl[5] = {
    0xE8, 0xBE, 0x7F, 0xF1, 0xFF
};
constexpr std::uint8_t kPrologueFishingProfilePlayer[5] = {
    0xE8, 0x6A, 0x49, 0x0B, 0x00
};
constexpr std::uint8_t kPrologueFishingProfileCtrl[5] = {
    0xE8, 0x5D, 0x7F, 0xF1, 0xFF
};
constexpr std::uint8_t kProloguePopPickConstruct[19] = {
    0x48, 0x8D, 0x05, 0xD1, 0x7E, 0xF6, 0x01, 0x48, 0x89, 0x01, 0x33, 0xC0, 0x48, 0x89, 0x81, 0xC8, 0x00, 0x00, 0x00
};
constexpr std::uint8_t kProloguePopPickPopulate[16] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x56, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0xF2, 0x48, 0x8B, 0xD9
};
constexpr std::uint8_t kProloguePopPickRandomCall[5] = {
    0xE8, 0xC0, 0xC4, 0x8D, 0x00
};
constexpr std::uint8_t kPrologueGatherPeek[5] = {
    0xE8, 0x34, 0xF3, 0x5E, 0xFF
};
constexpr std::uint8_t kPrologueGatherDequeue[5] = {
    0xE8, 0xD1, 0xEC, 0x5E, 0xFF
};
constexpr std::uint8_t kProloguePopPickGrant[14] = {
    0x44, 0x89, 0x44, 0x24, 0x18, 0x48, 0x89, 0x4C, 0x24, 0x08, 0x55, 0x57, 0x41, 0x54
};
constexpr std::uint8_t kPrologueCarveDequeue[5] = {
    0xE8, 0xF0, 0x3D, 0x7E, 0x00
};
constexpr std::uint8_t kPrologueEnemyCarveCommit[5] = {
    0xE8, 0x4E, 0x64, 0xE3, 0xFE
};
constexpr std::uint8_t kPrologueDetachCarveCommit[5] = {
    0xE8, 0xB5, 0x5B, 0xE7, 0xFE
};
constexpr std::uint8_t kPrologueGatherConsumeResource[5] = {
    0xE8, 0x5B, 0x03, 0x00, 0x00
};
constexpr std::uint8_t kPrologueGatherDeactivateResource[5] = {
    0xE8, 0xCE, 0x8A, 0xFF, 0xFF
};
constexpr std::uint8_t kPrologueGatherCancelRequest[7] = {
    0x83, 0xA3, 0x14, 0x0E, 0x00, 0x00, 0xEF
};
constexpr std::uint8_t kPrologueGatherCommitRequest[7] = {
    0x83, 0xA3, 0x14, 0x0E, 0x00, 0x00, 0xEF
};
constexpr std::uint8_t kPrologueGatherSetRequest[7] = {
    0x83, 0x8B, 0x14, 0x0E, 0x00, 0x00, 0x10
};
constexpr std::uint8_t kPrologueGatherStartCache[6] = {
    0x89, 0x8B, 0x04, 0x0E, 0x00, 0x00
};
constexpr std::uint8_t kPrologueGatherCommitCache[7] = {
    0x44, 0x89, 0xAE, 0x04, 0x0E, 0x00, 0x00
};
constexpr std::uint8_t kPrologueGatherCommitItem[6] = {
    0x89, 0x8E, 0x00, 0x0E, 0x00, 0x00
};
constexpr std::uint8_t kPrologueGatherCommitFlagsRead[6] = {
    0x8B, 0x89, 0x14, 0x0E, 0x00, 0x00
};
constexpr std::uint8_t kPrologueGatherCommitFlagsReadResult[6] = {
    0x8B, 0x86, 0x14, 0x0E, 0x00, 0x00
};
constexpr std::uint8_t kPrologueGatherCommitFlagsEarly[6] = {
    0x89, 0x8E, 0x14, 0x0E, 0x00, 0x00
};
constexpr std::uint8_t kPrologueGatherCommitFlagsActive[6] = {
    0x89, 0x8E, 0x14, 0x0E, 0x00, 0x00
};
constexpr std::uint8_t kPrologueGatherCommitFlagsResult[6] = {
    0x89, 0x86, 0x14, 0x0E, 0x00, 0x00
};
constexpr std::uint8_t kPrologueGatherCommitFlagsEnd[10] = {
    0x81, 0xA6, 0x14, 0x0E, 0x00, 0x00, 0xFF, 0xFD, 0xFF, 0xFF
};
constexpr std::uint8_t kProloguePassiveRegistration[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20
};
constexpr std::uint8_t kPrologueBatteryOccupant[5] = {
    0xE8, 0xE6, 0x6D, 0xB1, 0x00
};
constexpr std::uint8_t kPrologueBallistaActionActor[5] = {
    0xE8, 0xDD, 0x3F, 0x41, 0x00
};
constexpr std::uint8_t kPrologueCaptureDisplay[17] = {
    0x48, 0x89, 0x74, 0x24, 0x18, 0x55, 0x57, 0x41, 0x56, 0x48, 0x8D, 0xAC, 0x24, 0x60, 0xFF, 0xFF, 0xFF
};
constexpr std::uint8_t kPrologueCaptureClearDisplay[5] = {
    0xE8, 0xEF, 0x7B, 0x16, 0xFF
};
constexpr std::uint8_t kPrologueCaptureNetClearDisplay[5] = {
    0xE8, 0x9E, 0xA5, 0x2C, 0xFE
};
constexpr std::uint8_t kProloguePlayerSetupVisualCall[5] = {
    0xE8, 0x8E, 0x68, 0x2B, 0xFF
};
constexpr std::uint8_t kPrologueCaptureFirstController[5] = {
    0xE8, 0x1B, 0x09, 0x25, 0x00
};
constexpr std::uint8_t kPrologueCaptureSecondController[5] = {
    0xE8, 0x58, 0x05, 0x25, 0x00
};
constexpr std::uint8_t kPrologueRadialItemController[5] = {
    0xE8, 0xF4, 0xB3, 0xEB, 0xFF
};
constexpr std::uint8_t kPrologueEnemyScalarController[5] = {
    0xE8, 0x76, 0x12, 0xCF, 0xFF
};
constexpr std::uint8_t kPrologueEnemyDistanceController[5] = {
    0xE8, 0x74, 0xC2, 0xCE, 0xFF
};
constexpr std::uint8_t kPrologueItemHudController[5] = {
    0xE8, 0x59, 0x9F, 0xB7, 0xFF
};
constexpr std::uint8_t kProloguePlayerSetupController[5] = {
    0xE8, 0xCE, 0x25, 0x96, 0xFF
};
constexpr std::uint8_t kPrologueNpcModeController[5] = {
    0xE8, 0x4B, 0x29, 0xDE, 0xFF
};
constexpr std::uint8_t kProloguePopIconController[5] = {
    0xE8, 0x8E, 0x19, 0x72, 0x01
};
constexpr std::uint8_t kPrologueAreaHintController[5] = {
    0xE8, 0x77, 0xF3, 0x71, 0x01
};
constexpr std::uint8_t kPrologueCompanionViewController[5] = {
    0xE8, 0x24, 0x87, 0xE6, 0xFF
};
constexpr std::uint8_t kPrologueEnemyScalarView[5] = {
    0xE8, 0x83, 0xDC, 0xE8, 0xFF
};
constexpr std::uint8_t kPrologueEnemyDistanceView[5] = {
    0xE8, 0x81, 0x8C, 0xE8, 0xFF
};
constexpr std::uint8_t kPrologueCompanionView[5] = {
    0xE8, 0x31, 0x51, 0x00, 0x00
};
constexpr std::uint8_t kProloguePopIconView[5] = {
    0xE8, 0xA7, 0xE3, 0x8B, 0x01
};
constexpr std::uint8_t kPrologueAreaHintView[5] = {
    0xE8, 0x82, 0xBD, 0x8B, 0x01
};
constexpr std::uint8_t kPrologueItemHudView[5] = {
    0xE8, 0x64, 0x69, 0xD1, 0xFF
};
constexpr std::uint8_t kPrologueActionStartListener[5] = {
    0xE8, 0xC0, 0x9C, 0x92, 0x00
};
constexpr std::uint8_t kPrologueActionEndListener[5] = {
    0xE8, 0x4F, 0x3F, 0x92, 0x00
};
constexpr std::uint8_t kPrologueAreaBeginListener[5] = {
    0xE8, 0x87, 0x5E, 0x40, 0x00
};
constexpr std::uint8_t kPrologueAreaEndListener[5] = {
    0xE8, 0xC1, 0x5D, 0x40, 0x00
};
constexpr std::uint8_t kPrologueActionResetListener[5] = {
    0xE8, 0xB0, 0x24, 0x2B, 0x00
};
constexpr std::uint8_t kPrologueWeaponStatusListener[5] = {
    0xE8, 0xAB, 0xB4, 0xBC, 0xFF
};
constexpr std::uint8_t kPrologueBallistaActionAmmo[7] = {
    0x48, 0x8B, 0x05, 0x6E, 0x58, 0xA9, 0x03
};
constexpr std::uint8_t kPrologueBallistaReadyAmmo[7] = {
    0x48, 0x8B, 0x05, 0x3B, 0xFE, 0x49, 0x03
};
constexpr std::uint8_t kPrologueBallistaShotAmmo[7] = {
    0x48, 0x8B, 0x05, 0x0B, 0xFE, 0x49, 0x03
};
constexpr std::uint8_t kPrologueLifeRideAssign[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kPrologueLifeRideUpdate[16] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x30
};
constexpr std::uint8_t kPrologueTimelineTimeEnd[16] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x02, 0x48, 0x8B, 0xF9
};
constexpr std::uint8_t kPrologueTimelineTimeStart[15] = {
    0x40, 0x55, 0x48, 0x81, 0xEC, 0x20, 0x01, 0x00, 0x00, 0x48, 0x8B, 0xEA, 0x48, 0x8B, 0xD1
};
constexpr std::uint8_t kPrologueTimelineEvent[16] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x02, 0x48, 0x8B, 0xD9
};
constexpr std::uint8_t kPrologueTimelineCampSelectActor[5] = {
    0xE8, 0x62, 0x8B, 0x8E, 0x00
};
constexpr std::uint8_t kPrologueCampSelectionOperand[7] = {
    0x48, 0x8B, 0x05, 0xC3, 0x3C, 0xDB, 0x03
};
constexpr std::uint8_t kPrologueTimelineTimeActor[5] = {
    0xE8, 0x60, 0x88, 0x8E, 0x00
};
constexpr std::uint8_t kProloguePopIconUpdate[20] = {
    0x48, 0x89, 0x5C, 0x24, 0x20, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x48, 0x8B, 0x0D, 0x3C, 0xB0, 0xD8, 0x04
};
constexpr std::uint8_t kPrologueCaptureFirstActor[5] = {
    0xE8, 0x46, 0x72, 0xA4, 0xFF
};
constexpr std::uint8_t kPrologueCaptureSecondActor[5] = {
    0xE8, 0x7B, 0x6E, 0xA4, 0xFF
};
constexpr std::uint8_t kPrologueBallistaAction[16] = {
    0x48, 0x83, 0xEC, 0x28, 0x48, 0x8B, 0x51, 0x28, 0x48, 0x89, 0x5C, 0x24, 0x30, 0x48, 0x8B, 0xD9
};
constexpr std::uint8_t kPrologueViewedBallistaAmmoFirst[7] = {
    0x48, 0x8B, 0x05, 0x97, 0x15, 0xBB, 0x04
};
constexpr std::uint8_t kPrologueViewedBallistaAmmoSecond[7] = {
    0x48, 0x8B, 0x05, 0x0F, 0x15, 0xBB, 0x04
};
constexpr std::uint8_t kPrologueBatteryYaw[5] = {
    0xF3, 0x0F, 0x11, 0x40, 0x64
};
constexpr std::uint8_t kPrologueBatteryPitch[5] = {
    0xF3, 0x0F, 0x11, 0x48, 0x68
};
constexpr std::uint8_t kPrologueSoundWriter[6] = {
    0x89, 0x91, 0x30, 0x04, 0x00, 0x00
};
constexpr std::uint8_t kPrologueCanActorCarve[15] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x8D, 0x42, 0xFE, 0x48, 0x8B, 0xD9, 0x83, 0xF8, 0x01
};
constexpr std::uint8_t kPrologueRetireCarveResource[20] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x42, 0x40, 0x48, 0xB9, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00
};
constexpr std::uint8_t kPrologueWorldCampOperation[5] = {
    0xE8, 0xBB, 0x8B, 0x8E, 0x00
};
constexpr std::uint8_t kPrologueViewedAssistChat[5] = {
    0xE8, 0x3F, 0xFE, 0x98, 0x00
};
constexpr std::uint8_t kPrologueViewedWeaponStatus[5] = {
    0xE8, 0xD9, 0xAB, 0xA2, 0xFF
};
constexpr std::uint8_t kPrologueSActBtnMove[15] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x18, 0x57, 0x48, 0x81, 0xEC, 0xB0, 0x00, 0x00, 0x00
};
constexpr std::uint8_t kPrologueSActBtnPushCandidate[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kPrologueSActBtnHudReset[14] = {
    0x33, 0xC0, 0x48, 0xC7, 0x41, 0x20, 0x00, 0x00, 0x80, 0x3F, 0x48, 0x89, 0x41, 0x18
};
constexpr std::uint8_t kPrologueSActBtnHudSetVis[14] = {
    0x4C, 0x8B, 0x41, 0x30, 0x4D, 0x85, 0xC0, 0x74, 0x1E, 0x41, 0xF6, 0x40, 0x0C, 0x0E
};
constexpr std::uint8_t kPrologueSMhGuiActBtnCycleIcon[18] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x55, 0x48, 0x8D, 0x6C, 0x24, 0xA9, 0x48, 0x81, 0xEC, 0xF0, 0x00, 0x00, 0x00
};
constexpr std::uint8_t kPrologueSOtomoActBtnPopup[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18
};
constexpr std::uint8_t kProloguePopupCompanionCheck[5] = {0xE8, 0xBD, 0xB7, 0xFF, 0xFF};
constexpr std::uint8_t kProloguePopupCompanionUse[5] = {0xE8, 0x92, 0xB7, 0xFF, 0xFF};

constexpr std::uint8_t kPrologueSActBtnUnregister[17] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x81, 0xEC, 0x90, 0x00, 0x00, 0x00, 0x80, 0x79, 0x30, 0x00
};
constexpr std::uint8_t kPrologueSPlayerRegStickShell[14] = {
    0x48, 0x89, 0x5C, 0x24, 0x20, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57
};
constexpr std::uint8_t kPrologueUShellAskill016DodgeOnMessage[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kPrologueUWp02Move[15] = {
    0x4C, 0x8B, 0xDC, 0x57, 0x48, 0x83, 0xEC, 0x60, 0x48, 0x8B, 0x81, 0xB0, 0x09, 0x00, 0x00
};
constexpr std::uint8_t kPrologueUWp10InsectOuterMove[15] = {
    0x40, 0x57, 0x48, 0x81, 0xEC, 0x90, 0x00, 0x00, 0x00, 0x8B, 0x91, 0x48, 0x0A, 0x00, 0x00
};
constexpr std::uint8_t kPrologueUHumanClawInit[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kPrologueUHumanClawMove[14] = {
    0x40, 0x53, 0x57, 0x48, 0x83, 0xEC, 0x28, 0x48, 0x8B, 0x91, 0x30, 0x18, 0x00, 0x00
};
constexpr std::uint8_t kProloguePlMasterAimFadeCall[5] = {0xE8, 0x99, 0x02, 0x00, 0x00};
constexpr std::uint8_t kProloguePlMasterAimIsViewCall[5] = {0xE8, 0xFC, 0x8E, 0x0F, 0x00};
constexpr std::uint8_t kPrologueCameraEventEndMonsterCall[5] = {0xE8, 0xF2, 0x06, 0xF4, 0xFF};
constexpr std::uint8_t kPrologueSaveSetTutorialBit[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kPrologueUShellSetBombDetonate[14] = {
    0x40, 0x53, 0x56, 0x41, 0x55, 0x41, 0x57, 0x48, 0x81, 0xEC, 0x58, 0x01, 0x00, 0x00
};
constexpr std::uint8_t kPrologueUWp00_01Move[17] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x83, 0xB9, 0x00, 0x1D, 0x00, 0x00, 0x0A
};
constexpr std::uint8_t kPrologueUWp02_03Move[16] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0x91, 0xB0, 0x09, 0x00, 0x00, 0x48, 0x8B, 0xD9
};
constexpr std::uint8_t kPrologueUWp08Move[14] = {
    0x40, 0x57, 0x48, 0x83, 0xEC, 0x70, 0x0F, 0x29, 0x7C, 0x24, 0x40, 0x48, 0x8B, 0xF9
};
constexpr std::uint8_t kPrologueUWp04Move[16] = {
    0x48, 0x89, 0x5C, 0x24, 0x20, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x50, 0x0F, 0x29, 0x74, 0x24, 0x40
};
constexpr std::uint8_t kPrologueUWp05Move[16] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x91, 0xB0, 0x09, 0x00, 0x00, 0x48, 0x8B, 0xD9
};
constexpr std::uint8_t kPrologueUWp06Move[15] = {
    0x48, 0x8B, 0xC4, 0x53, 0x55, 0x57, 0x41, 0x55, 0x48, 0x81, 0xEC, 0xE8, 0x00, 0x00, 0x00
};
constexpr std::uint8_t kPrologueUWp07Move[16] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x70, 0x48, 0x8B, 0x81, 0xB0, 0x09, 0x00, 0x00, 0x48, 0x8B, 0xD9
};
constexpr std::uint8_t kPrologueUWp09AMove[14] = {
    0x48, 0x8B, 0xC4, 0x55, 0x57, 0x41, 0x54, 0x48, 0x8D, 0xA8, 0x58, 0xFE, 0xFF, 0xFF
};
constexpr std::uint8_t kPrologueUWp09BMove[17] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x60, 0x48, 0x8B, 0xD9, 0x4C, 0x89, 0xB4, 0x24, 0x88, 0x00, 0x00, 0x00
};
constexpr std::uint8_t kPrologueUWp10Move[15] = {
    0x48, 0x8B, 0xC4, 0x57, 0x48, 0x83, 0xEC, 0x50, 0x48, 0x89, 0x58, 0x08, 0x48, 0x8B, 0xF9
};
constexpr std::uint8_t kPrologueUWp10InsectMove[14] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x55, 0x57, 0x41, 0x57
};
constexpr std::uint8_t kPrologueSMhNetworkDispatchPacket[17] = {
    0x40, 0x57, 0x41, 0x54, 0x41, 0x55, 0x41, 0x56, 0x41, 0x57, 0x48, 0x81, 0xEC, 0x90, 0x04, 0x00, 0x00
};
constexpr std::uint8_t kProloguePlMasterSendItemPresentRequest[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18,
};
constexpr std::uint8_t kProloguePlMasterSendPacket[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18,
};
constexpr std::uint8_t kPrologueSPlayerEndStickShell[15] = {
    0x40, 0x55, 0x57, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x50, 0x48, 0x8B, 0xEA, 0x48, 0x8B, 0xF9
};
constexpr std::uint8_t kProloguePadRawDown[15] = {
    0x41, 0x8B, 0xC1, 0x4C, 0x69, 0xD0, 0xD0, 0x08, 0x00, 0x00, 0x8B, 0xC2, 0x4C, 0x03, 0xD1
};
constexpr std::uint8_t kProloguePadRawRepeat[16] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x41, 0x8B, 0xC1, 0x4C, 0x69, 0xD0, 0xD0, 0x08, 0x00, 0x00
};
constexpr std::uint8_t kProloguePadRawTrigger[19] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x41, 0x8B, 0xC1, 0x41, 0x8B, 0xD8, 0x4C, 0x69, 0xD0, 0xD0, 0x08, 0x00, 0x00
};
constexpr std::uint8_t kProloguePadRawTriggerOnly[15] = {
    0x41, 0x8B, 0xC1, 0x4C, 0x69, 0xD0, 0xD0, 0x08, 0x00, 0x00, 0x8B, 0xC2, 0x4C, 0x03, 0xD1
};
constexpr std::uint8_t kProloguePadUiDown[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18
};
constexpr std::uint8_t kProloguePadUiTrigger[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18
};
constexpr std::uint8_t kProloguePadActionDown[15] = {
    0x41, 0x8B, 0xC0, 0x4C, 0x8B, 0xC9, 0x4C, 0x69, 0xC0, 0xD0, 0x08, 0x00, 0x00, 0x85, 0xD2
};
constexpr std::uint8_t kProloguePadActionRelease[15] = {
    0x41, 0x8B, 0xC0, 0x4C, 0x8B, 0xC9, 0x4C, 0x69, 0xC0, 0xD0, 0x08, 0x00, 0x00, 0x85, 0xD2
};
constexpr std::uint8_t kProloguePadActionRepeat[15] = {
    0x41, 0x8B, 0xC0, 0x4C, 0x8B, 0xC9, 0x4C, 0x69, 0xC0, 0xD0, 0x08, 0x00, 0x00, 0x85, 0xD2
};
constexpr std::uint8_t kProloguePadActionTrigger[15] = {
    0x41, 0x8B, 0xC0, 0x4C, 0x8B, 0xC9, 0x4C, 0x69, 0xC0, 0xD0, 0x08, 0x00, 0x00, 0x85, 0xD2
};
constexpr std::uint8_t kProloguePadSetInputMask[16] = {
    0x44, 0x8B, 0xCA, 0x41, 0x8B, 0xC0, 0x48, 0x69, 0xD0, 0xD0, 0x08, 0x00, 0x00, 0x48, 0x03, 0xD1
};
constexpr std::uint8_t kProloguePadSetUiMask[16] = {
    0x8B, 0xC2, 0x48, 0x69, 0xD0, 0xD0, 0x08, 0x00, 0x00, 0x8B, 0x84, 0x0A, 0x58, 0x0E, 0x00, 0x00
};
constexpr std::uint8_t kProloguePadSetRepeat[16] = {
    0x8B, 0x44, 0x24, 0x28, 0x4C, 0x69, 0xC0, 0x1A, 0x01, 0x00, 0x00, 0x8B, 0xC2, 0x4C, 0x03, 0xC0
};
constexpr std::uint8_t kPrologueMouseActionHeld[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x0F, 0x29, 0x74, 0x24, 0x20
};
constexpr std::uint8_t kPrologueMouseRawActionTrigger[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18
};
constexpr std::uint8_t kPrologueKbActionDown[17] = {
    0x4C, 0x8B, 0x05, 0xB1, 0xEA, 0xD3, 0x04, 0x4C, 0x8B, 0xC9, 0x41, 0x8B, 0x80, 0x58, 0x0E, 0x00, 0x00
};
constexpr std::uint8_t kPrologueKbActionTrigger[17] = {
    0x4C, 0x8B, 0x05, 0x11, 0xE8, 0xD3, 0x04, 0x4C, 0x8B, 0xC9, 0x41, 0x8B, 0x80, 0x58, 0x0E, 0x00, 0x00
};
constexpr std::uint8_t kPrologueKbActionRelease[17] = {
    0x4C, 0x8B, 0x05, 0x61, 0xEA, 0xD3, 0x04, 0x4C, 0x8B, 0xC9, 0x41, 0x8B, 0x80, 0x58, 0x0E, 0x00, 0x00
};
constexpr std::uint8_t kPrologueKbActionRepeat[17] = {
    0x4C, 0x8B, 0x05, 0x11, 0xEA, 0xD3, 0x04, 0x4C, 0x8B, 0xC9, 0x41, 0x8B, 0x80, 0x58, 0x0E, 0x00, 0x00
};
constexpr std::uint8_t kPrologueKbUiDown[14] = {
    0x48, 0x8B, 0x05, 0x31, 0xEB, 0xD3, 0x04, 0xF6, 0x80, 0x68, 0x0E, 0x00, 0x00, 0x01
};
constexpr std::uint8_t kPrologueKbUiTrigger[14] = {
    0x48, 0x8B, 0x05, 0xD1, 0xE8, 0xD3, 0x04, 0xF6, 0x80, 0x68, 0x0E, 0x00, 0x00, 0x01
};
constexpr std::uint8_t kPrologueMouseRawDown[14] = {
    0x4C, 0x8B, 0x05, 0xD1, 0xB4, 0xD3, 0x04, 0x41, 0x8B, 0x80, 0x58, 0x0E, 0x00, 0x00
};
constexpr std::uint8_t kPrologueMouseRawRelease[14] = {
    0x4C, 0x8B, 0x05, 0xB1, 0xB3, 0xD3, 0x04, 0x41, 0x8B, 0x80, 0x58, 0x0E, 0x00, 0x00
};
constexpr std::uint8_t kPrologueMouseRawRepeat[14] = {
    0x4C, 0x8B, 0x05, 0xE1, 0xB2, 0xD3, 0x04, 0x41, 0x8B, 0x80, 0x58, 0x0E, 0x00, 0x00
};
constexpr std::uint8_t kPrologueMouseRawTrigger[14] = {
    0x4C, 0x8B, 0x05, 0x31, 0xB0, 0xD3, 0x04, 0x41, 0x8B, 0x80, 0x58, 0x0E, 0x00, 0x00
};
constexpr std::uint8_t kPrologueKbActionHeld[14] = {
    0x4C, 0x8B, 0x05, 0xF1, 0xEA, 0xD3, 0x04, 0x41, 0x8B, 0x80, 0x58, 0x0E, 0x00, 0x00
};
constexpr std::uint8_t kPrologueKbRawActionTrigger[18] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x44, 0x8B, 0xDA, 0x48, 0x8B, 0xD9, 0x48, 0x8B, 0x15, 0x86, 0xE8, 0xD3, 0x04
};
constexpr std::uint8_t kPrologueMouseActionDown[14] = {
    0x48, 0x83, 0xEC, 0x08, 0x4C, 0x8B, 0xC9, 0x48, 0x8B, 0x0D, 0x9A, 0xB4, 0xD3, 0x04
};
constexpr std::uint8_t kPrologueMouseActionRelease[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x4C, 0x8B, 0xC9, 0x48, 0x8B, 0x0D, 0x79, 0xB3, 0xD3, 0x04
};
constexpr std::uint8_t kPrologueMouseActionRepeat[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x4C, 0x8B, 0xC9, 0x48, 0x8B, 0x0D, 0xA9, 0xB2, 0xD3, 0x04
};
constexpr std::uint8_t kPrologueMouseActionTrigger[14] = {
    0x48, 0x83, 0xEC, 0x08, 0x4C, 0x8B, 0x05, 0xFD, 0xAF, 0xD3, 0x04, 0x4C, 0x8B, 0xC9
};
constexpr std::uint8_t kPrologueGuiPadUpdate[16] = {
    0x40, 0x57, 0x48, 0x83, 0xEC, 0x50, 0x48, 0x8B, 0xF9, 0x48, 0x8D, 0x91, 0x60, 0x1D, 0x00, 0x00
};
constexpr std::uint8_t kPrologueCameraInputUpdate[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20
};
constexpr std::uint8_t kPrologueGuiControllerInput[16] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x68, 0x20, 0x41, 0x56, 0x48, 0x81, 0xEC, 0xB0, 0x00, 0x00, 0x00
};
constexpr std::uint8_t kPrologueGuiKeyboardInput[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20
};
constexpr std::uint8_t kPrologueGuiCursorInput[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18
};
constexpr std::uint8_t kPrologueTickSubmitTickets[5] = {
    0xE8, 0x86, 0x4D, 0x00, 0x00
};
constexpr std::uint8_t kProloguePadLeftMagnitude[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kProloguePadLeftX[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kProloguePadLeftY[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kProloguePadLeftTrigger[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kProloguePadRightMagnitude[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kProloguePadRightX[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kProloguePadRightY[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kProloguePadRightTrigger[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kProloguePadRawDownFallback[16] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x41, 0x8B, 0xC1, 0x4C, 0x69, 0xD0, 0xD0, 0x08, 0x00, 0x00
};
constexpr std::uint8_t kProloguePadResetRepeat[16] = {
    0x8B, 0xC2, 0x48, 0x81, 0xC1, 0xF0, 0x11, 0x00, 0x00, 0x48, 0x69, 0xD0, 0xD0, 0x08, 0x00, 0x00
};
constexpr std::uint8_t kPrologueKeyboardMove[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kProloguePadActionHeld[16] = {
    0x44, 0x8B, 0xD2, 0x4C, 0x8B, 0xC1, 0x85, 0xD2, 0x75, 0x5E, 0x8B, 0x81, 0xAC, 0x0B, 0x00, 0x00
};
constexpr std::uint8_t kPrologueSaveSerializeSlot[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20
};
constexpr std::uint8_t kPrologueSMhPadMove[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18
};
constexpr std::uint8_t kPrologueSUserDataPackSlots[14] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0x41, 0x78
};
constexpr std::uint8_t kPrologueSMhPadRumbleB[16] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x48, 0x8B, 0xFA
};
constexpr std::uint8_t kPrologueSMhGuiNotify[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x48, 0x89, 0x7C, 0x24, 0x18
};
constexpr std::uint8_t kPrologueSMhGuiPopup[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x30
};
constexpr std::uint8_t kPrologueSMhGuiPopup2[14] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x55, 0x57, 0x41, 0x56
};
constexpr std::uint8_t kPrologueSMhGuiItemToast[16] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x81, 0xEC, 0x80, 0x01, 0x00, 0x00, 0x48, 0x8B, 0xF9
};
constexpr std::uint8_t kPrologueSMhGuiOpenStartMenu[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x48, 0x89, 0x7C, 0x24, 0x18
};
constexpr std::uint8_t kPrologueSMhGuiDisplayPopup[18] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x55, 0x48, 0x8D, 0x6C, 0x24, 0xF0, 0x48, 0x81, 0xEC, 0x10, 0x01, 0x00, 0x00
};
constexpr std::uint8_t kPrologueSScreenBlurSetA[17] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x33, 0xC0, 0xF3, 0x0F, 0x11, 0x49, 0x30, 0x48, 0x89, 0x41, 0x34
};
constexpr std::uint8_t kPrologueSScreenBlurSetB[17] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x33, 0xFF, 0xF3, 0x0F, 0x11, 0x49, 0x34
};
constexpr std::uint8_t kPrologueCFadeStart[14] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0xF3, 0x0F, 0x11, 0x49, 0x34, 0x48, 0x8B, 0xD9
};
constexpr std::uint8_t kPrologueCActDieUpdate[15] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0xD9, 0x33, 0xD2, 0x48, 0x8B, 0x49, 0x28
};
constexpr std::uint8_t kPrologueCActDieCompareFade[7] = {
    0x80, 0xB8, 0x00, 0x02, 0x00, 0x00, 0x00,
};
constexpr std::uint8_t kProloguePlMasterPostMove[16] = {
    0x48, 0x8B, 0xC4, 0x55, 0x57, 0x48, 0x8D, 0x68, 0xA1, 0x48, 0x81, 0xEC, 0xD8, 0x00, 0x00, 0x00,
};
constexpr std::uint8_t kProloguePlMasterCommandUpdate[5] = {0xE8, 0xD0, 0x27, 0x0A, 0x00};
constexpr std::uint8_t kProloguePlMasterEventMove[14] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x60, 0x48, 0x8B, 0xD9, 0xE8, 0x52, 0x6A, 0xFF, 0xFF,
};
constexpr std::uint8_t kPrologueUPlayerEventMove[20] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9,
    0x48, 0x8B, 0x0D, 0x8C, 0x55, 0xFD, 0x02,
};
constexpr std::uint8_t kPrologueEventRenderPosition[7] = {0x48, 0x8B, 0x0D, 0xB3, 0xD6, 0x02, 0x04};
constexpr std::uint8_t kPrologueEventRenderReload[7] = {0x48, 0x8B, 0x0D, 0x62, 0xD6, 0x02, 0x04};
constexpr std::uint8_t kPrologueDofFarOutput[7] = {0x48, 0x8B, 0x05, 0xB3, 0x78, 0xF1, 0x03};
constexpr std::uint8_t kPrologueDofNearOutput[7] = {0x48, 0x8B, 0x05, 0xA4, 0x78, 0xF1, 0x03};
constexpr std::uint8_t kPrologueDofFarScaleOutput[7] = {0x48, 0x8B, 0x05, 0x90, 0x78, 0xF1, 0x03};
constexpr std::uint8_t kPrologueDofNearScaleOutput[7] = {0x48, 0x8B, 0x05, 0x7C, 0x78, 0xF1, 0x03};
constexpr std::uint8_t kPrologueDofResetFarOutput[7] = {0x48, 0x8B, 0x05, 0x85, 0x25, 0x21, 0x03};
constexpr std::uint8_t kPrologueDofResetNearOutput[7] = {0x48, 0x8B, 0x05, 0x74, 0x25, 0x21, 0x03};
constexpr std::uint8_t kPrologueDofResetFarScaleOutput[7] = {0x48, 0x8B, 0x05, 0x63, 0x25, 0x21, 0x03};
constexpr std::uint8_t kPrologueDofResetNearScaleOutput[7] = {0x48, 0x8B, 0x05, 0x52, 0x25, 0x21, 0x03};
constexpr std::uint8_t kPrologueSFadeStopChannelCall[5] = {0xE8, 0x42, 0x1B, 0x54, 0xFF};
constexpr std::uint8_t kPrologueSFadeAdvanceChannelCall[5] = {0xE8, 0x18, 0x1D, 0x54, 0xFF};
constexpr std::uint8_t kPrologueUImagePlaneFilterDraw[14] = {
    0x48, 0x8B, 0xC4, 0x55, 0x53, 0x56, 0x57, 0x48, 0x8D, 0xA8, 0xE8, 0xFB, 0xFF, 0xFF,
};
constexpr std::uint8_t kPrologueCUnitFilterDrawDispatch[7] = {0x49, 0x8B, 0xC8, 0x48, 0xFF, 0x60, 0x60};
constexpr std::uint8_t kPrologueClearGuideTarget[18] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x83, 0xB9, 0xB0, 0x7D, 0x00, 0x00, 0x00
};
constexpr std::uint8_t kPrologueUGmBatteryMove[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x70
};
constexpr std::uint8_t kPrologueUGm030_008OnMessage[16] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xFA, 0x48, 0x8B, 0xD9
};
constexpr std::uint8_t kPrologueUGm030_201OnMessage[16] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x02, 0x48, 0x8B, 0xD9
};
constexpr std::uint8_t kPrologueUGm034OnMessage[16] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x02, 0x48, 0x8B, 0xD9
};
constexpr std::uint8_t kPrologueUGm174OnMessage[16] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x02, 0x48, 0x8B, 0xD9
};
constexpr std::uint8_t kPrologueSChatAutoShoutout[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x30
};
constexpr std::uint8_t kPrologueSChatShowMessage[18] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x81, 0xEC, 0xC0, 0x01, 0x00, 0x00
};
constexpr std::uint8_t kPrologueSChatWideRangeMsg[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kPrologueSChatWishlistProgress[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18
};
constexpr std::uint8_t kPrologueSaveUnlockGuildCardBit[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x57, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kPrologueSaveSetProgressBit[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18
};
constexpr std::uint8_t kPrologueSaveRecordItemFound[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kPrologueSQuestInc170F8[18] = {
    0x83, 0x79, 0x38, 0x02, 0x75, 0x11, 0x83, 0x79, 0x54, 0x02, 0x75, 0x0B, 0xFF, 0x81, 0xF8, 0x70, 0x01, 0x00
};
constexpr std::uint8_t kPrologueSQuestInc170F4[18] = {
    0x83, 0x79, 0x38, 0x02, 0x75, 0x11, 0x83, 0x79, 0x54, 0x02, 0x75, 0x0B, 0xFF, 0x81, 0xF4, 0x70, 0x01, 0x00
};
constexpr std::uint8_t kPrologueSQuestInc170F0[18] = {
    0x83, 0x79, 0x38, 0x02, 0x75, 0x11, 0x83, 0x79, 0x54, 0x02, 0x75, 0x0B, 0xFF, 0x81, 0xF0, 0x70, 0x01, 0x00
};
constexpr std::uint8_t kPrologueSQuestInc170FC[18] = {
    0x83, 0x79, 0x38, 0x02, 0x75, 0x11, 0x83, 0x79, 0x54, 0x02, 0x75, 0x0B, 0xFF, 0x81, 0xFC, 0x70, 0x01, 0x00
};
constexpr std::uint8_t kPrologueSQuestInc170EC[18] = {
    0x83, 0x79, 0x38, 0x02, 0x75, 0x11, 0x83, 0x79, 0x54, 0x02, 0x75, 0x0B, 0xFF, 0x81, 0xEC, 0x70, 0x01, 0x00
};
constexpr std::uint8_t kPrologueSQuestInc17100[18] = {
    0x83, 0x79, 0x38, 0x02, 0x75, 0x11, 0x83, 0x79, 0x54, 0x02, 0x75, 0x0B, 0xFF, 0x81, 0x00, 0x71, 0x01, 0x00
};
constexpr std::uint8_t kPrologueSQuestInc170DC[18] = {
    0x83, 0x79, 0x38, 0x02, 0x75, 0x11, 0x83, 0x79, 0x54, 0x02, 0x75, 0x0B, 0xFF, 0x81, 0xDC, 0x70, 0x01, 0x00
};
constexpr std::uint8_t kPrologueSQuestInc170E8[18] = {
    0x83, 0x79, 0x38, 0x02, 0x75, 0x11, 0x83, 0x79, 0x54, 0x02, 0x75, 0x0B, 0xFF, 0x81, 0xE8, 0x70, 0x01, 0x00
};
constexpr std::uint8_t kPrologueSQuestInc17128[15] = {
    0x83, 0x79, 0x38, 0x02, 0x75, 0x1A, 0x83, 0x79, 0x54, 0x02, 0x75, 0x14, 0x83, 0xFA, 0x04
};
constexpr std::uint8_t kPrologueSQuestInc17108[15] = {
    0x83, 0x79, 0x38, 0x02, 0x75, 0x1A, 0x83, 0x79, 0x54, 0x02, 0x75, 0x14, 0x83, 0xFA, 0x04
};
constexpr std::uint8_t kPrologueSQuestAddElapsed[19] = {
    0x83, 0x79, 0x38, 0x02, 0x75, 0x2A, 0x83, 0x79, 0x54, 0x02, 0x75, 0x24, 0x48, 0x8B, 0x05, 0xA5, 0x6C, 0x67, 0x03
};
constexpr std::uint8_t kPrologueSQuestInc170B0[16] = {
    0x83, 0x79, 0x38, 0x02, 0x75, 0x1B, 0x83, 0x79, 0x54, 0x02, 0x75, 0x15, 0x41, 0x83, 0xF8, 0x04
};
constexpr std::uint8_t kPrologueSQuestPublishStats[14] = {
    0x40, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xF9, 0xBA, 0x80, 0x00, 0x00, 0x00
};
constexpr std::uint8_t kPrologueSQuestMonsterStat1708C[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kPrologueSQuestMonsterStat170D0[14] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x83, 0x79, 0x38, 0x02
};
constexpr std::uint8_t kPrologueSQuestMonsterStat1709C[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kPrologueSQuestIncItemUsed[14] = {
    0x83, 0x79, 0x38, 0x02, 0x75, 0x11, 0x83, 0x79, 0x54, 0x02, 0x75, 0x0B, 0xFF, 0x81
};
constexpr std::uint8_t kPrologueSQuestIncStatByIdx[14] = {
    0x83, 0x79, 0x38, 0x02, 0x75, 0x19, 0x83, 0x79, 0x54, 0x02, 0x75, 0x13, 0x85, 0xD2
};
constexpr std::uint8_t kPrologueSQuestAddStatD8[14] = {
    0x83, 0x79, 0x38, 0x02, 0x75, 0x11, 0x83, 0x79, 0x54, 0x02, 0x75, 0x0B, 0x01, 0x91
};
constexpr std::uint8_t kPrologueSQuestRecordMount[14] = {
    0x83, 0x79, 0x38, 0x02, 0x75, 0x11, 0x83, 0x79, 0x54, 0x02, 0x75, 0x0B, 0xFF, 0x81
};
constexpr std::uint8_t kPrologueSQuestIncStatE0[14] = {
    0x83, 0x79, 0x38, 0x02, 0x75, 0x11, 0x83, 0x79, 0x54, 0x02, 0x75, 0x0B, 0xFF, 0x81
};
constexpr std::uint8_t kPrologueYokuryuWarpOnEnter[14] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x7C, 0x24, 0x10, 0x55, 0x48, 0x8B, 0xEC
};
constexpr std::uint8_t kPrologueCmdCtrlCalcStickDir[19] = {
    0x4C, 0x8B, 0xDC, 0x49, 0x89, 0x7B, 0x18, 0x55, 0x49, 0x8D, 0x6B, 0xE8, 0x48, 0x81, 0xEC, 0x10, 0x01, 0x00, 0x00
};
constexpr std::uint8_t kPrologueModoridamaUpdate[15] = {
    0x40, 0x55, 0x53, 0x48, 0x8D, 0x6C, 0x24, 0xB8, 0x48, 0x81, 0xEC, 0x48, 0x01, 0x00, 0x00
};
constexpr std::uint8_t kPrologueSUserDataGetSave[14] = {
    0x48, 0x63, 0x81, 0xA0, 0x00, 0x00, 0x00, 0x48, 0x69, 0xC0, 0x00, 0xCC, 0x26, 0x00
};
constexpr std::uint8_t kPrologueUAiEmSetTargetCombatState[15] = {
    0x40, 0x55, 0x56, 0x57, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x41, 0x8B, 0xF8
};
constexpr std::uint8_t kPrologueActGestureOnEval[17] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x41, 0x28,
    0x48, 0x8B, 0xD9, 0xC6, 0x41, 0x35, 0x00
};
constexpr std::uint8_t kPrologueActPoseOnEval[17] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20,
    0x48, 0x8B, 0x51, 0x28, 0x48, 0x8B, 0xD9
};
constexpr std::uint8_t kPrologueCCamShakeMgrStop[14] = {
    0x8B, 0xC2, 0x48, 0x83, 0xC1, 0x10, 0x48, 0x8D, 0x14, 0x40, 0x48, 0xC1, 0xE2, 0x07
};
constexpr std::uint8_t kProloguePlCamCtrlSub99B50[17] = {
    0x4C, 0x8B, 0xDC, 0x55, 0x41, 0x56, 0x49, 0x8D, 0x6B, 0xB8, 0x48, 0x81, 0xEC, 0x38, 0x01, 0x00, 0x00
};
constexpr std::uint8_t kProloguePlCamCtrlMove[16] = {
    0x4C, 0x8B, 0xDC, 0x55, 0x56, 0x49, 0x8D, 0x6B, 0xB8, 0x48, 0x81, 0xEC, 0x38, 0x01, 0x00, 0x00
};
constexpr std::uint8_t kProloguePlCamCtrlUpdateAutoTarget[18] = {
    0x40, 0x55, 0x56, 0x48, 0x8D, 0xAC, 0x24, 0xE8, 0xFE, 0xFF, 0xFF, 0x48, 0x81, 0xEC, 0x18, 0x02, 0x00, 0x00
};
constexpr std::uint8_t kProloguePlCamCtrlReadMouseDelta[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x50
};
constexpr std::uint8_t kProloguePlCamCtrlUpdateRenderDof[16] = {
    0x40, 0x55, 0x53, 0x57, 0x48, 0x8D, 0x6C, 0x24, 0xB9, 0x48, 0x81, 0xEC, 0xD0, 0x00, 0x00, 0x00
};
constexpr std::uint8_t kPrologueSMhCamClearAllShakes[15] = {
    0x40, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x80, 0x79, 0x30, 0x00, 0x48, 0x89, 0x5C, 0x24, 0x30
};
constexpr std::uint8_t kPrologueSMhCamAddShake[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x56, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kPrologueCpObjCollGetCollNode[19] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x8B, 0xC2, 0x48, 0x8D, 0x1C, 0xC1, 0x48, 0x8B, 0x8B, 0xD0, 0x00, 0x00, 0x00
};
constexpr std::uint8_t kPrologueUMhCameraMove[15] = {
    0x40, 0x53, 0x48, 0x81, 0xEC, 0x80, 0x00, 0x00, 0x00, 0x8B, 0x81, 0xB0, 0x17, 0x00, 0x00
};
constexpr std::uint8_t kPrologueCmdRStickSetKbAxes[16] = {
    0xF3, 0x0F, 0x10, 0x15, 0xF8, 0x1B, 0xC2, 0x01, 0x45, 0x84, 0xC0, 0x74, 0x05, 0x0F, 0x28, 0xCA
};
constexpr std::uint8_t kPrologueSQuestIncStatAction[15] = {
    0x83, 0x79, 0x38, 0x02, 0x75, 0x1A, 0x83, 0x79, 0x54, 0x02, 0x75, 0x14, 0x83, 0xFA, 0x04
};
constexpr std::uint8_t kPrologueSMhTelemetryRecord[14] = {
    0x4C, 0x8B, 0xC1, 0x3B, 0x51, 0x48, 0x73, 0x53, 0x8B, 0xD2, 0x48, 0xC1, 0xE2, 0x05
};
constexpr std::uint8_t kPrologueLedRecordArgument[14] = {
    0x4C, 0x8B, 0xC9, 0x3B, 0x51, 0x48, 0x73, 0x55, 0x8B, 0xD2, 0x48, 0xC1, 0xE2, 0x05,
};
constexpr std::uint8_t kPrologueLedSubmit[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18,
};

constexpr std::uint8_t kPrologueSPlayerNotifyHitA[17] = {
    0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8D, 0xB9, 0x28, 0xB8, 0x00, 0x00
};
constexpr std::uint8_t kPrologueSPlayerNotifyHitB[17] = {
    0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8D, 0xB9, 0xC8, 0xBC, 0x00, 0x00
};
constexpr std::uint8_t kPrologueSQuestAddMonsterDamage[15] = {
    0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x20
};

constexpr std::uint8_t kPrologueUAiEmBroadcastCombatState[17] = {
    0x89, 0x54, 0x24, 0x10, 0x48, 0x89, 0x4C, 0x24, 0x08, 0x53, 0x57, 0x41, 0x54, 0x48, 0x83, 0xEC, 0x70
};
constexpr std::uint8_t kPrologueUAiEmNotifyAlertState[16] = {
    0x48, 0x89, 0x74, 0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kProloguePlMasterPhase2CamAndFilter[16] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x48, 0x81, 0xC1, 0x10, 0x14, 0x00, 0x00
};

constexpr std::uint8_t kPrologueWideRangeParamsCall[5] = {
    0xE8, 0x71, 0x7B, 0x80, 0x00
};
constexpr std::uint8_t kPrologueCatEntrust[16] = {
    0x40, 0x56, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0xF1, 0xC6, 0x81, 0x79, 0x4C, 0x00, 0x00, 0x00
};
constexpr std::uint8_t kPrologueUAiEmConsumeCombatState[14] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0xD9, 0xE8, 0xC2, 0xDB, 0xFE, 0xFF
};
constexpr std::uint8_t kPrologueUAiEmDetachParent[18] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x48, 0x83, 0xC1, 0x70, 0xE8, 0xDE, 0x29, 0x68, 0x00
};
constexpr std::uint8_t kPrologueUAiEmDestructor[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kPrologueCombatStatePacketCall[5] = {
    0xE8, 0xA3, 0x98, 0xF5, 0xFF
};
constexpr std::uint8_t kPrologueMonsterNotice[14] = {
    0x48, 0x85, 0xD2, 0x0F, 0x84, 0x16, 0x02, 0x00, 0x00, 0x48, 0x89, 0x5C, 0x24, 0x10
};
constexpr std::uint8_t kPrologueQuestExitCall[7] = {
    0x41, 0xFF, 0x90, 0xA0, 0x00, 0x00, 0x00
};

HookArena g_arena;

InlineHook g_hk_splayer_tick;
InlineHook g_hk_splayer_get_main_player;
InlineHook g_hk_is_main_player;
InlineHook g_hk_splayer_set_area_slot;
InlineHook g_hk_uplayer_init;
InlineHook g_hk_uplayer_move;
InlineHook g_hk_uplayer_late_move;
InlineHook g_hk_uplayer_on_message;
InlineHook g_hk_cunit_exec_move_phase2;
InlineHook g_hk_ushell_base_on_message;
InlineHook g_hk_show_damage_number_router;
InlineHook g_hk_hud_item_win_paint_ammo;
InlineHook g_hk_ugui_craft_execute;
InlineHook g_hk_hitstop;
InlineHook g_hk_em_dmg_auth;
InlineHook g_hk_send_shell_breakable_dmg;
InlineHook g_hk_get_hm_ctrl;
InlineHook g_hk_get_pl_slave;
InlineHook g_hk_get_pl_slave2;
InlineHook g_hk_can_eval_trans;
InlineHook g_hk_stage_finalize;
InlineHook g_hk_lobby_finalize;
InlineHook g_hk_request_gesture;
InlineHook g_hk_request_item;
InlineHook g_hk_stime_kill;
InlineHook g_hk_uplayer_reset_state;
InlineHook g_hk_smhgui_select_ammo;
InlineHook g_hk_wide_range_params;
InlineHook g_hk_cat_entrust;
InlineHook g_hk_uaiem_consume;
InlineHook g_hk_uaiem_detach;
InlineHook g_hk_uaiem_destructor;
InlineHook g_hk_combat_state_packet;
InlineHook g_hk_monster_notice;
InlineHook g_hk_quest_exit_immediate_return;
InlineHook g_hk_quest_exit_return;
InlineHook g_hk_quest_exit_fail;
InlineHook g_hk_quest_exit_abandon;
InlineHook g_hk_quest_exit_update;
InlineHook g_hk_uplayer_consume_item;
InlineHook g_hk_modify_item_pouch;
InlineHook g_hk_pouch_camp_hud_refresh;
InlineHook g_hk_uwp11_move;
InlineHook g_hk_uwp11_late_move;
InlineHook g_hk_uwp12_update_scope_zoom;
InlineHook g_hk_uwp_bowgun_move;
InlineHook g_hk_ugimmick_on_message;
InlineHook g_hk_uanimal036_update_aim_col;
InlineHook g_hk_uanimal036_on_message;
InlineHook g_hk_ugm000_on_message;
InlineHook g_hk_uenemy_on_message;
InlineHook g_hk_uem_detach_parts_on_message;
InlineHook g_hk_uenemy_life_ride_request;
InlineHook g_hk_cbtnmsg_cancel_slot1;
InlineHook g_hk_sactbtn_unregister;
InlineHook g_hk_life_ride_claim_packet;
InlineHook g_hk_life_ride_notify_packet;
InlineHook g_hk_farcaster_complete_actor;
InlineHook g_hk_shuffle_bag_controller;
InlineHook g_hk_actbtn_prompt_controller;
InlineHook g_hk_gm005_overlap_actor;
InlineHook g_hk_gm005_overlap_hint;
InlineHook g_hk_ugm005_on_message;
InlineHook g_hk_passive_check;
InlineHook g_hk_actbtn_reset_registry;
InlineHook g_hk_actbtn_register;
InlineHook g_hk_actbtn_update_prompt;
InlineHook g_hk_passive_registration_actor;
InlineHook g_hk_gm063_intro_read;
InlineHook g_hk_gm063_intro_commit;
InlineHook g_hk_gm063_intro_reset;
InlineHook g_hk_wedge_score;
InlineHook g_hk_gimmick_broadcast_request;
InlineHook g_hk_gimmick_broadcast;
InlineHook g_hk_camp_food_sit;
InlineHook g_hk_camp_food_eat;
InlineHook g_hk_house_bed_begin;
InlineHook g_hk_house_bed_end;
InlineHook g_hk_camp_food_sit_actor;
InlineHook g_hk_camp_food_eat_actor;
InlineHook g_hk_camp_food_controller_actor;
InlineHook g_hk_camp_food_hint;
InlineHook g_hk_house_bed_begin_actor;
InlineHook g_hk_house_bed_end_actor;
InlineHook g_hk_change_weapon;
InlineHook g_hk_weapon_listener_actor;
InlineHook g_hk_player_sound_equip;
InlineHook g_hk_sound_equip_actor;
InlineHook g_hk_actor_sound_publish;
InlineHook g_hk_quest_sound_override;
InlineHook g_hk_instancing_action_actor;
InlineHook g_hk_act_instancing_publish;
InlineHook g_hk_quest_time_action;
InlineHook g_hk_quest_time_authority;
InlineHook g_hk_quest_time_led;
InlineHook g_hk_fishing_cast;
InlineHook g_hk_fishing_release;
InlineHook g_hk_fishing_prepare;
InlineHook g_hk_fishing_hooked;
InlineHook g_hk_fishing_bite;
InlineHook g_hk_fishing_reel;
InlineHook g_hk_fishing_pulse;
InlineHook g_hk_fishing_profile;
InlineHook g_hk_fishing_action_controller;
InlineHook g_hk_fishing_timing_player;
InlineHook g_hk_fishing_timing_ctrl;
InlineHook g_hk_fishing_pose_player;
InlineHook g_hk_fishing_pose_ctrl;
InlineHook g_hk_fishing_recovery_player;
InlineHook g_hk_fishing_recovery_ctrl;
InlineHook g_hk_fishing_rod_player;
InlineHook g_hk_fishing_rod_ctrl;
InlineHook g_hk_fishing_range_player;
InlineHook g_hk_fishing_range_ctrl;
InlineHook g_hk_fishing_reset_player;
InlineHook g_hk_fishing_reset_ctrl;
InlineHook g_hk_fishing_rumble_player;
InlineHook g_hk_fishing_rumble_ctrl;
InlineHook g_hk_fishing_profile_player;
InlineHook g_hk_fishing_profile_ctrl;
InlineHook g_hk_pop_pick_construct;
InlineHook g_hk_pop_pick_populate;
InlineHook g_hk_pop_pick_random_call;
InlineHook g_hk_pop_pick_quest_credit;
InlineHook g_hk_pop_pick_pouch_full_swap;
InlineHook g_hk_bounty_advance;
InlineHook g_hk_carve_guiding_lands_lure;
InlineHook g_hk_gather_peek;
InlineHook g_hk_gather_dequeue;
InlineHook g_hk_pop_pick_grant;
InlineHook g_hk_carve_dequeue;
InlineHook g_hk_enemy_carve_commit;
InlineHook g_hk_detach_carve_commit;
InlineHook g_hk_gather_consume_resource;
InlineHook g_hk_gather_deactivate_resource;
InlineHook g_hk_gather_cancel_request;
InlineHook g_hk_gather_commit_request;
InlineHook g_hk_gather_set_request;
InlineHook g_hk_gather_start_cache;
InlineHook g_hk_gather_commit_cache;
InlineHook g_hk_gather_commit_item;
InlineHook g_hk_gather_commit_flags_read;
InlineHook g_hk_gather_commit_flags_read_result;
InlineHook g_hk_gather_commit_flags_early;
InlineHook g_hk_gather_commit_flags_active;
InlineHook g_hk_gather_commit_flags_result;
InlineHook g_hk_gather_commit_flags_end;
InlineHook g_hk_passive_registration;
InlineHook g_hk_battery_occupant;
InlineHook g_hk_ballista_action_actor;
InlineHook g_hk_capture_display;
InlineHook g_hk_capture_clear_display;
InlineHook g_hk_capture_net_clear_display;
InlineHook g_hk_player_setup_visual_call;
InlineHook g_hk_capture_first_controller;
InlineHook g_hk_capture_second_controller;
InlineHook g_hk_radial_item_controller;
InlineHook g_hk_enemy_scalar_controller;
InlineHook g_hk_enemy_distance_controller;
InlineHook g_hk_item_hud_controller;
InlineHook g_hk_player_setup_controller;
InlineHook g_hk_npc_mode_controller;
InlineHook g_hk_npc_service_unlock_save;
InlineHook g_hk_pop_icon_controller;
InlineHook g_hk_area_hint_controller;
InlineHook g_hk_companion_view_controller;
InlineHook g_hk_enemy_scalar_view;
InlineHook g_hk_enemy_distance_view;
InlineHook g_hk_companion_view;
InlineHook g_hk_pop_icon_view;
InlineHook g_hk_area_hint_view;
InlineHook g_hk_item_hud_view;
InlineHook g_hk_action_start_listener;
InlineHook g_hk_action_end_listener;
InlineHook g_hk_area_begin_listener;
InlineHook g_hk_area_end_listener;
InlineHook g_hk_action_reset_listener;
InlineHook g_hk_weapon_status_listener;
InlineHook g_hk_ballista_action_ammo;
InlineHook g_hk_ballista_ready_ammo;
InlineHook g_hk_ballista_shot_ammo;
InlineHook g_hk_life_ride_assign;
InlineHook g_hk_life_ride_update;
InlineHook g_hk_timeline_time_end;
InlineHook g_hk_timeline_time_start;
InlineHook g_hk_timeline_event;
InlineHook g_hk_timeline_camp_select_actor;
InlineHook g_hk_camp_selection_operand;
InlineHook g_hk_timeline_time_actor;
InlineHook g_hk_pop_icon_update;
InlineHook g_hk_capture_first_actor;
InlineHook g_hk_capture_second_actor;
InlineHook g_hk_ballista_action;
InlineHook g_hk_viewed_ballista_ammo_first;
InlineHook g_hk_viewed_ballista_ammo_second;
InlineHook g_hk_battery_yaw;
InlineHook g_hk_battery_pitch;
InlineHook g_hk_sound_writer;
InlineHook g_hk_can_carve;
InlineHook g_hk_retire_carve_resource;
InlineHook g_hk_world_camp_operation;
InlineHook g_hk_viewed_assist_chat;
InlineHook g_hk_viewed_weapon_status;
InlineHook g_hk_gui_transition_copy;
InlineHook g_hk_transition_action;
InlineHook g_hk_gui_transition_queue_default;
InlineHook g_hk_gui_transition_queue_alternate;
InlineHook g_hk_gui_transition_open;
InlineHook g_hk_weapon_init_owner;
InlineHook g_hk_gimmick_collision_receiver;
InlineHook g_hk_monster_hit_counter_authority;
InlineHook g_hk_monster_hit_transport;
InlineHook g_hk_float_shell_timer_controller;
InlineHook g_hk_weapon_motion_owner;
InlineHook g_hk_weapon_motion_actor;
InlineHook g_hk_player_parts_scene;
InlineHook g_hk_secondary_parts_scene;
InlineHook g_hk_wp00_message;
InlineHook g_hk_wp01_message;
InlineHook g_hk_wp02_message;
InlineHook g_hk_wp03_message;
InlineHook g_hk_wp04_message;
InlineHook g_hk_shared_weapon_message;
InlineHook g_hk_wp06_message;
InlineHook g_hk_wp08_message;
InlineHook g_hk_wp09_message;
InlineHook g_hk_wp10_message;
InlineHook g_hk_bowgun_message;
InlineHook g_hk_arrow_message;
InlineHook g_hk_slinger_message;
InlineHook g_hk_gunlance_shell_message;
InlineHook g_hk_kinsect_dust_message;
InlineHook g_hk_wide_range_item_prompt;
InlineHook g_hk_wide_range_item_result;
InlineHook g_hk_wide_range_item_stat;
InlineHook g_hk_timeline_companion_flag;
InlineHook g_hk_scope_mouse_wheel_read;
InlineHook g_hk_scope_mouse_wheel_scale;
InlineHook g_hk_wide_range_item_actor;
InlineHook g_hk_timeline_stage_transaction;
InlineHook g_hk_timeline_companion_event;
InlineHook g_hk_timeline_companion_flags;
InlineHook g_hk_siege_area_release;
InlineHook g_hk_siege_area_enter;
InlineHook g_hk_stage_actor_update;
InlineHook g_hk_local_action_state;
InlineHook g_hk_siege_area_read;
InlineHook g_hk_actor_cleanup;
InlineHook g_hk_companion_dismiss;
InlineHook g_hk_actor_geometry;
InlineHook g_hk_stage_area_release;
InlineHook g_hk_music_stop_view;
InlineHook g_hk_music_fourth_view;
InlineHook g_hk_music_third_view;
InlineHook g_hk_music_second_view;
InlineHook g_hk_music_first_view;
InlineHook g_hk_stage_item_action;
InlineHook g_hk_companion_progress;
InlineHook g_hk_transition_queue_actor;
InlineHook g_hk_stage_quest_flag;
InlineHook g_hk_companion_exit;
InlineHook g_hk_player_collision_init_actor;
InlineHook g_hk_player_part_init_actor;
InlineHook g_hk_player_expiry_actor;
InlineHook g_hk_player_suppress_actor;
InlineHook g_hk_player_stage_state_actor;
InlineHook g_hk_hit_effect_view;
InlineHook g_hk_claw_scene_view;
InlineHook g_hk_controller_value_view;
InlineHook g_hk_death_update_input;
InlineHook g_hk_death_update_fade;
InlineHook g_hk_death_end_input;
InlineHook g_hk_death_end_fade;
InlineHook g_hk_health_notification_view;
InlineHook g_hk_player_unit_scene_view;
InlineHook g_hk_player_secondary_scene_view;
InlineHook g_hk_shell_hit_view;
InlineHook g_hk_weapon_scene_view;
InlineHook g_hk_weapon_child_scene_view;
InlineHook g_hk_kinsect_scene_view;
InlineHook g_hk_effect_view_actor;
InlineHook g_hk_camera_effect_view_actor;
InlineHook g_hk_effect_hit_actor;
InlineHook g_hk_lighting_effect_controller;
InlineHook g_hk_lighting_reset_controller;
InlineHook g_hk_music_action_lighting_controller;
InlineHook g_hk_respawn_lighting_controller;
InlineHook g_hk_player_init_lighting_controller;
InlineHook g_hk_float_shell_recipient;
InlineHook g_hk_float_shell_source_controller;
InlineHook g_hk_arrow_deferred_source;
InlineHook g_hk_slinger_deferred_source;
InlineHook g_hk_quest_exit_camera_actor;
InlineHook g_hk_quest_exit_camera_controller;
InlineHook g_hk_monster_search_target;
InlineHook g_hk_reset_camera_actor;
InlineHook g_hk_player_build_controller;
InlineHook g_hk_player_initial_reset;
InlineHook g_hk_player_respawn_actor;
InlineHook g_hk_controller_post_command_actor;
InlineHook g_hk_player_init_world_lighting;
InlineHook g_hk_stage_camera_world_actor;
InlineHook g_hk_stage_camera_world_participant;
InlineHook g_hk_player_phase_two_controller;
InlineHook g_hk_player_cleanup_controller;
InlineHook g_hk_wide_range_recipient_controller;
InlineHook g_hk_player_death_controller;
InlineHook g_hk_hud_status_controller;
InlineHook g_hk_hud_selection_controller;
InlineHook g_hk_siege_area_commit;
InlineHook g_hk_actor_camera_geometry;
InlineHook g_hk_float_shell_grant;
InlineHook g_hk_renderer_view_controller1b19a30;
InlineHook g_hk_renderer_view_controller1b19b40;
InlineHook g_hk_renderer_view_controller1b19c60;
InlineHook g_hk_renderer_view_controller1b19d00;
InlineHook g_hk_renderer_view_controller1b19da0;
InlineHook g_hk_quest_exit_receiver1;
InlineHook g_hk_quest_exit_receiver2;
InlineHook g_hk_quest_exit_receiver3;
InlineHook g_hk_quest_exit_receiver4;
InlineHook g_hk_quest_exit_receiver5;
InlineHook g_hk_human_unit_phase_two;
InlineHook g_hk_human_unit_phase_three;
InlineHook g_hk_shell_phase_two;
InlineHook g_hk_shell_phase_three;
InlineHook g_hk_main_weapon_init;
InlineHook g_hk_weapon_scene_move;
InlineHook g_hk_heavy_bowgun_move;
InlineHook g_hk_light_bowgun_move;
InlineHook g_hk_arrow_hit_reaction;
InlineHook g_hk_slinger_hit_reaction;
InlineHook g_hk_float_shell_move;
InlineHook g_hk_claw_message;
InlineHook g_hk_kinsect_message;
InlineHook g_hk_monster_collision_message;
InlineHook g_hk_gimmick_collision_message;
InlineHook g_hk_shell_breakable_message;
InlineHook g_hk_wind_collision_message;
InlineHook g_hk_hot_wind_collision_message;
InlineHook g_hk_hot_wind_laser_message;
InlineHook g_hk_dragon_energy_message;
InlineHook g_hk_float_shell_message;
InlineHook g_hk_monster_hit_counter;
InlineHook g_hk_monster_hit_reaction;
InlineHook g_hk_gunlance_collision_query;
InlineHook g_hk_gunlance_collision_update;
InlineHook g_hk_arrow_closure_clone;
InlineHook g_hk_slinger_closure_clone;
InlineHook g_hk_shell_closure_invoke;
InlineHook g_hk_death_end_action;
InlineHook g_hk_companion_dismiss_action;
InlineHook g_hk_companion_exit_action;
InlineHook g_hk_companion_progress_action;
InlineHook g_hk_siege_area_action;
InlineHook g_hk_stage_music_action;
InlineHook g_hk_actor_cleanup_action;
InlineHook g_hk_actor_geometry_update;
InlineHook g_hk_death_end_fade_completion;
InlineHook g_hk_actor_cleanup_scene_flag;
InlineHook g_hk_scene_set_weapon_mode;
InlineHook g_hk_scene_update_weapon_mode;
InlineHook g_hk_scene_copy_weapon;
InlineHook g_hk_scene_copy_player;
InlineHook g_hk_scene_copy_player_fields;
InlineHook g_hk_sactbtn_move;
InlineHook g_hk_sactbtn_push_candidate;
InlineHook g_hk_sactbtn_hud_reset;
InlineHook g_hk_sactbtn_hud_set_vis;
InlineHook g_hk_smhgui_actbtn_cycle_icon;
InlineHook g_hk_sotomo_actbtn_popup;
InlineHook g_hk_splayer_reg_stick_shell;
InlineHook g_hk_save_set_tutorial_bit;
InlineHook g_hk_ushell_setbomb_detonate;
InlineHook g_hk_uwp00_01_move;
InlineHook g_hk_uwp02_03_move;
InlineHook g_hk_uwp02_move;
InlineHook g_hk_uwp10_insect_outer_move;
InlineHook g_hk_uhuman_claw_init;
InlineHook g_hk_uhuman_claw_move;
InlineHook g_hk_ushell_dodge_on_message;
InlineHook g_hk_plmaster_aim_fade_call;
InlineHook g_hk_plmaster_aim_is_view_call;
InlineHook g_hk_camera_event_end_monster_call;
InlineHook g_hk_uwp08_move;
InlineHook g_hk_uwp04_move;
InlineHook g_hk_uwp05_move;
InlineHook g_hk_uwp06_move;
InlineHook g_hk_uwp07_move;
InlineHook g_hk_uwp09a_move;
InlineHook g_hk_uwp09b_move;
InlineHook g_hk_uwp10_move;
InlineHook g_hk_uwp10_insect_move;
InlineHook g_hk_smhnetwork_dispatch_packet;
InlineHook g_hk_plmaster_send_item_present_request;
InlineHook g_hk_plmaster_send_packet;
InlineHook g_hk_splayer_end_stick_shell;
InlineHook g_hk_gunlance_shot_message;
InlineHook g_hk_gunlance_stake_spawn;
InlineHook g_hk_float_shell_slot_first;
InlineHook g_hk_float_shell_slot_second;
InlineHook g_hk_uplayer_start_gradual_heal;
InlineHook g_hk_uplayer_cancel_gradual_heal;
InlineHook g_hk_horn_dequeue_songs;
InlineHook g_hk_horn_recital_self_vfx;
InlineHook g_hk_bow_weapon_init;
InlineHook g_hk_bowgun_weapon_init;
InlineHook g_hk_hunting_horn_late_move;
InlineHook g_hk_gunlance_shell_phase_two;
InlineHook g_hk_gunner_shell_phase_two;
InlineHook g_hk_wyvernblast_shot_hit;
InlineHook g_hk_kinsect_marking_hit;
InlineHook g_hk_capture_net_hit;
InlineHook g_hk_arrow_create_hit_shell;
InlineHook g_hk_slinger_create_hit_shell;
InlineHook g_hk_slinger_check_hit;
InlineHook g_hk_long_sword_counter_shell_message;
InlineHook g_hk_scheduler_player_addon_apply;
InlineHook g_hk_pad_raw_down;
InlineHook g_hk_pad_raw_repeat;
InlineHook g_hk_pad_raw_trigger;
InlineHook g_hk_pad_raw_trigger_only;
InlineHook g_hk_pad_ui_down;
InlineHook g_hk_pad_ui_trigger;
InlineHook g_hk_pad_action_down;
InlineHook g_hk_pad_action_release;
InlineHook g_hk_pad_action_repeat;
InlineHook g_hk_pad_action_trigger;
InlineHook g_hk_pad_set_input_mask;
InlineHook g_hk_pad_set_ui_mask;
InlineHook g_hk_pad_set_repeat;
InlineHook g_hk_mouse_action_held;
InlineHook g_hk_mouse_raw_action_trigger;
InlineHook g_hk_kb_action_down;
InlineHook g_hk_kb_action_trigger;
InlineHook g_hk_kb_action_release;
InlineHook g_hk_kb_action_repeat;
InlineHook g_hk_kb_ui_down;
InlineHook g_hk_kb_ui_trigger;
InlineHook g_hk_mouse_raw_down;
InlineHook g_hk_mouse_raw_release;
InlineHook g_hk_mouse_raw_repeat;
InlineHook g_hk_mouse_raw_trigger;
InlineHook g_hk_kb_action_held;
InlineHook g_hk_kb_raw_action_trigger;
InlineHook g_hk_mouse_action_down;
InlineHook g_hk_mouse_action_release;
InlineHook g_hk_mouse_action_repeat;
InlineHook g_hk_mouse_action_trigger;
InlineHook g_hk_gui_pad_update;
InlineHook g_hk_camera_input_update;
InlineHook g_hk_gui_controller_input;
InlineHook g_hk_gui_keyboard_input;
InlineHook g_hk_gui_cursor_input;
InlineHook g_hk_tick_submit_tickets;
InlineHook g_hk_pad_left_magnitude;
InlineHook g_hk_pad_left_x;
InlineHook g_hk_pad_left_y;
InlineHook g_hk_pad_left_trigger;
InlineHook g_hk_pad_right_magnitude;
InlineHook g_hk_pad_right_x;
InlineHook g_hk_pad_right_y;
InlineHook g_hk_pad_right_trigger;
InlineHook g_hk_pad_raw_down_fallback;
InlineHook g_hk_pad_reset_repeat;
InlineHook g_hk_keyboard_move;
InlineHook g_hk_pad_action_held;
InlineHook g_hk_save_serialize_slot;
InlineHook g_hk_smhpad_move;
InlineHook g_hk_suserdata_pack_slots;
InlineHook g_hk_smhpad_rumble_b;
InlineHook g_hk_smhgui_notify;
InlineHook g_hk_smhgui_popup;
InlineHook g_hk_smhgui_popup2;
InlineHook g_hk_smhgui_item_toast;
InlineHook g_hk_smhgui_open_start_menu;
InlineHook g_hk_smhgui_display_popup;
InlineHook g_hk_sscreenblur_set_a;
InlineHook g_hk_sscreenblur_set_b;
InlineHook g_hk_cfade_start;
InlineHook g_hk_cact_die_update;
InlineHook g_hk_cact_die_compare_fade;
InlineHook g_hk_pl_master_pre_move;
FnVoidPtr_t g_orig_pl_master_pre_move = nullptr;
InlineHook g_hk_player_respawn;
FnVoidPtr_t g_orig_player_respawn = nullptr;
InlineHook g_hk_player_controller_cleanup;
FnVoidPtr_t g_orig_player_controller_cleanup = nullptr;
InlineHook g_hk_player_render_fade;
InlineHook g_hk_copy_hud_notification;
InlineHook g_hk_receive_hud_notification;
InlineHook g_hk_hud_event_code;
InlineHook g_hk_camera_event_participant;
InlineHook g_hk_respawn_audio_event;
InlineHook g_hk_respawn_audio_transition;
InlineHook g_hk_pre_move_render_origin;
InlineHook g_hk_pre_move_render_position;
InlineHook g_hk_player_init_light_output;
InlineHook g_hk_player_light_output;
InlineHook g_hk_player_light_scale_output;
InlineHook g_hk_camera_event_render_output;
InlineHook g_hk_camera_event_dirty_start;
InlineHook g_hk_camera_event_dirty_end;
InlineHook g_hk_camera_event_transition;
InlineHook g_hk_camera_lens_fallback;
InlineHook g_hk_camera_lens_active;
InlineHook g_hk_fade_arrival;
InlineHook g_hk_fade_travel_start;
InlineHook g_hk_fade_travel_restart;
InlineHook g_hk_fade_farcaster_start;
InlineHook g_hk_fade_farcaster_state;
InlineHook g_hk_fade_event_start;
InlineHook g_hk_fade_pre_move;
InlineHook g_hk_camera_shake_add;
FnAddCameraShake_t g_orig_camera_shake_add = nullptr;
InlineHook g_hk_camera_shake_select;
InlineHook g_hk_current_companion;
InlineHook g_hk_popup_companion_check;
InlineHook g_hk_popup_companion_use;
InlineHook g_hk_camera_event_companion;
InlineHook g_hk_camera_event_other_companions;
InlineHook g_hk_time_effect_update;
FnVoidPtr_t g_orig_time_effect_update = nullptr;
InlineHook g_hk_time_effect_reset;
InlineHook g_hk_time_effects_clear_request;
InlineHook g_hk_time_effects_start_request;
InlineHook g_hk_time_effects_start_latch;
InlineHook g_hk_time_effects_event_request;
InlineHook g_hk_time_effects_event_latch;
InlineHook g_hk_interpolation_camera_move;
FnVoidPtr_t g_orig_interpolation_camera_move = nullptr;
InlineHook g_hk_player_camera_request;
FnPlayerCameraRequest_t g_orig_player_camera_request = nullptr;
InlineHook g_hk_wide_range_controller_delivery;
FnVoidPtr_t g_orig_wide_range_controller_delivery = nullptr;
InlineHook g_hk_wide_range_native_target;
InlineHook g_hk_resolve_player_spawn_position;
InlineHook g_hk_ticket_create_info_extras;
InlineHook g_hk_interpolation_instant_output;
InlineHook g_hk_interpolation_direct_output;
InlineHook g_hk_interpolation_start_output;
InlineHook g_hk_interpolation_dirty;
InlineHook g_hk_interpolation_camera_matrix;
InlineHook g_hk_interpolation_stop_output;
InlineHook g_hk_interpolation_active_check;
InlineHook g_hk_hud_message;
FnHudMessage_t g_orig_hud_message = nullptr;
InlineHook g_hk_hud_tutorial_message;
FnHudMessage_t g_orig_hud_tutorial_message = nullptr;
InlineHook g_hk_hud_tutorial_parts_message;
FnHudMessage_t g_orig_hud_tutorial_parts_message = nullptr;
InlineHook g_hk_schedule_hud_operation;
FnVoidPtr_t g_orig_schedule_hud_operation = nullptr;
InlineHook g_hk_hud_close;
FnVoidPtr_t g_orig_hud_close = nullptr;
InlineHook g_hk_player_source_latch;
InlineHook g_hk_player_death;
FnVoidPtr_t g_orig_player_death = nullptr;
InlineHook g_hk_player_camera_lens;
FnFloatPtr_t g_orig_player_camera_lens = nullptr;
InlineHook g_hk_stage_phase_owner;
InlineHook g_hk_travel_time_effect_reset;
InlineHook g_hk_travel_render_fade;
InlineHook g_hk_player_camera_fade_request;
FnCameraFadeRequest_t g_orig_player_camera_fade_request = nullptr;
InlineHook g_hk_player_camera_restore_request;
FnCameraFadeRequest_t g_orig_player_camera_restore_request = nullptr;
InlineHook g_hk_hud_icon_barter_tick;
FnVoidPtr_t g_orig_hud_icon_barter_tick = nullptr;
InlineHook g_hk_hud_photo_input;
FnVoidPtr_t g_orig_hud_photo_input = nullptr;
InlineHook g_hk_hud_item_base_tick;
FnVoidPtr_t g_orig_hud_item_base_tick = nullptr;
InlineHook g_hk_hud_tutorial_tick;
FnVoidPtr_t g_orig_hud_tutorial_tick = nullptr;
InlineHook g_hk_hud_tutorial_parts_tick;
FnVoidPtr_t g_orig_hud_tutorial_parts_tick = nullptr;
InlineHook g_hk_hud_voice_chat_tick;
InlineHook g_hk_hud_photo_setup;
InlineHook g_hk_hud_character_model;
FnVoidPtr_t g_orig_hud_character_model = nullptr;
InlineHook g_hk_hud_select_window_tick;
FnVoidPtr_t g_orig_hud_select_window_tick = nullptr;
InlineHook g_hk_hud_select_window_load;
FnVoidPtr_t g_orig_hud_select_window_load = nullptr;
InlineHook g_hk_hud_select_window_queue;
InlineHook g_hk_hud_select_window_cleanup;
InlineHook g_hk_hud_select_window_cleanup_fade;
InlineHook g_hk_hud_select_window_start_fade;
InlineHook g_hk_hud_select_window_end_fade;
FnVoidPtr_t g_orig_hud_select_window_cleanup = nullptr;
FnHudMessage_t g_orig_hud_select_window_queue = nullptr;
FnVoidPtr_t g_orig_hud_photo_setup = nullptr;
InlineHook g_hk_hud_customize_setup;
FnVoidPtr_t g_orig_hud_customize_setup = nullptr;
InlineHook g_hk_hud_talk_choice_setup;
FnVoidPtr_t g_orig_hud_talk_choice_setup = nullptr;
InlineHook g_hk_hud_login_bonus_setup;
FnVoidPtr_t g_orig_hud_login_bonus_setup = nullptr;
InlineHook g_hk_hud_start_menu_icon_setup;
FnVoidPtr_t g_orig_hud_start_menu_icon_setup = nullptr;
InlineHook g_hk_hud_quest_info_setup;
FnVoidPtr_t g_orig_hud_quest_info_setup = nullptr;
InlineHook g_hk_hud_item_base_setup;
FnVoidPtr_t g_orig_hud_item_base_setup = nullptr;
InlineHook g_hk_hud_quest_info_tick;
FnVoidPtr_t g_orig_hud_quest_info_tick = nullptr;
FnVoidPtr_t g_orig_hud_voice_chat_tick = nullptr;
InlineHook g_hk_hud_radar_tick;
FnVoidPtr_t g_orig_hud_radar_tick = nullptr;
InlineHook g_hk_hud_pop_icon_tick;
FnVoidPtr_t g_orig_hud_pop_icon_tick = nullptr;
InlineHook g_hk_hud_target_camera_show;
FnVoidPtr_t g_orig_hud_target_camera_show = nullptr;
InlineHook g_hk_hud_target_camera_update;
FnVoidPtr_t g_orig_hud_target_camera_update = nullptr;
InlineHook g_hk_hud_target_camera_activate;
FnVoidPtr_t g_orig_hud_target_camera_activate = nullptr;
InlineHook g_hk_hud_target_camera_setup;
FnVoidPtr_t g_orig_hud_target_camera_setup = nullptr;
InlineHook g_hk_hud_tutorial_input;
FnVoidPtr_t g_orig_hud_tutorial_input = nullptr;
InlineHook g_hk_player_controller_init;
FnVoidPtr_t g_orig_player_controller_init = nullptr;
InlineHook g_hk_player_init_time_effects;
InlineHook g_hk_player_init_sound_output;
InlineHook g_hk_active_camera_for_owner;
FnSPlayerGetMainPlayer_t g_orig_active_camera_for_owner = nullptr;
InlineHook g_hk_actor_bgm;
InlineHook g_hk_fade_travel_wait;
InlineHook g_hk_fade_event_phase_first;
InlineHook g_hk_fade_event_phase_second;
InlineHook g_hk_fade_event_phase_third;
InlineHook g_hk_fade_event_phase_fourth;
InlineHook g_hk_fade_event_enable;
InlineHook g_hk_fade_event_disable;
InlineHook g_hk_event_active_camera_output;
InlineHook g_hk_plmaster_post_move;
InlineHook g_hk_plmaster_command_update;
InlineHook g_hk_plmaster_event_move;
InlineHook g_hk_uplayer_event_move;
InlineHook g_hk_event_render_position;
InlineHook g_hk_event_render_reload;
InlineHook g_hk_sfade_stop_channel;
InlineHook g_hk_sfade_advance_channel;
InlineHook g_hk_uimage_plane_filter_draw;
InlineHook g_hk_cunit_filter_draw_dispatch;
InlineHook g_hk_dof_far_output;
InlineHook g_hk_dof_near_output;
InlineHook g_hk_dof_far_scale_output;
InlineHook g_hk_dof_near_scale_output;
InlineHook g_hk_dof_reset_far_output;
InlineHook g_hk_dof_reset_near_output;
InlineHook g_hk_dof_reset_far_scale_output;
InlineHook g_hk_dof_reset_near_scale_output;
InlineHook g_hk_clear_guide_target;
InlineHook g_hk_ugmbattery_move;
InlineHook g_hk_ugm030_008_on_message;
InlineHook g_hk_ugm030_201_on_message;
InlineHook g_hk_ugm034_on_message;
InlineHook g_hk_ugm174_on_message;
InlineHook g_hk_schat_auto_shoutout;
InlineHook g_hk_schat_show_message;
InlineHook g_hk_schat_wide_range_msg;
InlineHook g_hk_schat_wishlist_progress;
InlineHook g_hk_save_unlock_guild_card_bit;
InlineHook g_hk_save_set_progress_bit;
InlineHook g_hk_save_record_item_found;
InlineHook g_hk_squest_inc170_f8;
InlineHook g_hk_squest_inc170_f4;
InlineHook g_hk_squest_inc170_f0;
InlineHook g_hk_squest_inc170_f_c;
InlineHook g_hk_squest_inc170_e_c;
InlineHook g_hk_squest_inc17100;
InlineHook g_hk_squest_inc170_d_c;
InlineHook g_hk_squest_inc170_e8;
InlineHook g_hk_squest_inc17128;
InlineHook g_hk_squest_inc17108;
InlineHook g_hk_squest_add_elapsed;
InlineHook g_hk_squest_inc170_b0;
InlineHook g_hk_squest_publish_stats;
InlineHook g_hk_squest_monster_stat1708_c;
InlineHook g_hk_squest_monster_stat170_d0;
InlineHook g_hk_squest_monster_stat1709_c;
InlineHook g_hk_squest_inc_item_used;
InlineHook g_hk_squest_inc_stat_by_idx;
InlineHook g_hk_squest_add_stat_d8;
InlineHook g_hk_squest_record_mount;
InlineHook g_hk_squest_inc_stat_e0;
InlineHook g_hk_yokuryu_warp_on_enter;
InlineHook g_hk_cmd_ctrl_calc_stick_dir;
InlineHook g_hk_modoridama_update;
InlineHook g_hk_suserdata_get_save;
InlineHook g_hk_uaiem_set_target_combat_state;
InlineHook g_hk_act_gesture_on_eval;
InlineHook g_hk_act_pose_on_eval;
InlineHook g_hk_ccamshakemgr_stop;
InlineHook g_hk_plcamctrl_sub99b50;
InlineHook g_hk_plcamctrl_move;
InlineHook g_hk_plcamctrl_update_auto_target;
InlineHook g_hk_plcamctrl_read_mouse_delta;
InlineHook g_hk_plcamctrl_update_render_dof;
InlineHook g_hk_smhcam_clear_all_shakes;
InlineHook g_hk_smhcam_add_shake;
InlineHook g_hk_umhcamera_move;
InlineHook g_hk_cpobjcoll_get_coll_node;
InlineHook g_hk_cmd_rstick_set_kb_axes;
InlineHook g_hk_squest_inc_stat_action;
InlineHook g_hk_smhtelemetry_record;
InlineHook g_hk_splayer_notify_hit_a;
InlineHook g_hk_splayer_notify_hit_b;
InlineHook g_hk_squest_add_monster_damage;
InlineHook g_hk_uaiem_broadcast_combat_state;
InlineHook g_hk_uaiem_notify_alert_state;
InlineHook g_hk_plmaster_phase2_cam_and_filter;

FnSPlayerTick_t           g_orig_splayer_tick                = nullptr;
FnSPlayerGetMainPlayer_t  g_orig_splayer_get_main_player     = nullptr;
FnSPlayerSetAreaSlot_t    g_orig_splayer_set_area_slot       = nullptr;
FnUPlayerInit_t           g_orig_uplayer_init                = nullptr;
FnVoidPtr_t               g_orig_uplayer_move                = nullptr;
FnVoidPtr_t               g_orig_uplayer_late_move           = nullptr;
FnVoidPtr_t               g_orig_plmaster_post_move          = nullptr;
FnVoidPtr_t               g_orig_plmaster_event_move         = nullptr;
FnVoidPtr_t               g_orig_uplayer_event_move          = nullptr;
FnUnitOnMessage_t         g_orig_uplayer_on_message          = nullptr;
FnUnitOnMessage_t         g_orig_ushell_base_on_message      = nullptr;
FnUnitOnMessage_t         g_orig_ushell_dodge_on_message     = nullptr;
FnUGuiCraftExecute_t      g_orig_ugui_craft_execute          = nullptr;
FnHitstopTrigger_t        g_orig_hitstop                     = nullptr;
FnEmDamageAuth_t          g_orig_em_dmg_auth                 = nullptr;
FnSendShellBreakableDmg_t g_orig_send_shell_breakable_dmg    = nullptr;
FnAStageFinalize_t        g_orig_stage_fin                   = nullptr;
FnAStageFinalize_t        g_orig_lobby_fin                   = nullptr;
FnRequestGesture_t        g_orig_request_gesture             = nullptr;
FnRequestItem_t           g_orig_request_item                = nullptr;
FnVoidPtr_t               g_orig_stime_kill_effects          = nullptr;
FnUPlayerResetState_t     g_orig_uplayer_reset_state         = nullptr;
FnSMhGuiSelectAmmo_t      g_orig_smhgui_select_ammo          = nullptr;
FnVoidPtr_t g_orig_cat_entrust = nullptr;
FnVoidPtr_t g_orig_uaiem_detach = nullptr;
FnVoidPtr_t g_orig_uaiem_destructor = nullptr;
MonsterNoticeFn g_orig_monster_notice = nullptr;
FnUPlayerConsumeItem_t    g_orig_uplayer_consume_item        = nullptr;
FnModifyItemPouch_t       g_orig_modify_item_pouch           = nullptr;
FnVoidPtr_t               g_orig_uwp11_move                  = nullptr;
FnVoidPtr_t               g_orig_uwp11_late_move             = nullptr;
FnVoidPtr_t               g_orig_uwp12_update_scope_zoom     = nullptr;
FnVoidPtr_t               g_orig_uwp_bowgun_move             = nullptr;
FnUnitOnMessage_t         g_orig_ugimmick_on_message         = nullptr;
FnVoidPtr_t               g_orig_uanimal036_update_aim_col   = nullptr;
FnUnitOnMessage_t         g_orig_uanimal036_on_message       = nullptr;
FnUnitOnMessage_t         g_orig_ugm000_on_message           = nullptr;
FnUnitOnMessage_t         g_orig_uenemy_on_message           = nullptr;
FnUnitOnMessage_t         g_orig_uem_detach_parts_on_message = nullptr;
FnUEnemyLifeRideReq_t     g_orig_uenemy_life_ride_request    = nullptr;
FnVoidPtr_t               g_orig_cbtnmsg_cancel_slot1        = nullptr;
FnSActBtnUnregister_t     g_orig_sactbtn_unregister          = nullptr;
FnVoidPtr_t g_orig_sactbtn_move = nullptr;
FnSActBtnPushCand_t g_orig_sactbtn_push_candidate = nullptr;
FnVoidPtr_t g_orig_sactbtn_hud_reset = nullptr;
FnSPlayerNotifyHitB_t g_orig_smhgui_actbtn_cycle_icon = nullptr;
FnSOtomoActBtnPopup_t g_orig_sotomo_actbtn_popup = nullptr;
FnSPlayerRegStickShell_t  g_orig_splayer_reg_stick_shell     = nullptr;
FnSaveSetTutorialBit_t    g_orig_save_set_tutorial_bit       = nullptr;
FnUShellSetBombDetonate_t g_orig_ushell_setbomb_detonate     = nullptr;
FnVoidPtr_t               g_orig_uwp00_01_move               = nullptr;
FnVoidPtr_t               g_orig_uwp02_03_move               = nullptr;
FnVoidPtr_t               g_orig_uwp02_move                  = nullptr;
FnVoidPtr_t               g_orig_uwp10_insect_outer_move     = nullptr;
FnVoidPtr_t               g_orig_uhuman_claw_init            = nullptr;
FnVoidPtr_t               g_orig_uhuman_claw_move            = nullptr;
FnVoidPtr_t               g_orig_uwp08_move                  = nullptr;
FnVoidPtr_t               g_orig_uwp04_move                  = nullptr;
FnVoidPtr_t               g_orig_uwp05_move                  = nullptr;
FnVoidPtr_t               g_orig_uwp06_move                  = nullptr;
FnVoidPtr_t               g_orig_uwp07_move                  = nullptr;
FnVoidPtr_t               g_orig_uwp09a_move                 = nullptr;
FnVoidPtr_t               g_orig_uwp09b_move                 = nullptr;
FnVoidPtr_t               g_orig_uwp10_move                  = nullptr;
FnVoidPtr_t               g_orig_uwp10_insect_move           = nullptr;
FnSMhNetworkDispatchPkt_t g_orig_smhnetwork_dispatch_packet  = nullptr;
FnPlMasterSendItemPresentRequest_t g_orig_plmaster_send_item_present_request = nullptr;
FnPlMasterSendPacket_t g_orig_plmaster_send_packet = nullptr;
FnSPlayerEndStick_t       g_orig_splayer_end_stick_shell     = nullptr;
FnUPlayerStartGradualHeal_t g_orig_uplayer_start_gradual_heal = nullptr;
FnUPlayerCancelGradualHeal_t g_orig_uplayer_cancel_gradual_heal = nullptr;
FnUnitOnMessage_t         g_orig_horn_dequeue_songs          = nullptr;
InlineHook g_hk_smhcamera_move;
FnVoidPtr_t g_orig_smhcamera_move = nullptr;
InlineHook g_hk_scamera_draw;
FnSCameraDraw_t g_orig_scamera_draw = nullptr;
InlineHook g_hk_unew_dof_filter_draw;
FnUnitDraw_t g_orig_unew_dof_filter_draw = nullptr;
InlineHook g_hk_uradial_blur_filter_draw;
FnUnitDraw_t g_orig_uradial_blur_filter_draw = nullptr;
InlineHook g_hk_udepth_color_filter_draw;
FnUnitDraw_t g_orig_udepth_color_filter_draw = nullptr;
FnUnitDraw_t g_orig_uimage_plane_filter_draw = nullptr;
InlineHook g_hk_scamera_set_active_cam_raw;
FnSCameraSetActiveCamRaw_t g_orig_scamera_set_active_cam_raw = nullptr;
InlineHook g_hk_smhcamera_blend_to_cam;
FnSMhCameraBlendToCam_t g_orig_smhcamera_blend_to_cam = nullptr;
InlineHook g_hk_smhcamera_return_to_main;
FnSMhCameraReturnToMain_t g_orig_smhcamera_return_to_main = nullptr;
InlineHook g_hk_smhcamera_return_to_main_2;
FnSMhCameraReturnToMain_t g_orig_smhcamera_return_to_main_2 = nullptr;
InlineHook g_hk_smhcamera_return_to_main_instant;
FnVoidPtr_t g_orig_smhcamera_return_to_main_instant = nullptr;
InlineHook g_hk_umhgui_move;
InlineHook g_hk_led_record_argument;
InlineHook g_hk_led_submit;
FnVoidPtr_t g_orig_led_submit = nullptr;
FnVoidPtr_t g_orig_umhgui_move = nullptr;
InlineHook g_hk_umhgui_move_after;
FnVoidPtr_t g_orig_umhgui_move_after = nullptr;
InlineHook g_hk_smhgui_process_radial_item;
FnVoidPtr_t g_orig_smhgui_process_radial_item = nullptr;
InlineHook g_hk_smhgui_update_item_bar;
FnVoidPtr_t g_orig_smhgui_update_item_bar = nullptr;
InlineHook g_hk_status_sidebar_load_start_menu;
FnVoidPtr_t g_orig_status_sidebar_load_start_menu = nullptr;
InlineHook g_hk_status_sidebar_refresh;
FnVoidPtr_t g_orig_status_sidebar_refresh = nullptr;
InlineHook g_hk_pouch_camp_hud_refresh_fn;
FnVoidPtr_t g_orig_pouch_camp_hud_refresh_fn = nullptr;
InlineHook g_hk_apply_pouch_hud_refresh;
FnVoidPtr_t g_orig_apply_pouch_hud_refresh = nullptr;
InlineHook g_hk_radial_shortcut_refresh;
InlineHook g_hk_splayer_on_net_member_join;
FnSPlayerOnNetMemberJoin_t g_orig_splayer_on_net_member_join = nullptr;
InlineHook g_hk_smhwwise_update_listener;
FnVoidPtr_t g_orig_smhwwise_update_listener = nullptr;
InlineHook g_hk_swwise_bgm_move;
FnVoidPtr_t g_orig_swwise_bgm_move = nullptr;
InlineHook g_hk_swwise_spacial_move;
FnVoidPtr_t g_orig_swwise_spacial_move = nullptr;
InlineHook g_hk_ugui_hud_slinger_apply_msg;
FnUGuiHudSlingerApplyMsg_t g_orig_ugui_hud_slinger_apply_msg = nullptr;
InlineHook g_hk_scamera_world_to_screen;
FnSCameraWorldToScreen_t g_orig_scamera_world_to_screen = nullptr;
InlineHook g_hk_smhgui_show_pop_icon;
FnSMhGuiShowPopIcon_t g_orig_smhgui_show_pop_icon = nullptr;
InlineHook g_hk_smhgui_hide_pop_icon;
InlineHook g_hk_ccamshakemgr_update;
FnVoidPtr_t g_orig_ccamshakemgr_update = nullptr;
InlineHook g_hk_uaiem_calc_search_rate;
FnUAiEmCalcSearchRate_t g_orig_uaiem_calc_search_rate = nullptr;
InlineHook g_hk_radial_craft_can_make;
FnRadialCraftCanMake_t g_orig_radial_craft_can_make = nullptr;
InlineHook g_hk_radial_craft_setup;
FnRadialCraftSetup_t g_orig_radial_craft_setup = nullptr;
InlineHook g_hk_radial_craft_run;
FnRadialCraftRun_t g_orig_radial_craft_run = nullptr;

InlineHook g_hk_plmaster_read_pad;
FnVoidPtr_t g_orig_plmaster_read_pad = nullptr;
InlineHook g_hk_plmaster_update_slinger_aim_flags;
FnVoidPtr_t g_orig_plmaster_update_slinger_aim_flags = nullptr;

using FnPadSetMask = void(__fastcall*)(void*, std::uint32_t, std::uint32_t);
using FnPadSetRepeat = void(__fastcall*)(void*, std::uint32_t, float, std::uint32_t, std::uint32_t);
FnSMhPadIsRawBtn_t g_orig_pad_raw_down = nullptr;
FnSMhPadIsRawBtn_t g_orig_pad_raw_repeat = nullptr;
FnSMhPadIsRawBtn_t g_orig_pad_raw_trigger = nullptr;
FnSMhPadIsRawBtn_t g_orig_pad_raw_trigger_only = nullptr;
FnSMhPadIsAction_t g_orig_pad_ui_down = nullptr;
FnSMhPadIsAction_t g_orig_pad_ui_trigger = nullptr;
FnSMhPadIsAction_t g_orig_pad_action_down = nullptr;
FnSMhPadIsAction_t g_orig_pad_action_release = nullptr;
FnSMhPadIsAction_t g_orig_pad_action_repeat = nullptr;
FnSMhPadIsAction_t g_orig_pad_action_trigger = nullptr;
FnPadSetMask g_orig_pad_set_input_mask = nullptr;
FnVoidPtrU32_t g_orig_pad_set_ui_mask = nullptr;
FnPadSetRepeat g_orig_pad_set_repeat = nullptr;
using FnMouseActionHeld = std::uint8_t(__fastcall*)(void*, std::uint32_t, float);
FnMouseActionHeld g_orig_mouse_action_held = nullptr;
FnSMhKbMouseAction_t g_orig_mouse_raw_action_trigger = nullptr;
FnVoidPtr_t g_orig_gui_pad_update = nullptr;
FnVoidPtr_t g_orig_camera_input_update = nullptr;
FnVoidPtr_t g_orig_gui_controller_input = nullptr;
using FnGuiInputResult = std::uint64_t(__fastcall*)(void*);
FnGuiInputResult g_orig_gui_keyboard_input = nullptr;
FnUPlayerU8_t g_orig_gui_cursor_input = nullptr;
FnSMhPadGetStick_t g_orig_pad_left_magnitude = nullptr;
FnSMhPadGetStick_t g_orig_pad_left_x = nullptr;
FnSMhPadGetStick_t g_orig_pad_left_y = nullptr;
FnSMhPadGetStick_t g_orig_pad_left_trigger = nullptr;
FnSMhPadGetStick_t g_orig_pad_right_magnitude = nullptr;
FnSMhPadGetStick_t g_orig_pad_right_x = nullptr;
FnSMhPadGetStick_t g_orig_pad_right_y = nullptr;
FnSMhPadGetStick_t g_orig_pad_right_trigger = nullptr;
FnSMhPadIsRawBtn_t g_orig_pad_raw_down_fallback = nullptr;
FnVoidPtrU32_t g_orig_pad_reset_repeat = nullptr;
FnVoidPtr_t g_orig_keyboard_move = nullptr;
using FnSerializeSlot = std::uint8_t(__fastcall*)(void*, void*);
FnSerializeSlot g_orig_save_serialize_slot = nullptr;
FnVoidPtr_t g_orig_smhpad_move = nullptr;
using FnPackSlots = std::uint32_t(__fastcall*)(void*);
FnPackSlots g_orig_suserdata_pack_slots = nullptr;
FnSMhPadRumbleB_t         g_orig_smhpad_rumble_b             = nullptr;
FnSMhGuiNotify_t          g_orig_smhgui_notify               = nullptr;
FnSMhGuiPopup_t           g_orig_smhgui_popup                = nullptr;
FnSMhGuiPopup2_t          g_orig_smhgui_popup2               = nullptr;
FnSMhGuiItemToast_t       g_orig_smhgui_item_toast           = nullptr;
FnSMhGuiOpenStartMenu_t    g_orig_smhgui_open_start_menu     = nullptr;
FnSMhGuiDisplayPopup_t     g_orig_smhgui_display_popup       = nullptr;
FnSScreenBlurSetAB_t      g_orig_sscreenblur_set_a           = nullptr;
FnSScreenBlurSetAB_t      g_orig_sscreenblur_set_b           = nullptr;
FnCFadeStart_t           g_orig_cfade_start                = nullptr;
FnUPlayerU8_t            g_orig_cact_die_update            = nullptr;
FnVoidPtr_t              g_orig_clear_guide_target         = nullptr;
FnVoidPtr_t              g_orig_ugmbattery_move            = nullptr;
FnUnitOnMessage_t        g_orig_ugm030_008_on_message      = nullptr;
FnUnitOnMessage_t        g_orig_ugm030_201_on_message      = nullptr;
FnUnitOnMessage_t        g_orig_ugm034_on_message          = nullptr;
FnUnitOnMessage_t        g_orig_ugm174_on_message          = nullptr;
FnSChatAutoShout_t        g_orig_schat_auto_shoutout         = nullptr;
FnSChatShowMsg_t          g_orig_schat_show_message          = nullptr;
using FnSChatWishlistProgress_t = void(__fastcall*)(
    void* sChat, std::int32_t slot, std::int32_t current, std::int32_t required, std::uint32_t itemId, std::uint8_t completed);

FnSChatWideRangeMsg_t      g_orig_schat_wide_range_msg       = nullptr;
FnSChatWishlistProgress_t  g_orig_schat_wishlist_progress    = nullptr;
FnSaveU32_t                   g_orig_save_unlock_guild_card_bit  = nullptr;
FnSaveU32_t                   g_orig_save_set_progress_bit       = nullptr;
FnSaveU32_t                   g_orig_save_record_item_found      = nullptr;
FnVoidPtr_t                   g_orig_yokuryu_warp_on_enter       = nullptr;
FnVoidPtr_t                   g_orig_cmd_ctrl_calc_stick_dir     = nullptr;
FnModoridamaUpdate_t          g_orig_modoridama_update           = nullptr;
FnSUserDataGetSave_t          g_orig_suserdata_get_save          = nullptr;
FnUAiEmSetTargetCombatState_t g_orig_uaiem_set_target_combat_state = nullptr;
FnActGestureEval_t            g_orig_act_gesture_on_eval           = nullptr;
FnActGestureEval_t            g_orig_act_pose_on_eval              = nullptr;
FnCCamShakeMgrStop_t          g_orig_ccamshakemgr_stop             = nullptr;
FnVoidPtr_t                   g_orig_plcamctrl_sub99b50            = nullptr;
FnVoidPtr_t                   g_orig_plcamctrl_move                = nullptr;
FnVoidPtr_t                   g_orig_plcamctrl_update_auto_target  = nullptr;
FnPlCamCtrlReadMouseDelta_t   g_orig_plcamctrl_read_mouse_delta    = nullptr;
FnVoidPtr_t                   g_orig_plcamctrl_update_render_dof   = nullptr;
FnVoidPtr_t                   g_orig_smhcam_clear_all_shakes       = nullptr;
FnSMhCamAddShake_t            g_orig_smhcam_add_shake              = nullptr;
FnVoidPtr_t                   g_orig_umhcamera_move                = nullptr;
FnCpObjCollGetCollNode_t      g_orig_cpobjcoll_get_coll_node       = nullptr;
FnSPlayerNotifyHitA_t           g_orig_splayer_notify_hit_a        = nullptr;
FnSPlayerNotifyHitB_t           g_orig_splayer_notify_hit_b        = nullptr;
FnVoidPtr_t g_orig_squest_publish_stats = nullptr;
using FnMonsterStatIndexed = void(__fastcall*)(void*, std::uint32_t, std::uint32_t);
using FnMonsterStat = void(__fastcall*)(void*, std::uint32_t);
FnMonsterStatIndexed g_orig_squest_monster_stat_1708c = nullptr;
FnMonsterStat g_orig_squest_monster_stat_170d0 = nullptr;
FnMonsterStatIndexed g_orig_squest_monster_stat_1709c = nullptr;
FnSQuestAddMonsterDamage_t      g_orig_squest_add_monster_damage   = nullptr;
FnShowDamageNumberRouter_t      g_orig_show_damage_number_router   = nullptr;
FnVoidPtr_t                     g_orig_hud_item_win_paint_ammo     = nullptr;
FnUAiEmCombatState_t            g_orig_uaiem_broadcast_combat_state = nullptr;
FnUAiEmCombatState_t            g_orig_uaiem_notify_alert_state     = nullptr;
FnVoidPtr_t                     g_orig_plmaster_phase2_cam_and_filter = nullptr;

thread_local void* g_search_eval_unit = nullptr;
constexpr std::uintptr_t kWwiseZoneVftRvas[] = {kRvaVftUWwiseTrigger, kRvaVftUWwiseGenerator};
std::atomic<void*> g_wwise_zone_units[2]{};

bool IsHostOnlyItemId(std::uint32_t itemId) {
    switch (itemId) {
        case 0x40U:  // Farcaster
        case 0xC8U:  // EZ Farcaster
        case 0x73U:  // Capture Net (synced via slinger)
        case 0x74U:  // Fishing Rod
        case 0x75U:  // BBQ Spit
        case 0x3ECU: // Surveyor Set (Camera)
        case 0x3EDU: // Raider Ride
        case 0xA76U: // Tailraider Signal
        case 0xAB4U: // Banishing Ball
            return true;
        default:
            return false;
    }
}

bool IsQuestStatActive(const void* quest);

void __fastcall Detour_SPlayerTick(void* sPl) {
    DetourActiveGuard guard;
    if (g_shutting_down.load(std::memory_order_acquire)) {
        g_orig_splayer_tick(sPl);
        return;
    }
    g_game_main_tid.store(GetCurrentThreadId(), std::memory_order_release);
    if (sPl) {
        void* mainPl = GetHostMainPlayer(sPl);
        void* mainCtrl = mainPl ? CRefAt<void*>(mainPl, kOffUPlayerHmCtrl) : nullptr;
        void* mainCam = mainPl ? CRefAt<void*>(mainPl, kOffUPlayerCamera) : nullptr;
        g_players.SyncHostHandles(mainPl, mainCtrl, mainCam);
        if (g_retiring_for_unload.load(std::memory_order_acquire)) {
            DespawnAllAlliesMainThread("shutdown");
        } else {
            TickAllyLifecyclePre(sPl);
        }
    }
    {
        HostSimContextScope scope;
        g_orig_splayer_tick(sPl);
    }
    if (g_players.AnyActiveAlly()) TickLocalPlayerTransients();
    const auto* quest = ReadGlobalPtr(g_base, kRvaGlobalSQuest);
    if (!quest || !IsQuestStatActive(quest)) {
        g_players.ForEachActiveAlly([](LocalPlayerContext& ctx) {
            std::lock_guard<std::mutex> lock(ctx.quest_stats.mutex);
            ctx.quest_stats.record.fill(0U);
        });
    }
    if (sPl) {
        TickAllyLifecyclePost(sPl);
    }
    if (!g_shutting_down.load(std::memory_order_acquire)) {
        g_game_tick_seq.fetch_add(1, std::memory_order_release);
    }
}

void __fastcall Detour_UPlayerInit(void* pl) {
    DetourActiveGuard guard;
    {
        auto* owner = g_players.FindByPlayer(pl);
        SimContextScope scope(owner);
        PlayerPresentationScope presentation(owner, owner && owner->HasWorldAuthority() && ShouldForceHostFocus());
        g_orig_uplayer_init(pl);
    }
    if (g_retiring_for_unload.load(std::memory_order_acquire) ||
        g_shutting_down.load(std::memory_order_acquire)) return;
    if (auto* ctx = g_players.FindAllyByPlayer(pl); ctx &&
        ctx->identity.state.load(std::memory_order_acquire) == kStateWaitingInit &&
        ctx->identity.ctrl.load(std::memory_order_acquire)) {
        FinishAllyPlMasterUpgrade(*ctx, pl);
    }
}

class OwnedUnitContextScope {
public:
    explicit OwnedUnitContextScope(LocalPlayerContext* owner) noexcept
        : executor_(owner),
          source_(owner, owner && !CurrentSourceContext()) {}

private:
    SimContextScope executor_;
    SourceContextScope source_;
};

LocalPlayerContext* FindControllerContext(const void* ctrl) {
    if (auto* ctx = g_players.FindByCtrl(ctrl)) return ctx;
    return ctrl ? g_players.FindByPlayer(CRefAt<void*>(ctrl, kOffPlMasterPlayerPtr)) : nullptr;
}

LocalPlayerContext* FindCameraControllerContext(void* camCtrl) {
    if (!camCtrl) return nullptr;
    auto* ctrl = static_cast<std::uint8_t*>(camCtrl) - kOffPlMasterCamCtrl;
    if (auto* ctx = g_players.FindByCtrl(ctrl)) return ctx;
    auto* cam = CRefAt<void*>(camCtrl, kOffPlCamCtrlCamera);
    if (auto* ctx = g_players.FindByCam(cam)) return ctx;
    const auto* host = GetHostMainPlayer(ReadGlobalPtr(g_base, kRvaGlobalSPlayer));
    return cam && IsUnitLive(host) && CRefAt<void*>(host, kOffUPlayerCamera) == cam ? &g_players.Host() : nullptr;
}

void __fastcall Detour_UPlayerMove(void* pl) {
    DetourActiveGuard guard;
    auto* ctx = g_players.FindByPlayer(pl);
    OwnedUnitContextScope execScope(ctx);
    PlayerPresentationScope presentation(ctx, ctx && ctx->HasWorldAuthority() && ShouldForceHostFocus());
    if (ctx && !ctx->ResidesInNativeSingletons() && ctx->IsActive() &&
        !ctx->cam_col.obj_coll.load(std::memory_order_acquire) && HasLiveAllyCamera(*ctx)) {
        EnsureAllyCameraColIsolated(*ctx, CRefAt<void*>(pl, kOffUPlayerCamera));
    }
    g_orig_uplayer_move(pl);
    if (ctx && ctx == g_focus.GetControlFocusContext() && !g_shutting_down.load(std::memory_order_acquire) &&
        IsInputRecordingActive() && IsUnitLive(pl)) {
        void* mainCtrl = CRefAt<void*>(pl, kOffUPlayerHmCtrl);
        float dt = CRefAt<float>(pl, kOffUnitDeltaSec);
        if (void* sUnit = ReadGlobalPtr(g_base, kRvaGlobalSMhUnit)) {
            const float unscaledDt = CRefAt<float>(sUnit, kOffSMhUnitMoveLine10DeltaSec);
            if (std::isfinite(unscaledDt) && unscaledDt > 0.0f) {
                dt = unscaledDt;
            }
        }
        RecordHostPreCamTick(pl, mainCtrl, dt);
    }
}

void __fastcall Detour_UPlayerLateMove(void* pl) {
    DetourActiveGuard guard;
    auto* owner = g_players.FindByPlayer(pl);
    const PlayerContextRef generation(owner);
    {
        OwnedUnitContextScope execScope(owner);
        g_orig_uplayer_late_move(pl);
    }
    if (auto* slot = generation.Get(); slot && slot->IsRuntimeTicketSpawned() && slot->IsActive()) RunAllyPostLateMove(*slot, pl);
}

void __fastcall Detour_PlayerControllerInit(void* ctrl) {
    DetourActiveGuard guard;
    auto* player = CRefAt<void*>(ctrl, kOffPlMasterPlayerPtr);
    auto* owner = g_players.FindByPlayer(player);
    SimContextScope scope(owner);
    g_orig_player_controller_init(ctrl);
    if (owner && owner->IsRuntimeTicketSpawned() && !owner->identity.ctrl.load(std::memory_order_acquire)) {
        RegisterLocalPlMaster(*owner, ctrl);
    }
}

void __fastcall Detour_PlMasterPreMove(void* ctrl) {
    DetourActiveGuard guard;
    RunNativePlayerPreMove(ctrl, g_orig_pl_master_pre_move);
}

void __fastcall Detour_PlMasterPostMove(void* ctrl) {
    DetourActiveGuard guard;
    RunNativePlayerPostMove(ctrl, g_orig_plmaster_post_move);
}

void __fastcall Detour_PlMasterCommandUpdate(void* command) {
    DetourActiveGuard guard;
    RunNativeCommandUpdate(command);
}

void __fastcall Detour_UPlayerEventMove(void* pl) {
    DetourActiveGuard guard;
    auto* owner = g_players.FindByPlayer(pl);
    OwnedUnitContextScope scope(owner);
    PlayerPresentationScope presentation(owner, owner && owner->HasWorldAuthority() && ShouldForceHostFocus());
    g_orig_uplayer_event_move(pl);
}

void __fastcall Detour_PlMasterEventMove(void* ctrl) {
    DetourActiveGuard guard;
    RunNativeControllerEventMove(ctrl, FindControllerContext(ctrl), g_orig_plmaster_event_move);
}

void* ResolveViewFocusPlayer(void* excludingPl = nullptr, bool liveFocus = false);
void RebindAudioFocus(void* bgm, void* excludingPl, bool spatial, bool liveFocus = false);

void __fastcall Detour_CUnitExecMovePhase2(void* unit) {
    DetourActiveGuard guard;
    if (!unit) return;
    if (CRefAt<std::int32_t>(unit, 0x0CU) != 8) return;
    if ((CRefAt<std::uint8_t>(unit, 0x14U) & 1U) == 0U) return;
    void* sUnit = ReadGlobalPtr(g_base, kRvaGlobalSMhUnit);
    if (!sUnit) return;
    if ((CRefAt<std::uint64_t>(unit, 0x40U) & ~CRefAt<std::uint64_t>(sUnit, 0x4A48U)) != 0ULL) return;
    void** vft = CRefAt<void**>(unit, 0U);
    if (!vft || !vft[0x50U / 8U]) return;
    const bool hasActiveAlly = g_players.AnyActiveAlly();
    const auto vftRva = reinterpret_cast<std::uintptr_t>(vft) - g_base;
    for (std::size_t idx = 0; idx < std::size(kWwiseZoneVftRvas); ++idx) {
        if (vftRva != kWwiseZoneVftRvas[idx]) continue;
        g_wwise_zone_units[idx].store(unit, std::memory_order_release);
        if (hasActiveAlly) {
            void* targetPl = ResolveViewFocusPlayer();
            if (CRefAt<void*>(unit, kOffUWwiseZonePlayerRef) != targetPl) {
                void* csMgr = EngineFn<FnCUnitRefGetMgr_t>(g_base, kRvaFnCUnitRefGetMgr)();
                EngineFn<FnCUnitRefAssign_t>(g_base, kRvaFnCUnitRefAssign)(
                    csMgr, targetPl, static_cast<std::uint8_t*>(unit) + kOffUWwiseZonePlayerRef);
            }
        }
        break;
    }
    auto* ctx = g_players.FindOwnerContext(unit);
    OwnedUnitContextScope execScope(ctx);
    reinterpret_cast<FnVoidPtr_t>(vft[0x50U / 8U])(unit);
}

void __fastcall Detour_SPlayerNotifyHitA(void* sPl, void* target) {
    DetourActiveGuard guard;
    if (!CurrentContextHasWorldAuthority()) return;
    g_orig_splayer_notify_hit_a(sPl, target);
}

void __fastcall Detour_SPlayerNotifyHitB(void* sPl, std::uint32_t drawnFlag) {
    DetourActiveGuard guard;
    if (!CurrentContextHasWorldAuthority()) return;
    g_orig_splayer_notify_hit_b(sPl, drawnFlag);
}

LocalPlayerContext* CurrentQuestStatOwner() {
    auto* owner = GetShellDamageSourceContext();
    if (owner && !owner->HasWorldAuthority()) return owner;
    if (auto* executor = CurrentSimContext(); executor && !executor->HasWorldAuthority()) return executor;
    if (auto* source = CurrentSourceContext()) return source;
    return owner ? owner : CurrentSimContext();
}

LocalPlayerContext* LocalQuestStatOwner() {
    auto* owner = CurrentQuestStatOwner();
    return owner && !owner->HasWorldAuthority() ? owner : nullptr;
}

bool IsQuestStatActive(const void* quest) {
    return CRefAt<std::uint32_t>(quest, kOffSQuestGeneralState) == 2U &&
           CRefAt<std::uint32_t>(quest, kOffSQuestState) == 2U;
}

template <typename T>
void AddQuestStat(void* quest, std::size_t offset, T amount, LocalPlayerContext* owner = LocalQuestStatOwner()) {
    if (!IsQuestStatActive(quest)) return;
    if (owner) {
        std::lock_guard<std::mutex> lock(owner->quest_stats.mutex);
        auto* field = owner->quest_stats.record.data() + offset - kOffQuestStatRecord;
        T value;
        std::memcpy(&value, field, sizeof(value));
        value += amount;
        std::memcpy(field, &value, sizeof(value));
        return;
    }
    RefAt<T>(quest, offset) += amount;
    EngineFn<FnVoidPtr_t>(g_base, kRvaFnSQuestStatTail)(quest);
}

bool IsLargeMonsterStatTarget(std::uint32_t monsterId) {
    using FnCategory = std::uint32_t(__fastcall*)(std::uint32_t);
    const auto category = EngineFn<FnCategory>(g_base, kRvaFnMonsterStatCategory)(monsterId);
    return category == 1U || category == 2U;
}

bool IsQuestMonster(const void* quest, std::uint32_t monsterId) {
    if ((CRefAt<std::uint8_t>(quest, 0x7CU) & 0x10U) != 0U) {
        const auto index = CRefAt<std::int32_t>(quest, 0x12FF0U);
        if (index < 0 || static_cast<std::uint64_t>(index) >= CRefAt<std::uint64_t>(quest, 0xCEA8U)) {
            return false;
        }
        const auto* data = EngineFn<const void*(__fastcall*)(const void*)>(g_base, kRvaFnExtraQuestMonsterIds)(
            CRefAt<const void*>(quest, 0xAEA8U + static_cast<std::size_t>(index) * 8U));
        for (std::size_t i = 0; i < 5U; ++i) {
            if (CRefAt<std::uint32_t>(data, 0xA0U + i * 4U) == monsterId) return true;
        }
        return false;
    }
    for (std::size_t i = 0; i < 4U; ++i) {
        const auto offset = 0x98U + i * 0x18U;
        if ((CRefAt<std::uint8_t>(quest, offset) & 1U) != 0U &&
            CRefAt<std::uint16_t>(quest, offset + 4U) == static_cast<std::uint16_t>(monsterId)) return true;
    }
    return false;
}

void __fastcall Detour_SQuestAddMonsterDamage(void* quest, std::int32_t monsterId, std::int32_t damage) {
    DetourActiveGuard guard;
    if (!LocalQuestStatOwner()) {
        g_orig_squest_add_monster_damage(quest, monsterId, damage);
        return;
    }
    const auto target = static_cast<std::uint32_t>(monsterId);
    if (IsQuestStatActive(quest) && IsLargeMonsterStatTarget(target) && IsQuestMonster(quest, target)) {
        AddQuestStat(quest, 0x17088U, static_cast<std::uint32_t>(damage));
    }
}

void __fastcall Detour_ShowDamageNumberRouter(void* enemy, std::uint32_t damage, const float* pos,
                                              std::uint32_t dmgKind, std::uint32_t p5,
                                              std::uint32_t p6, std::uint32_t p7) {
    DetourActiveGuard guard;
    const auto* source = GetShellDamageSourceContext();
    if (!source) source = CurrentSimContext();
    if (source && dmgKind == 0U && source != g_focus.GetViewFocusContext()) return;
    g_orig_show_damage_number_router(enemy, damage, pos, dmgKind, p5, p6, p7);
}

void __fastcall Detour_UPlayerOnMessage(void* pl, void* msg) {
    DetourActiveGuard guard;
    auto* actor = g_players.FindByPlayer(pl);
    const PlayerContextRef recipient(actor);
    MessageContextScope messageScope(actor);
    SimContextScope actorScope(actor);
    PlayerPresentationScope presentation(actor, actor && actor->HasWorldAuthority() && ShouldForceHostFocus());
    if (auto* slot = CurrentProjectedContext(); slot && slot->IsActive()) {
        auto& ctx = *slot;
        const float prevAugCd = CRefAt<float>(pl, kOffUPlayerHealthAugCd);
        if (msg && CRefAt<const void*>(msg, 0U) == reinterpret_cast<const void*>(g_base + kRvaVftMsgFastTravel48) &&
            CRefAt<std::int32_t>(msg, 0x30U) == 7) {
            ctx.telemetry.scene_farcaster_warps.fetch_add(1, std::memory_order_relaxed);
        }
        g_orig_uplayer_on_message(pl, msg);
        if (recipient.Get() != &ctx || !IsUnitLive(pl)) return;
        const float newAugCd = CRefAt<float>(pl, kOffUPlayerHealthAugCd);
        if (prevAugCd <= 0.0f && newAugCd > 0.0f &&
            ctx.telemetry.health_aug_procs.fetch_add(1, std::memory_order_relaxed) == 0ULL) {
            Logf("[AUG ] Native Ally health regen augment triggered (cd=%.2fs).", newAugCd);
        }
        return;
    }

    std::uint32_t msgId = 0U;
    if (actor && actor->HasWorldAuthority() && msg && !g_shutting_down.load(std::memory_order_acquire)) {
        void** msgVft = CRefAt<void**>(msg, 0U);
        if (msgVft && msgVft[1]) {
            using FnGetMsgId_t = std::uint32_t(__fastcall*)(const void*);
            msgId = reinterpret_cast<FnGetMsgId_t>(msgVft[1])(msg);
        }
    }
    g_orig_uplayer_on_message(pl, msg);
    if (msgId != 0x48U || !recipient.Get() || g_shutting_down.load(std::memory_order_acquire)) return;

    const std::uintptr_t callerRva = reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - g_base;
    g_players.ForEachActiveAlly([&](LocalPlayerContext& ctx) {
        void* ally = ctx.identity.player.load(std::memory_order_acquire);
        if (!ally || ally == pl || !IsUnitLive(ally) ||
            EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUPlayerIsDead)(ally) != 0U) {
            return;
        }

        // Mirror Host fast-travel / Camp Wingdrake ONLY in Mirror mode; non-mirror uses P0.5 independent dispatch.
        if (!IsEffectiveMirrorMode(ctx)) {
            return;
        }
        // Skip Host cart-respawn fast-travel messages originating inside uPlayer::resetState.
        if (callerRva >= 0x2045350U && callerRva < 0x2045950U) {
            return;
        }
        const std::int32_t warpMode = CRefAt<std::int32_t>(msg, 0x30U);
        if (warpMode == 7 && !ctx.policy.enable_farcaster_warp.load(std::memory_order_relaxed)) {
            ctx.telemetry.farcaster_host_warps_blocked.fetch_add(1, std::memory_order_relaxed);
            return;
        }
        void* gm = CRefAt<void*>(pl, kOffUPlayerBtnMsgSlot2Owner);
        if (gm && IsUnitLive(gm)) {
            void* csMgr = EngineFn<FnCUnitRefGetMgr_t>(g_base, kRvaFnCUnitRefGetMgr)();
            EngineFn<FnCUnitRefAssign_t>(g_base, kRvaFnCUnitRefAssign)(
                csMgr, gm, reinterpret_cast<std::uint8_t*>(ally) + kOffUPlayerBtnMsgSlot2Owner);
            RefAt<std::int32_t>(ally, kOffUPlayerBtnMsgSlot2State) = 1;
        }
        {
            MessageContextScope mirrorMessage(&ctx);
            SimContextScope execScope(&ctx);
            g_orig_uplayer_on_message(ally, msg);
        }
        ctx.telemetry.scene_wingdrake_rides.fetch_add(1, std::memory_order_relaxed);
        Logf("[WING ] Mirrored msg 0x48 (mode=%d, gm=%p) to ally.", warpMode, gm);
    });
}

void __fastcall Detour_UShellBaseOnMessage(void* shell, void* msg) {
    DetourActiveGuard guard;
    RunCollisionMessage(shell, msg, g_orig_ushell_base_on_message, ObjectBoundary::ShellSource);
}

void __fastcall Detour_UShellAskill016DodgeOnMessage(void* shell, void* msg) {
    DetourActiveGuard guard;
    RunCollisionMessage(shell, msg, g_orig_ushell_dodge_on_message, ObjectBoundary::ShellSource);
}

void __fastcall Detour_UGuiCraftExecute(void* uiCraft, std::int32_t count) {
    DetourActiveGuard guard;
    const std::uint8_t canCraft = uiCraft ? CRefAt<std::uint8_t>(uiCraft, 0x2B7DU) : 0U;
    const std::int32_t mode     = uiCraft ? CRefAt<std::int32_t>(uiCraft, 0x298CU) : -1;

    g_orig_ugui_craft_execute(uiCraft, count);
    if (!CurrentContextCanWritePersistentSave()) return;

    if (!uiCraft || canCraft == 0U || mode != 0 || count <= 0 ||
        g_shutting_down.load(std::memory_order_acquire)) {
        return;
    }

    const std::uint32_t resultId = CRefAt<std::uint32_t>(uiCraft, 0x2B88U);
    if (resultId != 0U) {
        RecordHostCraftRequest(resultId, count);
    }

    const void* recipe = CRefAt<const void*>(uiCraft, 0x2B98U);
    if (resultId == 0U || !recipe) {
        return;
    }
    const std::int32_t qtyPerCraft = CRefAt<std::int32_t>(recipe, 0x20U);
    if (qtyPerCraft <= 0) {
        return;
    }

    g_players.ForEachActiveAlly([&](LocalPlayerContext& ctx) {
        if (!IsEffectiveMirrorMode(ctx)) return;
        const auto allyCrafts = ctx.inventory.pouch.CraftRecipe(recipe, count);
        if (allyCrafts == 0) return;
        ctx.telemetry.craft_syncs.fetch_add(1, std::memory_order_relaxed);
        Logf("[CRAFT] Mirrored craft item=%u (x%d) into ally pouch.", static_cast<unsigned>(resultId), allyCrafts);
    });
}

void __fastcall Detour_HitstopTrigger(void* pl, void* hitInfo, int32_t mode) {
    DetourActiveGuard guard;
    auto* actor = g_players.FindByPlayer(pl);
    SimContextScope execScope(actor);
    auto* slot = CurrentProjectedContext();
    if (!slot) {
        return g_orig_hitstop(pl, hitInfo, mode);
    }
    auto& ctx = *slot;
    if (!ctx.policy.enable_hitstop.load(std::memory_order_relaxed) || !hitInfo) {
        return;
    }

    const std::int32_t prevState = CRefAt<std::int32_t>(pl, kOffUPlayerHitstopState);
    g_orig_hitstop(pl, hitInfo, mode);
    const std::int32_t curState = CRefAt<std::int32_t>(pl, kOffUPlayerHitstopState);
    if (curState >= 0 && (prevState < 0 || curState == 0)) {
        ctx.telemetry.hitstop_triggers.fetch_add(1, std::memory_order_relaxed);
    }
}

std::uint64_t __fastcall Detour_EmDamageAuth(void* dmgCheck, void* hitInfo,
                                             void** attackerPtr, void* outParam) {
    DetourActiveGuard guard;
    if (g_engine_cfg.enable_online_dmg_auth.load(std::memory_order_relaxed) && dmgCheck && attackerPtr) {
        auto* slot = g_players.FindActiveAllyByPlayer(*attackerPtr);
        if (!slot) return g_orig_em_dmg_auth(dmgCheck, hitInfo, attackerPtr, outParam);
        auto& ctx = *slot;
        void* enemy = CRefAt<void*>(dmgCheck, 0x08U);
        if (enemy && EngineFn<FnUEnemyWasCreatedByMe_t>(g_base, kRvaFnUEnemyWasCreatedByMe)(enemy)) {
            ctx.telemetry.dmg_auth_allows.fetch_add(1, std::memory_order_relaxed);
            return 0ULL;
        }
    }
    return g_orig_em_dmg_auth(dmgCheck, hitInfo, attackerPtr, outParam);
}

void* __fastcall Detour_GetHmControllerIfMainPlayer(void* player) {
    DetourActiveGuard guard;
    auto* players = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
    if (auto* hud = CurrentHudFocusContext()) {
        return hud->IsHost()
            ? (IsHostMainPlayer(players, player) ? CRefAt<void*>(player, kOffUPlayerHmCtrl) : nullptr)
            : ResolveLocalPlMaster(*hud, player);
    }
    if (IsHostMainPlayer(players, player)) return CRefAt<void*>(player, kOffUPlayerHmCtrl);
    auto* owner = g_players.FindAllyByPlayer(player);
    return owner ? ResolveLocalPlMaster(*owner, player) : nullptr;
}

void* __fastcall Detour_LocalController(void* player) {
    DetourActiveGuard guard;
    if (auto* owner = g_players.FindByPlayer(player)) {
        if (auto* controller = ResolveLocalPlMaster(*owner, player)) return controller;
    }
    auto* players = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
    return IsHostMainPlayer(players, player) ? CRefAt<void*>(player, kOffUPlayerHmCtrl) : nullptr;
}

void* __fastcall Detour_InitLightingController(void* player) {
    if (auto* owner = CurrentProjectedContext(); owner && owner->identity.player.load() == player) {
        DetourActiveGuard guard;
        return owner->identity.ctrl.load(std::memory_order_acquire);
    }
    return Detour_LocalController(player);
}

extern "C" void* __fastcall ResolvePlayerSourceLatch(void* player, const void* message) {
    DetourActiveGuard guard;
    const auto* payload = CRefAt<void*>(message, 0x10U);
    const auto* source = CRefAt<void*>(payload, 0x20U);
    if (IsUnitLive(source) && (CRefAt<std::uint64_t>(source, 0x60U) & 0x400U) != 0U &&
        !IsUnitLive(CRefAt<void*>(source, 0xB40U))) return nullptr;
    if (auto* owner = g_players.FindByPlayer(player)) {
        if (auto* ctrl = ResolveLocalPlMaster(*owner, player)) return ctrl;
    }
    auto* players = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
    return IsHostMainPlayer(players, player) ? CRefAt<void*>(player, kOffUPlayerHmCtrl) : nullptr;
}

void* __fastcall Detour_ActiveCameraForOwner(void* cameraSystem) {
    DetourActiveGuard guard;
    return QueryPlayerActiveCamera(cameraSystem, g_orig_active_camera_for_owner);
}

void __fastcall Detour_ActorBgm(void* bgm) {
    DetourActiveGuard guard;
    if (IsCurrentContextViewFocus()) EngineFn<FnVoidPtr_t>(g_base, kRvaFnActorBgm)(bgm);
}

void __fastcall Detour_PlMasterAimFadeCall(void* ctrl) {
    DetourActiveGuard guard;
    if (CRefAt<void*>(ctrl, kOffPlMasterParentPtr) != ResolveViewFocusPlayer()) return;
    auto* ctx = FindControllerContext(ctrl);
    SimContextScope execScope(ctx);
    EngineFn<FnVoidPtr_t>(g_base, kRvaFnPlMasterUpdateAimFade)(ctrl);
}

std::uint8_t __fastcall Detour_PlMasterAimIsViewCall(void* camCtrl) {
    DetourActiveGuard guard;
    const auto* ctrl = static_cast<const std::uint8_t*>(camCtrl) - kOffPlMasterCamCtrl;
    void* owner = CRefAt<void*>(ctrl, kOffPlMasterParentPtr);
    if (owner != ResolveViewFocusPlayer()) return 0U;
    return EngineFn<FnUPlayerU8_t>(g_base, kRvaFnPlCamCtrlIsAimView)(camCtrl);
}

float __fastcall Detour_UAiEmCalcSearchRate(void* aiEm, void* unit, std::int32_t sessionIdx, std::uint64_t p4) {
    DetourActiveGuard guard;
    struct SearchEvalScope {
        void* previous;
        ~SearchEvalScope() { g_search_eval_unit = previous; }
    } searchScope{std::exchange(g_search_eval_unit, unit)};
    return g_orig_uaiem_calc_search_rate(aiEm, unit, sessionIdx, p4);
}

void* __fastcall Detour_SPlayerGetMainPlayer(void* players) {
    DetourActiveGuard guard;
    if (players) {
        if (auto* pinned = PinnedPouchContext()) {
            auto* player = pinned->identity.player.load(std::memory_order_acquire);
            return CurrentSimContext() == pinned && IsUnitLive(player) ? player : nullptr;
        }
        if (auto* owner = CurrentProjectedContext(); owner && owner->IsActive()) {
            if (auto* player = owner->identity.player.load(std::memory_order_acquire); IsUnitLive(player)) return player;
        }
    }
    return g_orig_splayer_get_main_player(players);
}

std::uint8_t __fastcall Detour_SPlayerIsMainPlayer(void* players, void* player) {
    DetourActiveGuard guard;
    if (!player || !players) return 0U;
    if (auto* hud = CurrentHudFocusContext()) {
        return hud->IsHost() ? IsHostMainPlayer(players, player)
                            : hud->identity.player.load(std::memory_order_acquire) == player;
    }
    if (IsHostMainPlayer(players, player)) return 1U;
    const auto* owner = CurrentProjectedContext();
    return owner && owner->IsActive() && owner->identity.player.load(std::memory_order_acquire) == player &&
        IsUnitLive(player);
}

void* __fastcall Detour_QuestExitReceiver(void* players) {
    DetourActiveGuard guard;
    return ResolveQuestExitReceiver(GetHostMainPlayer(players));
}

std::uint8_t __fastcall Detour_QuestExitCameraActor(void* players, void* player) {
    DetourActiveGuard guard;
    if (IsDispatchingQuestExit()) return IsCurrentContextViewFocus();
    return Detour_SPlayerIsMainPlayer(players, player);
}

void* __fastcall Detour_QuestExitCameraController(void* player) {
    DetourActiveGuard guard;
    if (IsDispatchingQuestExit() && !IsCurrentContextViewFocus()) return nullptr;
    return Detour_LocalController(player);
}

void* __fastcall Detour_MonsterSearchTarget(void* players) {
    DetourActiveGuard guard;
    auto* unit = g_search_eval_unit;
    if (IsUnitLive(unit) && (CRefAt<std::uint8_t>(unit, kOffUnitTagBit) & 1U) != 0U) return unit;
    return Detour_SPlayerGetMainPlayer(players);
}

void* __fastcall Detour_ResetCameraActor(void* players) {
    DetourActiveGuard guard;
    if (auto* owner = CurrentProjectedContext()) {
        if (auto* player = owner->identity.player.load(std::memory_order_acquire); IsUnitLive(player)) return player;
    }
    return GetHostMainPlayer(players);
}

std::uint8_t __fastcall Detour_PlayerBuildController(void* players, void* player) {
    DetourActiveGuard guard;
    if (IsHostMainPlayer(players, player)) return 1U;
    auto* owner = g_players.FindAllyByPlayer(player);
    return owner && IsUnitLive(player) && !g_shutting_down.load(std::memory_order_acquire) &&
        !g_retiring_for_unload.load(std::memory_order_acquire) &&
        owner->identity.state.load(std::memory_order_acquire) == kStateWaitingInit;
}

std::uint8_t __fastcall Detour_PlayerInitialReset(void* players, void* player) {
    DetourActiveGuard guard;
    if (IsHostMainPlayer(players, player)) return 1U;
    auto* owner = g_players.FindAllyByPlayer(player);
    return owner && IsUnitLive(player) && !g_shutting_down.load(std::memory_order_acquire) &&
        !g_retiring_for_unload.load(std::memory_order_acquire) &&
        owner->identity.ctrl.load(std::memory_order_acquire) != nullptr;
}

std::uint8_t __fastcall Detour_PlayerRespawnActor(void* players, void* player) {
    DetourActiveGuard guard;
    if (IsHostMainPlayer(players, player)) return 1U;
    auto* owner = g_players.FindAllyByPlayer(player);
    return owner && ResolveLocalPlMaster(*owner, player);
}

std::uint8_t __fastcall Detour_ControllerPostCommandActor(void* players, void* player) {
    DetourActiveGuard guard;
    if (IsHostMainPlayer(players, player)) return 1U;
    auto* owner = CurrentProjectedContext();
    return owner && ResolveLocalPlMaster(*owner, player);
}

std::uint8_t __fastcall Detour_CanEvalTransitions(void* ctrl) {
    DetourActiveGuard guard;
    if (!ctrl) return 0;
    void* pl = CRefAt<void*>(ctrl, kOffPlMasterParentPtr);
    auto* slot = g_players.FindAllyByCtrl(ctrl);
    if (!slot) slot = g_players.FindAllyByPlayer(pl);
    if (slot) {
        auto& ctx = *slot;
        ctx.telemetry.trans_ticks.fetch_add(1, std::memory_order_relaxed);
        return 1;
    }
    if (!pl) return 0;
    void* sPl = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
    if (IsHostMainPlayer(sPl, pl)) {
        return 1;
    }
    return static_cast<std::uint8_t>((CRefAt<std::uint8_t>(pl, kOffUnitTagBit) >> 2) & 1U);
}

void __fastcall Detour_AStageFinalize(void* aStage) {
    DetourActiveGuard guard;
    if (!IsDispatchingQuestExit()) DespawnAllAlliesMainThread("stage_finalize");
    ClearInteractionStage();
    ResetFishingStage();
    ClearTimeEffectRequests();
    for (auto& unit : g_wwise_zone_units) unit.store(nullptr, std::memory_order_release);
    g_orig_stage_fin(aStage);
    ClearPendingCombatStates();
}

void __fastcall Detour_ALobbyFinalize(void* aLobby) {
    DetourActiveGuard guard;
    if (!IsDispatchingQuestExit()) DespawnAllAlliesMainThread("lobby_finalize");
    ClearTimeEffectRequests();
    for (auto& unit : g_wwise_zone_units) unit.store(nullptr, std::memory_order_release);
    g_orig_lobby_fin(aLobby);
    ClearPendingCombatStates();
}

void __fastcall Detour_RequestGesture(void* pl, std::uint32_t gestureId, std::uint8_t subFlag) {
    DetourActiveGuard guard;
    bool redirectedToFocus = false;
    if (pl && !g_players.FindAllyByPlayer(pl) && !g_shutting_down.load(std::memory_order_acquire)) {
        auto* focus = g_focus.GetControlFocusContext();
        if (!focus->IsHost() && IsHostMainPlayer(ReadGlobalPtr(g_base, kRvaGlobalSPlayer), pl)) {
            void* focusPl = focus->identity.player.load(std::memory_order_acquire);
            if (!focusPl || !IsUnitLive(focusPl)) return;
            SimContextScope scope(focus);
            g_orig_request_gesture(focusPl, gestureId, subFlag);
            pl = focusPl;
            redirectedToFocus = true;
        }
    }
    if (!redirectedToFocus) {
        g_orig_request_gesture(pl, gestureId, subFlag);
    }
    if (!pl || g_shutting_down.load(std::memory_order_acquire)) return;
    // Skip internal PlMaster::preMove auto-sheathe gesture replays (ctrl+0x1388 == 2);
    // ally runs its own DecayAutoSheatheItemQueue and must not be clobbered mid-MoveLine-10.
    const std::uintptr_t callerRva = reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - g_base;
    if (callerRva == kRvaRetPlMasterPreMoveReqGesture) return;

    auto* focusCtx = g_focus.GetControlFocusContext();
    if (g_players.FindByPlayer(pl) != focusCtx) return;
    RecordHostGestureRequest(gestureId, subFlag);

    g_players.ForEachActiveAlly([&](LocalPlayerContext& ctx) {
        if (!IsEffectiveMirrorMode(ctx)) return;
        if (!ctx.policy.mirror_sync_emotes.load(std::memory_order_relaxed)) return;

        void* ally = ctx.identity.player.load(std::memory_order_acquire);
        if (!ally || pl == ally || !IsUnitLive(ally)) return;

        {
            SimContextScope execScope(&ctx);
            g_orig_request_gesture(ally, gestureId, subFlag);
        }
        ctx.telemetry.emote_syncs.fetch_add(1, std::memory_order_relaxed);
        ctx.telemetry.last_emote_id.store(gestureId, std::memory_order_relaxed);
        Logf("[EMOTE] Mirrored gesture/pose id=%u sub=%u to ally.",
             static_cast<unsigned>(gestureId), static_cast<unsigned>(subFlag));
    });
}

void __fastcall Detour_RequestItem(void* ctrl, std::uint32_t itemId) {
    DetourActiveGuard guard;
    bool redirectedToFocus = false;
    if (ctrl && !g_players.FindAllyByCtrl(ctrl) && !g_shutting_down.load(std::memory_order_acquire)) {
        auto* focus = g_focus.GetControlFocusContext();
        if (!focus->IsHost()) {
            void* sPl = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
            void* host = sPl ? GetHostMainPlayer(sPl) : nullptr;
            if (host && CRefAt<void*>(host, kOffUPlayerHmCtrl) == ctrl) {
                const bool farcaster = itemId == 0x40U || itemId == 0xC8U;
                const bool nativeTool = itemId == 0x73U || itemId == 0x74U;
                if (itemId == 0U || (IsHostOnlyItemId(itemId) && !nativeTool &&
                    !(farcaster && focus->policy.enable_farcaster_warp.load(std::memory_order_relaxed)))) {
                    return;
                }
                void* allyCtrl = focus->identity.ctrl.load(std::memory_order_acquire);
                if (!allyCtrl) return;
                SimContextScope scope(focus);
                RefAt<std::uint8_t>(allyCtrl, 0x138DU) = CRefAt<std::uint8_t>(ctrl, 0x138DU);
                g_orig_request_item(allyCtrl, itemId);
                ctrl = allyCtrl;
                redirectedToFocus = true;
            }
        }
    }
    if (!redirectedToFocus) {
        g_orig_request_item(ctrl, itemId);
    }
    if (!ctrl || itemId == 0U || g_shutting_down.load(std::memory_order_acquire)) return;

    auto* focusCtx = g_focus.GetControlFocusContext();
    if (g_players.FindByCtrl(ctrl) != focusCtx) return;

    const std::uint8_t fromShortcut = CRefAt<std::uint8_t>(ctrl, 0x138DU);
    RecordHostItemRequest(itemId, fromShortcut != 0U);

    g_players.ForEachActiveAlly([&](LocalPlayerContext& ctx) {
        if (!IsEffectiveMirrorMode(ctx)) return;
        if (!ctx.policy.mirror_sync_items.load(std::memory_order_relaxed)) return;
        if (IsHostOnlyItemId(itemId)) return;

        void* ally = ctx.identity.player.load(std::memory_order_acquire);
        void* allyCtrl = ctx.identity.ctrl.load(std::memory_order_acquire);
        if (!ally || !allyCtrl || ctrl == allyCtrl || !IsUnitLive(ally)) return;
        if (CRefAt<char>(ally, kOffUPlayerIsHubMode) != 0) return;

        RefAt<std::uint8_t>(allyCtrl, 0x138DU) = fromShortcut;
        {
            SimContextScope execScope(&ctx);
            g_orig_request_item(allyCtrl, itemId);
        }
        ctx.policy.pending_mirror_item_id       = itemId;
        ctx.policy.pending_mirror_item_shortcut = fromShortcut;
        ctx.policy.pending_mirror_item_frames   = 30;

        ctx.telemetry.item_syncs.fetch_add(1, std::memory_order_relaxed);
        ctx.telemetry.last_item_id.store(itemId, std::memory_order_relaxed);
        Logf("[ITEM ] Mirrored item/tool id=%u (shortcut=%u) to ally.",
             static_cast<unsigned>(itemId), static_cast<unsigned>(fromShortcut));
    });
}

void* __fastcall Detour_GetPlSlave(void* pl) {
    DetourActiveGuard guard;
    if (!pl || g_players.FindAllyByPlayer(pl)) {
        return nullptr;
    }
    void* sPl = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
    if (IsHostMainPlayer(sPl, pl)) {
        return nullptr;
    }
    if (CRefAt<std::uint8_t>(pl, 0x8934U) != 0U) {
        return nullptr;
    }
    return CRefAt<void*>(pl, kOffUPlayerHmCtrl);
}

void* __fastcall Detour_GetPlSlave2(void* pl) {
    DetourActiveGuard guard;
    if (!pl || g_players.FindAllyByPlayer(pl)) {
        return nullptr;
    }
    void* sPl = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
    if (IsHostMainPlayer(sPl, pl)) {
        return nullptr;
    }
    return CRefAt<void*>(pl, kOffUPlayerHmCtrl);
}

void __fastcall Detour_STimeKillEffects(void* sTime) {
    DetourActiveGuard guard;
    if (IsSuppressingSTimeKill()) return;
    KillTimeEffects(sTime, g_orig_stime_kill_effects);
}

void __fastcall Detour_TimeEffectUpdate(void* time) {
    DetourActiveGuard guard;
    UpdateTimeEffectRequests(time, g_orig_time_effect_update);
}

void __fastcall Detour_TimeEffectReset(void* time) {
    DetourActiveGuard guard;
    RebuildTimeEffects(time, false);
}

void __fastcall Detour_StageTimeEffects(void* time) {
    DetourActiveGuard guard;
    RebuildTimeEffects(time, true);
}

void __fastcall Detour_PlayerDeath(void* pl) {
    DetourActiveGuard guard;
    auto* owner = g_players.FindByPlayer(pl);
    OwnedUnitContextScope scope(owner);
    PlayerPresentationScope presentation(owner, owner && owner->HasWorldAuthority() && ShouldForceHostFocus());
    if (owner) owner->identity.awaiting_respawn.store(true, std::memory_order_release);
    g_orig_player_death(pl);
}

float __fastcall Detour_PlayerCameraLens(void* cameraController) {
    DetourActiveGuard guard;
    auto* owner = FindCameraControllerContext(cameraController);
    SimContextScope scope(owner);
    PlayerPresentationScope presentation(owner, owner && owner->HasWorldAuthority() && ShouldForceHostFocus());
    return g_orig_player_camera_lens(cameraController);
}

void __fastcall Detour_StagePhaseOwner(void* stage, std::uint32_t phase, std::uint8_t force) {
    DetourActiveGuard guard;
    if (!CurrentContextHasWorldAuthority()) return;
    using FnSetStagePhase = void(__fastcall*)(void*, std::uint32_t, std::uint8_t);
    EngineFn<FnSetStagePhase>(g_base, kRvaFnStageSetCameraPhase)(stage, phase, force);
}

void __fastcall Detour_PlayerRespawn(void* pl) {
    DetourActiveGuard guard;
    OwnedUnitContextScope scope(g_players.FindByPlayer(pl));
    g_orig_player_respawn(pl);
}

void __fastcall Detour_PlayerControllerCleanup(void* ctrl) {
    DetourActiveGuard guard;
    SimContextScope scope(FindControllerContext(ctrl));
    g_orig_player_controller_cleanup(ctrl);
}

void __fastcall Detour_UPlayerResetState(void* pl, std::uint8_t isInit) {
    DetourActiveGuard guard;
    auto* owner = g_players.FindByPlayer(pl);
    SimContextScope scope(owner);
    PlayerPresentationScope presentation(owner, owner && owner->HasWorldAuthority() && ShouldForceHostFocus());
    RunNativePlayerReset(pl, isInit, g_orig_uplayer_reset_state);
}

void __fastcall Detour_PlayerRenderFade(void* render, float amount) {
    DetourActiveGuard guard;
    PreparePlayerRenderFade(render, amount);
}

void* __fastcall Detour_CopyHudNotification(void* callback, void* destination) {
    DetourActiveGuard guard;
    return CopyOwnedHudNotification(callback, destination);
}

void __fastcall Detour_ReceiveHudNotification(void* callback) {
    DetourActiveGuard guard;
    ReceiveHudNotification(callback);
}

void __fastcall Detour_HudEventCode(void* gui, std::int32_t code) {
    DetourActiveGuard guard;
    RecordHudEventCode(gui, code);
}

void* __fastcall Detour_CameraEventParticipant(void* players, std::uint32_t index) {
    DetourActiveGuard guard;
    using FnGet = void*(__fastcall*)(void*, std::uint32_t);
    auto* participant = EngineFn<FnGet>(g_base, kRvaFnCameraEventParticipant)(players, index);
    if (!IsPersonalCameraEvent()) return participant;
    auto* owner = CurrentSimContext();
    return owner && owner->identity.player.load(std::memory_order_acquire) == participant ? participant : nullptr;
}

void __fastcall Detour_RespawnAudioEvent(void* voice, void* event) {
    DetourActiveGuard guard;
    if (IsCurrentContextViewFocus()) EngineFn<void(__fastcall*)(void*, void*)>(g_base, kRvaFnRespawnAudioEvent)(voice, event);
}

void __fastcall Detour_RespawnAudioTransition(void* voice, void* stage, void* event) {
    DetourActiveGuard guard;
    if (IsCurrentContextViewFocus()) {
        EngineFn<void(__fastcall*)(void*, void*, void*)>(g_base, kRvaFnRespawnAudioTransition)(voice, stage, event);
    }
}


void __fastcall Detour_UMhGuiMove(void* gui) {
    DetourActiveGuard guard;
    const auto kind = ClassifyHudUnit(gui);
    if (kind == HudUnitKind::None || g_shutting_down.load(std::memory_order_acquire)) {
        g_orig_umhgui_move(gui);
        return;
    }
    auto* target = ResolveHudFocusContext(gui, kind);
    if (!target) {
        g_orig_umhgui_move(gui);
        return;
    }
    HudFocusScope hudScope(target);
    PrepareHudUnitForFocus(gui, kind, *target);
    g_orig_umhgui_move(gui);
}

void __fastcall Detour_UMhGuiMoveAfter(void* gui) {
    DetourActiveGuard guard;
    const auto kind = g_shutting_down.load(std::memory_order_acquire) ? HudUnitKind::None : ClassifyHudUnit(gui);
    HudFocusScope hudScope(ResolveHudFocusContext(gui, kind));
    g_orig_umhgui_move_after(gui);
}

void __fastcall Detour_StatusSideBarLoadStartMenu(void* sidebar) {
    DetourActiveGuard guard;
    RunStatusSideBarLoadStartMenu(sidebar, g_orig_status_sidebar_load_start_menu);
}

void __fastcall Detour_StatusSideBarRefresh(void* sidebar) {
    DetourActiveGuard guard;
    RunStatusSideBarRefresh(sidebar, g_orig_status_sidebar_refresh);
}

template<FnVoidPtr_t& Original>
void __fastcall RunHudCallback(void* gui) {
    DetourActiveGuard guard;
    const auto kind = ClassifyHudUnit(gui);
    auto* owner = ResolveHudFocusContext(gui, kind);
    HudFocusScope scope(owner);
    if (owner) PrepareHudUnitForFocus(gui, kind, *owner);
    Original(gui);
}

void __fastcall Detour_HudMessage(void* gui, void* message) {
    DetourActiveGuard guard;
    RunOwnedHudMessage(gui, message, g_orig_hud_message);
}

void __fastcall Detour_HudTutorialMessage(void* gui, void* message) {
    DetourActiveGuard guard;
    RunOwnedHudMessage(gui, message, g_orig_hud_tutorial_message);
}

void __fastcall Detour_HudTutorialPartsMessage(void* gui, void* message) {
    DetourActiveGuard guard;
    RunOwnedHudMessage(gui, message, g_orig_hud_tutorial_parts_message);
}

void __fastcall Detour_ScheduleHudOperation(void* gui) {
    DetourActiveGuard guard;
    ScheduleHudOperation(gui, g_orig_schedule_hud_operation);
}

void __fastcall Detour_QueueSelectWindow(void* gui, void* request) {
    DetourActiveGuard guard;
    QueueSelectWindow(gui, request, g_orig_hud_select_window_queue);
}

void __fastcall Detour_HudClose(void* gui) {
    DetourActiveGuard guard;
    if (CanRunHudSessionOperation()) g_orig_hud_close(gui);
}

void* ResolveViewFocusPlayer(void* excludingPl, bool liveFocus) {
    void* sPl = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
    if (!g_shutting_down.load(std::memory_order_acquire)) {
        const auto* focus = liveFocus ? g_focus.GetViewFocusContext() : CurrentViewFocusContext();
        if (focus && !focus->ResidesInNativeSingletons() && focus->IsActive()) {
            void* ally = focus->identity.player.load(std::memory_order_acquire);
            if (ally && ally != excludingPl && IsUnitLive(ally)) return ally;
        }
    }
    void* host = sPl ? GetHostMainPlayer(sPl) : nullptr;
    return (host && host != excludingPl && IsUnitLive(host)) ? host : nullptr;
}

void __fastcall Detour_UGuiHudSlingerApplyMsg(void* gui, void* slingerHolder, std::int32_t mode) {
    DetourActiveGuard guard;
    void* ownerPl = slingerHolder ? CRefAt<void*>(slingerHolder, kOffSlingerHolderOwner) : nullptr;
    void* viewedPl = ResolveViewFocusPlayer();
    if (ownerPl && viewedPl && ownerPl != viewedPl) return;
    g_orig_ugui_hud_slinger_apply_msg(gui, slingerHolder, mode);
}

void __fastcall Detour_SMhWwiseUpdateListener(void* mgr) {
    DetourActiveGuard guard;
    RebindAudioFocus(nullptr, nullptr, true);
    g_orig_smhwwise_update_listener(mgr);
}

void __fastcall Detour_SWwiseBgmManagerMove(void* mgr) {
    DetourActiveGuard guard;
    RebindAudioFocus(mgr, nullptr, false);
    g_orig_swwise_bgm_move(mgr);
}

void __fastcall Detour_SWwiseSpacialDataMove(void* spacial) {
    DetourActiveGuard guard;
    RebindAudioFocus(nullptr, nullptr, true);
    g_orig_swwise_spacial_move(spacial);
}

void* __fastcall Detour_SCameraWorldToScreen(void* outXY, const float* worldPos, std::int32_t viewportIdx) {
    DetourActiveGuard guard;
    return g_orig_scamera_world_to_screen(outXY, worldPos, viewportIdx);
}

void __fastcall Detour_SMhGuiShowPopIcon(void* sGui, void* popParam) {
    DetourActiveGuard guard;
    if (!IsCurrentContextViewFocus()) return;
    g_orig_smhgui_show_pop_icon(sGui, popParam);
}

void __fastcall Detour_SMhGuiHidePopIcon(void* sGui) {
    DetourActiveGuard guard;
    const std::uintptr_t callerRva =
        reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - g_base;
    if ((callerRva == 0x179F3AEU || callerRva == 0x179F41EU ||
         callerRva == 0x179F48EU || callerRva == 0x1CECC35U ||
         callerRva == 0x1CF38A6U || callerRva == 0x1CF3ACFU) &&
        !IsCurrentContextViewFocus()) {
        return;
    }
    if (!sGui) return;
    const bool lockFlag = CRefAt<std::uint8_t>(sGui, 0x30U) != 0U ||
                          CRefAt<std::uint8_t>(reinterpret_cast<const void*>(g_base), kRvaGlobalCSystemLockFlag) != 0U;
    if (lockFlag) {
        EnterCriticalSection(&RefAt<CRITICAL_SECTION>(sGui, 0x08U));
    }
    if (void* popIcon = CRefAt<void*>(sGui, kOffSMhGuiHudPopIcon); popIcon && IsUnitLive(popIcon)) {
        RefAt<std::uint8_t>(popIcon, 0x2E69U) = 1U;
        RefAt<std::uint8_t>(popIcon, 0x2E6BU) = 1U;
    }
    EngineFn<FnVoidPtr_t>(g_base, kRvaFnCSystemUnlock)(sGui);
}

void __fastcall Detour_CCamShakeMgrUpdate(void* shakeMgr) {
    DetourActiveGuard guard;
    UpdatePlayerCameraShakes(shakeMgr, g_orig_ccamshakemgr_update);
}

void __fastcall Detour_SMhGuiProcessRadialItem(void* sGui) {
    DetourActiveGuard guard;
    if (g_shutting_down.load(std::memory_order_acquire)) {
        g_orig_smhgui_process_radial_item(sGui);
        return;
    }
    ProcessRadialItemForFocus(sGui, *g_focus.GetControlFocusContext(), g_orig_smhgui_process_radial_item);
}

void __fastcall Detour_SMhGuiUpdateItemBar(void* sGui) {
    DetourActiveGuard guard;
    const bool focusHud = !g_shutting_down.load(std::memory_order_acquire);
    HudFocusScope hudScope(focusHud ? g_focus.GetControlFocusContext() : nullptr);
    g_orig_smhgui_update_item_bar(sGui);
}

LocalPlayerContext* RadialCraftFocusContext() {
    if (g_shutting_down.load(std::memory_order_acquire) || CurrentSimContext() || CurrentHudFocusContext()) {
        return nullptr;
    }
    return g_focus.GetControlFocusContext();
}

std::uint8_t __fastcall Detour_RadialCraftCanMake(std::uint32_t itemId) {
    DetourActiveGuard guard;
    HudFocusScope hudScope(RadialCraftFocusContext());
    return g_orig_radial_craft_can_make(itemId);
}

void __fastcall Detour_RadialCraftSetup(void* uiCraft, std::uint32_t recipeId, std::int32_t mode) {
    DetourActiveGuard guard;
    HudFocusScope hudScope(RadialCraftFocusContext());
    g_orig_radial_craft_setup(uiCraft, recipeId, mode);
}

void __fastcall Detour_RadialCraftRun(void* uiCraft, std::uint8_t craftAll) {
    DetourActiveGuard guard;
    HudFocusScope hudScope(RadialCraftFocusContext());
    g_orig_radial_craft_run(uiCraft, craftAll);
}


void __fastcall Detour_SMhGuiSelectAmmoItem(void* sGui, std::uint32_t ammoItemId) {
    DetourActiveGuard guard;
    auto* actor = CurrentHudFocusContext();
    if (!actor) actor = CurrentSimContext();
    if (!actor) actor = &g_players.Host();
    SelectAmmoItemForFocus(sGui, ammoItemId, *actor, g_orig_smhgui_select_ammo);
}

void __fastcall Detour_HudItemWinPaintAmmo(void* itemWindow) {
    DetourActiveGuard guard;
    const auto* actor = CurrentHudFocusContext();
    if (actor && actor != g_focus.GetControlFocusContext()) return;
    g_orig_hud_item_win_paint_ammo(itemWindow);
}

void __fastcall Detour_WideRangeParamsCall(void* caster, std::uint32_t item,
                                            float* radius, float* multiplier) {
    DetourActiveGuard guard;
    WideRangeParamsAndLocalDelivery(caster, item, radius, multiplier);
}

void __fastcall Detour_CatEntrust(void* ctrl) {
    DetourActiveGuard guard;
    CatEntrust(ctrl, g_orig_cat_entrust);
}

void __fastcall Detour_UPlayerConsumeItem(void* pl, std::int32_t count) {
    DetourActiveGuard guard;
    auto* ctx = g_players.FindByPlayer(pl);
    SimContextScope execScope(ctx);
    g_orig_uplayer_consume_item(pl, count);
}


std::int32_t __fastcall Detour_ModifyItemPouch(std::uint32_t itemId, std::int32_t delta,
                                               std::int32_t mode, std::uint64_t p4) {
    DetourActiveGuard guard;
    auto* slot = PinnedPouchContext();
    if (!slot) slot = CurrentIsolatedSaveContext();
    if (slot) {
        if (mode == 0 && delta < 0 && !slot->policy.use_virtual_pouch.load(std::memory_order_relaxed)) {
            if (p4) *reinterpret_cast<std::uint32_t*>(p4) = 1U;
            return 0;
        }
        return slot->inventory.pouch.ModifyNative(itemId, delta, mode, p4, g_orig_modify_item_pouch);
    }
    const std::int32_t ret = g_orig_modify_item_pouch(itemId, delta, mode, p4);
    if (mode == 0 && delta > 0 && !g_shutting_down.load(std::memory_order_acquire)) {
        const std::uintptr_t callerRva =
            reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - g_base;
        if (callerRva >= 0x1D476A0U && callerRva < 0x1D47E00U) {
            // Camp Tent item loadout restock -> queue WorkingSave pouch snapshot refill
            g_players.ForEachActiveAlly([](LocalPlayerContext& ctx) {
                if (IsEffectiveMirrorMode(ctx)) {
                    ctx.identity.req_refill_pouch.store(true, std::memory_order_release);
                }
            });
        }
    }
    return ret;
}

void __fastcall Detour_PouchCampHudRefreshFn(void* gui) {
    DetourActiveGuard guard;
    const auto* owner = PinnedPouchContext();
    if (!owner) owner = CurrentIsolatedSaveContext();
    if (!owner || owner == CurrentControlFocusContext()) {
        if (g_orig_pouch_camp_hud_refresh_fn) {
            g_orig_pouch_camp_hud_refresh_fn(gui);
        } else {
            EngineFn<FnVoidPtr_t>(g_base, kRvaFnPouchCampHudRefresh)(gui);
        }
    }
}

void __fastcall Detour_PouchCampHudRefresh(void* gui) {
    Detour_PouchCampHudRefreshFn(gui);
}

void __fastcall Detour_ApplyPouchHudRefresh(void* closure) {
    DetourActiveGuard guard;
    ApplyPouchHudRefreshForFocus(closure, g_orig_apply_pouch_hud_refresh);
}

void __fastcall Detour_RadialShortcutRefresh(void* shortcutGui) {
    DetourActiveGuard guard;
    RefreshRadialShortcutForFocus(shortcutGui);
}

void __fastcall Detour_SPlayerOnNetMemberJoin(void* sPl, std::int32_t memberIdx, std::uint32_t session) {
    DetourActiveGuard guard;
    g_orig_splayer_on_net_member_join(sPl, memberIdx, session);
    ReconcileAllySessionMemberIndices(sPl);
}

void RunWeaponMove(FnVoidPtr_t original, void* weapon) {
    DetourActiveGuard guard;
    RunObjectTick(weapon, original, ObjectBoundary::Object);
}

void __fastcall Detour_UWp00_01Move(void* wp) {
    RunWeaponMove(g_orig_uwp00_01_move, wp);
}

void __fastcall Detour_UWp02_03Move(void* wp) {
    RunWeaponMove(g_orig_uwp02_03_move, wp);
}

void __fastcall Detour_UWp02Move(void* wp) {
    RunWeaponMove(g_orig_uwp02_move, wp);
}

void __fastcall Detour_UHumanClawInit(void* claw) {
    DetourActiveGuard guard;
    auto* ctx = g_players.FindByPlayer(CRefAt<void*>(claw, kOffHumanClawOwnerPlayer));
    SimContextScope execScope(ctx);
    g_orig_uhuman_claw_init(claw);
}

void __fastcall Detour_UHumanClawMove(void* claw) {
    RunWeaponMove(g_orig_uhuman_claw_move, claw);
}

void __fastcall Detour_UWp08Move(void* wp) {
    RunWeaponMove(g_orig_uwp08_move, wp);
}

void __fastcall Detour_UWp04Move(void* wp) {
    RunWeaponMove(g_orig_uwp04_move, wp);
}

void __fastcall Detour_UWp05Move(void* wp) {
    RunWeaponMove(g_orig_uwp05_move, wp);
}

void __fastcall Detour_UWp06Move(void* wp) {
    RunWeaponMove(g_orig_uwp06_move, wp);
}

void __fastcall Detour_UWp07Move(void* wp) {
    RunWeaponMove(g_orig_uwp07_move, wp);
}

void __fastcall Detour_UWp09AMove(void* wp) {
    RunWeaponMove(g_orig_uwp09a_move, wp);
}

void __fastcall Detour_UWp09BMove(void* wp) {
    RunWeaponMove(g_orig_uwp09b_move, wp);
}

void __fastcall Detour_UWp10Move(void* wp) {
    RunWeaponMove(g_orig_uwp10_move, wp);
}

void __fastcall Detour_UWp10InsectMove(void* insect) {
    RunWeaponMove(g_orig_uwp10_insect_move, insect);
}

void __fastcall Detour_UWp10InsectOuterMove(void* insect) {
    RunWeaponMove(g_orig_uwp10_insect_outer_move, insect);
}

void __fastcall Detour_UWp11Move(void* wp) {
    RunWeaponMove(g_orig_uwp11_move, wp);
}

void __fastcall Detour_UWp11LateMove(void* wp) {
    RunWeaponMove(g_orig_uwp11_late_move, wp);
}

void __fastcall Detour_UWp12UpdateScopeZoom(void* wp) {
    RunWeaponMove(g_orig_uwp12_update_scope_zoom, wp);
}

std::int32_t __fastcall Detour_ScopeMouseWheel(void* mouse) {
    DetourActiveGuard guard;
    return ReadScopeMouseWheel(mouse);
}

void __fastcall Detour_UWpBowgunMove(void* wp) {
    RunWeaponMove(g_orig_uwp_bowgun_move, wp);
}

template<FnUnitOnMessage_t& Original, std::size_t FirstPassive = kOffUGimmickPassiveObj,
         std::size_t SecondPassive = FirstPassive, bool BorrowPassiveStatus = true>
void __fastcall DispatchGimmickMessage(void* gm, void* msg) {
    DetourActiveGuard guard;
    LocalPlayerContext* sender = nullptr;
    std::uint32_t msgId = 0U;
    if (HandleAllyGimmickOnMessage(gm, msg, sender, msgId)) return;
    MessageContextScope messageScope(nullptr, sender);
    SimContextScope execScope(sender, kSimFlagNone, 0.0f, sender != nullptr);
    if (sender && msgId == 0x2EU && BorrowPassiveStatus) {
        auto& first = RefAt<std::uint16_t>(gm, FirstPassive + 0x7AU);
        auto& second = RefAt<std::uint16_t>(gm, SecondPassive + 0x7AU);
        const auto savedFirst = first;
        const auto savedSecond = second;
        Original(gm, msg);
        first = savedFirst;
        second = savedSecond;
    } else {
        Original(gm, msg);
    }
}

void __fastcall Detour_UGimmickOnMessage(void* gm, void* msg) {
    DispatchGimmickMessage<g_orig_ugimmick_on_message, kOffUGimmickPassiveObj, kOffUGimmickPassiveObj, false>(gm, msg);
}

void __fastcall Detour_UGmBatteryMove(void* battery) {
    DetourActiveGuard guard;
    RunBatteryUpdate(battery, g_orig_ugmbattery_move);
}

FnVoidPtr_t g_orig_passive_registration = nullptr;
void __fastcall Detour_RegisterActorPassives(void* controller) {
    DetourActiveGuard guard;
    RegisterActorPassives(controller, g_orig_passive_registration);
}

std::uint8_t __fastcall Detour_BatteryOccupant(void* players, void* occupant) {
    DetourActiveGuard guard;
    if (const auto* actor = CurrentProjectedContext()) {
        return IsUnitLive(occupant) && actor->identity.player.load(std::memory_order_acquire) == occupant;
    }
    return IsHostMainPlayer(players, occupant) ? 1U : 0U;
}
void __fastcall Detour_UAnimal036UpdateAimCol(void* beetle) {
    DetourActiveGuard guard;
    UpdateWedgeCollider(beetle, g_orig_uanimal036_update_aim_col);
}
void __fastcall Detour_UAnimal036OnMessage(void* beetle, void* msg) {
    DetourActiveGuard guard;
    RunWedgeMessage(beetle, msg, g_orig_uanimal036_on_message);
}

std::int32_t __fastcall Detour_WedgeScore(void* beetle) {
    DetourActiveGuard guard;
    return EvaluateWedgeScore(beetle);
}

FnVoidPtr_t g_orig_gimmick_broadcast = nullptr;

void __fastcall Detour_GimmickBroadcast(void* gimmicks) {
    DetourActiveGuard guard;
    DeliverGimmickBroadcasts(gimmicks, g_orig_gimmick_broadcast);
}

std::uint8_t __fastcall Detour_GimmickBroadcastRequest(void* players, void* player) {
    DetourActiveGuard guard;
    return RequestGimmickBroadcast(players, player);
}
FnUEnemyLifeRideReq_t g_orig_life_ride_assign = nullptr;
FnVoidPtr_t g_orig_life_ride_update = nullptr;
FnUnitOnMessage_t g_orig_timeline_time_end = nullptr;
FnUnitOnMessage_t g_orig_timeline_time_start = nullptr;
FnUnitOnMessage_t g_orig_timeline_event = nullptr;
FnVoidPtr_t g_orig_pop_icon_update = nullptr;

void __fastcall Detour_LifeRideAssign(void* manager, void* player) {
    DetourActiveGuard guard;
    AssignLifeRideOccupant(manager, player, g_orig_life_ride_assign);
}

void __fastcall Detour_LifeRideUpdate(void* manager) {
    DetourActiveGuard guard;
    UpdateLifeRideOccupancy(manager, g_orig_life_ride_update);
}

template<FnUnitOnMessage_t& Original>
void __fastcall Detour_TimelineInteraction(void* receiver, void* command) {
    DetourActiveGuard guard;
    RunTimelineInteraction(receiver, command, Original);
}

void __fastcall Detour_PopIconUpdate(void* widget) {
    DetourActiveGuard guard;
    HudFocusScope view(CurrentViewFocusContext());
    g_orig_pop_icon_update(widget);
}

void __fastcall Detour_LifeRidePacket(void* network, void* packet, std::uint32_t session) {
    DetourActiveGuard guard;
    SendLifeRidePacket(network, packet, session);
}

std::uint8_t __fastcall Detour_FarcasterComplete(void* players, void* player) {
    DetourActiveGuard guard;
    return CanCompleteFarcaster(players, player);
}

std::uint8_t __fastcall Detour_IsLocalActor(void* players, void* player) {
    DetourActiveGuard guard;
    return FindLiveLocalActor(player) != nullptr || IsHostMainPlayer(players, player);
}

std::uint8_t __fastcall Detour_WorldServiceActor(void* players, void* player) {
    DetourActiveGuard guard;
    if (auto* actor = FindLiveLocalActor(player)) {
        return actor->CanInteractWorldServices() ? 1U : 0U;
    }
    return IsHostMainPlayer(players, player) ? 1U : 0U;
}

void* __fastcall Detour_InteractionController(void* player) {
    DetourActiveGuard guard;
    if (IsUnitLive(player)) {
        if (auto* actor = g_players.FindByPlayer(player)) return ResolveLocalPlMaster(*actor, player);
    }
    return Detour_GetHmControllerIfMainPlayer(player);
}

void __fastcall Detour_InteractionHint(void* gui, std::uint32_t hint, std::uint8_t flags) {
    DetourActiveGuard guard;
    if (IsCurrentContextViewFocus()) {
        using Hint = void(__fastcall*)(void*, std::uint32_t, std::uint8_t);
        EngineFn<Hint>(g_base, kRvaFnInteractionHint)(gui, hint, flags);
    }
}

void* __fastcall Detour_ViewedActor(void* players) {
    DetourActiveGuard guard;
    if (void* viewed = ResolveViewFocusPlayer()) return viewed;
    return GetHostMainPlayer(players);
}

std::uint8_t __fastcall Detour_ViewedListenerActor(void* players, void* player) {
    DetourActiveGuard guard;
    if (const auto* viewed = ResolveViewFocusPlayer()) return viewed == player ? 1U : 0U;
    return IsHostMainPlayer(players, player) ? 1U : 0U;
}

using CaptureDisplayFn = void(__fastcall*)(void*, void*, std::uint32_t);
CaptureDisplayFn g_orig_capture_display = nullptr;

void __fastcall Detour_CaptureActor(void* controller) {
    DetourActiveGuard guard;
    auto* owner = FindControllerContext(controller);
    SimContextScope actor(owner, kSimFlagNone, 0.0f, owner != nullptr);
    SourceContextScope source(owner, owner != nullptr);
    EngineFn<FnVoidPtr_t>(g_base, kRvaFnCaptureOperation)(controller);
}

void __fastcall Detour_CaptureDisplay(void* gui, void* result, std::uint32_t flags) {
    DetourActiveGuard guard;
    if (IsCurrentContextViewFocus()) g_orig_capture_display(gui, result, flags);
}

void __fastcall Detour_CaptureClearDisplay(void* state, std::uint32_t reason) {
    DetourActiveGuard guard;
    if (IsCurrentContextViewFocus()) {
        EngineFn<FnVoidPtrU32_t>(g_base, kRvaFnCaptureClearDisplay)(state, reason);
    }
}

FnUPlayerU8_t g_orig_ballista_action = nullptr;
std::uint8_t __fastcall Detour_BallistaAction(void* action) {
    DetourActiveGuard guard;
    auto* player = CRefAt<void*>(action, 0x28U);
    auto* owner = IsUnitLive(player) ? g_players.FindByPlayer(player) : nullptr;
    SimContextScope actor(owner, kSimFlagNone, 0.0f, owner != nullptr);
    return g_orig_ballista_action(action);
}

void __fastcall Detour_PlayerSetupVisual(void* unit) {
    DetourActiveGuard guard;
    if (IsCurrentContextViewFocus()) EngineFn<FnVoidPtr_t>(g_base, kRvaFnPlayerSetupVisual)(unit);
}

FnVoidPtr_t g_orig_fishing_cast = nullptr;
FnVoidPtr_t g_orig_fishing_release = nullptr;
FnUPlayerU8_t g_orig_fishing_bite = nullptr;
FnUPlayerU8_t g_orig_fishing_reel = nullptr;
void(__fastcall* g_orig_fishing_pulse)(void*, std::uint8_t) = nullptr;
void(__fastcall* g_orig_fishing_profile)(void*, const void*) = nullptr;

void __fastcall Detour_FishingCast(void* controller) {
    DetourActiveGuard guard;
    CastFishingLine(controller, g_orig_fishing_cast);
}

void __fastcall Detour_FishingRelease(void* controller) {
    DetourActiveGuard guard;
    ReleaseFishingLine(controller, g_orig_fishing_release);
}

void __fastcall Detour_FishingPrepare(void* controller) {
    DetourActiveGuard guard;
    PrepareFishingCast(controller);
}

void __fastcall Detour_FishingHooked(void* fishing) {
    DetourActiveGuard guard;
    SetFishingHooked(fishing);
}

void* __fastcall Detour_FishingPlayer(void* players) {
    DetourActiveGuard guard;
    return ResolveFishingPlayer(players);
}

template<FnUPlayerU8_t& Original>
std::uint8_t __fastcall Detour_FishingFish(void* fish) {
    DetourActiveGuard guard;
    return UpdateFishingFish(fish, Original);
}

void __fastcall Detour_FishingPulse(void* fishing, std::uint8_t vibration) {
    DetourActiveGuard guard;
    RunFishingPulse(fishing, vibration, g_orig_fishing_pulse);
}

void __fastcall Detour_FishingProfile(void* fishing, const void* profile) {
    DetourActiveGuard guard;
    ApplyFishingProfile(fishing, profile, g_orig_fishing_profile);
}

FnVoidPtr_t g_orig_camp_food_sit = nullptr;
FnVoidPtr_t g_orig_camp_food_eat = nullptr;
FnVoidPtr_t g_orig_house_bed_begin = nullptr;
FnVoidPtr_t g_orig_house_bed_end = nullptr;
using WeaponChangeFn = void(__fastcall*)(void*, std::uint32_t, std::uint32_t);
WeaponChangeFn g_orig_change_weapon = nullptr;
using SoundEquipFn = void(__fastcall*)(void*, std::int32_t, std::uint8_t);
SoundEquipFn g_orig_player_sound_equip = nullptr;
FnUPlayerU8_t g_orig_quest_time_action = nullptr;

template<FnVoidPtr_t& Original>
void __fastcall Detour_ActorInteraction(void* action) {
    DetourActiveGuard guard;
    RunActorInteraction(action, Original);
}

std::uint8_t __fastcall Detour_HouseBedOwner(void* players, void* player) {
    DetourActiveGuard guard;
    return CanRegisterHouseBed(players, player);
}

void __fastcall Detour_PlayerChangeWeapon(void* player, std::uint32_t type, std::uint32_t id) {
    DetourActiveGuard guard;
    auto* actor = IsUnitLive(player) ? g_players.FindByPlayer(player) : nullptr;
    SimContextScope scope(actor, kSimFlagNone, 0.0f, actor != nullptr);
    PlayerPresentationScope presentation(actor);
    g_orig_change_weapon(player, type, id);
}

void __fastcall Detour_PlayerSoundEquip(void* player, std::int32_t kind, std::uint8_t flags) {
    DetourActiveGuard guard;
    auto* actor = IsUnitLive(player) ? g_players.FindByPlayer(player) : nullptr;
    SimContextScope scope(actor);
    g_orig_player_sound_equip(player, kind, flags);
    if (actor && IsUnitLive(player)) RecordSoundEquip(*actor, player);
}

std::uint8_t __fastcall Detour_QuestTimeAction(void* action) {
    DetourActiveGuard guard;
    return RunQuestTimeAction(action, g_orig_quest_time_action);
}
std::uint8_t __fastcall Detour_QuestTimeAuthority(void* players, void* player) {
    DetourActiveGuard guard;
    return RecordQuestTimeForActor(players, player);
}
void __fastcall Detour_QuestTimeLed(void* device, std::uint32_t event) {
    DetourActiveGuard guard;
    RecordLedRequest(device, event, 0U, false);
}

FnUnitOnMessage_t g_orig_ugm005_on_message = nullptr;
void __fastcall Detour_UGm005OnMessage(void* gm, void* msg) {
    DetourActiveGuard guard;
    RunOverlapGimmick(gm, msg, g_orig_ugm005_on_message);
}

void __fastcall Detour_UGm000OnMessage(void* gm, void* msg) {
    DetourActiveGuard guard;
    RunGatherMessage(gm, msg, g_orig_ugm000_on_message);
}

void* (__fastcall* g_orig_pop_pick_construct)(void*) = nullptr;
FnUnitOnMessage_t g_orig_pop_pick_populate = nullptr;

void* __fastcall Detour_PopPickConstruct(void* pick) {
    DetourActiveGuard guard;
    InitializeScenePick(pick);
    return g_orig_pop_pick_construct(pick);
}

void __fastcall Detour_PopPickPopulate(void* pick, void* lottery) {
    DetourActiveGuard guard;
    PopulateScenePick(pick, lottery, g_orig_pop_pick_populate);
}

std::uint32_t __fastcall Detour_PopPickRandom(void* seed) {
    DetourActiveGuard guard;
    return RollSceneLoot(seed);
}
const void* __fastcall Detour_PopPickPeek(void* native) {
    DetourActiveGuard guard;
    return PeekActorPick(native);
}

void* __fastcall Detour_PopPickDequeue(void* native, void* output) {
    DetourActiveGuard guard;
    return DequeueScenePick(native, output);
}

NativeLootGrant g_orig_pop_pick_grant = nullptr;

void* __fastcall Detour_PopPickGrant(void* output, std::uint32_t item, std::uint32_t quantity) {
    DetourActiveGuard guard;
    if (auto* actor = PinnedPouchContext()) {
        if (actor->UsesIsolatedSave()) {
            return actor->inventory.pouch.GrantNative(output, item, quantity, g_orig_pop_pick_grant);
        }
    } else if (auto* isolated = CurrentIsolatedSaveContext()) {
        return isolated->inventory.pouch.GrantNative(output, item, quantity, g_orig_pop_pick_grant);
    }
    return g_orig_pop_pick_grant(output, item, quantity);
}

bool IsWorkingSave(const void* save);

std::int32_t __fastcall Detour_PopPickQuestCredit(void* quest, std::uint32_t item, std::int32_t count, std::int32_t mode) {
    const DetourActiveGuard guard;
    const auto* actor = PinnedPouchContext();
    if (actor ? !actor->HasWorldAuthority() : !CurrentContextHasWorldAuthority()) return 0;
    using Credit = decltype(&Detour_PopPickQuestCredit);
    return EngineFn<Credit>(g_base, kRvaFnPopPickQuestCredit)(quest, item, count, mode);
}

void __fastcall Detour_PopPickPouchFullSwap(void* gui, void* ownerGui, const void* itemAndQty) {
    const DetourActiveGuard guard;
    const auto* actor = PinnedPouchContext();
    if (actor ? (!actor->HasWorldAuthority() || actor->UsesIsolatedSave())
              : (!CurrentContextHasWorldAuthority() || CurrentIsolatedSaveContext() != nullptr)) {
        return;
    }
    using Swap = decltype(&Detour_PopPickPouchFullSwap);
    EngineFn<Swap>(g_base, kRvaFnPopPickPouchFullSwap)(gui, ownerGui, itemAndQty);
}

using FnBountyAdvance_t = void(__fastcall*)(void* predicate, std::uint32_t param2, std::uint32_t param3, float amount);
FnBountyAdvance_t g_orig_bounty_advance = nullptr;

void __fastcall Detour_BountyAdvance(void* predicate, std::uint32_t param2, std::uint32_t param3, float amount) {
    const DetourActiveGuard guard;
    const auto* actor = PinnedPouchContext();
    if (actor ? (!actor->HasWorldAuthority() || actor->UsesIsolatedSave())
              : (!CurrentContextHasWorldAuthority() || CurrentIsolatedSaveContext() != nullptr)) {
        return;
    }
    g_orig_bounty_advance(predicate, param2, param3, amount);
}

void __fastcall Detour_CarveGuidingLandsLure(void* save, std::uint32_t monsterId, std::uint8_t flag) {
    const DetourActiveGuard guard;
    if (!CurrentContextHasWorldAuthority() || IsWorkingSave(save)) return;
    using Lure = decltype(&Detour_CarveGuidingLandsLure);
    EngineFn<Lure>(g_base, kRvaFnCarveGuidingLandsLure)(save, monsterId, flag);
}

FnEmPopHolderCanCarve_t g_orig_can_carve = nullptr;
FnUnitOnMessage_t g_orig_retire_carve_resource = nullptr;

std::uint8_t __fastcall Detour_CanActorCarve(void* holder, std::uint32_t variant) {
    DetourActiveGuard guard;
    return CanActorCarve(holder, variant, g_orig_can_carve);
}

void __fastcall Detour_RetireCarveResource(void* enemy, void* unit) {
    DetourActiveGuard guard;
    RetireCarveResource(enemy, unit, g_orig_retire_carve_resource);
}

std::uint8_t __fastcall Detour_WorldAuthorityPlayer(void* players, void* player) {
    DetourActiveGuard guard;
    return IsHostMainPlayer(players, player) ? 1U : 0U;
}


void __fastcall Detour_NativeCarveCommit(void* holder) {
    DetourActiveGuard guard;
    CommitActorCarve(holder);
}

template<std::uintptr_t Target>
void __fastcall Detour_GatherDisable(void* gimmick) {
    DetourActiveGuard guard;
    DisableGatherResource(gimmick, Target);
}

void __fastcall Detour_UEnemyOnMessage(void* enemy, void* msg) {
    DetourActiveGuard guard;
    RunCarveMessage(enemy, msg, g_orig_uenemy_on_message);
}
void __fastcall Detour_UEmDetachPartsOnMessage(void* part, void* msg) {
    DetourActiveGuard guard;
    RunCarveMessage(part, msg, g_orig_uem_detach_parts_on_message);
}
void __fastcall Detour_SPlayerSetAreaSlot(void* sPl, std::uint64_t steamId, std::int32_t areaVal) {
    DetourActiveGuard guard;
    if (!CurrentContextHasWorldAuthority()) {
        return;
    }
    g_orig_splayer_set_area_slot(sPl, steamId, areaVal);
}

void __fastcall Detour_SendShellBreakableDmg(void* enemy, void* shell, std::uint8_t dmg) {
    DetourActiveGuard guard;
    const auto* source = GetShellDamageSourceContext();
    const auto* actor = CurrentSimContext();
    if ((actor && !actor->HasNetworkAuthority()) || (source && !source->HasNetworkAuthority())) return;
    g_orig_send_shell_breakable_dmg(enemy, shell, dmg);
}

void __fastcall Detour_UEnemyLifeRideRequest(void* enemy, void* player) {
    DetourActiveGuard guard;
    RunLifeRideRequest(enemy, player, g_orig_uenemy_life_ride_request);
}
void __fastcall Detour_CBtnMsgCancelSlot1(void* btnMsg) {
    DetourActiveGuard guard;
    CancelInteraction(btnMsg, g_orig_cbtnmsg_cancel_slot1);
}
void __fastcall Detour_SActBtnMove(void* sActBtn) {
    DetourActiveGuard guard;
    MoveInteractionSlots(sActBtn, g_orig_sactbtn_move, g_orig_sactbtn_push_candidate);
}
void __fastcall Detour_SActBtnPushCandidate(void* sActBtn, void* passiveObj, const float* pos3) {
    DetourActiveGuard guard;
    QueueInteraction(sActBtn, passiveObj, pos3);
}
FnVoidPtr_t g_orig_passive_check = nullptr;
FnVoidPtr_t g_orig_actbtn_reset_registry = nullptr;
RegisterInteractionFn g_orig_actbtn_register = nullptr;

void __fastcall Detour_PassiveCheck(void* passive) {
    DetourActiveGuard guard;
    CheckInteractionPassive(passive, g_orig_passive_check);
}

void __fastcall Detour_ActBtnResetRegistry(void* registry) {
    DetourActiveGuard guard;
    ResetInteractionRegistry(registry, g_orig_actbtn_reset_registry);
}

std::uint32_t __fastcall Detour_ActBtnRegister(void* registry, std::uint32_t priority,
                                              std::uint32_t slot, void* owner) {
    DetourActiveGuard guard;
    return RegisterInteraction(registry, priority, slot, owner, g_orig_actbtn_register);
}

void __fastcall Detour_ActBtnUpdatePrompt(void* hud, float dt, void* query) {
    DetourActiveGuard guard;
    if (IsCurrentContextViewFocus() && hud) {
        using Update = void(__fastcall*)(void*, float, void*);
        EngineFn<Update>(g_base, kRvaFnActBtnUpdatePrompt)(hud, dt, query);
    }
}

void __fastcall Detour_SActBtnHudReset(void* hud) {
    DetourActiveGuard guard;
    if (IsCurrentContextViewFocus()) g_orig_sactbtn_hud_reset(hud);
}

void __fastcall Detour_SActBtnHudSetVis(void* hud, std::uint8_t visible) {
    DetourActiveGuard guard;
    if (!IsCurrentContextViewFocus() || !hud) return;
    void* unit = CRefAt<void*>(hud, 0x30U);
    if (!unit || !IsUnitLive(unit)) return;
    auto& flags = RefAt<std::uint32_t>(unit, 0x14U);
    if (visible != 0U) flags |= 0x10U;
    else flags &= ~0x10U;
}

void __fastcall Detour_SMhGuiActBtnCycleIcon(void* sGui, std::uint32_t dir) {
    DetourActiveGuard guard;
    if (IsCurrentContextViewFocus()) g_orig_smhgui_actbtn_cycle_icon(sGui, dir);
}



void __fastcall Detour_SOtomoActBtnPopup(void* sOtomo, std::uint32_t p2, std::uint32_t p3,
                                       std::uint8_t p4, std::uint8_t p5) {
    DetourActiveGuard guard;
    auto* owner = CurrentRecipientContext();
    if (!owner) owner = CurrentSimContext();
    auto& view = PresentationView();
    if (owner && owner != &view) return;
    SimContextScope scope(owner ? owner : &view);
    g_orig_sotomo_actbtn_popup(sOtomo, p2, p3, p4, p5);
}

void* __fastcall Detour_PopupCompanion(void* system, std::int32_t member) {
    DetourActiveGuard guard;
    return ResolvePopupCompanion(system, member);
}

void __fastcall Detour_SActBtnUnregister(void* sActBtn, void* passiveObj) {
    DetourActiveGuard guard;
    UnregisterInteraction(sActBtn, passiveObj, g_orig_sactbtn_unregister);
}
bool IsWorkingSave(const void* save);

void __fastcall Detour_SaveSetTutorialBit(void* save, std::uint32_t bit) {
    DetourActiveGuard guard;
    if (CurrentContextCanWritePersistentSave() || IsWorkingSave(save)) {
        g_orig_save_set_tutorial_bit(save, bit);
    }
}

void __fastcall Detour_SPlayerRegStickShell(void* sPl, void* shell, std::uint64_t type,
                                            void* attachUnit, std::uint32_t p5, std::uint32_t p6,
                                            const void* mat, std::uint8_t p8) {
    DetourActiveGuard guard;
    void* owner = shell ? CRefAt<void*>(shell, kOffUShellOwnerPlayer) : nullptr;
    auto* ctx = g_players.FindAllyByPlayer(owner);
    if (!ctx) ctx = CurrentProjectedContext();
    if (ctx) {
        if (!sPl || !shell || type >= 7U) return;
        void* ally = ctx->identity.player.load(std::memory_order_acquire);
        if (!ally) return;
        const auto memberIdx = EngineFn<FnUPlayerGetIndexInSession_t>(
            g_base, kRvaFnUPlayerGetIndexInSession)(ally, 0x80U);
        if (memberIdx < 0 || memberIdx >= 16) return;
        void* list = CRefAt<void*>(sPl, 0xAFB0U + static_cast<std::size_t>(type) * sizeof(void*));
        if (!list) return;
        SimContextScope execScope(ctx);
        std::uint64_t evicted{};
        auto& seq = RefAt<std::uint16_t>(sPl, 0xAFE8U);
        using FnStickShellListAdd = void*(__fastcall*)(void*, std::uint64_t*, std::uint32_t, std::uint16_t, void*);
        EngineFn<FnStickShellListAdd>(g_base, kRvaFnStickShellListAdd)(
            list, &evicted, static_cast<std::uint32_t>(memberIdx), seq, shell);
        ++seq;
        return;
    }
    g_orig_splayer_reg_stick_shell(sPl, shell, type, attachUnit, p5, p6, mat, p8);
}

void __fastcall Detour_UShellSetBombDetonate(void* shell, std::uint32_t explIdx,
                                             std::uint64_t hitKind, void* hitSource) {
    DetourActiveGuard guard;
    auto* owner = FindShellOwner(shell);
    if (!owner) owner = FindShellSource(shell);
    ObjectContextScope scope(owner, owner);
    g_orig_ushell_setbomb_detonate(shell, explIdx, hitKind, hitSource);
}

void __fastcall Detour_SMhNetworkDispatchPacket(void* sNet, void* pkt, std::uint32_t flags,
                                                std::uint32_t p4, std::uint32_t session) {
    DetourActiveGuard guard;
    const auto* source = CurrentSourceContext();
    const auto* actor = CurrentSimContext();
    if ((source && !source->HasNetworkAuthority()) || (actor && !actor->HasNetworkAuthority())) return;
    g_orig_smhnetwork_dispatch_packet(sNet, pkt, flags, p4, session);
}

void __fastcall Detour_PlMasterSendItemPresentRequest(void* ctrl, std::uint8_t target,
                                                       std::uint16_t item, std::uint8_t count) {
    DetourActiveGuard guard;
    auto* source = FindControllerContext(ctrl);
    SourceContextScope sourceScope(source, source && (!source->HasNetworkAuthority() || !CurrentSourceContext()));
    g_orig_plmaster_send_item_present_request(ctrl, target, item, count);
}

void __fastcall Detour_PlMasterSendPacket(void* ctrl, void* pkt, std::uint32_t session) {
    DetourActiveGuard guard;
    auto* source = FindControllerContext(ctrl);
    SourceContextScope sourceScope(source, source && (!source->HasNetworkAuthority() || !CurrentSourceContext()));
    g_orig_plmaster_send_packet(ctrl, pkt, session);
}

void __fastcall Detour_SPlayerEndStickShell(void* sPl, void* shell, std::uint8_t flag) {
    DetourActiveGuard guard;
    if (!CurrentContextHasWorldAuthority()) return;
    g_orig_splayer_end_stick_shell(sPl, shell, flag);
}

template <typename Fn>
struct InputCall;

template <typename Result, typename... Args>
struct InputCall<Result(__fastcall*)(Args...)> {
    template <auto& Original>
    static Result __fastcall Invoke(Args... args) {
        DetourActiveGuard guard;
        InputQueryScope scope;
        return Original(args...);
    }
};

template <typename Fn, Fn& Original>
auto __fastcall OwnedGuiInputCall(void* gui) {
    DetourActiveGuard guard;
    auto* owner = CurrentSimContext();
    SimContextScope scope(owner ? owner : CurrentControlFocusContext());
    return Original(gui);
}

void __fastcall Detour_PadSetInputMask(void* pad, std::uint32_t layer, std::uint32_t index) {
    DetourActiveGuard guard;
    InputQueryScope scope;
    g_orig_pad_set_input_mask(pad, layer, index);
}

void __fastcall Detour_KeyboardMove(void* keyboard) {
    DetourActiveGuard guard;
    TickPhysicalKeyboard(keyboard, g_orig_keyboard_move);
}

std::uint8_t __fastcall Detour_PadActionHeld(void* pad, std::uint32_t action,
                                            float threshold, std::uint32_t padIndex) {
    DetourActiveGuard guard;
    InputQueryScope scope;
    const auto padBase = static_cast<std::size_t>(padIndex) * 0x8D0U;
    const auto down = CRefAt<std::uint32_t>(pad, padBase + 0xDA0U);
    if (action < 2U) {
        const auto swap = CRefAt<std::uint32_t>(pad, 0xBACU + 4U * action);
        if (swap == 0x2000U || swap == 0x4000U) {
            const auto timer = swap == 0x2000U ? 0xE04U : 0xE08U;
            return (down & swap) != 0U && !(threshold > CRefAt<float>(pad, padBase + timer));
        }
    }
    const auto map = CRefAt<std::uint32_t>(pad, padBase + 0x10F4U + static_cast<std::size_t>(action) * 4U);
    return (down & (1U << (map & 31U))) != 0U &&
           !(threshold > CRefAt<float>(pad, padBase + 0xDD0U + static_cast<std::size_t>(map) * 4U));
}

bool IsKbMouseInputBlocked(bool ui) {
    const auto* pad = ReadGlobalPtr(g_base, kRvaGlobalSMhPad);
    if (ui) return (ReadInputBlockMask() & 1U) != 0U;
    return ((CRefAt<std::uint32_t>(pad, kOffSMhPadLayerMaskCur) | CRefAt<std::uint32_t>(pad, kOffSMhPadLayerMaskPrev)) & 2U) != 0U;
}

bool TestKbBit(const void* kb, std::size_t offset, std::uint32_t action) {
    return (CRefAt<std::uint32_t>(kb, offset + (action >> 5U) * 4U) & (1U << (action & 31U))) != 0U;
}

template <std::size_t Offset, bool Ui>
std::uint8_t __fastcall BankedKbBit(void* kb, std::uint32_t action) {
    DetourActiveGuard guard;
    InputQueryScope scope;
    return !IsKbMouseInputBlocked(Ui) && TestKbBit(kb, Offset, action);
}

std::uint8_t __fastcall Detour_KbActionHeld(void* kb, std::uint32_t action, float duration) {
    DetourActiveGuard guard;
    InputQueryScope scope;
    return !IsKbMouseInputBlocked(false) &&
           !(duration > CRefAt<float>(kb, 0x1420U + static_cast<std::size_t>(action) * 4U));
}

std::uint8_t __fastcall Detour_KbRawActionTrigger(void* kb, std::uint32_t mask) {
    DetourActiveGuard guard;
    InputQueryScope scope;
    if (IsKbMouseInputBlocked(false)) return 0U;
    const auto* bindings = reinterpret_cast<const std::uint32_t*>(g_base + kRvaDataKbPadActionMap);
    const auto count = *reinterpret_cast<const std::uint32_t*>(g_base + kRvaDataKbPadActionMapCount);
    for (std::size_t i = 0; i < count; ++i) {
        if ((mask & bindings[i * 2U]) != 0U && TestKbBit(kb, 0x13F0U, bindings[i * 2U + 1U])) {
            return 1U;
        }
    }
    return 0U;
}

template <std::size_t Offset>
std::uint8_t __fastcall BankedMouseMask(void* mouse, std::uint32_t mask) {
    DetourActiveGuard guard;
    InputQueryScope scope;
    return !IsKbMouseInputBlocked(false) && (CRefAt<std::uint32_t>(mouse, Offset) & mask) != 0U;
}

template <std::size_t Offset>
std::uint8_t __fastcall BankedMouseAction(void* mouse, std::uint32_t action) {
    DetourActiveGuard guard;
    InputQueryScope scope;
    if (IsKbMouseInputBlocked(false)) return 0U;
    const std::size_t binding = 0x440U + static_cast<std::size_t>(action) * 0x20U;
    const auto count = CRefAt<std::uint64_t>(mouse, binding + 0x10U);
    const auto* masks = reinterpret_cast<const std::uint32_t*>(g_base + kRvaDataMouseBtnMaskTable);
    const auto pressed = CRefAt<std::uint32_t>(mouse, Offset);
    bool hit = false;
    for (std::size_t i = 0; i < count; ++i) {
        const auto button = CRefAt<std::int32_t>(mouse, binding + i * 4U);
        if (button < 0) continue;
        if (button == 5 || button == 6) {
            const auto wheel = CRefAt<std::int32_t>(mouse, 0x17CU);
            const bool moved = button == 5 ? wheel > 0 : wheel < 0;
            if constexpr (Offset == 0x180U) return moved;
            if constexpr (Offset != 0x188U) return 0U;
            hit |= moved;
        } else {
            hit |= (pressed & masks[button]) != 0U;
        }
    }
    return hit;
}

void __fastcall Detour_TickSubmitTickets(void* player, std::uint64_t id, void* createInfo,
                                         int* outMask, void* save) {
    DetourActiveGuard guard;
    LocalPlayerContext* owner = nullptr;
    g_players.ForEachAlly([&](LocalPlayerContext& ctx) {
        if (ctx.IsNonIdle() && ctx.identity.synthetic_steam_id == id) owner = &ctx;
    });
    SimContextScope scope(owner, kSimFlagNone, 0.0f, owner != nullptr);
    if (owner) {
        void* userData = ReadGlobalPtr(g_base, kRvaGlobalSUserData);
        save = EngineFn<FnSUserDataGetSave_t>(g_base, kRvaFnSUserDataGetSave)(userData);
    }
    EngineFn<FnSPlayerSubmitTickets_t>(g_base, kRvaFnSPlayerSubmitTickets)(player, id, createInfo, outMask, save);
}

void __fastcall Detour_SMhPadMove(void* pad) {
    DetourActiveGuard guard;
    TickPhysicalInput(pad, g_orig_smhpad_move);
}

std::uint32_t __fastcall Detour_SUserDataPackSlots(void* userData) {
    DetourActiveGuard guard;
    if (!CurrentContextCanWritePersistentSave()) return 0U;
    return g_orig_suserdata_pack_slots(userData);
}

void __fastcall Detour_SMhPadRumbleB(void* sPad, void* p2) {
    DetourActiveGuard guard;
    InputQueryScope scope;
    if (!IsCurrentContextControlFocus()) return;
    g_orig_smhpad_rumble_b(sPad, p2);
}

void __fastcall Detour_SMhGuiNotify(void* sGui, std::int32_t notifyId, std::uint8_t p3) {
    DetourActiveGuard guard;
    g_orig_smhgui_notify(sGui, notifyId, p3);
}

void __fastcall Detour_SMhGuiPopup(void* sGui, std::uint64_t p2, void* p3) {
    DetourActiveGuard guard;
    if (!IsCurrentContextViewFocus()) return;
    g_orig_smhgui_popup(sGui, p2, p3);
}

void __fastcall Detour_SMhGuiPopup2(void* sGui, void* p2, void* p3, void* p4, std::uint8_t p5) {
    DetourActiveGuard guard;
    if (!IsCurrentContextViewFocus()) return;
    g_orig_smhgui_popup2(sGui, p2, p3, p4, p5);
}

void __fastcall Detour_SMhGuiItemToast(void* sGui, void* p2) {
    DetourActiveGuard guard;
    if (!IsCurrentContextViewFocus()) return;
    g_orig_smhgui_item_toast(sGui, p2);
}

void __fastcall Detour_SMhGuiOpenStartMenu(void* sGui, void* p2, void* p3, std::uint64_t p4) {
    DetourActiveGuard guard;
    if (!CanRunHudSessionOperation()) return;
    g_orig_smhgui_open_start_menu(sGui, p2, p3, p4);
}

void __fastcall Detour_SMhGuiDisplayPopup(void* sGui, const char* msg, float p3, float p4,
                                        std::uint8_t p5, float p6, float p7) {
    DetourActiveGuard guard;
    if (!IsCurrentContextViewFocus()) return;
    g_orig_smhgui_display_popup(sGui, msg, p3, p4, p5, p6, p7);
}

void __fastcall Detour_SScreenBlurSetA(void* blur, float p2, std::uint32_t p3) {
    DetourActiveGuard guard;
    StartPlayerLinearFade(blur, p2, p3, g_orig_sscreenblur_set_a);
}

void __fastcall Detour_SScreenBlurSetB(void* blur, float p2, std::uint32_t p3) {
    DetourActiveGuard guard;
    StartPlayerLinearFade(blur, p2, p3, g_orig_sscreenblur_set_b);
}

void __fastcall Detour_CFadeStart(void* fade, float duration, float from, float to,
                                std::uint32_t startEase, std::uint32_t endEase) {
    DetourActiveGuard guard;
    StartPlayerBlendFade(fade, duration, from, to, startEase, endEase, g_orig_cfade_start);
}

std::uint8_t __fastcall Detour_CActDieUpdate(void* action) {
    DetourActiveGuard guard;
    return RunDeathAction(action, g_orig_cact_die_update);
}

template <std::uintptr_t NativeChannelOperation>
void __fastcall Detour_SFadeChannel(void* fade) {
    DetourActiveGuard guard;
    EngineFn<FnVoidPtr_t>(g_base, NativeChannelOperation)(fade);
    TickPlayerFades(fade);
}

void __fastcall Detour_UImagePlaneFilterDraw(void* imagePlane, void* drawCtx) {
    DetourActiveGuard guard;
    const auto* view = ShouldForceHostFocus() ? &g_players.Host() : &PresentationView();
    if (ShouldDrawPlayerFade(imagePlane, view)) g_orig_uimage_plane_filter_draw(imagePlane, drawCtx);
}

void __fastcall Detour_SChatAutoShoutout(void* sChat, std::uint32_t shoutId) {
    DetourActiveGuard guard;
    if (IsCurrentContextViewFocus()) g_orig_schat_auto_shoutout(sChat, shoutId);
}

void __fastcall Detour_SChatShowMessage(void* sChat, const char* msg, float p3,
                                        std::uint32_t p4, std::uint8_t p5) {
    DetourActiveGuard guard;
    QueuePlayerChat(sChat, msg, p3, p4, p5, g_orig_schat_show_message);
}

void __fastcall Detour_SChatWideRangeMsg(void* sChat, std::uint32_t msgKind, std::int32_t playerIdx) {
    DetourActiveGuard guard;
    if (IsCurrentContextViewFocus()) g_orig_schat_wide_range_msg(sChat, msgKind, playerIdx);
}

void __fastcall Detour_SChatWishlistProgress(void* sChat, std::int32_t slot, std::int32_t current,
                                             std::int32_t required, std::uint32_t itemId, std::uint8_t completed) {
    const DetourActiveGuard guard;
    const auto* actor = PinnedPouchContext();
    if (actor ? (!actor->HasWorldAuthority() || actor->UsesIsolatedSave())
              : (!CurrentContextHasWorldAuthority() || CurrentIsolatedSaveContext() != nullptr)) {
        return;
    }
    g_orig_schat_wishlist_progress(sChat, slot, current, required, itemId, completed);
}

std::uint8_t __fastcall Detour_SaveSerializeSlot(void* save, void* writer) {
    DetourActiveGuard guard;
    if (!CurrentContextCanWritePersistentSave() || IsWorkingSave(save)) return 0U;
    return g_orig_save_serialize_slot(save, writer);
}

bool IsWorkingSave(const void* save) {
    bool working = false;
    g_players.ForEachAlly([&](LocalPlayerContext& ctx) {
        working |= ctx.inventory.working_save.Owns(save);
    });
    return working;
}

void UnlockWorkingGuildCardBit(void* save, std::uint32_t bit) {
    const auto mask = 1U << (bit & 31U);
    const auto dword = (bit >> 5U) * 4U;
    auto& unlocked = RefAt<std::uint32_t>(save, 0x148460U + dword);
    if ((unlocked & mask) == 0U) {
        RefAt<std::uint32_t>(save, 0x148478U + dword) |= mask;
    }
    unlocked |= mask;
    RefAt<std::uint32_t>(save, 0x16E268U + dword) |= mask;

    if ((bit - 1U) <= 0x30U) {
        if (RefAt<std::uint32_t>(save, 0x148460U) == 0xFFFFFFFEU &&
            (RefAt<std::uint32_t>(save, 0x148464U) & 0x3FFFFU) == 0x3FFFFU) {
            UnlockWorkingGuildCardBit(save, 0U);
        }
    } else if ((bit - 0x33U) <= 0x30U) {
        const auto flags = RefAt<std::uint32_t>(save, 0x148464U);
        if ((flags & 0xFFFC0000U) == 0xFFF80000U &&
            RefAt<std::uint32_t>(save, 0x148468U) == 0xFFFFFFFFU &&
            (RefAt<std::uint32_t>(save, 0x14846CU) & 0xFU) == 0xFU) {
            UnlockWorkingGuildCardBit(save, 0x32U);
        }
    }
}

void __fastcall Detour_SaveUnlockGuildCardBit(void* save, std::uint32_t bit) {
    DetourActiveGuard guard;
    if (IsWorkingSave(save)) {
        if (bit >= 0x80U) return;
        auto& lock = RefAt<CRITICAL_SECTION>(save, 8U);
        EnterCriticalSection(&lock);
        UnlockWorkingGuildCardBit(save, bit);
        LeaveCriticalSection(&lock);
    } else if (CurrentContextCanWritePersistentSave()) {
        g_orig_save_unlock_guild_card_bit(save, bit);
    }
}

void __fastcall Detour_SaveSetProgressBit(void* save, std::uint32_t bit) {
    DetourActiveGuard guard;
    if (IsWorkingSave(save)) {
        if (bit >= 0x4280U) return;
        auto& lock = RefAt<CRITICAL_SECTION>(save, 8U);
        EnterCriticalSection(&lock);
        if (bit == 0x51BU) {
            RefAt<std::uint32_t>(save, 0x102428U + (0xA78U >> 5U) * 4U) |= 1U << (0xA78U & 31U);
        }
        RefAt<std::uint32_t>(save, 0x102428U + (bit >> 5U) * 4U) |= 1U << (bit & 31U);
        LeaveCriticalSection(&lock);
    } else if (CurrentContextCanWritePersistentSave()) {
        g_orig_save_set_progress_bit(save, bit);
    }
}

void __fastcall Detour_SaveRecordItemFound(void* save, std::uint32_t itemId) {
    DetourActiveGuard guard;
    if (CurrentContextCanWritePersistentSave() || IsWorkingSave(save)) {
        g_orig_save_record_item_found(save, itemId);
    }
}

template <std::size_t Offset>
void __fastcall Detour_SQuestIncrement(void* quest) {
    DetourActiveGuard guard;
    AddQuestStat(quest, Offset, 1U);
}

void __fastcall Detour_SQuestCombatCooldownStat(void* quest) {
    DetourActiveGuard guard;
    auto* owner = CurrentSimContext();
    AddQuestStat(quest, 0x170FCU, 1U, owner && !owner->HasWorldAuthority() ? owner : nullptr);
}

template <std::size_t Offset>
void __fastcall Detour_SQuestIncrementIndexed(void* quest, std::uint32_t index) {
    DetourActiveGuard guard;
    if (index < 4U) AddQuestStat(quest, Offset + index * 4U, 1U);
}

void __fastcall Detour_SQuestIncStatByIdx(void* quest, std::int32_t index) {
    DetourActiveGuard guard;
    if (index < 0) return;
    if (const auto* owner = LocalQuestStatOwner(); owner && index >= 4) {
        // Synthetic registry indexes do not address the four member counters.
        if (index != owner->identity.member_idx) return;
        index = static_cast<std::int32_t>(owner->identity.slot_id);
    }
    AddQuestStat(quest, 0x170C0U + static_cast<std::size_t>(index) * 4U, 1U);
}

extern "C" void __fastcall RecordWideRangeItemStat(void* quest, std::int32_t index, void* player) {
    DetourActiveGuard guard;
    auto* actor = FindLiveLocalActor(player);
    ObjectContextScope scope(actor, actor);
    Detour_SQuestIncStatByIdx(quest, index);
}

void __fastcall Detour_SQuestAddStatD8(void* quest, std::int32_t delta) {
    DetourActiveGuard guard;
    AddQuestStat(quest, 0x170D8U, static_cast<std::uint32_t>(delta));
}

void __fastcall Detour_SQuestAddElapsed(void* quest) {
    DetourActiveGuard guard;
    if (!IsQuestStatActive(quest)) return;
    const auto* clock = ReadGlobalPtr(g_base, kRvaGlobalSMhTelemetryClock);
    AddQuestStat(quest, 0x170E4U, CRefAt<float>(clock, 0x94U));
}

void __fastcall Detour_SQuestIncrementThird(void* quest, std::uint64_t, std::uint32_t index) {
    Detour_SQuestIncrementIndexed<0x170B0U>(quest, index);
}

void __fastcall Detour_SQuestMonsterStat1708C(void* quest, std::uint32_t monsterId, std::uint32_t index) {
    DetourActiveGuard guard;
    if (!LocalQuestStatOwner()) {
        g_orig_squest_monster_stat_1708c(quest, monsterId, index);
    } else if (index < 4U && IsQuestStatActive(quest) && IsLargeMonsterStatTarget(monsterId)) {
        AddQuestStat(quest, 0x1708CU + index * 4U, 1U);
    }
}

void __fastcall Detour_SQuestMonsterStat170D0(void* quest, std::uint32_t monsterId) {
    DetourActiveGuard guard;
    if (!LocalQuestStatOwner()) {
        g_orig_squest_monster_stat_170d0(quest, monsterId);
    } else if (IsQuestStatActive(quest) && IsLargeMonsterStatTarget(monsterId)) {
        AddQuestStat(quest, 0x170D0U, 1U);
    }
}

void __fastcall Detour_SQuestMonsterStat1709C(void* quest, std::uint32_t monsterId, std::uint32_t index) {
    DetourActiveGuard guard;
    if (!LocalQuestStatOwner()) {
        g_orig_squest_monster_stat_1709c(quest, monsterId, index);
    } else if (index < 4U && IsQuestStatActive(quest) && IsLargeMonsterStatTarget(monsterId)) {
        AddQuestStat(quest, 0x1709CU + index * 4U, 1U);
    }
}

void __fastcall Detour_SQuestPublishStats(void* quest) {
    DetourActiveGuard guard;
    if (!LocalQuestStatOwner()) g_orig_squest_publish_stats(quest);
}

void __fastcall Detour_YokuryuWarpOnEnter(void* transObj) {
    DetourActiveGuard guard;
    RunYokuryuWarp(transObj, g_orig_yokuryu_warp_on_enter);
}

void __fastcall Detour_CmdCtrlCalcStickDir(void* cmdCtrl) {
    DetourActiveGuard guard;
    auto* slot = CurrentSimContext();
    if (!cmdCtrl || !slot || slot->UsesNativeHardwareDriver() || CRefAt<std::uint8_t>(cmdCtrl, 0x9E3U) == 0U) {
        g_orig_cmd_ctrl_calc_stick_dir(cmdCtrl);
        return;
    }

    float virtualYaw = 0.0f;
    const bool forceVirtualYaw = GetCurrentVirtualCamYaw(virtualYaw);
    void* allyCam = slot->identity.cam.load(std::memory_order_acquire);

    float fx = 0.0f;
    float fz = 0.0f;
    if (!forceVirtualYaw && allyCam && IsUnitLive(allyCam)) {
        const float* eye = &CRefAt<float>(allyCam, kOffUMhCamEyePos);
        const float* tgt = &CRefAt<float>(allyCam, kOffUMhCamTargetPos);
        fx = tgt[0] - eye[0];
        fz = tgt[2] - eye[2];
        float horizSq = fx * fx + fz * fz;
        if (horizSq <= 1e-10f) {
            const float* fwd = &CRefAt<float>(allyCam, kOffUMhCamForward);
            fx = fwd[0];
            fz = fwd[2];
            horizSq = fx * fx + fz * fz;
        }
        if (horizSq <= 1e-10f) {
            constexpr float kDegToRadYaw = 0.017453292519943295f;
            const float yr = CRefAt<float>(allyCam, kOffUMhCamYawDeg) * kDegToRadYaw;
            fx = std::sinf(yr);
            fz = std::cosf(yr);
        } else {
            const float invH = 1.0f / std::sqrtf(horizSq);
            fx *= invH;
            fz *= invH;
        }
    } else if (forceVirtualYaw) {
        fx = std::sinf(virtualYaw);
        fz = std::cosf(virtualYaw);
    } else {
        g_orig_cmd_ctrl_calc_stick_dir(cmdCtrl);
        return;
    }

    void* owner = CRefAt<void*>(cmdCtrl, 0x30U);
    if (!owner || !IsUnitLive(owner)) {
        return;
    }

    // Exact camera-basis projection matching 0x14122EF00 (fwd XZ -> right = (-fz, 0, fx)).
    const float lx = CRefAt<float>(cmdCtrl, 0x968U);
    const float ly = CRefAt<float>(cmdCtrl, 0x96CU);

    float worldVec[3] = {
        -fz * lx + fx * ly,
        0.0f,
         fx * lx + fz * ly
    };
    const float lenSq = worldVec[0] * worldVec[0] + worldVec[2] * worldVec[2];
    if (lenSq <= 1e-6f) {
        worldVec[0] = 0.0f;
        worldVec[1] = 0.0f;
        worldVec[2] = 0.0f;
    } else {
        const float invLen = 1.0f / std::sqrtf(lenSq);
        worldVec[0] *= invLen;
        worldVec[2] *= invLen;
    }

    constexpr float kRadToDeg = 57.29577951308232f;
    constexpr float kDegToRad = 0.017453292519943295f;
    const float yawRad = EngineFn<FnVecToYawRad_t>(g_base, kRvaFnVecToYawRad)(worldVec);
    const std::uint32_t qIdx = EngineFn<FnQuantizeAngle_t>(g_base, kRvaFnQuantizeAngle)(yawRad * kRadToDeg);
    const float qDeg = EngineFn<FnDequantizeAngle_t>(g_base, kRvaFnDequantizeAngle)(qIdx);
    const float qRad = qDeg * kDegToRad;

    RefAt<float>(cmdCtrl, 0x8F0U)        = std::sinf(qRad);
    RefAt<float>(cmdCtrl, 0x8F4U)        = 0.0f;
    RefAt<float>(cmdCtrl, 0x8F8U)        = std::cosf(qRad);
    RefAt<float>(cmdCtrl, 0x8FCU)        = 0.0f;
    RefAt<float>(cmdCtrl, 0x920U)        = qDeg;
    RefAt<std::uint32_t>(cmdCtrl, 0x924U) = qIdx;
}

std::uint8_t __fastcall Detour_ModoridamaUpdate(void* act) {
    DetourActiveGuard guard;
    return RunFarcasterAction(act, g_orig_modoridama_update);
}
void* __fastcall Detour_SUserDataGetSave(void* sUserData) {
    DetourActiveGuard guard;
    if (auto* owner = PinnedPouchContext()) {
        owner->telemetry.shadow_save_hits.fetch_add(1, std::memory_order_relaxed);
        return PinnedPouchSave(*owner);
    }
    if (auto* ctx = CurrentIsolatedSaveContext()) {
        ctx->telemetry.shadow_save_hits.fetch_add(1, std::memory_order_relaxed);
        return ctx->inventory.working_save.GetSynced(g_orig_suserdata_get_save(sUserData), *ctx);
    }
    return g_orig_suserdata_get_save(sUserData);
}

void* __fastcall Detour_NpcServiceUnlockSave(void* userData) {
    DetourActiveGuard guard;
    return ReadNpcServiceUnlockSave(userData);
}

std::uint8_t __fastcall Detour_UAiEmSetTargetCombatState(void* ai, void* player, std::int32_t state) {
    DetourActiveGuard guard;
    return SetTargetCombatState(ai, player, state, g_orig_uaiem_set_target_combat_state);
}

void __fastcall Detour_UAiEmBroadcastCombatState(void* ai, std::int32_t state) {
    DetourActiveGuard guard;
    BroadcastCombatState(ai, state, g_orig_uaiem_broadcast_combat_state);
}

void __fastcall Detour_UAiEmNotifyAlertState(void* ai, std::int32_t state) {
    DetourActiveGuard guard;
    NotifyAlertState(ai, state, g_orig_uaiem_notify_alert_state);
}

void __fastcall Detour_UAiEmConsumeCombatState(void* ai) {
    DetourActiveGuard guard;
    ConsumePendingCombatState(ai);
}

void __fastcall Detour_UAiEmDetachParent(void* ai) {
    DetourActiveGuard guard;
    ForgetCombatAI(ai);
    g_orig_uaiem_detach(ai);
    ForgetCombatAI(ai);
}

void __fastcall Detour_UAiEmDestructor(void* ai) {
    DetourActiveGuard guard;
    ForgetCombatAI(ai);
    g_orig_uaiem_destructor(ai);
}

void __fastcall Detour_CombatStatePacketCall(void* network, void* packet, std::uint32_t session) {
    DetourActiveGuard guard;
    SendCombatStatePacket(network, packet, session);
}

void __fastcall Detour_MonsterNotice(void* enemy, void* source, std::uint8_t kind, std::uint8_t mask) {
    DetourActiveGuard guard;
    MonsterNotice(enemy, source, kind, mask, g_orig_monster_notice);
}

void __fastcall Detour_QuestExitCall(void* player, void* message) {
    DetourActiveGuard guard;
    DispatchQuestExit(player, message);
}

std::int32_t __fastcall Detour_ActGestureOnEval(void* transObj) {
    DetourActiveGuard guard;
    void* owner = transObj ? CRefAt<void*>(transObj, 0x28U) : nullptr;
    auto* ctx = g_players.FindByPlayer(owner);
    SimContextScope execScope(ctx);
    return g_orig_act_gesture_on_eval(transObj);
}

std::int32_t __fastcall Detour_ActPoseOnEval(void* transObj) {
    DetourActiveGuard guard;
    void* owner = transObj ? CRefAt<void*>(transObj, 0x28U) : nullptr;
    auto* ctx = g_players.FindByPlayer(owner);
    SimContextScope execScope(ctx);
    return g_orig_act_pose_on_eval(transObj);
}

void __fastcall Detour_CCamShakeMgrStop(void* shakeMgr, std::int32_t idx) {
    DetourActiveGuard guard;
    StopPlayerCameraShake(shakeMgr, idx, g_orig_ccamshakemgr_stop);
}

void __fastcall Detour_PlCamCtrlSub99B50(void* camCtrl) {
    DetourActiveGuard guard;
    if (CurrentProjectedContext()) {
        return;
    }
    g_orig_plcamctrl_sub99b50(camCtrl);
}

void __fastcall Detour_PlCamCtrlMove(void* camCtrl) {
    DetourActiveGuard guard;
    auto* ctx = FindCameraControllerContext(camCtrl);
    SimContextScope execScope(ctx);
    PlayerPresentationScope presentation(ctx, ctx && ctx->HasWorldAuthority() && ShouldForceHostFocus());
    g_orig_plcamctrl_move(camCtrl);
}

void __fastcall Detour_PlMasterPhase2CamAndFilter(void* ctrl) {
    DetourActiveGuard guard;
    auto* owner = FindControllerContext(ctrl);
    SimContextScope scope(owner);
    PlayerPresentationScope presentation(owner, owner && owner->HasWorldAuthority() && ShouldForceHostFocus());
    g_orig_plmaster_phase2_cam_and_filter(ctrl);
}

void __fastcall Detour_PlCamCtrlUpdateAutoTarget(void* camCtrl) {
    DetourActiveGuard guard;
    auto* ctx = FindCameraControllerContext(camCtrl);
    SimContextScope execScope(ctx, kSimFlagNone, 0.0f, ctx != nullptr);
    g_orig_plcamctrl_update_auto_target(camCtrl);
}

void __fastcall Detour_ClearGuideTarget(void* guide) {
    DetourActiveGuard guard;
    if (IsCurrentContextViewFocus()) g_orig_clear_guide_target(guide);
}

void __fastcall Detour_CameraEventEndMonsterCall(void* monster, std::uint8_t enabled) {
    DetourActiveGuard guard;
    using FnSetCameraEventFlag = void(__fastcall*)(void*, std::uint8_t);
    EngineFn<FnSetCameraEventFlag>(g_base, kRvaFnEmSetCameraEventFlag)(monster, enabled);
}

float* __fastcall Detour_PlCamCtrlReadMouseDelta(void* camCtrl, float* outVec2) {
    DetourActiveGuard guard;
    if (!IsCurrentContextControlFocus()) {
        if (camCtrl) {
            std::memset(reinterpret_cast<std::uint8_t*>(camCtrl) + kOffPlCamCtrlMouseStart, 0, 0x28U);
        }
        if (outVec2) {
            outVec2[0] = 0.0f;
            outVec2[1] = 0.0f;
        }
        return outVec2;
    }
    return g_orig_plcamctrl_read_mouse_delta(camCtrl, outVec2);
}

void __fastcall Detour_PlCamCtrlUpdateRenderDof(void* camCtrl) {
    DetourActiveGuard guard;
    UpdatePlayerDof(camCtrl, FindCameraControllerContext(camCtrl), g_orig_plcamctrl_update_render_dof);
}

void __fastcall Detour_SMhCamClearAllShakes(void* sMhCam) {
    DetourActiveGuard guard;
    if (!IsSuppressingSTimeKill()) ClearPlayerCameraShakes(sMhCam, g_orig_smhcam_clear_all_shakes);
}

std::uint32_t __fastcall Detour_SMhCamAddShake(void* sMhCam, const void* param, const float* pos) {
    DetourActiveGuard guard;
    return g_orig_smhcam_add_shake(sMhCam, param, pos);
}

std::uint32_t __fastcall Detour_CameraShakeAdd(void* manager, const void* param, const float* position) {
    DetourActiveGuard guard;
    return AddPlayerCameraShake(manager, param, position, g_orig_camera_shake_add);
}

void* __fastcall Detour_CameraShakeSelect(void* manager) {
    DetourActiveGuard guard;
    return GetPresentedCameraShake(manager);
}

void* __fastcall Detour_CurrentCompanion(void* system) {
    DetourActiveGuard guard;
    auto* owner = CurrentSimContext();
    return FindOwnedCompanion(system, owner ? *owner : g_players.Host());
}

void __fastcall Detour_CameraEventCompanion(void* system) {
    DetourActiveGuard guard;
    SetCameraEventCompanionFlags(system, false);
}

void __fastcall Detour_CameraEventOtherCompanions(void* system) {
    DetourActiveGuard guard;
    SetCameraEventCompanionFlags(system, true);
}

void* GetLiveHostCamera() {
    const void* host = GetHostMainPlayer(ReadGlobalPtr(g_base, kRvaGlobalSPlayer));
    void* cam = IsUnitLive(host) ? CRefAt<void*>(host, kOffUPlayerCamera) : nullptr;
    return IsUnitLive(cam) ? cam : nullptr;
}

void StopCameraInterpolation(std::uint8_t* interp, bool clearFrom, bool clearTo) {
    RefAt<std::uint8_t>(interp, kOffInterpCamActive) = 0U;
    if (!clearFrom && !clearTo) return;
    void* mgr = EngineFn<FnCUnitRefGetMgr_t>(g_base, kRvaFnCUnitRefGetMgr)();
    const auto assign = EngineFn<FnCUnitRefAssign_t>(g_base, kRvaFnCUnitRefAssign);
    if (clearFrom) assign(mgr, nullptr, interp + kOffInterpCamFromRef);
    if (clearTo) assign(mgr, nullptr, interp + kOffInterpCamToRef);
}

bool IsNonDesiredLocalPlayerCam(const void* cam, const LocalPlayerContext* desired) {
    if (!cam) return false;
    if (IsOtherPlayerCamera(cam, *desired)) return true;
    if (!desired->IsHost() && cam == GetLiveHostCamera()) return true;
    const auto* owner = g_players.FindAllyByCam(cam);
    return owner && owner != desired;
}

void ReconcileViewportCamera(void* sMhCam, const LocalPlayerContext* desired) {
    auto& active = RefAt<void*>(sMhCam, kOffSMhCameraActive);
    auto* interp = CRefAt<std::uint8_t*>(sMhCam, kOffSMhCameraInterpCam);
    const bool wrongActive = IsNonDesiredLocalPlayerCam(active, desired);
    const bool liveInterp = IsUnitLive(interp);
    const bool blending = active == interp && liveInterp && CRefAt<std::uint8_t>(interp, kOffInterpCamActive) != 0U;
    if (!wrongActive && !blending) return;

    const bool wrongFrom = liveInterp && IsNonDesiredLocalPlayerCam(CRefAt<void*>(interp, kOffInterpCamFromRef), desired);
    const bool wrongTo = liveInterp && IsNonDesiredLocalPlayerCam(CRefAt<void*>(interp, kOffInterpCamToRef), desired);
    if (!wrongActive && !wrongFrom && !wrongTo) return;

    void* desiredCam = nullptr;
    if (!desired->IsHost()) {
        void* allyCam = desired->identity.cam.load(std::memory_order_acquire);
        if (IsUnitLive(allyCam) && IsUMhCameraDti(allyCam)) desiredCam = allyCam;
    }
    if (!desiredCam) desiredCam = GetLiveHostCamera();
    if (!desiredCam) return;
    if (liveInterp) StopCameraInterpolation(interp, wrongFrom, wrongTo);
    active = desiredCam;
    RefAt<std::uint8_t>(sMhCam, kOffSMhCameraVp0ActiveFlag) = 1U;
}

void __fastcall Detour_SMhCameraMove(void* sMhCam) {
    DetourActiveGuard guard;
    const bool worldCamera = ShouldForceHostFocus();
    auto* view = worldCamera ? &g_players.Host() : CurrentViewFocusContext();
    const PlayerContextRef generation(view);
    auto* active = worldCamera ? nullptr : GetPlayerActiveCamera(*view);
    if (active) {
        if (CRefAt<void*>(sMhCam, kOffSMhCameraActive) != active) {
            g_orig_scamera_set_active_cam_raw(sMhCam, 0, active);
        }
    } else {
        ReconcileViewportCamera(sMhCam, view);
    }
    if (generation.Get() != view) view = &g_players.Host();
    if (!worldCamera) {
        CommitPlayerCameraRequests(sMhCam, *view, g_orig_player_camera_request,
                                   g_orig_player_camera_fade_request, g_orig_player_camera_restore_request);
        CommitPlayerRenderState(*view);
        CommitPlayerDof(*view);
    }
    CommitPlayerEventPosition(*view);
    PublishPresentationView(*view);
    CommitTimeEffectPresentation(*view);
    SubmitHudPresentation(*view);
    SubmitPlayerChat(*view, g_orig_schat_show_message);
    MoveCameraWithPlayerShakes(sMhCam, g_orig_smhcamera_move);
}

void __fastcall Detour_SCameraDraw(void* sCam, void* drawCtx, void* viewCtx, std::uint32_t passIdx) {
    DetourActiveGuard guard;
    g_orig_scamera_draw(sCam, drawCtx, viewCtx, passIdx);
}

bool ShouldSkipLocalPlayerFilterDraw(const void* unit) {
    const auto& view = ShouldForceHostFocus() ? g_players.Host() : PresentationView();
    return IsHiddenPlayerFilter(unit, view);
}

void __fastcall Detour_UNewDofFilterDraw(void* fUnit, void* drawCtx) {
    DetourActiveGuard guard;
    if (ShouldSkipLocalPlayerFilterDraw(fUnit)) return;
    g_orig_unew_dof_filter_draw(fUnit, drawCtx);
}

void __fastcall Detour_URadialBlurFilterDraw(void* fUnit, void* drawCtx) {
    DetourActiveGuard guard;
    if (ShouldSkipLocalPlayerFilterDraw(fUnit)) return;
    g_orig_uradial_blur_filter_draw(fUnit, drawCtx);
}

void __fastcall Detour_UDepthColorFilterDraw(void* fUnit, void* drawCtx) {
    DetourActiveGuard guard;
    if (ShouldSkipLocalPlayerFilterDraw(fUnit)) return;
    g_orig_udepth_color_filter_draw(fUnit, drawCtx);
}

void KillPlayerSubCam(const LocalPlayerContext* ctx, float dur) {
    void* ctrl;
    if (ctx->IsHost()) {
        const void* host = GetHostMainPlayer(ReadGlobalPtr(g_base, kRvaGlobalSPlayer));
        if (!IsUnitLive(host)) return;
        ctrl = CRefAt<void*>(host, kOffUPlayerHmCtrl);
    } else {
        ctrl = ctx->identity.ctrl.load(std::memory_order_acquire);
    }
    if (ctrl) EngineFn<FnPlMasterKillSubCam_t>(g_base, kRvaFnPlMasterKillSubCam)(ctrl, dur);
}

bool ShouldBlockCameraTarget(const void* cam) {
    if (ShouldForceHostFocus()) return CurrentProjectedContext() || g_players.FindAllyByCam(cam);
    return !IsCurrentContextViewFocus() || IsNonDesiredLocalPlayerCam(cam, g_focus.GetViewFocusContext());
}

void __fastcall Detour_SCameraSetActiveCamRaw(void* sCam, std::int32_t vpIdx, void* cam) {
    DetourActiveGuard guard;
    if (RecordPlayerActiveCamera(sCam, vpIdx, cam)) return;
    if (ShouldBlockCameraTarget(cam)) return;
    g_orig_scamera_set_active_cam_raw(sCam, vpIdx, cam);
}

bool IsWorldCameraRequest() {
    auto* owner = CurrentSimContext();
    return !owner || (owner->HasWorldAuthority() && ShouldForceHostFocus());
}

void __fastcall Detour_SMhCameraBlendToCam(void* sMhCam, void* targetCam, const void* blendParam) {
    DetourActiveGuard guard;
    BlendPlayerCamera(sMhCam, targetCam, blendParam, g_orig_smhcamera_blend_to_cam, IsWorldCameraRequest());
}

void __fastcall Detour_SMhCameraReturnToMain(void* sMhCam, const void* blendParam) {
    DetourActiveGuard guard;
    ReturnPlayerCamera(sMhCam, blendParam, g_orig_smhcamera_return_to_main, IsWorldCameraRequest());
}

void __fastcall Detour_SMhCameraReturnToMain2(void* sMhCam, const void* blendParam) {
    DetourActiveGuard guard;
    ReturnPlayerCamera(sMhCam, blendParam, g_orig_smhcamera_return_to_main_2, IsWorldCameraRequest());
}

void __fastcall Detour_SMhCameraReturnToMainInstant(void* sMhCam) {
    DetourActiveGuard guard;
    ReturnPlayerCameraInstant(sMhCam, g_orig_smhcamera_return_to_main_instant, IsWorldCameraRequest());
}

void __fastcall Detour_InterpolationCameraMove(void* camera) {
    DetourActiveGuard guard;
    MovePlayerInterpolation(camera, g_orig_interpolation_camera_move);
}

void __fastcall Detour_PlayerCameraRequest(void* system, std::uint32_t mode, float blend, float duration) {
    DetourActiveGuard guard;
    RequestPlayerCamera(system, mode, blend, duration, g_orig_player_camera_request);
}

void __fastcall Detour_PlayerCameraFadeRequest(void* system, float duration) {
    DetourActiveGuard guard;
    RequestPlayerCameraFade(system, duration, false, g_orig_player_camera_fade_request);
}

void __fastcall Detour_PlayerCameraRestoreRequest(void* system, float duration) {
    DetourActiveGuard guard;
    RequestPlayerCameraFade(system, duration, true, g_orig_player_camera_restore_request);
}

void __fastcall Detour_WideRangeControllerDelivery(void* ctrl) {
    DetourActiveGuard guard;
    RunNativeWideRangeDelivery(ctrl, FindControllerContext(ctrl), g_orig_wide_range_controller_delivery);
}

std::uint8_t __fastcall Detour_WideRangeNativeTarget(void* player, std::uint32_t item, std::int32_t member,
                                             float multiplier, std::uint8_t* payload) {
    DetourActiveGuard guard;
    return DeliverNativeWideRangeItem(player, item, member, multiplier, payload);
}

void __fastcall Detour_ResolvePlayerSpawnPosition(void* area, std::int32_t member, float* position, float* rotation) {
    DetourActiveGuard guard;
    ResolveResetSpawnPosition(area, member, position, rotation);
}

void __fastcall Detour_TicketCreateInfoExtras(void* info, void* save) {
    DetourActiveGuard guard;
    FillTicketCreateInfoExtras(info, save);
}

void __fastcall Detour_PlMasterUpdateSlingerAimFlags(void* ctrl) {
    DetourActiveGuard guard;
    auto* ctx = FindControllerContext(ctrl);
    SimContextScope execScope(ctx);
    g_orig_plmaster_update_slinger_aim_flags(ctrl);
}

void __fastcall Detour_PlMasterReadPad(void* ctrl) {
    DetourActiveGuard guard;
    auto* ctx = FindControllerContext(ctrl);
    ReadPlayerPad(ctrl, ctx, g_orig_plmaster_read_pad);
}

void RebindLiveCameraColGeoms(PlayerCamColClone& clone, void* objColl, bool restore) {
    const auto liveCount = CRefAt<std::uint32_t>(objColl, kOffCpObjCollNodeCount);
    auto nodes = CRefAt<void**>(objColl, kOffCpObjCollNodeData);
    if (liveCount && !nodes) return;
    for (std::uint32_t nodeIdx = 0; nodeIdx < liveCount; ++nodeIdx) {
        void* node = nodes[nodeIdx];
        if (!node) continue;
        auto geoms = CRefAt<void**>(node, kOffSCollNodeGeomData);
        const auto geomCount = CRefAt<std::uint32_t>(node, kOffSCollNodeGeomCount);
        for (std::uint32_t geomIdx = 0; geoms && geomIdx < geomCount; ++geomIdx) {
            void* geom = geoms[geomIdx];
            if (!geom) continue;
            auto& source = RefAt<void*>(geom, kOffCGeomCollGeomPtr);
            if (!source) continue;
            for (std::uint32_t idx = 0; idx < clone.node_count; ++idx) {
                if (source != (restore ? clone.c_coll_geom[idx] : clone.orig_geom[idx])) continue;
                source = restore ? clone.orig_geom[idx] : clone.c_coll_geom[idx];
                RefAt<void*>(geom, kOffCGeomCollNodePtr) = restore ? clone.orig_node[idx] : clone.c_coll_node[idx];
                break;
            }
        }
    }
    clone.patched_node_count = liveCount;
}

void PatchLiveCameraColGeoms(LocalPlayerContext& ctx, void* objColl) {
    if (CRefAt<std::uint32_t>(objColl, kOffCpObjCollNodeCount) != ctx.cam_col.patched_node_count) {
        RebindLiveCameraColGeoms(ctx.cam_col, objColl, false);
    }
}

void* __fastcall Detour_CpObjCollGetCollNode(void* objColl, std::uint32_t slot, std::uint32_t nodeIdx) {
    DetourActiveGuard guard;
    if (slot == 0U && objColl) {
        auto* ctx = g_players.FindAllyByObjColl(objColl);
        if (ctx && nodeIdx < ctx->cam_col.node_count && ctx->cam_col.orig_geom[nodeIdx]) {
            PatchLiveCameraColGeoms(*ctx, objColl);
            return ctx->cam_col.c_coll_node[nodeIdx];
        }
    }
    return g_orig_cpobjcoll_get_coll_node(objColl, slot, nodeIdx);
}

void __fastcall Detour_UMhCameraMove(void* cam) {
    DetourActiveGuard guard;
    if (auto* slot = g_players.FindAllyByCam(cam)) {
        auto& ctx = *slot;
        if (g_shutting_down.load(std::memory_order_acquire) ||
            ctx.identity.state.load(std::memory_order_acquire) != kStateActive) {
            return;
        }
        void* ally = ctx.identity.player.load(std::memory_order_acquire);
        void* ctrl = ctx.identity.ctrl.load(std::memory_order_acquire);
        if (!ally || !ctrl || !IsUnitLive(ally) || CRefAt<void*>(ally, kOffUPlayerCamera) != cam) {
            return;
        }
        SimContextScope execScope(&ctx);
        if (!IsSlotUsingLiveHostInput(ctx)) {
            std::memset(static_cast<std::uint8_t*>(ctrl) + kOffPlMasterCamCtrl + kOffPlCamCtrlMouseStart,
                        0, 0x28U);
        }
        EnsureAllyCameraColIsolated(ctx, cam);
        PrepareAllyCameraBeforeMove(ctx, ally, ctrl, cam);
        g_orig_umhcamera_move(cam);
        PostAllyCameraMove(ctx, ally, ctrl, cam);
        if (g_focus.GetControlFocusContext() == &ctx && IsInputRecordingActive() &&
            !g_shutting_down.load(std::memory_order_acquire)) {
            CommitHostPostCamTick(CRefAt<float>(cam, kOffUMhCamPitchDeg), CRefAt<float>(cam, kOffUMhCamYawDeg));
        }
        return;
    }

    const bool recording = IsInputRecordingActive();
    void* mainPl = GetHostMainPlayer(ReadGlobalPtr(g_base, kRvaGlobalSPlayer));
    const bool hostCamera = cam && IsUnitLive(mainPl) && CRefAt<void*>(mainPl, kOffUPlayerCamera) == cam;
    if (hostCamera && !g_focus.GetControlFocusContext()->IsHost()) {
        if (void* hostCtrl = CRefAt<void*>(mainPl, kOffUPlayerHmCtrl)) {
            std::memset(static_cast<std::uint8_t*>(hostCtrl) + kOffPlMasterCamCtrl + kOffPlCamCtrlMouseStart,
                        0, 0x28U);
        }
    }
    {
        SimContextScope hostScope(hostCamera ? &g_players.Host() : nullptr);
        g_orig_umhcamera_move(cam);
    }
    if (hostCamera && g_focus.GetControlFocusContext()->IsHost() && recording &&
        !g_shutting_down.load(std::memory_order_acquire)) {
        CommitHostPostCamTick(CRefAt<float>(cam, kOffUMhCamPitchDeg), CRefAt<float>(cam, kOffUMhCamYawDeg));
    }
}

void __fastcall Detour_CmdRStickSetKbAxes(void* rStick, std::uint8_t downFlag, std::uint8_t leftFlag,
                                        std::uint8_t rightFlag, std::uint8_t upFlag) {
    DetourActiveGuard guard;
    if (!rStick) return;
    if (!IsCurrentContextControlFocus()) {
        RefAt<float>(rStick, 0x28U) = 0.0f;
        RefAt<float>(rStick, 0x2CU) = 0.0f;
        return;
    }

    const float neg = *reinterpret_cast<const float*>(g_base + kRvaFloatCmdRStickNeg);
    const float pos = *reinterpret_cast<const float*>(g_base + kRvaFloatCmdRStickPos);
    float x = (leftFlag != 0U) ? neg : 0.0f;
    if (rightFlag != 0U) x = pos;
    RefAt<float>(rStick, 0x28U) = x;
    const float y = (upFlag != 0U) ? neg : ((downFlag != 0U) ? pos : 0.0f);
    RefAt<float>(rStick, 0x2CU) = y;
}

void __fastcall Detour_SMhTelemetryRecord(void* mgr, std::uint32_t idx) {
    DetourActiveGuard guard;
    RecordLedRequest(mgr, idx, 0U, false);
}

void __fastcall Detour_LedRecordArgument(void* mgr, std::uint32_t idx, std::uint32_t argument) {
    DetourActiveGuard guard;
    RecordLedRequest(mgr, idx, argument, true);
}

void __fastcall Detour_LedSubmit(void* mgr) {
    DetourActiveGuard guard;
    SubmitLedRequests(mgr, g_orig_led_submit);
}

template<std::uintptr_t Rva>
FnVoidPtr_t g_owned_tick = nullptr;

template<std::uintptr_t Rva, ObjectBoundary Boundary>
void __fastcall Detour_OwnedTick(void* object) {
    DetourActiveGuard guard;
    RunObjectTick(object, g_owned_tick<Rva>, Boundary);
}

template<std::uintptr_t Rva>
FnUnitOnMessage_t g_owned_message = nullptr;

template<std::uintptr_t Rva>
void __fastcall Detour_OwnedMessage(void* object, void* message) {
    DetourActiveGuard guard;
    RunObjectMessage(object, message, g_owned_message<Rva>);
}

template<std::uintptr_t Rva>
FnUnitOnMessage_t g_collision_message = nullptr;

template<std::uintptr_t Rva, ObjectBoundary Boundary>
void __fastcall Detour_CollisionMessage(void* object, void* message) {
    DetourActiveGuard guard;
    RunCollisionMessage(object, message, g_collision_message<Rva>, Boundary);
}

template<std::uintptr_t Rva>
FnActorHitEffect g_hit_effect = nullptr;

template<std::uintptr_t Rva>
std::uint64_t __fastcall Detour_HitEffect(void* enemy, void* hit) {
    DetourActiveGuard guard;
    return RunActorHitEffect(enemy, hit, g_hit_effect<Rva>);
}

template<std::uintptr_t Rva, typename Ret, typename... Args>
using FnShellCallback_t = Ret(__fastcall*)(void*, Args...);

template<std::uintptr_t Rva, typename Ret, typename... Args>
FnShellCallback_t<Rva, Ret, Args...> g_shell_callback = nullptr;

template<std::uintptr_t Rva, typename Ret, typename... Args>
Ret __fastcall Detour_ShellCallback(void* shell, Args... args) {
    DetourActiveGuard guard;
    auto* owner = FindShellOwner(shell);
    auto* source = FindShellSource(shell);
    ObjectContextScope scope(owner ? owner : source, source);
    return g_shell_callback<Rva, Ret, Args...>(shell, args...);
}

FnVoidPtr_t g_orig_scheduler_player_addon_apply = nullptr;

void __fastcall Detour_SchedulerPlayerAddonApply(void* addon) {
    DetourActiveGuard guard;
    auto* actor = addon ? FindLiveLocalActor(CRefAt<void*>(addon, 0x138U)) : nullptr;
    ObjectContextScope scope(actor, actor);
    g_orig_scheduler_player_addon_apply(addon);
}

std::uint8_t __fastcall Detour_MonsterHitCounterAuthority(void* players, void* player) {
    DetourActiveGuard guard;
    return IsWorldHitSource(player) || IsHostMainPlayer(players, player);
}

void __fastcall Detour_MonsterHitTransport(void* enemy, std::uint32_t record) {
    DetourActiveGuard guard;
    SendActorHitReaction(enemy, record);
}

std::uint8_t __fastcall Detour_InitializingPlayer(void* players, void* player) {
    DetourActiveGuard guard;
    return FindInitializingActor(player) != nullptr || IsHostMainPlayer(players, player);
}

std::uint8_t __fastcall Detour_InitPlayerPart(void* players, void* player) {
    DetourActiveGuard guard;
    if (IsHostMainPlayer(players, player)) return 1U;
    if (!FindInitializingActor(player)) return 0U;
    const auto* parts = CRefAt<void*>(player, 0x126C8U);
    return parts && IsUnitLive(CRefAt<void*>(parts, 0x3F0U));
}

void* __fastcall Detour_GimmickCollisionReceiver(void* players) {
    DetourActiveGuard guard;
    if (auto* recipient = CurrentRecipientContext()) {
        if (recipient->IsHost()) return GetHostMainPlayer(players);
        auto* player = recipient->identity.player.load(std::memory_order_acquire);
        if (IsUnitLive(player)) return player;
    }
    return GetHostMainPlayer(players);
}

using GunlanceCollisionQuery = std::uint64_t(__fastcall*)(void*, void*);
using GunlanceStakeSpawnFn = void*(__fastcall*)(void*);
GunlanceCollisionQuery g_orig_gunlance_collision_query = nullptr;
FnUnitOnMessage_t g_orig_gunlance_collision_update = nullptr;
GunlanceStakeSpawnFn g_orig_gunlance_stake_spawn = nullptr;

std::uint64_t __fastcall Detour_GunlanceCollisionQuery(void* shell, void* collision) {
    DetourActiveGuard guard;
    auto* owner = FindShellOwner(shell);
    ObjectContextScope scope(owner, FindShellSource(shell));
    return g_orig_gunlance_collision_query(shell, collision);
}

void __fastcall Detour_GunlanceCollisionUpdate(void* shell, void* collision) {
    DetourActiveGuard guard;
    auto* owner = FindShellOwner(shell);
    ObjectContextScope scope(owner, FindShellSource(shell));
    g_orig_gunlance_collision_update(shell, collision);
}

void* __fastcall Detour_GunlanceStakeSpawn(void* shell) {
    DetourActiveGuard guard;
    auto* owner = FindShellOwner(shell);
    ObjectContextScope scope(owner, FindShellSource(shell));
    return g_orig_gunlance_stake_spawn(shell);
}

std::int32_t __fastcall Detour_FloatShellPlayerSlot(void* player, std::uint32_t session) {
    DetourActiveGuard guard;
    if (auto* ctx = g_players.FindByPlayer(player)) {
        return static_cast<std::int32_t>(ctx->identity.slot_id & 3U);
    }
    const auto query = EngineFn<FnUPlayerGetIndexInSession_t>(g_base, kRvaFnUPlayerGetIndexInSession);
    std::int32_t idx = player ? query(player, 0x80U) : -1;
    if (idx < 0 && player) idx = query(player, session);
    return (idx >= 0 && idx < 4) ? idx : 0;
}

void __fastcall Detour_UPlayerStartGradualHeal(void* pl, const void* healParam, float multiplier,
                                               std::uint32_t itemId, std::int32_t casterIdx) {
    DetourActiveGuard guard;
    auto* recipientCtx = g_players.FindByPlayer(pl);
    SimContextScope scope(recipientCtx);
    std::int32_t safeSlot = casterIdx;
    if (safeSlot < 0 || safeSlot >= 4) {
        if (const auto* src = CurrentSourceContext()) {
            safeSlot = static_cast<std::int32_t>(src->identity.slot_id & 3U);
        } else if (recipientCtx) {
            safeSlot = static_cast<std::int32_t>(recipientCtx->identity.slot_id & 3U);
        } else {
            safeSlot &= 3;
        }
    }
    g_orig_uplayer_start_gradual_heal(pl, healParam, multiplier, itemId, safeSlot);
}

void __fastcall Detour_UPlayerCancelGradualHeal(void* pl, std::int32_t casterIdx) {
    DetourActiveGuard guard;
    if (!pl || casterIdx < 0) return;
    auto* recipientCtx = g_players.FindByPlayer(pl);
    SimContextScope scope(recipientCtx);
    std::int32_t safeSlot = casterIdx;
    if (safeSlot >= 4) {
        const auto query = EngineFn<FnUPlayerGetIndexInSession_t>(g_base, kRvaFnUPlayerGetIndexInSession);
        bool matched = false;
        for (std::uint32_t slot = 0U; slot < kMaxLocalPlayers; ++slot) {
            auto& cand = g_players.Slot(slot);
            void* candPl = cand.identity.player.load(std::memory_order_acquire);
            if (!candPl || !cand.IsActive() || !IsUnitLive(candPl)) continue;
            if (query(candPl, 0x80U) == casterIdx) {
                safeSlot = static_cast<std::int32_t>(slot & 3U);
                matched = true;
                if (candPl == pl &&
                    CRefAt<std::uint32_t>(pl, 0xEBDCU + static_cast<std::size_t>(safeSlot) * 0x40U) != 0U) {
                    RefAt<std::uint32_t>(pl, 0x8948U) |= 0x8000U;
                }
                break;
            }
        }
        if (!matched) return;
    }
    g_orig_uplayer_cancel_gradual_heal(pl, safeSlot);
}

void __fastcall Detour_HornDequeueSongs(void* hornWp, void* packet) {
    DetourActiveGuard guard;
    std::int32_t songs[3] = {-1, -1, -1};
    if (hornWp) {
        songs[0] = CRefAt<std::int32_t>(hornWp, 0x24D8U);
        songs[1] = CRefAt<std::int32_t>(hornWp, 0x24DCU);
        songs[2] = CRefAt<std::int32_t>(hornWp, 0x24E0U);
    }
    g_orig_horn_dequeue_songs(hornWp, packet);
    DeliverLocalHornSongs(hornWp, songs);
}

std::uint8_t __fastcall Detour_HornRecitalSelfVfx(void* players, void* candidate) {
    DetourActiveGuard guard;
    if (const auto* actor = CurrentSimContext()) {
        return actor->identity.player.load(std::memory_order_acquire) == candidate ? 1U : 0U;
    }
    return IsHostMainPlayer(players, candidate) ? 1U : 0U;
}

template<std::uintptr_t Rva>
FnCloneShellClosure g_shell_closure_clone = nullptr;

template<std::uintptr_t Rva>
void* __fastcall Detour_ShellClosureClone(const void* from, void* to) {
    DetourActiveGuard guard;
    return CloneShellClosure(from, to, g_shell_closure_clone<Rva>);
}

FnInvokeShellClosure g_orig_shell_closure_invoke = nullptr;

void __fastcall Detour_ShellClosureInvoke(void* closure, void* arg2, void* arg3, void* arg4, void* arg5) {
    DetourActiveGuard guard;
    InvokeShellClosure(closure, arg2, arg3, arg4, arg5, g_orig_shell_closure_invoke);
}

std::uint8_t __fastcall Detour_ShellClosureSource(void*, void* player) {
    DetourActiveGuard guard;
    return IsDeferredShellSource(player);
}

std::uint8_t __fastcall Detour_CollisionRecipient(void* players, void* player) {
    DetourActiveGuard guard;
    auto* recipient = CurrentRecipientContext();
    return recipient ? recipient == FindLiveLocalActor(player) : IsHostMainPlayer(players, player);
}

void __fastcall Detour_FloatShellGrant(void* effects, std::int32_t effect, std::int32_t strength, std::uint8_t apply,
                                      void* sourceData, std::uint32_t weaponType) {
    DetourActiveGuard guard;
    DeliverFloatShellGrant(effects, effect, strength, apply, sourceData, weaponType);
}

std::uint8_t __fastcall Detour_TimelineCompanionIsWorldHost(void* players, void* player) {
    DetourActiveGuard guard;
    return IsHostMainPlayer(players, player);
}

std::uint8_t __fastcall Detour_TimelineCompanionFlag(void* system) {
    DetourActiveGuard guard;
    return ReadActorCompanionFlag(system);
}

template<typename Result, std::uintptr_t Rva>
Result (__fastcall* g_actor_action)(void*) = nullptr;

template<typename Result, std::uintptr_t Rva>
Result __fastcall Detour_ActorAction(void* action) {
    DetourActiveGuard guard;
    auto* actor = FindLiveLocalActor(CRefAt<void*>(action, 0x28U));
    SimContextScope scope(actor);
    SourceContextScope source(actor);
    return g_actor_action<Result, Rva>(action);
}

FnUnitOnMessage_t g_orig_companion_progress_action = nullptr;

void __fastcall Detour_CompanionProgressAction(void* action, void* argument) {
    DetourActiveGuard guard;
    auto* actor = FindLiveLocalActor(CRefAt<void*>(action, 0x28U));
    SimContextScope scope(actor);
    SourceContextScope source(actor);
    g_orig_companion_progress_action(action, argument);
}

FnUPlayerU8_t g_orig_death_end_action = nullptr;
FnUPlayerU8_t g_orig_actor_cleanup_action = nullptr;
FnUPlayerU8_t g_orig_transition_action = nullptr;
FnGuiTransitionCopy g_orig_gui_transition_copy = nullptr;

std::uint8_t __fastcall Detour_TransitionAction(void* action) {
    DetourActiveGuard guard;
    auto* actor = FindLiveLocalActor(CRefAt<void*>(action, 0x28U));
    ObjectContextScope scope(actor, actor);
    return g_orig_transition_action(action);
}

template<std::uintptr_t Target>
void __fastcall Detour_QueueActorGuiTransition(void* gui, void* first, void* second, void* unit) {
    DetourActiveGuard guard;
    QueueActorGuiTransition(gui, first, second, unit, EngineFn<FnGuiTransitionRequest>(g_base, Target));
}

void* __fastcall Detour_GuiTransitionCopy(void* entry, void* request) {
    DetourActiveGuard guard;
    return CopyGuiTransition(entry, request, g_orig_gui_transition_copy);
}

std::uint8_t __fastcall Detour_DeathEndAction(void* action) {
    DetourActiveGuard guard;
    return RunDeathAction(action, g_orig_death_end_action);
}

std::uint8_t __fastcall Detour_ActorCleanupAction(void* action) {
    DetourActiveGuard guard;
    auto* actor = FindLiveLocalActor(CRefAt<void*>(action, 0x28U));
    ObjectContextScope scope(actor, actor);
    PlayerPresentationScope presentation(actor);
    return g_orig_actor_cleanup_action(action);
}

FnUnitOnMessage_t g_orig_actor_geometry_update = nullptr;

void __fastcall Detour_ActorGeometryUpdate(void* actorObject, void* target) {
    DetourActiveGuard guard;
    auto* actor = FindObjectActor(actorObject);
    ObjectContextScope scope(actor, actor);
    g_orig_actor_geometry_update(actorObject, target);
}

void __fastcall Detour_SiegeAreaCommit(void* players, std::int32_t area) {
    DetourActiveGuard guard;
    CommitActorSiegeArea(players, area);
}

void __fastcall Detour_ActorCameraGeometry(void* camera, const void* geometry) {
    DetourActiveGuard guard;
    if (IsCurrentContextViewFocus()) {
        using Apply = void(__fastcall*)(void*, const void*);
        EngineFn<Apply>(g_base, kRvaFnActorCameraGeometry)(camera, geometry);
    }
}

void* __fastcall Detour_RendererViewController(void* nativePlayer) {
    DetourActiveGuard guard;
    return QueryViewController(nativePlayer);
}

FnVoidPtr_t g_orig_scene_update_weapon_mode = nullptr;
using SceneCopy = void(__fastcall*)(void*, void*, std::uint8_t);
SceneCopy g_orig_scene_copy_weapon = nullptr;
SceneCopy g_orig_scene_copy_player = nullptr;
FnUnitOnMessage_t g_orig_scene_copy_player_fields = nullptr;
FnVoidPtr_t g_orig_player_parts_scene = nullptr;
FnVoidPtr_t g_orig_secondary_parts_scene = nullptr;

void __fastcall Detour_PlayerPartsScene(void* player) {
    DetourActiveGuard guard;
    RunActorScene(player, player, g_orig_player_parts_scene);
}

void __fastcall Detour_SecondaryPartsScene(void* object) {
    DetourActiveGuard guard;
    RunActorScene(object, CRefAt<void*>(object, 0x998U), g_orig_secondary_parts_scene);
}

void __fastcall Detour_SceneSetWeaponMode(void* scene, std::int32_t mode) {
    DetourActiveGuard guard;
    SetActorSceneMode(scene, mode);
}


void __fastcall Detour_SceneUpdateWeaponMode(void* scene) {
    DetourActiveGuard guard;
    UpdateActorSceneModes(scene, g_orig_scene_update_weapon_mode);
}

void __fastcall Detour_SceneCopyWeapon(void* scene, void* object, std::uint8_t nativeView) {
    DetourActiveGuard guard;
    CopyActorScene(scene, object, nativeView, g_orig_scene_copy_weapon);
}

void __fastcall Detour_SceneCopyPlayer(void* scene, void* object, std::uint8_t nativeView) {
    DetourActiveGuard guard;
    CopyActorScene(scene, object, nativeView, g_orig_scene_copy_player);
}

void __fastcall Detour_SceneCopyPlayerFields(void* scene, void* object) {
    DetourActiveGuard guard;
    CopyActorSceneFields(scene, object, g_orig_scene_copy_player_fields);
}


bool RemoveAllHooksInternal() {
    bool allRestored = true;
    allRestored = RemoveHook(g_hk_scene_copy_player_fields) && allRestored;
    allRestored = RemoveHook(g_hk_scene_copy_player) && allRestored;
    allRestored = RemoveHook(g_hk_scene_copy_weapon) && allRestored;
    allRestored = RemoveHook(g_hk_scene_update_weapon_mode) && allRestored;
    allRestored = RemoveHook(g_hk_scene_set_weapon_mode) && allRestored;
    allRestored = RemoveHook(g_hk_actor_cleanup_scene_flag) && allRestored;
    allRestored = RemoveHook(g_hk_death_end_fade_completion) && allRestored;
    allRestored = RemoveHook(g_hk_actor_geometry_update) && allRestored;
    allRestored = RemoveHook(g_hk_actor_cleanup_action) && allRestored;
    allRestored = RemoveHook(g_hk_stage_music_action) && allRestored;
    allRestored = RemoveHook(g_hk_siege_area_action) && allRestored;
    allRestored = RemoveHook(g_hk_companion_progress_action) && allRestored;
    allRestored = RemoveHook(g_hk_companion_exit_action) && allRestored;
    allRestored = RemoveHook(g_hk_companion_dismiss_action) && allRestored;
    allRestored = RemoveHook(g_hk_death_end_action) && allRestored;
    allRestored = RemoveHook(g_hk_shell_closure_invoke) && allRestored;
    allRestored = RemoveHook(g_hk_slinger_closure_clone) && allRestored;
    allRestored = RemoveHook(g_hk_arrow_closure_clone) && allRestored;
    allRestored = RemoveHook(g_hk_horn_recital_self_vfx) && allRestored;
    allRestored = RemoveHook(g_hk_horn_dequeue_songs) && allRestored;
    allRestored = RemoveHook(g_hk_uplayer_cancel_gradual_heal) && allRestored;
    allRestored = RemoveHook(g_hk_uplayer_start_gradual_heal) && allRestored;
    allRestored = RemoveHook(g_hk_float_shell_slot_second) && allRestored;
    allRestored = RemoveHook(g_hk_float_shell_slot_first) && allRestored;
    allRestored = RemoveHook(g_hk_gunlance_stake_spawn) && allRestored;
    allRestored = RemoveHook(g_hk_gunlance_shot_message) && allRestored;
    allRestored = RemoveHook(g_hk_gunlance_collision_update) && allRestored;
    allRestored = RemoveHook(g_hk_gunlance_collision_query) && allRestored;
    allRestored = RemoveHook(g_hk_monster_hit_reaction) && allRestored;
    allRestored = RemoveHook(g_hk_monster_hit_counter) && allRestored;
    allRestored = RemoveHook(g_hk_float_shell_message) && allRestored;
    allRestored = RemoveHook(g_hk_dragon_energy_message) && allRestored;
    allRestored = RemoveHook(g_hk_hot_wind_laser_message) && allRestored;
    allRestored = RemoveHook(g_hk_hot_wind_collision_message) && allRestored;
    allRestored = RemoveHook(g_hk_wind_collision_message) && allRestored;
    allRestored = RemoveHook(g_hk_shell_breakable_message) && allRestored;
    allRestored = RemoveHook(g_hk_gimmick_collision_message) && allRestored;
    allRestored = RemoveHook(g_hk_monster_collision_message) && allRestored;
    allRestored = RemoveHook(g_hk_kinsect_message) && allRestored;
    allRestored = RemoveHook(g_hk_claw_message) && allRestored;
    allRestored = RemoveHook(g_hk_float_shell_move) && allRestored;
    allRestored = RemoveHook(g_hk_slinger_hit_reaction) && allRestored;
    allRestored = RemoveHook(g_hk_arrow_hit_reaction) && allRestored;
    allRestored = RemoveHook(g_hk_light_bowgun_move) && allRestored;
    allRestored = RemoveHook(g_hk_heavy_bowgun_move) && allRestored;
    allRestored = RemoveHook(g_hk_weapon_scene_move) && allRestored;
    allRestored = RemoveHook(g_hk_scheduler_player_addon_apply) && allRestored;
    allRestored = RemoveHook(g_hk_long_sword_counter_shell_message) && allRestored;
    allRestored = RemoveHook(g_hk_slinger_check_hit) && allRestored;
    allRestored = RemoveHook(g_hk_slinger_create_hit_shell) && allRestored;
    allRestored = RemoveHook(g_hk_arrow_create_hit_shell) && allRestored;
    allRestored = RemoveHook(g_hk_capture_net_hit) && allRestored;
    allRestored = RemoveHook(g_hk_kinsect_marking_hit) && allRestored;
    allRestored = RemoveHook(g_hk_wyvernblast_shot_hit) && allRestored;
    allRestored = RemoveHook(g_hk_gunner_shell_phase_two) && allRestored;
    allRestored = RemoveHook(g_hk_gunlance_shell_phase_two) && allRestored;
    allRestored = RemoveHook(g_hk_hunting_horn_late_move) && allRestored;
    allRestored = RemoveHook(g_hk_bowgun_weapon_init) && allRestored;
    allRestored = RemoveHook(g_hk_bow_weapon_init) && allRestored;
    allRestored = RemoveHook(g_hk_main_weapon_init) && allRestored;
    allRestored = RemoveHook(g_hk_shell_phase_three) && allRestored;
    allRestored = RemoveHook(g_hk_shell_phase_two) && allRestored;
    allRestored = RemoveHook(g_hk_human_unit_phase_three) && allRestored;
    allRestored = RemoveHook(g_hk_human_unit_phase_two) && allRestored;
    allRestored = RemoveHook(g_hk_quest_exit_receiver5) && allRestored;
    allRestored = RemoveHook(g_hk_quest_exit_receiver4) && allRestored;
    allRestored = RemoveHook(g_hk_quest_exit_receiver3) && allRestored;
    allRestored = RemoveHook(g_hk_quest_exit_receiver2) && allRestored;
    allRestored = RemoveHook(g_hk_quest_exit_receiver1) && allRestored;
    allRestored = RemoveHook(g_hk_renderer_view_controller1b19da0) && allRestored;
    allRestored = RemoveHook(g_hk_renderer_view_controller1b19d00) && allRestored;
    allRestored = RemoveHook(g_hk_renderer_view_controller1b19c60) && allRestored;
    allRestored = RemoveHook(g_hk_renderer_view_controller1b19b40) && allRestored;
    allRestored = RemoveHook(g_hk_renderer_view_controller1b19a30) && allRestored;
    allRestored = RemoveHook(g_hk_float_shell_grant) && allRestored;
    allRestored = RemoveHook(g_hk_actor_camera_geometry) && allRestored;
    allRestored = RemoveHook(g_hk_siege_area_commit) && allRestored;
    allRestored = RemoveHook(g_hk_hud_selection_controller) && allRestored;
    allRestored = RemoveHook(g_hk_hud_status_controller) && allRestored;
    allRestored = RemoveHook(g_hk_player_death_controller) && allRestored;
    allRestored = RemoveHook(g_hk_wide_range_recipient_controller) && allRestored;
    allRestored = RemoveHook(g_hk_player_cleanup_controller) && allRestored;
    allRestored = RemoveHook(g_hk_player_phase_two_controller) && allRestored;
    allRestored = RemoveHook(g_hk_stage_camera_world_participant) && allRestored;
    allRestored = RemoveHook(g_hk_stage_camera_world_actor) && allRestored;
    allRestored = RemoveHook(g_hk_player_init_world_lighting) && allRestored;
    allRestored = RemoveHook(g_hk_controller_post_command_actor) && allRestored;
    allRestored = RemoveHook(g_hk_player_respawn_actor) && allRestored;
    allRestored = RemoveHook(g_hk_player_initial_reset) && allRestored;
    allRestored = RemoveHook(g_hk_player_build_controller) && allRestored;
    allRestored = RemoveHook(g_hk_reset_camera_actor) && allRestored;
    allRestored = RemoveHook(g_hk_monster_search_target) && allRestored;
    allRestored = RemoveHook(g_hk_quest_exit_camera_controller) && allRestored;
    allRestored = RemoveHook(g_hk_quest_exit_camera_actor) && allRestored;
    allRestored = RemoveHook(g_hk_slinger_deferred_source) && allRestored;
    allRestored = RemoveHook(g_hk_arrow_deferred_source) && allRestored;
    allRestored = RemoveHook(g_hk_float_shell_source_controller) && allRestored;
    allRestored = RemoveHook(g_hk_float_shell_recipient) && allRestored;
    allRestored = RemoveHook(g_hk_player_init_lighting_controller) && allRestored;
    allRestored = RemoveHook(g_hk_respawn_lighting_controller) && allRestored;
    allRestored = RemoveHook(g_hk_music_action_lighting_controller) && allRestored;
    allRestored = RemoveHook(g_hk_lighting_reset_controller) && allRestored;
    allRestored = RemoveHook(g_hk_lighting_effect_controller) && allRestored;
    allRestored = RemoveHook(g_hk_effect_hit_actor) && allRestored;
    allRestored = RemoveHook(g_hk_camera_effect_view_actor) && allRestored;
    allRestored = RemoveHook(g_hk_effect_view_actor) && allRestored;
    allRestored = RemoveHook(g_hk_kinsect_scene_view) && allRestored;
    allRestored = RemoveHook(g_hk_weapon_child_scene_view) && allRestored;
    allRestored = RemoveHook(g_hk_weapon_scene_view) && allRestored;
    allRestored = RemoveHook(g_hk_shell_hit_view) && allRestored;
    allRestored = RemoveHook(g_hk_player_secondary_scene_view) && allRestored;
    allRestored = RemoveHook(g_hk_player_unit_scene_view) && allRestored;
    allRestored = RemoveHook(g_hk_health_notification_view) && allRestored;
    allRestored = RemoveHook(g_hk_death_end_fade) && allRestored;
    allRestored = RemoveHook(g_hk_death_end_input) && allRestored;
    allRestored = RemoveHook(g_hk_death_update_fade) && allRestored;
    allRestored = RemoveHook(g_hk_death_update_input) && allRestored;
    allRestored = RemoveHook(g_hk_controller_value_view) && allRestored;
    allRestored = RemoveHook(g_hk_claw_scene_view) && allRestored;
    allRestored = RemoveHook(g_hk_hit_effect_view) && allRestored;
    allRestored = RemoveHook(g_hk_player_stage_state_actor) && allRestored;
    allRestored = RemoveHook(g_hk_player_suppress_actor) && allRestored;
    allRestored = RemoveHook(g_hk_player_expiry_actor) && allRestored;
    allRestored = RemoveHook(g_hk_player_part_init_actor) && allRestored;
    allRestored = RemoveHook(g_hk_player_collision_init_actor) && allRestored;
    allRestored = RemoveHook(g_hk_companion_exit) && allRestored;
    allRestored = RemoveHook(g_hk_stage_quest_flag) && allRestored;
    allRestored = RemoveHook(g_hk_transition_queue_actor) && allRestored;
    allRestored = RemoveHook(g_hk_companion_progress) && allRestored;
    allRestored = RemoveHook(g_hk_stage_item_action) && allRestored;
    allRestored = RemoveHook(g_hk_music_first_view) && allRestored;
    allRestored = RemoveHook(g_hk_music_second_view) && allRestored;
    allRestored = RemoveHook(g_hk_music_third_view) && allRestored;
    allRestored = RemoveHook(g_hk_music_fourth_view) && allRestored;
    allRestored = RemoveHook(g_hk_music_stop_view) && allRestored;
    allRestored = RemoveHook(g_hk_stage_area_release) && allRestored;
    allRestored = RemoveHook(g_hk_actor_geometry) && allRestored;
    allRestored = RemoveHook(g_hk_companion_dismiss) && allRestored;
    allRestored = RemoveHook(g_hk_actor_cleanup) && allRestored;
    allRestored = RemoveHook(g_hk_siege_area_read) && allRestored;
    allRestored = RemoveHook(g_hk_local_action_state) && allRestored;
    allRestored = RemoveHook(g_hk_stage_actor_update) && allRestored;
    allRestored = RemoveHook(g_hk_siege_area_enter) && allRestored;
    allRestored = RemoveHook(g_hk_siege_area_release) && allRestored;
    allRestored = RemoveHook(g_hk_timeline_companion_flags) && allRestored;
    allRestored = RemoveHook(g_hk_timeline_companion_event) && allRestored;
    allRestored = RemoveHook(g_hk_timeline_stage_transaction) && allRestored;
    allRestored = RemoveHook(g_hk_gui_transition_copy) && allRestored;
    allRestored = RemoveHook(g_hk_transition_action) && allRestored;
    allRestored = RemoveHook(g_hk_gui_transition_queue_default) && allRestored;
    allRestored = RemoveHook(g_hk_gui_transition_queue_alternate) && allRestored;
    allRestored = RemoveHook(g_hk_gui_transition_open) && allRestored;
    allRestored = RemoveHook(g_hk_weapon_init_owner) && allRestored;
    allRestored = RemoveHook(g_hk_gimmick_collision_receiver) && allRestored;
    allRestored = RemoveHook(g_hk_monster_hit_counter_authority) && allRestored;
    allRestored = RemoveHook(g_hk_monster_hit_transport) && allRestored;
    allRestored = RemoveHook(g_hk_float_shell_timer_controller) && allRestored;
    allRestored = RemoveHook(g_hk_weapon_motion_owner) && allRestored;
    allRestored = RemoveHook(g_hk_weapon_motion_actor) && allRestored;
    allRestored = RemoveHook(g_hk_player_parts_scene) && allRestored;
    allRestored = RemoveHook(g_hk_secondary_parts_scene) && allRestored;
    allRestored = RemoveHook(g_hk_wp00_message) && allRestored;
    allRestored = RemoveHook(g_hk_wp01_message) && allRestored;
    allRestored = RemoveHook(g_hk_wp02_message) && allRestored;
    allRestored = RemoveHook(g_hk_wp03_message) && allRestored;
    allRestored = RemoveHook(g_hk_wp04_message) && allRestored;
    allRestored = RemoveHook(g_hk_shared_weapon_message) && allRestored;
    allRestored = RemoveHook(g_hk_wp06_message) && allRestored;
    allRestored = RemoveHook(g_hk_wp08_message) && allRestored;
    allRestored = RemoveHook(g_hk_wp09_message) && allRestored;
    allRestored = RemoveHook(g_hk_wp10_message) && allRestored;
    allRestored = RemoveHook(g_hk_bowgun_message) && allRestored;
    allRestored = RemoveHook(g_hk_arrow_message) && allRestored;
    allRestored = RemoveHook(g_hk_slinger_message) && allRestored;
    allRestored = RemoveHook(g_hk_gunlance_shell_message) && allRestored;
    allRestored = RemoveHook(g_hk_kinsect_dust_message) && allRestored;
    allRestored = RemoveHook(g_hk_wide_range_item_prompt) && allRestored;
    allRestored = RemoveHook(g_hk_wide_range_item_result) && allRestored;
    allRestored = RemoveHook(g_hk_wide_range_item_stat) && allRestored;
    allRestored = RemoveHook(g_hk_timeline_companion_flag) && allRestored;
    allRestored = RemoveHook(g_hk_scope_mouse_wheel_read) && allRestored;
    allRestored = RemoveHook(g_hk_scope_mouse_wheel_scale) && allRestored;
    allRestored = RemoveHook(g_hk_wide_range_item_actor) && allRestored;
    allRestored = RemoveHook(g_hk_led_submit) && allRestored;
    allRestored = RemoveHook(g_hk_led_record_argument) && allRestored;
    allRestored = RemoveHook(g_hk_radial_craft_run) && allRestored;
    allRestored = RemoveHook(g_hk_radial_craft_setup) && allRestored;
    allRestored = RemoveHook(g_hk_radial_craft_can_make) && allRestored;
    allRestored = RemoveHook(g_hk_uaiem_calc_search_rate) && allRestored;
    allRestored = RemoveHook(g_hk_ccamshakemgr_update) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_hide_pop_icon) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_show_pop_icon) && allRestored;
    allRestored = RemoveHook(g_hk_scamera_world_to_screen) && allRestored;
    allRestored = RemoveHook(g_hk_ugui_hud_slinger_apply_msg) && allRestored;
    allRestored = RemoveHook(g_hk_swwise_spacial_move) && allRestored;
    allRestored = RemoveHook(g_hk_swwise_bgm_move) && allRestored;
    allRestored = RemoveHook(g_hk_smhwwise_update_listener) && allRestored;
    allRestored = RemoveHook(g_hk_splayer_on_net_member_join) && allRestored;
    allRestored = RemoveHook(g_hk_radial_shortcut_refresh) && allRestored;
    allRestored = RemoveHook(g_hk_apply_pouch_hud_refresh) && allRestored;
    allRestored = RemoveHook(g_hk_pouch_camp_hud_refresh_fn) && allRestored;
    BindStatusSideBarOriginals(nullptr, nullptr);
    allRestored = RemoveHook(g_hk_status_sidebar_refresh) && allRestored;
    allRestored = RemoveHook(g_hk_status_sidebar_load_start_menu) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_update_item_bar) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_process_radial_item) && allRestored;
    allRestored = RemoveHook(g_hk_umhgui_move_after) && allRestored;
    allRestored = RemoveHook(g_hk_umhgui_move) && allRestored;
    allRestored = RemoveHook(g_hk_plmaster_update_slinger_aim_flags) && allRestored;
    allRestored = RemoveHook(g_hk_plmaster_read_pad) && allRestored;
    allRestored = RemoveHook(g_hk_smhcamera_return_to_main_instant) && allRestored;
    allRestored = RemoveHook(g_hk_smhcamera_return_to_main_2) && allRestored;
    allRestored = RemoveHook(g_hk_smhcamera_return_to_main) && allRestored;
    allRestored = RemoveHook(g_hk_smhcamera_blend_to_cam) && allRestored;
    allRestored = RemoveHook(g_hk_scamera_set_active_cam_raw) && allRestored;
    allRestored = RemoveHook(g_hk_udepth_color_filter_draw) && allRestored;
    allRestored = RemoveHook(g_hk_uradial_blur_filter_draw) && allRestored;
    allRestored = RemoveHook(g_hk_unew_dof_filter_draw) && allRestored;
    allRestored = RemoveHook(g_hk_scamera_draw) && allRestored;
    allRestored = RemoveHook(g_hk_smhcamera_move) && allRestored;

    allRestored = RemoveHook(g_hk_plmaster_phase2_cam_and_filter) && allRestored;
    allRestored = RemoveHook(g_hk_uaiem_notify_alert_state) && allRestored;
    allRestored = RemoveHook(g_hk_uaiem_broadcast_combat_state) && allRestored;
    allRestored = RemoveHook(g_hk_squest_add_monster_damage) && allRestored;
    allRestored = RemoveHook(g_hk_splayer_notify_hit_b) && allRestored;
    allRestored = RemoveHook(g_hk_splayer_notify_hit_a) && allRestored;
    allRestored = RemoveHook(g_hk_smhtelemetry_record) && allRestored;
    allRestored = RemoveHook(g_hk_squest_inc_stat_action) && allRestored;
    allRestored = RemoveHook(g_hk_cmd_rstick_set_kb_axes) && allRestored;
    allRestored = RemoveHook(g_hk_umhcamera_move) && allRestored;
    allRestored = RemoveHook(g_hk_cpobjcoll_get_coll_node) && allRestored;
    allRestored = RemoveHook(g_hk_smhcam_add_shake) && allRestored;
    allRestored = RemoveHook(g_hk_smhcam_clear_all_shakes) && allRestored;
    allRestored = RemoveHook(g_hk_plcamctrl_update_render_dof) && allRestored;
    allRestored = RemoveHook(g_hk_plcamctrl_read_mouse_delta) && allRestored;
    allRestored = RemoveHook(g_hk_plcamctrl_update_auto_target) && allRestored;
    allRestored = RemoveHook(g_hk_plcamctrl_move) && allRestored;
    allRestored = RemoveHook(g_hk_plcamctrl_sub99b50) && allRestored;
    allRestored = RemoveHook(g_hk_ccamshakemgr_stop) && allRestored;
    allRestored = RemoveHook(g_hk_act_pose_on_eval) && allRestored;
    allRestored = RemoveHook(g_hk_act_gesture_on_eval) && allRestored;
    allRestored = RemoveHook(g_hk_uaiem_set_target_combat_state) && allRestored;
    allRestored = RemoveHook(g_hk_suserdata_get_save) && allRestored;
    allRestored = RemoveHook(g_hk_modoridama_update) && allRestored;
    allRestored = RemoveHook(g_hk_cmd_ctrl_calc_stick_dir) && allRestored;
    allRestored = RemoveHook(g_hk_yokuryu_warp_on_enter) && allRestored;
    allRestored = RemoveHook(g_hk_squest_inc_stat_e0) && allRestored;
    allRestored = RemoveHook(g_hk_squest_record_mount) && allRestored;
    allRestored = RemoveHook(g_hk_squest_add_stat_d8) && allRestored;
    allRestored = RemoveHook(g_hk_squest_inc_stat_by_idx) && allRestored;
    allRestored = RemoveHook(g_hk_squest_inc170_f8) && allRestored;
    allRestored = RemoveHook(g_hk_squest_inc170_f4) && allRestored;
    allRestored = RemoveHook(g_hk_squest_inc170_f0) && allRestored;
    allRestored = RemoveHook(g_hk_squest_inc170_f_c) && allRestored;
    allRestored = RemoveHook(g_hk_squest_inc170_e_c) && allRestored;
    allRestored = RemoveHook(g_hk_squest_inc17100) && allRestored;
    allRestored = RemoveHook(g_hk_squest_inc170_d_c) && allRestored;
    allRestored = RemoveHook(g_hk_squest_inc170_e8) && allRestored;
    allRestored = RemoveHook(g_hk_squest_inc17128) && allRestored;
    allRestored = RemoveHook(g_hk_squest_inc17108) && allRestored;
    allRestored = RemoveHook(g_hk_squest_add_elapsed) && allRestored;
    allRestored = RemoveHook(g_hk_squest_inc170_b0) && allRestored;
    allRestored = RemoveHook(g_hk_squest_publish_stats) && allRestored;
    allRestored = RemoveHook(g_hk_squest_monster_stat1708_c) && allRestored;
    allRestored = RemoveHook(g_hk_squest_monster_stat170_d0) && allRestored;
    allRestored = RemoveHook(g_hk_squest_monster_stat1709_c) && allRestored;
    allRestored = RemoveHook(g_hk_squest_inc_item_used) && allRestored;
    allRestored = RemoveHook(g_hk_save_record_item_found) && allRestored;
    allRestored = RemoveHook(g_hk_save_set_progress_bit) && allRestored;
    allRestored = RemoveHook(g_hk_save_unlock_guild_card_bit) && allRestored;
    allRestored = RemoveHook(g_hk_schat_wishlist_progress) && allRestored;
    allRestored = RemoveHook(g_hk_schat_wide_range_msg) && allRestored;
    allRestored = RemoveHook(g_hk_schat_show_message) && allRestored;
    allRestored = RemoveHook(g_hk_schat_auto_shoutout) && allRestored;
    allRestored = RemoveHook(g_hk_cfade_start) && allRestored;
    allRestored = RemoveHook(g_hk_cact_die_update) && allRestored;
    allRestored = RemoveHook(g_hk_cact_die_compare_fade) && allRestored;
    allRestored = RemoveHook(g_hk_pl_master_pre_move) && allRestored;
    allRestored = RemoveHook(g_hk_player_respawn) && allRestored;
    allRestored = RemoveHook(g_hk_player_controller_cleanup) && allRestored;
    allRestored = RemoveHook(g_hk_player_render_fade) && allRestored;
    allRestored = RemoveHook(g_hk_copy_hud_notification) && allRestored;
    allRestored = RemoveHook(g_hk_receive_hud_notification) && allRestored;
    allRestored = RemoveHook(g_hk_hud_event_code) && allRestored;
    allRestored = RemoveHook(g_hk_camera_event_participant) && allRestored;
    allRestored = RemoveHook(g_hk_respawn_audio_event) && allRestored;
    allRestored = RemoveHook(g_hk_respawn_audio_transition) && allRestored;
    allRestored = RemoveHook(g_hk_pre_move_render_origin) && allRestored;
    allRestored = RemoveHook(g_hk_pre_move_render_position) && allRestored;
    allRestored = RemoveHook(g_hk_player_init_light_output) && allRestored;
    allRestored = RemoveHook(g_hk_player_light_output) && allRestored;
    allRestored = RemoveHook(g_hk_player_light_scale_output) && allRestored;
    allRestored = RemoveHook(g_hk_camera_event_render_output) && allRestored;
    allRestored = RemoveHook(g_hk_camera_event_dirty_start) && allRestored;
    allRestored = RemoveHook(g_hk_camera_event_dirty_end) && allRestored;
    allRestored = RemoveHook(g_hk_camera_event_transition) && allRestored;
    allRestored = RemoveHook(g_hk_camera_lens_fallback) && allRestored;
    allRestored = RemoveHook(g_hk_camera_lens_active) && allRestored;
    allRestored = RemoveHook(g_hk_fade_arrival) && allRestored;
    allRestored = RemoveHook(g_hk_fade_travel_start) && allRestored;
    allRestored = RemoveHook(g_hk_fade_travel_restart) && allRestored;
    allRestored = RemoveHook(g_hk_fade_farcaster_start) && allRestored;
    allRestored = RemoveHook(g_hk_fade_farcaster_state) && allRestored;
    allRestored = RemoveHook(g_hk_fade_event_start) && allRestored;
    allRestored = RemoveHook(g_hk_fade_pre_move) && allRestored;
    allRestored = RemoveHook(g_hk_camera_shake_add) && allRestored;
    allRestored = RemoveHook(g_hk_camera_shake_select) && allRestored;
    allRestored = RemoveHook(g_hk_current_companion) && allRestored;
    allRestored = RemoveHook(g_hk_popup_companion_check) && allRestored;
    allRestored = RemoveHook(g_hk_popup_companion_use) && allRestored;
    allRestored = RemoveHook(g_hk_camera_event_companion) && allRestored;
    allRestored = RemoveHook(g_hk_camera_event_other_companions) && allRestored;
    allRestored = RemoveHook(g_hk_time_effect_update) && allRestored;
    allRestored = RemoveHook(g_hk_time_effect_reset) && allRestored;
    allRestored = RemoveHook(g_hk_time_effects_clear_request) && allRestored;
    allRestored = RemoveHook(g_hk_time_effects_start_request) && allRestored;
    allRestored = RemoveHook(g_hk_time_effects_start_latch) && allRestored;
    allRestored = RemoveHook(g_hk_time_effects_event_request) && allRestored;
    allRestored = RemoveHook(g_hk_time_effects_event_latch) && allRestored;
    allRestored = RemoveHook(g_hk_interpolation_camera_move) && allRestored;
    allRestored = RemoveHook(g_hk_player_camera_request) && allRestored;
    allRestored = RemoveHook(g_hk_wide_range_controller_delivery) && allRestored;
    allRestored = RemoveHook(g_hk_wide_range_native_target) && allRestored;
    allRestored = RemoveHook(g_hk_resolve_player_spawn_position) && allRestored;
    allRestored = RemoveHook(g_hk_ticket_create_info_extras) && allRestored;
    allRestored = RemoveHook(g_hk_interpolation_instant_output) && allRestored;
    allRestored = RemoveHook(g_hk_interpolation_direct_output) && allRestored;
    allRestored = RemoveHook(g_hk_interpolation_start_output) && allRestored;
    allRestored = RemoveHook(g_hk_interpolation_dirty) && allRestored;
    allRestored = RemoveHook(g_hk_interpolation_camera_matrix) && allRestored;
    allRestored = RemoveHook(g_hk_interpolation_stop_output) && allRestored;
    allRestored = RemoveHook(g_hk_interpolation_active_check) && allRestored;
    allRestored = RemoveHook(g_hk_hud_message) && allRestored;
    allRestored = RemoveHook(g_hk_hud_tutorial_message) && allRestored;
    allRestored = RemoveHook(g_hk_hud_tutorial_parts_message) && allRestored;
    allRestored = RemoveHook(g_hk_schedule_hud_operation) && allRestored;
    allRestored = RemoveHook(g_hk_hud_close) && allRestored;
    allRestored = RemoveHook(g_hk_player_source_latch) && allRestored;
    allRestored = RemoveHook(g_hk_player_death) && allRestored;
    allRestored = RemoveHook(g_hk_player_camera_lens) && allRestored;
    allRestored = RemoveHook(g_hk_stage_phase_owner) && allRestored;
    allRestored = RemoveHook(g_hk_travel_time_effect_reset) && allRestored;
    allRestored = RemoveHook(g_hk_travel_render_fade) && allRestored;
    allRestored = RemoveHook(g_hk_player_camera_fade_request) && allRestored;
    allRestored = RemoveHook(g_hk_player_camera_restore_request) && allRestored;
    allRestored = RemoveHook(g_hk_hud_icon_barter_tick) && allRestored;
    allRestored = RemoveHook(g_hk_hud_photo_input) && allRestored;
    allRestored = RemoveHook(g_hk_hud_item_base_tick) && allRestored;
    allRestored = RemoveHook(g_hk_hud_tutorial_tick) && allRestored;
    allRestored = RemoveHook(g_hk_hud_tutorial_parts_tick) && allRestored;
    allRestored = RemoveHook(g_hk_hud_voice_chat_tick) && allRestored;
    allRestored = RemoveHook(g_hk_hud_photo_setup) && allRestored;
    allRestored = RemoveHook(g_hk_hud_character_model) && allRestored;
    allRestored = RemoveHook(g_hk_hud_select_window_tick) && allRestored;
    allRestored = RemoveHook(g_hk_hud_select_window_load) && allRestored;
    allRestored = RemoveHook(g_hk_hud_select_window_queue) && allRestored;
    allRestored = RemoveHook(g_hk_hud_select_window_cleanup) && allRestored;
    allRestored = RemoveHook(g_hk_hud_select_window_cleanup_fade) && allRestored;
    allRestored = RemoveHook(g_hk_hud_select_window_start_fade) && allRestored;
    allRestored = RemoveHook(g_hk_hud_select_window_end_fade) && allRestored;
    allRestored = RemoveHook(g_hk_hud_customize_setup) && allRestored;
    allRestored = RemoveHook(g_hk_hud_talk_choice_setup) && allRestored;
    allRestored = RemoveHook(g_hk_hud_login_bonus_setup) && allRestored;
    allRestored = RemoveHook(g_hk_hud_start_menu_icon_setup) && allRestored;
    allRestored = RemoveHook(g_hk_hud_quest_info_setup) && allRestored;
    allRestored = RemoveHook(g_hk_hud_item_base_setup) && allRestored;
    allRestored = RemoveHook(g_hk_hud_quest_info_tick) && allRestored;
    allRestored = RemoveHook(g_hk_hud_radar_tick) && allRestored;
    allRestored = RemoveHook(g_hk_hud_pop_icon_tick) && allRestored;
    allRestored = RemoveHook(g_hk_hud_target_camera_show) && allRestored;
    allRestored = RemoveHook(g_hk_hud_target_camera_update) && allRestored;
    allRestored = RemoveHook(g_hk_hud_target_camera_activate) && allRestored;
    allRestored = RemoveHook(g_hk_hud_target_camera_setup) && allRestored;
    allRestored = RemoveHook(g_hk_hud_tutorial_input) && allRestored;
    allRestored = RemoveHook(g_hk_player_controller_init) && allRestored;
    allRestored = RemoveHook(g_hk_player_init_time_effects) && allRestored;
    allRestored = RemoveHook(g_hk_player_init_sound_output) && allRestored;
    allRestored = RemoveHook(g_hk_active_camera_for_owner) && allRestored;
    allRestored = RemoveHook(g_hk_actor_bgm) && allRestored;
    allRestored = RemoveHook(g_hk_fade_travel_wait) && allRestored;
    allRestored = RemoveHook(g_hk_fade_event_phase_first) && allRestored;
    allRestored = RemoveHook(g_hk_fade_event_phase_second) && allRestored;
    allRestored = RemoveHook(g_hk_fade_event_phase_third) && allRestored;
    allRestored = RemoveHook(g_hk_fade_event_phase_fourth) && allRestored;
    allRestored = RemoveHook(g_hk_fade_event_enable) && allRestored;
    allRestored = RemoveHook(g_hk_fade_event_disable) && allRestored;
    allRestored = RemoveHook(g_hk_event_active_camera_output) && allRestored;
    allRestored = RemoveHook(g_hk_plmaster_post_move) && allRestored;
    allRestored = RemoveHook(g_hk_plmaster_command_update) && allRestored;
    allRestored = RemoveHook(g_hk_plmaster_event_move) && allRestored;
    allRestored = RemoveHook(g_hk_uplayer_event_move) && allRestored;
    allRestored = RemoveHook(g_hk_event_render_position) && allRestored;
    allRestored = RemoveHook(g_hk_event_render_reload) && allRestored;
    allRestored = RemoveHook(g_hk_sfade_stop_channel) && allRestored;
    allRestored = RemoveHook(g_hk_sfade_advance_channel) && allRestored;
    allRestored = RemoveHook(g_hk_uimage_plane_filter_draw) && allRestored;
    allRestored = RemoveHook(g_hk_cunit_filter_draw_dispatch) && allRestored;
    allRestored = RemoveHook(g_hk_dof_far_output) && allRestored;
    allRestored = RemoveHook(g_hk_dof_near_output) && allRestored;
    allRestored = RemoveHook(g_hk_dof_far_scale_output) && allRestored;
    allRestored = RemoveHook(g_hk_dof_near_scale_output) && allRestored;
    allRestored = RemoveHook(g_hk_dof_reset_far_output) && allRestored;
    allRestored = RemoveHook(g_hk_dof_reset_near_output) && allRestored;
    allRestored = RemoveHook(g_hk_dof_reset_far_scale_output) && allRestored;
    allRestored = RemoveHook(g_hk_dof_reset_near_scale_output) && allRestored;
    allRestored = RemoveHook(g_hk_clear_guide_target) && allRestored;
    allRestored = RemoveHook(g_hk_ugmbattery_move) && allRestored;
    allRestored = RemoveHook(g_hk_ugm030_008_on_message) && allRestored;
    allRestored = RemoveHook(g_hk_ugm030_201_on_message) && allRestored;
    allRestored = RemoveHook(g_hk_ugm034_on_message) && allRestored;
    allRestored = RemoveHook(g_hk_ugm174_on_message) && allRestored;
    allRestored = RemoveHook(g_hk_sscreenblur_set_b) && allRestored;
    allRestored = RemoveHook(g_hk_sscreenblur_set_a) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_display_popup) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_open_start_menu) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_item_toast) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_popup2) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_popup) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_notify) && allRestored;
    allRestored = RemoveHook(g_hk_pad_raw_down) && allRestored;
    allRestored = RemoveHook(g_hk_pad_raw_repeat) && allRestored;
    allRestored = RemoveHook(g_hk_pad_raw_trigger) && allRestored;
    allRestored = RemoveHook(g_hk_pad_raw_trigger_only) && allRestored;
    allRestored = RemoveHook(g_hk_pad_ui_down) && allRestored;
    allRestored = RemoveHook(g_hk_pad_ui_trigger) && allRestored;
    allRestored = RemoveHook(g_hk_pad_action_down) && allRestored;
    allRestored = RemoveHook(g_hk_pad_action_release) && allRestored;
    allRestored = RemoveHook(g_hk_pad_action_repeat) && allRestored;
    allRestored = RemoveHook(g_hk_pad_action_trigger) && allRestored;
    allRestored = RemoveHook(g_hk_pad_set_input_mask) && allRestored;
    allRestored = RemoveHook(g_hk_pad_set_ui_mask) && allRestored;
    allRestored = RemoveHook(g_hk_pad_set_repeat) && allRestored;
    allRestored = RemoveHook(g_hk_mouse_action_held) && allRestored;
    allRestored = RemoveHook(g_hk_mouse_raw_action_trigger) && allRestored;
    allRestored = RemoveHook(g_hk_kb_action_down) && allRestored;
    allRestored = RemoveHook(g_hk_kb_action_trigger) && allRestored;
    allRestored = RemoveHook(g_hk_kb_action_release) && allRestored;
    allRestored = RemoveHook(g_hk_kb_action_repeat) && allRestored;
    allRestored = RemoveHook(g_hk_kb_ui_down) && allRestored;
    allRestored = RemoveHook(g_hk_kb_ui_trigger) && allRestored;
    allRestored = RemoveHook(g_hk_mouse_raw_down) && allRestored;
    allRestored = RemoveHook(g_hk_mouse_raw_release) && allRestored;
    allRestored = RemoveHook(g_hk_mouse_raw_repeat) && allRestored;
    allRestored = RemoveHook(g_hk_mouse_raw_trigger) && allRestored;
    allRestored = RemoveHook(g_hk_kb_action_held) && allRestored;
    allRestored = RemoveHook(g_hk_kb_raw_action_trigger) && allRestored;
    allRestored = RemoveHook(g_hk_mouse_action_down) && allRestored;
    allRestored = RemoveHook(g_hk_mouse_action_release) && allRestored;
    allRestored = RemoveHook(g_hk_mouse_action_repeat) && allRestored;
    allRestored = RemoveHook(g_hk_mouse_action_trigger) && allRestored;
    allRestored = RemoveHook(g_hk_gui_pad_update) && allRestored;
    allRestored = RemoveHook(g_hk_camera_input_update) && allRestored;
    allRestored = RemoveHook(g_hk_gui_controller_input) && allRestored;
    allRestored = RemoveHook(g_hk_gui_keyboard_input) && allRestored;
    allRestored = RemoveHook(g_hk_gui_cursor_input) && allRestored;
    allRestored = RemoveHook(g_hk_tick_submit_tickets) && allRestored;
    allRestored = RemoveHook(g_hk_pad_left_magnitude) && allRestored;
    allRestored = RemoveHook(g_hk_pad_left_x) && allRestored;
    allRestored = RemoveHook(g_hk_pad_left_y) && allRestored;
    allRestored = RemoveHook(g_hk_pad_left_trigger) && allRestored;
    allRestored = RemoveHook(g_hk_pad_right_magnitude) && allRestored;
    allRestored = RemoveHook(g_hk_pad_right_x) && allRestored;
    allRestored = RemoveHook(g_hk_pad_right_y) && allRestored;
    allRestored = RemoveHook(g_hk_pad_right_trigger) && allRestored;
    allRestored = RemoveHook(g_hk_pad_raw_down_fallback) && allRestored;
    allRestored = RemoveHook(g_hk_pad_reset_repeat) && allRestored;
    allRestored = RemoveHook(g_hk_keyboard_move) && allRestored;
    allRestored = RemoveHook(g_hk_pad_action_held) && allRestored;
    allRestored = RemoveHook(g_hk_save_serialize_slot) && allRestored;
    allRestored = RemoveHook(g_hk_smhpad_move) && allRestored;
    allRestored = RemoveHook(g_hk_suserdata_pack_slots) && allRestored;
    allRestored = RemoveHook(g_hk_smhpad_rumble_b) && allRestored;
    allRestored = RemoveHook(g_hk_splayer_end_stick_shell) && allRestored;
    allRestored = RemoveHook(g_hk_plmaster_send_packet) && allRestored;
    allRestored = RemoveHook(g_hk_plmaster_send_item_present_request) && allRestored;
    allRestored = RemoveHook(g_hk_smhnetwork_dispatch_packet) && allRestored;
    allRestored = RemoveHook(g_hk_ushell_setbomb_detonate) && allRestored;
    allRestored = RemoveHook(g_hk_save_set_tutorial_bit) && allRestored;
    allRestored = RemoveHook(g_hk_splayer_reg_stick_shell) && allRestored;
    allRestored = RemoveHook(g_hk_sotomo_actbtn_popup) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_actbtn_cycle_icon) && allRestored;
    allRestored = RemoveHook(g_hk_sactbtn_hud_set_vis) && allRestored;
    allRestored = RemoveHook(g_hk_sactbtn_hud_reset) && allRestored;
    allRestored = RemoveHook(g_hk_sactbtn_push_candidate) && allRestored;
    allRestored = RemoveHook(g_hk_life_ride_claim_packet) && allRestored;
    allRestored = RemoveHook(g_hk_life_ride_notify_packet) && allRestored;
    allRestored = RemoveHook(g_hk_farcaster_complete_actor) && allRestored;
    allRestored = RemoveHook(g_hk_shuffle_bag_controller) && allRestored;
    allRestored = RemoveHook(g_hk_actbtn_prompt_controller) && allRestored;
    allRestored = RemoveHook(g_hk_gm005_overlap_actor) && allRestored;
    allRestored = RemoveHook(g_hk_gm005_overlap_hint) && allRestored;
    allRestored = RemoveHook(g_hk_ugm005_on_message) && allRestored;
    allRestored = RemoveHook(g_hk_passive_check) && allRestored;
    allRestored = RemoveHook(g_hk_actbtn_reset_registry) && allRestored;
    allRestored = RemoveHook(g_hk_actbtn_register) && allRestored;
    allRestored = RemoveHook(g_hk_actbtn_update_prompt) && allRestored;
    allRestored = RemoveHook(g_hk_passive_registration_actor) && allRestored;
    allRestored = RemoveHook(g_hk_gm063_intro_read) && allRestored;
    allRestored = RemoveHook(g_hk_gm063_intro_commit) && allRestored;
    allRestored = RemoveHook(g_hk_gm063_intro_reset) && allRestored;
    allRestored = RemoveHook(g_hk_wedge_score) && allRestored;
    allRestored = RemoveHook(g_hk_gimmick_broadcast_request) && allRestored;
    allRestored = RemoveHook(g_hk_gimmick_broadcast) && allRestored;
    allRestored = RemoveHook(g_hk_camp_food_sit) && allRestored;
    allRestored = RemoveHook(g_hk_camp_food_eat) && allRestored;
    allRestored = RemoveHook(g_hk_house_bed_begin) && allRestored;
    allRestored = RemoveHook(g_hk_house_bed_end) && allRestored;
    allRestored = RemoveHook(g_hk_camp_food_sit_actor) && allRestored;
    allRestored = RemoveHook(g_hk_camp_food_eat_actor) && allRestored;
    allRestored = RemoveHook(g_hk_camp_food_controller_actor) && allRestored;
    allRestored = RemoveHook(g_hk_camp_food_hint) && allRestored;
    allRestored = RemoveHook(g_hk_house_bed_begin_actor) && allRestored;
    allRestored = RemoveHook(g_hk_house_bed_end_actor) && allRestored;
    allRestored = RemoveHook(g_hk_change_weapon) && allRestored;
    allRestored = RemoveHook(g_hk_weapon_listener_actor) && allRestored;
    allRestored = RemoveHook(g_hk_player_sound_equip) && allRestored;
    allRestored = RemoveHook(g_hk_sound_equip_actor) && allRestored;
    allRestored = RemoveHook(g_hk_actor_sound_publish) && allRestored;
    allRestored = RemoveHook(g_hk_quest_sound_override) && allRestored;
    allRestored = RemoveHook(g_hk_instancing_action_actor) && allRestored;
    allRestored = RemoveHook(g_hk_act_instancing_publish) && allRestored;
    allRestored = RemoveHook(g_hk_quest_time_action) && allRestored;
    allRestored = RemoveHook(g_hk_quest_time_authority) && allRestored;
    allRestored = RemoveHook(g_hk_quest_time_led) && allRestored;
    allRestored = RemoveHook(g_hk_fishing_cast) && allRestored;
    allRestored = RemoveHook(g_hk_fishing_release) && allRestored;
    allRestored = RemoveHook(g_hk_fishing_prepare) && allRestored;
    allRestored = RemoveHook(g_hk_fishing_hooked) && allRestored;
    allRestored = RemoveHook(g_hk_fishing_bite) && allRestored;
    allRestored = RemoveHook(g_hk_fishing_reel) && allRestored;
    allRestored = RemoveHook(g_hk_fishing_pulse) && allRestored;
    allRestored = RemoveHook(g_hk_fishing_profile) && allRestored;
    allRestored = RemoveHook(g_hk_fishing_action_controller) && allRestored;
    allRestored = RemoveHook(g_hk_fishing_timing_player) && allRestored;
    allRestored = RemoveHook(g_hk_fishing_timing_ctrl) && allRestored;
    allRestored = RemoveHook(g_hk_fishing_pose_player) && allRestored;
    allRestored = RemoveHook(g_hk_fishing_pose_ctrl) && allRestored;
    allRestored = RemoveHook(g_hk_fishing_recovery_player) && allRestored;
    allRestored = RemoveHook(g_hk_fishing_recovery_ctrl) && allRestored;
    allRestored = RemoveHook(g_hk_fishing_rod_player) && allRestored;
    allRestored = RemoveHook(g_hk_fishing_rod_ctrl) && allRestored;
    allRestored = RemoveHook(g_hk_fishing_range_player) && allRestored;
    allRestored = RemoveHook(g_hk_fishing_range_ctrl) && allRestored;
    allRestored = RemoveHook(g_hk_fishing_reset_player) && allRestored;
    allRestored = RemoveHook(g_hk_fishing_reset_ctrl) && allRestored;
    allRestored = RemoveHook(g_hk_fishing_rumble_player) && allRestored;
    allRestored = RemoveHook(g_hk_fishing_rumble_ctrl) && allRestored;
    allRestored = RemoveHook(g_hk_fishing_profile_player) && allRestored;
    allRestored = RemoveHook(g_hk_fishing_profile_ctrl) && allRestored;
    allRestored = RemoveHook(g_hk_pop_pick_construct) && allRestored;
    allRestored = RemoveHook(g_hk_pop_pick_populate) && allRestored;
    allRestored = RemoveHook(g_hk_pop_pick_random_call) && allRestored;
    allRestored = RemoveHook(g_hk_pop_pick_quest_credit) && allRestored;
    allRestored = RemoveHook(g_hk_pop_pick_pouch_full_swap) && allRestored;
    allRestored = RemoveHook(g_hk_bounty_advance) && allRestored;
    allRestored = RemoveHook(g_hk_carve_guiding_lands_lure) && allRestored;
    allRestored = RemoveHook(g_hk_gather_peek) && allRestored;
    allRestored = RemoveHook(g_hk_gather_dequeue) && allRestored;
    allRestored = RemoveHook(g_hk_pop_pick_grant) && allRestored;
    allRestored = RemoveHook(g_hk_carve_dequeue) && allRestored;
    allRestored = RemoveHook(g_hk_enemy_carve_commit) && allRestored;
    allRestored = RemoveHook(g_hk_detach_carve_commit) && allRestored;
    allRestored = RemoveHook(g_hk_gather_consume_resource) && allRestored;
    allRestored = RemoveHook(g_hk_gather_deactivate_resource) && allRestored;
    allRestored = RemoveHook(g_hk_gather_cancel_request) && allRestored;
    allRestored = RemoveHook(g_hk_gather_commit_request) && allRestored;
    allRestored = RemoveHook(g_hk_gather_set_request) && allRestored;
    allRestored = RemoveHook(g_hk_gather_start_cache) && allRestored;
    allRestored = RemoveHook(g_hk_gather_commit_cache) && allRestored;
    allRestored = RemoveHook(g_hk_gather_commit_item) && allRestored;
    allRestored = RemoveHook(g_hk_gather_commit_flags_read) && allRestored;
    allRestored = RemoveHook(g_hk_gather_commit_flags_read_result) && allRestored;
    allRestored = RemoveHook(g_hk_gather_commit_flags_early) && allRestored;
    allRestored = RemoveHook(g_hk_gather_commit_flags_active) && allRestored;
    allRestored = RemoveHook(g_hk_gather_commit_flags_result) && allRestored;
    allRestored = RemoveHook(g_hk_gather_commit_flags_end) && allRestored;
    allRestored = RemoveHook(g_hk_passive_registration) && allRestored;
    allRestored = RemoveHook(g_hk_battery_occupant) && allRestored;
    allRestored = RemoveHook(g_hk_ballista_action_actor) && allRestored;
    allRestored = RemoveHook(g_hk_capture_display) && allRestored;
    allRestored = RemoveHook(g_hk_capture_clear_display) && allRestored;
    allRestored = RemoveHook(g_hk_capture_net_clear_display) && allRestored;
    allRestored = RemoveHook(g_hk_player_setup_visual_call) && allRestored;
    allRestored = RemoveHook(g_hk_capture_first_controller) && allRestored;
    allRestored = RemoveHook(g_hk_capture_second_controller) && allRestored;
    allRestored = RemoveHook(g_hk_radial_item_controller) && allRestored;
    allRestored = RemoveHook(g_hk_enemy_scalar_controller) && allRestored;
    allRestored = RemoveHook(g_hk_enemy_distance_controller) && allRestored;
    allRestored = RemoveHook(g_hk_item_hud_controller) && allRestored;
    allRestored = RemoveHook(g_hk_player_setup_controller) && allRestored;
    allRestored = RemoveHook(g_hk_npc_mode_controller) && allRestored;
    allRestored = RemoveHook(g_hk_npc_service_unlock_save) && allRestored;
    allRestored = RemoveHook(g_hk_pop_icon_controller) && allRestored;
    allRestored = RemoveHook(g_hk_area_hint_controller) && allRestored;
    allRestored = RemoveHook(g_hk_companion_view_controller) && allRestored;
    allRestored = RemoveHook(g_hk_enemy_scalar_view) && allRestored;
    allRestored = RemoveHook(g_hk_enemy_distance_view) && allRestored;
    allRestored = RemoveHook(g_hk_companion_view) && allRestored;
    allRestored = RemoveHook(g_hk_pop_icon_view) && allRestored;
    allRestored = RemoveHook(g_hk_area_hint_view) && allRestored;
    allRestored = RemoveHook(g_hk_item_hud_view) && allRestored;
    allRestored = RemoveHook(g_hk_action_start_listener) && allRestored;
    allRestored = RemoveHook(g_hk_action_end_listener) && allRestored;
    allRestored = RemoveHook(g_hk_area_begin_listener) && allRestored;
    allRestored = RemoveHook(g_hk_area_end_listener) && allRestored;
    allRestored = RemoveHook(g_hk_action_reset_listener) && allRestored;
    allRestored = RemoveHook(g_hk_weapon_status_listener) && allRestored;
    allRestored = RemoveHook(g_hk_ballista_action_ammo) && allRestored;
    allRestored = RemoveHook(g_hk_ballista_ready_ammo) && allRestored;
    allRestored = RemoveHook(g_hk_ballista_shot_ammo) && allRestored;
    allRestored = RemoveHook(g_hk_life_ride_assign) && allRestored;
    allRestored = RemoveHook(g_hk_life_ride_update) && allRestored;
    allRestored = RemoveHook(g_hk_timeline_time_end) && allRestored;
    allRestored = RemoveHook(g_hk_timeline_time_start) && allRestored;
    allRestored = RemoveHook(g_hk_timeline_event) && allRestored;
    allRestored = RemoveHook(g_hk_timeline_camp_select_actor) && allRestored;
    allRestored = RemoveHook(g_hk_camp_selection_operand) && allRestored;
    allRestored = RemoveHook(g_hk_timeline_time_actor) && allRestored;
    allRestored = RemoveHook(g_hk_pop_icon_update) && allRestored;
    allRestored = RemoveHook(g_hk_capture_first_actor) && allRestored;
    allRestored = RemoveHook(g_hk_capture_second_actor) && allRestored;
    allRestored = RemoveHook(g_hk_ballista_action) && allRestored;
    allRestored = RemoveHook(g_hk_viewed_ballista_ammo_first) && allRestored;
    allRestored = RemoveHook(g_hk_viewed_ballista_ammo_second) && allRestored;
    allRestored = RemoveHook(g_hk_battery_yaw) && allRestored;
    allRestored = RemoveHook(g_hk_battery_pitch) && allRestored;
    allRestored = RemoveHook(g_hk_sound_writer) && allRestored;
    allRestored = RemoveHook(g_hk_can_carve) && allRestored;
    allRestored = RemoveHook(g_hk_retire_carve_resource) && allRestored;
    allRestored = RemoveHook(g_hk_world_camp_operation) && allRestored;
    allRestored = RemoveHook(g_hk_viewed_assist_chat) && allRestored;
    allRestored = RemoveHook(g_hk_viewed_weapon_status) && allRestored;
    allRestored = RemoveHook(g_hk_sactbtn_move) && allRestored;
    allRestored = RemoveHook(g_hk_sactbtn_unregister) && allRestored;
    allRestored = RemoveHook(g_hk_cbtnmsg_cancel_slot1) && allRestored;
    allRestored = RemoveHook(g_hk_uenemy_life_ride_request) && allRestored;
    allRestored = RemoveHook(g_hk_send_shell_breakable_dmg) && allRestored;
    allRestored = RemoveHook(g_hk_splayer_set_area_slot) && allRestored;
    allRestored = RemoveHook(g_hk_uem_detach_parts_on_message) && allRestored;
    allRestored = RemoveHook(g_hk_uenemy_on_message) && allRestored;
    allRestored = RemoveHook(g_hk_ugm000_on_message) && allRestored;
    allRestored = RemoveHook(g_hk_uanimal036_on_message) && allRestored;
    allRestored = RemoveHook(g_hk_uanimal036_update_aim_col) && allRestored;
    allRestored = RemoveHook(g_hk_ugimmick_on_message) && allRestored;
    allRestored = RemoveHook(g_hk_uwp_bowgun_move) && allRestored;
    allRestored = RemoveHook(g_hk_uwp12_update_scope_zoom) && allRestored;
    allRestored = RemoveHook(g_hk_uwp11_late_move) && allRestored;
    allRestored = RemoveHook(g_hk_uwp11_move) && allRestored;
    allRestored = RemoveHook(g_hk_uwp10_insect_move) && allRestored;
    allRestored = RemoveHook(g_hk_uwp10_insect_outer_move) && allRestored;
    allRestored = RemoveHook(g_hk_uwp10_move) && allRestored;
    allRestored = RemoveHook(g_hk_uwp09b_move) && allRestored;
    allRestored = RemoveHook(g_hk_uwp09a_move) && allRestored;
    allRestored = RemoveHook(g_hk_uwp07_move) && allRestored;
    allRestored = RemoveHook(g_hk_uwp06_move) && allRestored;
    allRestored = RemoveHook(g_hk_uwp05_move) && allRestored;
    allRestored = RemoveHook(g_hk_uwp04_move) && allRestored;
    allRestored = RemoveHook(g_hk_uwp08_move) && allRestored;
    allRestored = RemoveHook(g_hk_uwp02_03_move) && allRestored;
    allRestored = RemoveHook(g_hk_uwp02_move) && allRestored;
    allRestored = RemoveHook(g_hk_uhuman_claw_move) && allRestored;
    allRestored = RemoveHook(g_hk_uhuman_claw_init) && allRestored;
    allRestored = RemoveHook(g_hk_uwp00_01_move) && allRestored;
    allRestored = RemoveHook(g_hk_modify_item_pouch) && allRestored;
    allRestored = RemoveHook(g_hk_pouch_camp_hud_refresh) && allRestored;
    allRestored = RemoveHook(g_hk_uplayer_consume_item) && allRestored;
    allRestored = RemoveHook(g_hk_wide_range_params) && allRestored;
    allRestored = RemoveHook(g_hk_cat_entrust) && allRestored;
    allRestored = RemoveHook(g_hk_uaiem_consume) && allRestored;
    allRestored = RemoveHook(g_hk_uaiem_detach) && allRestored;
    allRestored = RemoveHook(g_hk_uaiem_destructor) && allRestored;
    allRestored = RemoveHook(g_hk_combat_state_packet) && allRestored;
    allRestored = RemoveHook(g_hk_monster_notice) && allRestored;
    allRestored = RemoveHook(g_hk_quest_exit_immediate_return) && allRestored;
    allRestored = RemoveHook(g_hk_quest_exit_return) && allRestored;
    allRestored = RemoveHook(g_hk_quest_exit_fail) && allRestored;
    allRestored = RemoveHook(g_hk_quest_exit_abandon) && allRestored;
    allRestored = RemoveHook(g_hk_quest_exit_update) && allRestored;
    allRestored = RemoveHook(g_hk_ugui_craft_execute) && allRestored;
    allRestored = RemoveHook(g_hk_hud_item_win_paint_ammo) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_select_ammo) && allRestored;
    allRestored = RemoveHook(g_hk_uplayer_reset_state) && allRestored;
    allRestored = RemoveHook(g_hk_stime_kill) && allRestored;
    allRestored = RemoveHook(g_hk_get_pl_slave2) && allRestored;
    allRestored = RemoveHook(g_hk_get_pl_slave) && allRestored;
    allRestored = RemoveHook(g_hk_request_item) && allRestored;
    allRestored = RemoveHook(g_hk_request_gesture) && allRestored;
    allRestored = RemoveHook(g_hk_lobby_finalize) && allRestored;
    allRestored = RemoveHook(g_hk_stage_finalize) && allRestored;
    allRestored = RemoveHook(g_hk_can_eval_trans) && allRestored;
    allRestored = RemoveHook(g_hk_is_main_player) && allRestored;
    allRestored = RemoveHook(g_hk_get_hm_ctrl) && allRestored;
    allRestored = RemoveHook(g_hk_plmaster_aim_is_view_call) && allRestored;
    allRestored = RemoveHook(g_hk_camera_event_end_monster_call) && allRestored;
    allRestored = RemoveHook(g_hk_plmaster_aim_fade_call) && allRestored;
    allRestored = RemoveHook(g_hk_em_dmg_auth) && allRestored;
    allRestored = RemoveHook(g_hk_hitstop) && allRestored;
    allRestored = RemoveHook(g_hk_show_damage_number_router) && allRestored;
    allRestored = RemoveHook(g_hk_ushell_base_on_message) && allRestored;
    allRestored = RemoveHook(g_hk_ushell_dodge_on_message) && allRestored;
    allRestored = RemoveHook(g_hk_cunit_exec_move_phase2) && allRestored;
    allRestored = RemoveHook(g_hk_uplayer_on_message) && allRestored;
    allRestored = RemoveHook(g_hk_uplayer_late_move) && allRestored;
    allRestored = RemoveHook(g_hk_uplayer_move) && allRestored;
    allRestored = RemoveHook(g_hk_uplayer_init) && allRestored;
    allRestored = RemoveHook(g_hk_splayer_tick) && allRestored;
    allRestored = RemoveHook(g_hk_splayer_get_main_player) && allRestored;
    return allRestored;
}

} // namespace

extern "C" void __fastcall DrawPlayerFilterUnit(void* unit, void* drawCtx, FnUnitDraw_t draw) {
    DetourActiveGuard guard;
    const auto target = reinterpret_cast<std::uintptr_t>(draw) - g_base;
    switch (target) {
    case kRvaHookUNewDofFilterDraw:
    case kRvaHookURadialBlurFilterDraw:
    case kRvaHookUDepthColorFilterDraw:
        if (ShouldSkipLocalPlayerFilterDraw(unit)) return;
        break;
    case kRvaHookUImagePlaneFilterDraw:
        if (!ShouldDrawPlayerFade(unit, ShouldForceHostFocus() ? &g_players.Host() : &PresentationView())) return;
        break;
    default:
        break;
    }
    draw(unit, drawCtx);
}

void WaitForGameCodeReady() {
    for (int i = 0; i < 120 && !g_shutting_down.load(std::memory_order_acquire) &&
                    !g_retiring_for_unload.load(std::memory_order_acquire); ++i) {
        if (std::memcmp(reinterpret_cast<const void*>(g_base + kRvaHookSPlayerTick),
                        kPrologueSPlayerTick, sizeof(kPrologueSPlayerTick)) == 0 ||
            std::memcmp(reinterpret_cast<const void*>(g_base + kRvaHookSPlayerIsMainPlayer),
                        kPrologueSPlayerIsMainPlayer, sizeof(kPrologueSPlayerIsMainPlayer)) == 0) {
            break;
        }
        Sleep(100);
    }
}

bool InstallAllHooks() {
    if (!g_arena.Init(g_base)) {
        Logf("[INIT] HookArena::Init failed.");
        return false;
    }
    if (!g_players.AllocateAllyWorkingSaves()) {
        g_arena.Shutdown();
        return false;
    }

    bool ok = true;
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_splayer_get_main_player, "sPlayer::getMainPlayer", g_base + kRvaHookSPlayerGetMainPlayer,
        kPrologueSPlayerGetMainPlayer, sizeof(kPrologueSPlayerGetMainPlayer),
        reinterpret_cast<void*>(&Detour_SPlayerGetMainPlayer),
        reinterpret_cast<void**>(&g_orig_splayer_get_main_player));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_splayer_tick, "sPlayer::tick", g_base + kRvaHookSPlayerTick,
        kPrologueSPlayerTick, sizeof(kPrologueSPlayerTick),
        reinterpret_cast<void*>(&Detour_SPlayerTick),
        reinterpret_cast<void**>(&g_orig_splayer_tick));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uplayer_init, "uPlayer::init", g_base + kRvaHookUPlayerInit,
        kPrologueUPlayerInit, sizeof(kPrologueUPlayerInit),
        reinterpret_cast<void*>(&Detour_UPlayerInit),
        reinterpret_cast<void**>(&g_orig_uplayer_init));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uplayer_move, "uPlayer::move", g_base + kRvaHookUPlayerMove,
        kPrologueUPlayerMove, sizeof(kPrologueUPlayerMove),
        reinterpret_cast<void*>(&Detour_UPlayerMove),
        reinterpret_cast<void**>(&g_orig_uplayer_move));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uplayer_late_move, "uPlayer::lateMove", g_base + kRvaHookUPlayerLateMove,
        kPrologueUPlayerLateMove, sizeof(kPrologueUPlayerLateMove),
        reinterpret_cast<void*>(&Detour_UPlayerLateMove),
        reinterpret_cast<void**>(&g_orig_uplayer_late_move));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uplayer_on_message, "uPlayer::onMessage", g_base + kRvaHookUPlayerOnMessage,
        kPrologueUPlayerOnMessage, sizeof(kPrologueUPlayerOnMessage),
        reinterpret_cast<void*>(&Detour_UPlayerOnMessage),
        reinterpret_cast<void**>(&g_orig_uplayer_on_message));

    ok = ok && InstallDirectReplaceHook(
        g_hk_cunit_exec_move_phase2, "cUnit::execMovePhase2", g_base + kRvaHookCUnitExecMovePhase2,
        kPrologueCUnitExecMovePhase2, sizeof(kPrologueCUnitExecMovePhase2),
        reinterpret_cast<void*>(&Detour_CUnitExecMovePhase2));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_ushell_base_on_message, "uShellBase::onMessage", g_base + kRvaHookUShellBaseOnMessage,
        kPrologueUShellBaseOnMessage, sizeof(kPrologueUShellBaseOnMessage),
        reinterpret_cast<void*>(&Detour_UShellBaseOnMessage),
        reinterpret_cast<void**>(&g_orig_ushell_base_on_message));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_show_damage_number_router, "ShowDamageNumberRouter", g_base + kRvaHookShowDamageNumberRouter,
        kPrologueShowDamageNumberRouter, sizeof(kPrologueShowDamageNumberRouter),
        reinterpret_cast<void*>(&Detour_ShowDamageNumberRouter),
        reinterpret_cast<void**>(&g_orig_show_damage_number_router));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_ushell_dodge_on_message, "uShellAskill016Dodge::onMessage",
        g_base + kRvaHookUShellAskill016DodgeOnMessage,
        kPrologueUShellAskill016DodgeOnMessage, sizeof(kPrologueUShellAskill016DodgeOnMessage),
        reinterpret_cast<void*>(&Detour_UShellAskill016DodgeOnMessage),
        reinterpret_cast<void**>(&g_orig_ushell_dodge_on_message));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hitstop, "uPlayer::hitstopTrigger", g_base + kRvaHookHitstopTrigger,
        kPrologueHitstopTrigger, sizeof(kPrologueHitstopTrigger),
        reinterpret_cast<void*>(&Detour_HitstopTrigger),
        reinterpret_cast<void**>(&g_orig_hitstop));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_em_dmg_auth, "cEmDamageCheck::onlineAuth", g_base + kRvaHookEmDamageAuth,
        kPrologueEmDamageAuth, sizeof(kPrologueEmDamageAuth),
        reinterpret_cast<void*>(&Detour_EmDamageAuth),
        reinterpret_cast<void**>(&g_orig_em_dmg_auth));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_plmaster_aim_fade_call, "PlMaster::updateAimEffect camera fade", g_base + kRvaHookPlMasterAimFadeCall,
        kProloguePlMasterAimFadeCall, sizeof(kProloguePlMasterAimFadeCall),
        reinterpret_cast<void*>(&Detour_PlMasterAimFadeCall));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_plmaster_aim_is_view_call, "PlMaster::updateAimEffect cross-player fade", g_base + kRvaHookPlMasterAimIsViewCall,
        kProloguePlMasterAimIsViewCall, sizeof(kProloguePlMasterAimIsViewCall),
        reinterpret_cast<void*>(&Detour_PlMasterAimIsViewCall));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_camera_event_end_monster_call, "cPlCameraEvent::end monster camera flag",
        g_base + kRvaHookCameraEventEndMonsterCall,
        kPrologueCameraEventEndMonsterCall, sizeof(kPrologueCameraEventEndMonsterCall),
        reinterpret_cast<void*>(&Detour_CameraEventEndMonsterCall));

    ok = ok && InstallDirectReplaceHook(
        g_hk_get_hm_ctrl, "uPlayer::getHmControllerIfMainPlayer", g_base + kRvaHookGetHmCtrlIfMain,
        kPrologueGetHmCtrlIfMain, sizeof(kPrologueGetHmCtrlIfMain),
        reinterpret_cast<void*>(&Detour_GetHmControllerIfMainPlayer));

    ok = ok && InstallDirectReplaceHook(
        g_hk_is_main_player, "sPlayer::isMainPlayer", g_base + kRvaHookSPlayerIsMainPlayer,
        kPrologueSPlayerIsMainPlayer, sizeof(kPrologueSPlayerIsMainPlayer),
        reinterpret_cast<void*>(&Detour_SPlayerIsMainPlayer));

    ok = ok && InstallDirectReplaceHook(
        g_hk_can_eval_trans, "cHumanController::canEvalTransitions", g_base + kRvaHookCanEvalTransitions,
        kPrologueCanEvalTransitions, sizeof(kPrologueCanEvalTransitions),
        reinterpret_cast<void*>(&Detour_CanEvalTransitions));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_stage_finalize, "aStage::Finalize", g_base + kRvaHookAStageFinalize,
        kPrologueAStageFinalize, sizeof(kPrologueAStageFinalize),
        reinterpret_cast<void*>(&Detour_AStageFinalize),
        reinterpret_cast<void**>(&g_orig_stage_fin));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_lobby_finalize, "aLobby::Finalize", g_base + kRvaHookALobbyFinalize,
        kPrologueALobbyFinalize, sizeof(kPrologueALobbyFinalize),
        reinterpret_cast<void*>(&Detour_ALobbyFinalize),
        reinterpret_cast<void**>(&g_orig_lobby_fin));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_request_gesture, "uPlayer::requestGesture", g_base + kRvaHookRequestGesture,
        kPrologueRequestGesture, sizeof(kPrologueRequestGesture),
        reinterpret_cast<void*>(&Detour_RequestGesture),
        reinterpret_cast<void**>(&g_orig_request_gesture));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_request_item, "PlMaster::requestItem", g_base + kRvaHookRequestItem,
        kPrologueRequestItem, sizeof(kPrologueRequestItem),
        reinterpret_cast<void*>(&Detour_RequestItem),
        reinterpret_cast<void**>(&g_orig_request_item));

    ok = ok && InstallDirectReplaceHook(
        g_hk_get_pl_slave, "uPlayer::getPlSlave", g_base + kRvaHookGetPlSlave,
        kPrologueGetPlSlave, sizeof(kPrologueGetPlSlave),
        reinterpret_cast<void*>(&Detour_GetPlSlave));

    ok = ok && InstallDirectReplaceHook(
        g_hk_get_pl_slave2, "uPlayer::getPlSlave2", g_base + kRvaHookGetPlSlave2,
        kPrologueGetPlSlave2, sizeof(kPrologueGetPlSlave2),
        reinterpret_cast<void*>(&Detour_GetPlSlave2));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_stime_kill, "sTime::killEffects", g_base + kRvaHookSTimeKillEffects,
        kPrologueSTimeKillEffects, sizeof(kPrologueSTimeKillEffects),
        reinterpret_cast<void*>(&Detour_STimeKillEffects),
        reinterpret_cast<void**>(&g_orig_stime_kill_effects));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uplayer_reset_state, "uPlayer::resetState", g_base + kRvaHookUPlayerResetState,
        kPrologueUPlayerResetState, sizeof(kPrologueUPlayerResetState),
        reinterpret_cast<void*>(&Detour_UPlayerResetState),
        reinterpret_cast<void**>(&g_orig_uplayer_reset_state));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_smhgui_select_ammo, "sMhGUI::selectAmmoItem", g_base + kRvaHookSMhGuiSelectAmmoItem,
        kPrologueSMhGuiSelectAmmo, sizeof(kPrologueSMhGuiSelectAmmo),
        reinterpret_cast<void*>(&Detour_SMhGuiSelectAmmoItem),
        reinterpret_cast<void**>(&g_orig_smhgui_select_ammo));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hud_item_win_paint_ammo, "uGUIHudItemWindow::paintAmmo", g_base + kRvaHookHudItemWinPaintAmmo,
        kPrologueHudItemWinPaintAmmo, sizeof(kPrologueHudItemWinPaintAmmo),
        reinterpret_cast<void*>(&Detour_HudItemWinPaintAmmo),
        reinterpret_cast<void**>(&g_orig_hud_item_win_paint_ammo));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_ugui_craft_execute, "uGUICraft::executeCraft", g_base + kRvaHookUGuiCraftExecute,
        kPrologueUGuiCraftExecute, sizeof(kPrologueUGuiCraftExecute),
        reinterpret_cast<void*>(&Detour_UGuiCraftExecute),
        reinterpret_cast<void**>(&g_orig_ugui_craft_execute));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uplayer_consume_item, "uPlayer::consumeItem", g_base + kRvaHookUPlayerConsumeItem,
        kPrologueUPlayerConsumeItem, sizeof(kPrologueUPlayerConsumeItem),
        reinterpret_cast<void*>(&Detour_UPlayerConsumeItem),
        reinterpret_cast<void**>(&g_orig_uplayer_consume_item));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_modify_item_pouch, "sItem::modifyItemPouch", g_base + kRvaHookModifyItemPouch,
        kPrologueModifyItemPouch, sizeof(kPrologueModifyItemPouch),
        reinterpret_cast<void*>(&Detour_ModifyItemPouch),
        reinterpret_cast<void**>(&g_orig_modify_item_pouch));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_pouch_camp_hud_refresh, "Pouch camp HUD refresh", g_base + kRvaHookPouchCampHudRefresh,
        kProloguePouchCampHudRefresh, sizeof(kProloguePouchCampHudRefresh),
        reinterpret_cast<void*>(&Detour_PouchCampHudRefresh));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uwp00_01_move, "uWp00_01::move", g_base + kRvaHookUWp00_01Move,
        kPrologueUWp00_01Move, sizeof(kPrologueUWp00_01Move),
        reinterpret_cast<void*>(&Detour_UWp00_01Move),
        reinterpret_cast<void**>(&g_orig_uwp00_01_move));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uwp02_03_move, "uWp01::move", g_base + kRvaHookUWp02_03Move,
        kPrologueUWp02_03Move, sizeof(kPrologueUWp02_03Move),
        reinterpret_cast<void*>(&Detour_UWp02_03Move),
        reinterpret_cast<void**>(&g_orig_uwp02_03_move));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uwp02_move, "uWp02::move", g_base + kRvaHookUWp02Move,
        kPrologueUWp02Move, sizeof(kPrologueUWp02Move),
        reinterpret_cast<void*>(&Detour_UWp02Move),
        reinterpret_cast<void**>(&g_orig_uwp02_move));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uhuman_claw_init, "uHumanClaw::init", g_base + kRvaHookUHumanClawInit,
        kPrologueUHumanClawInit, sizeof(kPrologueUHumanClawInit),
        reinterpret_cast<void*>(&Detour_UHumanClawInit),
        reinterpret_cast<void**>(&g_orig_uhuman_claw_init));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uhuman_claw_move, "uHumanClaw::move", g_base + kRvaHookUHumanClawMove,
        kPrologueUHumanClawMove, sizeof(kPrologueUHumanClawMove),
        reinterpret_cast<void*>(&Detour_UHumanClawMove),
        reinterpret_cast<void**>(&g_orig_uhuman_claw_move));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uwp08_move, "uWp08::move", g_base + kRvaHookUWp08Move,
        kPrologueUWp08Move, sizeof(kPrologueUWp08Move),
        reinterpret_cast<void*>(&Detour_UWp08Move),
        reinterpret_cast<void**>(&g_orig_uwp08_move));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uwp04_move, "uWp04::move", g_base + kRvaHookUWp04Move,
        kPrologueUWp04Move, sizeof(kPrologueUWp04Move),
        reinterpret_cast<void*>(&Detour_UWp04Move),
        reinterpret_cast<void**>(&g_orig_uwp04_move));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uwp05_move, "uWp05::move", g_base + kRvaHookUWp05Move,
        kPrologueUWp05Move, sizeof(kPrologueUWp05Move),
        reinterpret_cast<void*>(&Detour_UWp05Move),
        reinterpret_cast<void**>(&g_orig_uwp05_move));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uwp06_move, "uWp06::move", g_base + kRvaHookUWp06Move,
        kPrologueUWp06Move, sizeof(kPrologueUWp06Move),
        reinterpret_cast<void*>(&Detour_UWp06Move),
        reinterpret_cast<void**>(&g_orig_uwp06_move));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uwp07_move, "uWp07::move", g_base + kRvaHookUWp07Move,
        kPrologueUWp07Move, sizeof(kPrologueUWp07Move),
        reinterpret_cast<void*>(&Detour_UWp07Move),
        reinterpret_cast<void**>(&g_orig_uwp07_move));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uwp09a_move, "uWp09A::move", g_base + kRvaHookUWp09AMove,
        kPrologueUWp09AMove, sizeof(kPrologueUWp09AMove),
        reinterpret_cast<void*>(&Detour_UWp09AMove),
        reinterpret_cast<void**>(&g_orig_uwp09a_move));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uwp09b_move, "uWp09B::move", g_base + kRvaHookUWp09BMove,
        kPrologueUWp09BMove, sizeof(kPrologueUWp09BMove),
        reinterpret_cast<void*>(&Detour_UWp09BMove),
        reinterpret_cast<void**>(&g_orig_uwp09b_move));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uwp10_move, "uWp10::move", g_base + kRvaHookUWp10Move,
        kPrologueUWp10Move, sizeof(kPrologueUWp10Move),
        reinterpret_cast<void*>(&Detour_UWp10Move),
        reinterpret_cast<void**>(&g_orig_uwp10_move));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uwp10_insect_move, "uWp10Insect::move", g_base + kRvaHookUWp10InsectMove,
        kPrologueUWp10InsectMove, sizeof(kPrologueUWp10InsectMove),
        reinterpret_cast<void*>(&Detour_UWp10InsectMove),
        reinterpret_cast<void**>(&g_orig_uwp10_insect_move));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uwp10_insect_outer_move, "uWp10Insect::move (outer)", g_base + kRvaHookUWp10InsectOuterMove,
        kPrologueUWp10InsectOuterMove, sizeof(kPrologueUWp10InsectOuterMove),
        reinterpret_cast<void*>(&Detour_UWp10InsectOuterMove),
        reinterpret_cast<void**>(&g_orig_uwp10_insect_outer_move));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uwp11_move, "uWp11::move", g_base + kRvaHookUWp11Move,
        kPrologueUWp11Move, sizeof(kPrologueUWp11Move),
        reinterpret_cast<void*>(&Detour_UWp11Move),
        reinterpret_cast<void**>(&g_orig_uwp11_move));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uwp11_late_move, "uWp11::lateMove", g_base + kRvaHookUWp11LateMove,
        kPrologueUWp11LateMove, sizeof(kPrologueUWp11LateMove),
        reinterpret_cast<void*>(&Detour_UWp11LateMove),
        reinterpret_cast<void**>(&g_orig_uwp11_late_move));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uwp12_update_scope_zoom, "uWp12::updateScopeZoom", g_base + kRvaHookUWp12UpdateScopeZoom,
        kPrologueUWp12UpdateScopeZoom, sizeof(kPrologueUWp12UpdateScopeZoom),
        reinterpret_cast<void*>(&Detour_UWp12UpdateScopeZoom),
        reinterpret_cast<void**>(&g_orig_uwp12_update_scope_zoom));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uwp_bowgun_move, "uWpBowgun::move", g_base + kRvaHookUWpBowgunMove,
        kPrologueUWpBowgunMove, sizeof(kPrologueUWpBowgunMove),
        reinterpret_cast<void*>(&Detour_UWpBowgunMove),
        reinterpret_cast<void**>(&g_orig_uwp_bowgun_move));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_ugimmick_on_message, "uGimmick::onMessage", g_base + kRvaHookUGimmickOnMessage,
        kPrologueUGimmickOnMessage, sizeof(kPrologueUGimmickOnMessage),
        reinterpret_cast<void*>(&Detour_UGimmickOnMessage),
        reinterpret_cast<void**>(&g_orig_ugimmick_on_message));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uanimal036_update_aim_col, "uAnimal036::updateAimCol", g_base + kRvaHookUAnimal036UpdateAimCol,
        kPrologueUAnimal036UpdateAimCol, sizeof(kPrologueUAnimal036UpdateAimCol),
        reinterpret_cast<void*>(&Detour_UAnimal036UpdateAimCol),
        reinterpret_cast<void**>(&g_orig_uanimal036_update_aim_col));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uanimal036_on_message, "uAnimal036::onMessage", g_base + kRvaHookUAnimal036OnMessage,
        kPrologueUAnimal036OnMessage, sizeof(kPrologueUAnimal036OnMessage),
        reinterpret_cast<void*>(&Detour_UAnimal036OnMessage),
        reinterpret_cast<void**>(&g_orig_uanimal036_on_message));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_ugm000_on_message, "uGm000::onMessage", g_base + kRvaHookUGm000OnMessage,
        kPrologueUGm000OnMessage, sizeof(kPrologueUGm000OnMessage),
        reinterpret_cast<void*>(&Detour_UGm000OnMessage),
        reinterpret_cast<void**>(&g_orig_ugm000_on_message));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uenemy_on_message, "uEnemy::onMessage", g_base + kRvaHookUEnemyOnMessage,
        kPrologueUEnemyOnMessage, sizeof(kPrologueUEnemyOnMessage),
        reinterpret_cast<void*>(&Detour_UEnemyOnMessage),
        reinterpret_cast<void**>(&g_orig_uenemy_on_message));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uem_detach_parts_on_message, "uEmDetachParts::onMessage", g_base + kRvaHookUEmDetachPartsOnMessage,
        kPrologueUEmDetachPartsOnMessage, sizeof(kPrologueUEmDetachPartsOnMessage),
        reinterpret_cast<void*>(&Detour_UEmDetachPartsOnMessage),
        reinterpret_cast<void**>(&g_orig_uem_detach_parts_on_message));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_splayer_set_area_slot, "sPlayer::setAreaSlot", g_base + kRvaHookSPlayerSetAreaSlot,
        kPrologueSPlayerSetAreaSlot, sizeof(kPrologueSPlayerSetAreaSlot),
        reinterpret_cast<void*>(&Detour_SPlayerSetAreaSlot),
        reinterpret_cast<void**>(&g_orig_splayer_set_area_slot));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_send_shell_breakable_dmg, "uEnemy::sendShellBreakableDmg", g_base + kRvaHookSendShellBreakableDmg,
        kPrologueSendShellBreakableDmg, sizeof(kPrologueSendShellBreakableDmg),
        reinterpret_cast<void*>(&Detour_SendShellBreakableDmg),
        reinterpret_cast<void**>(&g_orig_send_shell_breakable_dmg));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uenemy_life_ride_request, "uEnemy::lifeRideRequest", g_base + kRvaHookUEnemyLifeRideRequest,
        kPrologueUEnemyLifeRideRequest, sizeof(kPrologueUEnemyLifeRideRequest),
        reinterpret_cast<void*>(&Detour_UEnemyLifeRideRequest),
        reinterpret_cast<void**>(&g_orig_uenemy_life_ride_request));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_cbtnmsg_cancel_slot1, "cButtonMessage::cancelSlot1", g_base + kRvaHookCBtnMsgCancelSlot1,
        kPrologueCBtnMsgCancelSlot1, sizeof(kPrologueCBtnMsgCancelSlot1),
        reinterpret_cast<void*>(&Detour_CBtnMsgCancelSlot1),
        reinterpret_cast<void**>(&g_orig_cbtnmsg_cancel_slot1));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_sactbtn_unregister, "sActBtn::unregister", g_base + kRvaHookSActBtnUnregister,
        kPrologueSActBtnUnregister, sizeof(kPrologueSActBtnUnregister),
        reinterpret_cast<void*>(&Detour_SActBtnUnregister),
        reinterpret_cast<void**>(&g_orig_sactbtn_unregister));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_life_ride_claim_packet, "LifeRide claim packet", g_base + kRvaHookLifeRideClaimPacket,
        kPrologueLifeRideClaimPacket, sizeof(kPrologueLifeRideClaimPacket),
        reinterpret_cast<void*>(&Detour_LifeRidePacket));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_life_ride_notify_packet, "LifeRide notify packet", g_base + kRvaHookLifeRideNotifyPacket,
        kPrologueLifeRideNotifyPacket, sizeof(kPrologueLifeRideNotifyPacket),
        reinterpret_cast<void*>(&Detour_LifeRidePacket));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_farcaster_complete_actor, "Farcaster completion actor", g_base + kRvaHookFarcasterCompleteActor,
        kPrologueFarcasterCompleteActor, sizeof(kPrologueFarcasterCompleteActor),
        reinterpret_cast<void*>(&Detour_FarcasterComplete));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_shuffle_bag_controller, "Shuffle bag native controller", g_base + kRvaHookShuffleBagController,
        kPrologueShuffleBagController, sizeof(kPrologueShuffleBagController),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_actbtn_prompt_controller, "Action prompt actor controller", g_base + kRvaHookActBtnPromptController,
        kPrologueActBtnPromptController, sizeof(kPrologueActBtnPromptController),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_gm005_overlap_actor, "uGm005 overlap actor", g_base + kRvaHookGm005OverlapActor,
        kPrologueGm005OverlapActor, sizeof(kPrologueGm005OverlapActor),
        reinterpret_cast<void*>(&Detour_WorldServiceActor));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_gm005_overlap_hint, "uGm005 overlap hint", g_base + kRvaHookGm005OverlapHint,
        kPrologueGm005OverlapHint, sizeof(kPrologueGm005OverlapHint),
        reinterpret_cast<void*>(&Detour_InteractionHint));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_ugm005_on_message, "uGm005::onMessage", g_base + kRvaHookUGm005OnMessage,
        kPrologueUGm005OnMessage, sizeof(kPrologueUGm005OnMessage),
        reinterpret_cast<void*>(&Detour_UGm005OnMessage),
        reinterpret_cast<void**>(&g_orig_ugm005_on_message));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_passive_check, "PassiveObject::check", g_base + kRvaHookPassiveCheck,
        kProloguePassiveCheck, sizeof(kProloguePassiveCheck),
        reinterpret_cast<void*>(&Detour_PassiveCheck),
        reinterpret_cast<void**>(&g_orig_passive_check), 15U);

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_actbtn_reset_registry, "sActBtn registry reset", g_base + kRvaHookActBtnResetRegistry,
        kPrologueActBtnResetRegistry, sizeof(kPrologueActBtnResetRegistry),
        reinterpret_cast<void*>(&Detour_ActBtnResetRegistry),
        reinterpret_cast<void**>(&g_orig_actbtn_reset_registry));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_actbtn_register, "sActBtn::register", g_base + kRvaHookActBtnRegister,
        kPrologueActBtnRegister, sizeof(kPrologueActBtnRegister),
        reinterpret_cast<void*>(&Detour_ActBtnRegister),
        reinterpret_cast<void**>(&g_orig_actbtn_register));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_actbtn_update_prompt, "sActBtn viewed prompt", g_base + kRvaHookActBtnUpdatePrompt,
        kPrologueActBtnUpdatePrompt, sizeof(kPrologueActBtnUpdatePrompt),
        reinterpret_cast<void*>(&Detour_ActBtnUpdatePrompt));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_passive_registration_actor, "PassiveObject local owner", g_base + kRvaHookPassiveRegistrationActor,
        kProloguePassiveRegistrationActor, sizeof(kProloguePassiveRegistrationActor),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallInstructionCallHook(
        g_arena, g_hk_gm063_intro_read, "uGm063 actor intro test", g_base + kRvaHookGm063IntroRead,
        kPrologueGm063IntroRead, sizeof(kPrologueGm063IntroRead),
        reinterpret_cast<void*>(&CompareGm063Intro));

    ok = ok && InstallInstructionCallHook(
        g_arena, g_hk_gm063_intro_commit, "uGm063 actor intro commit", g_base + kRvaHookGm063IntroCommit,
        kPrologueGm063IntroCommit, sizeof(kPrologueGm063IntroCommit),
        reinterpret_cast<void*>(&WriteGm063Intro));

    ok = ok && InstallInstructionCallHook(
        g_arena, g_hk_gm063_intro_reset, "uGm063 intro reset", g_base + kRvaHookGm063IntroReset,
        kPrologueGm063IntroReset, sizeof(kPrologueGm063IntroReset),
        reinterpret_cast<void*>(&WriteGm063Intro));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_wedge_score, "uAnimal036 actor score", g_base + kRvaHookWedgeScore,
        kPrologueWedgeScore, sizeof(kPrologueWedgeScore),
        reinterpret_cast<void*>(&Detour_WedgeScore));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_gimmick_broadcast_request, "Stage broadcast request", g_base + kRvaHookGimmickBroadcastRequest,
        kPrologueGimmickBroadcastRequest, sizeof(kPrologueGimmickBroadcastRequest),
        reinterpret_cast<void*>(&Detour_GimmickBroadcastRequest));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_gimmick_broadcast, "sGimmick world broadcast", g_base + kRvaHookGimmickBroadcast,
        kPrologueGimmickBroadcast, sizeof(kPrologueGimmickBroadcast),
        reinterpret_cast<void*>(&Detour_GimmickBroadcast),
        reinterpret_cast<void**>(&g_orig_gimmick_broadcast));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_camp_food_sit, "Camp food sit action", g_base + kRvaHookCampFoodSit,
        kPrologueCampFoodSit, sizeof(kPrologueCampFoodSit),
        reinterpret_cast<void*>(&Detour_ActorInteraction<g_orig_camp_food_sit>),
        reinterpret_cast<void**>(&g_orig_camp_food_sit));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_camp_food_eat, "Camp food eat action", g_base + kRvaHookCampFoodEat,
        kPrologueCampFoodEat, sizeof(kPrologueCampFoodEat),
        reinterpret_cast<void*>(&Detour_ActorInteraction<g_orig_camp_food_eat>),
        reinterpret_cast<void**>(&g_orig_camp_food_eat), 14U);

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_house_bed_begin, "House bed begin action", g_base + kRvaHookHouseBedBegin,
        kPrologueHouseBedBegin, sizeof(kPrologueHouseBedBegin),
        reinterpret_cast<void*>(&Detour_ActorInteraction<g_orig_house_bed_begin>),
        reinterpret_cast<void**>(&g_orig_house_bed_begin));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_house_bed_end, "House bed end action", g_base + kRvaHookHouseBedEnd,
        kPrologueHouseBedEnd, sizeof(kPrologueHouseBedEnd),
        reinterpret_cast<void*>(&Detour_ActorInteraction<g_orig_house_bed_end>),
        reinterpret_cast<void**>(&g_orig_house_bed_end));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_camp_food_sit_actor, "Camp food sit actor", g_base + kRvaHookCampFoodSitActor,
        kPrologueCampFoodSitActor, sizeof(kPrologueCampFoodSitActor),
        reinterpret_cast<void*>(&Detour_WorldServiceActor));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_camp_food_eat_actor, "Camp food eat actor", g_base + kRvaHookCampFoodEatActor,
        kPrologueCampFoodEatActor, sizeof(kPrologueCampFoodEatActor),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_camp_food_controller_actor, "Camp food controller actor", g_base + kRvaHookCampFoodControllerActor,
        kPrologueCampFoodControllerActor, sizeof(kPrologueCampFoodControllerActor),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_camp_food_hint, "Camp food viewed hint", g_base + kRvaHookCampFoodHint,
        kPrologueCampFoodHint, sizeof(kPrologueCampFoodHint),
        reinterpret_cast<void*>(&Detour_InteractionHint));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_house_bed_begin_actor, "House bed begin actor", g_base + kRvaHookHouseBedBeginActor,
        kPrologueHouseBedBeginActor, sizeof(kPrologueHouseBedBeginActor),
        reinterpret_cast<void*>(&Detour_HouseBedOwner));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_house_bed_end_actor, "House bed end actor", g_base + kRvaHookHouseBedEndActor,
        kPrologueHouseBedEndActor, sizeof(kPrologueHouseBedEndActor),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_change_weapon, "uPlayer::changeWeapon", g_base + kRvaHookPlayerChangeWeapon,
        kProloguePlayerChangeWeapon, sizeof(kProloguePlayerChangeWeapon),
        reinterpret_cast<void*>(&Detour_PlayerChangeWeapon),
        reinterpret_cast<void**>(&g_orig_change_weapon));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_weapon_listener_actor, "Weapon change listener actor", g_base + kRvaHookWeaponListenerActor,
        kPrologueWeaponListenerActor, sizeof(kPrologueWeaponListenerActor),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_player_sound_equip, "uPlayer sound equip", g_base + kRvaHookPlayerSoundEquip,
        kProloguePlayerSoundEquip, sizeof(kProloguePlayerSoundEquip),
        reinterpret_cast<void*>(&Detour_PlayerSoundEquip),
        reinterpret_cast<void**>(&g_orig_player_sound_equip));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_sound_equip_actor, "Sound equip actor", g_base + kRvaHookSoundEquipActor,
        kPrologueSoundEquipActor, sizeof(kPrologueSoundEquipActor),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_actor_sound_publish, "Actor sound output", g_base + kRvaHookActorSoundPublish,
        kPrologueActorSoundPublish, sizeof(kPrologueActorSoundPublish),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_quest_sound_override, "Quest sound override", g_base + kRvaHookQuestSoundOverride,
        kPrologueQuestSoundOverride, sizeof(kPrologueQuestSoundOverride),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_instancing_action_actor, "Instancing action actor", g_base + kRvaHookInstancingActionActor,
        kPrologueInstancingActionActor, sizeof(kPrologueInstancingActionActor),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_act_instancing_publish, "Act instancing view output", g_base + kRvaHookActInstancingPublish,
        kPrologueActInstancingPublish, sizeof(kPrologueActInstancingPublish),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_quest_time_action, "Quest-time item action", g_base + kRvaHookQuestTimeAction,
        kPrologueQuestTimeAction, sizeof(kPrologueQuestTimeAction),
        reinterpret_cast<void*>(&Detour_QuestTimeAction),
        reinterpret_cast<void**>(&g_orig_quest_time_action), 14U);

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_quest_time_authority, "Quest-time record authority", g_base + kRvaHookQuestTimeAuthority,
        kPrologueQuestTimeAuthority, sizeof(kPrologueQuestTimeAuthority),
        reinterpret_cast<void*>(&Detour_QuestTimeAuthority));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_quest_time_led, "Quest-time view LED", g_base + kRvaHookQuestTimeLed,
        kPrologueQuestTimeLed, sizeof(kPrologueQuestTimeLed),
        reinterpret_cast<void*>(&Detour_QuestTimeLed));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_fishing_cast, "PlMaster fishing cast", g_base + kRvaHookFishingCast,
        kPrologueFishingCast, sizeof(kPrologueFishingCast),
        reinterpret_cast<void*>(&Detour_FishingCast),
        reinterpret_cast<void**>(&g_orig_fishing_cast));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_fishing_release, "PlMaster fishing release", g_base + kRvaHookFishingRelease,
        kPrologueFishingRelease, sizeof(kPrologueFishingRelease),
        reinterpret_cast<void*>(&Detour_FishingRelease),
        reinterpret_cast<void**>(&g_orig_fishing_release));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_fishing_prepare, "Fishing actor cast control", g_base + kRvaHookFishingPrepare,
        kPrologueFishingPrepare, sizeof(kPrologueFishingPrepare),
        reinterpret_cast<void*>(&Detour_FishingPrepare));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_fishing_hooked, "Fishing actor hook notification", g_base + kRvaHookFishingHooked,
        kPrologueFishingHooked, sizeof(kPrologueFishingHooked),
        reinterpret_cast<void*>(&Detour_FishingHooked));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_fishing_bite, "Fishing bite update", g_base + kRvaHookFishingBite,
        kPrologueFishingBite, sizeof(kPrologueFishingBite),
        reinterpret_cast<void*>(&Detour_FishingFish<g_orig_fishing_bite>),
        reinterpret_cast<void**>(&g_orig_fishing_bite), 12U);

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_fishing_reel, "Fishing reel update", g_base + kRvaHookFishingReel,
        kPrologueFishingReel, sizeof(kPrologueFishingReel),
        reinterpret_cast<void*>(&Detour_FishingFish<g_orig_fishing_reel>),
        reinterpret_cast<void**>(&g_orig_fishing_reel), 12U);

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_fishing_pulse, "Fishing vibration request", g_base + kRvaHookFishingPulse,
        kPrologueFishingPulse, sizeof(kPrologueFishingPulse),
        reinterpret_cast<void*>(&Detour_FishingPulse),
        reinterpret_cast<void**>(&g_orig_fishing_pulse), 9U);

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_fishing_profile, "Fishing controller profile", g_base + kRvaHookFishingProfile,
        kPrologueFishingProfile, sizeof(kPrologueFishingProfile),
        reinterpret_cast<void*>(&Detour_FishingProfile),
        reinterpret_cast<void**>(&g_orig_fishing_profile));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_fishing_action_controller, "Fishing action controller", g_base + kRvaHookFishingActionController,
        kPrologueFishingActionController, sizeof(kPrologueFishingActionController),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_fishing_timing_player, "Fishing timing actor", g_base + kRvaHookFishingTimingPlayer,
        kPrologueFishingTimingPlayer, sizeof(kPrologueFishingTimingPlayer),
        reinterpret_cast<void*>(&Detour_FishingPlayer));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_fishing_timing_ctrl, "Fishing timing controller", g_base + kRvaHookFishingTimingCtrl,
        kPrologueFishingTimingCtrl, sizeof(kPrologueFishingTimingCtrl),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_fishing_pose_player, "Fishing pose actor", g_base + kRvaHookFishingPosePlayer,
        kPrologueFishingPosePlayer, sizeof(kPrologueFishingPosePlayer),
        reinterpret_cast<void*>(&Detour_FishingPlayer));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_fishing_pose_ctrl, "Fishing pose controller", g_base + kRvaHookFishingPoseCtrl,
        kPrologueFishingPoseCtrl, sizeof(kPrologueFishingPoseCtrl),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_fishing_recovery_player, "Fishing recovery actor", g_base + kRvaHookFishingRecoveryPlayer,
        kPrologueFishingRecoveryPlayer, sizeof(kPrologueFishingRecoveryPlayer),
        reinterpret_cast<void*>(&Detour_FishingPlayer));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_fishing_recovery_ctrl, "Fishing recovery controller", g_base + kRvaHookFishingRecoveryCtrl,
        kPrologueFishingRecoveryCtrl, sizeof(kPrologueFishingRecoveryCtrl),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_fishing_rod_player, "Fishing rod actor", g_base + kRvaHookFishingRodPlayer,
        kPrologueFishingRodPlayer, sizeof(kPrologueFishingRodPlayer),
        reinterpret_cast<void*>(&Detour_FishingPlayer));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_fishing_rod_ctrl, "Fishing rod controller", g_base + kRvaHookFishingRodCtrl,
        kPrologueFishingRodCtrl, sizeof(kPrologueFishingRodCtrl),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_fishing_range_player, "Fishing range actor", g_base + kRvaHookFishingRangePlayer,
        kPrologueFishingRangePlayer, sizeof(kPrologueFishingRangePlayer),
        reinterpret_cast<void*>(&Detour_FishingPlayer));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_fishing_range_ctrl, "Fishing range controller", g_base + kRvaHookFishingRangeCtrl,
        kPrologueFishingRangeCtrl, sizeof(kPrologueFishingRangeCtrl),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_fishing_reset_player, "Fishing reset actor", g_base + kRvaHookFishingResetPlayer,
        kPrologueFishingResetPlayer, sizeof(kPrologueFishingResetPlayer),
        reinterpret_cast<void*>(&Detour_FishingPlayer));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_fishing_reset_ctrl, "Fishing reset controller", g_base + kRvaHookFishingResetCtrl,
        kPrologueFishingResetCtrl, sizeof(kPrologueFishingResetCtrl),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_fishing_rumble_player, "Fishing rumble actor", g_base + kRvaHookFishingRumblePlayer,
        kPrologueFishingRumblePlayer, sizeof(kPrologueFishingRumblePlayer),
        reinterpret_cast<void*>(&Detour_FishingPlayer));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_fishing_rumble_ctrl, "Fishing rumble controller", g_base + kRvaHookFishingRumbleCtrl,
        kPrologueFishingRumbleCtrl, sizeof(kPrologueFishingRumbleCtrl),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_fishing_profile_player, "Fishing profile actor", g_base + kRvaHookFishingProfilePlayer,
        kPrologueFishingProfilePlayer, sizeof(kPrologueFishingProfilePlayer),
        reinterpret_cast<void*>(&Detour_FishingPlayer));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_fishing_profile_ctrl, "Fishing profile controller", g_base + kRvaHookFishingProfileCtrl,
        kPrologueFishingProfileCtrl, sizeof(kPrologueFishingProfileCtrl),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_pop_pick_construct, "cPopPickData lifetime", g_base + kRvaHookPopPickConstruct,
        kProloguePopPickConstruct, sizeof(kProloguePopPickConstruct),
        reinterpret_cast<void*>(&Detour_PopPickConstruct),
        reinterpret_cast<void**>(&g_orig_pop_pick_construct), 3U);

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_pop_pick_populate, "cPopPickData native refill", g_base + kRvaHookPopPickPopulate,
        kProloguePopPickPopulate, sizeof(kProloguePopPickPopulate),
        reinterpret_cast<void*>(&Detour_PopPickPopulate),
        reinterpret_cast<void**>(&g_orig_pop_pick_populate));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_pop_pick_random_call, "Native loot RNG owner", g_base + kRvaHookPopPickRandomCall,
        kProloguePopPickRandomCall, sizeof(kProloguePopPickRandomCall),
        reinterpret_cast<void*>(&Detour_PopPickRandom));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_pop_pick_quest_credit, "Native pickup quest credit", g_base + kRvaHookPopPickQuestCredit,
        kProloguePopPickQuestCredit, sizeof(kProloguePopPickQuestCredit),
        reinterpret_cast<void*>(&Detour_PopPickQuestCredit));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_pop_pick_pouch_full_swap, "Native pickup full-pouch swap modal", g_base + kRvaHookPopPickPouchFullSwap,
        kProloguePopPickPouchFullSwap, sizeof(kProloguePopPickPouchFullSwap),
        reinterpret_cast<void*>(&Detour_PopPickPouchFullSwap));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_bounty_advance, "BountyManager::advanceBounties", g_base + kRvaHookBountyAdvance,
        kPrologueBountyAdvance, sizeof(kPrologueBountyAdvance),
        reinterpret_cast<void*>(&Detour_BountyAdvance),
        reinterpret_cast<void**>(&g_orig_bounty_advance));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_carve_guiding_lands_lure, "Guiding Lands final-carve lure grant", g_base + kRvaHookCarveGuidingLandsLure,
        kPrologueCarveGuidingLandsLure, sizeof(kPrologueCarveGuidingLandsLure),
        reinterpret_cast<void*>(&Detour_CarveGuidingLandsLure));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_gather_peek, "Gather actor peek", g_base + kRvaHookGatherPeek,
        kPrologueGatherPeek, sizeof(kPrologueGatherPeek),
        reinterpret_cast<void*>(&Detour_PopPickPeek));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_gather_dequeue, "Gather actor dequeue", g_base + kRvaHookGatherDequeue,
        kPrologueGatherDequeue, sizeof(kPrologueGatherDequeue),
        reinterpret_cast<void*>(&Detour_PopPickDequeue));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_pop_pick_grant, "PopPickGrant working save grant", g_base + kRvaHookPopPickGrant,
        kProloguePopPickGrant, sizeof(kProloguePopPickGrant),
        reinterpret_cast<void*>(&Detour_PopPickGrant),
        reinterpret_cast<void**>(&g_orig_pop_pick_grant));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_carve_dequeue, "Carve actor dequeue", g_base + kRvaHookCarveDequeue,
        kPrologueCarveDequeue, sizeof(kPrologueCarveDequeue),
        reinterpret_cast<void*>(&Detour_PopPickDequeue));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_enemy_carve_commit, "Enemy carve holder commit", g_base + kRvaHookEnemyCarveCommit,
        kPrologueEnemyCarveCommit, sizeof(kPrologueEnemyCarveCommit),
        reinterpret_cast<void*>(&Detour_NativeCarveCommit));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_detach_carve_commit, "Detached part carve holder commit", g_base + kRvaHookDetachCarveCommit,
        kPrologueDetachCarveCommit, sizeof(kPrologueDetachCarveCommit),
        reinterpret_cast<void*>(&Detour_NativeCarveCommit));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_gather_consume_resource, "Gather world resource disable", g_base + kRvaHookGatherConsumeResource,
        kPrologueGatherConsumeResource, sizeof(kPrologueGatherConsumeResource),
        reinterpret_cast<void*>(&Detour_GatherDisable<kRvaFnGatherDisable>));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_gather_deactivate_resource, "Gather world resource deactivation", g_base + kRvaHookGatherDeactivateResource,
        kPrologueGatherDeactivateResource, sizeof(kPrologueGatherDeactivateResource),
        reinterpret_cast<void*>(&Detour_GatherDisable<kRvaFnGatherDeactivate>));

    ok = ok && InstallInstructionCallHook(
        g_arena, g_hk_gather_cancel_request, "Gather CancelRequest", g_base + kRvaHookGatherCancelRequest,
        kPrologueGatherCancelRequest, sizeof(kPrologueGatherCancelRequest),
        reinterpret_cast<void*>(&GatherRequestRbx));

    ok = ok && InstallInstructionCallHook(
        g_arena, g_hk_gather_commit_request, "Gather CommitRequest", g_base + kRvaHookGatherCommitRequest,
        kPrologueGatherCommitRequest, sizeof(kPrologueGatherCommitRequest),
        reinterpret_cast<void*>(&GatherRequestRbx));

    ok = ok && InstallInstructionCallHook(
        g_arena, g_hk_gather_set_request, "Gather SetRequest", g_base + kRvaHookGatherSetRequest,
        kPrologueGatherSetRequest, sizeof(kPrologueGatherSetRequest),
        reinterpret_cast<void*>(&GatherRequestRbx));

    ok = ok && InstallInstructionCallHook(
        g_arena, g_hk_gather_start_cache, "Gather StartCache", g_base + kRvaHookGatherStartCache,
        kPrologueGatherStartCache, sizeof(kPrologueGatherStartCache),
        reinterpret_cast<void*>(&GatherStoreEcxRbx));

    ok = ok && InstallInstructionCallHook(
        g_arena, g_hk_gather_commit_cache, "Gather CommitCache", g_base + kRvaHookGatherCommitCache,
        kPrologueGatherCommitCache, sizeof(kPrologueGatherCommitCache),
        reinterpret_cast<void*>(&GatherStoreR13Rsi));

    ok = ok && InstallInstructionCallHook(
        g_arena, g_hk_gather_commit_item, "Gather CommitItem", g_base + kRvaHookGatherCommitItem,
        kPrologueGatherCommitItem, sizeof(kPrologueGatherCommitItem),
        reinterpret_cast<void*>(&GatherStoreEcxRsi));

    ok = ok && InstallInstructionCallHook(
        g_arena, g_hk_gather_commit_flags_read, "Gather CommitFlagsRead", g_base + kRvaHookGatherCommitFlagsRead,
        kPrologueGatherCommitFlagsRead, sizeof(kPrologueGatherCommitFlagsRead),
        reinterpret_cast<void*>(&GatherFlagsReadEcx));

    ok = ok && InstallInstructionCallHook(
        g_arena, g_hk_gather_commit_flags_read_result, "Gather CommitFlagsReadResult", g_base + kRvaHookGatherCommitFlagsReadResult,
        kPrologueGatherCommitFlagsReadResult, sizeof(kPrologueGatherCommitFlagsReadResult),
        reinterpret_cast<void*>(&GatherFlagsReadEax));

    ok = ok && InstallInstructionCallHook(
        g_arena, g_hk_gather_commit_flags_early, "Gather CommitFlagsEarly", g_base + kRvaHookGatherCommitFlagsEarly,
        kPrologueGatherCommitFlagsEarly, sizeof(kPrologueGatherCommitFlagsEarly),
        reinterpret_cast<void*>(&GatherFlagsRsi));

    ok = ok && InstallInstructionCallHook(
        g_arena, g_hk_gather_commit_flags_active, "Gather CommitFlagsActive", g_base + kRvaHookGatherCommitFlagsActive,
        kPrologueGatherCommitFlagsActive, sizeof(kPrologueGatherCommitFlagsActive),
        reinterpret_cast<void*>(&GatherFlagsRsi));

    ok = ok && InstallInstructionCallHook(
        g_arena, g_hk_gather_commit_flags_result, "Gather CommitFlagsResult", g_base + kRvaHookGatherCommitFlagsResult,
        kPrologueGatherCommitFlagsResult, sizeof(kPrologueGatherCommitFlagsResult),
        reinterpret_cast<void*>(&GatherStoreEaxRsi));

    ok = ok && InstallInstructionCallHook(
        g_arena, g_hk_gather_commit_flags_end, "Gather CommitFlagsEnd", g_base + kRvaHookGatherCommitFlagsEnd,
        kPrologueGatherCommitFlagsEnd, sizeof(kPrologueGatherCommitFlagsEnd),
        reinterpret_cast<void*>(&GatherFlagsRsi));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_passive_registration, "PassiveObject registration producer", g_base + kRvaHookPassiveRegistration,
        kProloguePassiveRegistration, sizeof(kProloguePassiveRegistration),
        reinterpret_cast<void*>(&Detour_RegisterActorPassives),
        reinterpret_cast<void**>(&g_orig_passive_registration));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_battery_occupant, "Battery seat predicate", g_base + kRvaHookBatteryOccupant,
        kPrologueBatteryOccupant, sizeof(kPrologueBatteryOccupant),
        reinterpret_cast<void*>(&Detour_BatteryOccupant));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_ballista_action_actor, "Ballista action actor", g_base + kRvaHookBallistaActionActor,
        kPrologueBallistaActionActor, sizeof(kPrologueBallistaActionActor),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_capture_display, "Capture view display", g_base + kRvaHookCaptureDisplay,
        kPrologueCaptureDisplay, sizeof(kPrologueCaptureDisplay),
        reinterpret_cast<void*>(&Detour_CaptureDisplay),
        reinterpret_cast<void**>(&g_orig_capture_display));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_capture_clear_display, "Capture view display reset", g_base + kRvaHookCaptureClearDisplay,
        kPrologueCaptureClearDisplay, sizeof(kPrologueCaptureClearDisplay),
        reinterpret_cast<void*>(&Detour_CaptureClearDisplay));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_capture_net_clear_display, "Capture net view display reset", g_base + kRvaHookCaptureNetClearDisplay,
        kPrologueCaptureNetClearDisplay, sizeof(kPrologueCaptureNetClearDisplay),
        reinterpret_cast<void*>(&Detour_CaptureClearDisplay));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_player_setup_visual_call, "Player setup visual publication", g_base + kRvaHookPlayerSetupVisualCall,
        kProloguePlayerSetupVisualCall, sizeof(kProloguePlayerSetupVisualCall),
        reinterpret_cast<void*>(&Detour_PlayerSetupVisual));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_capture_first_controller, "CaptureFirst native controller", g_base + kRvaHookCaptureFirstController,
        kPrologueCaptureFirstController, sizeof(kPrologueCaptureFirstController),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_capture_second_controller, "CaptureSecond native controller", g_base + kRvaHookCaptureSecondController,
        kPrologueCaptureSecondController, sizeof(kPrologueCaptureSecondController),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_radial_item_controller, "RadialItem native controller", g_base + kRvaHookRadialItemController,
        kPrologueRadialItemController, sizeof(kPrologueRadialItemController),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_enemy_scalar_controller, "EnemyScalar native controller", g_base + kRvaHookEnemyScalarController,
        kPrologueEnemyScalarController, sizeof(kPrologueEnemyScalarController),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_enemy_distance_controller, "EnemyDistance native controller", g_base + kRvaHookEnemyDistanceController,
        kPrologueEnemyDistanceController, sizeof(kPrologueEnemyDistanceController),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_item_hud_controller, "ItemHud native controller", g_base + kRvaHookItemHudController,
        kPrologueItemHudController, sizeof(kPrologueItemHudController),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_player_setup_controller, "PlayerSetup native controller", g_base + kRvaHookPlayerSetupController,
        kProloguePlayerSetupController, sizeof(kProloguePlayerSetupController),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_npc_mode_controller, "NpcMode native controller", g_base + kRvaHookNpcModeController,
        kPrologueNpcModeController, sizeof(kPrologueNpcModeController),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_npc_service_unlock_save, "Npc service unlock save", g_base + kRvaHookNpcServiceUnlockSave,
        kPrologueNpcServiceUnlockSave, sizeof(kPrologueNpcServiceUnlockSave),
        reinterpret_cast<void*>(&Detour_NpcServiceUnlockSave));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_pop_icon_controller, "PopIcon native controller", g_base + kRvaHookPopIconController,
        kProloguePopIconController, sizeof(kProloguePopIconController),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_area_hint_controller, "AreaHint native controller", g_base + kRvaHookAreaHintController,
        kPrologueAreaHintController, sizeof(kPrologueAreaHintController),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_companion_view_controller, "CompanionView native controller", g_base + kRvaHookCompanionViewController,
        kPrologueCompanionViewController, sizeof(kPrologueCompanionViewController),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_enemy_scalar_view, "EnemyScalarView", g_base + kRvaHookEnemyScalarView,
        kPrologueEnemyScalarView, sizeof(kPrologueEnemyScalarView),
        reinterpret_cast<void*>(&Detour_ViewedActor));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_enemy_distance_view, "EnemyDistanceView", g_base + kRvaHookEnemyDistanceView,
        kPrologueEnemyDistanceView, sizeof(kPrologueEnemyDistanceView),
        reinterpret_cast<void*>(&Detour_ViewedActor));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_companion_view, "CompanionView", g_base + kRvaHookCompanionView,
        kPrologueCompanionView, sizeof(kPrologueCompanionView),
        reinterpret_cast<void*>(&Detour_ViewedActor));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_pop_icon_view, "PopIconView", g_base + kRvaHookPopIconView,
        kProloguePopIconView, sizeof(kProloguePopIconView),
        reinterpret_cast<void*>(&Detour_ViewedActor));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_area_hint_view, "AreaHintView", g_base + kRvaHookAreaHintView,
        kPrologueAreaHintView, sizeof(kPrologueAreaHintView),
        reinterpret_cast<void*>(&Detour_ViewedActor));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_item_hud_view, "ItemHudView", g_base + kRvaHookItemHudView,
        kPrologueItemHudView, sizeof(kPrologueItemHudView),
        reinterpret_cast<void*>(&Detour_ViewedActor));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_action_start_listener, "ActionStartListener", g_base + kRvaHookActionStartListener,
        kPrologueActionStartListener, sizeof(kPrologueActionStartListener),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_action_end_listener, "ActionEndListener", g_base + kRvaHookActionEndListener,
        kPrologueActionEndListener, sizeof(kPrologueActionEndListener),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_area_begin_listener, "AreaBeginListener", g_base + kRvaHookAreaBeginListener,
        kPrologueAreaBeginListener, sizeof(kPrologueAreaBeginListener),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_area_end_listener, "AreaEndListener", g_base + kRvaHookAreaEndListener,
        kPrologueAreaEndListener, sizeof(kPrologueAreaEndListener),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_action_reset_listener, "ActionResetListener", g_base + kRvaHookActionResetListener,
        kPrologueActionResetListener, sizeof(kPrologueActionResetListener),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_weapon_status_listener, "WeaponStatusListener", g_base + kRvaHookWeaponStatusListener,
        kPrologueWeaponStatusListener, sizeof(kPrologueWeaponStatusListener),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_ballista_action_ammo, "Ballista Action selected ammo", g_base + kRvaHookBallistaActionAmmo,
        kPrologueBallistaActionAmmo, sizeof(kPrologueBallistaActionAmmo),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_ballista_ready_ammo, "Ballista Ready selected ammo", g_base + kRvaHookBallistaReadyAmmo,
        kPrologueBallistaReadyAmmo, sizeof(kPrologueBallistaReadyAmmo),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_ballista_shot_ammo, "Ballista Shot selected ammo", g_base + kRvaHookBallistaShotAmmo,
        kPrologueBallistaShotAmmo, sizeof(kPrologueBallistaShotAmmo),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_life_ride_assign, "LifeRide manager occupant assignment", g_base + kRvaHookLifeRideAssign,
        kPrologueLifeRideAssign, sizeof(kPrologueLifeRideAssign),
        reinterpret_cast<void*>(&Detour_LifeRideAssign),
        reinterpret_cast<void**>(&g_orig_life_ride_assign));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_life_ride_update, "LifeRide manager occupancy update", g_base + kRvaHookLifeRideUpdate,
        kPrologueLifeRideUpdate, sizeof(kPrologueLifeRideUpdate),
        reinterpret_cast<void*>(&Detour_LifeRideUpdate),
        reinterpret_cast<void**>(&g_orig_life_ride_update));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_timeline_time_end, "Timeline end actor context", g_base + kRvaHookTimelineTimeEnd,
        kPrologueTimelineTimeEnd, sizeof(kPrologueTimelineTimeEnd),
        reinterpret_cast<void*>(&Detour_TimelineInteraction<g_orig_timeline_time_end>),
        reinterpret_cast<void**>(&g_orig_timeline_time_end));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_timeline_time_start, "Timeline start actor context", g_base + kRvaHookTimelineTimeStart,
        kPrologueTimelineTimeStart, sizeof(kPrologueTimelineTimeStart),
        reinterpret_cast<void*>(&Detour_TimelineInteraction<g_orig_timeline_time_start>),
        reinterpret_cast<void**>(&g_orig_timeline_time_start));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_timeline_event, "Timeline event actor context", g_base + kRvaHookTimelineEvent,
        kPrologueTimelineEvent, sizeof(kPrologueTimelineEvent),
        reinterpret_cast<void*>(&Detour_TimelineInteraction<g_orig_timeline_event>),
        reinterpret_cast<void**>(&g_orig_timeline_event));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_timeline_camp_select_actor, "Timeline camp selection actor", g_base + kRvaHookTimelineCampSelectActor,
        kPrologueTimelineCampSelectActor, sizeof(kPrologueTimelineCampSelectActor),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_camp_selection_operand, "Actor camp selection operand", g_base + kRvaHookCampSelectionOperand,
        kPrologueCampSelectionOperand, sizeof(kPrologueCampSelectionOperand),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_timeline_time_actor, "Timeline actor time continuation", g_base + kRvaHookTimelineTimeActor,
        kPrologueTimelineTimeActor, sizeof(kPrologueTimelineTimeActor),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_pop_icon_update, "PopIcon viewed native update", g_base + kRvaHookPopIconUpdate,
        kProloguePopIconUpdate, sizeof(kProloguePopIconUpdate),
        reinterpret_cast<void*>(&Detour_PopIconUpdate),
        reinterpret_cast<void**>(&g_orig_pop_icon_update), 16U);

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_capture_first_actor, "Capture working-save actor", g_base + kRvaHookCaptureFirstActor,
        kPrologueCaptureFirstActor, sizeof(kPrologueCaptureFirstActor),
        reinterpret_cast<void*>(&Detour_CaptureActor));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_capture_second_actor, "Capture working-save actor (second)", g_base + kRvaHookCaptureSecondActor,
        kPrologueCaptureSecondActor, sizeof(kPrologueCaptureSecondActor),
        reinterpret_cast<void*>(&Detour_CaptureActor));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_ballista_action, "Ballista action scope", g_base + kRvaHookBallistaAction,
        kPrologueBallistaAction, sizeof(kPrologueBallistaAction),
        reinterpret_cast<void*>(&Detour_BallistaAction),
        reinterpret_cast<void**>(&g_orig_ballista_action));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_viewed_ballista_ammo_first, "Ballista viewed ammo first", g_base + kRvaHookViewedBallistaAmmoFirst,
        kPrologueViewedBallistaAmmoFirst, sizeof(kPrologueViewedBallistaAmmoFirst),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_viewed_ballista_ammo_second, "Ballista viewed ammo second", g_base + kRvaHookViewedBallistaAmmoSecond,
        kPrologueViewedBallistaAmmoSecond, sizeof(kPrologueViewedBallistaAmmoSecond),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallInstructionCallHook(
        g_arena, g_hk_battery_yaw, "Battery operator yaw", g_base + kRvaHookBatteryYaw,
        kPrologueBatteryYaw, sizeof(kPrologueBatteryYaw),
        reinterpret_cast<void*>(&StoreBatteryYaw));

    ok = ok && InstallInstructionCallHook(
        g_arena, g_hk_battery_pitch, "Battery operator pitch", g_base + kRvaHookBatteryPitch,
        kPrologueBatteryPitch, sizeof(kPrologueBatteryPitch),
        reinterpret_cast<void*>(&StoreBatteryPitch));

    ok = ok && InstallInstructionCallHook(
        g_arena, g_hk_sound_writer, "sMhSound view-owned setter", g_base + kRvaHookSoundWriter,
        kPrologueSoundWriter, sizeof(kPrologueSoundWriter),
        reinterpret_cast<void*>(&StoreSoundOperand));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_can_carve, "Carve actor quota check", g_base + kRvaHookCanActorCarve,
        kPrologueCanActorCarve, sizeof(kPrologueCanActorCarve),
        reinterpret_cast<void*>(&Detour_CanActorCarve),
        reinterpret_cast<void**>(&g_orig_can_carve));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_retire_carve_resource, "Carve resource world retirement", g_base + kRvaHookRetireCarveResource,
        kPrologueRetireCarveResource, sizeof(kPrologueRetireCarveResource),
        reinterpret_cast<void*>(&Detour_RetireCarveResource),
        reinterpret_cast<void**>(&g_orig_retire_carve_resource));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_world_camp_operation, "Camp unlock world actor", g_base + kRvaHookWorldCampOperation,
        kPrologueWorldCampOperation, sizeof(kPrologueWorldCampOperation),
        reinterpret_cast<void*>(&Detour_WorldAuthorityPlayer));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_viewed_assist_chat, "Assist chat viewed actor", g_base + kRvaHookViewedAssistChat,
        kPrologueViewedAssistChat, sizeof(kPrologueViewedAssistChat),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_viewed_weapon_status, "Weapon resource viewed notifications", g_base + kRvaHookViewedWeaponStatus,
        kPrologueViewedWeaponStatus, sizeof(kPrologueViewedWeaponStatus),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_gui_transition_copy, "Gui Transition Copy", g_base + kRvaHookGuiTransitionCopy,
        kPrologueGuiTransitionCopy, sizeof(kPrologueGuiTransitionCopy),
        reinterpret_cast<void*>(&Detour_GuiTransitionCopy), reinterpret_cast<void**>(&g_orig_gui_transition_copy));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_transition_action, "Transition Action", g_base + kRvaHookTransitionAction,
        kPrologueTransitionAction, sizeof(kPrologueTransitionAction),
        reinterpret_cast<void*>(&Detour_TransitionAction), reinterpret_cast<void**>(&g_orig_transition_action));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_gui_transition_queue_default, "Gui Transition Queue Default", g_base + kRvaHookGuiTransitionQueueDefault,
        kPrologueGuiTransitionQueueDefault, sizeof(kPrologueGuiTransitionQueueDefault),
        reinterpret_cast<void*>(&Detour_QueueActorGuiTransition<kRvaFnGuiTransitionDefault>));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_gui_transition_queue_alternate, "Gui Transition Queue Alternate", g_base + kRvaHookGuiTransitionQueueAlternate,
        kPrologueGuiTransitionQueueAlternate, sizeof(kPrologueGuiTransitionQueueAlternate),
        reinterpret_cast<void*>(&Detour_QueueActorGuiTransition<kRvaFnGuiTransitionAlternate>));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_gui_transition_open, "Gui Transition Open", g_base + kRvaHookGuiTransitionOpen,
        kPrologueGuiTransitionOpen, sizeof(kPrologueGuiTransitionOpen),
        reinterpret_cast<void*>(&DispatchActorGuiTransition));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_weapon_init_owner, "Weapon Init Owner", g_base + kRvaHookWeaponInitOwner,
        kPrologueWeaponInitOwner, sizeof(kPrologueWeaponInitOwner),
        reinterpret_cast<void*>(&Detour_InitializingPlayer));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_gimmick_collision_receiver, "Gimmick Collision Receiver", g_base + kRvaHookGimmickCollisionReceiver,
        kPrologueGimmickCollisionReceiver, sizeof(kPrologueGimmickCollisionReceiver),
        reinterpret_cast<void*>(&Detour_GimmickCollisionReceiver));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_monster_hit_counter_authority, "Monster Hit Counter Authority", g_base + kRvaHookMonsterHitCounterAuthority,
        kPrologueMonsterHitCounterAuthority, sizeof(kPrologueMonsterHitCounterAuthority),
        reinterpret_cast<void*>(&Detour_MonsterHitCounterAuthority));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_monster_hit_transport, "Monster Hit Transport", g_base + kRvaHookMonsterHitTransport,
        kPrologueMonsterHitTransport, sizeof(kPrologueMonsterHitTransport),
        reinterpret_cast<void*>(&Detour_MonsterHitTransport));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_float_shell_timer_controller, "Float Shell Timer Controller", g_base + kRvaHookFloatShellTimerController,
        kPrologueFloatShellTimerController, sizeof(kPrologueFloatShellTimerController),
        reinterpret_cast<void*>(&Detour_LocalController));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_weapon_motion_owner, "Weapon Motion Owner", g_base + kRvaHookWeaponMotionOwner,
        kPrologueWeaponMotionOwner, sizeof(kPrologueWeaponMotionOwner),
        reinterpret_cast<void*>(&Detour_IsLocalActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_weapon_motion_actor, "Weapon Motion Actor", g_base + kRvaHookWeaponMotionActor,
        kPrologueWeaponMotionActor, sizeof(kPrologueWeaponMotionActor),
        reinterpret_cast<void*>(&Detour_SPlayerGetMainPlayer));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_player_parts_scene, "Player Parts Scene", g_base + kRvaHookPlayerPartsScene,
        kProloguePlayerPartsScene, sizeof(kProloguePlayerPartsScene),
        reinterpret_cast<void*>(&Detour_PlayerPartsScene), reinterpret_cast<void**>(&g_orig_player_parts_scene));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_secondary_parts_scene, "Secondary Parts Scene", g_base + kRvaHookSecondaryPartsScene,
        kPrologueSecondaryPartsScene, sizeof(kPrologueSecondaryPartsScene),
        reinterpret_cast<void*>(&Detour_SecondaryPartsScene), reinterpret_cast<void**>(&g_orig_secondary_parts_scene));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_wp00_message, "uWp00 message", g_base + kRvaHookWp00Message,
        kPrologueWp00Message, sizeof(kPrologueWp00Message),
        reinterpret_cast<void*>(&Detour_OwnedMessage<kRvaHookWp00Message>), reinterpret_cast<void**>(&g_owned_message<kRvaHookWp00Message>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_wp01_message, "uWp01 message", g_base + kRvaHookWp01Message,
        kPrologueWp01Message, sizeof(kPrologueWp01Message),
        reinterpret_cast<void*>(&Detour_OwnedMessage<kRvaHookWp01Message>), reinterpret_cast<void**>(&g_owned_message<kRvaHookWp01Message>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_wp02_message, "uWp02 message", g_base + kRvaHookWp02Message,
        kPrologueWp02Message, sizeof(kPrologueWp02Message),
        reinterpret_cast<void*>(&Detour_OwnedMessage<kRvaHookWp02Message>), reinterpret_cast<void**>(&g_owned_message<kRvaHookWp02Message>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_wp03_message, "uWp03 message", g_base + kRvaHookWp03Message,
        kPrologueWp03Message, sizeof(kPrologueWp03Message),
        reinterpret_cast<void*>(&Detour_OwnedMessage<kRvaHookWp03Message>), reinterpret_cast<void**>(&g_owned_message<kRvaHookWp03Message>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_wp04_message, "uWp04 message", g_base + kRvaHookWp04Message,
        kPrologueWp04Message, sizeof(kPrologueWp04Message),
        reinterpret_cast<void*>(&Detour_OwnedMessage<kRvaHookWp04Message>), reinterpret_cast<void**>(&g_owned_message<kRvaHookWp04Message>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_shared_weapon_message, "Shared Weapon Message", g_base + kRvaHookSharedWeaponMessage,
        kPrologueSharedWeaponMessage, sizeof(kPrologueSharedWeaponMessage),
        reinterpret_cast<void*>(&Detour_OwnedMessage<kRvaHookSharedWeaponMessage>), reinterpret_cast<void**>(&g_owned_message<kRvaHookSharedWeaponMessage>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_wp06_message, "uWp06 message", g_base + kRvaHookWp06Message,
        kPrologueWp06Message, sizeof(kPrologueWp06Message),
        reinterpret_cast<void*>(&Detour_OwnedMessage<kRvaHookWp06Message>), reinterpret_cast<void**>(&g_owned_message<kRvaHookWp06Message>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_wp08_message, "uWp08 message", g_base + kRvaHookWp08Message,
        kPrologueWp08Message, sizeof(kPrologueWp08Message),
        reinterpret_cast<void*>(&Detour_OwnedMessage<kRvaHookWp08Message>), reinterpret_cast<void**>(&g_owned_message<kRvaHookWp08Message>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_wp09_message, "uWp09 message", g_base + kRvaHookWp09Message,
        kPrologueWp09Message, sizeof(kPrologueWp09Message),
        reinterpret_cast<void*>(&Detour_OwnedMessage<kRvaHookWp09Message>), reinterpret_cast<void**>(&g_owned_message<kRvaHookWp09Message>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_wp10_message, "uWp10 message", g_base + kRvaHookWp10Message,
        kPrologueWp10Message, sizeof(kPrologueWp10Message),
        reinterpret_cast<void*>(&Detour_OwnedMessage<kRvaHookWp10Message>), reinterpret_cast<void**>(&g_owned_message<kRvaHookWp10Message>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_bowgun_message, "Bowgun Message", g_base + kRvaHookBowgunMessage,
        kPrologueBowgunMessage, sizeof(kPrologueBowgunMessage),
        reinterpret_cast<void*>(&Detour_OwnedMessage<kRvaHookBowgunMessage>), reinterpret_cast<void**>(&g_owned_message<kRvaHookBowgunMessage>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_arrow_message, "Arrow Message", g_base + kRvaHookArrowMessage,
        kPrologueArrowMessage, sizeof(kPrologueArrowMessage),
        reinterpret_cast<void*>(&Detour_CollisionMessage<kRvaHookArrowMessage, ObjectBoundary::ShellSource>), reinterpret_cast<void**>(&g_collision_message<kRvaHookArrowMessage>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_slinger_message, "Slinger Message", g_base + kRvaHookSlingerMessage,
        kPrologueSlingerMessage, sizeof(kPrologueSlingerMessage),
        reinterpret_cast<void*>(&Detour_CollisionMessage<kRvaHookSlingerMessage, ObjectBoundary::ShellSource>), reinterpret_cast<void**>(&g_collision_message<kRvaHookSlingerMessage>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_gunlance_shell_message, "Gunlance Shell Message", g_base + kRvaHookGunlanceShellMessage,
        kPrologueGunlanceShellMessage, sizeof(kPrologueGunlanceShellMessage),
        reinterpret_cast<void*>(&Detour_CollisionMessage<kRvaHookGunlanceShellMessage, ObjectBoundary::ShellSource>), reinterpret_cast<void**>(&g_collision_message<kRvaHookGunlanceShellMessage>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_kinsect_dust_message, "Kinsect Dust Message", g_base + kRvaHookKinsectDustMessage,
        kPrologueKinsectDustMessage, sizeof(kPrologueKinsectDustMessage),
        reinterpret_cast<void*>(&Detour_CollisionMessage<kRvaHookKinsectDustMessage, ObjectBoundary::ShellSource>), reinterpret_cast<void**>(&g_collision_message<kRvaHookKinsectDustMessage>));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_wide_range_item_prompt, "Wide Range Item Prompt", g_base + kRvaHookWideRangeItemPrompt,
        kPrologueWideRangeItemPrompt, sizeof(kPrologueWideRangeItemPrompt),
        reinterpret_cast<void*>(&DispatchWideRangeItemPrompt));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_wide_range_item_result, "Wide Range Item Result", g_base + kRvaHookWideRangeItemResult,
        kPrologueWideRangeItemResult, sizeof(kPrologueWideRangeItemResult),
        reinterpret_cast<void*>(&DispatchWideRangeItemResult));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_wide_range_item_stat, "Wide Range Item Stat", g_base + kRvaHookWideRangeItemStat,
        kPrologueWideRangeItemStat, sizeof(kPrologueWideRangeItemStat),
        reinterpret_cast<void*>(&DispatchWideRangeItemStat));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_timeline_companion_flag, "Timeline Companion Flag", g_base + kRvaHookTimelineCompanionFlag,
        kPrologueTimelineCompanionFlag, sizeof(kPrologueTimelineCompanionFlag),
        reinterpret_cast<void*>(&Detour_TimelineCompanionFlag));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_scope_mouse_wheel_read, "Scope Mouse Wheel Read", g_base + kRvaHookScopeMouseWheelRead,
        kPrologueScopeMouseWheelRead, sizeof(kPrologueScopeMouseWheelRead),
        reinterpret_cast<void*>(&Detour_ScopeMouseWheel));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_scope_mouse_wheel_scale, "Scope Mouse Wheel Scale", g_base + kRvaHookScopeMouseWheelScale,
        kPrologueScopeMouseWheelScale, sizeof(kPrologueScopeMouseWheelScale),
        reinterpret_cast<void*>(&Detour_ScopeMouseWheel));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_wide_range_item_actor, "Wide Range Item Actor", g_base + kRvaHookWideRangeItemActor,
        kPrologueWideRangeItemActor, sizeof(kPrologueWideRangeItemActor),
        reinterpret_cast<void*>(&Detour_IsLocalActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_timeline_stage_transaction, "Timeline Stage Transaction", g_base + kRvaHookTimelineStageTransaction,
        kPrologueTimelineStageTransaction, sizeof(kPrologueTimelineStageTransaction),
        reinterpret_cast<void*>(&Detour_WorldAuthorityPlayer));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_timeline_companion_event, "Timeline Companion Event", g_base + kRvaHookTimelineCompanionEvent,
        kPrologueTimelineCompanionEvent, sizeof(kPrologueTimelineCompanionEvent),
        reinterpret_cast<void*>(&Detour_IsLocalActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_timeline_companion_flags, "Timeline Companion Flags", g_base + kRvaHookTimelineCompanionFlags,
        kPrologueTimelineCompanionFlags, sizeof(kPrologueTimelineCompanionFlags),
        reinterpret_cast<void*>(&Detour_TimelineCompanionIsWorldHost));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_siege_area_release, "Siege Area Release", g_base + kRvaHookSiegeAreaRelease,
        kPrologueSiegeAreaRelease, sizeof(kPrologueSiegeAreaRelease),
        reinterpret_cast<void*>(&Detour_WorldAuthorityPlayer));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_siege_area_enter, "Siege Area Enter", g_base + kRvaHookSiegeAreaEnter,
        kPrologueSiegeAreaEnter, sizeof(kPrologueSiegeAreaEnter),
        reinterpret_cast<void*>(&Detour_IsLocalActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_stage_actor_update, "Stage Actor Update", g_base + kRvaHookStageActorUpdate,
        kPrologueStageActorUpdate, sizeof(kPrologueStageActorUpdate),
        reinterpret_cast<void*>(&Detour_IsLocalActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_local_action_state, "Local Action State", g_base + kRvaHookLocalActionState,
        kPrologueLocalActionState, sizeof(kPrologueLocalActionState),
        reinterpret_cast<void*>(&Detour_IsLocalActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_siege_area_read, "Siege Area Read", g_base + kRvaHookSiegeAreaRead,
        kPrologueSiegeAreaRead, sizeof(kPrologueSiegeAreaRead),
        reinterpret_cast<void*>(&Detour_IsLocalActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_actor_cleanup, "Actor Cleanup", g_base + kRvaHookActorCleanup,
        kPrologueActorCleanup, sizeof(kPrologueActorCleanup),
        reinterpret_cast<void*>(&Detour_IsLocalActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_companion_dismiss, "Companion Dismiss", g_base + kRvaHookCompanionDismiss,
        kPrologueCompanionDismiss, sizeof(kPrologueCompanionDismiss),
        reinterpret_cast<void*>(&Detour_IsLocalActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_actor_geometry, "Actor Geometry", g_base + kRvaHookActorGeometry,
        kPrologueActorGeometry, sizeof(kPrologueActorGeometry),
        reinterpret_cast<void*>(&Detour_IsLocalActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_stage_area_release, "Stage Area Release", g_base + kRvaHookStageAreaRelease,
        kPrologueStageAreaRelease, sizeof(kPrologueStageAreaRelease),
        reinterpret_cast<void*>(&Detour_WorldAuthorityPlayer));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_music_stop_view, "Music Stop View", g_base + kRvaHookMusicStopView,
        kPrologueMusicStopView, sizeof(kPrologueMusicStopView),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_music_fourth_view, "Music Fourth View", g_base + kRvaHookMusicFourthView,
        kPrologueMusicFourthView, sizeof(kPrologueMusicFourthView),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_music_third_view, "Music Third View", g_base + kRvaHookMusicThirdView,
        kPrologueMusicThirdView, sizeof(kPrologueMusicThirdView),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_music_second_view, "Music Second View", g_base + kRvaHookMusicSecondView,
        kPrologueMusicSecondView, sizeof(kPrologueMusicSecondView),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_music_first_view, "Music First View", g_base + kRvaHookMusicFirstView,
        kPrologueMusicFirstView, sizeof(kPrologueMusicFirstView),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_stage_item_action, "Stage Item Action", g_base + kRvaHookStageItemAction,
        kPrologueStageItemAction, sizeof(kPrologueStageItemAction),
        reinterpret_cast<void*>(&Detour_IsLocalActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_companion_progress, "Companion Progress", g_base + kRvaHookCompanionProgress,
        kPrologueCompanionProgress, sizeof(kPrologueCompanionProgress),
        reinterpret_cast<void*>(&Detour_IsLocalActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_transition_queue_actor, "Transition Queue Actor", g_base + kRvaHookTransitionQueueActor,
        kPrologueTransitionQueueActor, sizeof(kPrologueTransitionQueueActor),
        reinterpret_cast<void*>(&Detour_IsLocalActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_stage_quest_flag, "Stage Quest Flag", g_base + kRvaHookStageQuestFlag,
        kPrologueStageQuestFlag, sizeof(kPrologueStageQuestFlag),
        reinterpret_cast<void*>(&Detour_WorldAuthorityPlayer));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_companion_exit, "Companion Exit", g_base + kRvaHookCompanionExit,
        kPrologueCompanionExit, sizeof(kPrologueCompanionExit),
        reinterpret_cast<void*>(&Detour_IsLocalActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_player_collision_init_actor, "Player Collision Init Actor", g_base + kRvaHookPlayerCollisionInitActor,
        kProloguePlayerCollisionInitActor, sizeof(kProloguePlayerCollisionInitActor),
        reinterpret_cast<void*>(&Detour_InitializingPlayer));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_player_part_init_actor, "Player Part Init Actor", g_base + kRvaHookPlayerPartInitActor,
        kProloguePlayerPartInitActor, sizeof(kProloguePlayerPartInitActor),
        reinterpret_cast<void*>(&Detour_InitPlayerPart));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_player_expiry_actor, "Player Expiry Actor", g_base + kRvaHookPlayerExpiryActor,
        kProloguePlayerExpiryActor, sizeof(kProloguePlayerExpiryActor),
        reinterpret_cast<void*>(&Detour_IsLocalActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_player_suppress_actor, "Player Suppress Actor", g_base + kRvaHookPlayerSuppressActor,
        kProloguePlayerSuppressActor, sizeof(kProloguePlayerSuppressActor),
        reinterpret_cast<void*>(&Detour_IsLocalActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_player_stage_state_actor, "Player Stage State Actor", g_base + kRvaHookPlayerStageStateActor,
        kProloguePlayerStageStateActor, sizeof(kProloguePlayerStageStateActor),
        reinterpret_cast<void*>(&Detour_IsLocalActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_hit_effect_view, "Hit Effect View", g_base + kRvaHookHitEffectView,
        kPrologueHitEffectView, sizeof(kPrologueHitEffectView),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_claw_scene_view, "Claw Scene View", g_base + kRvaHookClawSceneView,
        kPrologueClawSceneView, sizeof(kPrologueClawSceneView),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_controller_value_view, "Controller Value View", g_base + kRvaHookControllerValueView,
        kPrologueControllerValueView, sizeof(kPrologueControllerValueView),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_death_update_input, "Death Update Input", g_base + kRvaHookDeathUpdateInput,
        kPrologueDeathUpdateInput, sizeof(kPrologueDeathUpdateInput),
        reinterpret_cast<void*>(&Detour_IsLocalActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_death_update_fade, "Death Update Fade", g_base + kRvaHookDeathUpdateFade,
        kPrologueDeathUpdateFade, sizeof(kPrologueDeathUpdateFade),
        reinterpret_cast<void*>(&Detour_IsLocalActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_death_end_input, "Death End Input", g_base + kRvaHookDeathEndInput,
        kPrologueDeathEndInput, sizeof(kPrologueDeathEndInput),
        reinterpret_cast<void*>(&Detour_IsLocalActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_death_end_fade, "Death End Fade", g_base + kRvaHookDeathEndFade,
        kPrologueDeathEndFade, sizeof(kPrologueDeathEndFade),
        reinterpret_cast<void*>(&Detour_IsLocalActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_health_notification_view, "Health Notification View", g_base + kRvaHookHealthNotificationView,
        kPrologueHealthNotificationView, sizeof(kPrologueHealthNotificationView),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_player_unit_scene_view, "Player Unit Scene View", g_base + kRvaHookPlayerUnitSceneView,
        kProloguePlayerUnitSceneView, sizeof(kProloguePlayerUnitSceneView),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_player_secondary_scene_view, "Player Secondary Scene View", g_base + kRvaHookPlayerSecondarySceneView,
        kProloguePlayerSecondarySceneView, sizeof(kProloguePlayerSecondarySceneView),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_shell_hit_view, "Shell Hit View", g_base + kRvaHookShellHitView,
        kPrologueShellHitView, sizeof(kPrologueShellHitView),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_weapon_scene_view, "Weapon Scene View", g_base + kRvaHookWeaponSceneView,
        kPrologueWeaponSceneView, sizeof(kPrologueWeaponSceneView),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_weapon_child_scene_view, "Weapon Child Scene View", g_base + kRvaHookWeaponChildSceneView,
        kPrologueWeaponChildSceneView, sizeof(kPrologueWeaponChildSceneView),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_kinsect_scene_view, "Kinsect Scene View", g_base + kRvaHookKinsectSceneView,
        kPrologueKinsectSceneView, sizeof(kPrologueKinsectSceneView),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_effect_view_actor, "Effect View Actor", g_base + kRvaHookEffectViewActor,
        kPrologueEffectViewActor, sizeof(kPrologueEffectViewActor),
        reinterpret_cast<void*>(&Detour_ViewedActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_camera_effect_view_actor, "Camera Effect View Actor", g_base + kRvaHookCameraEffectViewActor,
        kPrologueCameraEffectViewActor, sizeof(kPrologueCameraEffectViewActor),
        reinterpret_cast<void*>(&Detour_ViewedActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_effect_hit_actor, "Effect Hit Actor", g_base + kRvaHookEffectHitActor,
        kPrologueEffectHitActor, sizeof(kPrologueEffectHitActor),
        reinterpret_cast<void*>(&Detour_IsLocalActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_lighting_effect_controller, "Lighting Effect Controller", g_base + kRvaHookLightingEffectController,
        kPrologueLightingEffectController, sizeof(kPrologueLightingEffectController),
        reinterpret_cast<void*>(&Detour_LocalController));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_lighting_reset_controller, "Lighting Reset Controller", g_base + kRvaHookLightingResetController,
        kPrologueLightingResetController, sizeof(kPrologueLightingResetController),
        reinterpret_cast<void*>(&Detour_LocalController));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_music_action_lighting_controller, "Music Action Lighting Controller", g_base + kRvaHookMusicActionLightingController,
        kPrologueMusicActionLightingController, sizeof(kPrologueMusicActionLightingController),
        reinterpret_cast<void*>(&Detour_LocalController));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_respawn_lighting_controller, "Respawn Lighting Controller", g_base + kRvaHookRespawnLightingController,
        kPrologueRespawnLightingController, sizeof(kPrologueRespawnLightingController),
        reinterpret_cast<void*>(&Detour_LocalController));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_player_init_lighting_controller, "Player Init Lighting Controller", g_base + kRvaHookPlayerInitLightingController,
        kProloguePlayerInitLightingController, sizeof(kProloguePlayerInitLightingController),
        reinterpret_cast<void*>(&Detour_InitLightingController));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_float_shell_recipient, "Float Shell Recipient", g_base + kRvaHookFloatShellRecipient,
        kPrologueFloatShellRecipient, sizeof(kPrologueFloatShellRecipient),
        reinterpret_cast<void*>(&Detour_CollisionRecipient));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_float_shell_source_controller, "Float Shell Source Controller", g_base + kRvaHookFloatShellSourceController,
        kPrologueFloatShellSourceController, sizeof(kPrologueFloatShellSourceController),
        reinterpret_cast<void*>(&Detour_LocalController));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_arrow_deferred_source, "Arrow Deferred Source", g_base + kRvaHookArrowDeferredSource,
        kPrologueArrowDeferredSource, sizeof(kPrologueArrowDeferredSource),
        reinterpret_cast<void*>(&Detour_ShellClosureSource));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_slinger_deferred_source, "Slinger Deferred Source", g_base + kRvaHookSlingerDeferredSource,
        kPrologueSlingerDeferredSource, sizeof(kPrologueSlingerDeferredSource),
        reinterpret_cast<void*>(&Detour_ShellClosureSource));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_quest_exit_camera_actor, "Quest Exit Camera Actor", g_base + kRvaHookQuestExitCameraActor,
        kPrologueQuestExitCameraActor, sizeof(kPrologueQuestExitCameraActor),
        reinterpret_cast<void*>(&Detour_QuestExitCameraActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_quest_exit_camera_controller, "Quest Exit Camera Controller", g_base + kRvaHookQuestExitCameraController,
        kPrologueQuestExitCameraController, sizeof(kPrologueQuestExitCameraController),
        reinterpret_cast<void*>(&Detour_QuestExitCameraController));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_monster_search_target, "Monster Search Target", g_base + kRvaHookMonsterSearchTarget,
        kPrologueMonsterSearchTarget, sizeof(kPrologueMonsterSearchTarget),
        reinterpret_cast<void*>(&Detour_MonsterSearchTarget));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_reset_camera_actor, "Reset Camera Actor", g_base + kRvaHookResetCameraActor,
        kPrologueResetCameraActor, sizeof(kPrologueResetCameraActor),
        reinterpret_cast<void*>(&Detour_ResetCameraActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_player_build_controller, "Player Build Controller", g_base + kRvaHookPlayerBuildController,
        kProloguePlayerBuildController, sizeof(kProloguePlayerBuildController),
        reinterpret_cast<void*>(&Detour_PlayerBuildController));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_player_initial_reset, "Player Initial Reset", g_base + kRvaHookPlayerInitialReset,
        kProloguePlayerInitialReset, sizeof(kProloguePlayerInitialReset),
        reinterpret_cast<void*>(&Detour_PlayerInitialReset));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_player_respawn_actor, "Player Respawn Actor", g_base + kRvaHookPlayerRespawnActor,
        kProloguePlayerRespawnActor, sizeof(kProloguePlayerRespawnActor),
        reinterpret_cast<void*>(&Detour_PlayerRespawnActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_controller_post_command_actor, "Controller Post Command Actor", g_base + kRvaHookControllerPostCommandActor,
        kPrologueControllerPostCommandActor, sizeof(kPrologueControllerPostCommandActor),
        reinterpret_cast<void*>(&Detour_ControllerPostCommandActor));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_player_init_world_lighting, "Player Init World Lighting", g_base + kRvaHookPlayerInitWorldLighting,
        kProloguePlayerInitWorldLighting, sizeof(kProloguePlayerInitWorldLighting),
        reinterpret_cast<void*>(&Detour_WorldAuthorityPlayer));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_stage_camera_world_actor, "Stage Camera World Actor", g_base + kRvaHookStageCameraWorldActor,
        kPrologueStageCameraWorldActor, sizeof(kPrologueStageCameraWorldActor),
        reinterpret_cast<void*>(&Detour_WorldAuthorityPlayer));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_stage_camera_world_participant, "Stage Camera World Participant", g_base + kRvaHookStageCameraWorldParticipant,
        kPrologueStageCameraWorldParticipant, sizeof(kPrologueStageCameraWorldParticipant),
        reinterpret_cast<void*>(&Detour_WorldAuthorityPlayer));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_player_phase_two_controller, "Player Phase Two Controller", g_base + kRvaHookPlayerPhaseTwoController,
        kProloguePlayerPhaseTwoController, sizeof(kProloguePlayerPhaseTwoController),
        reinterpret_cast<void*>(&Detour_LocalController));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_player_cleanup_controller, "Player Cleanup Controller", g_base + kRvaHookPlayerCleanupController,
        kProloguePlayerCleanupController, sizeof(kProloguePlayerCleanupController),
        reinterpret_cast<void*>(&Detour_LocalController));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_wide_range_recipient_controller, "Wide Range Recipient Controller", g_base + kRvaHookWideRangeRecipientController,
        kPrologueWideRangeRecipientController, sizeof(kPrologueWideRangeRecipientController),
        reinterpret_cast<void*>(&Detour_LocalController));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_player_death_controller, "Player Death Controller", g_base + kRvaHookPlayerDeathController,
        kProloguePlayerDeathController, sizeof(kProloguePlayerDeathController),
        reinterpret_cast<void*>(&Detour_LocalController));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_hud_status_controller, "Hud Status Controller", g_base + kRvaHookHudStatusController,
        kPrologueHudStatusController, sizeof(kPrologueHudStatusController),
        reinterpret_cast<void*>(&Detour_LocalController));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_hud_selection_controller, "Hud Selection Controller", g_base + kRvaHookHudSelectionController,
        kPrologueHudSelectionController, sizeof(kPrologueHudSelectionController),
        reinterpret_cast<void*>(&Detour_LocalController));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_siege_area_commit, "Siege Area Commit", g_base + kRvaHookSiegeAreaCommit,
        kPrologueSiegeAreaCommit, sizeof(kPrologueSiegeAreaCommit),
        reinterpret_cast<void*>(&Detour_SiegeAreaCommit));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_actor_camera_geometry, "Actor Camera Geometry", g_base + kRvaHookActorCameraGeometry,
        kPrologueActorCameraGeometry, sizeof(kPrologueActorCameraGeometry),
        reinterpret_cast<void*>(&Detour_ActorCameraGeometry));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_float_shell_grant, "Float Shell Grant", g_base + kRvaHookFloatShellGrant,
        kPrologueFloatShellGrant, sizeof(kPrologueFloatShellGrant),
        reinterpret_cast<void*>(&Detour_FloatShellGrant));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_renderer_view_controller1b19a30, "Renderer View Controller1B19A30", g_base + kRvaHookRendererViewController1B19A30,
        kPrologueRendererViewController1B19A30, sizeof(kPrologueRendererViewController1B19A30),
        reinterpret_cast<void*>(&Detour_RendererViewController));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_renderer_view_controller1b19b40, "Renderer View Controller1B19B40", g_base + kRvaHookRendererViewController1B19B40,
        kPrologueRendererViewController1B19B40, sizeof(kPrologueRendererViewController1B19B40),
        reinterpret_cast<void*>(&Detour_RendererViewController));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_renderer_view_controller1b19c60, "Renderer View Controller1B19C60", g_base + kRvaHookRendererViewController1B19C60,
        kPrologueRendererViewController1B19C60, sizeof(kPrologueRendererViewController1B19C60),
        reinterpret_cast<void*>(&Detour_RendererViewController));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_renderer_view_controller1b19d00, "Renderer View Controller1B19D00", g_base + kRvaHookRendererViewController1B19D00,
        kPrologueRendererViewController1B19D00, sizeof(kPrologueRendererViewController1B19D00),
        reinterpret_cast<void*>(&Detour_RendererViewController));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_renderer_view_controller1b19da0, "Renderer View Controller1B19DA0", g_base + kRvaHookRendererViewController1B19DA0,
        kPrologueRendererViewController1B19DA0, sizeof(kPrologueRendererViewController1B19DA0),
        reinterpret_cast<void*>(&Detour_RendererViewController));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_quest_exit_receiver1, "Quest Exit Receiver1", g_base + kRvaHookQuestExitReceiver1,
        kPrologueQuestExitReceiver1, sizeof(kPrologueQuestExitReceiver1),
        reinterpret_cast<void*>(&Detour_QuestExitReceiver));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_quest_exit_receiver2, "Quest Exit Receiver2", g_base + kRvaHookQuestExitReceiver2,
        kPrologueQuestExitReceiver2, sizeof(kPrologueQuestExitReceiver2),
        reinterpret_cast<void*>(&Detour_QuestExitReceiver));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_quest_exit_receiver3, "Quest Exit Receiver3", g_base + kRvaHookQuestExitReceiver3,
        kPrologueQuestExitReceiver3, sizeof(kPrologueQuestExitReceiver3),
        reinterpret_cast<void*>(&Detour_QuestExitReceiver));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_quest_exit_receiver4, "Quest Exit Receiver4", g_base + kRvaHookQuestExitReceiver4,
        kPrologueQuestExitReceiver4, sizeof(kPrologueQuestExitReceiver4),
        reinterpret_cast<void*>(&Detour_QuestExitReceiver));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_quest_exit_receiver5, "Quest Exit Receiver5", g_base + kRvaHookQuestExitReceiver5,
        kPrologueQuestExitReceiver5, sizeof(kPrologueQuestExitReceiver5),
        reinterpret_cast<void*>(&Detour_QuestExitReceiver));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_human_unit_phase_two, "Human Unit Phase Two", g_base + kRvaHookHumanUnitPhaseTwo,
        kPrologueHumanUnitPhaseTwo, sizeof(kPrologueHumanUnitPhaseTwo),
        reinterpret_cast<void*>(&Detour_OwnedTick<kRvaHookHumanUnitPhaseTwo, ObjectBoundary::Object>),
        reinterpret_cast<void**>(&g_owned_tick<kRvaHookHumanUnitPhaseTwo>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_human_unit_phase_three, "Human Unit Phase Three", g_base + kRvaHookHumanUnitPhaseThree,
        kPrologueHumanUnitPhaseThree, sizeof(kPrologueHumanUnitPhaseThree),
        reinterpret_cast<void*>(&Detour_OwnedTick<kRvaHookHumanUnitPhaseThree, ObjectBoundary::Object>),
        reinterpret_cast<void**>(&g_owned_tick<kRvaHookHumanUnitPhaseThree>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_shell_phase_two, "Shell Phase Two", g_base + kRvaHookShellPhaseTwo,
        kPrologueShellPhaseTwo, sizeof(kPrologueShellPhaseTwo),
        reinterpret_cast<void*>(&Detour_OwnedTick<kRvaHookShellPhaseTwo, ObjectBoundary::Shell>),
        reinterpret_cast<void**>(&g_owned_tick<kRvaHookShellPhaseTwo>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_shell_phase_three, "Shell Phase Three", g_base + kRvaHookShellPhaseThree,
        kPrologueShellPhaseThree, sizeof(kPrologueShellPhaseThree),
        reinterpret_cast<void*>(&Detour_OwnedTick<kRvaHookShellPhaseThree, ObjectBoundary::Shell>),
        reinterpret_cast<void**>(&g_owned_tick<kRvaHookShellPhaseThree>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_main_weapon_init, "Main Weapon Init", g_base + kRvaHookMainWeaponInit,
        kPrologueMainWeaponInit, sizeof(kPrologueMainWeaponInit),
        reinterpret_cast<void*>(&Detour_OwnedTick<kRvaHookMainWeaponInit, ObjectBoundary::WeaponInit>),
        reinterpret_cast<void**>(&g_owned_tick<kRvaHookMainWeaponInit>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_bow_weapon_init, "Bow Weapon Init", g_base + kRvaHookBowWeaponInit,
        kPrologueBowWeaponInit, sizeof(kPrologueBowWeaponInit),
        reinterpret_cast<void*>(&Detour_OwnedTick<kRvaHookBowWeaponInit, ObjectBoundary::WeaponInit>),
        reinterpret_cast<void**>(&g_owned_tick<kRvaHookBowWeaponInit>), 13U);
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_bowgun_weapon_init, "Bowgun Weapon Init", g_base + kRvaHookBowgunWeaponInit,
        kPrologueBowgunWeaponInit, sizeof(kPrologueBowgunWeaponInit),
        reinterpret_cast<void*>(&Detour_OwnedTick<kRvaHookBowgunWeaponInit, ObjectBoundary::WeaponInit>),
        reinterpret_cast<void**>(&g_owned_tick<kRvaHookBowgunWeaponInit>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hunting_horn_late_move, "Hunting Horn Late Move", g_base + kRvaHookHuntingHornLateMove,
        kPrologueHuntingHornLateMove, sizeof(kPrologueHuntingHornLateMove),
        reinterpret_cast<void*>(&Detour_OwnedTick<kRvaHookHuntingHornLateMove, ObjectBoundary::Object>),
        reinterpret_cast<void**>(&g_owned_tick<kRvaHookHuntingHornLateMove>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_gunlance_shell_phase_two, "Gunlance Shell Phase Two", g_base + kRvaHookGunlanceShellPhaseTwo,
        kPrologueGunlanceShellPhaseTwo, sizeof(kPrologueGunlanceShellPhaseTwo),
        reinterpret_cast<void*>(&Detour_OwnedTick<kRvaHookGunlanceShellPhaseTwo, ObjectBoundary::Shell>),
        reinterpret_cast<void**>(&g_owned_tick<kRvaHookGunlanceShellPhaseTwo>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_gunner_shell_phase_two, "Gunner Shell Phase Two", g_base + kRvaHookGunnerShellPhaseTwo,
        kPrologueGunnerShellPhaseTwo, sizeof(kPrologueGunnerShellPhaseTwo),
        reinterpret_cast<void*>(&Detour_OwnedTick<kRvaHookGunnerShellPhaseTwo, ObjectBoundary::Shell>),
        reinterpret_cast<void**>(&g_owned_tick<kRvaHookGunnerShellPhaseTwo>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_wyvernblast_shot_hit, "Wyvernblast Shot Hit", g_base + kRvaHookWyvernblastShotHit,
        kPrologueWyvernblastShotHit, sizeof(kPrologueWyvernblastShotHit),
        reinterpret_cast<void*>(&Detour_ShellCallback<kRvaHookWyvernblastShotHit, void, std::uint32_t, void*, void*>),
        reinterpret_cast<void**>(&g_shell_callback<kRvaHookWyvernblastShotHit, void, std::uint32_t, void*, void*>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_kinsect_marking_hit, "Kinsect Marking Hit", g_base + kRvaHookKinsectMarkingHit,
        kPrologueKinsectMarkingHit, sizeof(kPrologueKinsectMarkingHit),
        reinterpret_cast<void*>(&Detour_ShellCallback<kRvaHookKinsectMarkingHit, std::uint64_t, void*>),
        reinterpret_cast<void**>(&g_shell_callback<kRvaHookKinsectMarkingHit, std::uint64_t, void*>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_capture_net_hit, "Capture Net Hit", g_base + kRvaHookCaptureNetHit,
        kPrologueCaptureNetHit, sizeof(kPrologueCaptureNetHit),
        reinterpret_cast<void*>(&Detour_ShellCallback<kRvaHookCaptureNetHit, std::uint64_t, void*>),
        reinterpret_cast<void**>(&g_shell_callback<kRvaHookCaptureNetHit, std::uint64_t, void*>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_arrow_create_hit_shell, "Arrow Create Hit Shell", g_base + kRvaHookArrowCreateHitShell,
        kPrologueArrowCreateHitShell, sizeof(kPrologueArrowCreateHitShell),
        reinterpret_cast<void*>(&Detour_ShellCallback<kRvaHookArrowCreateHitShell, void*, void*, void*>),
        reinterpret_cast<void**>(&g_shell_callback<kRvaHookArrowCreateHitShell, void*, void*, void*>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_slinger_create_hit_shell, "Slinger Create Hit Shell", g_base + kRvaHookSlingerCreateHitShell,
        kPrologueSlingerCreateHitShell, sizeof(kPrologueSlingerCreateHitShell),
        reinterpret_cast<void*>(&Detour_ShellCallback<kRvaHookSlingerCreateHitShell, void*, void*, void*>),
        reinterpret_cast<void**>(&g_shell_callback<kRvaHookSlingerCreateHitShell, void*, void*, void*>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_slinger_check_hit, "Slinger Check Hit", g_base + kRvaHookSlingerCheckHit,
        kPrologueSlingerCheckHit, sizeof(kPrologueSlingerCheckHit),
        reinterpret_cast<void*>(&Detour_ShellCallback<kRvaHookSlingerCheckHit, std::uint8_t, void*, void*, void*>),
        reinterpret_cast<void**>(&g_shell_callback<kRvaHookSlingerCheckHit, std::uint8_t, void*, void*, void*>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_long_sword_counter_shell_message, "Long Sword Counter Shell Message", g_base + kRvaHookLongSwordCounterShellMessage,
        kPrologueLongSwordCounterShellMessage, sizeof(kPrologueLongSwordCounterShellMessage),
        reinterpret_cast<void*>(&Detour_CollisionMessage<kRvaHookLongSwordCounterShellMessage, ObjectBoundary::ShellSource>),
        reinterpret_cast<void**>(&g_collision_message<kRvaHookLongSwordCounterShellMessage>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_scheduler_player_addon_apply, "Scheduler Player Addon Apply", g_base + kRvaHookSchedulerPlayerAddonApply,
        kPrologueSchedulerPlayerAddonApply, sizeof(kPrologueSchedulerPlayerAddonApply),
        reinterpret_cast<void*>(&Detour_SchedulerPlayerAddonApply),
        reinterpret_cast<void**>(&g_orig_scheduler_player_addon_apply));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_weapon_scene_move, "Weapon Scene Move", g_base + kRvaHookWeaponSceneMove,
        kPrologueWeaponSceneMove, sizeof(kPrologueWeaponSceneMove),
        reinterpret_cast<void*>(&Detour_OwnedTick<kRvaHookWeaponSceneMove, ObjectBoundary::WeaponInit>),
        reinterpret_cast<void**>(&g_owned_tick<kRvaHookWeaponSceneMove>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_heavy_bowgun_move, "Heavy Bowgun Move", g_base + kRvaHookHeavyBowgunMove,
        kPrologueHeavyBowgunMove, sizeof(kPrologueHeavyBowgunMove),
        reinterpret_cast<void*>(&Detour_OwnedTick<kRvaHookHeavyBowgunMove, ObjectBoundary::Object>),
        reinterpret_cast<void**>(&g_owned_tick<kRvaHookHeavyBowgunMove>), 14U);
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_light_bowgun_move, "Light Bowgun Move", g_base + kRvaHookLightBowgunMove,
        kPrologueLightBowgunMove, sizeof(kPrologueLightBowgunMove),
        reinterpret_cast<void*>(&Detour_OwnedTick<kRvaHookLightBowgunMove, ObjectBoundary::Object>),
        reinterpret_cast<void**>(&g_owned_tick<kRvaHookLightBowgunMove>), 14U);
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_arrow_hit_reaction, "Arrow Hit Reaction", g_base + kRvaHookArrowHitReaction,
        kPrologueArrowHitReaction, sizeof(kPrologueArrowHitReaction),
        reinterpret_cast<void*>(&Detour_OwnedTick<kRvaHookArrowHitReaction, ObjectBoundary::ShellSchedule>),
        reinterpret_cast<void**>(&g_owned_tick<kRvaHookArrowHitReaction>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_slinger_hit_reaction, "Slinger Hit Reaction", g_base + kRvaHookSlingerHitReaction,
        kPrologueSlingerHitReaction, sizeof(kPrologueSlingerHitReaction),
        reinterpret_cast<void*>(&Detour_OwnedTick<kRvaHookSlingerHitReaction, ObjectBoundary::ShellSchedule>),
        reinterpret_cast<void**>(&g_owned_tick<kRvaHookSlingerHitReaction>), 10U);
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_float_shell_move, "Float Shell Move", g_base + kRvaHookFloatShellMove,
        kPrologueFloatShellMove, sizeof(kPrologueFloatShellMove),
        reinterpret_cast<void*>(&Detour_OwnedTick<kRvaHookFloatShellMove, ObjectBoundary::Shell>),
        reinterpret_cast<void**>(&g_owned_tick<kRvaHookFloatShellMove>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_claw_message, "Claw Message", g_base + kRvaHookClawMessage,
        kPrologueClawMessage, sizeof(kPrologueClawMessage),
        reinterpret_cast<void*>(&Detour_OwnedMessage<kRvaHookClawMessage>),
        reinterpret_cast<void**>(&g_owned_message<kRvaHookClawMessage>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_kinsect_message, "Kinsect Message", g_base + kRvaHookKinsectMessage,
        kPrologueKinsectMessage, sizeof(kPrologueKinsectMessage),
        reinterpret_cast<void*>(&Detour_OwnedMessage<kRvaHookKinsectMessage>),
        reinterpret_cast<void**>(&g_owned_message<kRvaHookKinsectMessage>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_monster_collision_message, "Monster Collision Message", g_base + kRvaHookMonsterCollisionMessage,
        kPrologueMonsterCollisionMessage, sizeof(kPrologueMonsterCollisionMessage),
        reinterpret_cast<void*>(&Detour_CollisionMessage<kRvaHookMonsterCollisionMessage, ObjectBoundary::WorldRecipient>),
        reinterpret_cast<void**>(&g_collision_message<kRvaHookMonsterCollisionMessage>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_gimmick_collision_message, "Gimmick Collision Message", g_base + kRvaHookGimmickCollisionMessage,
        kPrologueGimmickCollisionMessage, sizeof(kPrologueGimmickCollisionMessage),
        reinterpret_cast<void*>(&Detour_CollisionMessage<kRvaHookGimmickCollisionMessage, ObjectBoundary::GimmickRecipient>),
        reinterpret_cast<void**>(&g_collision_message<kRvaHookGimmickCollisionMessage>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_shell_breakable_message, "Shell Breakable Message", g_base + kRvaHookShellBreakableMessage,
        kPrologueShellBreakableMessage, sizeof(kPrologueShellBreakableMessage),
        reinterpret_cast<void*>(&Detour_CollisionMessage<kRvaHookShellBreakableMessage, ObjectBoundary::ShellHit>),
        reinterpret_cast<void**>(&g_collision_message<kRvaHookShellBreakableMessage>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_wind_collision_message, "Wind Collision Message", g_base + kRvaHookWindCollisionMessage,
        kPrologueWindCollisionMessage, sizeof(kPrologueWindCollisionMessage),
        reinterpret_cast<void*>(&Detour_CollisionMessage<kRvaHookWindCollisionMessage, ObjectBoundary::ShellRecipient>),
        reinterpret_cast<void**>(&g_collision_message<kRvaHookWindCollisionMessage>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hot_wind_collision_message, "Hot Wind Collision Message", g_base + kRvaHookHotWindCollisionMessage,
        kPrologueHotWindCollisionMessage, sizeof(kPrologueHotWindCollisionMessage),
        reinterpret_cast<void*>(&Detour_CollisionMessage<kRvaHookHotWindCollisionMessage, ObjectBoundary::ShellRecipient>),
        reinterpret_cast<void**>(&g_collision_message<kRvaHookHotWindCollisionMessage>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hot_wind_laser_message, "Hot Wind Laser Message", g_base + kRvaHookHotWindLaserMessage,
        kPrologueHotWindLaserMessage, sizeof(kPrologueHotWindLaserMessage),
        reinterpret_cast<void*>(&Detour_CollisionMessage<kRvaHookHotWindLaserMessage, ObjectBoundary::ShellRecipient>),
        reinterpret_cast<void**>(&g_collision_message<kRvaHookHotWindLaserMessage>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_dragon_energy_message, "Dragon Energy Message", g_base + kRvaHookDragonEnergyMessage,
        kPrologueDragonEnergyMessage, sizeof(kPrologueDragonEnergyMessage),
        reinterpret_cast<void*>(&Detour_CollisionMessage<kRvaHookDragonEnergyMessage, ObjectBoundary::ShellRecipient>),
        reinterpret_cast<void**>(&g_collision_message<kRvaHookDragonEnergyMessage>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_float_shell_message, "Float Shell Message", g_base + kRvaHookFloatShellMessage,
        kPrologueFloatShellMessage, sizeof(kPrologueFloatShellMessage),
        reinterpret_cast<void*>(&Detour_CollisionMessage<kRvaHookFloatShellMessage, ObjectBoundary::ShellSource>),
        reinterpret_cast<void**>(&g_collision_message<kRvaHookFloatShellMessage>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_monster_hit_counter, "Monster Hit Counter", g_base + kRvaHookMonsterHitCounter,
        kPrologueMonsterHitCounter, sizeof(kPrologueMonsterHitCounter),
        reinterpret_cast<void*>(&Detour_HitEffect<kRvaHookMonsterHitCounter>),
        reinterpret_cast<void**>(&g_hit_effect<kRvaHookMonsterHitCounter>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_monster_hit_reaction, "Monster Hit Reaction", g_base + kRvaHookMonsterHitReaction,
        kPrologueMonsterHitReaction, sizeof(kPrologueMonsterHitReaction),
        reinterpret_cast<void*>(&Detour_HitEffect<kRvaHookMonsterHitReaction>),
        reinterpret_cast<void**>(&g_hit_effect<kRvaHookMonsterHitReaction>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_gunlance_collision_query, "Gunlance Collision Query", g_base + kRvaHookGunlanceCollisionQuery,
        kPrologueGunlanceCollisionQuery, sizeof(kPrologueGunlanceCollisionQuery),
        reinterpret_cast<void*>(&Detour_GunlanceCollisionQuery),
        reinterpret_cast<void**>(&g_orig_gunlance_collision_query));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_gunlance_collision_update, "Gunlance Collision Update", g_base + kRvaHookGunlanceCollisionUpdate,
        kPrologueGunlanceCollisionUpdate, sizeof(kPrologueGunlanceCollisionUpdate),
        reinterpret_cast<void*>(&Detour_GunlanceCollisionUpdate),
        reinterpret_cast<void**>(&g_orig_gunlance_collision_update));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_gunlance_shot_message, "Gunlance Shot Message", g_base + kRvaHookGunlanceShotMessage,
        kPrologueGunlanceShotMessage, sizeof(kPrologueGunlanceShotMessage),
        reinterpret_cast<void*>(&Detour_CollisionMessage<kRvaHookGunlanceShotMessage, ObjectBoundary::ShellSource>),
        reinterpret_cast<void**>(&g_collision_message<kRvaHookGunlanceShotMessage>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_gunlance_stake_spawn, "Gunlance Stake Spawn", g_base + kRvaHookGunlanceStakeSpawn,
        kPrologueGunlanceStakeSpawn, sizeof(kPrologueGunlanceStakeSpawn),
        reinterpret_cast<void*>(&Detour_GunlanceStakeSpawn),
        reinterpret_cast<void**>(&g_orig_gunlance_stake_spawn));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_float_shell_slot_first, "Float Shell Slot First", g_base + kRvaHookFloatShellSlotFirst,
        kPrologueFloatShellSlotFirst, sizeof(kPrologueFloatShellSlotFirst),
        reinterpret_cast<void*>(&Detour_FloatShellPlayerSlot));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_float_shell_slot_second, "Float Shell Slot Second", g_base + kRvaHookFloatShellSlotSecond,
        kPrologueFloatShellSlotSecond, sizeof(kPrologueFloatShellSlotSecond),
        reinterpret_cast<void*>(&Detour_FloatShellPlayerSlot));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uplayer_start_gradual_heal, "uPlayer::startGradualHeal", g_base + kRvaHookUPlayerStartGradualHeal,
        kPrologueUPlayerStartGradualHeal, sizeof(kPrologueUPlayerStartGradualHeal),
        reinterpret_cast<void*>(&Detour_UPlayerStartGradualHeal),
        reinterpret_cast<void**>(&g_orig_uplayer_start_gradual_heal));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uplayer_cancel_gradual_heal, "uPlayer::cancelGradualHeal", g_base + kRvaHookUPlayerCancelGradualHeal,
        kPrologueUPlayerCancelGradualHeal, sizeof(kPrologueUPlayerCancelGradualHeal),
        reinterpret_cast<void*>(&Detour_UPlayerCancelGradualHeal),
        reinterpret_cast<void**>(&g_orig_uplayer_cancel_gradual_heal), 4U);
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_horn_dequeue_songs, "uWp05::dequeueSongs", g_base + kRvaHookHornDequeueSongs,
        kPrologueHornDequeueSongs, sizeof(kPrologueHornDequeueSongs),
        reinterpret_cast<void*>(&Detour_HornDequeueSongs),
        reinterpret_cast<void**>(&g_orig_horn_dequeue_songs));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_horn_recital_self_vfx, "uWp05::recitalSelfVfx", g_base + kRvaHookHornRecitalSelfVfx,
        kPrologueHornRecitalSelfVfx, sizeof(kPrologueHornRecitalSelfVfx),
        reinterpret_cast<void*>(&Detour_HornRecitalSelfVfx));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_arrow_closure_clone, "Arrow Closure Clone", g_base + kRvaHookArrowClosureClone,
        kPrologueArrowClosureClone, sizeof(kPrologueArrowClosureClone),
        reinterpret_cast<void*>(&Detour_ShellClosureClone<kRvaHookArrowClosureClone>),
        reinterpret_cast<void**>(&g_shell_closure_clone<kRvaHookArrowClosureClone>), 3U);
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_slinger_closure_clone, "Slinger Closure Clone", g_base + kRvaHookSlingerClosureClone,
        kPrologueSlingerClosureClone, sizeof(kPrologueSlingerClosureClone),
        reinterpret_cast<void*>(&Detour_ShellClosureClone<kRvaHookSlingerClosureClone>),
        reinterpret_cast<void**>(&g_shell_closure_clone<kRvaHookSlingerClosureClone>), 3U);
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_shell_closure_invoke, "Shell Closure Invoke", g_base + kRvaHookShellClosureInvoke,
        kPrologueShellClosureInvoke, sizeof(kPrologueShellClosureInvoke),
        reinterpret_cast<void*>(&Detour_ShellClosureInvoke),
        reinterpret_cast<void**>(&g_orig_shell_closure_invoke));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_death_end_action, "Death End Action", g_base + kRvaHookDeathEndAction,
        kPrologueDeathEndAction, sizeof(kPrologueDeathEndAction),
        reinterpret_cast<void*>(&Detour_DeathEndAction),
        reinterpret_cast<void**>(&g_orig_death_end_action));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_companion_dismiss_action, "Companion Dismiss Action", g_base + kRvaHookCompanionDismissAction,
        kPrologueCompanionDismissAction, sizeof(kPrologueCompanionDismissAction),
        reinterpret_cast<void*>(&Detour_ActorAction<std::uint8_t, kRvaHookCompanionDismissAction>),
        reinterpret_cast<void**>(&g_actor_action<std::uint8_t, kRvaHookCompanionDismissAction>), 14U);
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_companion_exit_action, "Companion Exit Action", g_base + kRvaHookCompanionExitAction,
        kPrologueCompanionExitAction, sizeof(kPrologueCompanionExitAction),
        reinterpret_cast<void*>(&Detour_ActorAction<std::uint8_t, kRvaHookCompanionExitAction>),
        reinterpret_cast<void**>(&g_actor_action<std::uint8_t, kRvaHookCompanionExitAction>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_companion_progress_action, "Companion Progress Action", g_base + kRvaHookCompanionProgressAction,
        kPrologueCompanionProgressAction, sizeof(kPrologueCompanionProgressAction),
        reinterpret_cast<void*>(&Detour_CompanionProgressAction),
        reinterpret_cast<void**>(&g_orig_companion_progress_action), 13U);
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_siege_area_action, "Siege Area Action", g_base + kRvaHookSiegeAreaAction,
        kPrologueSiegeAreaAction, sizeof(kPrologueSiegeAreaAction),
        reinterpret_cast<void*>(&Detour_ActorAction<void, kRvaHookSiegeAreaAction>),
        reinterpret_cast<void**>(&g_actor_action<void, kRvaHookSiegeAreaAction>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_stage_music_action, "Stage Music Action", g_base + kRvaHookStageMusicAction,
        kPrologueStageMusicAction, sizeof(kPrologueStageMusicAction),
        reinterpret_cast<void*>(&Detour_ActorAction<void, kRvaHookStageMusicAction>),
        reinterpret_cast<void**>(&g_actor_action<void, kRvaHookStageMusicAction>));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_actor_cleanup_action, "Actor Cleanup Action", g_base + kRvaHookActorCleanupAction,
        kPrologueActorCleanupAction, sizeof(kPrologueActorCleanupAction),
        reinterpret_cast<void*>(&Detour_ActorCleanupAction),
        reinterpret_cast<void**>(&g_orig_actor_cleanup_action));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_actor_geometry_update, "Actor Geometry Update", g_base + kRvaHookActorGeometryUpdate,
        kPrologueActorGeometryUpdate, sizeof(kPrologueActorGeometryUpdate),
        reinterpret_cast<void*>(&Detour_ActorGeometryUpdate),
        reinterpret_cast<void**>(&g_orig_actor_geometry_update));
    ok = ok && InstallByteCompareHook(
        g_arena, g_hk_death_end_fade_completion, "Death End Fade Completion", g_base + kRvaHookDeathEndFadeCompletion,
        kPrologueDeathEndFadeCompletion, sizeof(kPrologueDeathEndFadeCompletion),
        reinterpret_cast<void*>(&CompareDeathFadeCompletion));
    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_actor_cleanup_scene_flag, "Actor Cleanup Scene Flag", g_base + kRvaHookActorCleanupSceneFlag,
        kPrologueActorCleanupSceneFlag, sizeof(kPrologueActorCleanupSceneFlag),
        reinterpret_cast<void*>(&LoadActorProjectionRax));
    ok = ok && InstallDirectReplaceHook(
        g_hk_scene_set_weapon_mode, "Scene Set Weapon Mode", g_base + kRvaHookSceneSetWeaponMode,
        kPrologueSceneSetWeaponMode, sizeof(kPrologueSceneSetWeaponMode),
        reinterpret_cast<void*>(&Detour_SceneSetWeaponMode));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_scene_update_weapon_mode, "Scene Update Weapon Mode", g_base + kRvaHookSceneUpdateWeaponMode,
        kPrologueSceneUpdateWeaponMode, sizeof(kPrologueSceneUpdateWeaponMode),
        reinterpret_cast<void*>(&Detour_SceneUpdateWeaponMode),
        reinterpret_cast<void**>(&g_orig_scene_update_weapon_mode));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_scene_copy_weapon, "Scene Copy Weapon", g_base + kRvaHookSceneCopyWeapon,
        kPrologueSceneCopyWeapon, sizeof(kPrologueSceneCopyWeapon),
        reinterpret_cast<void*>(&Detour_SceneCopyWeapon),
        reinterpret_cast<void**>(&g_orig_scene_copy_weapon));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_scene_copy_player, "Scene Copy Player", g_base + kRvaHookSceneCopyPlayer,
        kPrologueSceneCopyPlayer, sizeof(kPrologueSceneCopyPlayer),
        reinterpret_cast<void*>(&Detour_SceneCopyPlayer),
        reinterpret_cast<void**>(&g_orig_scene_copy_player));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_scene_copy_player_fields, "Scene Copy Player Fields", g_base + kRvaHookSceneCopyPlayerFields,
        kPrologueSceneCopyPlayerFields, sizeof(kPrologueSceneCopyPlayerFields),
        reinterpret_cast<void*>(&Detour_SceneCopyPlayerFields),
        reinterpret_cast<void**>(&g_orig_scene_copy_player_fields));


    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_sactbtn_move, "sActBtn::move", g_base + kRvaHookSActBtnMove,
        kPrologueSActBtnMove, sizeof(kPrologueSActBtnMove),
        reinterpret_cast<void*>(&Detour_SActBtnMove),
        reinterpret_cast<void**>(&g_orig_sactbtn_move));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_sactbtn_push_candidate, "sActBtn::pushCandidate", g_base + kRvaHookSActBtnPushCandidate,
        kPrologueSActBtnPushCandidate, sizeof(kPrologueSActBtnPushCandidate),
        reinterpret_cast<void*>(&Detour_SActBtnPushCandidate),
        reinterpret_cast<void**>(&g_orig_sactbtn_push_candidate));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_sactbtn_hud_reset, "sActBtnHud::reset", g_base + kRvaHookSActBtnHudReset,
        kPrologueSActBtnHudReset, sizeof(kPrologueSActBtnHudReset),
        reinterpret_cast<void*>(&Detour_SActBtnHudReset),
        reinterpret_cast<void**>(&g_orig_sactbtn_hud_reset));

    ok = ok && InstallDirectReplaceHook(
        g_hk_sactbtn_hud_set_vis, "sActBtnHud::setVis", g_base + kRvaHookSActBtnHudSetVis,
        kPrologueSActBtnHudSetVis, sizeof(kPrologueSActBtnHudSetVis),
        reinterpret_cast<void*>(&Detour_SActBtnHudSetVis));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_smhgui_actbtn_cycle_icon, "sMhGUI::actBtnCycleIcon", g_base + kRvaHookSMhGuiActBtnCycleIcon,
        kPrologueSMhGuiActBtnCycleIcon, sizeof(kPrologueSMhGuiActBtnCycleIcon),
        reinterpret_cast<void*>(&Detour_SMhGuiActBtnCycleIcon),
        reinterpret_cast<void**>(&g_orig_smhgui_actbtn_cycle_icon));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_popup_companion_check, "sOtomo popup companion check", g_base + kRvaHookPopupCompanionCheck,
        kProloguePopupCompanionCheck, sizeof(kProloguePopupCompanionCheck), reinterpret_cast<void*>(&Detour_PopupCompanion));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_popup_companion_use, "sOtomo popup companion target", g_base + kRvaHookPopupCompanionUse,
        kProloguePopupCompanionUse, sizeof(kProloguePopupCompanionUse), reinterpret_cast<void*>(&Detour_PopupCompanion));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_sotomo_actbtn_popup, "sOtomo::showActBtnPopup", g_base + kRvaHookSOtomoActBtnPopup,
        kPrologueSOtomoActBtnPopup, sizeof(kPrologueSOtomoActBtnPopup),
        reinterpret_cast<void*>(&Detour_SOtomoActBtnPopup),
        reinterpret_cast<void**>(&g_orig_sotomo_actbtn_popup));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_splayer_reg_stick_shell, "sPlayer::regStickShell", g_base + kRvaHookSPlayerRegStickShell,
        kPrologueSPlayerRegStickShell, sizeof(kPrologueSPlayerRegStickShell),
        reinterpret_cast<void*>(&Detour_SPlayerRegStickShell),
        reinterpret_cast<void**>(&g_orig_splayer_reg_stick_shell));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_save_set_tutorial_bit, "save::setTutorialBit", g_base + kRvaHookSaveSetTutorialBit,
        kPrologueSaveSetTutorialBit, sizeof(kPrologueSaveSetTutorialBit),
        reinterpret_cast<void*>(&Detour_SaveSetTutorialBit),
        reinterpret_cast<void**>(&g_orig_save_set_tutorial_bit));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_ushell_setbomb_detonate, "uShellPlSetBomb::detonate", g_base + kRvaHookUShellSetBombDetonate,
        kPrologueUShellSetBombDetonate, sizeof(kPrologueUShellSetBombDetonate),
        reinterpret_cast<void*>(&Detour_UShellSetBombDetonate),
        reinterpret_cast<void**>(&g_orig_ushell_setbomb_detonate));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_smhnetwork_dispatch_packet, "sMhNetwork::dispatchPacket", g_base + kRvaHookSMhNetworkDispatchPacket,
        kPrologueSMhNetworkDispatchPacket, sizeof(kPrologueSMhNetworkDispatchPacket),
        reinterpret_cast<void*>(&Detour_SMhNetworkDispatchPacket),
        reinterpret_cast<void**>(&g_orig_smhnetwork_dispatch_packet));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_plmaster_send_item_present_request, "PlMaster::sendItemPresentRequest",
        g_base + kRvaHookPlMasterSendItemPresentRequest,
        kProloguePlMasterSendItemPresentRequest, sizeof(kProloguePlMasterSendItemPresentRequest),
        reinterpret_cast<void*>(&Detour_PlMasterSendItemPresentRequest),
        reinterpret_cast<void**>(&g_orig_plmaster_send_item_present_request));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_plmaster_send_packet, "PlMaster::sendPacket", g_base + kRvaHookPlMasterSendPacket,
        kProloguePlMasterSendPacket, sizeof(kProloguePlMasterSendPacket),
        reinterpret_cast<void*>(&Detour_PlMasterSendPacket),
        reinterpret_cast<void**>(&g_orig_plmaster_send_packet));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_splayer_end_stick_shell, "sPlayer::endStickShell", g_base + kRvaHookSPlayerEndStickShell,
        kPrologueSPlayerEndStickShell, sizeof(kPrologueSPlayerEndStickShell),
        reinterpret_cast<void*>(&Detour_SPlayerEndStickShell),
        reinterpret_cast<void**>(&g_orig_splayer_end_stick_shell));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_pad_raw_down, "sMhPad::rawDown", g_base + kRvaHookPadRawDown,
        kProloguePadRawDown, sizeof(kProloguePadRawDown),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_raw_down)>::Invoke<g_orig_pad_raw_down>),
        reinterpret_cast<void**>(&g_orig_pad_raw_down));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_pad_raw_repeat, "sMhPad::rawRepeat", g_base + kRvaHookPadRawRepeat,
        kProloguePadRawRepeat, sizeof(kProloguePadRawRepeat),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_raw_repeat)>::Invoke<g_orig_pad_raw_repeat>),
        reinterpret_cast<void**>(&g_orig_pad_raw_repeat));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_pad_raw_trigger, "sMhPad::rawTrigger", g_base + kRvaHookPadRawTrigger,
        kProloguePadRawTrigger, sizeof(kProloguePadRawTrigger),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_raw_trigger)>::Invoke<g_orig_pad_raw_trigger>),
        reinterpret_cast<void**>(&g_orig_pad_raw_trigger));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_pad_raw_trigger_only, "sMhPad::rawTriggerWithoutFallback", g_base + kRvaHookPadRawTriggerOnly,
        kProloguePadRawTriggerOnly, sizeof(kProloguePadRawTriggerOnly),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_raw_trigger_only)>::Invoke<g_orig_pad_raw_trigger_only>),
        reinterpret_cast<void**>(&g_orig_pad_raw_trigger_only));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_pad_ui_down, "sMhPad::uiDown", g_base + kRvaHookPadUiDown,
        kProloguePadUiDown, sizeof(kProloguePadUiDown),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_ui_down)>::Invoke<g_orig_pad_ui_down>),
        reinterpret_cast<void**>(&g_orig_pad_ui_down));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_pad_ui_trigger, "sMhPad::uiTrigger", g_base + kRvaHookPadUiTrigger,
        kProloguePadUiTrigger, sizeof(kProloguePadUiTrigger),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_ui_trigger)>::Invoke<g_orig_pad_ui_trigger>),
        reinterpret_cast<void**>(&g_orig_pad_ui_trigger));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_pad_action_down, "sMhPad::actionDown", g_base + kRvaHookPadActionDown,
        kProloguePadActionDown, sizeof(kProloguePadActionDown),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_action_down)>::Invoke<g_orig_pad_action_down>),
        reinterpret_cast<void**>(&g_orig_pad_action_down));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_pad_action_release, "sMhPad::actionRelease", g_base + kRvaHookPadActionRelease,
        kProloguePadActionRelease, sizeof(kProloguePadActionRelease),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_action_release)>::Invoke<g_orig_pad_action_release>),
        reinterpret_cast<void**>(&g_orig_pad_action_release));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_pad_action_repeat, "sMhPad::actionRepeat", g_base + kRvaHookPadActionRepeat,
        kProloguePadActionRepeat, sizeof(kProloguePadActionRepeat),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_action_repeat)>::Invoke<g_orig_pad_action_repeat>),
        reinterpret_cast<void**>(&g_orig_pad_action_repeat));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_pad_action_trigger, "sMhPad::actionTrigger", g_base + kRvaHookPadActionTrigger,
        kProloguePadActionTrigger, sizeof(kProloguePadActionTrigger),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_action_trigger)>::Invoke<g_orig_pad_action_trigger>),
        reinterpret_cast<void**>(&g_orig_pad_action_trigger));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_pad_set_input_mask, "sMhPad::setInputMask", g_base + kRvaHookPadSetInputMask,
        kProloguePadSetInputMask, sizeof(kProloguePadSetInputMask),
        reinterpret_cast<void*>(&Detour_PadSetInputMask),
        reinterpret_cast<void**>(&g_orig_pad_set_input_mask));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_pad_set_ui_mask, "sMhPad::setUiMask", g_base + kRvaHookPadSetUiMask,
        kProloguePadSetUiMask, sizeof(kProloguePadSetUiMask),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_set_ui_mask)>::Invoke<g_orig_pad_set_ui_mask>),
        reinterpret_cast<void**>(&g_orig_pad_set_ui_mask));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_pad_set_repeat, "sMhPad::setRepeat", g_base + kRvaHookPadSetRepeat,
        kProloguePadSetRepeat, sizeof(kProloguePadSetRepeat),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_set_repeat)>::Invoke<g_orig_pad_set_repeat>),
        reinterpret_cast<void**>(&g_orig_pad_set_repeat));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_mouse_action_held, "sMhMouse::actionHeld", g_base + kRvaHookMouseActionHeld,
        kPrologueMouseActionHeld, sizeof(kPrologueMouseActionHeld),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_mouse_action_held)>::Invoke<g_orig_mouse_action_held>),
        reinterpret_cast<void**>(&g_orig_mouse_action_held));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_mouse_raw_action_trigger, "sMhMouse::rawActionTrigger", g_base + kRvaHookMouseRawActionTrigger,
        kPrologueMouseRawActionTrigger, sizeof(kPrologueMouseRawActionTrigger),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_mouse_raw_action_trigger)>::Invoke<g_orig_mouse_raw_action_trigger>),
        reinterpret_cast<void**>(&g_orig_mouse_raw_action_trigger));

    ok = ok && InstallDirectReplaceHook(
        g_hk_kb_action_down, "sMhKb::actionDown", g_base + kRvaHookKbActionDown,
        kPrologueKbActionDown, sizeof(kPrologueKbActionDown),
        reinterpret_cast<void*>(&BankedKbBit<0x13E0U, false>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_kb_action_trigger, "sMhKb::actionTrigger", g_base + kRvaHookKbActionTrigger,
        kPrologueKbActionTrigger, sizeof(kPrologueKbActionTrigger),
        reinterpret_cast<void*>(&BankedKbBit<0x13F0U, false>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_kb_action_release, "sMhKb::actionRelease", g_base + kRvaHookKbActionRelease,
        kPrologueKbActionRelease, sizeof(kPrologueKbActionRelease),
        reinterpret_cast<void*>(&BankedKbBit<0x1400U, false>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_kb_action_repeat, "sMhKb::actionRepeat", g_base + kRvaHookKbActionRepeat,
        kPrologueKbActionRepeat, sizeof(kPrologueKbActionRepeat),
        reinterpret_cast<void*>(&BankedKbBit<0x1410U, false>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_kb_ui_down, "sMhKb::uiDown", g_base + kRvaHookKbUiDown,
        kPrologueKbUiDown, sizeof(kPrologueKbUiDown),
        reinterpret_cast<void*>(&BankedKbBit<0x26C8U, true>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_kb_ui_trigger, "sMhKb::uiTrigger", g_base + kRvaHookKbUiTrigger,
        kPrologueKbUiTrigger, sizeof(kPrologueKbUiTrigger),
        reinterpret_cast<void*>(&BankedKbBit<0x26D0U, true>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_mouse_raw_down, "sMhMouse::rawDown", g_base + kRvaHookMouseRawDown,
        kPrologueMouseRawDown, sizeof(kPrologueMouseRawDown),
        reinterpret_cast<void*>(&BankedMouseMask<0x180U>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_mouse_raw_release, "sMhMouse::rawRelease", g_base + kRvaHookMouseRawRelease,
        kPrologueMouseRawRelease, sizeof(kPrologueMouseRawRelease),
        reinterpret_cast<void*>(&BankedMouseMask<0x18CU>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_mouse_raw_repeat, "sMhMouse::rawRepeat", g_base + kRvaHookMouseRawRepeat,
        kPrologueMouseRawRepeat, sizeof(kPrologueMouseRawRepeat),
        reinterpret_cast<void*>(&BankedMouseMask<0x194U>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_mouse_raw_trigger, "sMhMouse::rawTrigger", g_base + kRvaHookMouseRawTrigger,
        kPrologueMouseRawTrigger, sizeof(kPrologueMouseRawTrigger),
        reinterpret_cast<void*>(&BankedMouseMask<0x188U>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_kb_action_held, "sMhKb::actionHeld", g_base + kRvaHookKbActionHeld,
        kPrologueKbActionHeld, sizeof(kPrologueKbActionHeld),
        reinterpret_cast<void*>(&Detour_KbActionHeld));

    ok = ok && InstallDirectReplaceHook(
        g_hk_kb_raw_action_trigger, "sMhKb::rawActionTrigger", g_base + kRvaHookKbRawActionTrigger,
        kPrologueKbRawActionTrigger, sizeof(kPrologueKbRawActionTrigger),
        reinterpret_cast<void*>(&Detour_KbRawActionTrigger));

    ok = ok && InstallDirectReplaceHook(
        g_hk_mouse_action_down, "sMhMouse::actionDown", g_base + kRvaHookMouseActionDown,
        kPrologueMouseActionDown, sizeof(kPrologueMouseActionDown),
        reinterpret_cast<void*>(&BankedMouseAction<0x180U>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_mouse_action_release, "sMhMouse::actionRelease", g_base + kRvaHookMouseActionRelease,
        kPrologueMouseActionRelease, sizeof(kPrologueMouseActionRelease),
        reinterpret_cast<void*>(&BankedMouseAction<0x18CU>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_mouse_action_repeat, "sMhMouse::actionRepeat", g_base + kRvaHookMouseActionRepeat,
        kPrologueMouseActionRepeat, sizeof(kPrologueMouseActionRepeat),
        reinterpret_cast<void*>(&BankedMouseAction<0x194U>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_mouse_action_trigger, "sMhMouse::actionTrigger", g_base + kRvaHookMouseActionTrigger,
        kPrologueMouseActionTrigger, sizeof(kPrologueMouseActionTrigger),
        reinterpret_cast<void*>(&BankedMouseAction<0x188U>));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_gui_pad_update, "GUI pad update", g_base + kRvaHookGuiPadUpdate,
        kPrologueGuiPadUpdate, sizeof(kPrologueGuiPadUpdate),
        reinterpret_cast<void*>(&OwnedGuiInputCall<decltype(g_orig_gui_pad_update), g_orig_gui_pad_update>),
        reinterpret_cast<void**>(&g_orig_gui_pad_update));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_camera_input_update, "Camera input update", g_base + kRvaHookCameraInputUpdate,
        kPrologueCameraInputUpdate, sizeof(kPrologueCameraInputUpdate),
        reinterpret_cast<void*>(&OwnedGuiInputCall<decltype(g_orig_camera_input_update), g_orig_camera_input_update>),
        reinterpret_cast<void**>(&g_orig_camera_input_update));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_gui_controller_input, "GUI controller input", g_base + kRvaHookGuiControllerInput,
        kPrologueGuiControllerInput, sizeof(kPrologueGuiControllerInput),
        reinterpret_cast<void*>(&OwnedGuiInputCall<decltype(g_orig_gui_controller_input), g_orig_gui_controller_input>),
        reinterpret_cast<void**>(&g_orig_gui_controller_input));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_gui_keyboard_input, "GUI keyboard input", g_base + kRvaHookGuiKeyboardInput,
        kPrologueGuiKeyboardInput, sizeof(kPrologueGuiKeyboardInput),
        reinterpret_cast<void*>(&OwnedGuiInputCall<decltype(g_orig_gui_keyboard_input), g_orig_gui_keyboard_input>),
        reinterpret_cast<void**>(&g_orig_gui_keyboard_input));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_gui_cursor_input, "GUI cursor input", g_base + kRvaHookGuiCursorInput,
        kPrologueGuiCursorInput, sizeof(kPrologueGuiCursorInput),
        reinterpret_cast<void*>(&OwnedGuiInputCall<decltype(g_orig_gui_cursor_input), g_orig_gui_cursor_input>),
        reinterpret_cast<void**>(&g_orig_gui_cursor_input));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_tick_submit_tickets, "sPlayer tick submit tickets", g_base + kRvaHookTickSubmitTickets,
        kPrologueTickSubmitTickets, sizeof(kPrologueTickSubmitTickets),
        reinterpret_cast<void*>(&Detour_TickSubmitTickets));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_pad_left_magnitude, "sMhPad::leftMagnitude", g_base + kRvaHookPadLeftMagnitude,
        kProloguePadLeftMagnitude, sizeof(kProloguePadLeftMagnitude),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_left_magnitude)>::Invoke<g_orig_pad_left_magnitude>),
        reinterpret_cast<void**>(&g_orig_pad_left_magnitude));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_pad_left_x, "sMhPad::leftX", g_base + kRvaHookPadLeftX,
        kProloguePadLeftX, sizeof(kProloguePadLeftX),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_left_x)>::Invoke<g_orig_pad_left_x>),
        reinterpret_cast<void**>(&g_orig_pad_left_x));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_pad_left_y, "sMhPad::leftY", g_base + kRvaHookPadLeftY,
        kProloguePadLeftY, sizeof(kProloguePadLeftY),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_left_y)>::Invoke<g_orig_pad_left_y>),
        reinterpret_cast<void**>(&g_orig_pad_left_y));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_pad_left_trigger, "sMhPad::leftTrigger", g_base + kRvaHookPadLeftTrigger,
        kProloguePadLeftTrigger, sizeof(kProloguePadLeftTrigger),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_left_trigger)>::Invoke<g_orig_pad_left_trigger>),
        reinterpret_cast<void**>(&g_orig_pad_left_trigger));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_pad_right_magnitude, "sMhPad::rightMagnitude", g_base + kRvaHookPadRightMagnitude,
        kProloguePadRightMagnitude, sizeof(kProloguePadRightMagnitude),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_right_magnitude)>::Invoke<g_orig_pad_right_magnitude>),
        reinterpret_cast<void**>(&g_orig_pad_right_magnitude));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_pad_right_x, "sMhPad::rightX", g_base + kRvaHookPadRightX,
        kProloguePadRightX, sizeof(kProloguePadRightX),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_right_x)>::Invoke<g_orig_pad_right_x>),
        reinterpret_cast<void**>(&g_orig_pad_right_x));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_pad_right_y, "sMhPad::rightY", g_base + kRvaHookPadRightY,
        kProloguePadRightY, sizeof(kProloguePadRightY),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_right_y)>::Invoke<g_orig_pad_right_y>),
        reinterpret_cast<void**>(&g_orig_pad_right_y));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_pad_right_trigger, "sMhPad::rightTrigger", g_base + kRvaHookPadRightTrigger,
        kProloguePadRightTrigger, sizeof(kProloguePadRightTrigger),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_right_trigger)>::Invoke<g_orig_pad_right_trigger>),
        reinterpret_cast<void**>(&g_orig_pad_right_trigger));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_pad_raw_down_fallback, "sMhPad::rawDownWithFallback", g_base + kRvaHookPadRawDownFallback,
        kProloguePadRawDownFallback, sizeof(kProloguePadRawDownFallback),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_raw_down_fallback)>::Invoke<g_orig_pad_raw_down_fallback>),
        reinterpret_cast<void**>(&g_orig_pad_raw_down_fallback));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_pad_reset_repeat, "sMhPad::resetRepeat", g_base + kRvaHookPadResetRepeat,
        kProloguePadResetRepeat, sizeof(kProloguePadResetRepeat),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_reset_repeat)>::Invoke<g_orig_pad_reset_repeat>),
        reinterpret_cast<void**>(&g_orig_pad_reset_repeat));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_keyboard_move, "sMhKb::move", g_base + kRvaHookKeyboardMove,
        kPrologueKeyboardMove, sizeof(kPrologueKeyboardMove),
        reinterpret_cast<void*>(&Detour_KeyboardMove),
        reinterpret_cast<void**>(&g_orig_keyboard_move));

    ok = ok && InstallDirectReplaceHook(
        g_hk_pad_action_held, "sMhPad::actionHeld", g_base + kRvaHookPadActionHeld,
        kProloguePadActionHeld, sizeof(kProloguePadActionHeld),
        reinterpret_cast<void*>(&Detour_PadActionHeld));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_save_serialize_slot, "cUserData::serializeSlot", g_base + kRvaHookSaveSerializeSlot,
        kPrologueSaveSerializeSlot, sizeof(kPrologueSaveSerializeSlot),
        reinterpret_cast<void*>(&Detour_SaveSerializeSlot),
        reinterpret_cast<void**>(&g_orig_save_serialize_slot));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_smhpad_move, "sMhPad::move", g_base + kRvaHookSMhPadMove,
        kPrologueSMhPadMove, sizeof(kPrologueSMhPadMove),
        reinterpret_cast<void*>(&Detour_SMhPadMove),
        reinterpret_cast<void**>(&g_orig_smhpad_move));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_suserdata_pack_slots, "sUserData::packSlots", g_base + kRvaHookSUserDataPackSlots,
        kPrologueSUserDataPackSlots, sizeof(kPrologueSUserDataPackSlots),
        reinterpret_cast<void*>(&Detour_SUserDataPackSlots),
        reinterpret_cast<void**>(&g_orig_suserdata_pack_slots));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_smhpad_rumble_b, "sMhPad::rumbleB", g_base + kRvaHookSMhPadRumbleB,
        kPrologueSMhPadRumbleB, sizeof(kPrologueSMhPadRumbleB),
        reinterpret_cast<void*>(&Detour_SMhPadRumbleB),
        reinterpret_cast<void**>(&g_orig_smhpad_rumble_b));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_smhgui_notify, "sMhGUI::notify", g_base + kRvaHookSMhGuiNotify,
        kPrologueSMhGuiNotify, sizeof(kPrologueSMhGuiNotify),
        reinterpret_cast<void*>(&Detour_SMhGuiNotify),
        reinterpret_cast<void**>(&g_orig_smhgui_notify));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_smhgui_popup, "sMhGUI::popup", g_base + kRvaHookSMhGuiPopup,
        kPrologueSMhGuiPopup, sizeof(kPrologueSMhGuiPopup),
        reinterpret_cast<void*>(&Detour_SMhGuiPopup),
        reinterpret_cast<void**>(&g_orig_smhgui_popup));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_smhgui_popup2, "sMhGUI::popup2", g_base + kRvaHookSMhGuiPopup2,
        kPrologueSMhGuiPopup2, sizeof(kPrologueSMhGuiPopup2),
        reinterpret_cast<void*>(&Detour_SMhGuiPopup2),
        reinterpret_cast<void**>(&g_orig_smhgui_popup2));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_smhgui_item_toast, "sMhGUI::itemToast", g_base + kRvaHookSMhGuiItemToast,
        kPrologueSMhGuiItemToast, sizeof(kPrologueSMhGuiItemToast),
        reinterpret_cast<void*>(&Detour_SMhGuiItemToast),
        reinterpret_cast<void**>(&g_orig_smhgui_item_toast));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_smhgui_open_start_menu, "sMhGUI::openStartMenu", g_base + kRvaHookSMhGuiOpenStartMenu,
        kPrologueSMhGuiOpenStartMenu, sizeof(kPrologueSMhGuiOpenStartMenu),
        reinterpret_cast<void*>(&Detour_SMhGuiOpenStartMenu),
        reinterpret_cast<void**>(&g_orig_smhgui_open_start_menu));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_smhgui_display_popup, "sMhGUI::displayPopup", g_base + kRvaHookSMhGuiDisplayPopup,
        kPrologueSMhGuiDisplayPopup, sizeof(kPrologueSMhGuiDisplayPopup),
        reinterpret_cast<void*>(&Detour_SMhGuiDisplayPopup),
        reinterpret_cast<void**>(&g_orig_smhgui_display_popup));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_sscreenblur_set_a, "sScreenBlur::setA", g_base + kRvaHookSScreenBlurSetA,
        kPrologueSScreenBlurSetA, sizeof(kPrologueSScreenBlurSetA),
        reinterpret_cast<void*>(&Detour_SScreenBlurSetA),
        reinterpret_cast<void**>(&g_orig_sscreenblur_set_a));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_sscreenblur_set_b, "sScreenBlur::setB", g_base + kRvaHookSScreenBlurSetB,
        kPrologueSScreenBlurSetB, sizeof(kPrologueSScreenBlurSetB),
        reinterpret_cast<void*>(&Detour_SScreenBlurSetB),
        reinterpret_cast<void**>(&g_orig_sscreenblur_set_b));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_cfade_start, "cFade::startFade", g_base + kRvaHookCFadeStart,
        kPrologueCFadeStart, sizeof(kPrologueCFadeStart),
        reinterpret_cast<void*>(&Detour_CFadeStart),
        reinterpret_cast<void**>(&g_orig_cfade_start));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_cact_die_update, "cActDie::onUpdate", g_base + kRvaHookCActDieUpdate,
        kPrologueCActDieUpdate, sizeof(kPrologueCActDieUpdate),
        reinterpret_cast<void*>(&Detour_CActDieUpdate),
        reinterpret_cast<void**>(&g_orig_cact_die_update));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_dof_far_output, "DofFar output", g_base + kRvaHookDofFarOutput,
        kPrologueDofFarOutput, sizeof(kPrologueDofFarOutput),
        reinterpret_cast<void*>(&LoadPlayerDofOutput));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_dof_near_output, "DofNear output", g_base + kRvaHookDofNearOutput,
        kPrologueDofNearOutput, sizeof(kPrologueDofNearOutput),
        reinterpret_cast<void*>(&LoadPlayerDofOutput));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_dof_far_scale_output, "DofFarScale output", g_base + kRvaHookDofFarScaleOutput,
        kPrologueDofFarScaleOutput, sizeof(kPrologueDofFarScaleOutput),
        reinterpret_cast<void*>(&LoadPlayerDofOutput));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_dof_near_scale_output, "DofNearScale output", g_base + kRvaHookDofNearScaleOutput,
        kPrologueDofNearScaleOutput, sizeof(kPrologueDofNearScaleOutput),
        reinterpret_cast<void*>(&LoadPlayerDofOutput));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_dof_reset_far_output, "DofResetFar output", g_base + kRvaHookDofResetFarOutput,
        kPrologueDofResetFarOutput, sizeof(kPrologueDofResetFarOutput),
        reinterpret_cast<void*>(&LoadPlayerDofResetStart));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_dof_reset_near_output, "DofResetNear output", g_base + kRvaHookDofResetNearOutput,
        kPrologueDofResetNearOutput, sizeof(kPrologueDofResetNearOutput),
        reinterpret_cast<void*>(&LoadPlayerDofResetOutput));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_dof_reset_far_scale_output, "DofResetFarScale output", g_base + kRvaHookDofResetFarScaleOutput,
        kPrologueDofResetFarScaleOutput, sizeof(kPrologueDofResetFarScaleOutput),
        reinterpret_cast<void*>(&LoadPlayerDofResetOutput));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_dof_reset_near_scale_output, "DofResetNearScale output", g_base + kRvaHookDofResetNearScaleOutput,
        kPrologueDofResetNearScaleOutput, sizeof(kPrologueDofResetNearScaleOutput),
        reinterpret_cast<void*>(&LoadPlayerDofResetOutput));

    ok = ok && InstallByteCompareHook(
        g_arena, g_hk_cact_die_compare_fade, "cActDie fade completion", g_base + kRvaHookCActDieCompareFade,
        kPrologueCActDieCompareFade, sizeof(kPrologueCActDieCompareFade),
        reinterpret_cast<void*>(&CompareDeathFadeCompletion));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_pl_master_pre_move, "PlMaster::preMove", g_base + kRvaHookPlMasterPreMove,
        kProloguePlMasterPreMove, sizeof(kProloguePlMasterPreMove),
        reinterpret_cast<void*>(&Detour_PlMasterPreMove), reinterpret_cast<void**>(&g_orig_pl_master_pre_move));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_player_respawn, "uPlayer::respawn", g_base + kRvaHookPlayerRespawn,
        kProloguePlayerRespawn, sizeof(kProloguePlayerRespawn),
        reinterpret_cast<void*>(&Detour_PlayerRespawn), reinterpret_cast<void**>(&g_orig_player_respawn));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_player_controller_cleanup, "PlMaster::cleanup", g_base + kRvaHookPlayerControllerCleanup,
        kProloguePlayerControllerCleanup, sizeof(kProloguePlayerControllerCleanup),
        reinterpret_cast<void*>(&Detour_PlayerControllerCleanup), reinterpret_cast<void**>(&g_orig_player_controller_cleanup));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_player_render_fade, "preMove render fade reset", g_base + kRvaHookPlayerRenderFade,
        kProloguePlayerRenderFade, sizeof(kProloguePlayerRenderFade),
        reinterpret_cast<void*>(&Detour_PlayerRenderFade));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_copy_hud_notification, "sMhGUI notification closure copy", g_base + kRvaHookCopyHudNotification,
        kPrologueCopyHudNotification, sizeof(kPrologueCopyHudNotification),
        reinterpret_cast<void*>(&Detour_CopyHudNotification));

    ok = ok && InstallDirectReplaceHook(
        g_hk_receive_hud_notification, "sMhGUI notification closure invoke", g_base + kRvaHookReceiveHudNotification,
        kPrologueReceiveHudNotification, sizeof(kPrologueReceiveHudNotification),
        reinterpret_cast<void*>(&Detour_ReceiveHudNotification));

    ok = ok && InstallDirectReplaceHook(
        g_hk_hud_event_code, "sMhGUI::eventCode", g_base + kRvaHookHudEventCode,
        kPrologueHudEventCode, sizeof(kPrologueHudEventCode),
        reinterpret_cast<void*>(&Detour_HudEventCode));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_camera_event_participant, "phase 2 camera event participant", g_base + kRvaHookCameraEventParticipant,
        kPrologueCameraEventParticipant, sizeof(kPrologueCameraEventParticipant),
        reinterpret_cast<void*>(&Detour_CameraEventParticipant));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_respawn_audio_event, "respawn audio event", g_base + kRvaHookRespawnAudioEvent,
        kPrologueRespawnAudioEvent, sizeof(kPrologueRespawnAudioEvent),
        reinterpret_cast<void*>(&Detour_RespawnAudioEvent));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_respawn_audio_transition, "respawn audio transition", g_base + kRvaHookRespawnAudioTransition,
        kPrologueRespawnAudioTransition, sizeof(kPrologueRespawnAudioTransition),
        reinterpret_cast<void*>(&Detour_RespawnAudioTransition));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_pre_move_render_origin, "PreMoveRenderOrigin", g_base + kRvaHookPreMoveRenderOrigin,
        kProloguePreMoveRenderOrigin, sizeof(kProloguePreMoveRenderOrigin),
        reinterpret_cast<void*>(&LoadActorProjectionRcx));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_pre_move_render_position, "PreMoveRenderPosition", g_base + kRvaHookPreMoveRenderPosition,
        kProloguePreMoveRenderPosition, sizeof(kProloguePreMoveRenderPosition),
        reinterpret_cast<void*>(&LoadActorProjectionRcx));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_player_init_light_output, "PlayerInitLightOutput", g_base + kRvaHookPlayerInitLightOutput,
        kProloguePlayerInitLightOutput, sizeof(kProloguePlayerInitLightOutput),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_player_light_output, "PlayerLightOutput", g_base + kRvaHookPlayerLightOutput,
        kProloguePlayerLightOutput, sizeof(kProloguePlayerLightOutput),
        reinterpret_cast<void*>(&LoadActorProjectionRcx));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_player_light_scale_output, "PlayerLightScaleOutput", g_base + kRvaHookPlayerLightScaleOutput,
        kProloguePlayerLightScaleOutput, sizeof(kProloguePlayerLightScaleOutput),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_camera_event_render_output, "CameraEventRenderOutput", g_base + kRvaHookCameraEventRenderOutput,
        kPrologueCameraEventRenderOutput, sizeof(kPrologueCameraEventRenderOutput),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_camera_event_dirty_start, "CameraEventDirtyStart", g_base + kRvaHookCameraEventDirtyStart,
        kPrologueCameraEventDirtyStart, sizeof(kPrologueCameraEventDirtyStart),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_camera_event_dirty_end, "CameraEventDirtyEnd", g_base + kRvaHookCameraEventDirtyEnd,
        kPrologueCameraEventDirtyEnd, sizeof(kPrologueCameraEventDirtyEnd),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_camera_event_transition, "CameraEventTransition", g_base + kRvaHookCameraEventTransition,
        kPrologueCameraEventTransition, sizeof(kPrologueCameraEventTransition),
        reinterpret_cast<void*>(&LoadActorProjectionRcx));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_camera_lens_fallback, "CameraLensFallback", g_base + kRvaHookCameraLensFallback,
        kPrologueCameraLensFallback, sizeof(kPrologueCameraLensFallback),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_camera_lens_active, "CameraLensActive", g_base + kRvaHookCameraLensActive,
        kPrologueCameraLensActive, sizeof(kPrologueCameraLensActive),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_fade_arrival, "FadeArrival", g_base + kRvaHookFadeArrival,
        kPrologueFadeArrival, sizeof(kPrologueFadeArrival),
        reinterpret_cast<void*>(&LoadActorProjectionRcx));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_fade_travel_start, "FadeTravelStart", g_base + kRvaHookFadeTravelStart,
        kPrologueFadeTravelStart, sizeof(kPrologueFadeTravelStart),
        reinterpret_cast<void*>(&LoadActorProjectionRdx));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_fade_travel_restart, "FadeTravelRestart", g_base + kRvaHookFadeTravelRestart,
        kPrologueFadeTravelRestart, sizeof(kPrologueFadeTravelRestart),
        reinterpret_cast<void*>(&LoadActorProjectionRcx));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_fade_farcaster_start, "FadeFarcasterStart", g_base + kRvaHookFadeFarcasterStart,
        kPrologueFadeFarcasterStart, sizeof(kPrologueFadeFarcasterStart),
        reinterpret_cast<void*>(&LoadActorProjectionRcx));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_fade_farcaster_state, "FadeFarcasterState", g_base + kRvaHookFadeFarcasterState,
        kPrologueFadeFarcasterState, sizeof(kPrologueFadeFarcasterState),
        reinterpret_cast<void*>(&LoadActorProjectionRdx));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_fade_event_start, "FadeEventStart", g_base + kRvaHookFadeEventStart,
        kPrologueFadeEventStart, sizeof(kPrologueFadeEventStart),
        reinterpret_cast<void*>(&LoadActorProjectionRcx));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_fade_pre_move, "FadePreMove", g_base + kRvaHookFadePreMove,
        kPrologueFadePreMove, sizeof(kPrologueFadePreMove),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_camera_shake_add, "cCamShakeMgr::add", g_base + kRvaHookCameraShakeAdd,
        kPrologueCameraShakeAdd, sizeof(kPrologueCameraShakeAdd),
        reinterpret_cast<void*>(&Detour_CameraShakeAdd), reinterpret_cast<void**>(&g_orig_camera_shake_add));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_camera_shake_select, "sMhCamera shake output", g_base + kRvaHookCameraShakeSelect,
        kPrologueCameraShakeSelect, sizeof(kPrologueCameraShakeSelect),
        reinterpret_cast<void*>(&Detour_CameraShakeSelect));

    ok = ok && InstallDirectReplaceHook(
        g_hk_current_companion, "sOtomo current companion", g_base + kRvaHookCurrentCompanion,
        kPrologueCurrentCompanion, sizeof(kPrologueCurrentCompanion),
        reinterpret_cast<void*>(&Detour_CurrentCompanion));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_camera_event_companion, "phase 2 camera event companion", g_base + kRvaHookCameraEventCompanion,
        kPrologueCameraEventCompanion, sizeof(kPrologueCameraEventCompanion),
        reinterpret_cast<void*>(&Detour_CameraEventCompanion));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_camera_event_other_companions, "phase 2 camera event companions", g_base + kRvaHookCameraEventOtherCompanions,
        kPrologueCameraEventOtherCompanions, sizeof(kPrologueCameraEventOtherCompanions),
        reinterpret_cast<void*>(&Detour_CameraEventOtherCompanions));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_time_effect_update, "sTime::updateEffectParameters", g_base + kRvaHookTimeEffectUpdate,
        kPrologueTimeEffectUpdate, sizeof(kPrologueTimeEffectUpdate),
        reinterpret_cast<void*>(&Detour_TimeEffectUpdate), reinterpret_cast<void**>(&g_orig_time_effect_update), 15U);

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_time_effect_reset, "PlMaster reset time effects", g_base + kRvaHookTimeEffectReset,
        kPrologueTimeEffectReset, sizeof(kPrologueTimeEffectReset),
        reinterpret_cast<void*>(&Detour_TimeEffectReset));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_time_effects_clear_request, "TimeEffectsClearRequest", g_base + kRvaHookTimeEffectsClearRequest,
        kPrologueTimeEffectsClearRequest, sizeof(kPrologueTimeEffectsClearRequest),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_time_effects_start_request, "TimeEffectsStartRequest", g_base + kRvaHookTimeEffectsStartRequest,
        kPrologueTimeEffectsStartRequest, sizeof(kPrologueTimeEffectsStartRequest),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_time_effects_start_latch, "TimeEffectsStartLatch", g_base + kRvaHookTimeEffectsStartLatch,
        kPrologueTimeEffectsStartLatch, sizeof(kPrologueTimeEffectsStartLatch),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_time_effects_event_request, "TimeEffectsEventRequest", g_base + kRvaHookTimeEffectsEventRequest,
        kPrologueTimeEffectsEventRequest, sizeof(kPrologueTimeEffectsEventRequest),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_time_effects_event_latch, "TimeEffectsEventLatch", g_base + kRvaHookTimeEffectsEventLatch,
        kPrologueTimeEffectsEventLatch, sizeof(kPrologueTimeEffectsEventLatch),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_interpolation_camera_move, "uInterpolationCamera::move", g_base + kRvaHookInterpolationCameraMove,
        kPrologueInterpolationCameraMove, sizeof(kPrologueInterpolationCameraMove),
        reinterpret_cast<void*>(&Detour_InterpolationCameraMove), reinterpret_cast<void**>(&g_orig_interpolation_camera_move));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_player_camera_request, "sMhCamera owned request", g_base + kRvaHookPlayerCameraRequest,
        kProloguePlayerCameraRequest, sizeof(kProloguePlayerCameraRequest),
        reinterpret_cast<void*>(&Detour_PlayerCameraRequest), reinterpret_cast<void**>(&g_orig_player_camera_request));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_wide_range_controller_delivery, "PlMaster native Wide-Range delivery", g_base + kRvaHookWideRangeControllerDelivery,
        kPrologueWideRangeControllerDelivery, sizeof(kPrologueWideRangeControllerDelivery),
        reinterpret_cast<void*>(&Detour_WideRangeControllerDelivery), reinterpret_cast<void**>(&g_orig_wide_range_controller_delivery));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_wide_range_native_target, "Wide-Range target sink", g_base + kRvaHookWideRangeNativeTarget,
        kPrologueWideRangeNativeTarget, sizeof(kPrologueWideRangeNativeTarget),
        reinterpret_cast<void*>(&Detour_WideRangeNativeTarget));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_resolve_player_spawn_position, "reset camp spawn lookup", g_base + kRvaHookResolvePlayerSpawnPosition,
        kPrologueResolvePlayerSpawnPosition, sizeof(kPrologueResolvePlayerSpawnPosition),
        reinterpret_cast<void*>(&Detour_ResolvePlayerSpawnPosition));
    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_ticket_create_info_extras, "Ticket create info extras", g_base + kRvaHookTicketCreateInfoExtras,
        kPrologueTicketCreateInfoExtras, sizeof(kPrologueTicketCreateInfoExtras),
        reinterpret_cast<void*>(&Detour_TicketCreateInfoExtras));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_interpolation_instant_output, "InterpolationInstantOutput", g_base + kRvaHookInterpolationInstantOutput,
        kPrologueInterpolationInstantOutput, sizeof(kPrologueInterpolationInstantOutput),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_interpolation_direct_output, "InterpolationDirectOutput", g_base + kRvaHookInterpolationDirectOutput,
        kPrologueInterpolationDirectOutput, sizeof(kPrologueInterpolationDirectOutput),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_interpolation_start_output, "InterpolationStartOutput", g_base + kRvaHookInterpolationStartOutput,
        kPrologueInterpolationStartOutput, sizeof(kPrologueInterpolationStartOutput),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_interpolation_dirty, "InterpolationDirty", g_base + kRvaHookInterpolationDirty,
        kPrologueInterpolationDirty, sizeof(kPrologueInterpolationDirty),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_interpolation_camera_matrix, "InterpolationCameraMatrix", g_base + kRvaHookInterpolationCameraMatrix,
        kPrologueInterpolationCameraMatrix, sizeof(kPrologueInterpolationCameraMatrix),
        reinterpret_cast<void*>(&LoadActorProjectionRcx));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_interpolation_stop_output, "InterpolationStopOutput", g_base + kRvaHookInterpolationStopOutput,
        kPrologueInterpolationStopOutput, sizeof(kPrologueInterpolationStopOutput),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_interpolation_active_check, "InterpolationActiveCheck", g_base + kRvaHookInterpolationActiveCheck,
        kPrologueInterpolationActiveCheck, sizeof(kPrologueInterpolationActiveCheck),
        reinterpret_cast<void*>(&LoadActorProjectionRcx));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hud_message, "uMhGUI::onMessage", g_base + kRvaHookHudMessage,
        kPrologueHudMessage, sizeof(kPrologueHudMessage),
        reinterpret_cast<void*>(&Detour_HudMessage), reinterpret_cast<void**>(&g_orig_hud_message));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hud_tutorial_message, "uGUIHudTutorial::onMessage", g_base + kRvaHookHudTutorialMessage,
        kPrologueHudTutorialMessage, sizeof(kPrologueHudTutorialMessage),
        reinterpret_cast<void*>(&Detour_HudTutorialMessage), reinterpret_cast<void**>(&g_orig_hud_tutorial_message));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hud_tutorial_parts_message, "uGUIHudTutorialParts::onMessage", g_base + kRvaHookHudTutorialPartsMessage,
        kPrologueHudTutorialPartsMessage, sizeof(kPrologueHudTutorialPartsMessage),
        reinterpret_cast<void*>(&Detour_HudTutorialPartsMessage), reinterpret_cast<void**>(&g_orig_hud_tutorial_parts_message));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_schedule_hud_operation, "sMhGUI::scheduleOperation", g_base + kRvaHookScheduleHudOperation,
        kPrologueScheduleHudOperation, sizeof(kPrologueScheduleHudOperation),
        reinterpret_cast<void*>(&Detour_ScheduleHudOperation), reinterpret_cast<void**>(&g_orig_schedule_hud_operation));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hud_close, "sMhGUI::close", g_base + kRvaHookHudClose,
        kPrologueHudClose, sizeof(kPrologueHudClose),
        reinterpret_cast<void*>(&Detour_HudClose), reinterpret_cast<void**>(&g_orig_hud_close));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_player_source_latch, "uPlayer source latch controller", g_base + kRvaHookPlayerSourceLatch,
        kProloguePlayerSourceLatch, sizeof(kProloguePlayerSourceLatch),
        reinterpret_cast<void*>(&DispatchPlayerSourceLatch));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_player_death, "uPlayer::onDead", g_base + kRvaHookPlayerDeath,
        kProloguePlayerDeath, sizeof(kProloguePlayerDeath),
        reinterpret_cast<void*>(&Detour_PlayerDeath), reinterpret_cast<void**>(&g_orig_player_death), 10U);

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_player_camera_lens, "cPlCameraController lens ratio", g_base + kRvaHookPlayerCameraLens,
        kProloguePlayerCameraLens, sizeof(kProloguePlayerCameraLens),
        reinterpret_cast<void*>(&Detour_PlayerCameraLens), reinterpret_cast<void**>(&g_orig_player_camera_lens));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_stage_phase_owner, "stage camera owner", g_base + kRvaHookStagePhaseOwner,
        kPrologueStagePhaseOwner, sizeof(kPrologueStagePhaseOwner),
        reinterpret_cast<void*>(&Detour_StagePhaseOwner));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_travel_time_effect_reset, "travel stage time effects", g_base + kRvaHookTravelTimeEffectReset,
        kPrologueTravelTimeEffectReset, sizeof(kPrologueTravelTimeEffectReset),
        reinterpret_cast<void*>(&Detour_StageTimeEffects));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_travel_render_fade, "travel render fade reset", g_base + kRvaHookTravelRenderFade,
        kPrologueTravelRenderFade, sizeof(kPrologueTravelRenderFade),
        reinterpret_cast<void*>(&Detour_PlayerRenderFade));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_player_camera_fade_request, "sMhCamera fade request", g_base + kRvaHookPlayerCameraFadeRequest,
        kProloguePlayerCameraFadeRequest, sizeof(kProloguePlayerCameraFadeRequest),
        reinterpret_cast<void*>(&Detour_PlayerCameraFadeRequest), reinterpret_cast<void**>(&g_orig_player_camera_fade_request));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_player_camera_restore_request, "sMhCamera restore request", g_base + kRvaHookPlayerCameraRestoreRequest,
        kProloguePlayerCameraRestoreRequest, sizeof(kProloguePlayerCameraRestoreRequest),
        reinterpret_cast<void*>(&Detour_PlayerCameraRestoreRequest), reinterpret_cast<void**>(&g_orig_player_camera_restore_request));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hud_icon_barter_tick, "HudIconBarterTick", g_base + kRvaHookHudIconBarterTick,
        kPrologueHudIconBarterTick, sizeof(kPrologueHudIconBarterTick),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_icon_barter_tick>), reinterpret_cast<void**>(&g_orig_hud_icon_barter_tick));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hud_photo_input, "HudPhotoInput", g_base + kRvaHookHudPhotoInput,
        kPrologueHudPhotoInput, sizeof(kPrologueHudPhotoInput),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_photo_input>), reinterpret_cast<void**>(&g_orig_hud_photo_input), 12U);

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hud_item_base_tick, "HudItemBaseTick", g_base + kRvaHookHudItemBaseTick,
        kPrologueHudItemBaseTick, sizeof(kPrologueHudItemBaseTick),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_item_base_tick>), reinterpret_cast<void**>(&g_orig_hud_item_base_tick));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hud_tutorial_tick, "HudTutorialTick", g_base + kRvaHookHudTutorialTick,
        kPrologueHudTutorialTick, sizeof(kPrologueHudTutorialTick),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_tutorial_tick>), reinterpret_cast<void**>(&g_orig_hud_tutorial_tick));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hud_tutorial_parts_tick, "HudTutorialPartsTick", g_base + kRvaHookHudTutorialPartsTick,
        kPrologueHudTutorialPartsTick, sizeof(kPrologueHudTutorialPartsTick),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_tutorial_parts_tick>), reinterpret_cast<void**>(&g_orig_hud_tutorial_parts_tick));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hud_character_model, "HudCharacterModel", g_base + kRvaHookHudCharacterModel,
        kPrologueHudCharacterModel, sizeof(kPrologueHudCharacterModel),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_character_model>),
        reinterpret_cast<void**>(&g_orig_hud_character_model), 16U);

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hud_select_window_tick, "HudSelectWindowTick", g_base + kRvaHookHudSelectWindowTick,
        kPrologueHudSelectWindowTick, sizeof(kPrologueHudSelectWindowTick),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_select_window_tick>),
        reinterpret_cast<void**>(&g_orig_hud_select_window_tick));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hud_select_window_load, "HudSelectWindowLoad", g_base + kRvaHookHudSelectWindowLoad,
        kPrologueHudSelectWindowLoad, sizeof(kPrologueHudSelectWindowLoad),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_select_window_load>),
        reinterpret_cast<void**>(&g_orig_hud_select_window_load));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hud_select_window_cleanup, "HudSelectWindowCleanup", g_base + kRvaHookHudSelectWindowCleanup,
        kPrologueHudSelectWindowCleanup, sizeof(kPrologueHudSelectWindowCleanup),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_select_window_cleanup>),
        reinterpret_cast<void**>(&g_orig_hud_select_window_cleanup));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_hud_select_window_cleanup_fade, "HudSelectWindowCleanupFade", g_base + kRvaHookHudSelectWindowCleanupFade,
        kPrologueHudSelectWindowCleanupFade, sizeof(kPrologueHudSelectWindowCleanupFade),
        reinterpret_cast<void*>(&LoadActorProjectionRcx));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_hud_select_window_start_fade, "HudSelectWindowStartFade", g_base + kRvaHookHudSelectWindowStartFade,
        kPrologueHudSelectWindowStartFade, sizeof(kPrologueHudSelectWindowStartFade),
        reinterpret_cast<void*>(&LoadActorProjectionRcx));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_hud_select_window_end_fade, "HudSelectWindowEndFade", g_base + kRvaHookHudSelectWindowEndFade,
        kPrologueHudSelectWindowEndFade, sizeof(kPrologueHudSelectWindowEndFade),
        reinterpret_cast<void*>(&LoadActorProjectionRcx));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hud_select_window_queue, "HudSelectWindowQueue", g_base + kRvaHookHudSelectWindowQueue,
        kPrologueHudSelectWindowQueue, sizeof(kPrologueHudSelectWindowQueue),
        reinterpret_cast<void*>(&Detour_QueueSelectWindow),
        reinterpret_cast<void**>(&g_orig_hud_select_window_queue));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hud_photo_setup, "HudPhotoSetup", g_base + kRvaHookHudPhotoSetup,
        kPrologueHudPhotoSetup, sizeof(kPrologueHudPhotoSetup),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_photo_setup>),
        reinterpret_cast<void**>(&g_orig_hud_photo_setup));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hud_customize_setup, "HudCustomizeSetup", g_base + kRvaHookHudCustomizeSetup,
        kPrologueHudCustomizeSetup, sizeof(kPrologueHudCustomizeSetup),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_customize_setup>),
        reinterpret_cast<void**>(&g_orig_hud_customize_setup));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hud_talk_choice_setup, "HudTalkChoiceSetup", g_base + kRvaHookHudTalkChoiceSetup,
        kPrologueHudTalkChoiceSetup, sizeof(kPrologueHudTalkChoiceSetup),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_talk_choice_setup>),
        reinterpret_cast<void**>(&g_orig_hud_talk_choice_setup));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hud_login_bonus_setup, "HudLoginBonusSetup", g_base + kRvaHookHudLoginBonusSetup,
        kPrologueHudLoginBonusSetup, sizeof(kPrologueHudLoginBonusSetup),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_login_bonus_setup>),
        reinterpret_cast<void**>(&g_orig_hud_login_bonus_setup), 9U);

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hud_start_menu_icon_setup, "HudStartMenuIconSetup", g_base + kRvaHookHudStartMenuIconSetup,
        kPrologueHudStartMenuIconSetup, sizeof(kPrologueHudStartMenuIconSetup),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_start_menu_icon_setup>),
        reinterpret_cast<void**>(&g_orig_hud_start_menu_icon_setup), 13U);

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hud_quest_info_setup, "HudQuestInfoSetup", g_base + kRvaHookHudQuestInfoSetup,
        kPrologueHudQuestInfoSetup, sizeof(kPrologueHudQuestInfoSetup),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_quest_info_setup>),
        reinterpret_cast<void**>(&g_orig_hud_quest_info_setup));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hud_item_base_setup, "HudItemBaseSetup", g_base + kRvaHookHudItemBaseSetup,
        kPrologueHudItemBaseSetup, sizeof(kPrologueHudItemBaseSetup),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_item_base_setup>),
        reinterpret_cast<void**>(&g_orig_hud_item_base_setup), 12U);

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hud_quest_info_tick, "HudQuestInfoTick", g_base + kRvaHookHudQuestInfoTick,
        kPrologueHudQuestInfoTick, sizeof(kPrologueHudQuestInfoTick),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_quest_info_tick>),
        reinterpret_cast<void**>(&g_orig_hud_quest_info_tick), 10U);

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hud_voice_chat_tick, "HudVoiceChatTick", g_base + kRvaHookHudVoiceChatTick,
        kPrologueHudVoiceChatTick, sizeof(kPrologueHudVoiceChatTick),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_voice_chat_tick>), reinterpret_cast<void**>(&g_orig_hud_voice_chat_tick));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hud_radar_tick, "HudRadarTick", g_base + kRvaHookHudRadarTick,
        kPrologueHudRadarTick, sizeof(kPrologueHudRadarTick),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_radar_tick>), reinterpret_cast<void**>(&g_orig_hud_radar_tick));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hud_pop_icon_tick, "HudPopIconTick", g_base + kRvaHookHudPopIconTick,
        kPrologueHudPopIconTick, sizeof(kPrologueHudPopIconTick),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_pop_icon_tick>), reinterpret_cast<void**>(&g_orig_hud_pop_icon_tick));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hud_target_camera_show, "HudTargetCameraShow", g_base + kRvaHookHudTargetCameraShow,
        kPrologueHudTargetCameraShow, sizeof(kPrologueHudTargetCameraShow),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_target_camera_show>), reinterpret_cast<void**>(&g_orig_hud_target_camera_show));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hud_target_camera_update, "HudTargetCameraUpdate", g_base + kRvaHookHudTargetCameraUpdate,
        kPrologueHudTargetCameraUpdate, sizeof(kPrologueHudTargetCameraUpdate),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_target_camera_update>), reinterpret_cast<void**>(&g_orig_hud_target_camera_update));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hud_target_camera_activate, "HudTargetCameraActivate", g_base + kRvaHookHudTargetCameraActivate,
        kPrologueHudTargetCameraActivate, sizeof(kPrologueHudTargetCameraActivate),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_target_camera_activate>), reinterpret_cast<void**>(&g_orig_hud_target_camera_activate));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hud_target_camera_setup, "HudTargetCameraSetup", g_base + kRvaHookHudTargetCameraSetup,
        kPrologueHudTargetCameraSetup, sizeof(kPrologueHudTargetCameraSetup),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_target_camera_setup>), reinterpret_cast<void**>(&g_orig_hud_target_camera_setup));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_hud_tutorial_input, "HudTutorialInput", g_base + kRvaHookHudTutorialInput,
        kPrologueHudTutorialInput, sizeof(kPrologueHudTutorialInput),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_tutorial_input>), reinterpret_cast<void**>(&g_orig_hud_tutorial_input), 16U);

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_player_controller_init, "PlMaster::init", g_base + kRvaHookPlayerControllerInit,
        kProloguePlayerControllerInit, sizeof(kProloguePlayerControllerInit),
        reinterpret_cast<void*>(&Detour_PlayerControllerInit), reinterpret_cast<void**>(&g_orig_player_controller_init));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_player_init_time_effects, "PlMaster init time effects", g_base + kRvaHookPlayerInitTimeEffects,
        kProloguePlayerInitTimeEffects, sizeof(kProloguePlayerInitTimeEffects),
        reinterpret_cast<void*>(&Detour_StageTimeEffects));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_player_init_sound_output, "uPlayer init sound latch", g_base + kRvaHookPlayerInitSoundOutput,
        kProloguePlayerInitSoundOutput, sizeof(kProloguePlayerInitSoundOutput),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_active_camera_for_owner, "sMhCamera effective active camera", g_base + kRvaHookActiveCameraForOwner,
        kPrologueActiveCameraForOwner, sizeof(kPrologueActiveCameraForOwner),
        reinterpret_cast<void*>(&Detour_ActiveCameraForOwner), reinterpret_cast<void**>(&g_orig_active_camera_for_owner), 3U);

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_actor_bgm, "actor action BGM", g_base + kRvaHookActorBgm,
        kPrologueActorBgm, sizeof(kPrologueActorBgm),
        reinterpret_cast<void*>(&Detour_ActorBgm));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_fade_travel_wait, "FadeTravelWait", g_base + kRvaHookFadeTravelWait,
        kPrologueFadeTravelWait, sizeof(kPrologueFadeTravelWait),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_fade_event_phase_first, "FadeEventPhaseFirst", g_base + kRvaHookFadeEventPhaseFirst,
        kPrologueFadeEventPhaseFirst, sizeof(kPrologueFadeEventPhaseFirst),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_fade_event_phase_second, "FadeEventPhaseSecond", g_base + kRvaHookFadeEventPhaseSecond,
        kPrologueFadeEventPhaseSecond, sizeof(kPrologueFadeEventPhaseSecond),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_fade_event_phase_third, "FadeEventPhaseThird", g_base + kRvaHookFadeEventPhaseThird,
        kPrologueFadeEventPhaseThird, sizeof(kPrologueFadeEventPhaseThird),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_fade_event_phase_fourth, "FadeEventPhaseFourth", g_base + kRvaHookFadeEventPhaseFourth,
        kPrologueFadeEventPhaseFourth, sizeof(kPrologueFadeEventPhaseFourth),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_fade_event_enable, "FadeEventEnable", g_base + kRvaHookFadeEventEnable,
        kPrologueFadeEventEnable, sizeof(kPrologueFadeEventEnable),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_fade_event_disable, "FadeEventDisable", g_base + kRvaHookFadeEventDisable,
        kPrologueFadeEventDisable, sizeof(kPrologueFadeEventDisable),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_event_active_camera_output, "event active camera", g_base + kRvaHookEventActiveCameraOutput,
        kPrologueEventActiveCameraOutput, sizeof(kPrologueEventActiveCameraOutput),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_plmaster_post_move, "PlMaster::postMove", g_base + kRvaHookPlMasterPostMove,
        kProloguePlMasterPostMove, sizeof(kProloguePlMasterPostMove),
        reinterpret_cast<void*>(&Detour_PlMasterPostMove), reinterpret_cast<void**>(&g_orig_plmaster_post_move));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_plmaster_command_update, "PlMaster::postCmd command update", g_base + kRvaHookPlMasterCommandUpdate,
        kProloguePlMasterCommandUpdate, sizeof(kProloguePlMasterCommandUpdate),
        reinterpret_cast<void*>(&Detour_PlMasterCommandUpdate));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_plmaster_event_move, "PlMaster::eventDemoMove", g_base + kRvaHookPlMasterEventMove,
        kProloguePlMasterEventMove, sizeof(kProloguePlMasterEventMove),
        reinterpret_cast<void*>(&Detour_PlMasterEventMove), reinterpret_cast<void**>(&g_orig_plmaster_event_move), 10U);

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uplayer_event_move, "uPlayer::eventDemoMove", g_base + kRvaHookUPlayerEventMove,
        kPrologueUPlayerEventMove, sizeof(kPrologueUPlayerEventMove),
        reinterpret_cast<void*>(&Detour_UPlayerEventMove), reinterpret_cast<void**>(&g_orig_uplayer_event_move), 16U);

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_event_render_position, "PlMaster event render position", g_base + kRvaHookEventRenderPosition,
        kPrologueEventRenderPosition, sizeof(kPrologueEventRenderPosition),
        reinterpret_cast<void*>(&LoadPlayerEventRenderOutput));

    ok = ok && InstallPointerLoadHook(
        g_arena, g_hk_event_render_reload, "PlMaster event render reload", g_base + kRvaHookEventRenderReload,
        kPrologueEventRenderReload, sizeof(kPrologueEventRenderReload),
        reinterpret_cast<void*>(&LoadPlayerEventRenderOutput));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_sfade_stop_channel, "sFade::move stop channel", g_base + kRvaHookSFadeStopChannelCall,
        kPrologueSFadeStopChannelCall, sizeof(kPrologueSFadeStopChannelCall),
        reinterpret_cast<void*>(&Detour_SFadeChannel<kRvaFnCFadeStop>));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_sfade_advance_channel, "sFade::move advance channel", g_base + kRvaHookSFadeAdvanceChannelCall,
        kPrologueSFadeAdvanceChannelCall, sizeof(kPrologueSFadeAdvanceChannelCall),
        reinterpret_cast<void*>(&Detour_SFadeChannel<kRvaFnCFadeAdvance>));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uimage_plane_filter_draw, "uImagePlaneFilter::draw", g_base + kRvaHookUImagePlaneFilterDraw,
        kPrologueUImagePlaneFilterDraw, sizeof(kPrologueUImagePlaneFilterDraw),
        reinterpret_cast<void*>(&Detour_UImagePlaneFilterDraw),
        reinterpret_cast<void**>(&g_orig_uimage_plane_filter_draw));

    ok = ok && InstallDrawDispatchHook(
        g_arena, g_hk_cunit_filter_draw_dispatch, "cUnit filter draw dispatch", g_base + kRvaHookCUnitFilterDrawDispatch,
        kPrologueCUnitFilterDrawDispatch, sizeof(kPrologueCUnitFilterDrawDispatch),
        reinterpret_cast<void*>(&DispatchFilterDraw));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_clear_guide_target, "sPlayer::clearGuideTarget", g_base + kRvaHookClearGuideTarget,
        kPrologueClearGuideTarget, sizeof(kPrologueClearGuideTarget),
        reinterpret_cast<void*>(&Detour_ClearGuideTarget),
        reinterpret_cast<void**>(&g_orig_clear_guide_target));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_ugmbattery_move, "uGmBattery::move", g_base + kRvaHookUGmBatteryMove,
        kPrologueUGmBatteryMove, sizeof(kPrologueUGmBatteryMove),
        reinterpret_cast<void*>(&Detour_UGmBatteryMove),
        reinterpret_cast<void**>(&g_orig_ugmbattery_move));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_ugm030_008_on_message, "uGm030_008::onMessage", g_base + kRvaHookUGm030_008OnMessage,
        kPrologueUGm030_008OnMessage, sizeof(kPrologueUGm030_008OnMessage),
        reinterpret_cast<void*>(&DispatchGimmickMessage<g_orig_ugm030_008_on_message, 0xC60U, 0xCE0U>),
        reinterpret_cast<void**>(&g_orig_ugm030_008_on_message));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_ugm030_201_on_message, "uGm030_201::onMessage", g_base + kRvaHookUGm030_201OnMessage,
        kPrologueUGm030_201OnMessage, sizeof(kPrologueUGm030_201OnMessage),
        reinterpret_cast<void*>(&DispatchGimmickMessage<g_orig_ugm030_201_on_message, kOffUGimmickPassiveObj, kOffUGimmickPassiveObj, false>),
        reinterpret_cast<void**>(&g_orig_ugm030_201_on_message));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_ugm034_on_message, "uGm034::onMessage", g_base + kRvaHookUGm034OnMessage,
        kPrologueUGm034OnMessage, sizeof(kPrologueUGm034OnMessage),
        reinterpret_cast<void*>(&DispatchGimmickMessage<g_orig_ugm034_on_message, 0xE30U, 0xDB0U>),
        reinterpret_cast<void**>(&g_orig_ugm034_on_message));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_ugm174_on_message, "uGm174_600/602::onMessage", g_base + kRvaHookUGm174OnMessage,
        kPrologueUGm174OnMessage, sizeof(kPrologueUGm174OnMessage),
        reinterpret_cast<void*>(&DispatchGimmickMessage<g_orig_ugm174_on_message, 0xE30U, 0xDB0U>),
        reinterpret_cast<void**>(&g_orig_ugm174_on_message));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_schat_auto_shoutout, "sChat::autoShoutout", g_base + kRvaHookSChatAutoShoutout,
        kPrologueSChatAutoShoutout, sizeof(kPrologueSChatAutoShoutout),
        reinterpret_cast<void*>(&Detour_SChatAutoShoutout),
        reinterpret_cast<void**>(&g_orig_schat_auto_shoutout));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_schat_show_message, "sChat::showMessage", g_base + kRvaHookSChatShowMessage,
        kPrologueSChatShowMessage, sizeof(kPrologueSChatShowMessage),
        reinterpret_cast<void*>(&Detour_SChatShowMessage),
        reinterpret_cast<void**>(&g_orig_schat_show_message));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_schat_wide_range_msg, "sChat::wideRangeMsg", g_base + kRvaHookSChatWideRangeMsg,
        kPrologueSChatWideRangeMsg, sizeof(kPrologueSChatWideRangeMsg),
        reinterpret_cast<void*>(&Detour_SChatWideRangeMsg),
        reinterpret_cast<void**>(&g_orig_schat_wide_range_msg));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_schat_wishlist_progress, "sChat::wishlistProgress", g_base + kRvaHookSChatWishlistProgress,
        kPrologueSChatWishlistProgress, sizeof(kPrologueSChatWishlistProgress),
        reinterpret_cast<void*>(&Detour_SChatWishlistProgress),
        reinterpret_cast<void**>(&g_orig_schat_wishlist_progress));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_save_unlock_guild_card_bit, "save::unlockGuildCardBit", g_base + kRvaHookSaveUnlockGuildCardBit,
        kPrologueSaveUnlockGuildCardBit, sizeof(kPrologueSaveUnlockGuildCardBit),
        reinterpret_cast<void*>(&Detour_SaveUnlockGuildCardBit),
        reinterpret_cast<void**>(&g_orig_save_unlock_guild_card_bit));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_save_set_progress_bit, "save::setProgressBit", g_base + kRvaHookSaveSetProgressBit,
        kPrologueSaveSetProgressBit, sizeof(kPrologueSaveSetProgressBit),
        reinterpret_cast<void*>(&Detour_SaveSetProgressBit),
        reinterpret_cast<void**>(&g_orig_save_set_progress_bit));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_save_record_item_found, "save::recordItemFound", g_base + kRvaHookSaveRecordItemFound,
        kPrologueSaveRecordItemFound, sizeof(kPrologueSaveRecordItemFound),
        reinterpret_cast<void*>(&Detour_SaveRecordItemFound),
        reinterpret_cast<void**>(&g_orig_save_record_item_found));

    ok = ok && InstallDirectReplaceHook(
        g_hk_squest_inc170_f8, "sQuest::inc170F8", g_base + kRvaHookSQuestInc170F8,
        kPrologueSQuestInc170F8, sizeof(kPrologueSQuestInc170F8),
        reinterpret_cast<void*>(&Detour_SQuestIncrement<0x170F8U>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_squest_inc170_f4, "sQuest::inc170F4", g_base + kRvaHookSQuestInc170F4,
        kPrologueSQuestInc170F4, sizeof(kPrologueSQuestInc170F4),
        reinterpret_cast<void*>(&Detour_SQuestIncrement<0x170F4U>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_squest_inc170_f0, "sQuest::inc170F0", g_base + kRvaHookSQuestInc170F0,
        kPrologueSQuestInc170F0, sizeof(kPrologueSQuestInc170F0),
        reinterpret_cast<void*>(&Detour_SQuestIncrement<0x170F0U>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_squest_inc170_f_c, "sQuest::inc170FC", g_base + kRvaHookSQuestInc170FC,
        kPrologueSQuestInc170FC, sizeof(kPrologueSQuestInc170FC),
        reinterpret_cast<void*>(&Detour_SQuestCombatCooldownStat));

    ok = ok && InstallDirectReplaceHook(
        g_hk_squest_inc170_e_c, "sQuest::inc170EC", g_base + kRvaHookSQuestInc170EC,
        kPrologueSQuestInc170EC, sizeof(kPrologueSQuestInc170EC),
        reinterpret_cast<void*>(&Detour_SQuestIncrement<0x170ECU>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_squest_inc17100, "sQuest::inc17100", g_base + kRvaHookSQuestInc17100,
        kPrologueSQuestInc17100, sizeof(kPrologueSQuestInc17100),
        reinterpret_cast<void*>(&Detour_SQuestIncrement<0x17100U>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_squest_inc170_d_c, "sQuest::inc170DC", g_base + kRvaHookSQuestInc170DC,
        kPrologueSQuestInc170DC, sizeof(kPrologueSQuestInc170DC),
        reinterpret_cast<void*>(&Detour_SQuestIncrement<0x170DCU>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_squest_inc170_e8, "sQuest::inc170E8", g_base + kRvaHookSQuestInc170E8,
        kPrologueSQuestInc170E8, sizeof(kPrologueSQuestInc170E8),
        reinterpret_cast<void*>(&Detour_SQuestIncrement<0x170E8U>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_squest_inc17128, "sQuest::inc17128", g_base + kRvaHookSQuestInc17128,
        kPrologueSQuestInc17128, sizeof(kPrologueSQuestInc17128),
        reinterpret_cast<void*>(&Detour_SQuestIncrementIndexed<0x17128U>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_squest_inc17108, "sQuest::inc17108", g_base + kRvaHookSQuestInc17108,
        kPrologueSQuestInc17108, sizeof(kPrologueSQuestInc17108),
        reinterpret_cast<void*>(&Detour_SQuestIncrementIndexed<0x17108U>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_squest_add_elapsed, "sQuest::addElapsed", g_base + kRvaHookSQuestAddElapsed,
        kPrologueSQuestAddElapsed, sizeof(kPrologueSQuestAddElapsed),
        reinterpret_cast<void*>(&Detour_SQuestAddElapsed));

    ok = ok && InstallDirectReplaceHook(
        g_hk_squest_inc170_b0, "sQuest::inc170B0", g_base + kRvaHookSQuestInc170B0,
        kPrologueSQuestInc170B0, sizeof(kPrologueSQuestInc170B0),
        reinterpret_cast<void*>(&Detour_SQuestIncrementThird));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_squest_publish_stats, "sQuest::publishStats", g_base + kRvaHookSQuestPublishStats,
        kPrologueSQuestPublishStats, sizeof(kPrologueSQuestPublishStats),
        reinterpret_cast<void*>(&Detour_SQuestPublishStats),
        reinterpret_cast<void**>(&g_orig_squest_publish_stats));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_squest_monster_stat1708_c, "sQuest::monsterStat1708C", g_base + kRvaHookSQuestMonsterStat1708C,
        kPrologueSQuestMonsterStat1708C, sizeof(kPrologueSQuestMonsterStat1708C),
        reinterpret_cast<void*>(&Detour_SQuestMonsterStat1708C),
        reinterpret_cast<void**>(&g_orig_squest_monster_stat_1708c));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_squest_monster_stat170_d0, "sQuest::monsterStat170D0", g_base + kRvaHookSQuestMonsterStat170D0,
        kPrologueSQuestMonsterStat170D0, sizeof(kPrologueSQuestMonsterStat170D0),
        reinterpret_cast<void*>(&Detour_SQuestMonsterStat170D0),
        reinterpret_cast<void**>(&g_orig_squest_monster_stat_170d0));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_squest_monster_stat1709_c, "sQuest::monsterStat1709C", g_base + kRvaHookSQuestMonsterStat1709C,
        kPrologueSQuestMonsterStat1709C, sizeof(kPrologueSQuestMonsterStat1709C),
        reinterpret_cast<void*>(&Detour_SQuestMonsterStat1709C),
        reinterpret_cast<void**>(&g_orig_squest_monster_stat_1709c));

    ok = ok && InstallDirectReplaceHook(
        g_hk_squest_inc_item_used, "sQuest::incItemUsed", g_base + kRvaHookSQuestIncItemUsed,
        kPrologueSQuestIncItemUsed, sizeof(kPrologueSQuestIncItemUsed),
        reinterpret_cast<void*>(&Detour_SQuestIncrement<0x17104U>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_squest_inc_stat_by_idx, "sQuest::incStatByIdx", g_base + kRvaHookSQuestIncStatByIdx,
        kPrologueSQuestIncStatByIdx, sizeof(kPrologueSQuestIncStatByIdx),
        reinterpret_cast<void*>(&Detour_SQuestIncStatByIdx));

    ok = ok && InstallDirectReplaceHook(
        g_hk_squest_add_stat_d8, "sQuest::addStatD8", g_base + kRvaHookSQuestAddStatD8,
        kPrologueSQuestAddStatD8, sizeof(kPrologueSQuestAddStatD8),
        reinterpret_cast<void*>(&Detour_SQuestAddStatD8));

    ok = ok && InstallDirectReplaceHook(
        g_hk_squest_record_mount, "sQuest::recordMount", g_base + kRvaHookSQuestRecordMount,
        kPrologueSQuestRecordMount, sizeof(kPrologueSQuestRecordMount),
        reinterpret_cast<void*>(&Detour_SQuestIncrement<0x170ACU>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_squest_inc_stat_e0, "sQuest::incStatE0", g_base + kRvaHookSQuestIncStatE0,
        kPrologueSQuestIncStatE0, sizeof(kPrologueSQuestIncStatE0),
        reinterpret_cast<void*>(&Detour_SQuestIncrement<0x170E0U>));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_yokuryu_warp_on_enter, "cYokuryuWarp::onEnter", g_base + kRvaHookYokuryuWarpOnEnter,
        kPrologueYokuryuWarpOnEnter, sizeof(kPrologueYokuryuWarpOnEnter),
        reinterpret_cast<void*>(&Detour_YokuryuWarpOnEnter),
        reinterpret_cast<void**>(&g_orig_yokuryu_warp_on_enter));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_cmd_ctrl_calc_stick_dir, "cPlayerCommandController::calcStickDir", g_base + kRvaHookCmdCtrlCalcStickDir,
        kPrologueCmdCtrlCalcStickDir, sizeof(kPrologueCmdCtrlCalcStickDir),
        reinterpret_cast<void*>(&Detour_CmdCtrlCalcStickDir),
        reinterpret_cast<void**>(&g_orig_cmd_ctrl_calc_stick_dir));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_modoridama_update, "cActUseItemModoridama::onUpdate", g_base + kRvaHookModoridamaUpdate,
        kPrologueModoridamaUpdate, sizeof(kPrologueModoridamaUpdate),
        reinterpret_cast<void*>(&Detour_ModoridamaUpdate),
        reinterpret_cast<void**>(&g_orig_modoridama_update));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_suserdata_get_save, "sUserData::getSelectedSave", g_base + kRvaHookSUserDataGetSave,
        kPrologueSUserDataGetSave, sizeof(kPrologueSUserDataGetSave),
        reinterpret_cast<void*>(&Detour_SUserDataGetSave),
        reinterpret_cast<void**>(&g_orig_suserdata_get_save));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uaiem_set_target_combat_state, "uAiEm::setTargetCombatState", g_base + kRvaHookUAiEmSetTargetCombatState,
        kPrologueUAiEmSetTargetCombatState, sizeof(kPrologueUAiEmSetTargetCombatState),
        reinterpret_cast<void*>(&Detour_UAiEmSetTargetCombatState),
        reinterpret_cast<void**>(&g_orig_uaiem_set_target_combat_state));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_act_gesture_on_eval, "cActGesture::onEval", g_base + kRvaHookActGestureOnEval,
        kPrologueActGestureOnEval, sizeof(kPrologueActGestureOnEval),
        reinterpret_cast<void*>(&Detour_ActGestureOnEval),
        reinterpret_cast<void**>(&g_orig_act_gesture_on_eval));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_act_pose_on_eval, "cActPose::onEval", g_base + kRvaHookActPoseOnEval,
        kPrologueActPoseOnEval, sizeof(kPrologueActPoseOnEval),
        reinterpret_cast<void*>(&Detour_ActPoseOnEval),
        reinterpret_cast<void**>(&g_orig_act_pose_on_eval));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_ccamshakemgr_stop, "cCamShakeMgr::stop", g_base + kRvaHookCCamShakeMgrStop,
        kPrologueCCamShakeMgrStop, sizeof(kPrologueCCamShakeMgrStop),
        reinterpret_cast<void*>(&Detour_CCamShakeMgrStop),
        reinterpret_cast<void**>(&g_orig_ccamshakemgr_stop));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_plcamctrl_sub99b50, "cPlCameraController::sub99B50", g_base + kRvaHookPlCamCtrlSub99B50,
        kProloguePlCamCtrlSub99B50, sizeof(kProloguePlCamCtrlSub99B50),
        reinterpret_cast<void*>(&Detour_PlCamCtrlSub99B50),
        reinterpret_cast<void**>(&g_orig_plcamctrl_sub99b50));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_plcamctrl_move, "cPlCameraController::move", g_base + kRvaHookPlCamCtrlMove,
        kProloguePlCamCtrlMove, sizeof(kProloguePlCamCtrlMove),
        reinterpret_cast<void*>(&Detour_PlCamCtrlMove),
        reinterpret_cast<void**>(&g_orig_plcamctrl_move));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_plcamctrl_update_auto_target, "cPlCameraController::updateAutoTarget",
        g_base + kRvaHookPlCamCtrlUpdateAutoTarget,
        kProloguePlCamCtrlUpdateAutoTarget, sizeof(kProloguePlCamCtrlUpdateAutoTarget),
        reinterpret_cast<void*>(&Detour_PlCamCtrlUpdateAutoTarget),
        reinterpret_cast<void**>(&g_orig_plcamctrl_update_auto_target));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_plcamctrl_read_mouse_delta, "cPlCameraController::readMouseDelta",
        g_base + kRvaHookPlCamCtrlReadMouseDelta,
        kProloguePlCamCtrlReadMouseDelta, sizeof(kProloguePlCamCtrlReadMouseDelta),
        reinterpret_cast<void*>(&Detour_PlCamCtrlReadMouseDelta),
        reinterpret_cast<void**>(&g_orig_plcamctrl_read_mouse_delta));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_plcamctrl_update_render_dof, "cPlCameraController::updateRenderDof",
        g_base + kRvaHookPlCamCtrlUpdateRenderDof,
        kProloguePlCamCtrlUpdateRenderDof, sizeof(kProloguePlCamCtrlUpdateRenderDof),
        reinterpret_cast<void*>(&Detour_PlCamCtrlUpdateRenderDof),
        reinterpret_cast<void**>(&g_orig_plcamctrl_update_render_dof));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_smhcam_clear_all_shakes, "sMhCamera::clearAllShakes",
        g_base + kRvaHookSMhCamClearAllShakes,
        kPrologueSMhCamClearAllShakes, sizeof(kPrologueSMhCamClearAllShakes),
        reinterpret_cast<void*>(&Detour_SMhCamClearAllShakes),
        reinterpret_cast<void**>(&g_orig_smhcam_clear_all_shakes));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_smhcam_add_shake, "sMhCamera::addShake",
        g_base + kRvaHookSMhCamAddShake,
        kPrologueSMhCamAddShake, sizeof(kPrologueSMhCamAddShake),
        reinterpret_cast<void*>(&Detour_SMhCamAddShake),
        reinterpret_cast<void**>(&g_orig_smhcam_add_shake));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_cpobjcoll_get_coll_node, "cpObjCollision::getCollNode", g_base + kRvaHookCpObjCollGetCollNode,
        kPrologueCpObjCollGetCollNode, sizeof(kPrologueCpObjCollGetCollNode),
        reinterpret_cast<void*>(&Detour_CpObjCollGetCollNode),
        reinterpret_cast<void**>(&g_orig_cpobjcoll_get_coll_node));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_umhcamera_move, "uMhCamera::move",
        g_base + kRvaHookUMhCameraMove,
        kPrologueUMhCameraMove, sizeof(kPrologueUMhCameraMove),
        reinterpret_cast<void*>(&Detour_UMhCameraMove),
        reinterpret_cast<void**>(&g_orig_umhcamera_move));

    ok = ok && InstallDirectReplaceHook(
        g_hk_cmd_rstick_set_kb_axes, "CmdRStick::setKbAxes", g_base + kRvaHookCmdRStickSetKbAxes,
        kPrologueCmdRStickSetKbAxes, sizeof(kPrologueCmdRStickSetKbAxes),
        reinterpret_cast<void*>(&Detour_CmdRStickSetKbAxes));

    ok = ok && InstallDirectReplaceHook(
        g_hk_squest_inc_stat_action, "sQuest::incStatAction", g_base + kRvaHookSQuestIncStatAction,
        kPrologueSQuestIncStatAction, sizeof(kPrologueSQuestIncStatAction),
        reinterpret_cast<void*>(&Detour_SQuestIncrementIndexed<0x17118U>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_smhtelemetry_record, "sMhTelemetry::record", g_base + kRvaHookSMhTelemetryRecord,
        kPrologueSMhTelemetryRecord, sizeof(kPrologueSMhTelemetryRecord),
        reinterpret_cast<void*>(&Detour_SMhTelemetryRecord));

    ok = ok && InstallDirectReplaceHook(
        g_hk_led_record_argument, "sLED::recordArgument", g_base + kRvaHookLedRecordArgument,
        kPrologueLedRecordArgument, sizeof(kPrologueLedRecordArgument),
        reinterpret_cast<void*>(&Detour_LedRecordArgument));
    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_led_submit, "sLED::submit", g_base + kRvaHookLedSubmit,
        kPrologueLedSubmit, sizeof(kPrologueLedSubmit),
        reinterpret_cast<void*>(&Detour_LedSubmit), reinterpret_cast<void**>(&g_orig_led_submit));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_splayer_notify_hit_a, "sPlayer::notifyHitA", g_base + kRvaHookSPlayerNotifyHitA,
        kPrologueSPlayerNotifyHitA, sizeof(kPrologueSPlayerNotifyHitA),
        reinterpret_cast<void*>(&Detour_SPlayerNotifyHitA),
        reinterpret_cast<void**>(&g_orig_splayer_notify_hit_a));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_splayer_notify_hit_b, "sPlayer::notifyHitB", g_base + kRvaHookSPlayerNotifyHitB,
        kPrologueSPlayerNotifyHitB, sizeof(kPrologueSPlayerNotifyHitB),
        reinterpret_cast<void*>(&Detour_SPlayerNotifyHitB),
        reinterpret_cast<void**>(&g_orig_splayer_notify_hit_b));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_squest_add_monster_damage, "sQuest::addMonsterDamage", g_base + kRvaHookSQuestAddMonsterDamage,
        kPrologueSQuestAddMonsterDamage, sizeof(kPrologueSQuestAddMonsterDamage),
        reinterpret_cast<void*>(&Detour_SQuestAddMonsterDamage),
        reinterpret_cast<void**>(&g_orig_squest_add_monster_damage));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uaiem_broadcast_combat_state, "uAiEm::broadcastCombatState",
        g_base + kRvaHookUAiEmBroadcastCombatState,
        kPrologueUAiEmBroadcastCombatState, sizeof(kPrologueUAiEmBroadcastCombatState),
        reinterpret_cast<void*>(&Detour_UAiEmBroadcastCombatState),
        reinterpret_cast<void**>(&g_orig_uaiem_broadcast_combat_state));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uaiem_notify_alert_state, "uAiEm::notifyAlertState",
        g_base + kRvaHookUAiEmNotifyAlertState,
        kPrologueUAiEmNotifyAlertState, sizeof(kPrologueUAiEmNotifyAlertState),
        reinterpret_cast<void*>(&Detour_UAiEmNotifyAlertState),
        reinterpret_cast<void**>(&g_orig_uaiem_notify_alert_state));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_plmaster_phase2_cam_and_filter, "PlMaster::phase2CamAndFilter",
        g_base + kRvaHookPlMasterPhase2CamAndFilter,
        kProloguePlMasterPhase2CamAndFilter, sizeof(kProloguePlMasterPhase2CamAndFilter),
        reinterpret_cast<void*>(&Detour_PlMasterPhase2CamAndFilter),
        reinterpret_cast<void**>(&g_orig_plmaster_phase2_cam_and_filter));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_smhcamera_move, "sMhCamera::move", g_base + kRvaHookSMhCameraMove,
        kPrologueSMhCameraMove, sizeof(kPrologueSMhCameraMove),
        reinterpret_cast<void*>(&Detour_SMhCameraMove),
        reinterpret_cast<void**>(&g_orig_smhcamera_move));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_scamera_draw, "sCamera::draw", g_base + kRvaHookSCameraDraw,
        kPrologueSCameraDraw, sizeof(kPrologueSCameraDraw),
        reinterpret_cast<void*>(&Detour_SCameraDraw),
        reinterpret_cast<void**>(&g_orig_scamera_draw));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_unew_dof_filter_draw, "uNewDofFilter::draw", g_base + kRvaHookUNewDofFilterDraw,
        kPrologueUNewDofFilterDraw, sizeof(kPrologueUNewDofFilterDraw),
        reinterpret_cast<void*>(&Detour_UNewDofFilterDraw),
        reinterpret_cast<void**>(&g_orig_unew_dof_filter_draw));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uradial_blur_filter_draw, "uRadialBlurFilter::draw", g_base + kRvaHookURadialBlurFilterDraw,
        kPrologueURadialBlurFilterDraw, sizeof(kPrologueURadialBlurFilterDraw),
        reinterpret_cast<void*>(&Detour_URadialBlurFilterDraw),
        reinterpret_cast<void**>(&g_orig_uradial_blur_filter_draw));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_udepth_color_filter_draw, "uDepthColorFilter::draw", g_base + kRvaHookUDepthColorFilterDraw,
        kPrologueUDepthColorFilterDraw, sizeof(kPrologueUDepthColorFilterDraw),
        reinterpret_cast<void*>(&Detour_UDepthColorFilterDraw),
        reinterpret_cast<void**>(&g_orig_udepth_color_filter_draw));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_scamera_set_active_cam_raw, "sCamera::setActiveCamRaw",
        g_base + kRvaHookSCameraSetActiveCamRaw,
        kPrologueSCameraSetActiveCamRaw, sizeof(kPrologueSCameraSetActiveCamRaw),
        reinterpret_cast<void*>(&Detour_SCameraSetActiveCamRaw),
        reinterpret_cast<void**>(&g_orig_scamera_set_active_cam_raw));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_smhcamera_blend_to_cam, "sMhCamera::blendToCam",
        g_base + kRvaHookSMhCameraBlendToCam,
        kPrologueSMhCameraBlendToCam, sizeof(kPrologueSMhCameraBlendToCam),
        reinterpret_cast<void*>(&Detour_SMhCameraBlendToCam),
        reinterpret_cast<void**>(&g_orig_smhcamera_blend_to_cam));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_smhcamera_return_to_main, "sMhCamera::returnToMainPlayerCam",
        g_base + kRvaHookSMhCameraReturnToMain,
        kPrologueSMhCameraReturnToMain, sizeof(kPrologueSMhCameraReturnToMain),
        reinterpret_cast<void*>(&Detour_SMhCameraReturnToMain),
        reinterpret_cast<void**>(&g_orig_smhcamera_return_to_main));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_smhcamera_return_to_main_2, "sMhCamera::returnToMainPlayerCam2",
        g_base + kRvaHookSMhCameraReturnToMain2,
        kPrologueSMhCameraReturnToMain2, sizeof(kPrologueSMhCameraReturnToMain2),
        reinterpret_cast<void*>(&Detour_SMhCameraReturnToMain2),
        reinterpret_cast<void**>(&g_orig_smhcamera_return_to_main_2));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_smhcamera_return_to_main_instant, "sMhCamera::returnToMainPlayerCamInstant",
        g_base + kRvaHookSMhCameraReturnToMainInstant,
        kPrologueSMhCameraReturnToMainInstant, sizeof(kPrologueSMhCameraReturnToMainInstant),
        reinterpret_cast<void*>(&Detour_SMhCameraReturnToMainInstant),
        reinterpret_cast<void**>(&g_orig_smhcamera_return_to_main_instant), 10U);

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_plmaster_read_pad, "PlMaster::readPadIntoVPad", g_base + kRvaHookPlMasterReadPad,
        kProloguePlMasterReadPad, sizeof(kProloguePlMasterReadPad),
        reinterpret_cast<void*>(&Detour_PlMasterReadPad),
        reinterpret_cast<void**>(&g_orig_plmaster_read_pad));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_plmaster_update_slinger_aim_flags, "PlMaster::updateSlingerAimFlags",
        g_base + kRvaHookPlMasterUpdateSlingerAimFlags,
        kProloguePlMasterUpdateSlingerAimFlags, sizeof(kProloguePlMasterUpdateSlingerAimFlags),
        reinterpret_cast<void*>(&Detour_PlMasterUpdateSlingerAimFlags),
        reinterpret_cast<void**>(&g_orig_plmaster_update_slinger_aim_flags));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_umhgui_move, "uMhGUI::move", g_base + kRvaHookUMhGuiMove,
        kPrologueUMhGuiMove, sizeof(kPrologueUMhGuiMove),
        reinterpret_cast<void*>(&Detour_UMhGuiMove),
        reinterpret_cast<void**>(&g_orig_umhgui_move));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_umhgui_move_after, "uMhGUI::moveAfter", g_base + kRvaHookUMhGuiMoveAfter,
        kPrologueUMhGuiMoveAfter, sizeof(kPrologueUMhGuiMoveAfter),
        reinterpret_cast<void*>(&Detour_UMhGuiMoveAfter),
        reinterpret_cast<void**>(&g_orig_umhgui_move_after));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_smhgui_process_radial_item, "sMhGUI::processRadialItem", g_base + kRvaHookSMhGuiProcessRadialItem,
        kPrologueSMhGuiProcessRadialItem, sizeof(kPrologueSMhGuiProcessRadialItem),
        reinterpret_cast<void*>(&Detour_SMhGuiProcessRadialItem),
        reinterpret_cast<void**>(&g_orig_smhgui_process_radial_item));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_smhgui_update_item_bar, "sMhGUI::updateItemBar", g_base + kRvaHookSMhGuiUpdateItemBar,
        kPrologueSMhGuiUpdateItemBar, sizeof(kPrologueSMhGuiUpdateItemBar),
        reinterpret_cast<void*>(&Detour_SMhGuiUpdateItemBar),
        reinterpret_cast<void**>(&g_orig_smhgui_update_item_bar));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_status_sidebar_load_start_menu, "uGUIStatusSideBar::loadStartMenuStatus",
        g_base + kRvaHookStatusSideBarLoadStartMenu,
        kPrologueStatusSideBarLoadStartMenu, sizeof(kPrologueStatusSideBarLoadStartMenu),
        reinterpret_cast<void*>(&Detour_StatusSideBarLoadStartMenu),
        reinterpret_cast<void**>(&g_orig_status_sidebar_load_start_menu));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_status_sidebar_refresh, "uGUIStatusSideBar::refreshEquipWork",
        g_base + kRvaHookStatusSideBarRefresh,
        kPrologueStatusSideBarRefresh, sizeof(kPrologueStatusSideBarRefresh),
        reinterpret_cast<void*>(&Detour_StatusSideBarRefresh),
        reinterpret_cast<void**>(&g_orig_status_sidebar_refresh));

    if (ok) {
        BindStatusSideBarOriginals(g_orig_status_sidebar_load_start_menu, g_orig_status_sidebar_refresh);
    }

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_pouch_camp_hud_refresh_fn, "sMhGUI::queuePouchCampHudRefresh",
        g_base + kRvaHookPouchCampHudRefreshFn,
        kProloguePouchCampHudRefreshFn, sizeof(kProloguePouchCampHudRefreshFn),
        reinterpret_cast<void*>(&Detour_PouchCampHudRefreshFn),
        reinterpret_cast<void**>(&g_orig_pouch_camp_hud_refresh_fn));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_apply_pouch_hud_refresh, "sMhGUI::applyPouchHudRefresh",
        g_base + kRvaHookApplyPouchHudRefresh,
        kPrologueApplyPouchHudRefresh, sizeof(kPrologueApplyPouchHudRefresh),
        reinterpret_cast<void*>(&Detour_ApplyPouchHudRefresh),
        reinterpret_cast<void**>(&g_orig_apply_pouch_hud_refresh));

    ok = ok && InstallDirectReplaceHook(
        g_hk_radial_shortcut_refresh, "uGUIRadialShortcut::refreshItemsThunk",
        g_base + kRvaHookRadialShortcutRefresh,
        kPrologueRadialShortcutRefresh, sizeof(kPrologueRadialShortcutRefresh),
        reinterpret_cast<void*>(&Detour_RadialShortcutRefresh));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_splayer_on_net_member_join, "sPlayer::onNetworkMemberJoin",
        g_base + kRvaHookSPlayerOnNetMemberJoin,
        kPrologueSPlayerOnNetMemberJoin, sizeof(kPrologueSPlayerOnNetMemberJoin),
        reinterpret_cast<void*>(&Detour_SPlayerOnNetMemberJoin),
        reinterpret_cast<void**>(&g_orig_splayer_on_net_member_join));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_smhwwise_update_listener, "sMhWwiseManager::updateListener",
        g_base + kRvaHookSMhWwiseUpdateListener,
        kPrologueSMhWwiseUpdateListener, sizeof(kPrologueSMhWwiseUpdateListener),
        reinterpret_cast<void*>(&Detour_SMhWwiseUpdateListener),
        reinterpret_cast<void**>(&g_orig_smhwwise_update_listener));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_swwise_bgm_move, "sWwiseBgmManager::move",
        g_base + kRvaHookSWwiseBgmManagerMove,
        kPrologueSWwiseBgmManagerMove, sizeof(kPrologueSWwiseBgmManagerMove),
        reinterpret_cast<void*>(&Detour_SWwiseBgmManagerMove),
        reinterpret_cast<void**>(&g_orig_swwise_bgm_move));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_swwise_spacial_move, "sWwiseSpacialData::move",
        g_base + kRvaHookSWwiseSpacialDataMove,
        kPrologueSWwiseSpacialDataMove, sizeof(kPrologueSWwiseSpacialDataMove),
        reinterpret_cast<void*>(&Detour_SWwiseSpacialDataMove),
        reinterpret_cast<void**>(&g_orig_swwise_spacial_move));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_ugui_hud_slinger_apply_msg, "uGuiHudSlinger::applyMsg",
        g_base + kRvaHookUGuiHudSlingerApplyMsg,
        kPrologueUGuiHudSlingerApplyMsg, sizeof(kPrologueUGuiHudSlingerApplyMsg),
        reinterpret_cast<void*>(&Detour_UGuiHudSlingerApplyMsg),
        reinterpret_cast<void**>(&g_orig_ugui_hud_slinger_apply_msg));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_scamera_world_to_screen, "sCamera::worldToScreen",
        g_base + kRvaHookSCameraWorldToScreen,
        kPrologueSCameraWorldToScreen, sizeof(kPrologueSCameraWorldToScreen),
        reinterpret_cast<void*>(&Detour_SCameraWorldToScreen),
        reinterpret_cast<void**>(&g_orig_scamera_world_to_screen));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_smhgui_show_pop_icon, "sMhGUI::showPopIcon",
        g_base + kRvaHookSMhGuiShowPopIcon,
        kPrologueSMhGuiShowPopIcon, sizeof(kPrologueSMhGuiShowPopIcon),
        reinterpret_cast<void*>(&Detour_SMhGuiShowPopIcon),
        reinterpret_cast<void**>(&g_orig_smhgui_show_pop_icon));

    ok = ok && InstallDirectReplaceHook(
        g_hk_smhgui_hide_pop_icon, "sMhGUI::hidePopIcon",
        g_base + kRvaHookSMhGuiHidePopIcon,
        kPrologueSMhGuiHidePopIcon, sizeof(kPrologueSMhGuiHidePopIcon),
        reinterpret_cast<void*>(&Detour_SMhGuiHidePopIcon));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_ccamshakemgr_update, "cCamShakeMgr::update",
        g_base + kRvaHookCCamShakeMgrUpdate,
        kPrologueCCamShakeMgrUpdate, sizeof(kPrologueCCamShakeMgrUpdate),
        reinterpret_cast<void*>(&Detour_CCamShakeMgrUpdate),
        reinterpret_cast<void**>(&g_orig_ccamshakemgr_update));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uaiem_calc_search_rate, "uAiEm::calcSearchRate",
        g_base + kRvaHookUAiEmCalcSearchRate,
        kPrologueUAiEmCalcSearchRate, sizeof(kPrologueUAiEmCalcSearchRate),
        reinterpret_cast<void*>(&Detour_UAiEmCalcSearchRate),
        reinterpret_cast<void**>(&g_orig_uaiem_calc_search_rate));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_radial_craft_can_make, "RadialCraftCanMake",
        g_base + kRvaHookRadialCraftCanMake,
        kPrologueRadialCraftCanMake, sizeof(kPrologueRadialCraftCanMake),
        reinterpret_cast<void*>(&Detour_RadialCraftCanMake),
        reinterpret_cast<void**>(&g_orig_radial_craft_can_make));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_radial_craft_setup, "RadialCraftSetup",
        g_base + kRvaHookRadialCraftSetup,
        kPrologueRadialCraftSetup, sizeof(kPrologueRadialCraftSetup),
        reinterpret_cast<void*>(&Detour_RadialCraftSetup),
        reinterpret_cast<void**>(&g_orig_radial_craft_setup));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_radial_craft_run, "RadialCraftRun",
        g_base + kRvaHookRadialCraftRun,
        kPrologueRadialCraftRun, sizeof(kPrologueRadialCraftRun),
        reinterpret_cast<void*>(&Detour_RadialCraftRun),
        reinterpret_cast<void**>(&g_orig_radial_craft_run));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_wide_range_params, "PlMaster::wideRange human delivery", g_base + kRvaHookWideRangeParamsCall,
        kPrologueWideRangeParamsCall, sizeof(kPrologueWideRangeParamsCall),
        reinterpret_cast<void*>(&Detour_WideRangeParamsCall));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_cat_entrust, "PlMaster::catEntrust", g_base + kRvaHookCatEntrust,
        kPrologueCatEntrust, sizeof(kPrologueCatEntrust),
        reinterpret_cast<void*>(&Detour_CatEntrust),
        reinterpret_cast<void**>(&g_orig_cat_entrust));

    ok = ok && InstallDirectReplaceHook(
        g_hk_uaiem_consume, "uAiEm::consumeCombatState", g_base + kRvaHookUAiEmConsumeCombatState,
        kPrologueUAiEmConsumeCombatState, sizeof(kPrologueUAiEmConsumeCombatState),
        reinterpret_cast<void*>(&Detour_UAiEmConsumeCombatState));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uaiem_detach, "uAiEm::detachParent", g_base + kRvaHookUAiEmDetachParent,
        kPrologueUAiEmDetachParent, sizeof(kPrologueUAiEmDetachParent),
        reinterpret_cast<void*>(&Detour_UAiEmDetachParent),
        reinterpret_cast<void**>(&g_orig_uaiem_detach), 14U);

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uaiem_destructor, "uAiEm::~uAiEm", g_base + kRvaHookUAiEmDestructor,
        kPrologueUAiEmDestructor, sizeof(kPrologueUAiEmDestructor),
        reinterpret_cast<void*>(&Detour_UAiEmDestructor),
        reinterpret_cast<void**>(&g_orig_uaiem_destructor));

    ok = ok && InstallRelativeCallHook(
        g_arena, g_hk_combat_state_packet, "uAiEm::broadcastCombatState packet", g_base + kRvaHookCombatStatePacketCall,
        kPrologueCombatStatePacketCall, sizeof(kPrologueCombatStatePacketCall),
        reinterpret_cast<void*>(&Detour_CombatStatePacketCall));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_monster_notice, "uEnemy::monsterNotice", g_base + kRvaHookMonsterNotice,
        kPrologueMonsterNotice, sizeof(kPrologueMonsterNotice),
        reinterpret_cast<void*>(&Detour_MonsterNotice),
        reinterpret_cast<void**>(&g_orig_monster_notice), 5U);

    ok = ok && InstallVirtualCallHook(
        g_arena, g_hk_quest_exit_immediate_return, "sQuest immediate return msg 0x47", g_base + kRvaHookQuestExitImmediateReturnCall,
        kPrologueQuestExitCall, sizeof(kPrologueQuestExitCall),
        reinterpret_cast<void*>(&Detour_QuestExitCall));

    ok = ok && InstallVirtualCallHook(
        g_arena, g_hk_quest_exit_return, "sQuest return msg 0x47", g_base + kRvaHookQuestExitReturnCall,
        kPrologueQuestExitCall, sizeof(kPrologueQuestExitCall),
        reinterpret_cast<void*>(&Detour_QuestExitCall));

    ok = ok && InstallVirtualCallHook(
        g_arena, g_hk_quest_exit_fail, "sQuest fail msg 0x47", g_base + kRvaHookQuestExitFailCall,
        kPrologueQuestExitCall, sizeof(kPrologueQuestExitCall),
        reinterpret_cast<void*>(&Detour_QuestExitCall));

    ok = ok && InstallVirtualCallHook(
        g_arena, g_hk_quest_exit_abandon, "sQuest abandon msg 0x47", g_base + kRvaHookQuestExitAbandonCall,
        kPrologueQuestExitCall, sizeof(kPrologueQuestExitCall),
        reinterpret_cast<void*>(&Detour_QuestExitCall));

    ok = ok && InstallVirtualCallHook(
        g_arena, g_hk_quest_exit_update, "sQuest update msg 0x47", g_base + kRvaHookQuestExitUpdateCall,
        kPrologueQuestExitCall, sizeof(kPrologueQuestExitCall),
        reinterpret_cast<void*>(&Detour_QuestExitCall));

    if (!ok) {
        SetOrigRequestItemFn(nullptr);
        SetOrigRequestGestureFn(nullptr);
        const bool allRestored = RemoveAllHooksInternal();
        if (allRestored && WaitForDetoursToDrain(200U) && ActiveDetourCount() == 0) {
            g_players.ReleaseAllWorkingSaves();
            g_arena.Shutdown();
        }
        return false;
    }

    SetOrigRequestItemFn(g_orig_request_item);
    SetOrigRequestGestureFn(g_orig_request_gesture);
    g_hooks_ok.store(true, std::memory_order_release);
    return true;
}

void UninstallAllHooks() {
    g_hooks_ok.store(false, std::memory_order_release);
    RetirePlayerFade(g_players.Host());
    RetirePlayerPresentation(g_players.Host());
    g_players.ForEachAlly([](LocalPlayerContext& owner) {
        RetirePlayerFade(owner);
        RetirePlayerPresentation(owner);
    });
    const bool allRestored = RemoveAllHooksInternal();
    const bool drained = WaitForDetoursToDrain(200U);
    SetOrigRequestItemFn(nullptr);
    SetOrigRequestGestureFn(nullptr);
    if (allRestored && drained && ActiveDetourCount() == 0) {
        ClearTimeEffectRequests();
        g_orig_splayer_get_main_player = nullptr;
        g_orig_uplayer_on_message = nullptr;
        g_players.ReleaseAllWorkingSaves();
        g_arena.Shutdown();
    } else {
        Logf("[HOOK] Skipped HookArena::Shutdown() (allRestored=%d, active=%d).",
             allRestored ? 1 : 0, static_cast<int>(ActiveDetourCount()));
    }
}

void* GetHostMainPlayer(void* sPl) {
    if (!sPl) return nullptr;
    FnSPlayerGetMainPlayer_t fn = g_orig_splayer_get_main_player;
    if (!fn) {
        fn = EngineFn<FnSPlayerGetMainPlayer_t>(g_base, kRvaHookSPlayerGetMainPlayer);
    }
    return fn(sPl);
}

namespace {

void RebindAudioFocus(void* bgm, void* excludingPl, bool spatial, bool liveFocus) {
    void* targetPl = ResolveViewFocusPlayer(excludingPl, liveFocus);
    void* csMgr = EngineFn<FnCUnitRefGetMgr_t>(g_base, kRvaFnCUnitRefGetMgr)();
    const auto assignUnitRef = EngineFn<FnCUnitRefAssign_t>(g_base, kRvaFnCUnitRefAssign);
    const auto rebindRef = [&](void* obj, std::size_t off, bool onlyIfNonNull) {
        if (!obj) return;
        void* cur = CRefAt<void*>(obj, off);
        const bool retiring = excludingPl && cur == excludingPl;
        const bool needsFocus = targetPl && cur != targetPl && (!onlyIfNonNull || cur);
        if (retiring || needsFocus) {
            assignUnitRef(csMgr, targetPl, static_cast<std::uint8_t*>(obj) + off);
        }
    };

    rebindRef(bgm, kOffSWwiseBgmPlayerRef, false);
    rebindRef(bgm, kOffSWwiseBgmAltPlayerRef, true);
    if (!spatial) return;
    rebindRef(ReadGlobalPtr(g_base, kRvaGlobalSWwiseSpacialData), kOffSWwiseSpacialPlayerRef, false);
    for (std::size_t idx = 0; idx < std::size(g_wwise_zone_units); ++idx) {
        auto& cached = g_wwise_zone_units[idx];
        void* unit = cached.load(std::memory_order_acquire);
        if (!unit) continue;
        if (IsUnitLive(unit) &&
            reinterpret_cast<std::uintptr_t>(CRefAt<void*>(unit, 0U)) - g_base == kWwiseZoneVftRvas[idx]) {
            rebindRef(unit, kOffUWwiseZonePlayerRef, false);
        } else {
            cached.compare_exchange_strong(unit, nullptr, std::memory_order_acq_rel);
        }
    }
}

} // namespace

bool ShouldForceHostFocus() {
    return g_shutting_down.load(std::memory_order_acquire) ||
           GetEventDemoState(g_base) >= 2U || IsQuestExiting(g_base);
}

void SyncAudioFocusPlayer(void* excludingPl) {
    RebindAudioFocus(ReadGlobalPtr(g_base, kRvaGlobalSWwiseBgmManager), excludingPl, true, true);
}

void SnapViewportToHostCamera() {
    auto* system = ReadGlobalPtr(g_base, kRvaGlobalSMhCamera);
    if (!system) return;
    if (auto* hostCamera = GetLiveHostCamera()) {
        auto* interp = CRefAt<std::uint8_t*>(system, kOffSMhCameraInterpCam);
        if (IsUnitLive(interp)) StopCameraInterpolation(interp, true, true);
        g_orig_scamera_set_active_cam_raw(system, 0, hostCamera);
        RefAt<std::uint8_t>(system, kOffSMhCameraVp0ActiveFlag) = 1U;
    }
}

void EnsureAllyCameraColIsolated(LocalPlayerContext& ctx, void* cam) {
    void* objColl = cam ? CRefAt<void*>(cam, kOffUMhCamObjColl) : nullptr;
    if (!objColl || !CRefAt<void*>(objColl, kOffCpObjCollSlot0Res)) return;

    auto& clone = ctx.cam_col;
    if (clone.obj_coll.load(std::memory_order_acquire) != objColl) {
        if (g_shutting_down.load(std::memory_order_acquire)) return;
        clone.obj_coll.store(nullptr, std::memory_order_release);
        std::uint32_t nodeCount = 0U;
        for (std::uint32_t idx = 0; idx < PlayerCamColClone::kMaxNodes; ++idx) {
            clone.orig_geom[idx] = nullptr;
            void* node = g_orig_cpobjcoll_get_coll_node(objColl, 0U, idx);
            void* rGeom = node ? CRefAt<void*>(node, kOffCCollNodeRCollGeom) : nullptr;
            if (!rGeom || !CRefAt<std::uint32_t>(rGeom, kOffRCollGeomCount)) continue;
            auto geoms = CRefAt<void**>(rGeom, kOffRCollGeomData);
            if (!geoms || !geoms[0]) continue;

            clone.orig_node[idx] = node;
            clone.orig_geom[idx] = geoms[0];
            std::memcpy(clone.c_coll_geom[idx], geoms[0], sizeof(clone.c_coll_geom[idx]));
            clone.geom_ptr_slot[idx] = clone.c_coll_geom[idx];
            std::memcpy(clone.r_coll_geom[idx], rGeom, sizeof(clone.r_coll_geom[idx]));
            RefAt<std::uint32_t>(clone.r_coll_geom[idx], kOffRCollGeomCount) = 1U;
            RefAt<void**>(clone.r_coll_geom[idx], kOffRCollGeomData) = &clone.geom_ptr_slot[idx];
            std::memcpy(clone.c_coll_node[idx], node, sizeof(clone.c_coll_node[idx]));
            RefAt<void*>(clone.c_coll_node[idx], kOffCCollNodeRCollGeom) = clone.r_coll_geom[idx];
            nodeCount = idx + 1U;
        }
        clone.node_count = nodeCount;
        clone.patched_node_count = 0U;
        if (!nodeCount) return;
        clone.obj_coll.store(objColl, std::memory_order_release);
    }
    PatchLiveCameraColGeoms(ctx, objColl);
}

void ReleaseAllyCameraCol(LocalPlayerContext& ctx, void* cam) {
    auto& clone = ctx.cam_col;
    void* objColl = clone.obj_coll.exchange(nullptr, std::memory_order_acq_rel);
    if (objColl && IsUnitLive(cam) && CRefAt<void*>(cam, kOffUMhCamObjColl) == objColl) {
        RebindLiveCameraColGeoms(clone, objColl, true);
    }
    clone.node_count = 0U;
    clone.patched_node_count = 0U;
}

void ReleaseGlobalCameraRefs(void* dyingCam) {
    if (!dyingCam) return;
    void* sCam = ReadGlobalPtr(g_base, kRvaGlobalSMhCamera);
    if (!sCam) return;
    auto* interp = static_cast<std::uint8_t*>(CRefAt<void*>(sCam, kOffSMhCameraInterpCam));
    bool detachedInterp = false;
    if (interp && IsUnitLive(interp)) {
        const bool clearFrom = CRefAt<void*>(interp, kOffInterpCamFromRef) == dyingCam;
        const bool clearTo = CRefAt<void*>(interp, kOffInterpCamToRef) == dyingCam;
        if (clearFrom || clearTo) {
            StopCameraInterpolation(interp, clearFrom, clearTo);
            detachedInterp = true;
        }
    }

    auto& active = RefAt<void*>(sCam, kOffSMhCameraActive);
    if (active == dyingCam || (detachedInterp && active == interp)) {
        void* hostCam = GetLiveHostCamera();
        active = hostCam != dyingCam ? hostCam : nullptr;
        if (active) RefAt<std::uint8_t>(sCam, kOffSMhCameraVp0ActiveFlag) = 1U;
    }
}

bool IsHostMainPlayer(void* sPl, const void* pl) {
    if (!sPl || !pl) return false;
    return GetHostMainPlayer(sPl) == pl;
}

bool IsUMhCameraDti(void* cam) {
    if (!cam || !g_base) return false;
    void** vft = CRefAt<void**>(cam, 0U);
    if (!vft || !vft[4]) return false;
    using FnGetDti_t = void*(__fastcall*)(void*);
    void* dti = reinterpret_cast<FnGetDti_t>(vft[4])(cam);
    const void* cameraName = ReadGlobalPtr(g_base, kRvaPtrUMhCameraDtiName);
    if (!cameraName) return false;
    for (int hop = 0; dti && hop < 16; ++hop, dti = CRefAt<void*>(dti, 0x20U)) {
        if (CRefAt<void*>(dti, 0x08U) == cameraName) {
            return true;
        }
    }
    return false;
}


} // namespace mhw_ally
