// ============================================================================
//  World Interaction, Gather, Fishing, Gimmick, Quest & Network Hooks
// ============================================================================

#include "mhw_ally/hooks/hook_groups.h"

#include "mhw_ally/presentation/ally_fade.h"
#include "mhw_ally/presentation/ally_hud.h"
#include "mhw_ally/gameplay/ally_input.h"
#include "mhw_ally/gameplay/ally_interact.h"
#include "mhw_ally/gameplay/ally_fishing.h"
#include "mhw_ally/gameplay/ally_lifecycle.h"
#include "mhw_ally/gameplay/ally_loadout.h"
#include "mhw_ally/gameplay/ally_pouch.h"
#include "mhw_ally/presentation/ally_presentation.h"
#include "mhw_ally/presentation/ally_time.h"
#include "mhw_ally/gameplay/ally_sim.h"
#include "mhw_ally/engine/memory.h"
#include "mhw_ally/core/log.h"
#include "mhw_ally/gameplay/world_delivery.h"
#include "mhw_ally/engine/hooks/camera_render_rvas.h"
#include "mhw_ally/engine/hooks/interact_world_rvas.h"

#include <intrin.h>
#include <cstring>

namespace mhw_ally {

FnRequestGesture_t        g_orig_request_gesture             = nullptr;
FnRequestItem_t           g_orig_request_item                = nullptr;

namespace {

constexpr std::uint8_t kPrologueTicketCreateInfoExtras[5] = {0xE8, 0x66, 0xFB, 0xE5, 0xFF};

constexpr std::uint8_t kProloguePopPickQuestCredit[5] = {0xE8, 0xF4, 0xB1, 0x2D, 0x00};

constexpr std::uint8_t kProloguePopPickPouchFullSwap[5] = {0xE8, 0x6D, 0xBD, 0xFF, 0xFF};

constexpr std::uint8_t kPrologueBountyAdvance[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x6C, 0x24, 0x20, 0x48, 0x89, 0x4C, 0x24, 0x08};

constexpr std::uint8_t kPrologueCarveGuidingLandsLure[5] = {0xE8, 0xA6, 0xB7, 0x84, 0x00};

constexpr std::uint8_t kPrologueNpcServiceUnlockSave[5] = {0xE8, 0x35, 0x2F, 0xBA, 0xFF};

constexpr std::uint8_t kPrologueGimmickCollisionReceiver[5] = {0xE8, 0xAE, 0x56, 0xE4, 0xFF};

constexpr std::uint8_t kPrologueWideRangeItemPrompt[5] = {0xE8, 0x52, 0xEC, 0x89, 0x00};

constexpr std::uint8_t kPrologueWideRangeItemResult[5] = {0xE8, 0x05, 0x20, 0x8A, 0x00};

constexpr std::uint8_t kPrologueWideRangeItemStat[5] = {0xE8, 0x22, 0xA0, 0x99, 0x00};

constexpr std::uint8_t kPrologueTimelineCompanionFlag[5] = {0xE8, 0x22, 0xA1, 0x8D, 0x00};

constexpr std::uint8_t kPrologueWideRangeItemActor[5] = {0xE8, 0x0E, 0xF6, 0x98, 0x00};

constexpr std::uint8_t kPrologueTimelineStageTransaction[5] = {0xE8, 0x8A, 0x8E, 0x8E, 0x00};

constexpr std::uint8_t kPrologueTimelineCompanionEvent[5] = {0xE8, 0x2C, 0x8A, 0x8E, 0x00};

constexpr std::uint8_t kPrologueTimelineCompanionFlags[5] = {0xE8, 0xEB, 0x89, 0x8E, 0x00};

constexpr std::uint8_t kPrologueSiegeAreaRelease[5] = {0xE8, 0x56, 0x47, 0x41, 0x00};

constexpr std::uint8_t kPrologueSiegeAreaEnter[5] = {0xE8, 0x8A, 0x46, 0x41, 0x00};

constexpr std::uint8_t kPrologueStageActorUpdate[5] = {0xE8, 0x27, 0xC6, 0x3F, 0x00};

constexpr std::uint8_t kPrologueSiegeAreaRead[5] = {0xE8, 0x10, 0x7A, 0x3F, 0x00};

constexpr std::uint8_t kPrologueCompanionDismiss[5] = {0xE8, 0x49, 0xCB, 0x3D, 0x00};

constexpr std::uint8_t kPrologueStageAreaRelease[5] = {0xE8, 0xD7, 0xEA, 0x3C, 0x00};

constexpr std::uint8_t kPrologueStageItemAction[5] = {0xE8, 0xF3, 0xE2, 0x3C, 0x00};

constexpr std::uint8_t kPrologueCompanionProgress[5] = {0xE8, 0x1D, 0xBD, 0x3C, 0x00};

constexpr std::uint8_t kPrologueStageQuestFlag[5] = {0xE8, 0x50, 0x05, 0x3B, 0x00};

constexpr std::uint8_t kPrologueCompanionExit[5] = {0xE8, 0x9D, 0xA7, 0x3A, 0x00};

constexpr std::uint8_t kProloguePlayerStageStateActor[5] = {0xE8, 0xDD, 0xCE, 0xAF, 0xFF};

constexpr std::uint8_t kPrologueWideRangeRecipientController[5] = {0xE8, 0xCA, 0xD2, 0x96, 0xFF};

constexpr std::uint8_t kPrologueSiegeAreaCommit[5] = {0xE8, 0x4B, 0x7E, 0x41, 0x00};

constexpr std::uint8_t kPrologueQuestExitReceiver1[5] = {0xE8, 0xBB, 0x41, 0xFD, 0xFF};

constexpr std::uint8_t kPrologueQuestExitReceiver2[5] = {0xE8, 0xB5, 0x1A, 0xFD, 0xFF};

constexpr std::uint8_t kPrologueQuestExitReceiver3[5] = {0xE8, 0xC7, 0x15, 0xFD, 0xFF};

constexpr std::uint8_t kPrologueQuestExitReceiver4[5] = {0xE8, 0x47, 0x07, 0xFD, 0xFF};

constexpr std::uint8_t kPrologueQuestExitReceiver5[5] = {0xE8, 0x84, 0x0E, 0xFE, 0xFF};

constexpr std::uint8_t kPrologueCaptureNetHit[18] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x81, 0xEC, 0x00, 0x01, 0x00, 0x00};

constexpr std::uint8_t kPrologueGimmickCollisionMessage[16] = {0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0xDA, 0x48, 0x8B, 0xF9};

constexpr std::uint8_t kPrologueCompanionDismissAction[18] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x48, 0x8B, 0x49, 0x28, 0xE8, 0x7E, 0x87, 0x4B, 0xFF};

constexpr std::uint8_t kPrologueCompanionExitAction[14] = {0x40, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xF9, 0xBA, 0x5D, 0x00, 0x00, 0x00};

constexpr std::uint8_t kPrologueCompanionProgressAction[17] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x50, 0x48, 0x8B, 0x05, 0x97, 0xAF, 0x89, 0x03};

constexpr std::uint8_t kPrologueSiegeAreaAction[15] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x50};

constexpr std::uint8_t kPrologueCurrentCompanion[14] = {
    0x48, 0x8B, 0x05, 0x31, 0x1D, 0x69, 0x03, 0x80, 0xB8, 0xEA, 0xD2, 0x00,
    0x00, 0x01,
};

constexpr std::uint8_t kPrologueWideRangeControllerDelivery[15] = {
    0x40, 0x53, 0x56, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x40, 0x8B, 0x91, 0xBC,
    0x4F, 0x00, 0x00,
};

constexpr std::uint8_t kPrologueWideRangeNativeTarget[5] = {
    0xE8, 0x69, 0x31, 0xDD, 0x00,
};

constexpr std::uint8_t kPrologueStagePhaseOwner[5] = {
    0xE8, 0xD6, 0xA6, 0x34, 0x00,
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

constexpr std::uint8_t kPrologueUPlayerConsumeItem[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x20, 0x55, 0x48, 0x83, 0xEC, 0x30, 0x8B, 0xEA, 0x48, 0x8B, 0xD9
};

constexpr std::uint8_t kPrologueModifyItemPouch[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18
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

constexpr std::uint8_t kPrologueSPlayerSetAreaSlot[16] = {
    0x45, 0x33, 0xD2, 0x4C, 0x8D, 0x49, 0x50, 0x66, 0x0F, 0x1F, 0x84, 0x00, 0x00, 0x00, 0x00, 0x00
};

constexpr std::uint8_t kPrologueUEnemyLifeRideRequest[16] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x70, 0xF6, 0x42, 0x60, 0x01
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

constexpr std::uint8_t kPrologueCaptureFirstController[5] = {
    0xE8, 0x1B, 0x09, 0x25, 0x00
};

constexpr std::uint8_t kPrologueCaptureSecondController[5] = {
    0xE8, 0x58, 0x05, 0x25, 0x00
};

constexpr std::uint8_t kPrologueNpcModeController[5] = {
    0xE8, 0x4B, 0x29, 0xDE, 0xFF
};

constexpr std::uint8_t kPrologueCompanionViewController[5] = {
    0xE8, 0x24, 0x87, 0xE6, 0xFF
};

constexpr std::uint8_t kPrologueCompanionView[5] = {
    0xE8, 0x31, 0x51, 0x00, 0x00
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

constexpr std::uint8_t kPrologueCanActorCarve[15] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x8D, 0x42, 0xFE, 0x48, 0x8B, 0xD9, 0x83, 0xF8, 0x01
};

constexpr std::uint8_t kPrologueRetireCarveResource[20] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x42, 0x40, 0x48, 0xB9, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00
};

constexpr std::uint8_t kPrologueWorldCampOperation[5] = {
    0xE8, 0xBB, 0x8B, 0x8E, 0x00
};

constexpr std::uint8_t kPrologueSActBtnMove[15] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x18, 0x57, 0x48, 0x81, 0xEC, 0xB0, 0x00, 0x00, 0x00
};

constexpr std::uint8_t kPrologueSActBtnPushCandidate[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x20
};

constexpr std::uint8_t kPrologueSActBtnUnregister[17] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x81, 0xEC, 0x90, 0x00, 0x00, 0x00, 0x80, 0x79, 0x30, 0x00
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

constexpr std::uint8_t kPrologueTickSubmitTickets[5] = {
    0xE8, 0x86, 0x4D, 0x00, 0x00
};

constexpr std::uint8_t kPrologueSaveSerializeSlot[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20
};

constexpr std::uint8_t kPrologueSUserDataPackSlots[14] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0x41, 0x78
};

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

constexpr std::uint8_t kPrologueModoridamaUpdate[15] = {
    0x40, 0x55, 0x53, 0x48, 0x8D, 0x6C, 0x24, 0xB8, 0x48, 0x81, 0xEC, 0x48, 0x01, 0x00, 0x00
};

constexpr std::uint8_t kPrologueSUserDataGetSave[14] = {
    0x48, 0x63, 0x81, 0xA0, 0x00, 0x00, 0x00, 0x48, 0x69, 0xC0, 0x00, 0xCC, 0x26, 0x00
};

constexpr std::uint8_t kPrologueActGestureOnEval[17] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x41, 0x28,
    0x48, 0x8B, 0xD9, 0xC6, 0x41, 0x35, 0x00
};

constexpr std::uint8_t kPrologueActPoseOnEval[17] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20,
    0x48, 0x8B, 0x51, 0x28, 0x48, 0x8B, 0xD9
};

constexpr std::uint8_t kPrologueSQuestIncStatAction[15] = {
    0x83, 0x79, 0x38, 0x02, 0x75, 0x1A, 0x83, 0x79, 0x54, 0x02, 0x75, 0x14, 0x83, 0xFA, 0x04
};

constexpr std::uint8_t kPrologueSQuestAddMonsterDamage[15] = {
    0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x20
};

constexpr std::uint8_t kPrologueWideRangeParamsCall[5] = {
    0xE8, 0x71, 0x7B, 0x80, 0x00
};

constexpr std::uint8_t kPrologueCatEntrust[16] = {
    0x40, 0x56, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0xF1, 0xC6, 0x81, 0x79, 0x4C, 0x00, 0x00, 0x00
};

constexpr std::uint8_t kPrologueCombatStatePacketCall[5] = {
    0xE8, 0xA3, 0x98, 0xF5, 0xFF
};

constexpr std::uint8_t kPrologueQuestExitCall[7] = {
    0x41, 0xFF, 0x90, 0xA0, 0x00, 0x00, 0x00
};

InlineHook g_hk_splayer_set_area_slot;

InlineHook g_hk_stage_finalize;

InlineHook g_hk_lobby_finalize;

InlineHook g_hk_request_gesture;

InlineHook g_hk_request_item;

InlineHook g_hk_wide_range_params;

InlineHook g_hk_cat_entrust;

InlineHook g_hk_combat_state_packet;

InlineHook g_hk_quest_exit_immediate_return;

InlineHook g_hk_quest_exit_return;

InlineHook g_hk_quest_exit_fail;

InlineHook g_hk_quest_exit_abandon;

InlineHook g_hk_quest_exit_update;

InlineHook g_hk_uplayer_consume_item;

InlineHook g_hk_modify_item_pouch;

InlineHook g_hk_ugimmick_on_message;

InlineHook g_hk_uanimal036_update_aim_col;

InlineHook g_hk_uanimal036_on_message;

InlineHook g_hk_ugm000_on_message;

InlineHook g_hk_uenemy_life_ride_request;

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

InlineHook g_hk_capture_first_controller;

InlineHook g_hk_capture_second_controller;

InlineHook g_hk_npc_mode_controller;

InlineHook g_hk_npc_service_unlock_save;

InlineHook g_hk_companion_view_controller;

InlineHook g_hk_companion_view;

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

InlineHook g_hk_capture_first_actor;

InlineHook g_hk_capture_second_actor;

InlineHook g_hk_ballista_action;

InlineHook g_hk_viewed_ballista_ammo_first;

InlineHook g_hk_viewed_ballista_ammo_second;

InlineHook g_hk_battery_yaw;

InlineHook g_hk_battery_pitch;

InlineHook g_hk_can_carve;

InlineHook g_hk_retire_carve_resource;

InlineHook g_hk_world_camp_operation;

InlineHook g_hk_gimmick_collision_receiver;

InlineHook g_hk_wide_range_item_prompt;

InlineHook g_hk_wide_range_item_result;

InlineHook g_hk_wide_range_item_stat;

InlineHook g_hk_timeline_companion_flag;

InlineHook g_hk_wide_range_item_actor;

InlineHook g_hk_timeline_stage_transaction;

InlineHook g_hk_timeline_companion_event;

InlineHook g_hk_timeline_companion_flags;

InlineHook g_hk_siege_area_release;

InlineHook g_hk_siege_area_enter;

InlineHook g_hk_stage_actor_update;

InlineHook g_hk_siege_area_read;

InlineHook g_hk_companion_dismiss;

InlineHook g_hk_stage_area_release;

InlineHook g_hk_stage_item_action;

InlineHook g_hk_companion_progress;

InlineHook g_hk_stage_quest_flag;

InlineHook g_hk_companion_exit;

InlineHook g_hk_player_stage_state_actor;

InlineHook g_hk_wide_range_recipient_controller;

InlineHook g_hk_siege_area_commit;

InlineHook g_hk_quest_exit_receiver1;

InlineHook g_hk_quest_exit_receiver2;

InlineHook g_hk_quest_exit_receiver3;

InlineHook g_hk_quest_exit_receiver4;

InlineHook g_hk_quest_exit_receiver5;

InlineHook g_hk_gimmick_collision_message;

InlineHook g_hk_companion_dismiss_action;

InlineHook g_hk_companion_exit_action;

InlineHook g_hk_companion_progress_action;

InlineHook g_hk_siege_area_action;

InlineHook g_hk_sactbtn_move;

InlineHook g_hk_sactbtn_push_candidate;

InlineHook g_hk_smhnetwork_dispatch_packet;

InlineHook g_hk_plmaster_send_item_present_request;

InlineHook g_hk_plmaster_send_packet;

InlineHook g_hk_capture_net_hit;

InlineHook g_hk_tick_submit_tickets;

InlineHook g_hk_save_serialize_slot;

InlineHook g_hk_suserdata_pack_slots;

InlineHook g_hk_current_companion;

InlineHook g_hk_wide_range_controller_delivery;

FnVoidPtr_t g_orig_wide_range_controller_delivery = nullptr;

InlineHook g_hk_wide_range_native_target;

InlineHook g_hk_ticket_create_info_extras;

InlineHook g_hk_stage_phase_owner;

InlineHook g_hk_clear_guide_target;

InlineHook g_hk_ugmbattery_move;

InlineHook g_hk_ugm030_008_on_message;

InlineHook g_hk_ugm030_201_on_message;

InlineHook g_hk_ugm034_on_message;

InlineHook g_hk_ugm174_on_message;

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

InlineHook g_hk_modoridama_update;

InlineHook g_hk_suserdata_get_save;

InlineHook g_hk_act_gesture_on_eval;

InlineHook g_hk_act_pose_on_eval;

InlineHook g_hk_squest_inc_stat_action;

InlineHook g_hk_squest_add_monster_damage;

FnSPlayerSetAreaSlot_t    g_orig_splayer_set_area_slot       = nullptr;

FnAStageFinalize_t        g_orig_stage_fin                   = nullptr;

FnAStageFinalize_t        g_orig_lobby_fin                   = nullptr;

FnVoidPtr_t g_orig_cat_entrust = nullptr;

FnUPlayerConsumeItem_t    g_orig_uplayer_consume_item        = nullptr;

FnModifyItemPouch_t       g_orig_modify_item_pouch           = nullptr;

FnUnitOnMessage_t         g_orig_ugimmick_on_message         = nullptr;

FnVoidPtr_t               g_orig_uanimal036_update_aim_col   = nullptr;

FnUnitOnMessage_t         g_orig_uanimal036_on_message       = nullptr;

FnUnitOnMessage_t         g_orig_ugm000_on_message           = nullptr;

FnUEnemyLifeRideReq_t     g_orig_uenemy_life_ride_request    = nullptr;

FnSActBtnUnregister_t     g_orig_sactbtn_unregister          = nullptr;

FnVoidPtr_t g_orig_sactbtn_move = nullptr;

FnSActBtnPushCand_t g_orig_sactbtn_push_candidate = nullptr;

FnSMhNetworkDispatchPkt_t g_orig_smhnetwork_dispatch_packet  = nullptr;

FnPlMasterSendItemPresentRequest_t g_orig_plmaster_send_item_present_request = nullptr;

FnPlMasterSendPacket_t g_orig_plmaster_send_packet = nullptr;

using FnSerializeSlot = std::uint8_t(__fastcall*)(void*, void*);

FnSerializeSlot g_orig_save_serialize_slot = nullptr;

using FnPackSlots = std::uint32_t(__fastcall*)(void*);

FnPackSlots g_orig_suserdata_pack_slots = nullptr;

FnVoidPtr_t              g_orig_clear_guide_target         = nullptr;

FnVoidPtr_t              g_orig_ugmbattery_move            = nullptr;

FnUnitOnMessage_t        g_orig_ugm030_008_on_message      = nullptr;

FnUnitOnMessage_t        g_orig_ugm030_201_on_message      = nullptr;

FnUnitOnMessage_t        g_orig_ugm034_on_message          = nullptr;

FnUnitOnMessage_t        g_orig_ugm174_on_message          = nullptr;

FnSaveU32_t                   g_orig_save_unlock_guild_card_bit  = nullptr;

FnSaveU32_t                   g_orig_save_set_progress_bit       = nullptr;

FnSaveU32_t                   g_orig_save_record_item_found      = nullptr;

FnVoidPtr_t                   g_orig_yokuryu_warp_on_enter       = nullptr;

FnModoridamaUpdate_t          g_orig_modoridama_update           = nullptr;

FnSUserDataGetSave_t          g_orig_suserdata_get_save          = nullptr;

FnActGestureEval_t            g_orig_act_gesture_on_eval           = nullptr;

FnActGestureEval_t            g_orig_act_pose_on_eval              = nullptr;

FnVoidPtr_t g_orig_squest_publish_stats = nullptr;

using FnMonsterStatIndexed = void(__fastcall*)(void*, std::uint32_t, std::uint32_t);

using FnMonsterStat = void(__fastcall*)(void*, std::uint32_t);

FnMonsterStatIndexed g_orig_squest_monster_stat_1708c = nullptr;

FnMonsterStat g_orig_squest_monster_stat_170d0 = nullptr;

FnMonsterStatIndexed g_orig_squest_monster_stat_1709c = nullptr;

FnSQuestAddMonsterDamage_t      g_orig_squest_add_monster_damage   = nullptr;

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

void* __fastcall Detour_QuestExitReceiver(void* players) {
    DetourActiveGuard guard;
    return ResolveQuestExitReceiver(GetHostMainPlayer(players));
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

void __fastcall Detour_StagePhaseOwner(void* stage, std::uint32_t phase, std::uint8_t force) {
    DetourActiveGuard guard;
    if (!CurrentContextHasWorldAuthority()) return;
    using FnSetStagePhase = void(__fastcall*)(void*, std::uint32_t, std::uint8_t);
    EngineFn<FnSetStagePhase>(g_base, kRvaFnStageSetCameraPhase)(stage, phase, force);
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

void __fastcall Detour_LifeRidePacket(void* network, void* packet, std::uint32_t session) {
    DetourActiveGuard guard;
    SendLifeRidePacket(network, packet, session);
}

std::uint8_t __fastcall Detour_FarcasterComplete(void* players, void* player) {
    DetourActiveGuard guard;
    return CanCompleteFarcaster(players, player);
}

std::uint8_t __fastcall Detour_WorldServiceActor(void* players, void* player) {
    DetourActiveGuard guard;
    if (auto* actor = FindLiveLocalActor(player)) {
        return actor->CanInteractWorldServices() ? 1U : 0U;
    }
    return IsHostMainPlayer(players, player) ? 1U : 0U;
}

void __fastcall Detour_InteractionHint(void* gui, std::uint32_t hint, std::uint8_t flags) {
    DetourActiveGuard guard;
    if (IsCurrentContextViewFocus()) {
        using Hint = void(__fastcall*)(void*, std::uint32_t, std::uint8_t);
        EngineFn<Hint>(g_base, kRvaFnInteractionHint)(gui, hint, flags);
    }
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

void __fastcall Detour_NativeCarveCommit(void* holder) {
    DetourActiveGuard guard;
    CommitActorCarve(holder);
}

template<std::uintptr_t Target>
void __fastcall Detour_GatherDisable(void* gimmick) {
    DetourActiveGuard guard;
    DisableGatherResource(gimmick, Target);
}

void __fastcall Detour_SPlayerSetAreaSlot(void* sPl, std::uint64_t steamId, std::int32_t areaVal) {
    DetourActiveGuard guard;
    if (!CurrentContextHasWorldAuthority()) {
        return;
    }
    g_orig_splayer_set_area_slot(sPl, steamId, areaVal);
}

void __fastcall Detour_UEnemyLifeRideRequest(void* enemy, void* player) {
    DetourActiveGuard guard;
    RunLifeRideRequest(enemy, player, g_orig_uenemy_life_ride_request);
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

void __fastcall Detour_SActBtnUnregister(void* sActBtn, void* passiveObj) {
    DetourActiveGuard guard;
    UnregisterInteraction(sActBtn, passiveObj, g_orig_sactbtn_unregister);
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

std::uint32_t __fastcall Detour_SUserDataPackSlots(void* userData) {
    DetourActiveGuard guard;
    if (!CurrentContextCanWritePersistentSave()) return 0U;
    return g_orig_suserdata_pack_slots(userData);
}

std::uint8_t __fastcall Detour_SaveSerializeSlot(void* save, void* writer) {
    DetourActiveGuard guard;
    if (!CurrentContextCanWritePersistentSave() || IsWorkingSave(save)) return 0U;
    return g_orig_save_serialize_slot(save, writer);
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

void __fastcall Detour_CombatStatePacketCall(void* network, void* packet, std::uint32_t session) {
    DetourActiveGuard guard;
    SendCombatStatePacket(network, packet, session);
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

void __fastcall Detour_ClearGuideTarget(void* guide) {
    DetourActiveGuard guard;
    if (IsCurrentContextViewFocus()) g_orig_clear_guide_target(guide);
}

void* __fastcall Detour_CurrentCompanion(void* system) {
    DetourActiveGuard guard;
    auto* owner = CurrentSimContext();
    return FindOwnedCompanion(system, owner ? *owner : g_players.Host());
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

void __fastcall Detour_TicketCreateInfoExtras(void* info, void* save) {
    DetourActiveGuard guard;
    FillTicketCreateInfoExtras(info, save);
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

std::uint8_t __fastcall Detour_TimelineCompanionIsWorldHost(void* players, void* player) {
    DetourActiveGuard guard;
    return IsHostMainPlayer(players, player);
}

std::uint8_t __fastcall Detour_TimelineCompanionFlag(void* system) {
    DetourActiveGuard guard;
    return ReadActorCompanionFlag(system);
}

FnUnitOnMessage_t g_orig_companion_progress_action = nullptr;

void __fastcall Detour_CompanionProgressAction(void* action, void* argument) {
    DetourActiveGuard guard;
    auto* actor = FindLiveLocalActor(CRefAt<void*>(action, 0x28U));
    SimContextScope scope(actor);
    SourceContextScope source(actor);
    g_orig_companion_progress_action(action, argument);
}

void __fastcall Detour_SiegeAreaCommit(void* players, std::int32_t area) {
    DetourActiveGuard guard;
    CommitActorSiegeArea(players, area);
}

} // namespace

extern "C" void __fastcall RecordWideRangeItemStat(void* quest, std::int32_t index, void* player) {
    DetourActiveGuard guard;
    auto* actor = FindLiveLocalActor(player);
    ObjectContextScope scope(actor, actor);
    Detour_SQuestIncStatByIdx(quest, index);
}

bool InstallInteractWorldHooks(HookArena& arena) {
    bool ok = true;
    ok = ok && InstallTrampolineHook(
        arena, g_hk_stage_finalize, "aStage::Finalize", g_base + kRvaHookAStageFinalize,
        kPrologueAStageFinalize, sizeof(kPrologueAStageFinalize),
        reinterpret_cast<void*>(&Detour_AStageFinalize),
        reinterpret_cast<void**>(&g_orig_stage_fin));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_lobby_finalize, "aLobby::Finalize", g_base + kRvaHookALobbyFinalize,
        kPrologueALobbyFinalize, sizeof(kPrologueALobbyFinalize),
        reinterpret_cast<void*>(&Detour_ALobbyFinalize),
        reinterpret_cast<void**>(&g_orig_lobby_fin));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_request_gesture, "uPlayer::requestGesture", g_base + kRvaHookRequestGesture,
        kPrologueRequestGesture, sizeof(kPrologueRequestGesture),
        reinterpret_cast<void*>(&Detour_RequestGesture),
        reinterpret_cast<void**>(&g_orig_request_gesture));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_request_item, "PlMaster::requestItem", g_base + kRvaHookRequestItem,
        kPrologueRequestItem, sizeof(kPrologueRequestItem),
        reinterpret_cast<void*>(&Detour_RequestItem),
        reinterpret_cast<void**>(&g_orig_request_item));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uplayer_consume_item, "uPlayer::consumeItem", g_base + kRvaHookUPlayerConsumeItem,
        kPrologueUPlayerConsumeItem, sizeof(kPrologueUPlayerConsumeItem),
        reinterpret_cast<void*>(&Detour_UPlayerConsumeItem),
        reinterpret_cast<void**>(&g_orig_uplayer_consume_item));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_modify_item_pouch, "sItem::modifyItemPouch", g_base + kRvaHookModifyItemPouch,
        kPrologueModifyItemPouch, sizeof(kPrologueModifyItemPouch),
        reinterpret_cast<void*>(&Detour_ModifyItemPouch),
        reinterpret_cast<void**>(&g_orig_modify_item_pouch));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_ugimmick_on_message, "uGimmick::onMessage", g_base + kRvaHookUGimmickOnMessage,
        kPrologueUGimmickOnMessage, sizeof(kPrologueUGimmickOnMessage),
        reinterpret_cast<void*>(&Detour_UGimmickOnMessage),
        reinterpret_cast<void**>(&g_orig_ugimmick_on_message));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uanimal036_update_aim_col, "uAnimal036::updateAimCol", g_base + kRvaHookUAnimal036UpdateAimCol,
        kPrologueUAnimal036UpdateAimCol, sizeof(kPrologueUAnimal036UpdateAimCol),
        reinterpret_cast<void*>(&Detour_UAnimal036UpdateAimCol),
        reinterpret_cast<void**>(&g_orig_uanimal036_update_aim_col));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uanimal036_on_message, "uAnimal036::onMessage", g_base + kRvaHookUAnimal036OnMessage,
        kPrologueUAnimal036OnMessage, sizeof(kPrologueUAnimal036OnMessage),
        reinterpret_cast<void*>(&Detour_UAnimal036OnMessage),
        reinterpret_cast<void**>(&g_orig_uanimal036_on_message));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_ugm000_on_message, "uGm000::onMessage", g_base + kRvaHookUGm000OnMessage,
        kPrologueUGm000OnMessage, sizeof(kPrologueUGm000OnMessage),
        reinterpret_cast<void*>(&Detour_UGm000OnMessage),
        reinterpret_cast<void**>(&g_orig_ugm000_on_message));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_splayer_set_area_slot, "sPlayer::setAreaSlot", g_base + kRvaHookSPlayerSetAreaSlot,
        kPrologueSPlayerSetAreaSlot, sizeof(kPrologueSPlayerSetAreaSlot),
        reinterpret_cast<void*>(&Detour_SPlayerSetAreaSlot),
        reinterpret_cast<void**>(&g_orig_splayer_set_area_slot));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uenemy_life_ride_request, "uEnemy::lifeRideRequest", g_base + kRvaHookUEnemyLifeRideRequest,
        kPrologueUEnemyLifeRideRequest, sizeof(kPrologueUEnemyLifeRideRequest),
        reinterpret_cast<void*>(&Detour_UEnemyLifeRideRequest),
        reinterpret_cast<void**>(&g_orig_uenemy_life_ride_request));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_sactbtn_unregister, "sActBtn::unregister", g_base + kRvaHookSActBtnUnregister,
        kPrologueSActBtnUnregister, sizeof(kPrologueSActBtnUnregister),
        reinterpret_cast<void*>(&Detour_SActBtnUnregister),
        reinterpret_cast<void**>(&g_orig_sactbtn_unregister));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_life_ride_claim_packet, "LifeRide claim packet", g_base + kRvaHookLifeRideClaimPacket,
        kPrologueLifeRideClaimPacket, sizeof(kPrologueLifeRideClaimPacket),
        reinterpret_cast<void*>(&Detour_LifeRidePacket));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_life_ride_notify_packet, "LifeRide notify packet", g_base + kRvaHookLifeRideNotifyPacket,
        kPrologueLifeRideNotifyPacket, sizeof(kPrologueLifeRideNotifyPacket),
        reinterpret_cast<void*>(&Detour_LifeRidePacket));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_farcaster_complete_actor, "Farcaster completion actor", g_base + kRvaHookFarcasterCompleteActor,
        kPrologueFarcasterCompleteActor, sizeof(kPrologueFarcasterCompleteActor),
        reinterpret_cast<void*>(&Detour_FarcasterComplete));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_shuffle_bag_controller, "Shuffle bag native controller", g_base + kRvaHookShuffleBagController,
        kPrologueShuffleBagController, sizeof(kPrologueShuffleBagController),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_actbtn_prompt_controller, "Action prompt actor controller", g_base + kRvaHookActBtnPromptController,
        kPrologueActBtnPromptController, sizeof(kPrologueActBtnPromptController),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_gm005_overlap_actor, "uGm005 overlap actor", g_base + kRvaHookGm005OverlapActor,
        kPrologueGm005OverlapActor, sizeof(kPrologueGm005OverlapActor),
        reinterpret_cast<void*>(&Detour_WorldServiceActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_gm005_overlap_hint, "uGm005 overlap hint", g_base + kRvaHookGm005OverlapHint,
        kPrologueGm005OverlapHint, sizeof(kPrologueGm005OverlapHint),
        reinterpret_cast<void*>(&Detour_InteractionHint));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_ugm005_on_message, "uGm005::onMessage", g_base + kRvaHookUGm005OnMessage,
        kPrologueUGm005OnMessage, sizeof(kPrologueUGm005OnMessage),
        reinterpret_cast<void*>(&Detour_UGm005OnMessage),
        reinterpret_cast<void**>(&g_orig_ugm005_on_message));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_passive_check, "PassiveObject::check", g_base + kRvaHookPassiveCheck,
        kProloguePassiveCheck, sizeof(kProloguePassiveCheck),
        reinterpret_cast<void*>(&Detour_PassiveCheck),
        reinterpret_cast<void**>(&g_orig_passive_check), 15U);

    ok = ok && InstallTrampolineHook(
        arena, g_hk_actbtn_reset_registry, "sActBtn registry reset", g_base + kRvaHookActBtnResetRegistry,
        kPrologueActBtnResetRegistry, sizeof(kPrologueActBtnResetRegistry),
        reinterpret_cast<void*>(&Detour_ActBtnResetRegistry),
        reinterpret_cast<void**>(&g_orig_actbtn_reset_registry));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_actbtn_register, "sActBtn::register", g_base + kRvaHookActBtnRegister,
        kPrologueActBtnRegister, sizeof(kPrologueActBtnRegister),
        reinterpret_cast<void*>(&Detour_ActBtnRegister),
        reinterpret_cast<void**>(&g_orig_actbtn_register));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_actbtn_update_prompt, "sActBtn viewed prompt", g_base + kRvaHookActBtnUpdatePrompt,
        kPrologueActBtnUpdatePrompt, sizeof(kPrologueActBtnUpdatePrompt),
        reinterpret_cast<void*>(&Detour_ActBtnUpdatePrompt));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_passive_registration_actor, "PassiveObject local owner", g_base + kRvaHookPassiveRegistrationActor,
        kProloguePassiveRegistrationActor, sizeof(kProloguePassiveRegistrationActor),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallInstructionCallHook(
        arena, g_hk_gm063_intro_read, "uGm063 actor intro test", g_base + kRvaHookGm063IntroRead,
        kPrologueGm063IntroRead, sizeof(kPrologueGm063IntroRead),
        reinterpret_cast<void*>(&CompareGm063Intro));

    ok = ok && InstallInstructionCallHook(
        arena, g_hk_gm063_intro_commit, "uGm063 actor intro commit", g_base + kRvaHookGm063IntroCommit,
        kPrologueGm063IntroCommit, sizeof(kPrologueGm063IntroCommit),
        reinterpret_cast<void*>(&WriteGm063Intro));

    ok = ok && InstallInstructionCallHook(
        arena, g_hk_gm063_intro_reset, "uGm063 intro reset", g_base + kRvaHookGm063IntroReset,
        kPrologueGm063IntroReset, sizeof(kPrologueGm063IntroReset),
        reinterpret_cast<void*>(&WriteGm063Intro));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_gimmick_broadcast_request, "Stage broadcast request", g_base + kRvaHookGimmickBroadcastRequest,
        kPrologueGimmickBroadcastRequest, sizeof(kPrologueGimmickBroadcastRequest),
        reinterpret_cast<void*>(&Detour_GimmickBroadcastRequest));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_gimmick_broadcast, "sGimmick world broadcast", g_base + kRvaHookGimmickBroadcast,
        kPrologueGimmickBroadcast, sizeof(kPrologueGimmickBroadcast),
        reinterpret_cast<void*>(&Detour_GimmickBroadcast),
        reinterpret_cast<void**>(&g_orig_gimmick_broadcast));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_camp_food_sit, "Camp food sit action", g_base + kRvaHookCampFoodSit,
        kPrologueCampFoodSit, sizeof(kPrologueCampFoodSit),
        reinterpret_cast<void*>(&Detour_ActorInteraction<g_orig_camp_food_sit>),
        reinterpret_cast<void**>(&g_orig_camp_food_sit));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_camp_food_eat, "Camp food eat action", g_base + kRvaHookCampFoodEat,
        kPrologueCampFoodEat, sizeof(kPrologueCampFoodEat),
        reinterpret_cast<void*>(&Detour_ActorInteraction<g_orig_camp_food_eat>),
        reinterpret_cast<void**>(&g_orig_camp_food_eat), 14U);

    ok = ok && InstallTrampolineHook(
        arena, g_hk_house_bed_begin, "House bed begin action", g_base + kRvaHookHouseBedBegin,
        kPrologueHouseBedBegin, sizeof(kPrologueHouseBedBegin),
        reinterpret_cast<void*>(&Detour_ActorInteraction<g_orig_house_bed_begin>),
        reinterpret_cast<void**>(&g_orig_house_bed_begin));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_house_bed_end, "House bed end action", g_base + kRvaHookHouseBedEnd,
        kPrologueHouseBedEnd, sizeof(kPrologueHouseBedEnd),
        reinterpret_cast<void*>(&Detour_ActorInteraction<g_orig_house_bed_end>),
        reinterpret_cast<void**>(&g_orig_house_bed_end));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_camp_food_sit_actor, "Camp food sit actor", g_base + kRvaHookCampFoodSitActor,
        kPrologueCampFoodSitActor, sizeof(kPrologueCampFoodSitActor),
        reinterpret_cast<void*>(&Detour_WorldServiceActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_camp_food_eat_actor, "Camp food eat actor", g_base + kRvaHookCampFoodEatActor,
        kPrologueCampFoodEatActor, sizeof(kPrologueCampFoodEatActor),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_camp_food_controller_actor, "Camp food controller actor", g_base + kRvaHookCampFoodControllerActor,
        kPrologueCampFoodControllerActor, sizeof(kPrologueCampFoodControllerActor),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_camp_food_hint, "Camp food viewed hint", g_base + kRvaHookCampFoodHint,
        kPrologueCampFoodHint, sizeof(kPrologueCampFoodHint),
        reinterpret_cast<void*>(&Detour_InteractionHint));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_house_bed_begin_actor, "House bed begin actor", g_base + kRvaHookHouseBedBeginActor,
        kPrologueHouseBedBeginActor, sizeof(kPrologueHouseBedBeginActor),
        reinterpret_cast<void*>(&Detour_HouseBedOwner));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_house_bed_end_actor, "House bed end actor", g_base + kRvaHookHouseBedEndActor,
        kPrologueHouseBedEndActor, sizeof(kPrologueHouseBedEndActor),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_quest_time_action, "Quest-time item action", g_base + kRvaHookQuestTimeAction,
        kPrologueQuestTimeAction, sizeof(kPrologueQuestTimeAction),
        reinterpret_cast<void*>(&Detour_QuestTimeAction),
        reinterpret_cast<void**>(&g_orig_quest_time_action), 14U);

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_quest_time_authority, "Quest-time record authority", g_base + kRvaHookQuestTimeAuthority,
        kPrologueQuestTimeAuthority, sizeof(kPrologueQuestTimeAuthority),
        reinterpret_cast<void*>(&Detour_QuestTimeAuthority));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_quest_time_led, "Quest-time view LED", g_base + kRvaHookQuestTimeLed,
        kPrologueQuestTimeLed, sizeof(kPrologueQuestTimeLed),
        reinterpret_cast<void*>(&Detour_QuestTimeLed));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_fishing_cast, "PlMaster fishing cast", g_base + kRvaHookFishingCast,
        kPrologueFishingCast, sizeof(kPrologueFishingCast),
        reinterpret_cast<void*>(&Detour_FishingCast),
        reinterpret_cast<void**>(&g_orig_fishing_cast));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_fishing_release, "PlMaster fishing release", g_base + kRvaHookFishingRelease,
        kPrologueFishingRelease, sizeof(kPrologueFishingRelease),
        reinterpret_cast<void*>(&Detour_FishingRelease),
        reinterpret_cast<void**>(&g_orig_fishing_release));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_fishing_prepare, "Fishing actor cast control", g_base + kRvaHookFishingPrepare,
        kPrologueFishingPrepare, sizeof(kPrologueFishingPrepare),
        reinterpret_cast<void*>(&Detour_FishingPrepare));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_fishing_hooked, "Fishing actor hook notification", g_base + kRvaHookFishingHooked,
        kPrologueFishingHooked, sizeof(kPrologueFishingHooked),
        reinterpret_cast<void*>(&Detour_FishingHooked));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_fishing_bite, "Fishing bite update", g_base + kRvaHookFishingBite,
        kPrologueFishingBite, sizeof(kPrologueFishingBite),
        reinterpret_cast<void*>(&Detour_FishingFish<g_orig_fishing_bite>),
        reinterpret_cast<void**>(&g_orig_fishing_bite), 12U);

    ok = ok && InstallTrampolineHook(
        arena, g_hk_fishing_reel, "Fishing reel update", g_base + kRvaHookFishingReel,
        kPrologueFishingReel, sizeof(kPrologueFishingReel),
        reinterpret_cast<void*>(&Detour_FishingFish<g_orig_fishing_reel>),
        reinterpret_cast<void**>(&g_orig_fishing_reel), 12U);

    ok = ok && InstallTrampolineHook(
        arena, g_hk_fishing_pulse, "Fishing vibration request", g_base + kRvaHookFishingPulse,
        kPrologueFishingPulse, sizeof(kPrologueFishingPulse),
        reinterpret_cast<void*>(&Detour_FishingPulse),
        reinterpret_cast<void**>(&g_orig_fishing_pulse), 9U);

    ok = ok && InstallTrampolineHook(
        arena, g_hk_fishing_profile, "Fishing controller profile", g_base + kRvaHookFishingProfile,
        kPrologueFishingProfile, sizeof(kPrologueFishingProfile),
        reinterpret_cast<void*>(&Detour_FishingProfile),
        reinterpret_cast<void**>(&g_orig_fishing_profile));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_fishing_action_controller, "Fishing action controller", g_base + kRvaHookFishingActionController,
        kPrologueFishingActionController, sizeof(kPrologueFishingActionController),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_fishing_timing_player, "Fishing timing actor", g_base + kRvaHookFishingTimingPlayer,
        kPrologueFishingTimingPlayer, sizeof(kPrologueFishingTimingPlayer),
        reinterpret_cast<void*>(&Detour_FishingPlayer));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_fishing_timing_ctrl, "Fishing timing controller", g_base + kRvaHookFishingTimingCtrl,
        kPrologueFishingTimingCtrl, sizeof(kPrologueFishingTimingCtrl),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_fishing_pose_player, "Fishing pose actor", g_base + kRvaHookFishingPosePlayer,
        kPrologueFishingPosePlayer, sizeof(kPrologueFishingPosePlayer),
        reinterpret_cast<void*>(&Detour_FishingPlayer));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_fishing_pose_ctrl, "Fishing pose controller", g_base + kRvaHookFishingPoseCtrl,
        kPrologueFishingPoseCtrl, sizeof(kPrologueFishingPoseCtrl),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_fishing_recovery_player, "Fishing recovery actor", g_base + kRvaHookFishingRecoveryPlayer,
        kPrologueFishingRecoveryPlayer, sizeof(kPrologueFishingRecoveryPlayer),
        reinterpret_cast<void*>(&Detour_FishingPlayer));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_fishing_recovery_ctrl, "Fishing recovery controller", g_base + kRvaHookFishingRecoveryCtrl,
        kPrologueFishingRecoveryCtrl, sizeof(kPrologueFishingRecoveryCtrl),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_fishing_rod_player, "Fishing rod actor", g_base + kRvaHookFishingRodPlayer,
        kPrologueFishingRodPlayer, sizeof(kPrologueFishingRodPlayer),
        reinterpret_cast<void*>(&Detour_FishingPlayer));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_fishing_rod_ctrl, "Fishing rod controller", g_base + kRvaHookFishingRodCtrl,
        kPrologueFishingRodCtrl, sizeof(kPrologueFishingRodCtrl),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_fishing_range_player, "Fishing range actor", g_base + kRvaHookFishingRangePlayer,
        kPrologueFishingRangePlayer, sizeof(kPrologueFishingRangePlayer),
        reinterpret_cast<void*>(&Detour_FishingPlayer));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_fishing_range_ctrl, "Fishing range controller", g_base + kRvaHookFishingRangeCtrl,
        kPrologueFishingRangeCtrl, sizeof(kPrologueFishingRangeCtrl),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_fishing_reset_player, "Fishing reset actor", g_base + kRvaHookFishingResetPlayer,
        kPrologueFishingResetPlayer, sizeof(kPrologueFishingResetPlayer),
        reinterpret_cast<void*>(&Detour_FishingPlayer));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_fishing_reset_ctrl, "Fishing reset controller", g_base + kRvaHookFishingResetCtrl,
        kPrologueFishingResetCtrl, sizeof(kPrologueFishingResetCtrl),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_fishing_rumble_player, "Fishing rumble actor", g_base + kRvaHookFishingRumblePlayer,
        kPrologueFishingRumblePlayer, sizeof(kPrologueFishingRumblePlayer),
        reinterpret_cast<void*>(&Detour_FishingPlayer));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_fishing_rumble_ctrl, "Fishing rumble controller", g_base + kRvaHookFishingRumbleCtrl,
        kPrologueFishingRumbleCtrl, sizeof(kPrologueFishingRumbleCtrl),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_fishing_profile_player, "Fishing profile actor", g_base + kRvaHookFishingProfilePlayer,
        kPrologueFishingProfilePlayer, sizeof(kPrologueFishingProfilePlayer),
        reinterpret_cast<void*>(&Detour_FishingPlayer));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_fishing_profile_ctrl, "Fishing profile controller", g_base + kRvaHookFishingProfileCtrl,
        kPrologueFishingProfileCtrl, sizeof(kPrologueFishingProfileCtrl),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_pop_pick_construct, "cPopPickData lifetime", g_base + kRvaHookPopPickConstruct,
        kProloguePopPickConstruct, sizeof(kProloguePopPickConstruct),
        reinterpret_cast<void*>(&Detour_PopPickConstruct),
        reinterpret_cast<void**>(&g_orig_pop_pick_construct), 3U);

    ok = ok && InstallTrampolineHook(
        arena, g_hk_pop_pick_populate, "cPopPickData native refill", g_base + kRvaHookPopPickPopulate,
        kProloguePopPickPopulate, sizeof(kProloguePopPickPopulate),
        reinterpret_cast<void*>(&Detour_PopPickPopulate),
        reinterpret_cast<void**>(&g_orig_pop_pick_populate));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_pop_pick_random_call, "Native loot RNG owner", g_base + kRvaHookPopPickRandomCall,
        kProloguePopPickRandomCall, sizeof(kProloguePopPickRandomCall),
        reinterpret_cast<void*>(&Detour_PopPickRandom));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_pop_pick_quest_credit, "Native pickup quest credit", g_base + kRvaHookPopPickQuestCredit,
        kProloguePopPickQuestCredit, sizeof(kProloguePopPickQuestCredit),
        reinterpret_cast<void*>(&Detour_PopPickQuestCredit));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_pop_pick_pouch_full_swap, "Native pickup full-pouch swap modal", g_base + kRvaHookPopPickPouchFullSwap,
        kProloguePopPickPouchFullSwap, sizeof(kProloguePopPickPouchFullSwap),
        reinterpret_cast<void*>(&Detour_PopPickPouchFullSwap));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_bounty_advance, "BountyManager::advanceBounties", g_base + kRvaHookBountyAdvance,
        kPrologueBountyAdvance, sizeof(kPrologueBountyAdvance),
        reinterpret_cast<void*>(&Detour_BountyAdvance),
        reinterpret_cast<void**>(&g_orig_bounty_advance));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_carve_guiding_lands_lure, "Guiding Lands final-carve lure grant", g_base + kRvaHookCarveGuidingLandsLure,
        kPrologueCarveGuidingLandsLure, sizeof(kPrologueCarveGuidingLandsLure),
        reinterpret_cast<void*>(&Detour_CarveGuidingLandsLure));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_gather_peek, "Gather actor peek", g_base + kRvaHookGatherPeek,
        kPrologueGatherPeek, sizeof(kPrologueGatherPeek),
        reinterpret_cast<void*>(&Detour_PopPickPeek));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_gather_dequeue, "Gather actor dequeue", g_base + kRvaHookGatherDequeue,
        kPrologueGatherDequeue, sizeof(kPrologueGatherDequeue),
        reinterpret_cast<void*>(&Detour_PopPickDequeue));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_pop_pick_grant, "PopPickGrant working save grant", g_base + kRvaHookPopPickGrant,
        kProloguePopPickGrant, sizeof(kProloguePopPickGrant),
        reinterpret_cast<void*>(&Detour_PopPickGrant),
        reinterpret_cast<void**>(&g_orig_pop_pick_grant));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_carve_dequeue, "Carve actor dequeue", g_base + kRvaHookCarveDequeue,
        kPrologueCarveDequeue, sizeof(kPrologueCarveDequeue),
        reinterpret_cast<void*>(&Detour_PopPickDequeue));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_enemy_carve_commit, "Enemy carve holder commit", g_base + kRvaHookEnemyCarveCommit,
        kPrologueEnemyCarveCommit, sizeof(kPrologueEnemyCarveCommit),
        reinterpret_cast<void*>(&Detour_NativeCarveCommit));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_detach_carve_commit, "Detached part carve holder commit", g_base + kRvaHookDetachCarveCommit,
        kPrologueDetachCarveCommit, sizeof(kPrologueDetachCarveCommit),
        reinterpret_cast<void*>(&Detour_NativeCarveCommit));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_gather_consume_resource, "Gather world resource disable", g_base + kRvaHookGatherConsumeResource,
        kPrologueGatherConsumeResource, sizeof(kPrologueGatherConsumeResource),
        reinterpret_cast<void*>(&Detour_GatherDisable<kRvaFnGatherDisable>));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_gather_deactivate_resource, "Gather world resource deactivation", g_base + kRvaHookGatherDeactivateResource,
        kPrologueGatherDeactivateResource, sizeof(kPrologueGatherDeactivateResource),
        reinterpret_cast<void*>(&Detour_GatherDisable<kRvaFnGatherDeactivate>));

    ok = ok && InstallInstructionCallHook(
        arena, g_hk_gather_cancel_request, "Gather CancelRequest", g_base + kRvaHookGatherCancelRequest,
        kPrologueGatherCancelRequest, sizeof(kPrologueGatherCancelRequest),
        reinterpret_cast<void*>(&GatherRequestRbx));

    ok = ok && InstallInstructionCallHook(
        arena, g_hk_gather_commit_request, "Gather CommitRequest", g_base + kRvaHookGatherCommitRequest,
        kPrologueGatherCommitRequest, sizeof(kPrologueGatherCommitRequest),
        reinterpret_cast<void*>(&GatherRequestRbx));

    ok = ok && InstallInstructionCallHook(
        arena, g_hk_gather_set_request, "Gather SetRequest", g_base + kRvaHookGatherSetRequest,
        kPrologueGatherSetRequest, sizeof(kPrologueGatherSetRequest),
        reinterpret_cast<void*>(&GatherRequestRbx));

    ok = ok && InstallInstructionCallHook(
        arena, g_hk_gather_start_cache, "Gather StartCache", g_base + kRvaHookGatherStartCache,
        kPrologueGatherStartCache, sizeof(kPrologueGatherStartCache),
        reinterpret_cast<void*>(&GatherStoreEcxRbx));

    ok = ok && InstallInstructionCallHook(
        arena, g_hk_gather_commit_cache, "Gather CommitCache", g_base + kRvaHookGatherCommitCache,
        kPrologueGatherCommitCache, sizeof(kPrologueGatherCommitCache),
        reinterpret_cast<void*>(&GatherStoreR13Rsi));

    ok = ok && InstallInstructionCallHook(
        arena, g_hk_gather_commit_item, "Gather CommitItem", g_base + kRvaHookGatherCommitItem,
        kPrologueGatherCommitItem, sizeof(kPrologueGatherCommitItem),
        reinterpret_cast<void*>(&GatherStoreEcxRsi));

    ok = ok && InstallInstructionCallHook(
        arena, g_hk_gather_commit_flags_read, "Gather CommitFlagsRead", g_base + kRvaHookGatherCommitFlagsRead,
        kPrologueGatherCommitFlagsRead, sizeof(kPrologueGatherCommitFlagsRead),
        reinterpret_cast<void*>(&GatherFlagsReadEcx));

    ok = ok && InstallInstructionCallHook(
        arena, g_hk_gather_commit_flags_read_result, "Gather CommitFlagsReadResult", g_base + kRvaHookGatherCommitFlagsReadResult,
        kPrologueGatherCommitFlagsReadResult, sizeof(kPrologueGatherCommitFlagsReadResult),
        reinterpret_cast<void*>(&GatherFlagsReadEax));

    ok = ok && InstallInstructionCallHook(
        arena, g_hk_gather_commit_flags_early, "Gather CommitFlagsEarly", g_base + kRvaHookGatherCommitFlagsEarly,
        kPrologueGatherCommitFlagsEarly, sizeof(kPrologueGatherCommitFlagsEarly),
        reinterpret_cast<void*>(&GatherFlagsRsi));

    ok = ok && InstallInstructionCallHook(
        arena, g_hk_gather_commit_flags_active, "Gather CommitFlagsActive", g_base + kRvaHookGatherCommitFlagsActive,
        kPrologueGatherCommitFlagsActive, sizeof(kPrologueGatherCommitFlagsActive),
        reinterpret_cast<void*>(&GatherFlagsRsi));

    ok = ok && InstallInstructionCallHook(
        arena, g_hk_gather_commit_flags_result, "Gather CommitFlagsResult", g_base + kRvaHookGatherCommitFlagsResult,
        kPrologueGatherCommitFlagsResult, sizeof(kPrologueGatherCommitFlagsResult),
        reinterpret_cast<void*>(&GatherStoreEaxRsi));

    ok = ok && InstallInstructionCallHook(
        arena, g_hk_gather_commit_flags_end, "Gather CommitFlagsEnd", g_base + kRvaHookGatherCommitFlagsEnd,
        kPrologueGatherCommitFlagsEnd, sizeof(kPrologueGatherCommitFlagsEnd),
        reinterpret_cast<void*>(&GatherFlagsRsi));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_passive_registration, "PassiveObject registration producer", g_base + kRvaHookPassiveRegistration,
        kProloguePassiveRegistration, sizeof(kProloguePassiveRegistration),
        reinterpret_cast<void*>(&Detour_RegisterActorPassives),
        reinterpret_cast<void**>(&g_orig_passive_registration));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_battery_occupant, "Battery seat predicate", g_base + kRvaHookBatteryOccupant,
        kPrologueBatteryOccupant, sizeof(kPrologueBatteryOccupant),
        reinterpret_cast<void*>(&Detour_BatteryOccupant));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_ballista_action_actor, "Ballista action actor", g_base + kRvaHookBallistaActionActor,
        kPrologueBallistaActionActor, sizeof(kPrologueBallistaActionActor),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_capture_display, "Capture view display", g_base + kRvaHookCaptureDisplay,
        kPrologueCaptureDisplay, sizeof(kPrologueCaptureDisplay),
        reinterpret_cast<void*>(&Detour_CaptureDisplay),
        reinterpret_cast<void**>(&g_orig_capture_display));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_capture_clear_display, "Capture view display reset", g_base + kRvaHookCaptureClearDisplay,
        kPrologueCaptureClearDisplay, sizeof(kPrologueCaptureClearDisplay),
        reinterpret_cast<void*>(&Detour_CaptureClearDisplay));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_capture_net_clear_display, "Capture net view display reset", g_base + kRvaHookCaptureNetClearDisplay,
        kPrologueCaptureNetClearDisplay, sizeof(kPrologueCaptureNetClearDisplay),
        reinterpret_cast<void*>(&Detour_CaptureClearDisplay));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_capture_first_controller, "CaptureFirst native controller", g_base + kRvaHookCaptureFirstController,
        kPrologueCaptureFirstController, sizeof(kPrologueCaptureFirstController),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_capture_second_controller, "CaptureSecond native controller", g_base + kRvaHookCaptureSecondController,
        kPrologueCaptureSecondController, sizeof(kPrologueCaptureSecondController),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_npc_mode_controller, "NpcMode native controller", g_base + kRvaHookNpcModeController,
        kPrologueNpcModeController, sizeof(kPrologueNpcModeController),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_npc_service_unlock_save, "Npc service unlock save", g_base + kRvaHookNpcServiceUnlockSave,
        kPrologueNpcServiceUnlockSave, sizeof(kPrologueNpcServiceUnlockSave),
        reinterpret_cast<void*>(&Detour_NpcServiceUnlockSave));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_companion_view_controller, "CompanionView native controller", g_base + kRvaHookCompanionViewController,
        kPrologueCompanionViewController, sizeof(kPrologueCompanionViewController),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_companion_view, "CompanionView", g_base + kRvaHookCompanionView,
        kPrologueCompanionView, sizeof(kPrologueCompanionView),
        reinterpret_cast<void*>(&Detour_ViewedActor));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_ballista_action_ammo, "Ballista Action selected ammo", g_base + kRvaHookBallistaActionAmmo,
        kPrologueBallistaActionAmmo, sizeof(kPrologueBallistaActionAmmo),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_ballista_ready_ammo, "Ballista Ready selected ammo", g_base + kRvaHookBallistaReadyAmmo,
        kPrologueBallistaReadyAmmo, sizeof(kPrologueBallistaReadyAmmo),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_ballista_shot_ammo, "Ballista Shot selected ammo", g_base + kRvaHookBallistaShotAmmo,
        kPrologueBallistaShotAmmo, sizeof(kPrologueBallistaShotAmmo),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_life_ride_assign, "LifeRide manager occupant assignment", g_base + kRvaHookLifeRideAssign,
        kPrologueLifeRideAssign, sizeof(kPrologueLifeRideAssign),
        reinterpret_cast<void*>(&Detour_LifeRideAssign),
        reinterpret_cast<void**>(&g_orig_life_ride_assign));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_life_ride_update, "LifeRide manager occupancy update", g_base + kRvaHookLifeRideUpdate,
        kPrologueLifeRideUpdate, sizeof(kPrologueLifeRideUpdate),
        reinterpret_cast<void*>(&Detour_LifeRideUpdate),
        reinterpret_cast<void**>(&g_orig_life_ride_update));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_timeline_time_end, "Timeline end actor context", g_base + kRvaHookTimelineTimeEnd,
        kPrologueTimelineTimeEnd, sizeof(kPrologueTimelineTimeEnd),
        reinterpret_cast<void*>(&Detour_TimelineInteraction<g_orig_timeline_time_end>),
        reinterpret_cast<void**>(&g_orig_timeline_time_end));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_timeline_time_start, "Timeline start actor context", g_base + kRvaHookTimelineTimeStart,
        kPrologueTimelineTimeStart, sizeof(kPrologueTimelineTimeStart),
        reinterpret_cast<void*>(&Detour_TimelineInteraction<g_orig_timeline_time_start>),
        reinterpret_cast<void**>(&g_orig_timeline_time_start));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_timeline_event, "Timeline event actor context", g_base + kRvaHookTimelineEvent,
        kPrologueTimelineEvent, sizeof(kPrologueTimelineEvent),
        reinterpret_cast<void*>(&Detour_TimelineInteraction<g_orig_timeline_event>),
        reinterpret_cast<void**>(&g_orig_timeline_event));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_timeline_camp_select_actor, "Timeline camp selection actor", g_base + kRvaHookTimelineCampSelectActor,
        kPrologueTimelineCampSelectActor, sizeof(kPrologueTimelineCampSelectActor),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_camp_selection_operand, "Actor camp selection operand", g_base + kRvaHookCampSelectionOperand,
        kPrologueCampSelectionOperand, sizeof(kPrologueCampSelectionOperand),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_timeline_time_actor, "Timeline actor time continuation", g_base + kRvaHookTimelineTimeActor,
        kPrologueTimelineTimeActor, sizeof(kPrologueTimelineTimeActor),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_capture_first_actor, "Capture working-save actor", g_base + kRvaHookCaptureFirstActor,
        kPrologueCaptureFirstActor, sizeof(kPrologueCaptureFirstActor),
        reinterpret_cast<void*>(&Detour_CaptureActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_capture_second_actor, "Capture working-save actor (second)", g_base + kRvaHookCaptureSecondActor,
        kPrologueCaptureSecondActor, sizeof(kPrologueCaptureSecondActor),
        reinterpret_cast<void*>(&Detour_CaptureActor));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_ballista_action, "Ballista action scope", g_base + kRvaHookBallistaAction,
        kPrologueBallistaAction, sizeof(kPrologueBallistaAction),
        reinterpret_cast<void*>(&Detour_BallistaAction),
        reinterpret_cast<void**>(&g_orig_ballista_action));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_viewed_ballista_ammo_first, "Ballista viewed ammo first", g_base + kRvaHookViewedBallistaAmmoFirst,
        kPrologueViewedBallistaAmmoFirst, sizeof(kPrologueViewedBallistaAmmoFirst),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_viewed_ballista_ammo_second, "Ballista viewed ammo second", g_base + kRvaHookViewedBallistaAmmoSecond,
        kPrologueViewedBallistaAmmoSecond, sizeof(kPrologueViewedBallistaAmmoSecond),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallInstructionCallHook(
        arena, g_hk_battery_yaw, "Battery operator yaw", g_base + kRvaHookBatteryYaw,
        kPrologueBatteryYaw, sizeof(kPrologueBatteryYaw),
        reinterpret_cast<void*>(&StoreBatteryYaw));

    ok = ok && InstallInstructionCallHook(
        arena, g_hk_battery_pitch, "Battery operator pitch", g_base + kRvaHookBatteryPitch,
        kPrologueBatteryPitch, sizeof(kPrologueBatteryPitch),
        reinterpret_cast<void*>(&StoreBatteryPitch));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_can_carve, "Carve actor quota check", g_base + kRvaHookCanActorCarve,
        kPrologueCanActorCarve, sizeof(kPrologueCanActorCarve),
        reinterpret_cast<void*>(&Detour_CanActorCarve),
        reinterpret_cast<void**>(&g_orig_can_carve));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_retire_carve_resource, "Carve resource world retirement", g_base + kRvaHookRetireCarveResource,
        kPrologueRetireCarveResource, sizeof(kPrologueRetireCarveResource),
        reinterpret_cast<void*>(&Detour_RetireCarveResource),
        reinterpret_cast<void**>(&g_orig_retire_carve_resource));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_world_camp_operation, "Camp unlock world actor", g_base + kRvaHookWorldCampOperation,
        kPrologueWorldCampOperation, sizeof(kPrologueWorldCampOperation),
        reinterpret_cast<void*>(&Detour_WorldAuthorityPlayer));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_gimmick_collision_receiver, "Gimmick Collision Receiver", g_base + kRvaHookGimmickCollisionReceiver,
        kPrologueGimmickCollisionReceiver, sizeof(kPrologueGimmickCollisionReceiver),
        reinterpret_cast<void*>(&Detour_GimmickCollisionReceiver));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_wide_range_item_prompt, "Wide Range Item Prompt", g_base + kRvaHookWideRangeItemPrompt,
        kPrologueWideRangeItemPrompt, sizeof(kPrologueWideRangeItemPrompt),
        reinterpret_cast<void*>(&DispatchWideRangeItemPrompt));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_wide_range_item_result, "Wide Range Item Result", g_base + kRvaHookWideRangeItemResult,
        kPrologueWideRangeItemResult, sizeof(kPrologueWideRangeItemResult),
        reinterpret_cast<void*>(&DispatchWideRangeItemResult));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_wide_range_item_stat, "Wide Range Item Stat", g_base + kRvaHookWideRangeItemStat,
        kPrologueWideRangeItemStat, sizeof(kPrologueWideRangeItemStat),
        reinterpret_cast<void*>(&DispatchWideRangeItemStat));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_timeline_companion_flag, "Timeline Companion Flag", g_base + kRvaHookTimelineCompanionFlag,
        kPrologueTimelineCompanionFlag, sizeof(kPrologueTimelineCompanionFlag),
        reinterpret_cast<void*>(&Detour_TimelineCompanionFlag));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_wide_range_item_actor, "Wide Range Item Actor", g_base + kRvaHookWideRangeItemActor,
        kPrologueWideRangeItemActor, sizeof(kPrologueWideRangeItemActor),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_timeline_stage_transaction, "Timeline Stage Transaction", g_base + kRvaHookTimelineStageTransaction,
        kPrologueTimelineStageTransaction, sizeof(kPrologueTimelineStageTransaction),
        reinterpret_cast<void*>(&Detour_WorldAuthorityPlayer));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_timeline_companion_event, "Timeline Companion Event", g_base + kRvaHookTimelineCompanionEvent,
        kPrologueTimelineCompanionEvent, sizeof(kPrologueTimelineCompanionEvent),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_timeline_companion_flags, "Timeline Companion Flags", g_base + kRvaHookTimelineCompanionFlags,
        kPrologueTimelineCompanionFlags, sizeof(kPrologueTimelineCompanionFlags),
        reinterpret_cast<void*>(&Detour_TimelineCompanionIsWorldHost));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_siege_area_release, "Siege Area Release", g_base + kRvaHookSiegeAreaRelease,
        kPrologueSiegeAreaRelease, sizeof(kPrologueSiegeAreaRelease),
        reinterpret_cast<void*>(&Detour_WorldAuthorityPlayer));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_siege_area_enter, "Siege Area Enter", g_base + kRvaHookSiegeAreaEnter,
        kPrologueSiegeAreaEnter, sizeof(kPrologueSiegeAreaEnter),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_stage_actor_update, "Stage Actor Update", g_base + kRvaHookStageActorUpdate,
        kPrologueStageActorUpdate, sizeof(kPrologueStageActorUpdate),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_siege_area_read, "Siege Area Read", g_base + kRvaHookSiegeAreaRead,
        kPrologueSiegeAreaRead, sizeof(kPrologueSiegeAreaRead),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_companion_dismiss, "Companion Dismiss", g_base + kRvaHookCompanionDismiss,
        kPrologueCompanionDismiss, sizeof(kPrologueCompanionDismiss),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_stage_area_release, "Stage Area Release", g_base + kRvaHookStageAreaRelease,
        kPrologueStageAreaRelease, sizeof(kPrologueStageAreaRelease),
        reinterpret_cast<void*>(&Detour_WorldAuthorityPlayer));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_stage_item_action, "Stage Item Action", g_base + kRvaHookStageItemAction,
        kPrologueStageItemAction, sizeof(kPrologueStageItemAction),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_companion_progress, "Companion Progress", g_base + kRvaHookCompanionProgress,
        kPrologueCompanionProgress, sizeof(kPrologueCompanionProgress),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_stage_quest_flag, "Stage Quest Flag", g_base + kRvaHookStageQuestFlag,
        kPrologueStageQuestFlag, sizeof(kPrologueStageQuestFlag),
        reinterpret_cast<void*>(&Detour_WorldAuthorityPlayer));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_companion_exit, "Companion Exit", g_base + kRvaHookCompanionExit,
        kPrologueCompanionExit, sizeof(kPrologueCompanionExit),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_player_stage_state_actor, "Player Stage State Actor", g_base + kRvaHookPlayerStageStateActor,
        kProloguePlayerStageStateActor, sizeof(kProloguePlayerStageStateActor),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_wide_range_recipient_controller, "Wide Range Recipient Controller", g_base + kRvaHookWideRangeRecipientController,
        kPrologueWideRangeRecipientController, sizeof(kPrologueWideRangeRecipientController),
        reinterpret_cast<void*>(&Detour_LocalController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_siege_area_commit, "Siege Area Commit", g_base + kRvaHookSiegeAreaCommit,
        kPrologueSiegeAreaCommit, sizeof(kPrologueSiegeAreaCommit),
        reinterpret_cast<void*>(&Detour_SiegeAreaCommit));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_quest_exit_receiver1, "Quest Exit Receiver1", g_base + kRvaHookQuestExitReceiver1,
        kPrologueQuestExitReceiver1, sizeof(kPrologueQuestExitReceiver1),
        reinterpret_cast<void*>(&Detour_QuestExitReceiver));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_quest_exit_receiver2, "Quest Exit Receiver2", g_base + kRvaHookQuestExitReceiver2,
        kPrologueQuestExitReceiver2, sizeof(kPrologueQuestExitReceiver2),
        reinterpret_cast<void*>(&Detour_QuestExitReceiver));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_quest_exit_receiver3, "Quest Exit Receiver3", g_base + kRvaHookQuestExitReceiver3,
        kPrologueQuestExitReceiver3, sizeof(kPrologueQuestExitReceiver3),
        reinterpret_cast<void*>(&Detour_QuestExitReceiver));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_quest_exit_receiver4, "Quest Exit Receiver4", g_base + kRvaHookQuestExitReceiver4,
        kPrologueQuestExitReceiver4, sizeof(kPrologueQuestExitReceiver4),
        reinterpret_cast<void*>(&Detour_QuestExitReceiver));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_quest_exit_receiver5, "Quest Exit Receiver5", g_base + kRvaHookQuestExitReceiver5,
        kPrologueQuestExitReceiver5, sizeof(kPrologueQuestExitReceiver5),
        reinterpret_cast<void*>(&Detour_QuestExitReceiver));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_capture_net_hit, "Capture Net Hit", g_base + kRvaHookCaptureNetHit,
        kPrologueCaptureNetHit, sizeof(kPrologueCaptureNetHit),
        reinterpret_cast<void*>(&Detour_ShellCallback<kRvaHookCaptureNetHit, std::uint64_t, void*>),
        reinterpret_cast<void**>(&g_shell_callback<kRvaHookCaptureNetHit, std::uint64_t, void*>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_gimmick_collision_message, "Gimmick Collision Message", g_base + kRvaHookGimmickCollisionMessage,
        kPrologueGimmickCollisionMessage, sizeof(kPrologueGimmickCollisionMessage),
        reinterpret_cast<void*>(&Detour_CollisionMessage<kRvaHookGimmickCollisionMessage, ObjectBoundary::GimmickRecipient>),
        reinterpret_cast<void**>(&g_collision_message<kRvaHookGimmickCollisionMessage>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_companion_dismiss_action, "Companion Dismiss Action", g_base + kRvaHookCompanionDismissAction,
        kPrologueCompanionDismissAction, sizeof(kPrologueCompanionDismissAction),
        reinterpret_cast<void*>(&Detour_ActorAction<std::uint8_t, kRvaHookCompanionDismissAction>),
        reinterpret_cast<void**>(&g_actor_action<std::uint8_t, kRvaHookCompanionDismissAction>), 14U);

    ok = ok && InstallTrampolineHook(
        arena, g_hk_companion_exit_action, "Companion Exit Action", g_base + kRvaHookCompanionExitAction,
        kPrologueCompanionExitAction, sizeof(kPrologueCompanionExitAction),
        reinterpret_cast<void*>(&Detour_ActorAction<std::uint8_t, kRvaHookCompanionExitAction>),
        reinterpret_cast<void**>(&g_actor_action<std::uint8_t, kRvaHookCompanionExitAction>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_companion_progress_action, "Companion Progress Action", g_base + kRvaHookCompanionProgressAction,
        kPrologueCompanionProgressAction, sizeof(kPrologueCompanionProgressAction),
        reinterpret_cast<void*>(&Detour_CompanionProgressAction),
        reinterpret_cast<void**>(&g_orig_companion_progress_action), 13U);

    ok = ok && InstallTrampolineHook(
        arena, g_hk_siege_area_action, "Siege Area Action", g_base + kRvaHookSiegeAreaAction,
        kPrologueSiegeAreaAction, sizeof(kPrologueSiegeAreaAction),
        reinterpret_cast<void*>(&Detour_ActorAction<void, kRvaHookSiegeAreaAction>),
        reinterpret_cast<void**>(&g_actor_action<void, kRvaHookSiegeAreaAction>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_sactbtn_push_candidate, "sActBtn::pushCandidate", g_base + kRvaHookSActBtnPushCandidate,
        kPrologueSActBtnPushCandidate, sizeof(kPrologueSActBtnPushCandidate),
        reinterpret_cast<void*>(&Detour_SActBtnPushCandidate),
        reinterpret_cast<void**>(&g_orig_sactbtn_push_candidate));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_sactbtn_move, "sActBtn::move", g_base + kRvaHookSActBtnMove,
        kPrologueSActBtnMove, sizeof(kPrologueSActBtnMove),
        reinterpret_cast<void*>(&Detour_SActBtnMove),
        reinterpret_cast<void**>(&g_orig_sactbtn_move));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_smhnetwork_dispatch_packet, "sMhNetwork::dispatchPacket", g_base + kRvaHookSMhNetworkDispatchPacket,
        kPrologueSMhNetworkDispatchPacket, sizeof(kPrologueSMhNetworkDispatchPacket),
        reinterpret_cast<void*>(&Detour_SMhNetworkDispatchPacket),
        reinterpret_cast<void**>(&g_orig_smhnetwork_dispatch_packet));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_plmaster_send_item_present_request, "PlMaster::sendItemPresentRequest",
        g_base + kRvaHookPlMasterSendItemPresentRequest,
        kProloguePlMasterSendItemPresentRequest, sizeof(kProloguePlMasterSendItemPresentRequest),
        reinterpret_cast<void*>(&Detour_PlMasterSendItemPresentRequest),
        reinterpret_cast<void**>(&g_orig_plmaster_send_item_present_request));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_plmaster_send_packet, "PlMaster::sendPacket", g_base + kRvaHookPlMasterSendPacket,
        kProloguePlMasterSendPacket, sizeof(kProloguePlMasterSendPacket),
        reinterpret_cast<void*>(&Detour_PlMasterSendPacket),
        reinterpret_cast<void**>(&g_orig_plmaster_send_packet));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_tick_submit_tickets, "sPlayer tick submit tickets", g_base + kRvaHookTickSubmitTickets,
        kPrologueTickSubmitTickets, sizeof(kPrologueTickSubmitTickets),
        reinterpret_cast<void*>(&Detour_TickSubmitTickets));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_save_serialize_slot, "cUserData::serializeSlot", g_base + kRvaHookSaveSerializeSlot,
        kPrologueSaveSerializeSlot, sizeof(kPrologueSaveSerializeSlot),
        reinterpret_cast<void*>(&Detour_SaveSerializeSlot),
        reinterpret_cast<void**>(&g_orig_save_serialize_slot));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_suserdata_pack_slots, "sUserData::packSlots", g_base + kRvaHookSUserDataPackSlots,
        kPrologueSUserDataPackSlots, sizeof(kPrologueSUserDataPackSlots),
        reinterpret_cast<void*>(&Detour_SUserDataPackSlots),
        reinterpret_cast<void**>(&g_orig_suserdata_pack_slots));

    ok = ok && InstallDirectReplaceHook(
        g_hk_current_companion, "sOtomo current companion", g_base + kRvaHookCurrentCompanion,
        kPrologueCurrentCompanion, sizeof(kPrologueCurrentCompanion),
        reinterpret_cast<void*>(&Detour_CurrentCompanion));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_wide_range_controller_delivery, "PlMaster native Wide-Range delivery", g_base + kRvaHookWideRangeControllerDelivery,
        kPrologueWideRangeControllerDelivery, sizeof(kPrologueWideRangeControllerDelivery),
        reinterpret_cast<void*>(&Detour_WideRangeControllerDelivery), reinterpret_cast<void**>(&g_orig_wide_range_controller_delivery));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_wide_range_native_target, "Wide-Range target sink", g_base + kRvaHookWideRangeNativeTarget,
        kPrologueWideRangeNativeTarget, sizeof(kPrologueWideRangeNativeTarget),
        reinterpret_cast<void*>(&Detour_WideRangeNativeTarget));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_ticket_create_info_extras, "Ticket create info extras", g_base + kRvaHookTicketCreateInfoExtras,
        kPrologueTicketCreateInfoExtras, sizeof(kPrologueTicketCreateInfoExtras),
        reinterpret_cast<void*>(&Detour_TicketCreateInfoExtras));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_stage_phase_owner, "stage camera owner", g_base + kRvaHookStagePhaseOwner,
        kPrologueStagePhaseOwner, sizeof(kPrologueStagePhaseOwner),
        reinterpret_cast<void*>(&Detour_StagePhaseOwner));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_clear_guide_target, "sPlayer::clearGuideTarget", g_base + kRvaHookClearGuideTarget,
        kPrologueClearGuideTarget, sizeof(kPrologueClearGuideTarget),
        reinterpret_cast<void*>(&Detour_ClearGuideTarget),
        reinterpret_cast<void**>(&g_orig_clear_guide_target));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_ugmbattery_move, "uGmBattery::move", g_base + kRvaHookUGmBatteryMove,
        kPrologueUGmBatteryMove, sizeof(kPrologueUGmBatteryMove),
        reinterpret_cast<void*>(&Detour_UGmBatteryMove),
        reinterpret_cast<void**>(&g_orig_ugmbattery_move));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_ugm030_008_on_message, "uGm030_008::onMessage", g_base + kRvaHookUGm030_008OnMessage,
        kPrologueUGm030_008OnMessage, sizeof(kPrologueUGm030_008OnMessage),
        reinterpret_cast<void*>(&DispatchGimmickMessage<g_orig_ugm030_008_on_message, 0xC60U, 0xCE0U>),
        reinterpret_cast<void**>(&g_orig_ugm030_008_on_message));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_ugm030_201_on_message, "uGm030_201::onMessage", g_base + kRvaHookUGm030_201OnMessage,
        kPrologueUGm030_201OnMessage, sizeof(kPrologueUGm030_201OnMessage),
        reinterpret_cast<void*>(&DispatchGimmickMessage<g_orig_ugm030_201_on_message, kOffUGimmickPassiveObj, kOffUGimmickPassiveObj, false>),
        reinterpret_cast<void**>(&g_orig_ugm030_201_on_message));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_ugm034_on_message, "uGm034::onMessage", g_base + kRvaHookUGm034OnMessage,
        kPrologueUGm034OnMessage, sizeof(kPrologueUGm034OnMessage),
        reinterpret_cast<void*>(&DispatchGimmickMessage<g_orig_ugm034_on_message, 0xE30U, 0xDB0U>),
        reinterpret_cast<void**>(&g_orig_ugm034_on_message));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_ugm174_on_message, "uGm174_600/602::onMessage", g_base + kRvaHookUGm174OnMessage,
        kPrologueUGm174OnMessage, sizeof(kPrologueUGm174OnMessage),
        reinterpret_cast<void*>(&DispatchGimmickMessage<g_orig_ugm174_on_message, 0xE30U, 0xDB0U>),
        reinterpret_cast<void**>(&g_orig_ugm174_on_message));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_save_unlock_guild_card_bit, "save::unlockGuildCardBit", g_base + kRvaHookSaveUnlockGuildCardBit,
        kPrologueSaveUnlockGuildCardBit, sizeof(kPrologueSaveUnlockGuildCardBit),
        reinterpret_cast<void*>(&Detour_SaveUnlockGuildCardBit),
        reinterpret_cast<void**>(&g_orig_save_unlock_guild_card_bit));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_save_set_progress_bit, "save::setProgressBit", g_base + kRvaHookSaveSetProgressBit,
        kPrologueSaveSetProgressBit, sizeof(kPrologueSaveSetProgressBit),
        reinterpret_cast<void*>(&Detour_SaveSetProgressBit),
        reinterpret_cast<void**>(&g_orig_save_set_progress_bit));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_save_record_item_found, "save::recordItemFound", g_base + kRvaHookSaveRecordItemFound,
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
        arena, g_hk_squest_publish_stats, "sQuest::publishStats", g_base + kRvaHookSQuestPublishStats,
        kPrologueSQuestPublishStats, sizeof(kPrologueSQuestPublishStats),
        reinterpret_cast<void*>(&Detour_SQuestPublishStats),
        reinterpret_cast<void**>(&g_orig_squest_publish_stats));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_squest_monster_stat1708_c, "sQuest::monsterStat1708C", g_base + kRvaHookSQuestMonsterStat1708C,
        kPrologueSQuestMonsterStat1708C, sizeof(kPrologueSQuestMonsterStat1708C),
        reinterpret_cast<void*>(&Detour_SQuestMonsterStat1708C),
        reinterpret_cast<void**>(&g_orig_squest_monster_stat_1708c));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_squest_monster_stat170_d0, "sQuest::monsterStat170D0", g_base + kRvaHookSQuestMonsterStat170D0,
        kPrologueSQuestMonsterStat170D0, sizeof(kPrologueSQuestMonsterStat170D0),
        reinterpret_cast<void*>(&Detour_SQuestMonsterStat170D0),
        reinterpret_cast<void**>(&g_orig_squest_monster_stat_170d0));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_squest_monster_stat1709_c, "sQuest::monsterStat1709C", g_base + kRvaHookSQuestMonsterStat1709C,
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
        arena, g_hk_yokuryu_warp_on_enter, "cYokuryuWarp::onEnter", g_base + kRvaHookYokuryuWarpOnEnter,
        kPrologueYokuryuWarpOnEnter, sizeof(kPrologueYokuryuWarpOnEnter),
        reinterpret_cast<void*>(&Detour_YokuryuWarpOnEnter),
        reinterpret_cast<void**>(&g_orig_yokuryu_warp_on_enter));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_modoridama_update, "cActUseItemModoridama::onUpdate", g_base + kRvaHookModoridamaUpdate,
        kPrologueModoridamaUpdate, sizeof(kPrologueModoridamaUpdate),
        reinterpret_cast<void*>(&Detour_ModoridamaUpdate),
        reinterpret_cast<void**>(&g_orig_modoridama_update));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_suserdata_get_save, "sUserData::getSelectedSave", g_base + kRvaHookSUserDataGetSave,
        kPrologueSUserDataGetSave, sizeof(kPrologueSUserDataGetSave),
        reinterpret_cast<void*>(&Detour_SUserDataGetSave),
        reinterpret_cast<void**>(&g_orig_suserdata_get_save));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_act_gesture_on_eval, "cActGesture::onEval", g_base + kRvaHookActGestureOnEval,
        kPrologueActGestureOnEval, sizeof(kPrologueActGestureOnEval),
        reinterpret_cast<void*>(&Detour_ActGestureOnEval),
        reinterpret_cast<void**>(&g_orig_act_gesture_on_eval));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_act_pose_on_eval, "cActPose::onEval", g_base + kRvaHookActPoseOnEval,
        kPrologueActPoseOnEval, sizeof(kPrologueActPoseOnEval),
        reinterpret_cast<void*>(&Detour_ActPoseOnEval),
        reinterpret_cast<void**>(&g_orig_act_pose_on_eval));

    ok = ok && InstallDirectReplaceHook(
        g_hk_squest_inc_stat_action, "sQuest::incStatAction", g_base + kRvaHookSQuestIncStatAction,
        kPrologueSQuestIncStatAction, sizeof(kPrologueSQuestIncStatAction),
        reinterpret_cast<void*>(&Detour_SQuestIncrementIndexed<0x17118U>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_squest_add_monster_damage, "sQuest::addMonsterDamage", g_base + kRvaHookSQuestAddMonsterDamage,
        kPrologueSQuestAddMonsterDamage, sizeof(kPrologueSQuestAddMonsterDamage),
        reinterpret_cast<void*>(&Detour_SQuestAddMonsterDamage),
        reinterpret_cast<void**>(&g_orig_squest_add_monster_damage));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_wide_range_params, "PlMaster::wideRange human delivery", g_base + kRvaHookWideRangeParamsCall,
        kPrologueWideRangeParamsCall, sizeof(kPrologueWideRangeParamsCall),
        reinterpret_cast<void*>(&Detour_WideRangeParamsCall));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_cat_entrust, "PlMaster::catEntrust", g_base + kRvaHookCatEntrust,
        kPrologueCatEntrust, sizeof(kPrologueCatEntrust),
        reinterpret_cast<void*>(&Detour_CatEntrust),
        reinterpret_cast<void**>(&g_orig_cat_entrust));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_combat_state_packet, "uAiEm::broadcastCombatState packet", g_base + kRvaHookCombatStatePacketCall,
        kPrologueCombatStatePacketCall, sizeof(kPrologueCombatStatePacketCall),
        reinterpret_cast<void*>(&Detour_CombatStatePacketCall));

    ok = ok && InstallVirtualCallHook(
        arena, g_hk_quest_exit_immediate_return, "sQuest immediate return msg 0x47", g_base + kRvaHookQuestExitImmediateReturnCall,
        kPrologueQuestExitCall, sizeof(kPrologueQuestExitCall),
        reinterpret_cast<void*>(&Detour_QuestExitCall));

    ok = ok && InstallVirtualCallHook(
        arena, g_hk_quest_exit_return, "sQuest return msg 0x47", g_base + kRvaHookQuestExitReturnCall,
        kPrologueQuestExitCall, sizeof(kPrologueQuestExitCall),
        reinterpret_cast<void*>(&Detour_QuestExitCall));

    ok = ok && InstallVirtualCallHook(
        arena, g_hk_quest_exit_fail, "sQuest fail msg 0x47", g_base + kRvaHookQuestExitFailCall,
        kPrologueQuestExitCall, sizeof(kPrologueQuestExitCall),
        reinterpret_cast<void*>(&Detour_QuestExitCall));

    ok = ok && InstallVirtualCallHook(
        arena, g_hk_quest_exit_abandon, "sQuest abandon msg 0x47", g_base + kRvaHookQuestExitAbandonCall,
        kPrologueQuestExitCall, sizeof(kPrologueQuestExitCall),
        reinterpret_cast<void*>(&Detour_QuestExitCall));

    ok = ok && InstallVirtualCallHook(
        arena, g_hk_quest_exit_update, "sQuest update msg 0x47", g_base + kRvaHookQuestExitUpdateCall,
        kPrologueQuestExitCall, sizeof(kPrologueQuestExitCall),
        reinterpret_cast<void*>(&Detour_QuestExitCall));

    return ok;
}

bool RemoveInteractWorldHooks() {
    bool allRestored = true;
    allRestored = RemoveHook(g_hk_siege_area_action) && allRestored;
    allRestored = RemoveHook(g_hk_companion_progress_action) && allRestored;
    allRestored = RemoveHook(g_hk_companion_exit_action) && allRestored;
    allRestored = RemoveHook(g_hk_companion_dismiss_action) && allRestored;
    allRestored = RemoveHook(g_hk_gimmick_collision_message) && allRestored;
    allRestored = RemoveHook(g_hk_capture_net_hit) && allRestored;
    allRestored = RemoveHook(g_hk_quest_exit_receiver5) && allRestored;
    allRestored = RemoveHook(g_hk_quest_exit_receiver4) && allRestored;
    allRestored = RemoveHook(g_hk_quest_exit_receiver3) && allRestored;
    allRestored = RemoveHook(g_hk_quest_exit_receiver2) && allRestored;
    allRestored = RemoveHook(g_hk_quest_exit_receiver1) && allRestored;
    allRestored = RemoveHook(g_hk_siege_area_commit) && allRestored;
    allRestored = RemoveHook(g_hk_wide_range_recipient_controller) && allRestored;
    allRestored = RemoveHook(g_hk_player_stage_state_actor) && allRestored;
    allRestored = RemoveHook(g_hk_companion_exit) && allRestored;
    allRestored = RemoveHook(g_hk_stage_quest_flag) && allRestored;
    allRestored = RemoveHook(g_hk_companion_progress) && allRestored;
    allRestored = RemoveHook(g_hk_stage_item_action) && allRestored;
    allRestored = RemoveHook(g_hk_stage_area_release) && allRestored;
    allRestored = RemoveHook(g_hk_companion_dismiss) && allRestored;
    allRestored = RemoveHook(g_hk_siege_area_read) && allRestored;
    allRestored = RemoveHook(g_hk_stage_actor_update) && allRestored;
    allRestored = RemoveHook(g_hk_siege_area_enter) && allRestored;
    allRestored = RemoveHook(g_hk_siege_area_release) && allRestored;
    allRestored = RemoveHook(g_hk_timeline_companion_flags) && allRestored;
    allRestored = RemoveHook(g_hk_timeline_companion_event) && allRestored;
    allRestored = RemoveHook(g_hk_timeline_stage_transaction) && allRestored;
    allRestored = RemoveHook(g_hk_gimmick_collision_receiver) && allRestored;
    allRestored = RemoveHook(g_hk_wide_range_item_prompt) && allRestored;
    allRestored = RemoveHook(g_hk_wide_range_item_result) && allRestored;
    allRestored = RemoveHook(g_hk_wide_range_item_stat) && allRestored;
    allRestored = RemoveHook(g_hk_timeline_companion_flag) && allRestored;
    allRestored = RemoveHook(g_hk_wide_range_item_actor) && allRestored;
    allRestored = RemoveHook(g_hk_squest_add_monster_damage) && allRestored;
    allRestored = RemoveHook(g_hk_squest_inc_stat_action) && allRestored;
    allRestored = RemoveHook(g_hk_act_pose_on_eval) && allRestored;
    allRestored = RemoveHook(g_hk_act_gesture_on_eval) && allRestored;
    allRestored = RemoveHook(g_hk_suserdata_get_save) && allRestored;
    allRestored = RemoveHook(g_hk_modoridama_update) && allRestored;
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
    allRestored = RemoveHook(g_hk_current_companion) && allRestored;
    allRestored = RemoveHook(g_hk_wide_range_controller_delivery) && allRestored;
    allRestored = RemoveHook(g_hk_wide_range_native_target) && allRestored;
    allRestored = RemoveHook(g_hk_ticket_create_info_extras) && allRestored;
    allRestored = RemoveHook(g_hk_stage_phase_owner) && allRestored;
    allRestored = RemoveHook(g_hk_clear_guide_target) && allRestored;
    allRestored = RemoveHook(g_hk_ugmbattery_move) && allRestored;
    allRestored = RemoveHook(g_hk_ugm030_008_on_message) && allRestored;
    allRestored = RemoveHook(g_hk_ugm030_201_on_message) && allRestored;
    allRestored = RemoveHook(g_hk_ugm034_on_message) && allRestored;
    allRestored = RemoveHook(g_hk_ugm174_on_message) && allRestored;
    allRestored = RemoveHook(g_hk_tick_submit_tickets) && allRestored;
    allRestored = RemoveHook(g_hk_save_serialize_slot) && allRestored;
    allRestored = RemoveHook(g_hk_suserdata_pack_slots) && allRestored;
    allRestored = RemoveHook(g_hk_plmaster_send_packet) && allRestored;
    allRestored = RemoveHook(g_hk_plmaster_send_item_present_request) && allRestored;
    allRestored = RemoveHook(g_hk_smhnetwork_dispatch_packet) && allRestored;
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
    allRestored = RemoveHook(g_hk_capture_first_controller) && allRestored;
    allRestored = RemoveHook(g_hk_capture_second_controller) && allRestored;
    allRestored = RemoveHook(g_hk_npc_mode_controller) && allRestored;
    allRestored = RemoveHook(g_hk_npc_service_unlock_save) && allRestored;
    allRestored = RemoveHook(g_hk_companion_view_controller) && allRestored;
    allRestored = RemoveHook(g_hk_companion_view) && allRestored;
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
    allRestored = RemoveHook(g_hk_capture_first_actor) && allRestored;
    allRestored = RemoveHook(g_hk_capture_second_actor) && allRestored;
    allRestored = RemoveHook(g_hk_ballista_action) && allRestored;
    allRestored = RemoveHook(g_hk_viewed_ballista_ammo_first) && allRestored;
    allRestored = RemoveHook(g_hk_viewed_ballista_ammo_second) && allRestored;
    allRestored = RemoveHook(g_hk_battery_yaw) && allRestored;
    allRestored = RemoveHook(g_hk_battery_pitch) && allRestored;
    allRestored = RemoveHook(g_hk_can_carve) && allRestored;
    allRestored = RemoveHook(g_hk_retire_carve_resource) && allRestored;
    allRestored = RemoveHook(g_hk_world_camp_operation) && allRestored;
    allRestored = RemoveHook(g_hk_sactbtn_move) && allRestored;
    allRestored = RemoveHook(g_hk_sactbtn_unregister) && allRestored;
    allRestored = RemoveHook(g_hk_uenemy_life_ride_request) && allRestored;
    allRestored = RemoveHook(g_hk_splayer_set_area_slot) && allRestored;
    allRestored = RemoveHook(g_hk_ugm000_on_message) && allRestored;
    allRestored = RemoveHook(g_hk_uanimal036_on_message) && allRestored;
    allRestored = RemoveHook(g_hk_uanimal036_update_aim_col) && allRestored;
    allRestored = RemoveHook(g_hk_ugimmick_on_message) && allRestored;
    allRestored = RemoveHook(g_hk_modify_item_pouch) && allRestored;
    allRestored = RemoveHook(g_hk_uplayer_consume_item) && allRestored;
    allRestored = RemoveHook(g_hk_wide_range_params) && allRestored;
    allRestored = RemoveHook(g_hk_cat_entrust) && allRestored;
    allRestored = RemoveHook(g_hk_combat_state_packet) && allRestored;
    allRestored = RemoveHook(g_hk_quest_exit_immediate_return) && allRestored;
    allRestored = RemoveHook(g_hk_quest_exit_return) && allRestored;
    allRestored = RemoveHook(g_hk_quest_exit_fail) && allRestored;
    allRestored = RemoveHook(g_hk_quest_exit_abandon) && allRestored;
    allRestored = RemoveHook(g_hk_quest_exit_update) && allRestored;
    allRestored = RemoveHook(g_hk_request_item) && allRestored;
    allRestored = RemoveHook(g_hk_request_gesture) && allRestored;
    allRestored = RemoveHook(g_hk_lobby_finalize) && allRestored;
    allRestored = RemoveHook(g_hk_stage_finalize) && allRestored;
    return allRestored;
}

} // namespace mhw_ally
