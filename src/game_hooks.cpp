#include "game_hooks.h"

#include "ally_hud.h"
#include "ally_input.h"
#include "ally_interact.h"
#include "ally_lifecycle.h"
#include "ally_pouch.h"
#include "ally_sim.h"
#include "ally_state.h"
#include "caller_tables.h"
#include "engine_1523.h"
#include "hook_engine.h"
#include "log.h"

#include <intrin.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <optional>

namespace mhw_ally {
namespace {

// Verified 15.23 prologues. Trampolines copy only instructions without RIP-relative operands.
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

constexpr std::uint8_t kPrologueSMhGuiSelectAmmo[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x8B, 0xFA, 0x48, 0x8B, 0xD9
};
constexpr std::uint8_t kPrologueWideRangeHeal[17] = {
    0x48, 0x8B, 0xC4, 0x53, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x68, 0x4C, 0x8B, 0xF1, 0x48, 0x89, 0x68, 0x18
};
constexpr std::uint8_t kPrologueUPlayerConsumeItem[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x20, 0x55, 0x48, 0x83, 0xEC, 0x30, 0x8B, 0xEA, 0x48, 0x8B, 0xD9
};
constexpr std::uint8_t kPrologueGetPouchCountInner[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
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
constexpr std::uint8_t kPrologueSMhGuiActBtnBlocked[16] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x80, 0xB9, 0x92, 0x47, 0x01, 0x00, 0x00, 0x48, 0x8B, 0xD9
};
constexpr std::uint8_t kPrologueSMhGuiActBtnCycleIcon[18] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x55, 0x48, 0x8D, 0x6C, 0x24, 0xA9, 0x48, 0x81, 0xEC, 0xF0, 0x00, 0x00, 0x00
};
constexpr std::uint8_t kPrologueSInputActBtnCycle[14] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x8B, 0xD9, 0x8B, 0xD1, 0x48, 0x8B, 0x0D, 0x87
};
constexpr std::uint8_t kPrologueSItemCanAddItem[14] = {
    0x40, 0x56, 0x48, 0x83, 0xEC, 0x30, 0x8B, 0xF1, 0x81, 0xF9, 0xCC, 0x00, 0x00, 0x00
};
constexpr std::uint8_t kPrologueSOtomoActBtnPopup[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18
};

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
constexpr std::uint8_t kPrologueSPlayerEndStickShell[15] = {
    0x40, 0x55, 0x57, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x50, 0x48, 0x8B, 0xEA, 0x48, 0x8B, 0xF9
};
constexpr std::uint8_t kPrologueSMhPadRumbleA[16] = {
    0x44, 0x8B, 0xCA, 0x41, 0x8B, 0xC0, 0x48, 0x69, 0xD0, 0xD0, 0x08, 0x00, 0x00, 0x48, 0x03, 0xD1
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
constexpr std::uint8_t kPrologueSScreenBlurSetC[14] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0xF3, 0x0F, 0x11, 0x49, 0x34, 0x48, 0x8B, 0xD9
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
constexpr std::uint8_t kPrologueSaveUnlockGuildCardBit[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x57, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kPrologueSaveRecordItemFound[15] = {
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
constexpr std::uint8_t kPrologueSMhPadGetStickMag[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kPrologueSMhPadGetStickX[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kPrologueSMhPadGetStickY[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kPrologueSMhPadIsRawBtn[19] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x41, 0x8B, 0xC1, 0x41, 0x8B, 0xD8, 0x4C, 0x69, 0xD0, 0xD0, 0x08, 0x00, 0x00
};
constexpr std::uint8_t kPrologueSMhPadIsAction[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18
};
constexpr std::uint8_t kPrologueSMhPadIsActionHeld[15] = {
    0x41, 0x8B, 0xC0, 0x4C, 0x8B, 0xC9, 0x4C, 0x69, 0xC0, 0xD0, 0x08, 0x00, 0x00, 0x85, 0xD2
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

constexpr std::uint8_t kPrologueSPlayerNotifyHitA[17] = {
    0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8D, 0xB9, 0x28, 0xB8, 0x00, 0x00
};
constexpr std::uint8_t kPrologueSPlayerNotifyHitB[17] = {
    0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8D, 0xB9, 0xC8, 0xBC, 0x00, 0x00
};
constexpr std::uint8_t kPrologueSQuestAddMonsterDamage[15] = {
    0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x20
};
constexpr std::uint8_t kPrologueSMhKbIsActionHeldThresh[14] = {
    0x4C, 0x8B, 0x05, 0xF1, 0xEA, 0xD3, 0x04, 0x41, 0x8B, 0x80, 0x58, 0x0E, 0x00, 0x00
};
constexpr std::uint8_t kPrologueSMhMouseIsActionHeldThresh[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x0F, 0x29, 0x74, 0x24, 0x20
};

constexpr std::uint8_t kPrologueSMhPadIsBtnHeldThresh[14] = {
    0x44, 0x8B, 0xD2, 0x4C, 0x8B, 0xC1, 0x85, 0xD2, 0x75, 0x5E, 0x8B, 0x81, 0xAC, 0x0B
};
constexpr std::uint8_t kPrologueSMhKbIsActionDown[14] = {
    0x4C, 0x8B, 0x05, 0xB1, 0xEA, 0xD3, 0x04, 0x4C, 0x8B, 0xC9, 0x41, 0x8B, 0x80, 0x58
};
constexpr std::uint8_t kPrologueSMhMouseIsActionDown[14] = {
    0x48, 0x83, 0xEC, 0x08, 0x4C, 0x8B, 0xC9, 0x48, 0x8B, 0x0D, 0x9A, 0xB4, 0xD3, 0x04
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
InlineHook g_hk_wide_range_heal;
InlineHook g_hk_uplayer_consume_item;
InlineHook g_hk_get_pouch_count_inner;
InlineHook g_hk_modify_item_pouch;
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
InlineHook g_hk_sactbtn_move;
InlineHook g_hk_sactbtn_push_candidate;
InlineHook g_hk_sactbtn_hud_reset;
InlineHook g_hk_sactbtn_hud_set_vis;
InlineHook g_hk_smhgui_actbtn_blocked;
InlineHook g_hk_smhgui_actbtn_cycle_icon;
InlineHook g_hk_sinput_actbtn_cycle;
InlineHook g_hk_sitem_can_add_item;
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
InlineHook g_hk_splayer_end_stick_shell;
InlineHook g_hk_smhpad_rumble_a;
InlineHook g_hk_smhpad_rumble_b;
InlineHook g_hk_smhgui_notify;
InlineHook g_hk_smhgui_popup;
InlineHook g_hk_smhgui_popup2;
InlineHook g_hk_smhgui_item_toast;
InlineHook g_hk_smhgui_open_start_menu;
InlineHook g_hk_smhgui_display_popup;
InlineHook g_hk_sscreenblur_set_a;
InlineHook g_hk_sscreenblur_set_b;
InlineHook g_hk_sscreenblur_set_c;
InlineHook g_hk_schat_auto_shoutout;
InlineHook g_hk_schat_show_message;
InlineHook g_hk_schat_wide_range_msg;
InlineHook g_hk_save_unlock_guild_card_bit;
InlineHook g_hk_save_record_item_found;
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
InlineHook g_hk_smhpad_get_stick_mag;
InlineHook g_hk_smhpad_get_stick_x;
InlineHook g_hk_smhpad_get_stick_y;
InlineHook g_hk_smhpad_is_raw_btn;
InlineHook g_hk_smhpad_is_action;
InlineHook g_hk_smhpad_is_action_held;
InlineHook g_hk_cmd_rstick_set_kb_axes;
InlineHook g_hk_squest_inc_stat_action;
InlineHook g_hk_smhtelemetry_record;
InlineHook g_hk_splayer_notify_hit_a;
InlineHook g_hk_splayer_notify_hit_b;
InlineHook g_hk_squest_add_monster_damage;
InlineHook g_hk_smhkb_is_action_held_thresh;
InlineHook g_hk_smhmouse_is_action_held_thresh;
InlineHook g_hk_smhpad_is_btn_held_thresh;
InlineHook g_hk_smhkb_is_action_down;
InlineHook g_hk_smhmouse_is_action_down;

FnSPlayerTick_t           g_orig_splayer_tick                = nullptr;
FnSPlayerGetMainPlayer_t  g_orig_splayer_get_main_player     = nullptr;
FnSPlayerSetAreaSlot_t    g_orig_splayer_set_area_slot       = nullptr;
FnUPlayerInit_t           g_orig_uplayer_init                = nullptr;
FnVoidPtr_t               g_orig_uplayer_move                = nullptr;
FnVoidPtr_t               g_orig_uplayer_late_move           = nullptr;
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
FnVoidPtr_t               g_orig_wide_range_heal             = nullptr;
FnUPlayerConsumeItem_t    g_orig_uplayer_consume_item        = nullptr;
FnGetPouchCountInner_t    g_orig_get_pouch_count_inner       = nullptr;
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
FnUPlayerU8_t g_orig_smhgui_actbtn_blocked = nullptr;
FnSPlayerNotifyHitB_t g_orig_smhgui_actbtn_cycle_icon = nullptr;
FnSItemCanAddItem_t g_orig_sitem_can_add_item = nullptr;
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
FnSPlayerEndStick_t       g_orig_splayer_end_stick_shell     = nullptr;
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
InlineHook g_hk_scamera_set_active_cam_raw;
FnSCameraSetActiveCamRaw_t g_orig_scamera_set_active_cam_raw = nullptr;
InlineHook g_hk_smhcamera_blend_to_cam;
FnSMhCameraBlendToCam_t g_orig_smhcamera_blend_to_cam = nullptr;
InlineHook g_hk_smhcamera_return_to_main;
FnSMhCameraReturnToMain_t g_orig_smhcamera_return_to_main = nullptr;
InlineHook g_hk_smhcamera_return_to_main_2;
FnSMhCameraReturnToMain_t g_orig_smhcamera_return_to_main_2 = nullptr;
InlineHook g_hk_smhcamera_return_to_main_instant;
InlineHook g_hk_umhgui_move;
FnVoidPtr_t g_orig_umhgui_move = nullptr;
InlineHook g_hk_umhgui_move_after;
FnVoidPtr_t g_orig_umhgui_move_after = nullptr;
InlineHook g_hk_smhgui_process_radial_item;
FnVoidPtr_t g_orig_smhgui_process_radial_item = nullptr;
InlineHook g_hk_smhgui_update_item_bar;
FnVoidPtr_t g_orig_smhgui_update_item_bar = nullptr;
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

InlineHook g_hk_plmaster_read_pad;
FnVoidPtr_t g_orig_plmaster_read_pad = nullptr;
InlineHook g_hk_plmaster_update_slinger_aim_flags;
FnVoidPtr_t g_orig_plmaster_update_slinger_aim_flags = nullptr;

FnSMhPadRumbleA_t         g_orig_smhpad_rumble_a             = nullptr;
FnSMhPadRumbleB_t         g_orig_smhpad_rumble_b             = nullptr;
FnSMhGuiNotify_t          g_orig_smhgui_notify               = nullptr;
FnSMhGuiPopup_t           g_orig_smhgui_popup                = nullptr;
FnSMhGuiPopup2_t          g_orig_smhgui_popup2               = nullptr;
FnSMhGuiItemToast_t       g_orig_smhgui_item_toast           = nullptr;
FnSMhGuiOpenStartMenu_t    g_orig_smhgui_open_start_menu     = nullptr;
FnSMhGuiDisplayPopup_t     g_orig_smhgui_display_popup       = nullptr;
FnSScreenBlurSetAB_t      g_orig_sscreenblur_set_a           = nullptr;
FnSScreenBlurSetAB_t      g_orig_sscreenblur_set_b           = nullptr;
FnSScreenBlurSetC_t       g_orig_sscreenblur_set_c           = nullptr;
FnSChatAutoShout_t        g_orig_schat_auto_shoutout         = nullptr;
FnSChatShowMsg_t          g_orig_schat_show_message          = nullptr;
FnSChatWideRangeMsg_t      g_orig_schat_wide_range_msg       = nullptr;
FnSaveU32_t                   g_orig_save_unlock_guild_card_bit  = nullptr;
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
FnSMhPadGetStick_t             g_orig_smhpad_get_stick_mag         = nullptr;
FnSMhPadGetStick_t             g_orig_smhpad_get_stick_x           = nullptr;
FnSMhPadGetStick_t             g_orig_smhpad_get_stick_y           = nullptr;
FnSMhPadIsRawBtn_t             g_orig_smhpad_is_raw_btn            = nullptr;
FnSMhPadIsAction_t             g_orig_smhpad_is_action             = nullptr;
FnSMhPadIsAction_t             g_orig_smhpad_is_action_held        = nullptr;
FnSPlayerNotifyHitA_t           g_orig_splayer_notify_hit_a        = nullptr;
FnSPlayerNotifyHitB_t           g_orig_splayer_notify_hit_b        = nullptr;
FnSQuestAddMonsterDamage_t      g_orig_squest_add_monster_damage   = nullptr;
FnSMhMouseIsActionHeldThresh_t  g_orig_smhmouse_is_action_held_thresh = nullptr;

void* g_active_filter_ctrl = nullptr;

constexpr std::size_t kMaxTracedRvas = 256U;
SRWLOCK       g_trace_lock = SRWLOCK_INIT;
std::uint64_t g_traced_keys[kMaxTracedRvas] = {};
std::size_t   g_traced_count = 0U;

void RecordMpMiss(std::uint32_t gateKind, std::uintptr_t callerRva, bool inAllyCtx) {
    if (!g_engine_cfg.trace_mp_misses.load(std::memory_order_relaxed)) {
        return;
    }
    const std::uint64_t key =
        (static_cast<std::uint64_t>(gateKind) << 33) |
        (static_cast<std::uint64_t>(inAllyCtx ? 1U : 0U) << 32) |
        static_cast<std::uint64_t>(callerRva & 0xFFFFFFFFULL);
    bool isNew = false;
    AcquireSRWLockExclusive(&g_trace_lock);
    bool found = false;
    for (std::size_t i = 0; i < g_traced_count; ++i) {
        if (g_traced_keys[i] == key) {
            found = true;
            break;
        }
    }
    if (!found && g_traced_count < kMaxTracedRvas) {
        g_traced_keys[g_traced_count++] = key;
        isNew = true;
    }
    ReleaseSRWLockExclusive(&g_trace_lock);
    if (isNew) {
        g_engine_telemetry.mp_trace_hits.fetch_add(1, std::memory_order_relaxed);
        Logf("[TRACE] gate=%s callerRva=0x%07llX inAllyCtx=%d",
             (gateKind == 0U) ? "isMainPlayer" : "getHmCtrl",
             static_cast<unsigned long long>(callerRva),
             inAllyCtx ? 1 : 0);
    }
}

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
    g_orig_splayer_tick(sPl);
    if (sPl) {
        TickAllyLifecyclePost(sPl);
    }
    if (!g_shutting_down.load(std::memory_order_acquire)) {
        g_game_tick_seq.fetch_add(1, std::memory_order_release);
    }
}

void __fastcall Detour_UPlayerInit(void* pl) {
    DetourActiveGuard guard;
    g_orig_uplayer_init(pl);
    if (g_retiring_for_unload.load(std::memory_order_acquire) ||
        g_shutting_down.load(std::memory_order_acquire)) return;
    if (auto* ctx = g_players.FindAllyByPlayer(pl)) UpgradeAllyToPlMaster(*ctx, pl);
}

LocalPlayerContext* VirtualInputContext() {
    if (IsInHudFocusScope()) return nullptr;
    auto* slot = CurrentAllyContext();
    return slot && !IsSlotUsingLiveHostInput(*slot) ? slot : nullptr;
}

std::uint32_t HostInputFlags() {
    return g_focus.IsControllingAlly() ? kSimFlagSuppressHostInput : kSimFlagNone;
}

void __fastcall Detour_UPlayerMove(void* pl) {
    DetourActiveGuard guard;
    auto* ctx = g_players.FindActiveAllyByPlayer(pl);
    const auto flags = ctx ? kSimFlagNone : HostInputFlags();
    SimContextScope execScope(flags ? &g_players.Host() : ctx, flags);
    if (ctx && !ctx->cam_col.obj_coll.load(std::memory_order_acquire) && HasLiveAllyCamera(*ctx)) {
        EnsureAllyCameraColIsolated(*ctx, CRefAt<void*>(pl, kOffUPlayerCamera));
    }
    g_orig_uplayer_move(pl);
    if (!ctx && !g_shutting_down.load(std::memory_order_acquire) &&
        IsInputRecordingActive() && pl && IsUnitLive(pl)) {
        void* sPl = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
        if (sPl && IsHostMainPlayer(sPl, pl)) {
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
}

void __fastcall Detour_UPlayerLateMove(void* pl) {
    DetourActiveGuard guard;
    auto* ctx = g_players.FindActiveAllyByPlayer(pl);
    {
        const auto flags = ctx ? kSimFlagNone : HostInputFlags();
        SimContextScope execScope(flags ? &g_players.Host() : ctx, flags);
        g_orig_uplayer_late_move(pl);
    }
    if (auto* slot = g_players.FindAllyByPlayer(pl)) RunAllyPostLateMove(*slot, pl);
}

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
    SimContextScope execScope(g_players.FindAllyByOwnedUnit(unit));
    reinterpret_cast<FnVoidPtr_t>(vft[0x50U / 8U])(unit);
}

void __fastcall Detour_SPlayerNotifyHitA(void* sPl, void* target) {
    DetourActiveGuard guard;
    if (IsInAllyExecContext()) return;
    g_orig_splayer_notify_hit_a(sPl, target);
}

void __fastcall Detour_SPlayerNotifyHitB(void* sPl, std::uint32_t drawnFlag) {
    DetourActiveGuard guard;
    if (IsInAllyExecContext()) return;
    g_orig_splayer_notify_hit_b(sPl, drawnFlag);
}

void __fastcall Detour_SQuestAddMonsterDamage(void* sQuest, std::int32_t monsterId, std::int32_t dmg) {
    DetourActiveGuard guard;
    if (IsInAllyExecContext() || GetShellDamageSourceContext()) {
        SetShellDamageSourceContext(nullptr);
        return;
    }
    g_orig_squest_add_monster_damage(sQuest, monsterId, dmg);
}

void __fastcall Detour_UPlayerOnMessage(void* pl, void* msg) {
    DetourActiveGuard guard;
    if (auto* slot = g_players.FindActiveAllyByPlayer(pl)) {
        auto& ctx = *slot;
        SimContextScope execScope(&ctx);
        const float prevAugCd = CRefAt<float>(pl, kOffUPlayerHealthAugCd);
        g_orig_uplayer_on_message(pl, msg);
        const float newAugCd = CRefAt<float>(pl, kOffUPlayerHealthAugCd);
        if (prevAugCd <= 0.0f && newAugCd > 0.0f &&
            ctx.telemetry.health_aug_procs.fetch_add(1, std::memory_order_relaxed) == 0ULL) {
            Logf("[AUG ] Native Ally health regen augment triggered (cd=%.2fs).", newAugCd);
        }
        return;
    }

    std::uint32_t msgId = 0U;
    if (pl && msg && !g_shutting_down.load(std::memory_order_acquire) &&
        IsHostMainPlayer(ReadGlobalPtr(g_base, kRvaGlobalSPlayer), pl)) {
        void** msgVft = CRefAt<void**>(msg, 0U);
        if (msgVft && msgVft[1]) {
            using FnGetMsgId_t = std::uint32_t(__fastcall*)(const void*);
            msgId = reinterpret_cast<FnGetMsgId_t>(msgVft[1])(msg);
        }
    }
    if (msgId == 0x47U && (g_players.AnyNonIdleAlly() || !g_focus.GetViewFocusContext()->IsHost() ||
                           !g_focus.GetControlFocusContext()->IsHost())) {
        DespawnAllAlliesMainThread("quest_exit");
    }

    g_orig_uplayer_on_message(pl, msg);
    if ((msgId != 0x16U && msgId != 0x48U) || g_shutting_down.load(std::memory_order_acquire)) return;

    const std::uintptr_t callerRva = reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - g_base;
    g_players.ForEachActiveAlly([&](LocalPlayerContext& ctx) {
        void* ally = ctx.identity.player.load(std::memory_order_acquire);
        if (!ally || ally == pl || !IsUnitLive(ally) ||
            EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUPlayerIsDead)(ally) != 0U) {
            return;
        }

        if (msgId == 0x16U) {
            // Mirror Host combat aggro ONLY in Mirror mode; non-mirror/AI/Replay uses P0.4 independent aggro.
            if (!IsEffectiveMirrorMode(ctx)) {
                return;
            }
            SimContextScope execScope(&ctx);
            g_orig_uplayer_on_message(ally, msg);
        } else if (msgId == 0x48U) {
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
                SimContextScope execScope(&ctx);
                g_orig_uplayer_on_message(ally, msg);
            }
            ctx.telemetry.scene_wingdrake_rides.fetch_add(1, std::memory_order_relaxed);
            Logf("[WING ] Mirrored msg 0x48 (mode=%d, gm=%p) to ally.", warpMode, gm);
        }
    });
}

void __fastcall Detour_UShellBaseOnMessage(void* shell, void* msg) {
    DetourActiveGuard guard;
    SimContextScope execScope(g_players.FindAllyByOwnedUnit(shell));
    g_orig_ushell_base_on_message(shell, msg);
}

void __fastcall Detour_UShellAskill016DodgeOnMessage(void* shell, void* msg) {
    DetourActiveGuard guard;
    void* owner = shell ? CRefAt<void*>(shell, kOffUShellOwnerPlayer) : nullptr;
    SimContextScope execScope(g_players.FindAllyByPlayer(owner));
    g_orig_ushell_dodge_on_message(shell, msg);
}

void __fastcall Detour_UGuiCraftExecute(void* uiCraft, std::int32_t count) {
    DetourActiveGuard guard;
    const std::uint8_t canCraft = uiCraft ? CRefAt<std::uint8_t>(uiCraft, 0x2B7DU) : 0U;
    const std::int32_t mode     = uiCraft ? CRefAt<std::int32_t>(uiCraft, 0x298CU) : -1;

    g_orig_ugui_craft_execute(uiCraft, count);

    if (!uiCraft || canCraft == 0U || mode != 0 || count <= 0 ||
        g_shutting_down.load(std::memory_order_acquire)) {
        return;
    }

    const std::uint32_t ing1     = CRefAt<std::uint32_t>(uiCraft, 0x2B80U);
    const std::uint32_t ing2     = CRefAt<std::uint32_t>(uiCraft, 0x2B84U);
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
        if (!ctx.policy.use_virtual_pouch.load(std::memory_order_relaxed) || !IsEffectiveMirrorMode(ctx)) return;
        std::int32_t allyCrafts = count;
        if (ing1 != 0U) {
            allyCrafts = std::min<std::int32_t>(allyCrafts, static_cast<std::int32_t>(ctx.inventory.pouch.GetCount(ing1)));
        }
        if (ing2 != 0U) {
            allyCrafts = std::min<std::int32_t>(allyCrafts, static_cast<std::int32_t>(ctx.inventory.pouch.GetCount(ing2)));
        }
        if (allyCrafts <= 0) {
            return;
        }

        if (ing1 != 0U) {
            ctx.inventory.pouch.Modify(ing1, -allyCrafts);
        }
        if (ing2 != 0U) {
            ctx.inventory.pouch.Modify(ing2, -allyCrafts);
        }
        ctx.inventory.pouch.Modify(resultId, allyCrafts * qtyPerCraft);
        ctx.telemetry.craft_syncs.fetch_add(1, std::memory_order_relaxed);
        Logf("[CRAFT] Mirrored craft item=%u +%d (x%d, ing1=%u, ing2=%u) into ally pouch.",
             static_cast<unsigned>(resultId), allyCrafts * qtyPerCraft, allyCrafts,
             static_cast<unsigned>(ing1), static_cast<unsigned>(ing2));
    });
}

void __fastcall Detour_HitstopTrigger(void* pl, void* hitInfo, int32_t mode) {
    DetourActiveGuard guard;
    auto* slot = g_players.FindAllyByPlayer(pl);
    if (!slot) {
        return g_orig_hitstop(pl, hitInfo, mode);
    }
    auto& ctx = *slot;
    if (!ctx.policy.enable_hitstop.load(std::memory_order_relaxed) || !hitInfo) {
        return;
    }

    const std::int32_t prevState = CRefAt<std::int32_t>(pl, kOffUPlayerHitstopState);
    SimContextScope execScope(&ctx);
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

void* __fastcall Detour_GetHmControllerIfMainPlayer(void* pl) {
    DetourActiveGuard guard;
    if (!pl) return nullptr;
    void* sPl = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
    if (auto* hudCtx = CurrentHudFocusContext()) {
        if (hudCtx->IsHost()) {
            return IsHostMainPlayer(sPl, pl) ? CRefAt<void*>(pl, kOffUPlayerHmCtrl) : nullptr;
        }
        return pl == hudCtx->identity.player.load(std::memory_order_acquire)
            ? hudCtx->identity.ctrl.load(std::memory_order_acquire) : nullptr;
    }
    if (IsHostMainPlayer(sPl, pl)) {
        return CRefAt<void*>(pl, kOffUPlayerHmCtrl);
    }
    if (auto* slot = g_players.FindAllyByPlayer(pl)) {
        auto& ctx = *slot;
        void* allyCtrl = ctx.identity.ctrl.load(std::memory_order_acquire);
        if (!allyCtrl) return nullptr;
        const std::uintptr_t callerRva =
            reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - g_base;
        if (ContainsSortedRetRva(kAllyNullHmCtrlRetRvas, callerRva)) {
            RecordMpMiss(1U, callerRva, IsInAllyExecContext());
            return nullptr;
        }
        return allyCtrl;
    }
    return nullptr;
}

void* ResolveViewFocusPlayer(void* excludingPl = nullptr);

void __fastcall Detour_PlMasterAimFadeCall(void* ctrl) {
    DetourActiveGuard guard;
    if (CRefAt<void*>(ctrl, kOffPlMasterParentPtr) != ResolveViewFocusPlayer()) return;
    EngineFn<FnVoidPtr_t>(g_base, kRvaFnPlMasterUpdateAimFade)(ctrl);
}

std::uint8_t __fastcall Detour_PlMasterAimIsViewCall(void* camCtrl) {
    DetourActiveGuard guard;
    const auto* ctrl = static_cast<const std::uint8_t*>(camCtrl) - kOffPlMasterCamCtrl;
    void* owner = CRefAt<void*>(ctrl, kOffPlMasterParentPtr);
    if (g_players.FindAllyByPlayer(owner) || owner != ResolveViewFocusPlayer()) return 0U;
    return EngineFn<FnUPlayerU8_t>(g_base, kRvaFnPlCamCtrlIsAimView)(camCtrl);
}

void* __fastcall Detour_SPlayerGetMainPlayer(void* sPl) {
    DetourActiveGuard guard;
    if (auto* slot = CurrentAllyContext(); sPl && slot && slot->IsActive()) {
        auto& ctx = *slot;
        void* ally = ctx.identity.player.load(std::memory_order_acquire);
        if (ally && IsUnitLive(ally)) {
            return ally;
        }
    }
    const auto callerRva = reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - g_base;
    if (ContainsSortedRetRva(kViewFocusGetMainPlayerRetRvas, callerRva)) {
        if (void* viewed = ResolveViewFocusPlayer()) return viewed;
    }
    return g_orig_splayer_get_main_player(sPl);
}

std::uint8_t __fastcall Detour_SPlayerIsMainPlayer(void* sPl, void* pl) {
    DetourActiveGuard guard;
    if (!pl || !sPl) return 0U;
    const std::uintptr_t callerRva =
        reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - g_base;
    if (ContainsSortedRetRva(kViewFocusIsMainPlayerRetRvas, callerRva)) {
        return pl == ResolveViewFocusPlayer() ? 1U : 0U;
    }
    auto* ctx = g_players.FindAllyByPlayer(pl);
    if (callerRva == 0x20864DBU) {
        SetShellDamageSourceContext(ctx);
    }
    if (auto* hudCtx = CurrentHudFocusContext()) {
        void* targetPl = hudCtx->IsHost()
            ? GetHostMainPlayer(sPl) : hudCtx->identity.player.load(std::memory_order_acquire);
        return (targetPl && pl == targetPl) ? 1U : 0U;
    }
    if (IsHostMainPlayer(sPl, pl)) return 1U;
    if (!ctx) return 0U;
    const bool inCtx = CurrentAllyContext() == ctx && ctx->IsActive();
    if (inCtx) {
        if (ContainsSortedRetRva(kAllyDenyIsMainRetRvas, callerRva)) {
            RecordMpMiss(0U, callerRva, true);
            return 0U;
        }
        return 1U;
    }
    if (ContainsSortedRetRva(kAllyExternalAllowIsMainRetRvas, callerRva)) {
        return 1U;
    }
    RecordMpMiss(0U, callerRva, false);
    return 0U;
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
    DespawnAllAlliesMainThread("stage_finalize");
    g_orig_stage_fin(aStage);
}

void __fastcall Detour_ALobbyFinalize(void* aLobby) {
    DetourActiveGuard guard;
    DespawnAllAlliesMainThread("lobby_finalize");
    g_orig_lobby_fin(aLobby);
}

void __fastcall Detour_RequestGesture(void* pl, std::uint32_t gestureId, std::uint8_t subFlag) {
    DetourActiveGuard guard;
    if (pl && !g_players.FindAllyByPlayer(pl) && !g_shutting_down.load(std::memory_order_acquire)) {
        auto* focus = g_focus.GetControlFocusContext();
        if (!focus->IsHost() && IsHostMainPlayer(ReadGlobalPtr(g_base, kRvaGlobalSPlayer), pl)) {
            SimContextScope scope(focus);
            g_orig_request_gesture(focus->identity.player.load(std::memory_order_acquire), gestureId, subFlag);
            return;
        }
    }
    g_orig_request_gesture(pl, gestureId, subFlag);
    if (!pl || g_shutting_down.load(std::memory_order_acquire)) return;
    // Skip internal PlMaster::preMove auto-sheathe gesture replays (ctrl+0x1388 == 2);
    // ally runs its own DecayAutoSheatheItemQueue and must not be clobbered mid-MoveLine-10.
    const std::uintptr_t callerRva = reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - g_base;
    if (callerRva == kRvaRetPlMasterPreMoveReqGesture) return;

    void* sPl = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
    if (!IsHostMainPlayer(sPl, pl)) return;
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
    if (ctrl && !g_players.FindAllyByCtrl(ctrl) && !g_shutting_down.load(std::memory_order_acquire)) {
        auto* focus = g_focus.GetControlFocusContext();
        if (!focus->IsHost()) {
            void* sPl = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
            void* host = sPl ? GetHostMainPlayer(sPl) : nullptr;
            if (host && CRefAt<void*>(host, kOffUPlayerHmCtrl) == ctrl) {
                if (itemId != 0U && !IsHostOnlyItemId(itemId)) {
                    void* allyCtrl = focus->identity.ctrl.load(std::memory_order_acquire);
                    SimContextScope scope(focus);
                    RefAt<std::uint8_t>(allyCtrl, 0x138DU) = CRefAt<std::uint8_t>(ctrl, 0x138DU);
                    g_orig_request_item(allyCtrl, itemId);
                }
                return;
            }
        }
    }
    g_orig_request_item(ctrl, itemId);
    if (!ctrl || itemId == 0U || g_shutting_down.load(std::memory_order_acquire)) return;

    void* sPl = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
    void* mainPl = sPl ? GetHostMainPlayer(sPl) : nullptr;
    if (!mainPl || CRefAt<void*>(mainPl, kOffUPlayerHmCtrl) != ctrl) return;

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
    if (IsSuppressingSTimeKill()) {
        return;
    }
    g_orig_stime_kill_effects(sTime);
}

void __fastcall Detour_UPlayerResetState(void* pl, std::uint8_t isInit) {
    DetourActiveGuard guard;
    if (auto* ctx = g_players.FindAllyByPlayer(pl); ctx && isInit == 0U) {
        ResetAllyStateSafe(*ctx, pl);
        return;
    }
    g_orig_uplayer_reset_state(pl, isInit);
}

void __fastcall Detour_UMhGuiMove(void* gui) {
    DetourActiveGuard guard;
    const auto kind = ClassifyHudUnit(gui);
    if (kind == HudUnitKind::None || g_shutting_down.load(std::memory_order_acquire)) {
        g_orig_umhgui_move(gui);
        return;
    }
    auto* target = g_focus.GetViewFocusContext();
    HudFocusScope hudScope(target);
    PrepareHudUnitForFocus(gui, kind, *target);
    g_orig_umhgui_move(gui);
}

void __fastcall Detour_UMhGuiMoveAfter(void* gui) {
    DetourActiveGuard guard;
    const bool focusHud = !g_shutting_down.load(std::memory_order_acquire) &&
                          ClassifyHudUnit(gui) != HudUnitKind::None;
    HudFocusScope hudScope(focusHud ? g_focus.GetViewFocusContext() : nullptr);
    g_orig_umhgui_move_after(gui);
}

void* ResolveViewFocusPlayer(void* excludingPl) {
    void* sPl = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
    if (!g_shutting_down.load(std::memory_order_acquire)) {
        const auto* focus = g_focus.GetViewFocusContext();
        if (focus && !focus->IsHost() && focus->IsActive()) {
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
    SyncAudioFocusPlayer();
    g_orig_smhwwise_update_listener(mgr);
}

void __fastcall Detour_SWwiseBgmManagerMove(void* mgr) {
    DetourActiveGuard guard;
    SyncAudioFocusPlayer();
    g_orig_swwise_bgm_move(mgr);
}

void __fastcall Detour_SWwiseSpacialDataMove(void* spacial) {
    DetourActiveGuard guard;
    SyncAudioFocusPlayer();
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
         callerRva == 0x179F48EU || callerRva == 0x1CECC35U) &&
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
    auto* focus = g_focus.GetViewFocusContext();
    SimContextScope execScope(focus && !focus->IsHost() ? focus : nullptr);
    g_orig_ccamshakemgr_update(shakeMgr);
}

void __fastcall Detour_SMhGuiProcessRadialItem(void* sGui) {
    DetourActiveGuard guard;
    const bool focusHud = !g_shutting_down.load(std::memory_order_acquire) && g_focus.IsControllingAlly();
    HudFocusScope hudScope(focusHud ? g_focus.GetControlFocusContext() : nullptr);
    g_orig_smhgui_process_radial_item(sGui);
}

void __fastcall Detour_SMhGuiUpdateItemBar(void* sGui) {
    DetourActiveGuard guard;
    const bool focusHud = !g_shutting_down.load(std::memory_order_acquire) && g_focus.IsViewingAlly();
    HudFocusScope hudScope(focusHud ? g_focus.GetViewFocusContext() : nullptr);
    g_orig_smhgui_update_item_bar(sGui);
}

void __fastcall Detour_SMhGuiSelectAmmoItem(void* sGui, std::uint32_t ammoItemId) {
    DetourActiveGuard guard;
    if (!IsCurrentContextViewFocus()) {
        return;
    }
    g_orig_smhgui_select_ammo(sGui, ammoItemId);
}

void __fastcall Detour_WideRangeHeal(void* ctrl) {
    DetourActiveGuard guard;
    g_orig_wide_range_heal(ctrl);
    if (!ctrl || g_shutting_down.load(std::memory_order_acquire)) return;

    void* hostPl = CRefAt<void*>(ctrl, kOffPlMasterPlayerPtr);
    if (!g_players.FindAllyByPlayer(hostPl)) FanOutWideRangeFromHostToAllies(hostPl);
}

void __fastcall Detour_UPlayerConsumeItem(void* pl, std::int32_t count) {
    DetourActiveGuard guard;
    if (auto* slot = g_players.FindAllyByPlayer(pl)) {
        auto& ctx = *slot;
        SimContextScope execScope(&ctx);
        g_orig_uplayer_consume_item(pl, count);
        return;
    }
    g_orig_uplayer_consume_item(pl, count);
}

std::uint32_t __fastcall Detour_GetPouchCountInner(std::uint32_t itemId, std::int32_t mode) {
    DetourActiveGuard guard;
    if (auto* slot = CurrentAllyContext(); slot && mode == 0 && slot->policy.use_virtual_pouch.load(std::memory_order_relaxed)) {
        return slot->inventory.pouch.GetCount(itemId);
    }
    return g_orig_get_pouch_count_inner(itemId, mode);
}

std::int32_t __fastcall Detour_ModifyItemPouch(std::uint32_t itemId, std::int32_t delta,
                                               std::int32_t mode, std::uint64_t p4) {
    DetourActiveGuard guard;
    if (auto* slot = CurrentAllyContext()) {
        auto* outStatus = reinterpret_cast<std::uint32_t*>(p4);
        if (slot->policy.use_virtual_pouch.load(std::memory_order_relaxed) && mode == 0) {
            return slot->inventory.pouch.Modify(itemId, delta, outStatus);
        }
        // Strictly block host sUserData / sMhGUI pouch writes even when Virtual Pouch toggle is off
        if (outStatus) {
            *outStatus = 1U;
        }
        return 0;
    }
    const std::int32_t ret = g_orig_modify_item_pouch(itemId, delta, mode, p4);
    if (mode == 0 && delta > 0 && !g_shutting_down.load(std::memory_order_acquire)) {
        const std::uintptr_t callerRva =
            reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - g_base;
        if (callerRva >= 0x1D476A0U && callerRva < 0x1D47E00U) {
            // Camp Tent item loadout restock -> queue virtual pouch snapshot refill
            g_players.ForEachActiveAlly([](LocalPlayerContext& ctx) {
                if (ctx.policy.use_virtual_pouch.load(std::memory_order_relaxed) && IsEffectiveMirrorMode(ctx)) {
                    ctx.identity.req_refill_pouch.store(true, std::memory_order_release);
                }
            });
        }
    }
    return ret;
}

void __fastcall Detour_UWp00_01Move(void* wp) {
    DetourActiveGuard guard;
    SimContextScope execScope(g_players.FindAllyByWeapon(wp));
    g_orig_uwp00_01_move(wp);
}

void __fastcall Detour_UWp02_03Move(void* wp) {
    DetourActiveGuard guard;
    SimContextScope execScope(g_players.FindAllyByWeapon(wp));
    g_orig_uwp02_03_move(wp);
}

void __fastcall Detour_UWp02Move(void* wp) {
    DetourActiveGuard guard;
    SimContextScope execScope(g_players.FindAllyByWeapon(wp));
    g_orig_uwp02_move(wp);
}

void __fastcall Detour_UHumanClawInit(void* claw) {
    DetourActiveGuard guard;
    SimContextScope execScope(g_players.FindAllyByPlayer(CRefAt<void*>(claw, kOffHumanClawOwnerPlayer)));
    g_orig_uhuman_claw_init(claw);
}

void __fastcall Detour_UHumanClawMove(void* claw) {
    DetourActiveGuard guard;
    SimContextScope execScope(g_players.FindAllyByPlayer(CRefAt<void*>(claw, kOffHumanClawOwnerPlayer)));
    g_orig_uhuman_claw_move(claw);
}

void __fastcall Detour_UWp08Move(void* wp) {
    DetourActiveGuard guard;
    SimContextScope execScope(g_players.FindAllyByWeapon(wp));
    g_orig_uwp08_move(wp);
}

void __fastcall Detour_UWp04Move(void* wp) {
    DetourActiveGuard guard;
    SimContextScope execScope(g_players.FindAllyByWeapon(wp));
    g_orig_uwp04_move(wp);
}

void __fastcall Detour_UWp05Move(void* wp) {
    DetourActiveGuard guard;
    SimContextScope execScope(g_players.FindAllyByWeapon(wp));
    g_orig_uwp05_move(wp);
}

void __fastcall Detour_UWp06Move(void* wp) {
    DetourActiveGuard guard;
    SimContextScope execScope(g_players.FindAllyByWeapon(wp));
    g_orig_uwp06_move(wp);
}

void __fastcall Detour_UWp07Move(void* wp) {
    DetourActiveGuard guard;
    SimContextScope execScope(g_players.FindAllyByWeapon(wp));
    g_orig_uwp07_move(wp);
}

void __fastcall Detour_UWp09AMove(void* wp) {
    DetourActiveGuard guard;
    SimContextScope execScope(g_players.FindAllyByWeapon(wp));
    g_orig_uwp09a_move(wp);
}

void __fastcall Detour_UWp09BMove(void* wp) {
    DetourActiveGuard guard;
    SimContextScope execScope(g_players.FindAllyByWeapon(wp));
    g_orig_uwp09b_move(wp);
}

void __fastcall Detour_UWp10Move(void* wp) {
    DetourActiveGuard guard;
    SimContextScope execScope(g_players.FindAllyByWeapon(wp));
    g_orig_uwp10_move(wp);
}

void __fastcall Detour_UWp10InsectMove(void* insect) {
    DetourActiveGuard guard;
    SimContextScope execScope(g_players.FindAllyByOwnedUnit(insect));
    g_orig_uwp10_insect_move(insect);
}

void __fastcall Detour_UWp10InsectOuterMove(void* insect) {
    DetourActiveGuard guard;
    SimContextScope execScope(g_players.FindAllyByPlayer(CRefAt<void*>(insect, kOffKinsectOwnerPlayer)));
    g_orig_uwp10_insect_outer_move(insect);
}

void __fastcall Detour_UWp11Move(void* wp) {
    DetourActiveGuard guard;
    SimContextScope execScope(g_players.FindAllyByWeapon(wp));
    g_orig_uwp11_move(wp);
}

void __fastcall Detour_UWp11LateMove(void* wp) {
    DetourActiveGuard guard;
    SimContextScope execScope(g_players.FindAllyByWeapon(wp));
    g_orig_uwp11_late_move(wp);
}

void __fastcall Detour_UWp12UpdateScopeZoom(void* wp) {
    DetourActiveGuard guard;
    void* owner = wp ? CRefAt<void*>(wp, kOffWeaponOwnerPtr) : nullptr;
    const auto flags = owner && owner == g_players.Host().identity.player.load(std::memory_order_acquire)
        ? HostInputFlags() : kSimFlagNone;
    SimContextScope execScope(flags ? &g_players.Host() : g_players.FindActiveAllyByPlayer(owner), flags);
    g_orig_uwp12_update_scope_zoom(wp);
}

void __fastcall Detour_UWpBowgunMove(void* wp) {
    DetourActiveGuard guard;
    SimContextScope execScope(g_players.FindAllyByWeapon(wp));
    g_orig_uwp_bowgun_move(wp);
}

void __fastcall Detour_UGimmickOnMessage(void* gm, void* msg) {
    DetourActiveGuard guard;
    if (HandleAllyGimmickOnMessage(gm, msg)) {
        return;
    }
    g_orig_ugimmick_on_message(gm, msg);
}

void __fastcall Detour_UAnimal036UpdateAimCol(void* beetle) {
    DetourActiveGuard guard;
    const auto isAiming = [](const void* pl) {
        return IsUnitLive(pl) && (CRefAt<std::uint32_t>(pl, kOffUPlayerSpecialFlags1) & 8U) != 0U;
    };
    auto* aimCtx = &g_players.Host();
    if (!isAiming(GetHostMainPlayer(ReadGlobalPtr(g_base, kRvaGlobalSPlayer)))) {
        for (std::uint32_t slot = kPrimaryAllySlotId; slot < kMaxLocalPlayers; ++slot) {
            auto& ctx = g_players.Slot(slot);
            if (ctx.IsActive() && isAiming(ctx.identity.player.load(std::memory_order_acquire))) {
                aimCtx = &ctx;
                break;
            }
        }
    }
    SimContextScope execScope(aimCtx);
    g_orig_uanimal036_update_aim_col(beetle);
}

void __fastcall Detour_UAnimal036OnMessage(void* beetle, void* msg) {
    DetourActiveGuard guard;
    if (!HandleAllyWedgeBeetleOnMessage(beetle, msg, g_orig_uanimal036_on_message)) {
        g_orig_uanimal036_on_message(beetle, msg);
    }
}

void __fastcall Detour_UGm000OnMessage(void* gm, void* msg) {
    DetourActiveGuard guard;
    if (HandleAllyUGm000OnMessage(gm, msg)) {
        return;
    }
    g_orig_ugm000_on_message(gm, msg);
}

void __fastcall Detour_UEnemyOnMessage(void* enemy, void* msg) {
    DetourActiveGuard guard;
    if (HandleAllyEnemyOnMessage(enemy, msg)) {
        return;
    }
    g_orig_uenemy_on_message(enemy, msg);
}

void __fastcall Detour_UEmDetachPartsOnMessage(void* part, void* msg) {
    DetourActiveGuard guard;
    if (HandleAllyDetachPartsOnMessage(part, msg)) {
        return;
    }
    g_orig_uem_detach_parts_on_message(part, msg);
}

void __fastcall Detour_SPlayerSetAreaSlot(void* sPl, std::uint64_t steamId, std::int32_t areaVal) {
    DetourActiveGuard guard;
    if (IsInAllyExecContext()) {
        return;
    }
    g_orig_splayer_set_area_slot(sPl, steamId, areaVal);
}

void __fastcall Detour_SendShellBreakableDmg(void* enemy, void* shell, std::uint8_t dmg) {
    DetourActiveGuard guard;
    if (IsInAllyExecContext() || GetShellDamageSourceContext()) {
        SetShellDamageSourceContext(nullptr);
        return;
    }
    g_orig_send_shell_breakable_dmg(enemy, shell, dmg);
}

void __fastcall Detour_UEnemyLifeRideRequest(void* enemy, void* player) {
    DetourActiveGuard guard;
    if (HandleAllyLifeRideRequest(enemy, player)) {
        return;
    }
    g_orig_uenemy_life_ride_request(enemy, player);
}

void __fastcall Detour_CBtnMsgCancelSlot1(void* btnMsg) {
    DetourActiveGuard guard;
    if (HandleAllyCancelSlot1(btnMsg)) {
        return;
    }
    g_orig_cbtnmsg_cancel_slot1(btnMsg);
}

void __fastcall Detour_SActBtnMove(void* sActBtn) {
    DetourActiveGuard guard;
    {
        const auto flags = HostInputFlags();
        SimContextScope hostScope(flags ? &g_players.Host() : nullptr, flags);
        g_orig_sactbtn_move(sActBtn);
    }
    g_players.ForEachActiveAlly([&](LocalPlayerContext& ctx) {
        RunAllySActBtnMove(ctx, sActBtn, g_orig_sactbtn_move);
    });
}

void __fastcall Detour_SActBtnPushCandidate(void* sActBtn, void* passiveObj, const float* pos3) {
    DetourActiveGuard guard;
    if (auto* ctx = CurrentAllyContext()) {
        if (ctx->IsActive()) CaptureAllyActBtnCandidate(*ctx, passiveObj, pos3);
        return;
    }
    g_orig_sactbtn_push_candidate(sActBtn, passiveObj, pos3);
}

void __fastcall Detour_SActBtnHudReset(void* hud) {
    DetourActiveGuard guard;
    if (!!IsCurrentContextViewFocus()) g_orig_sactbtn_hud_reset(hud);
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

std::uint8_t __fastcall Detour_SMhGuiActBtnBlocked(void* sGui) {
    DetourActiveGuard guard;
    if (!IsCurrentContextViewFocus()) return 1U;
    return g_orig_smhgui_actbtn_blocked(sGui);
}

void __fastcall Detour_SMhGuiActBtnCycleIcon(void* sGui, std::uint32_t dir) {
    DetourActiveGuard guard;
    if (!IsCurrentContextViewFocus()) return;
    g_orig_smhgui_actbtn_cycle_icon(sGui, dir);
}

std::uint8_t __fastcall Detour_SInputActBtnCycle(std::uint32_t actionIdx) {
    DetourActiveGuard guard;
    if (IsSuppressingHostInput() || VirtualInputContext()) return 0U;
    if (void* sPad = ReadGlobalPtr(g_base, kRvaGlobalSMhPad)) {
        if (EngineFn<FnSMhPadIsAction_t>(g_base, kRvaFnSMhPadIsActionTrig)(sPad, actionIdx, 0) != 0U) return 1U;
    }
    if (void* sKb = ReadGlobalPtr(g_base, kRvaGlobalSMhKb)) {
        if (EngineFn<FnSMhKbMouseAction_t>(g_base, kRvaFnSMhKbIsActionTrig)(sKb, actionIdx) != 0U) return 1U;
    }
    if (void* sMouse = ReadGlobalPtr(g_base, kRvaGlobalSMhMouse)) {
        if (EngineFn<FnSMhKbMouseAction_t>(g_base, kRvaFnSMhMouseIsActionTrig)(sMouse, actionIdx) != 0U) return 1U;
    }
    return 0U;
}

std::uint8_t __fastcall Detour_SItemCanAddItem(std::uint32_t itemId) {
    DetourActiveGuard guard;
    if (auto* slot = CurrentAllyContext(); slot && slot->policy.use_virtual_pouch.load(std::memory_order_relaxed)) {
        if (itemId == 0xCCU || itemId == 0x6F5U) return 1U;
        const std::int32_t maxStack = EngineFn<FnItemGetMaxStack_t>(g_base, kRvaFnItemGetMaxStack)(itemId);
        return (maxStack <= 0 || slot->inventory.pouch.GetCount(itemId) < static_cast<std::uint32_t>(maxStack)) ? 1U : 0U;
    }
    return g_orig_sitem_can_add_item(itemId);
}

void __fastcall Detour_SOtomoActBtnPopup(void* sOtomo, std::uint32_t p2, std::uint32_t p3,
                                       std::uint8_t p4, std::uint8_t p5) {
    DetourActiveGuard guard;
    if (!IsInAllyExecContext()) g_orig_sotomo_actbtn_popup(sOtomo, p2, p3, p4, p5);
}

void __fastcall Detour_SActBtnUnregister(void* sActBtn, void* passiveObj) {
    DetourActiveGuard guard;
    OnSActBtnUnregister(passiveObj);
    g_orig_sactbtn_unregister(sActBtn, passiveObj);
}

void __fastcall Detour_SaveSetTutorialBit(void* save, std::uint32_t bit) {
    DetourActiveGuard guard;
    if (IsInAllyExecContext()) {
        return;
    }
    g_orig_save_set_tutorial_bit(save, bit);
}

void __fastcall Detour_SPlayerRegStickShell(void* sPl, void* shell, std::uint64_t type,
                                            void* attachUnit, std::uint32_t p5, std::uint32_t p6,
                                            const void* mat, std::uint8_t p8) {
    DetourActiveGuard guard;
    void* owner = shell ? CRefAt<void*>(shell, kOffUShellOwnerPlayer) : nullptr;
    auto* ctx = g_players.FindAllyByPlayer(owner);
    if (!ctx) ctx = CurrentAllyContext();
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
    SimContextScope execScope(g_players.FindAllyByOwnedUnit(shell));
    g_orig_ushell_setbomb_detonate(shell, explIdx, hitKind, hitSource);
}

void __fastcall Detour_SMhNetworkDispatchPacket(void* sNet, void* pkt, std::uint32_t flags,
                                                std::uint32_t p4, std::uint32_t session) {
    DetourActiveGuard guard;
    if (IsInAllyExecContext()) return;
    g_orig_smhnetwork_dispatch_packet(sNet, pkt, flags, p4, session);
}

void __fastcall Detour_SPlayerEndStickShell(void* sPl, void* shell, std::uint8_t flag) {
    DetourActiveGuard guard;
    if (IsInAllyExecContext()) return;
    g_orig_splayer_end_stick_shell(sPl, shell, flag);
}

void __fastcall Detour_SMhPadRumbleA(void* sPad, std::uint32_t p2, std::uint32_t p3) {
    DetourActiveGuard guard;
    if (IsInAllyExecContext()) return;
    g_orig_smhpad_rumble_a(sPad, p2, p3);
}

void __fastcall Detour_SMhPadRumbleB(void* sPad, void* p2) {
    DetourActiveGuard guard;
    const auto* focus = g_focus.GetControlFocusContext();
    if (CurrentAllyContext() != (focus->IsHost() ? nullptr : focus)) return;
    g_orig_smhpad_rumble_b(sPad, p2);
}

void __fastcall Detour_SMhGuiNotify(void* sGui, std::int32_t notifyId, std::uint8_t p3) {
    DetourActiveGuard guard;
    if (!IsCurrentContextViewFocus()) return;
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
    if (IsInAllyExecContext()) return;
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
    if (IsInAllyExecContext()) return;
    g_orig_sscreenblur_set_a(blur, p2, p3);
}

void __fastcall Detour_SScreenBlurSetB(void* blur, float p2, std::uint32_t p3) {
    DetourActiveGuard guard;
    if (IsInAllyExecContext()) return;
    g_orig_sscreenblur_set_b(blur, p2, p3);
}

void __fastcall Detour_SScreenBlurSetC(void* blur, float p2, float p3, float p4,
                                       std::uint32_t p5, std::uint32_t p6) {
    DetourActiveGuard guard;
    if (IsInAllyExecContext()) return;
    g_orig_sscreenblur_set_c(blur, p2, p3, p4, p5, p6);
}

void __fastcall Detour_SChatAutoShoutout(void* sChat, std::uint32_t shoutId) {
    DetourActiveGuard guard;
    if (IsInAllyExecContext()) return;
    g_orig_schat_auto_shoutout(sChat, shoutId);
}

void __fastcall Detour_SChatShowMessage(void* sChat, const char* msg, float p3,
                                        std::uint32_t p4, std::uint8_t p5) {
    DetourActiveGuard guard;
    if (IsInAllyExecContext()) return;
    g_orig_schat_show_message(sChat, msg, p3, p4, p5);
}

void __fastcall Detour_SChatWideRangeMsg(void* sChat, std::uint32_t msgKind, std::int32_t playerIdx) {
    DetourActiveGuard guard;
    if (IsInAllyExecContext()) return;
    g_orig_schat_wide_range_msg(sChat, msgKind, playerIdx);
}

void __fastcall Detour_SaveUnlockGuildCardBit(void* save, std::uint32_t bit) {
    DetourActiveGuard guard;
    if (IsInAllyExecContext()) return;
    g_orig_save_unlock_guild_card_bit(save, bit);
}

void __fastcall Detour_SaveRecordItemFound(void* save, std::uint32_t itemId) {
    DetourActiveGuard guard;
    if (IsInAllyExecContext()) return;
    g_orig_save_record_item_found(save, itemId);
}

void __fastcall Detour_SQuestIncItemUsed(void* sq) {
    DetourActiveGuard guard;
    if (IsInAllyExecContext() || !sq) return;
    if (CRefAt<std::int32_t>(sq, 0x38U) == 2 && CRefAt<std::int32_t>(sq, 0x54U) == 2) {
        ++RefAt<std::uint32_t>(sq, 0x17104U);
        EngineFn<FnVoidPtr_t>(g_base, kRvaFnSQuestStatTail)(sq);
    }
}

void __fastcall Detour_SQuestIncStatByIdx(void* sq, std::int32_t idx) {
    DetourActiveGuard guard;
    if (IsInAllyExecContext() || !sq || idx < 0) return;
    if (CRefAt<std::int32_t>(sq, 0x38U) == 2 && CRefAt<std::int32_t>(sq, 0x54U) == 2) {
        ++RefAt<std::uint32_t>(sq, 0x170C0U + static_cast<std::size_t>(idx) * 4U);
        EngineFn<FnVoidPtr_t>(g_base, kRvaFnSQuestStatTail)(sq);
    }
}

void __fastcall Detour_SQuestAddStatD8(void* sq, std::int32_t delta) {
    DetourActiveGuard guard;
    if (IsInAllyExecContext() || !sq) return;
    if (CRefAt<std::int32_t>(sq, 0x38U) == 2 && CRefAt<std::int32_t>(sq, 0x54U) == 2) {
        RefAt<std::int32_t>(sq, 0x170D8U) += delta;
        EngineFn<FnVoidPtr_t>(g_base, kRvaFnSQuestStatTail)(sq);
    }
}

void __fastcall Detour_SQuestRecordMount(void* sq) {
    DetourActiveGuard guard;
    if (IsInAllyExecContext() || !sq) return;
    if (CRefAt<std::int32_t>(sq, 0x38U) == 2 && CRefAt<std::int32_t>(sq, 0x54U) == 2) {
        ++RefAt<std::uint32_t>(sq, 0x170ACU);
        EngineFn<FnVoidPtr_t>(g_base, kRvaFnSQuestStatTail)(sq);
    }
}

void __fastcall Detour_SQuestIncStatE0(void* sq) {
    DetourActiveGuard guard;
    if (IsInAllyExecContext() || !sq) return;
    if (CRefAt<std::int32_t>(sq, 0x38U) == 2 && CRefAt<std::int32_t>(sq, 0x54U) == 2) {
        ++RefAt<std::uint32_t>(sq, 0x170E0U);
        EngineFn<FnVoidPtr_t>(g_base, kRvaFnSQuestStatTail)(sq);
    }
}

void __fastcall Detour_YokuryuWarpOnEnter(void* transObj) {
    DetourActiveGuard guard;
    AllyYokuryuWarpScope warpScope(transObj);
    g_orig_yokuryu_warp_on_enter(transObj);
}

void __fastcall Detour_CmdCtrlCalcStickDir(void* cmdCtrl) {
    DetourActiveGuard guard;
    auto* slot = CurrentAllyContext();
    if (!cmdCtrl || !slot || CRefAt<std::uint8_t>(cmdCtrl, 0x9E3U) == 0U) {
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
    const std::uint8_t origRes = g_orig_modoridama_update(act);
    return HandleAllyModoridamaUpdate(act, origRes != 0U) ? 1U : origRes;
}

void* __fastcall Detour_SUserDataGetSave(void* sUserData) {
    DetourActiveGuard guard;
    if (auto* ctx = CurrentAllyContext(); ctx && ctx->IsActive() &&
        !IsEffectiveMirrorMode(*ctx) && ctx->inventory.IsProfileOverrideEnabled()) {
        const std::uintptr_t callerRva =
            reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - g_base;
        if (ContainsSortedRetRva(kAllyCtrlSaveRetRvas, callerRva)) {
            if (void* save = ctx->inventory.shadow_save.GetSynced(ctx->inventory)) {
                ctx->telemetry.shadow_save_hits.fetch_add(1, std::memory_order_relaxed);
                return save;
            }
        }
    }
    return g_orig_suserdata_get_save(sUserData);
}

std::uint8_t __fastcall Detour_UAiEmSetTargetCombatState(void* aiEm, void* pl, std::int32_t state) {
    DetourActiveGuard guard;
    const std::uint8_t res = g_orig_uaiem_set_target_combat_state(aiEm, pl, state);
    if (pl && g_players.FindAllyByPlayer(pl)) {
        // Keep mCombatManager.mTargetList updated locally, but never let 0x141BB4870
        // transmit cPacketEmStateMessage for local fake Ally in online sessions.
        return 0U;
    }
    return res;
}

std::int32_t __fastcall Detour_ActGestureOnEval(void* transObj) {
    DetourActiveGuard guard;
    void* owner = transObj ? CRefAt<void*>(transObj, 0x28U) : nullptr;
    if (auto* ctx = g_players.FindAllyByPlayer(owner); ctx && IsUnitLive(owner)) {
        SimContextScope execScope(ctx);
        AllyHostMenuBlockScope menuScope(false);
        return g_orig_act_gesture_on_eval(transObj);
    }
    return g_orig_act_gesture_on_eval(transObj);
}

std::int32_t __fastcall Detour_ActPoseOnEval(void* transObj) {
    DetourActiveGuard guard;
    void* owner = transObj ? CRefAt<void*>(transObj, 0x28U) : nullptr;
    if (auto* ctx = g_players.FindAllyByPlayer(owner); ctx && IsUnitLive(owner)) {
        SimContextScope execScope(ctx);
        AllyHostMenuBlockScope menuScope(false);
        return g_orig_act_pose_on_eval(transObj);
    }
    return g_orig_act_pose_on_eval(transObj);
}

void __fastcall Detour_CCamShakeMgrStop(void* shakeMgr, std::int32_t idx) {
    DetourActiveGuard guard;
    if (!IsCurrentContextViewFocus()) {
        return;
    }
    g_orig_ccamshakemgr_stop(shakeMgr, idx);
}

void __fastcall Detour_PlCamCtrlSub99B50(void* camCtrl) {
    DetourActiveGuard guard;
    if (IsInAllyExecContext()) {
        return;
    }
    g_orig_plcamctrl_sub99b50(camCtrl);
}

class ScopedBackgroundCameraSlot {
public:
    explicit ScopedBackgroundCameraSlot(void* camCtrl) noexcept
        : sCam_(ReadGlobalPtr(g_base, kRvaGlobalSMhCamera)) {
        if (!sCam_) return;
        auto& active = RefAt<void*>(sCam_, kOffSMhCameraActive);
        savedActive_ = active;
        savedFlag_ = CRefAt<std::uint8_t>(sCam_, kOffSMhCameraVp0ActiveFlag);
        void* ownerCam = CRefAt<void*>(camCtrl, kOffPlCamCtrlCamera);
        if (IsUnitLive(ownerCam)) active = ownerCam;
    }

    ~ScopedBackgroundCameraSlot() {
        if (!sCam_) return;
        RefAt<void*>(sCam_, kOffSMhCameraActive) = savedActive_;
        RefAt<std::uint8_t>(sCam_, kOffSMhCameraVp0ActiveFlag) = savedFlag_;
    }

    ScopedBackgroundCameraSlot(const ScopedBackgroundCameraSlot&) = delete;
    ScopedBackgroundCameraSlot& operator=(const ScopedBackgroundCameraSlot&) = delete;

private:
    void* sCam_;
    void* savedActive_ = nullptr;
    std::uint8_t savedFlag_ = 0U;
};

void __fastcall Detour_PlCamCtrlMove(void* camCtrl) {
    DetourActiveGuard guard;
    if (IsCurrentContextViewFocus() && GetEventDemoState(g_base) < 2U) {
        g_orig_plcamctrl_move(camCtrl);
        return;
    }
    ScopedBackgroundCameraSlot cameraSlot(camCtrl);
    g_orig_plcamctrl_move(camCtrl);
}

void __fastcall Detour_PlCamCtrlUpdateAutoTarget(void* camCtrl) {
    DetourActiveGuard guard;
    if (IsInAllyExecContext()) {
        return;
    }
    g_orig_plcamctrl_update_auto_target(camCtrl);
}

float* __fastcall Detour_PlCamCtrlReadMouseDelta(void* camCtrl, float* outVec2) {
    DetourActiveGuard guard;
    if (IsSuppressingHostInput() || VirtualInputContext()) {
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
    if (IsCurrentContextViewFocus()) {
        g_orig_plcamctrl_update_render_dof(camCtrl);
        return;
    }

    auto* render = static_cast<std::uint8_t*>(ReadGlobalPtr(g_base, kRvaGlobalSMhRender));
    float passThrough[4];
    if (render) std::memcpy(passThrough, render + kOffSMhRenderPassThroughNear, sizeof(passThrough));
    g_orig_plcamctrl_update_render_dof(camCtrl);
    if (render) std::memcpy(render + kOffSMhRenderPassThroughNear, passThrough, sizeof(passThrough));
}

void __fastcall Detour_SMhCamClearAllShakes(void* sMhCam) {
    DetourActiveGuard guard;
    if (IsSuppressingSTimeKill()) {
        return;
    }
    const std::uintptr_t callerRva =
        reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - g_base;
    if (callerRva == 0x12711D9U || callerRva == 0x129358EU ||
        callerRva == 0x12A4D89U || callerRva == 0x12A907AU) {
        if (!IsCurrentContextViewFocus()) {
            return;
        }
    } else if (IsInAllyExecContext()) {
        return;
    }
    g_orig_smhcam_clear_all_shakes(sMhCam);
}

std::uint32_t __fastcall Detour_SMhCamAddShake(void* sMhCam, const void* param, const float* pos) {
    DetourActiveGuard guard;
    const auto* focus = g_focus.GetViewFocusContext();
    if (CurrentAllyContext() != (focus->IsHost() ? nullptr : focus)) return 0xFFFFFFFFU;
    return g_orig_smhcam_add_shake(sMhCam, param, pos);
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
    if (!desired->IsHost() && cam == GetLiveHostCamera()) return true;
    const auto* owner = g_players.FindAllyByCam(cam);
    return owner && owner != desired;
}

bool ShouldForceHostFocus() {
    return g_shutting_down.load(std::memory_order_acquire) ||
           GetEventDemoState(g_base) >= 2U || IsQuestExiting(g_base);
}

void ReconcileViewportCamera(void* sMhCam) {
    SyncViewFocusFilterUnits();
    const auto* desired = ShouldForceHostFocus() ? &g_players.Host() : g_focus.GetViewFocusContext();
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
    ReconcileViewportCamera(sMhCam);
    g_orig_smhcamera_move(sMhCam);
}

void __fastcall Detour_SCameraDraw(void* sCam, void* drawCtx, void* viewCtx, std::uint32_t passIdx) {
    DetourActiveGuard guard;
    g_orig_scamera_draw(sCam, drawCtx, viewCtx, passIdx);
}

bool ShouldSkipLocalPlayerFilterDraw(const void* fUnit) {
    if (!fUnit) return false;
    const void* host = GetHostMainPlayer(ReadGlobalPtr(g_base, kRvaGlobalSPlayer));
    const void* desiredPl = ShouldForceHostFocus() ? host : ResolveViewFocusPlayer(nullptr);
    const void* desiredCtrl = nullptr;
    const void* ownerCtrl = nullptr;
    const auto checkPlayerFilters = [&](const void* pl, const void* ctrl) {
        if (!ctrl) return;
        if (pl == desiredPl) {
            desiredCtrl = ctrl;
        } else if (ownerCtrl) {
            return;
        }
        for (std::size_t off : kPlFilterUnitOffsets) {
            if (CRefAt<void*>(ctrl, kOffPlMasterFilterCtrl + off) == fUnit) {
                ownerCtrl = ctrl;
                break;
            }
        }
    };

    if (IsUnitLive(host)) checkPlayerFilters(host, CRefAt<void*>(host, kOffUPlayerHmCtrl));
    g_players.ForEachAlly([&](const LocalPlayerContext& ctx) {
        if (!ctx.IsNonIdle()) return;
        const void* pl = ctx.identity.player.load(std::memory_order_acquire);
        if (IsUnitLive(pl)) checkPlayerFilters(pl, ctx.identity.ctrl.load(std::memory_order_acquire));
    });
    return ownerCtrl && ownerCtrl != desiredCtrl;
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
    if (ShouldForceHostFocus()) return IsInAllyExecContext() || g_players.FindAllyByCam(cam);
    return !IsCurrentContextViewFocus() || IsNonDesiredLocalPlayerCam(cam, g_focus.GetViewFocusContext());
}

void __fastcall Detour_SCameraSetActiveCamRaw(void* sCam, std::int32_t vpIdx, void* cam) {
    DetourActiveGuard guard;
    if (ShouldBlockCameraTarget(cam)) return;
    g_orig_scamera_set_active_cam_raw(sCam, vpIdx, cam);
}

void __fastcall Detour_SMhCameraBlendToCam(void* sMhCam, void* targetCam, const void* blendParam) {
    DetourActiveGuard guard;
    if (ShouldBlockCameraTarget(targetCam)) return;
    g_orig_smhcamera_blend_to_cam(sMhCam, targetCam, blendParam);
}

void ReturnToMainForFocus(FnSMhCameraReturnToMain_t original, void* sMhCam, const void* blendParam,
                          std::optional<float> subCamDur = std::nullopt) {
    const bool forceHost = ShouldForceHostFocus();
    auto* focus = forceHost ? &g_players.Host() : g_focus.GetViewFocusContext();
    auto* caller = CurrentAllyContext();
    if (!caller) caller = &g_players.Host();
    if (caller != focus) {
        if (subCamDur) KillPlayerSubCam(caller, *subCamDur);
        return;
    }
    SimContextScope scope(forceHost ? nullptr : focus);
    original(sMhCam, blendParam);
}

void __fastcall Detour_SMhCameraReturnToMain(void* sMhCam, const void* blendParam) {
    DetourActiveGuard guard;
    ReturnToMainForFocus(g_orig_smhcamera_return_to_main, sMhCam, blendParam);
}

void __fastcall Detour_SMhCameraReturnToMain2(void* sMhCam, const void* blendParam) {
    DetourActiveGuard guard;
    ReturnToMainForFocus(g_orig_smhcamera_return_to_main_2, sMhCam, blendParam,
                         blendParam ? CRefAt<float>(blendParam, 4U) : 0.0f);
}

void __fastcall Detour_SMhCameraReturnToMainInstant(void* sMhCam) {
    DetourActiveGuard guard;

    constexpr std::uintptr_t kInstantCamEaseRva = 0x21748C0U;
    struct InstantCamBlendParam {
        std::int32_t vp;
        float dur;
        float rotDur;
        std::uint32_t pad;
        std::uintptr_t ease;
        std::uint32_t flags;
    };
    static_assert(offsetof(InstantCamBlendParam, ease) == 0x10U && offsetof(InstantCamBlendParam, flags) == 0x18U);
    const InstantCamBlendParam param{0, 0.0f, 1.0f, 0U, g_base + kInstantCamEaseRva, 0U};
    ReturnToMainForFocus(g_orig_smhcamera_return_to_main_2, sMhCam, &param, 0.0f);
}

void __fastcall Detour_PlMasterUpdateSlingerAimFlags(void* ctrl) {
    DetourActiveGuard guard;
    void* gui = IsCurrentContextViewFocus() ? nullptr : ReadGlobalPtr(g_base, kRvaGlobalSMhGui);
    if (!gui) {
        g_orig_plmaster_update_slinger_aim_flags(ctrl);
        return;
    }
    auto& reticleFlag = RefAt<std::uint8_t>(gui, kOffSMhGuiSlingerReticleFlag);
    const auto savedFlag = reticleFlag;
    g_orig_plmaster_update_slinger_aim_flags(ctrl);
    reticleFlag = savedFlag;
}

void __fastcall Detour_PlMasterReadPad(void* ctrl) {
    DetourActiveGuard guard;
    if (ctrl && !g_players.FindAllyByCtrl(ctrl) && g_focus.IsControllingAlly()) {
        RefAt<std::uint64_t>(ctrl, kOffPlMasterVPadBits) = 0ULL;
        RefAt<float>(ctrl, kOffPlMasterVPadLStickX) = 0.0f;
        RefAt<float>(ctrl, kOffPlMasterVPadLStickY) = 0.0f;
        RefAt<float>(ctrl, kOffPlMasterVPadRStickX) = 0.0f;
        RefAt<float>(ctrl, kOffPlMasterVPadRStickY) = 0.0f;
        RefAt<std::uint8_t>(ctrl, kOffPlMasterCamRelative) = 0U;
        return;
    }
    InvokeOrigPlMasterReadPad(ctrl);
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
        return;
    }

    const bool recording = IsInputRecordingActive();
    const auto flags = HostInputFlags();
    bool hostCamera = false;
    if (flags || recording) {
        void* sPl = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
        void* mainPl = sPl ? GetHostMainPlayer(sPl) : nullptr;
        hostCamera = mainPl && IsUnitLive(mainPl) && CRefAt<void*>(mainPl, kOffUPlayerCamera) == cam;
        if (hostCamera && flags) {
            if (void* hostCtrl = CRefAt<void*>(mainPl, kOffUPlayerHmCtrl)) {
                std::memset(static_cast<std::uint8_t*>(hostCtrl) + kOffPlMasterCamCtrl + kOffPlCamCtrlMouseStart,
                            0, 0x28U);
            }
        }
    }
    {
        SimContextScope hostScope(hostCamera && flags ? &g_players.Host() : nullptr, flags);
        g_orig_umhcamera_move(cam);
    }
    if (hostCamera && recording && !g_shutting_down.load(std::memory_order_acquire)) {
        CommitHostPostCamTick(CRefAt<float>(cam, kOffUMhCamPitchDeg), CRefAt<float>(cam, kOffUMhCamYawDeg));
    }
}

struct PadStick {
    float x;
    float y;
};

PadStick ReadAllyPadStick(const LocalPlayerContext& ctx, std::int32_t stickIdx) {
    const auto& pad = ctx.input.virtual_pad;
    if (stickIdx == 0) {
        if (pad.mash_trigger && std::hypot(pad.lx, pad.ly) < 0.5f) {
            return {pad.mash_phase != 0U ? 1.0f : -1.0f, 0.0f};
        }
        return {pad.lx, pad.ly};
    }
    if (stickIdx == 1) {
        return {pad.rx, pad.ry};
    }
    return {};
}

constexpr std::uint32_t kAllyPadActionCount = 46U;

bool HasAllyPadAction(std::uint64_t bits, std::uint32_t actionIdx) {
    return actionIdx < kAllyPadActionCount && ((bits >> actionIdx) & 1ULL) != 0ULL;
}

float __fastcall Detour_SMhPadGetStickMag(void* sPad, std::int32_t stickIdx, std::int32_t padIdx) {
    DetourActiveGuard guard;
    if (IsSuppressingHostInput()) return 0.0f;
    auto* slot = VirtualInputContext();
    if (!slot) {
        return g_orig_smhpad_get_stick_mag(sPad, stickIdx, padIdx);
    }
    const auto& ctx = *slot;
    const auto stick = ReadAllyPadStick(ctx, stickIdx);
    return std::clamp(std::hypot(stick.x, stick.y), 0.0f, 1.0f);
}

float __fastcall Detour_SMhPadGetStickX(void* sPad, std::int32_t stickIdx, std::int32_t padIdx) {
    DetourActiveGuard guard;
    if (IsSuppressingHostInput()) return 0.0f;
    auto* slot = VirtualInputContext();
    if (!slot) {
        return g_orig_smhpad_get_stick_x(sPad, stickIdx, padIdx);
    }
    const auto& ctx = *slot;
    return ReadAllyPadStick(ctx, stickIdx).x;
}

float __fastcall Detour_SMhPadGetStickY(void* sPad, std::int32_t stickIdx, std::int32_t padIdx) {
    DetourActiveGuard guard;
    if (IsSuppressingHostInput()) return 0.0f;
    auto* slot = VirtualInputContext();
    if (!slot) {
        return g_orig_smhpad_get_stick_y(sPad, stickIdx, padIdx);
    }
    const auto& ctx = *slot;
    return ReadAllyPadStick(ctx, stickIdx).y;
}

std::uint8_t __fastcall Detour_SMhPadIsRawBtn(void* sPad, std::int32_t layerIdx,
                                           std::uint32_t rawBitMask, std::int32_t padIdx) {
    DetourActiveGuard guard;
    if (IsSuppressingHostInput()) return 0U;
    auto* slot = VirtualInputContext();
    if (!slot) {
        return g_orig_smhpad_is_raw_btn(sPad, layerIdx, rawBitMask, padIdx);
    }
    const auto& ctx = *slot;
    if (layerIdx != 0) return 0U;

    const auto& pad = ctx.input.virtual_pad;
    if (pad.mash_trigger && (rawBitMask & 0xF000U) != 0U) return 1U;
    const std::uint64_t triggers = pad.trig_vpad_bits;
    if (triggers == 0ULL) return 0U;

    if (sPad) {
        for (std::uint32_t i = 0U; i < kAllyPadActionCount; ++i) {
            if (!HasAllyPadAction(triggers, i)) continue;
            const auto bind = CRefAt<std::uint32_t>(sPad, 0xE90U + i * 4U);
            if ((bind & 0xFFFFU) != 0xFFFFU && (bind & rawBitMask) != 0U) {
                return 1U;
            }
        }
        return 0U;
    }

    struct RawBinding {
        std::uint32_t action;
        std::uint32_t mask;
    };
    constexpr RawBinding kFallbackBindings[] = {
        {3U, 0x8000U}, {4U, 0x2000U}, {6U, 0x1000U}, {7U, 0x4000U}
    };
    for (const auto& bind : kFallbackBindings) {
        if (HasAllyPadAction(triggers, bind.action) && (rawBitMask & bind.mask) != 0U) {
            return 1U;
        }
    }
    return 0U;
}

std::uint8_t __fastcall Detour_SMhPadIsAction(void* sPad, std::uint32_t actionIdx, std::int32_t padIdx) {
    DetourActiveGuard guard;
    if (IsSuppressingHostInput()) return 0U;
    auto* slot = VirtualInputContext();
    if (!slot) {
        return g_orig_smhpad_is_action(sPad, actionIdx, padIdx);
    }
    const auto& ctx = *slot;
    return static_cast<std::uint8_t>(HasAllyPadAction(ctx.input.virtual_pad.trig_vpad_bits, actionIdx));
}

std::uint8_t __fastcall Detour_SMhPadIsActionHeld(void* sPad, std::uint32_t actionIdx, std::int32_t padIdx) {
    DetourActiveGuard guard;
    if (IsSuppressingHostInput()) return 0U;
    auto* slot = VirtualInputContext();
    if (!slot) {
        return g_orig_smhpad_is_action_held(sPad, actionIdx, padIdx);
    }
    const auto& ctx = *slot;
    return static_cast<std::uint8_t>(HasAllyPadAction(ctx.input.virtual_pad.cur_vpad_bits, actionIdx));
}

std::uint8_t __fastcall Detour_SMhPadIsBtnHeldThresh(void* sPad, std::uint32_t actionIdx,
                                                    float thresh, std::uint32_t padIdx) {
    DetourActiveGuard guard;
    if (IsSuppressingHostInput() || VirtualInputContext() || !sPad) return 0U;

    const std::size_t padBase = static_cast<std::size_t>(padIdx) * 0x8D0U;
    if (actionIdx == 0U || actionIdx == 1U) {
        const std::uint32_t swapMask = CRefAt<std::uint32_t>(sPad, actionIdx == 0U ? 0xBACU : 0xBB0U);
        if (swapMask == 0x2000U || swapMask == 0x4000U) {
            if ((CRefAt<std::uint32_t>(sPad, padBase + 0xDA0U) & swapMask) == 0U) return 0U;
            const std::size_t threshOff = (swapMask == 0x2000U) ? 0xE04U : 0xE08U;
            return static_cast<std::uint8_t>(!(thresh > CRefAt<float>(sPad, padBase + threshOff)));
        }
    }

    const std::size_t mapIdx = static_cast<std::size_t>(padIdx) * 0x234U + actionIdx;
    const std::uint32_t bit = CRefAt<std::uint32_t>(sPad, 0x10F4U + mapIdx * 4U);
    if (((CRefAt<std::uint32_t>(sPad, padBase + 0xDA0U) >> (bit & 31U)) & 1U) == 0U) return 0U;
    return static_cast<std::uint8_t>(
        !(thresh > CRefAt<float>(sPad, padBase + 0xDD0U + static_cast<std::size_t>(bit) * 4U)));
}

bool IsHostKbMouseBlockedByPad() {
    const void* sPad = ReadGlobalPtr(g_base, kRvaGlobalSMhPad);
    return !sPad || (CRefAt<std::uint32_t>(sPad, 0xE58U) & 2U) != 0U ||
           (CRefAt<std::uint32_t>(sPad, 0xE78U) & 2U) != 0U;
}

std::uint8_t __fastcall Detour_SMhKbIsActionHeldThresh(void* kb, std::uint32_t actionIdx, float thresh) {
    DetourActiveGuard guard;
    if (IsSuppressingHostInput() || VirtualInputContext() || !kb || IsHostKbMouseBlockedByPad()) return 0U;

    return static_cast<std::uint8_t>(
        thresh <= CRefAt<float>(kb, 0x1420U + static_cast<std::size_t>(actionIdx) * 4U));
}

std::uint8_t __fastcall Detour_SMhKbIsActionDown(void* kb, std::uint32_t actionIdx) {
    DetourActiveGuard guard;
    if (IsSuppressingHostInput() || VirtualInputContext() || !kb || IsHostKbMouseBlockedByPad()) return 0U;

    const std::size_t wordOff = 0x13E0U + static_cast<std::size_t>(actionIdx >> 5U) * 4U;
    return static_cast<std::uint8_t>((CRefAt<std::uint32_t>(kb, wordOff) >> (actionIdx & 31U)) & 1U);
}

std::uint8_t __fastcall Detour_SMhMouseIsActionDown(void* mouse, std::uint32_t actionIdx) {
    DetourActiveGuard guard;
    if (IsSuppressingHostInput() || VirtualInputContext() || !mouse || IsHostKbMouseBlockedByPad()) return 0U;

    const std::uint64_t count = CRefAt<std::uint64_t>(mouse, 0x450U + (static_cast<std::size_t>(actionIdx) << 5U));
    if (count == 0ULL) return 0U;

    const auto* maskTable = reinterpret_cast<const std::uint32_t*>(g_base + kRvaDataMouseBtnMaskTable);
    const std::size_t baseSlot = static_cast<std::size_t>(actionIdx) * 8U + 0x110U;
    std::uint8_t hit = 0U;
    for (std::uint32_t i = 0U; static_cast<std::uint64_t>(i) < count; ++i) {
        const std::int32_t code = CRefAt<std::int32_t>(mouse, (baseSlot + static_cast<std::size_t>(i)) * 4U);
        if (code < 0) continue;
        if (code == 5) return (CRefAt<std::int32_t>(mouse, 0x17CU) > 0) ? 1U : 0U;
        if (code == 6) return ((CRefAt<std::uint32_t>(mouse, 0x17CU) >> 31U) != 0U) ? 1U : 0U;
        if (hit == 0U && (CRefAt<std::uint32_t>(mouse, 0x180U) & maskTable[code]) != 0U) hit = 1U;
    }
    return hit;
}

std::uint8_t __fastcall Detour_SMhMouseIsActionHeldThresh(void* mouse, std::uint32_t actionIdx, float thresh) {
    DetourActiveGuard guard;
    if (IsSuppressingHostInput() || VirtualInputContext()) return 0U;
    return g_orig_smhmouse_is_action_held_thresh(mouse, actionIdx, thresh);
}

void __fastcall Detour_CmdRStickSetKbAxes(void* rStick, std::uint8_t downFlag, std::uint8_t leftFlag,
                                        std::uint8_t rightFlag, std::uint8_t upFlag) {
    DetourActiveGuard guard;
    if (!rStick) return;
    if (IsSuppressingHostInput() || VirtualInputContext()) {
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

void __fastcall Detour_SQuestIncStatAction(void* sQuest, std::uint32_t idx) {
    DetourActiveGuard guard;
    if (IsInAllyExecContext() || !sQuest) return;
    if (CRefAt<std::uint32_t>(sQuest, 0x38U) == 2U &&
        CRefAt<std::uint32_t>(sQuest, 0x54U) == 2U && idx < 4U) {
        ++RefAt<std::uint32_t>(sQuest, 0x17118U + static_cast<std::size_t>(idx) * 4U);
        EngineFn<FnVoidPtr_t>(g_base, kRvaFnSQuestStatTail)(sQuest);
    }
}

void __fastcall Detour_SMhTelemetryRecord(void* mgr, std::uint32_t idx) {
    DetourActiveGuard guard;
    if (IsInAllyExecContext() || !mgr) return;
    if (idx >= CRefAt<std::uint32_t>(mgr, 0x48U)) return;
    auto* entry = CRefAt<std::uint8_t*>(mgr, 0x40U) + (static_cast<std::size_t>(idx) << 5U);
    if ((CRefAt<std::uint8_t>(entry, 0x02U) & 1U) == 0U) return;

    const std::uint16_t seq = ++RefAt<std::uint16_t>(mgr, 0x58U);
    RefAt<std::uint32_t>(entry, 0x04U) = 0U;
    RefAt<std::uint32_t>(entry, 0x08U) = CRefAt<std::uint32_t>(mgr, 0x54U);
    const void* telemetryClock = ReadGlobalPtr(g_base, kRvaGlobalSMhTelemetryClock);
    const std::uint32_t clk50 = telemetryClock ? CRefAt<std::uint32_t>(telemetryClock, 0x50U) : 0U;
    const std::uint64_t cur10 = CRefAt<std::uint64_t>(entry, 0x10U) & 0xFFFF000000000000ULL;
    RefAt<std::uint8_t>(entry, 0x18U) = 1U;
    RefAt<std::uint64_t>(entry, 0x10U) = cur10 | (static_cast<std::uint64_t>(clk50) << 16U) | seq;
}

bool RemoveAllHooksInternal() {
    bool allRestored = true;
    allRestored = RemoveHook(g_hk_ccamshakemgr_update) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_hide_pop_icon) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_show_pop_icon) && allRestored;
    allRestored = RemoveHook(g_hk_scamera_world_to_screen) && allRestored;
    allRestored = RemoveHook(g_hk_ugui_hud_slinger_apply_msg) && allRestored;
    allRestored = RemoveHook(g_hk_swwise_spacial_move) && allRestored;
    allRestored = RemoveHook(g_hk_swwise_bgm_move) && allRestored;
    allRestored = RemoveHook(g_hk_smhwwise_update_listener) && allRestored;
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

    allRestored = RemoveHook(g_hk_smhmouse_is_action_down) && allRestored;
    allRestored = RemoveHook(g_hk_smhkb_is_action_down) && allRestored;
    allRestored = RemoveHook(g_hk_smhpad_is_btn_held_thresh) && allRestored;
    allRestored = RemoveHook(g_hk_smhmouse_is_action_held_thresh) && allRestored;
    allRestored = RemoveHook(g_hk_smhkb_is_action_held_thresh) && allRestored;
    allRestored = RemoveHook(g_hk_squest_add_monster_damage) && allRestored;
    allRestored = RemoveHook(g_hk_splayer_notify_hit_b) && allRestored;
    allRestored = RemoveHook(g_hk_splayer_notify_hit_a) && allRestored;
    allRestored = RemoveHook(g_hk_smhtelemetry_record) && allRestored;
    allRestored = RemoveHook(g_hk_squest_inc_stat_action) && allRestored;
    allRestored = RemoveHook(g_hk_cmd_rstick_set_kb_axes) && allRestored;
    allRestored = RemoveHook(g_hk_smhpad_is_action_held) && allRestored;
    allRestored = RemoveHook(g_hk_smhpad_is_action) && allRestored;
    allRestored = RemoveHook(g_hk_smhpad_is_raw_btn) && allRestored;
    allRestored = RemoveHook(g_hk_smhpad_get_stick_y) && allRestored;
    allRestored = RemoveHook(g_hk_smhpad_get_stick_x) && allRestored;
    allRestored = RemoveHook(g_hk_smhpad_get_stick_mag) && allRestored;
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
    allRestored = RemoveHook(g_hk_squest_inc_item_used) && allRestored;
    allRestored = RemoveHook(g_hk_save_record_item_found) && allRestored;
    allRestored = RemoveHook(g_hk_save_unlock_guild_card_bit) && allRestored;
    allRestored = RemoveHook(g_hk_schat_wide_range_msg) && allRestored;
    allRestored = RemoveHook(g_hk_schat_show_message) && allRestored;
    allRestored = RemoveHook(g_hk_schat_auto_shoutout) && allRestored;
    allRestored = RemoveHook(g_hk_sscreenblur_set_c) && allRestored;
    allRestored = RemoveHook(g_hk_sscreenblur_set_b) && allRestored;
    allRestored = RemoveHook(g_hk_sscreenblur_set_a) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_display_popup) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_open_start_menu) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_item_toast) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_popup2) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_popup) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_notify) && allRestored;
    allRestored = RemoveHook(g_hk_smhpad_rumble_b) && allRestored;
    allRestored = RemoveHook(g_hk_smhpad_rumble_a) && allRestored;
    allRestored = RemoveHook(g_hk_splayer_end_stick_shell) && allRestored;
    allRestored = RemoveHook(g_hk_smhnetwork_dispatch_packet) && allRestored;
    allRestored = RemoveHook(g_hk_ushell_setbomb_detonate) && allRestored;
    allRestored = RemoveHook(g_hk_save_set_tutorial_bit) && allRestored;
    allRestored = RemoveHook(g_hk_splayer_reg_stick_shell) && allRestored;
    allRestored = RemoveHook(g_hk_sotomo_actbtn_popup) && allRestored;
    allRestored = RemoveHook(g_hk_sitem_can_add_item) && allRestored;
    allRestored = RemoveHook(g_hk_sinput_actbtn_cycle) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_actbtn_cycle_icon) && allRestored;
    allRestored = RemoveHook(g_hk_smhgui_actbtn_blocked) && allRestored;
    allRestored = RemoveHook(g_hk_sactbtn_hud_set_vis) && allRestored;
    allRestored = RemoveHook(g_hk_sactbtn_hud_reset) && allRestored;
    allRestored = RemoveHook(g_hk_sactbtn_push_candidate) && allRestored;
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
    allRestored = RemoveHook(g_hk_get_pouch_count_inner) && allRestored;
    allRestored = RemoveHook(g_hk_uplayer_consume_item) && allRestored;
    allRestored = RemoveHook(g_hk_wide_range_heal) && allRestored;
    allRestored = RemoveHook(g_hk_ugui_craft_execute) && allRestored;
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
    allRestored = RemoveHook(g_hk_plmaster_aim_fade_call) && allRestored;
    allRestored = RemoveHook(g_hk_em_dmg_auth) && allRestored;
    allRestored = RemoveHook(g_hk_hitstop) && allRestored;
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

void InvokeOrigPlMasterReadPad(void* ctrl) {
    g_orig_plmaster_read_pad(ctrl);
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
    if (!g_players.InitAllyShadowSaves()) {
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
        g_arena, g_hk_ugui_craft_execute, "uGUICraft::executeCraft", g_base + kRvaHookUGuiCraftExecute,
        kPrologueUGuiCraftExecute, sizeof(kPrologueUGuiCraftExecute),
        reinterpret_cast<void*>(&Detour_UGuiCraftExecute),
        reinterpret_cast<void**>(&g_orig_ugui_craft_execute));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_wide_range_heal, "PlMaster::wideRangeHeal", g_base + kRvaHookWideRangeHeal,
        kPrologueWideRangeHeal, sizeof(kPrologueWideRangeHeal),
        reinterpret_cast<void*>(&Detour_WideRangeHeal),
        reinterpret_cast<void**>(&g_orig_wide_range_heal));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_uplayer_consume_item, "uPlayer::consumeItem", g_base + kRvaHookUPlayerConsumeItem,
        kPrologueUPlayerConsumeItem, sizeof(kPrologueUPlayerConsumeItem),
        reinterpret_cast<void*>(&Detour_UPlayerConsumeItem),
        reinterpret_cast<void**>(&g_orig_uplayer_consume_item));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_get_pouch_count_inner, "sItem::getPouchCountInner", g_base + kRvaHookGetPouchCountInner,
        kPrologueGetPouchCountInner, sizeof(kPrologueGetPouchCountInner),
        reinterpret_cast<void*>(&Detour_GetPouchCountInner),
        reinterpret_cast<void**>(&g_orig_get_pouch_count_inner));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_modify_item_pouch, "sItem::modifyItemPouch", g_base + kRvaHookModifyItemPouch,
        kPrologueModifyItemPouch, sizeof(kPrologueModifyItemPouch),
        reinterpret_cast<void*>(&Detour_ModifyItemPouch),
        reinterpret_cast<void**>(&g_orig_modify_item_pouch));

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
        g_arena, g_hk_smhgui_actbtn_blocked, "sMhGUI::actBtnBlocked", g_base + kRvaHookSMhGuiActBtnBlocked,
        kPrologueSMhGuiActBtnBlocked, sizeof(kPrologueSMhGuiActBtnBlocked),
        reinterpret_cast<void*>(&Detour_SMhGuiActBtnBlocked),
        reinterpret_cast<void**>(&g_orig_smhgui_actbtn_blocked));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_smhgui_actbtn_cycle_icon, "sMhGUI::actBtnCycleIcon", g_base + kRvaHookSMhGuiActBtnCycleIcon,
        kPrologueSMhGuiActBtnCycleIcon, sizeof(kPrologueSMhGuiActBtnCycleIcon),
        reinterpret_cast<void*>(&Detour_SMhGuiActBtnCycleIcon),
        reinterpret_cast<void**>(&g_orig_smhgui_actbtn_cycle_icon));

    ok = ok && InstallDirectReplaceHook(
        g_hk_sinput_actbtn_cycle, "sInput::actBtnCycle", g_base + kRvaHookSInputActBtnCycle,
        kPrologueSInputActBtnCycle, sizeof(kPrologueSInputActBtnCycle),
        reinterpret_cast<void*>(&Detour_SInputActBtnCycle));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_sitem_can_add_item, "sItem::canAddItem", g_base + kRvaHookSItemCanAddItem,
        kPrologueSItemCanAddItem, sizeof(kPrologueSItemCanAddItem),
        reinterpret_cast<void*>(&Detour_SItemCanAddItem),
        reinterpret_cast<void**>(&g_orig_sitem_can_add_item));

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
        g_arena, g_hk_splayer_end_stick_shell, "sPlayer::endStickShell", g_base + kRvaHookSPlayerEndStickShell,
        kPrologueSPlayerEndStickShell, sizeof(kPrologueSPlayerEndStickShell),
        reinterpret_cast<void*>(&Detour_SPlayerEndStickShell),
        reinterpret_cast<void**>(&g_orig_splayer_end_stick_shell));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_smhpad_rumble_a, "sMhPad::rumbleA", g_base + kRvaHookSMhPadRumbleA,
        kPrologueSMhPadRumbleA, sizeof(kPrologueSMhPadRumbleA),
        reinterpret_cast<void*>(&Detour_SMhPadRumbleA),
        reinterpret_cast<void**>(&g_orig_smhpad_rumble_a));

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
        g_arena, g_hk_sscreenblur_set_c, "sScreenBlur::setC", g_base + kRvaHookSScreenBlurSetC,
        kPrologueSScreenBlurSetC, sizeof(kPrologueSScreenBlurSetC),
        reinterpret_cast<void*>(&Detour_SScreenBlurSetC),
        reinterpret_cast<void**>(&g_orig_sscreenblur_set_c));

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
        g_arena, g_hk_save_unlock_guild_card_bit, "save::unlockGuildCardBit", g_base + kRvaHookSaveUnlockGuildCardBit,
        kPrologueSaveUnlockGuildCardBit, sizeof(kPrologueSaveUnlockGuildCardBit),
        reinterpret_cast<void*>(&Detour_SaveUnlockGuildCardBit),
        reinterpret_cast<void**>(&g_orig_save_unlock_guild_card_bit));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_save_record_item_found, "save::recordItemFound", g_base + kRvaHookSaveRecordItemFound,
        kPrologueSaveRecordItemFound, sizeof(kPrologueSaveRecordItemFound),
        reinterpret_cast<void*>(&Detour_SaveRecordItemFound),
        reinterpret_cast<void**>(&g_orig_save_record_item_found));

    ok = ok && InstallDirectReplaceHook(
        g_hk_squest_inc_item_used, "sQuest::incItemUsed", g_base + kRvaHookSQuestIncItemUsed,
        kPrologueSQuestIncItemUsed, sizeof(kPrologueSQuestIncItemUsed),
        reinterpret_cast<void*>(&Detour_SQuestIncItemUsed));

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
        reinterpret_cast<void*>(&Detour_SQuestRecordMount));

    ok = ok && InstallDirectReplaceHook(
        g_hk_squest_inc_stat_e0, "sQuest::incStatE0", g_base + kRvaHookSQuestIncStatE0,
        kPrologueSQuestIncStatE0, sizeof(kPrologueSQuestIncStatE0),
        reinterpret_cast<void*>(&Detour_SQuestIncStatE0));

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

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_smhpad_get_stick_mag, "sMhPad::getStickMag", g_base + kRvaHookSMhPadGetStickMag,
        kPrologueSMhPadGetStickMag, sizeof(kPrologueSMhPadGetStickMag),
        reinterpret_cast<void*>(&Detour_SMhPadGetStickMag),
        reinterpret_cast<void**>(&g_orig_smhpad_get_stick_mag));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_smhpad_get_stick_x, "sMhPad::getStickX", g_base + kRvaHookSMhPadGetStickX,
        kPrologueSMhPadGetStickX, sizeof(kPrologueSMhPadGetStickX),
        reinterpret_cast<void*>(&Detour_SMhPadGetStickX),
        reinterpret_cast<void**>(&g_orig_smhpad_get_stick_x));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_smhpad_get_stick_y, "sMhPad::getStickY", g_base + kRvaHookSMhPadGetStickY,
        kPrologueSMhPadGetStickY, sizeof(kPrologueSMhPadGetStickY),
        reinterpret_cast<void*>(&Detour_SMhPadGetStickY),
        reinterpret_cast<void**>(&g_orig_smhpad_get_stick_y));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_smhpad_is_raw_btn, "sMhPad::isRawBtn", g_base + kRvaHookSMhPadIsRawBtn,
        kPrologueSMhPadIsRawBtn, sizeof(kPrologueSMhPadIsRawBtn),
        reinterpret_cast<void*>(&Detour_SMhPadIsRawBtn),
        reinterpret_cast<void**>(&g_orig_smhpad_is_raw_btn));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_smhpad_is_action, "sMhPad::isAction", g_base + kRvaHookSMhPadIsAction,
        kPrologueSMhPadIsAction, sizeof(kPrologueSMhPadIsAction),
        reinterpret_cast<void*>(&Detour_SMhPadIsAction),
        reinterpret_cast<void**>(&g_orig_smhpad_is_action));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_smhpad_is_action_held, "sMhPad::isActionHeld", g_base + kRvaHookSMhPadIsActionHeld,
        kPrologueSMhPadIsActionHeld, sizeof(kPrologueSMhPadIsActionHeld),
        reinterpret_cast<void*>(&Detour_SMhPadIsActionHeld),
        reinterpret_cast<void**>(&g_orig_smhpad_is_action_held));

    ok = ok && InstallDirectReplaceHook(
        g_hk_cmd_rstick_set_kb_axes, "CmdRStick::setKbAxes", g_base + kRvaHookCmdRStickSetKbAxes,
        kPrologueCmdRStickSetKbAxes, sizeof(kPrologueCmdRStickSetKbAxes),
        reinterpret_cast<void*>(&Detour_CmdRStickSetKbAxes));

    ok = ok && InstallDirectReplaceHook(
        g_hk_squest_inc_stat_action, "sQuest::incStatAction", g_base + kRvaHookSQuestIncStatAction,
        kPrologueSQuestIncStatAction, sizeof(kPrologueSQuestIncStatAction),
        reinterpret_cast<void*>(&Detour_SQuestIncStatAction));

    ok = ok && InstallDirectReplaceHook(
        g_hk_smhtelemetry_record, "sMhTelemetry::record", g_base + kRvaHookSMhTelemetryRecord,
        kPrologueSMhTelemetryRecord, sizeof(kPrologueSMhTelemetryRecord),
        reinterpret_cast<void*>(&Detour_SMhTelemetryRecord));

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

    ok = ok && InstallDirectReplaceHook(
        g_hk_smhkb_is_action_held_thresh, "sMhKb::isActionHeldThresh", g_base + kRvaHookSMhKbIsActionHeldThresh,
        kPrologueSMhKbIsActionHeldThresh, sizeof(kPrologueSMhKbIsActionHeldThresh),
        reinterpret_cast<void*>(&Detour_SMhKbIsActionHeldThresh));

    ok = ok && InstallTrampolineHook(
        g_arena, g_hk_smhmouse_is_action_held_thresh, "sMhMouse::isActionHeldThresh",
        g_base + kRvaHookSMhMouseIsActionHeldThresh,
        kPrologueSMhMouseIsActionHeldThresh, sizeof(kPrologueSMhMouseIsActionHeldThresh),
        reinterpret_cast<void*>(&Detour_SMhMouseIsActionHeldThresh),
        reinterpret_cast<void**>(&g_orig_smhmouse_is_action_held_thresh));

    ok = ok && InstallDirectReplaceHook(
        g_hk_smhpad_is_btn_held_thresh, "sMhPad::isBtnHeldThresh", g_base + kRvaHookSMhPadIsBtnHeldThresh,
        kPrologueSMhPadIsBtnHeldThresh, sizeof(kPrologueSMhPadIsBtnHeldThresh),
        reinterpret_cast<void*>(&Detour_SMhPadIsBtnHeldThresh));

    ok = ok && InstallDirectReplaceHook(
        g_hk_smhkb_is_action_down, "sMhKb::isActionDown", g_base + kRvaHookSMhKbIsActionDown,
        kPrologueSMhKbIsActionDown, sizeof(kPrologueSMhKbIsActionDown),
        reinterpret_cast<void*>(&Detour_SMhKbIsActionDown));

    ok = ok && InstallDirectReplaceHook(
        g_hk_smhmouse_is_action_down, "sMhMouse::isActionDown", g_base + kRvaHookSMhMouseIsActionDown,
        kPrologueSMhMouseIsActionDown, sizeof(kPrologueSMhMouseIsActionDown),
        reinterpret_cast<void*>(&Detour_SMhMouseIsActionDown));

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

    ok = ok && InstallDirectReplaceHook(
        g_hk_smhcamera_return_to_main_instant, "sMhCamera::returnToMainPlayerCamInstant",
        g_base + kRvaHookSMhCameraReturnToMainInstant,
        kPrologueSMhCameraReturnToMainInstant, sizeof(kPrologueSMhCameraReturnToMainInstant),
        reinterpret_cast<void*>(&Detour_SMhCameraReturnToMainInstant));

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

    if (!ok) {
        SetOrigRequestItemFn(nullptr);
        SetOrigRequestGestureFn(nullptr);
        const bool allRestored = RemoveAllHooksInternal();
        if (allRestored && WaitForDetoursToDrain(200U) && ActiveDetourCount() == 0) {
            g_players.ReleaseAllShadowSaves();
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
    const bool allRestored = RemoveAllHooksInternal();
    const bool drained = WaitForDetoursToDrain(200U);
    SetOrigRequestItemFn(nullptr);
    SetOrigRequestGestureFn(nullptr);
    if (allRestored && drained && ActiveDetourCount() == 0) {
        g_orig_splayer_get_main_player = nullptr;
        g_orig_uplayer_on_message = nullptr;
        g_players.ReleaseAllShadowSaves();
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

void SyncAudioFocusPlayer(void* excludingPl) {
    void* targetPl = ResolveViewFocusPlayer(excludingPl);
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

    void* bgm = ReadGlobalPtr(g_base, kRvaGlobalSWwiseBgmManager);
    rebindRef(bgm, kOffSWwiseBgmPlayerRef, false);
    rebindRef(bgm, kOffSWwiseBgmAltPlayerRef, true);
    rebindRef(ReadGlobalPtr(g_base, kRvaGlobalSWwiseSpacialData), kOffSWwiseSpacialPlayerRef, false);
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

void ResetActiveFilterCtrlCache() noexcept {
    g_active_filter_ctrl = nullptr;
}

void SyncViewFocusFilterUnits(void* excludingPl) {
    const auto hostPlayer = [] { return GetHostMainPlayer(ReadGlobalPtr(g_base, kRvaGlobalSPlayer)); };
    const auto playerCtrl = [](void* pl) -> void* {
        if (!IsUnitLive(pl)) return nullptr;
        const auto* ctx = g_players.FindByPlayer(pl);
        return ctx && !ctx->IsHost() ? ctx->identity.ctrl.load(std::memory_order_acquire)
                                     : CRefAt<void*>(pl, kOffUPlayerHmCtrl);
    };
    const bool hostOnly = ShouldForceHostFocus();
    void* desiredPl = hostOnly ? hostPlayer() : ResolveViewFocusPlayer(excludingPl);
    void* desiredCtrl = desiredPl != excludingPl ? playerCtrl(desiredPl) : nullptr;
    if (!excludingPl && desiredCtrl && desiredCtrl == g_active_filter_ctrl) return;

    void* sRender = ReadGlobalPtr(g_base, kRvaGlobalSMhRender);
    if (!sRender) {
        ResetActiveFilterCtrlCache();
        return;
    }
    const auto removeFilter = EngineFn<FnSMhRenderFilter_t>(g_base, kRvaFnSMhRenderRemoveFilter);
    const auto addFilter = EngineFn<FnSMhRenderFilter_t>(g_base, kRvaFnSMhRenderAddFilter);
    const auto applyFilters = [&](void* ctrl, bool add) {
        if (!ctrl || (!add && ctrl == desiredCtrl)) return;
        for (std::size_t off : kPlFilterUnitOffsets) {
            void* fUnit = CRefAt<void*>(ctrl, kOffPlMasterFilterCtrl + off);
            if (!IsUnitLive(fUnit)) continue;
            removeFilter(sRender, fUnit);
            if (add) addFilter(sRender, fUnit);
        }
    };

    void* host = hostOnly ? desiredPl : hostPlayer();
    applyFilters(playerCtrl(host), false);
    g_players.ForEachAlly([&](LocalPlayerContext& ctx) {
        void* ally = ctx.identity.player.load(std::memory_order_acquire);
        if (ally != excludingPl && IsUnitLive(ally)) {
            applyFilters(ctx.identity.ctrl.load(std::memory_order_acquire), false);
        }
    });
    applyFilters(playerCtrl(excludingPl), false);
    applyFilters(desiredCtrl, true);
    g_active_filter_ctrl = desiredCtrl;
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

void InvokeOrigUPlayerOnMessage(void* pl, void* msg) {
    if (!pl || !msg) return;
    FnUnitOnMessage_t fn = g_orig_uplayer_on_message;
    if (!fn) {
        fn = EngineFn<FnUnitOnMessage_t>(g_base, kRvaHookUPlayerOnMessage);
    }
    fn(pl, msg);
}

void ResetMpMissTracer() {
    AcquireSRWLockExclusive(&g_trace_lock);
    g_traced_count = 0U;
    ReleaseSRWLockExclusive(&g_trace_lock);
    g_engine_telemetry.mp_trace_hits.store(0ULL, std::memory_order_relaxed);
}

} // namespace mhw_ally
