// ============================================================================
//  HUD & UI Hooks (uMhGUI, sMhGUI, Radial, Craft, Chat & Transitions)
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
#include "mhw_ally/engine/hooks/hud_ui_rvas.h"
#include "mhw_ally/engine/hooks/player_combat_rvas.h"

#include <intrin.h>
#include <algorithm>

namespace mhw_ally {

FnSChatShowMsg_t          g_orig_schat_show_message          = nullptr;

namespace {

constexpr std::uint8_t kPrologueGuiTransitionCopy[15] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x48, 0x89, 0x7C, 0x24, 0x18};

constexpr std::uint8_t kPrologueTransitionAction[14] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x70, 0x48, 0x8B, 0xD9, 0x48, 0x89, 0x7C, 0x24, 0x68};

constexpr std::uint8_t kPrologueGuiTransitionQueueDefault[5] = {0xE8, 0x23, 0x81, 0xFF, 0xFF};

constexpr std::uint8_t kPrologueGuiTransitionQueueAlternate[5] = {0xE8, 0xCC, 0x82, 0xFF, 0xFF};

constexpr std::uint8_t kPrologueGuiTransitionOpen[5] = {0xE8, 0x22, 0xDF, 0x4D, 0x00};

constexpr std::uint8_t kProloguePouchCampHudRefresh[5] = {0xE8, 0xC6, 0xA9, 0x24, 0x00};

constexpr std::uint8_t kPrologueTransitionQueueActor[5] = {0xE8, 0x1C, 0xC0, 0x3B, 0x00};

constexpr std::uint8_t kPrologueHudStatusController[5] = {0xE8, 0xE3, 0x67, 0xC0, 0xFF};

constexpr std::uint8_t kPrologueHudSelectionController[5] = {0xE8, 0x59, 0x0C, 0xB8, 0xFF};

constexpr std::uint8_t kPrologueUGuiHudSlingerApplyMsg[20] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20
};

constexpr std::uint8_t kPrologueSMhGuiShowPopIcon[16] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0xD9, 0x48, 0x8B, 0xFA
};

constexpr std::uint8_t kPrologueSMhGuiHidePopIcon[15] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x80, 0x79, 0x30, 0x00, 0x48, 0x8B, 0xD9, 0x75, 0x09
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

constexpr std::uint8_t kPrologueUGuiCraftExecute[17] = {
    0x48, 0x89, 0x74, 0x24, 0x20, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x80, 0xB9, 0x7D, 0x2B, 0x00, 0x00, 0x00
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

constexpr std::uint8_t kPrologueSMhGuiSelectAmmo[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x8B, 0xFA, 0x48, 0x8B, 0xD9
};

constexpr std::uint8_t kPrologueHudItemWinPaintAmmo[17] = {
    0x40, 0x53, 0x41, 0x54, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x50, 0x48, 0x8B, 0x81, 0x48, 0x45, 0x00, 0x00
};

constexpr std::uint8_t kPrologueRadialItemController[5] = {
    0xE8, 0xF4, 0xB3, 0xEB, 0xFF
};

constexpr std::uint8_t kPrologueItemHudController[5] = {
    0xE8, 0x59, 0x9F, 0xB7, 0xFF
};

constexpr std::uint8_t kProloguePopIconController[5] = {
    0xE8, 0x8E, 0x19, 0x72, 0x01
};

constexpr std::uint8_t kPrologueAreaHintController[5] = {
    0xE8, 0x77, 0xF3, 0x71, 0x01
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

constexpr std::uint8_t kProloguePopIconUpdate[20] = {
    0x48, 0x89, 0x5C, 0x24, 0x20, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x48, 0x8B, 0x0D, 0x3C, 0xB0, 0xD8, 0x04
};

constexpr std::uint8_t kPrologueViewedAssistChat[5] = {
    0xE8, 0x3F, 0xFE, 0x98, 0x00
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

constexpr std::uint8_t kPrologueSaveSetTutorialBit[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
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

InlineHook g_hk_hud_item_win_paint_ammo;

InlineHook g_hk_ugui_craft_execute;

InlineHook g_hk_smhgui_select_ammo;

InlineHook g_hk_pouch_camp_hud_refresh;

InlineHook g_hk_radial_item_controller;

InlineHook g_hk_item_hud_controller;

InlineHook g_hk_pop_icon_controller;

InlineHook g_hk_area_hint_controller;

InlineHook g_hk_pop_icon_view;

InlineHook g_hk_area_hint_view;

InlineHook g_hk_item_hud_view;

InlineHook g_hk_pop_icon_update;

InlineHook g_hk_viewed_assist_chat;

InlineHook g_hk_gui_transition_copy;

InlineHook g_hk_transition_action;

InlineHook g_hk_gui_transition_queue_default;

InlineHook g_hk_gui_transition_queue_alternate;

InlineHook g_hk_gui_transition_open;

InlineHook g_hk_transition_queue_actor;

InlineHook g_hk_hud_status_controller;

InlineHook g_hk_hud_selection_controller;

InlineHook g_hk_sactbtn_hud_reset;

InlineHook g_hk_sactbtn_hud_set_vis;

InlineHook g_hk_smhgui_actbtn_cycle_icon;

InlineHook g_hk_sotomo_actbtn_popup;

InlineHook g_hk_save_set_tutorial_bit;

InlineHook g_hk_smhgui_notify;

InlineHook g_hk_smhgui_popup;

InlineHook g_hk_smhgui_popup2;

InlineHook g_hk_smhgui_item_toast;

InlineHook g_hk_smhgui_open_start_menu;

InlineHook g_hk_smhgui_display_popup;

InlineHook g_hk_copy_hud_notification;

InlineHook g_hk_receive_hud_notification;

InlineHook g_hk_hud_event_code;

InlineHook g_hk_popup_companion_check;

InlineHook g_hk_popup_companion_use;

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

InlineHook g_hk_schat_auto_shoutout;

InlineHook g_hk_schat_show_message;

InlineHook g_hk_schat_wide_range_msg;

InlineHook g_hk_schat_wishlist_progress;

FnUGuiCraftExecute_t      g_orig_ugui_craft_execute          = nullptr;

FnSMhGuiSelectAmmo_t      g_orig_smhgui_select_ammo          = nullptr;

FnVoidPtr_t g_orig_sactbtn_hud_reset = nullptr;

FnSPlayerNotifyHitB_t g_orig_smhgui_actbtn_cycle_icon = nullptr;

FnSOtomoActBtnPopup_t g_orig_sotomo_actbtn_popup = nullptr;

FnSaveSetTutorialBit_t    g_orig_save_set_tutorial_bit       = nullptr;

InlineHook g_hk_umhgui_move;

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

InlineHook g_hk_ugui_hud_slinger_apply_msg;

FnUGuiHudSlingerApplyMsg_t g_orig_ugui_hud_slinger_apply_msg = nullptr;

InlineHook g_hk_smhgui_show_pop_icon;

FnSMhGuiShowPopIcon_t g_orig_smhgui_show_pop_icon = nullptr;

InlineHook g_hk_smhgui_hide_pop_icon;

InlineHook g_hk_radial_craft_can_make;

FnRadialCraftCanMake_t g_orig_radial_craft_can_make = nullptr;

InlineHook g_hk_radial_craft_setup;

FnRadialCraftSetup_t g_orig_radial_craft_setup = nullptr;

InlineHook g_hk_radial_craft_run;

FnRadialCraftRun_t g_orig_radial_craft_run = nullptr;

FnSMhGuiNotify_t          g_orig_smhgui_notify               = nullptr;

FnSMhGuiPopup_t           g_orig_smhgui_popup                = nullptr;

FnSMhGuiPopup2_t          g_orig_smhgui_popup2               = nullptr;

FnSMhGuiItemToast_t       g_orig_smhgui_item_toast           = nullptr;

FnSMhGuiOpenStartMenu_t    g_orig_smhgui_open_start_menu     = nullptr;

FnSMhGuiDisplayPopup_t     g_orig_smhgui_display_popup       = nullptr;

FnSChatAutoShout_t        g_orig_schat_auto_shoutout         = nullptr;

using FnSChatWishlistProgress_t = void(__fastcall*)(
    void* sChat, std::int32_t slot, std::int32_t current, std::int32_t required, std::uint32_t itemId, std::uint8_t completed);

FnSChatWideRangeMsg_t      g_orig_schat_wide_range_msg       = nullptr;

FnSChatWishlistProgress_t  g_orig_schat_wishlist_progress    = nullptr;

FnVoidPtr_t                     g_orig_hud_item_win_paint_ammo     = nullptr;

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
    SanitizeHudNameHeadEntries(gui);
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

void __fastcall Detour_UGuiHudSlingerApplyMsg(void* gui, void* slingerHolder, std::int32_t mode) {
    DetourActiveGuard guard;
    void* ownerPl = slingerHolder ? CRefAt<void*>(slingerHolder, kOffSlingerHolderOwner) : nullptr;
    void* viewedPl = ResolveViewFocusPlayer();
    if (ownerPl && viewedPl && ownerPl != viewedPl) return;
    g_orig_ugui_hud_slinger_apply_msg(gui, slingerHolder, mode);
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

FnVoidPtr_t g_orig_pop_icon_update = nullptr;

void __fastcall Detour_PopIconUpdate(void* widget) {
    DetourActiveGuard guard;
    HudFocusScope view(CurrentViewFocusContext());
    g_orig_pop_icon_update(widget);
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

void __fastcall Detour_SaveSetTutorialBit(void* save, std::uint32_t bit) {
    DetourActiveGuard guard;
    if (CurrentContextCanWritePersistentSave() || IsWorkingSave(save)) {
        g_orig_save_set_tutorial_bit(save, bit);
    }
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

} // namespace

bool InstallHudUiHooks(HookArena& arena) {
    bool ok = true;
    ok = ok && InstallTrampolineHook(
        arena, g_hk_smhgui_select_ammo, "sMhGUI::selectAmmoItem", g_base + kRvaHookSMhGuiSelectAmmoItem,
        kPrologueSMhGuiSelectAmmo, sizeof(kPrologueSMhGuiSelectAmmo),
        reinterpret_cast<void*>(&Detour_SMhGuiSelectAmmoItem),
        reinterpret_cast<void**>(&g_orig_smhgui_select_ammo));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hud_item_win_paint_ammo, "uGUIHudItemWindow::paintAmmo", g_base + kRvaHookHudItemWinPaintAmmo,
        kPrologueHudItemWinPaintAmmo, sizeof(kPrologueHudItemWinPaintAmmo),
        reinterpret_cast<void*>(&Detour_HudItemWinPaintAmmo),
        reinterpret_cast<void**>(&g_orig_hud_item_win_paint_ammo));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_ugui_craft_execute, "uGUICraft::executeCraft", g_base + kRvaHookUGuiCraftExecute,
        kPrologueUGuiCraftExecute, sizeof(kPrologueUGuiCraftExecute),
        reinterpret_cast<void*>(&Detour_UGuiCraftExecute),
        reinterpret_cast<void**>(&g_orig_ugui_craft_execute));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_pouch_camp_hud_refresh, "Pouch camp HUD refresh", g_base + kRvaHookPouchCampHudRefresh,
        kProloguePouchCampHudRefresh, sizeof(kProloguePouchCampHudRefresh),
        reinterpret_cast<void*>(&Detour_PouchCampHudRefresh));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_radial_item_controller, "RadialItem native controller", g_base + kRvaHookRadialItemController,
        kPrologueRadialItemController, sizeof(kPrologueRadialItemController),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_item_hud_controller, "ItemHud native controller", g_base + kRvaHookItemHudController,
        kPrologueItemHudController, sizeof(kPrologueItemHudController),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_pop_icon_controller, "PopIcon native controller", g_base + kRvaHookPopIconController,
        kProloguePopIconController, sizeof(kProloguePopIconController),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_area_hint_controller, "AreaHint native controller", g_base + kRvaHookAreaHintController,
        kPrologueAreaHintController, sizeof(kPrologueAreaHintController),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_pop_icon_view, "PopIconView", g_base + kRvaHookPopIconView,
        kProloguePopIconView, sizeof(kProloguePopIconView),
        reinterpret_cast<void*>(&Detour_ViewedActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_area_hint_view, "AreaHintView", g_base + kRvaHookAreaHintView,
        kPrologueAreaHintView, sizeof(kPrologueAreaHintView),
        reinterpret_cast<void*>(&Detour_ViewedActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_item_hud_view, "ItemHudView", g_base + kRvaHookItemHudView,
        kPrologueItemHudView, sizeof(kPrologueItemHudView),
        reinterpret_cast<void*>(&Detour_ViewedActor));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_pop_icon_update, "PopIcon viewed native update", g_base + kRvaHookPopIconUpdate,
        kProloguePopIconUpdate, sizeof(kProloguePopIconUpdate),
        reinterpret_cast<void*>(&Detour_PopIconUpdate),
        reinterpret_cast<void**>(&g_orig_pop_icon_update), 16U);

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_viewed_assist_chat, "Assist chat viewed actor", g_base + kRvaHookViewedAssistChat,
        kPrologueViewedAssistChat, sizeof(kPrologueViewedAssistChat),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_gui_transition_copy, "Gui Transition Copy", g_base + kRvaHookGuiTransitionCopy,
        kPrologueGuiTransitionCopy, sizeof(kPrologueGuiTransitionCopy),
        reinterpret_cast<void*>(&Detour_GuiTransitionCopy), reinterpret_cast<void**>(&g_orig_gui_transition_copy));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_transition_action, "Transition Action", g_base + kRvaHookTransitionAction,
        kPrologueTransitionAction, sizeof(kPrologueTransitionAction),
        reinterpret_cast<void*>(&Detour_TransitionAction), reinterpret_cast<void**>(&g_orig_transition_action));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_gui_transition_queue_default, "Gui Transition Queue Default", g_base + kRvaHookGuiTransitionQueueDefault,
        kPrologueGuiTransitionQueueDefault, sizeof(kPrologueGuiTransitionQueueDefault),
        reinterpret_cast<void*>(&Detour_QueueActorGuiTransition<kRvaFnGuiTransitionDefault>));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_gui_transition_queue_alternate, "Gui Transition Queue Alternate", g_base + kRvaHookGuiTransitionQueueAlternate,
        kPrologueGuiTransitionQueueAlternate, sizeof(kPrologueGuiTransitionQueueAlternate),
        reinterpret_cast<void*>(&Detour_QueueActorGuiTransition<kRvaFnGuiTransitionAlternate>));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_gui_transition_open, "Gui Transition Open", g_base + kRvaHookGuiTransitionOpen,
        kPrologueGuiTransitionOpen, sizeof(kPrologueGuiTransitionOpen),
        reinterpret_cast<void*>(&DispatchActorGuiTransition));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_transition_queue_actor, "Transition Queue Actor", g_base + kRvaHookTransitionQueueActor,
        kPrologueTransitionQueueActor, sizeof(kPrologueTransitionQueueActor),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_hud_status_controller, "Hud Status Controller", g_base + kRvaHookHudStatusController,
        kPrologueHudStatusController, sizeof(kPrologueHudStatusController),
        reinterpret_cast<void*>(&Detour_LocalController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_hud_selection_controller, "Hud Selection Controller", g_base + kRvaHookHudSelectionController,
        kPrologueHudSelectionController, sizeof(kPrologueHudSelectionController),
        reinterpret_cast<void*>(&Detour_LocalController));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_sactbtn_hud_reset, "sActBtnHud::reset", g_base + kRvaHookSActBtnHudReset,
        kPrologueSActBtnHudReset, sizeof(kPrologueSActBtnHudReset),
        reinterpret_cast<void*>(&Detour_SActBtnHudReset),
        reinterpret_cast<void**>(&g_orig_sactbtn_hud_reset));

    ok = ok && InstallDirectReplaceHook(
        g_hk_sactbtn_hud_set_vis, "sActBtnHud::setVis", g_base + kRvaHookSActBtnHudSetVis,
        kPrologueSActBtnHudSetVis, sizeof(kPrologueSActBtnHudSetVis),
        reinterpret_cast<void*>(&Detour_SActBtnHudSetVis));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_smhgui_actbtn_cycle_icon, "sMhGUI::actBtnCycleIcon", g_base + kRvaHookSMhGuiActBtnCycleIcon,
        kPrologueSMhGuiActBtnCycleIcon, sizeof(kPrologueSMhGuiActBtnCycleIcon),
        reinterpret_cast<void*>(&Detour_SMhGuiActBtnCycleIcon),
        reinterpret_cast<void**>(&g_orig_smhgui_actbtn_cycle_icon));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_popup_companion_check, "sOtomo popup companion check", g_base + kRvaHookPopupCompanionCheck,
        kProloguePopupCompanionCheck, sizeof(kProloguePopupCompanionCheck), reinterpret_cast<void*>(&Detour_PopupCompanion));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_popup_companion_use, "sOtomo popup companion target", g_base + kRvaHookPopupCompanionUse,
        kProloguePopupCompanionUse, sizeof(kProloguePopupCompanionUse), reinterpret_cast<void*>(&Detour_PopupCompanion));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_sotomo_actbtn_popup, "sOtomo::showActBtnPopup", g_base + kRvaHookSOtomoActBtnPopup,
        kPrologueSOtomoActBtnPopup, sizeof(kPrologueSOtomoActBtnPopup),
        reinterpret_cast<void*>(&Detour_SOtomoActBtnPopup),
        reinterpret_cast<void**>(&g_orig_sotomo_actbtn_popup));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_save_set_tutorial_bit, "save::setTutorialBit", g_base + kRvaHookSaveSetTutorialBit,
        kPrologueSaveSetTutorialBit, sizeof(kPrologueSaveSetTutorialBit),
        reinterpret_cast<void*>(&Detour_SaveSetTutorialBit),
        reinterpret_cast<void**>(&g_orig_save_set_tutorial_bit));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_smhgui_notify, "sMhGUI::notify", g_base + kRvaHookSMhGuiNotify,
        kPrologueSMhGuiNotify, sizeof(kPrologueSMhGuiNotify),
        reinterpret_cast<void*>(&Detour_SMhGuiNotify),
        reinterpret_cast<void**>(&g_orig_smhgui_notify));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_smhgui_popup, "sMhGUI::popup", g_base + kRvaHookSMhGuiPopup,
        kPrologueSMhGuiPopup, sizeof(kPrologueSMhGuiPopup),
        reinterpret_cast<void*>(&Detour_SMhGuiPopup),
        reinterpret_cast<void**>(&g_orig_smhgui_popup));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_smhgui_popup2, "sMhGUI::popup2", g_base + kRvaHookSMhGuiPopup2,
        kPrologueSMhGuiPopup2, sizeof(kPrologueSMhGuiPopup2),
        reinterpret_cast<void*>(&Detour_SMhGuiPopup2),
        reinterpret_cast<void**>(&g_orig_smhgui_popup2));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_smhgui_item_toast, "sMhGUI::itemToast", g_base + kRvaHookSMhGuiItemToast,
        kPrologueSMhGuiItemToast, sizeof(kPrologueSMhGuiItemToast),
        reinterpret_cast<void*>(&Detour_SMhGuiItemToast),
        reinterpret_cast<void**>(&g_orig_smhgui_item_toast));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_smhgui_open_start_menu, "sMhGUI::openStartMenu", g_base + kRvaHookSMhGuiOpenStartMenu,
        kPrologueSMhGuiOpenStartMenu, sizeof(kPrologueSMhGuiOpenStartMenu),
        reinterpret_cast<void*>(&Detour_SMhGuiOpenStartMenu),
        reinterpret_cast<void**>(&g_orig_smhgui_open_start_menu));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_smhgui_display_popup, "sMhGUI::displayPopup", g_base + kRvaHookSMhGuiDisplayPopup,
        kPrologueSMhGuiDisplayPopup, sizeof(kPrologueSMhGuiDisplayPopup),
        reinterpret_cast<void*>(&Detour_SMhGuiDisplayPopup),
        reinterpret_cast<void**>(&g_orig_smhgui_display_popup));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_copy_hud_notification, "sMhGUI notification closure copy", g_base + kRvaHookCopyHudNotification,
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

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hud_message, "uMhGUI::onMessage", g_base + kRvaHookHudMessage,
        kPrologueHudMessage, sizeof(kPrologueHudMessage),
        reinterpret_cast<void*>(&Detour_HudMessage), reinterpret_cast<void**>(&g_orig_hud_message));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hud_tutorial_message, "uGUIHudTutorial::onMessage", g_base + kRvaHookHudTutorialMessage,
        kPrologueHudTutorialMessage, sizeof(kPrologueHudTutorialMessage),
        reinterpret_cast<void*>(&Detour_HudTutorialMessage), reinterpret_cast<void**>(&g_orig_hud_tutorial_message));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hud_tutorial_parts_message, "uGUIHudTutorialParts::onMessage", g_base + kRvaHookHudTutorialPartsMessage,
        kPrologueHudTutorialPartsMessage, sizeof(kPrologueHudTutorialPartsMessage),
        reinterpret_cast<void*>(&Detour_HudTutorialPartsMessage), reinterpret_cast<void**>(&g_orig_hud_tutorial_parts_message));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_schedule_hud_operation, "sMhGUI::scheduleOperation", g_base + kRvaHookScheduleHudOperation,
        kPrologueScheduleHudOperation, sizeof(kPrologueScheduleHudOperation),
        reinterpret_cast<void*>(&Detour_ScheduleHudOperation), reinterpret_cast<void**>(&g_orig_schedule_hud_operation));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hud_close, "sMhGUI::close", g_base + kRvaHookHudClose,
        kPrologueHudClose, sizeof(kPrologueHudClose),
        reinterpret_cast<void*>(&Detour_HudClose), reinterpret_cast<void**>(&g_orig_hud_close));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hud_icon_barter_tick, "HudIconBarterTick", g_base + kRvaHookHudIconBarterTick,
        kPrologueHudIconBarterTick, sizeof(kPrologueHudIconBarterTick),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_icon_barter_tick>), reinterpret_cast<void**>(&g_orig_hud_icon_barter_tick));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hud_photo_input, "HudPhotoInput", g_base + kRvaHookHudPhotoInput,
        kPrologueHudPhotoInput, sizeof(kPrologueHudPhotoInput),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_photo_input>), reinterpret_cast<void**>(&g_orig_hud_photo_input), 12U);

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hud_item_base_tick, "HudItemBaseTick", g_base + kRvaHookHudItemBaseTick,
        kPrologueHudItemBaseTick, sizeof(kPrologueHudItemBaseTick),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_item_base_tick>), reinterpret_cast<void**>(&g_orig_hud_item_base_tick));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hud_tutorial_tick, "HudTutorialTick", g_base + kRvaHookHudTutorialTick,
        kPrologueHudTutorialTick, sizeof(kPrologueHudTutorialTick),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_tutorial_tick>), reinterpret_cast<void**>(&g_orig_hud_tutorial_tick));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hud_tutorial_parts_tick, "HudTutorialPartsTick", g_base + kRvaHookHudTutorialPartsTick,
        kPrologueHudTutorialPartsTick, sizeof(kPrologueHudTutorialPartsTick),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_tutorial_parts_tick>), reinterpret_cast<void**>(&g_orig_hud_tutorial_parts_tick));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hud_character_model, "HudCharacterModel", g_base + kRvaHookHudCharacterModel,
        kPrologueHudCharacterModel, sizeof(kPrologueHudCharacterModel),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_character_model>),
        reinterpret_cast<void**>(&g_orig_hud_character_model), 16U);

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hud_select_window_tick, "HudSelectWindowTick", g_base + kRvaHookHudSelectWindowTick,
        kPrologueHudSelectWindowTick, sizeof(kPrologueHudSelectWindowTick),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_select_window_tick>),
        reinterpret_cast<void**>(&g_orig_hud_select_window_tick));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hud_select_window_load, "HudSelectWindowLoad", g_base + kRvaHookHudSelectWindowLoad,
        kPrologueHudSelectWindowLoad, sizeof(kPrologueHudSelectWindowLoad),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_select_window_load>),
        reinterpret_cast<void**>(&g_orig_hud_select_window_load));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hud_select_window_cleanup, "HudSelectWindowCleanup", g_base + kRvaHookHudSelectWindowCleanup,
        kPrologueHudSelectWindowCleanup, sizeof(kPrologueHudSelectWindowCleanup),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_select_window_cleanup>),
        reinterpret_cast<void**>(&g_orig_hud_select_window_cleanup));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_hud_select_window_cleanup_fade, "HudSelectWindowCleanupFade", g_base + kRvaHookHudSelectWindowCleanupFade,
        kPrologueHudSelectWindowCleanupFade, sizeof(kPrologueHudSelectWindowCleanupFade),
        reinterpret_cast<void*>(&LoadActorProjectionRcx));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_hud_select_window_start_fade, "HudSelectWindowStartFade", g_base + kRvaHookHudSelectWindowStartFade,
        kPrologueHudSelectWindowStartFade, sizeof(kPrologueHudSelectWindowStartFade),
        reinterpret_cast<void*>(&LoadActorProjectionRcx));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_hud_select_window_end_fade, "HudSelectWindowEndFade", g_base + kRvaHookHudSelectWindowEndFade,
        kPrologueHudSelectWindowEndFade, sizeof(kPrologueHudSelectWindowEndFade),
        reinterpret_cast<void*>(&LoadActorProjectionRcx));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hud_select_window_queue, "HudSelectWindowQueue", g_base + kRvaHookHudSelectWindowQueue,
        kPrologueHudSelectWindowQueue, sizeof(kPrologueHudSelectWindowQueue),
        reinterpret_cast<void*>(&Detour_QueueSelectWindow),
        reinterpret_cast<void**>(&g_orig_hud_select_window_queue));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hud_photo_setup, "HudPhotoSetup", g_base + kRvaHookHudPhotoSetup,
        kPrologueHudPhotoSetup, sizeof(kPrologueHudPhotoSetup),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_photo_setup>),
        reinterpret_cast<void**>(&g_orig_hud_photo_setup));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hud_customize_setup, "HudCustomizeSetup", g_base + kRvaHookHudCustomizeSetup,
        kPrologueHudCustomizeSetup, sizeof(kPrologueHudCustomizeSetup),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_customize_setup>),
        reinterpret_cast<void**>(&g_orig_hud_customize_setup));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hud_talk_choice_setup, "HudTalkChoiceSetup", g_base + kRvaHookHudTalkChoiceSetup,
        kPrologueHudTalkChoiceSetup, sizeof(kPrologueHudTalkChoiceSetup),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_talk_choice_setup>),
        reinterpret_cast<void**>(&g_orig_hud_talk_choice_setup));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hud_login_bonus_setup, "HudLoginBonusSetup", g_base + kRvaHookHudLoginBonusSetup,
        kPrologueHudLoginBonusSetup, sizeof(kPrologueHudLoginBonusSetup),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_login_bonus_setup>),
        reinterpret_cast<void**>(&g_orig_hud_login_bonus_setup), 9U);

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hud_start_menu_icon_setup, "HudStartMenuIconSetup", g_base + kRvaHookHudStartMenuIconSetup,
        kPrologueHudStartMenuIconSetup, sizeof(kPrologueHudStartMenuIconSetup),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_start_menu_icon_setup>),
        reinterpret_cast<void**>(&g_orig_hud_start_menu_icon_setup), 13U);

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hud_quest_info_setup, "HudQuestInfoSetup", g_base + kRvaHookHudQuestInfoSetup,
        kPrologueHudQuestInfoSetup, sizeof(kPrologueHudQuestInfoSetup),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_quest_info_setup>),
        reinterpret_cast<void**>(&g_orig_hud_quest_info_setup));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hud_item_base_setup, "HudItemBaseSetup", g_base + kRvaHookHudItemBaseSetup,
        kPrologueHudItemBaseSetup, sizeof(kPrologueHudItemBaseSetup),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_item_base_setup>),
        reinterpret_cast<void**>(&g_orig_hud_item_base_setup), 12U);

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hud_quest_info_tick, "HudQuestInfoTick", g_base + kRvaHookHudQuestInfoTick,
        kPrologueHudQuestInfoTick, sizeof(kPrologueHudQuestInfoTick),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_quest_info_tick>),
        reinterpret_cast<void**>(&g_orig_hud_quest_info_tick), 10U);

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hud_voice_chat_tick, "HudVoiceChatTick", g_base + kRvaHookHudVoiceChatTick,
        kPrologueHudVoiceChatTick, sizeof(kPrologueHudVoiceChatTick),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_voice_chat_tick>), reinterpret_cast<void**>(&g_orig_hud_voice_chat_tick));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hud_radar_tick, "HudRadarTick", g_base + kRvaHookHudRadarTick,
        kPrologueHudRadarTick, sizeof(kPrologueHudRadarTick),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_radar_tick>), reinterpret_cast<void**>(&g_orig_hud_radar_tick));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hud_pop_icon_tick, "HudPopIconTick", g_base + kRvaHookHudPopIconTick,
        kPrologueHudPopIconTick, sizeof(kPrologueHudPopIconTick),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_pop_icon_tick>), reinterpret_cast<void**>(&g_orig_hud_pop_icon_tick));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hud_target_camera_show, "HudTargetCameraShow", g_base + kRvaHookHudTargetCameraShow,
        kPrologueHudTargetCameraShow, sizeof(kPrologueHudTargetCameraShow),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_target_camera_show>), reinterpret_cast<void**>(&g_orig_hud_target_camera_show));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hud_target_camera_update, "HudTargetCameraUpdate", g_base + kRvaHookHudTargetCameraUpdate,
        kPrologueHudTargetCameraUpdate, sizeof(kPrologueHudTargetCameraUpdate),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_target_camera_update>), reinterpret_cast<void**>(&g_orig_hud_target_camera_update));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hud_target_camera_activate, "HudTargetCameraActivate", g_base + kRvaHookHudTargetCameraActivate,
        kPrologueHudTargetCameraActivate, sizeof(kPrologueHudTargetCameraActivate),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_target_camera_activate>), reinterpret_cast<void**>(&g_orig_hud_target_camera_activate));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hud_target_camera_setup, "HudTargetCameraSetup", g_base + kRvaHookHudTargetCameraSetup,
        kPrologueHudTargetCameraSetup, sizeof(kPrologueHudTargetCameraSetup),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_target_camera_setup>), reinterpret_cast<void**>(&g_orig_hud_target_camera_setup));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hud_tutorial_input, "HudTutorialInput", g_base + kRvaHookHudTutorialInput,
        kPrologueHudTutorialInput, sizeof(kPrologueHudTutorialInput),
        reinterpret_cast<void*>(&RunHudCallback<g_orig_hud_tutorial_input>), reinterpret_cast<void**>(&g_orig_hud_tutorial_input), 16U);

    ok = ok && InstallTrampolineHook(
        arena, g_hk_schat_auto_shoutout, "sChat::autoShoutout", g_base + kRvaHookSChatAutoShoutout,
        kPrologueSChatAutoShoutout, sizeof(kPrologueSChatAutoShoutout),
        reinterpret_cast<void*>(&Detour_SChatAutoShoutout),
        reinterpret_cast<void**>(&g_orig_schat_auto_shoutout));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_schat_show_message, "sChat::showMessage", g_base + kRvaHookSChatShowMessage,
        kPrologueSChatShowMessage, sizeof(kPrologueSChatShowMessage),
        reinterpret_cast<void*>(&Detour_SChatShowMessage),
        reinterpret_cast<void**>(&g_orig_schat_show_message));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_schat_wide_range_msg, "sChat::wideRangeMsg", g_base + kRvaHookSChatWideRangeMsg,
        kPrologueSChatWideRangeMsg, sizeof(kPrologueSChatWideRangeMsg),
        reinterpret_cast<void*>(&Detour_SChatWideRangeMsg),
        reinterpret_cast<void**>(&g_orig_schat_wide_range_msg));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_schat_wishlist_progress, "sChat::wishlistProgress", g_base + kRvaHookSChatWishlistProgress,
        kPrologueSChatWishlistProgress, sizeof(kPrologueSChatWishlistProgress),
        reinterpret_cast<void*>(&Detour_SChatWishlistProgress),
        reinterpret_cast<void**>(&g_orig_schat_wishlist_progress));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_umhgui_move, "uMhGUI::move", g_base + kRvaHookUMhGuiMove,
        kPrologueUMhGuiMove, sizeof(kPrologueUMhGuiMove),
        reinterpret_cast<void*>(&Detour_UMhGuiMove),
        reinterpret_cast<void**>(&g_orig_umhgui_move));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_umhgui_move_after, "uMhGUI::moveAfter", g_base + kRvaHookUMhGuiMoveAfter,
        kPrologueUMhGuiMoveAfter, sizeof(kPrologueUMhGuiMoveAfter),
        reinterpret_cast<void*>(&Detour_UMhGuiMoveAfter),
        reinterpret_cast<void**>(&g_orig_umhgui_move_after));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_smhgui_process_radial_item, "sMhGUI::processRadialItem", g_base + kRvaHookSMhGuiProcessRadialItem,
        kPrologueSMhGuiProcessRadialItem, sizeof(kPrologueSMhGuiProcessRadialItem),
        reinterpret_cast<void*>(&Detour_SMhGuiProcessRadialItem),
        reinterpret_cast<void**>(&g_orig_smhgui_process_radial_item));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_smhgui_update_item_bar, "sMhGUI::updateItemBar", g_base + kRvaHookSMhGuiUpdateItemBar,
        kPrologueSMhGuiUpdateItemBar, sizeof(kPrologueSMhGuiUpdateItemBar),
        reinterpret_cast<void*>(&Detour_SMhGuiUpdateItemBar),
        reinterpret_cast<void**>(&g_orig_smhgui_update_item_bar));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_status_sidebar_load_start_menu, "uGUIStatusSideBar::loadStartMenuStatus",
        g_base + kRvaHookStatusSideBarLoadStartMenu,
        kPrologueStatusSideBarLoadStartMenu, sizeof(kPrologueStatusSideBarLoadStartMenu),
        reinterpret_cast<void*>(&Detour_StatusSideBarLoadStartMenu),
        reinterpret_cast<void**>(&g_orig_status_sidebar_load_start_menu));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_status_sidebar_refresh, "uGUIStatusSideBar::refreshEquipWork",
        g_base + kRvaHookStatusSideBarRefresh,
        kPrologueStatusSideBarRefresh, sizeof(kPrologueStatusSideBarRefresh),
        reinterpret_cast<void*>(&Detour_StatusSideBarRefresh),
        reinterpret_cast<void**>(&g_orig_status_sidebar_refresh));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_pouch_camp_hud_refresh_fn, "sMhGUI::queuePouchCampHudRefresh",
        g_base + kRvaHookPouchCampHudRefreshFn,
        kProloguePouchCampHudRefreshFn, sizeof(kProloguePouchCampHudRefreshFn),
        reinterpret_cast<void*>(&Detour_PouchCampHudRefreshFn),
        reinterpret_cast<void**>(&g_orig_pouch_camp_hud_refresh_fn));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_apply_pouch_hud_refresh, "sMhGUI::applyPouchHudRefresh",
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
        arena, g_hk_ugui_hud_slinger_apply_msg, "uGuiHudSlinger::applyMsg",
        g_base + kRvaHookUGuiHudSlingerApplyMsg,
        kPrologueUGuiHudSlingerApplyMsg, sizeof(kPrologueUGuiHudSlingerApplyMsg),
        reinterpret_cast<void*>(&Detour_UGuiHudSlingerApplyMsg),
        reinterpret_cast<void**>(&g_orig_ugui_hud_slinger_apply_msg));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_smhgui_show_pop_icon, "sMhGUI::showPopIcon",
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
        arena, g_hk_radial_craft_can_make, "RadialCraftCanMake",
        g_base + kRvaHookRadialCraftCanMake,
        kPrologueRadialCraftCanMake, sizeof(kPrologueRadialCraftCanMake),
        reinterpret_cast<void*>(&Detour_RadialCraftCanMake),
        reinterpret_cast<void**>(&g_orig_radial_craft_can_make));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_radial_craft_setup, "RadialCraftSetup",
        g_base + kRvaHookRadialCraftSetup,
        kPrologueRadialCraftSetup, sizeof(kPrologueRadialCraftSetup),
        reinterpret_cast<void*>(&Detour_RadialCraftSetup),
        reinterpret_cast<void**>(&g_orig_radial_craft_setup));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_radial_craft_run, "RadialCraftRun",
        g_base + kRvaHookRadialCraftRun,
        kPrologueRadialCraftRun, sizeof(kPrologueRadialCraftRun),
        reinterpret_cast<void*>(&Detour_RadialCraftRun),
        reinterpret_cast<void**>(&g_orig_radial_craft_run));

    return ok;
}

bool RemoveHudUiHooks() {
    bool allRestored = true;
    allRestored = RemoveHook(g_hk_hud_selection_controller) && allRestored;
    allRestored = RemoveHook(g_hk_hud_status_controller) && allRestored;
    allRestored = RemoveHook(g_hk_transition_queue_actor) && allRestored;
    allRestored = RemoveHook(g_hk_gui_transition_copy) && allRestored;
    allRestored = RemoveHook(g_hk_transition_action) && allRestored;
    allRestored = RemoveHook(g_hk_gui_transition_queue_default) && allRestored;
    allRestored = RemoveHook(g_hk_gui_transition_queue_alternate) && allRestored;
    allRestored = RemoveHook(g_hk_gui_transition_open) && allRestored;
    allRestored = RemoveHook(g_hk_radial_craft_run) && allRestored;
    allRestored = RemoveHook(g_hk_radial_craft_setup) && allRestored;
    allRestored = RemoveHook(g_hk_radial_craft_can_make) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_hide_pop_icon) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_show_pop_icon) && allRestored;
    allRestored = RemoveHook(g_hk_ugui_hud_slinger_apply_msg) && allRestored;
    allRestored = RemoveHook(g_hk_radial_shortcut_refresh) && allRestored;
    allRestored = RemoveHook(g_hk_apply_pouch_hud_refresh) && allRestored;
    allRestored = RemoveHook(g_hk_pouch_camp_hud_refresh_fn) && allRestored;
    allRestored = RemoveHook(g_hk_status_sidebar_refresh) && allRestored;
    allRestored = RemoveHook(g_hk_status_sidebar_load_start_menu) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_update_item_bar) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_process_radial_item) && allRestored;
    allRestored = RemoveHook(g_hk_umhgui_move_after) && allRestored;
    allRestored = RemoveHook(g_hk_umhgui_move) && allRestored;
    allRestored = RemoveHook(g_hk_schat_wishlist_progress) && allRestored;
    allRestored = RemoveHook(g_hk_schat_wide_range_msg) && allRestored;
    allRestored = RemoveHook(g_hk_schat_show_message) && allRestored;
    allRestored = RemoveHook(g_hk_schat_auto_shoutout) && allRestored;
    allRestored = RemoveHook(g_hk_copy_hud_notification) && allRestored;
    allRestored = RemoveHook(g_hk_receive_hud_notification) && allRestored;
    allRestored = RemoveHook(g_hk_hud_event_code) && allRestored;
    allRestored = RemoveHook(g_hk_popup_companion_check) && allRestored;
    allRestored = RemoveHook(g_hk_popup_companion_use) && allRestored;
    allRestored = RemoveHook(g_hk_hud_message) && allRestored;
    allRestored = RemoveHook(g_hk_hud_tutorial_message) && allRestored;
    allRestored = RemoveHook(g_hk_hud_tutorial_parts_message) && allRestored;
    allRestored = RemoveHook(g_hk_schedule_hud_operation) && allRestored;
    allRestored = RemoveHook(g_hk_hud_close) && allRestored;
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
    allRestored = RemoveHook(g_hk_smhgui_display_popup) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_open_start_menu) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_item_toast) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_popup2) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_popup) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_notify) && allRestored;
    allRestored = RemoveHook(g_hk_save_set_tutorial_bit) && allRestored;
    allRestored = RemoveHook(g_hk_sotomo_actbtn_popup) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_actbtn_cycle_icon) && allRestored;
    allRestored = RemoveHook(g_hk_sactbtn_hud_set_vis) && allRestored;
    allRestored = RemoveHook(g_hk_sactbtn_hud_reset) && allRestored;
    allRestored = RemoveHook(g_hk_radial_item_controller) && allRestored;
    allRestored = RemoveHook(g_hk_item_hud_controller) && allRestored;
    allRestored = RemoveHook(g_hk_pop_icon_controller) && allRestored;
    allRestored = RemoveHook(g_hk_area_hint_controller) && allRestored;
    allRestored = RemoveHook(g_hk_pop_icon_view) && allRestored;
    allRestored = RemoveHook(g_hk_area_hint_view) && allRestored;
    allRestored = RemoveHook(g_hk_item_hud_view) && allRestored;
    allRestored = RemoveHook(g_hk_pop_icon_update) && allRestored;
    allRestored = RemoveHook(g_hk_viewed_assist_chat) && allRestored;
    allRestored = RemoveHook(g_hk_pouch_camp_hud_refresh) && allRestored;
    allRestored = RemoveHook(g_hk_ugui_craft_execute) && allRestored;
    allRestored = RemoveHook(g_hk_hud_item_win_paint_ammo) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_select_ammo) && allRestored;
    return allRestored;
}

} // namespace mhw_ally
