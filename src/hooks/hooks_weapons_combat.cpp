// ============================================================================
//  Weapons, Shells & Combat AI Hooks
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
#include "mhw_ally/gameplay/world_delivery.h"
#include "mhw_ally/engine/hooks/camera_render_rvas.h"
#include "mhw_ally/engine/hooks/player_combat_rvas.h"

namespace mhw_ally {

namespace {

constexpr std::uint8_t kPrologueWeaponInitOwner[5] = {0xE8, 0x2F, 0xCA, 0xA2, 0xFF};

constexpr std::uint8_t kPrologueMonsterHitCounterAuthority[5] = {0xE8, 0x1A, 0xCD, 0x67, 0x01};

constexpr std::uint8_t kPrologueMonsterHitTransport[5] = {0xE8, 0x81, 0x5F, 0x7F, 0x01};

constexpr std::uint8_t kPrologueFloatShellTimerController[5] = {0xE8, 0xE8, 0x16, 0x8A, 0xFF};

constexpr std::uint8_t kPrologueWeaponMotionOwner[5] = {0xE8, 0x7B, 0x3C, 0xA3, 0xFF};

constexpr std::uint8_t kPrologueWeaponMotionActor[5] = {0xE8, 0xD7, 0x2E, 0xA3, 0xFF};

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

constexpr std::uint8_t kProloguePlayerPartInitActor[5] = {0xE8, 0x4F, 0xAC, 0xB0, 0xFF};

constexpr std::uint8_t kPrologueHitEffectView[5] = {0xE8, 0xB7, 0x53, 0x88, 0x01};

constexpr std::uint8_t kPrologueShellHitView[5] = {0xE8, 0x0A, 0x23, 0xAC, 0xFF};

constexpr std::uint8_t kPrologueEffectHitActor[5] = {0xE8, 0x59, 0x57, 0x88, 0x01};

constexpr std::uint8_t kPrologueFloatShellRecipient[5] = {0xE8, 0x7F, 0xEC, 0xA3, 0xFF};

constexpr std::uint8_t kPrologueFloatShellSourceController[5] = {0xE8, 0x66, 0x14, 0x8A, 0xFF};

constexpr std::uint8_t kPrologueArrowDeferredSource[5] = {0xE8, 0x01, 0xD0, 0xA5, 0xFF};

constexpr std::uint8_t kPrologueSlingerDeferredSource[5] = {0xE8, 0x61, 0x45, 0xA4, 0xFF};

constexpr std::uint8_t kPrologueMonsterSearchTarget[5] = {0xE8, 0xB0, 0x98, 0x69, 0x01};

constexpr std::uint8_t kPrologueFloatShellGrant[5] = {0xE8, 0x9E, 0x99, 0x9E, 0xFE};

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

constexpr std::uint8_t kPrologueArrowCreateHitShell[15] = {0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x20};

constexpr std::uint8_t kPrologueSlingerCreateHitShell[15] = {0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20};

constexpr std::uint8_t kPrologueSlingerCheckHit[15] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18};

constexpr std::uint8_t kPrologueLongSwordCounterShellMessage[16] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xFA, 0x48, 0x8B, 0xD9};

constexpr std::uint8_t kPrologueHeavyBowgunMove[18] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0xE8, 0x6E, 0x78, 0x00, 0x00};

constexpr std::uint8_t kPrologueLightBowgunMove[18] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0xD9, 0xE8, 0x9E, 0x57, 0x00, 0x00};

constexpr std::uint8_t kPrologueArrowHitReaction[16] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x60, 0x83, 0xB9, 0x58, 0x34, 0x00, 0x00, 0x00, 0x48, 0x8B, 0xD9};

constexpr std::uint8_t kPrologueSlingerHitReaction[14] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x60, 0x48, 0x8B, 0xD9, 0xE8, 0x92, 0x2C, 0xFF, 0xFF};

constexpr std::uint8_t kPrologueFloatShellMove[14] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0xF3, 0x0F, 0x10, 0x89, 0x20, 0x0E, 0x00, 0x00};

constexpr std::uint8_t kPrologueClawMessage[16] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0x02, 0x48, 0x8B, 0xF9};

constexpr std::uint8_t kPrologueKinsectMessage[16] = {0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0x02, 0x48, 0x8B, 0xD9};

constexpr std::uint8_t kPrologueMonsterCollisionMessage[16] = {0x48, 0x89, 0x5C, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0xDA, 0x48, 0x8B, 0xF9};

constexpr std::uint8_t kPrologueShellBreakableMessage[15] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18};

constexpr std::uint8_t kPrologueFloatShellMessage[16] = {0x48, 0x89, 0x5C, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0xFA, 0x48, 0x8B, 0xD9};

constexpr std::uint8_t kPrologueMonsterHitCounter[17] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x83, 0xB9, 0x88, 0x0A, 0x02, 0x00, 0x02};

constexpr std::uint8_t kPrologueMonsterHitReaction[15] = {0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20, 0x57, 0x48, 0x83, 0xEC, 0x30};

constexpr std::uint8_t kPrologueGunlanceCollisionQuery[17] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x83, 0xB9, 0x1C, 0x34, 0x00, 0x00, 0x21};

constexpr std::uint8_t kPrologueGunlanceCollisionUpdate[16] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x80, 0xB9, 0x02, 0x34, 0x00, 0x00, 0x00, 0x48, 0x8B, 0xDA};

constexpr std::uint8_t kPrologueGunlanceShotMessage[17] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x44, 0x8B, 0x81, 0x1C, 0x34, 0x00, 0x00};

constexpr std::uint8_t kPrologueGunlanceStakeSpawn[16] = {0x40, 0x53, 0x48, 0x81, 0xEC, 0xA0, 0x00, 0x00, 0x00, 0x83, 0xB9, 0x1C, 0x34, 0x00, 0x00, 0x20};

constexpr std::uint8_t kPrologueFloatShellSlotFirst[5] = {0xE8, 0x69, 0x4B, 0xF3, 0xFF};

constexpr std::uint8_t kPrologueFloatShellSlotSecond[5] = {0xE8, 0x54, 0x4B, 0xF3, 0xFF};

constexpr std::uint8_t kPrologueHornDequeueSongs[15] = {0x48, 0x89, 0x7C, 0x24, 0x10, 0x48, 0x8D, 0xB9, 0xD8, 0x24, 0x00, 0x00, 0x0F, 0xB6, 0x07};

constexpr std::uint8_t kPrologueHornRecitalSelfVfx[5] = {0xE8, 0x6B, 0xA5, 0xA1, 0xFF};

constexpr std::uint8_t kPrologueArrowClosureClone[18] = {0x48, 0x8D, 0x05, 0xC9, 0x51, 0x3E, 0x01, 0x48, 0x89, 0x02, 0x48, 0x8B, 0x41, 0x08, 0x48, 0x89, 0x42, 0x08};

constexpr std::uint8_t kPrologueSlingerClosureClone[18] = {0x48, 0x8D, 0x05, 0x19, 0x19, 0x3D, 0x01, 0x48, 0x89, 0x02, 0x48, 0x8B, 0x41, 0x08, 0x48, 0x89, 0x42, 0x08};

constexpr std::uint8_t kPrologueShellClosureInvoke[16] = {0x4C, 0x8B, 0xD1, 0x45, 0x8B, 0x09, 0x4D, 0x8B, 0x00, 0x48, 0x8B, 0x12, 0x48, 0x8B, 0x49, 0x18};

constexpr std::uint8_t kProloguePlMasterUpdateSlingerAimFlags[14] = {
    0x40, 0x57, 0x48, 0x83, 0xEC, 0x70, 0x48, 0x8B, 0xF9, 0xBA, 0x83, 0x00, 0x00, 0x00
};

constexpr std::uint8_t kPrologueUAiEmCalcSearchRate[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x44, 0x89, 0x44, 0x24, 0x18, 0x55, 0x56, 0x57, 0x41, 0x54
};

constexpr std::uint8_t kPrologueUShellBaseOnMessage[14] = {
    0x40, 0x55, 0x53, 0x57, 0x48, 0x8B, 0xEC, 0x48, 0x83, 0xEC, 0x70, 0x48, 0x8B, 0x02
};

constexpr std::uint8_t kPrologueHitstopTrigger[16] = {
    0x48, 0x89, 0x74, 0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x20
};

constexpr std::uint8_t kPrologueEmDamageAuth[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x48, 0x89, 0x7C, 0x24, 0x18
};

constexpr std::uint8_t kPrologueShowDamageNumberRouter[24] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20,
    0x41, 0x56, 0x48, 0x81, 0xEC, 0xD0, 0x00, 0x00, 0x00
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

constexpr std::uint8_t kPrologueUEnemyOnMessage[16] = {
    0x48, 0x89, 0x74, 0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20, 0x55,
    0x48, 0x8D, 0x6C, 0x24, 0xF0
};

constexpr std::uint8_t kPrologueUEmDetachPartsOnMessage[16] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xDA, 0x48, 0x8B, 0xF9
};

constexpr std::uint8_t kPrologueSendShellBreakableDmg[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x60
};

constexpr std::uint8_t kProloguePlayerChangeWeapon[17] = {
    0x48, 0x8B, 0xC4, 0x55, 0x41, 0x54, 0x48, 0x81, 0xEC, 0x38, 0x01, 0x00, 0x00, 0x48, 0x89, 0x70, 0xE8
};

constexpr std::uint8_t kPrologueEnemyScalarController[5] = {
    0xE8, 0x76, 0x12, 0xCF, 0xFF
};

constexpr std::uint8_t kPrologueEnemyDistanceController[5] = {
    0xE8, 0x74, 0xC2, 0xCE, 0xFF
};

constexpr std::uint8_t kPrologueEnemyScalarView[5] = {
    0xE8, 0x83, 0xDC, 0xE8, 0xFF
};

constexpr std::uint8_t kPrologueEnemyDistanceView[5] = {
    0xE8, 0x81, 0x8C, 0xE8, 0xFF
};

constexpr std::uint8_t kPrologueViewedWeaponStatus[5] = {
    0xE8, 0xD9, 0xAB, 0xA2, 0xFF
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

constexpr std::uint8_t kProloguePlMasterAimIsViewCall[5] = {0xE8, 0xFC, 0x8E, 0x0F, 0x00};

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

constexpr std::uint8_t kPrologueSPlayerEndStickShell[15] = {
    0x40, 0x55, 0x57, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x50, 0x48, 0x8B, 0xEA, 0x48, 0x8B, 0xF9
};

constexpr std::uint8_t kPrologueUAiEmSetTargetCombatState[15] = {
    0x40, 0x55, 0x56, 0x57, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x41, 0x8B, 0xF8
};

constexpr std::uint8_t kPrologueSPlayerNotifyHitA[17] = {
    0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8D, 0xB9, 0x28, 0xB8, 0x00, 0x00
};

constexpr std::uint8_t kPrologueSPlayerNotifyHitB[17] = {
    0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8D, 0xB9, 0xC8, 0xBC, 0x00, 0x00
};

constexpr std::uint8_t kPrologueUAiEmBroadcastCombatState[17] = {
    0x89, 0x54, 0x24, 0x10, 0x48, 0x89, 0x4C, 0x24, 0x08, 0x53, 0x57, 0x41, 0x54, 0x48, 0x83, 0xEC, 0x70
};

constexpr std::uint8_t kPrologueUAiEmNotifyAlertState[16] = {
    0x48, 0x89, 0x74, 0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20, 0x41, 0x56, 0x48, 0x83, 0xEC, 0x20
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

constexpr std::uint8_t kPrologueMonsterNotice[14] = {
    0x48, 0x85, 0xD2, 0x0F, 0x84, 0x16, 0x02, 0x00, 0x00, 0x48, 0x89, 0x5C, 0x24, 0x10
};

InlineHook g_hk_ushell_base_on_message;

InlineHook g_hk_show_damage_number_router;

InlineHook g_hk_hitstop;

InlineHook g_hk_em_dmg_auth;

InlineHook g_hk_send_shell_breakable_dmg;

InlineHook g_hk_uaiem_consume;

InlineHook g_hk_uaiem_detach;

InlineHook g_hk_uaiem_destructor;

InlineHook g_hk_monster_notice;

InlineHook g_hk_uwp11_move;

InlineHook g_hk_uwp11_late_move;

InlineHook g_hk_uwp12_update_scope_zoom;

InlineHook g_hk_uwp_bowgun_move;

InlineHook g_hk_uenemy_on_message;

InlineHook g_hk_uem_detach_parts_on_message;

InlineHook g_hk_change_weapon;

InlineHook g_hk_enemy_scalar_controller;

InlineHook g_hk_enemy_distance_controller;

InlineHook g_hk_enemy_scalar_view;

InlineHook g_hk_enemy_distance_view;

InlineHook g_hk_viewed_weapon_status;

InlineHook g_hk_weapon_init_owner;

InlineHook g_hk_monster_hit_counter_authority;

InlineHook g_hk_monster_hit_transport;

InlineHook g_hk_float_shell_timer_controller;

InlineHook g_hk_weapon_motion_owner;

InlineHook g_hk_weapon_motion_actor;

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

InlineHook g_hk_player_part_init_actor;

InlineHook g_hk_hit_effect_view;

InlineHook g_hk_shell_hit_view;

InlineHook g_hk_effect_hit_actor;

InlineHook g_hk_float_shell_recipient;

InlineHook g_hk_float_shell_source_controller;

InlineHook g_hk_arrow_deferred_source;

InlineHook g_hk_slinger_deferred_source;

InlineHook g_hk_monster_search_target;

InlineHook g_hk_float_shell_grant;

InlineHook g_hk_shell_phase_two;

InlineHook g_hk_shell_phase_three;

InlineHook g_hk_main_weapon_init;

InlineHook g_hk_heavy_bowgun_move;

InlineHook g_hk_light_bowgun_move;

InlineHook g_hk_arrow_hit_reaction;

InlineHook g_hk_slinger_hit_reaction;

InlineHook g_hk_float_shell_move;

InlineHook g_hk_claw_message;

InlineHook g_hk_kinsect_message;

InlineHook g_hk_monster_collision_message;

InlineHook g_hk_shell_breakable_message;

InlineHook g_hk_float_shell_message;

InlineHook g_hk_monster_hit_counter;

InlineHook g_hk_monster_hit_reaction;

InlineHook g_hk_gunlance_collision_query;

InlineHook g_hk_gunlance_collision_update;

InlineHook g_hk_arrow_closure_clone;

InlineHook g_hk_slinger_closure_clone;

InlineHook g_hk_shell_closure_invoke;

InlineHook g_hk_splayer_reg_stick_shell;

InlineHook g_hk_ushell_setbomb_detonate;

InlineHook g_hk_uwp00_01_move;

InlineHook g_hk_uwp02_03_move;

InlineHook g_hk_uwp02_move;

InlineHook g_hk_uwp10_insect_outer_move;

InlineHook g_hk_uhuman_claw_init;

InlineHook g_hk_uhuman_claw_move;

InlineHook g_hk_ushell_dodge_on_message;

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

InlineHook g_hk_splayer_end_stick_shell;

InlineHook g_hk_gunlance_shot_message;

InlineHook g_hk_gunlance_stake_spawn;

InlineHook g_hk_float_shell_slot_first;

InlineHook g_hk_float_shell_slot_second;

InlineHook g_hk_horn_dequeue_songs;

InlineHook g_hk_horn_recital_self_vfx;

InlineHook g_hk_bow_weapon_init;

InlineHook g_hk_bowgun_weapon_init;

InlineHook g_hk_hunting_horn_late_move;

InlineHook g_hk_gunlance_shell_phase_two;

InlineHook g_hk_gunner_shell_phase_two;

InlineHook g_hk_wyvernblast_shot_hit;

InlineHook g_hk_kinsect_marking_hit;

InlineHook g_hk_arrow_create_hit_shell;

InlineHook g_hk_slinger_create_hit_shell;

InlineHook g_hk_slinger_check_hit;

InlineHook g_hk_long_sword_counter_shell_message;

InlineHook g_hk_uaiem_set_target_combat_state;

InlineHook g_hk_splayer_notify_hit_a;

InlineHook g_hk_splayer_notify_hit_b;

InlineHook g_hk_uaiem_broadcast_combat_state;

InlineHook g_hk_uaiem_notify_alert_state;

FnUnitOnMessage_t         g_orig_ushell_base_on_message      = nullptr;

FnUnitOnMessage_t         g_orig_ushell_dodge_on_message     = nullptr;

FnHitstopTrigger_t        g_orig_hitstop                     = nullptr;

FnEmDamageAuth_t          g_orig_em_dmg_auth                 = nullptr;

FnSendShellBreakableDmg_t g_orig_send_shell_breakable_dmg    = nullptr;

FnVoidPtr_t g_orig_uaiem_detach = nullptr;

FnVoidPtr_t g_orig_uaiem_destructor = nullptr;

MonsterNoticeFn g_orig_monster_notice = nullptr;

FnVoidPtr_t               g_orig_uwp11_move                  = nullptr;

FnVoidPtr_t               g_orig_uwp11_late_move             = nullptr;

FnVoidPtr_t               g_orig_uwp12_update_scope_zoom     = nullptr;

FnVoidPtr_t               g_orig_uwp_bowgun_move             = nullptr;

FnUnitOnMessage_t         g_orig_uenemy_on_message           = nullptr;

FnUnitOnMessage_t         g_orig_uem_detach_parts_on_message = nullptr;

FnSPlayerRegStickShell_t  g_orig_splayer_reg_stick_shell     = nullptr;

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

FnSPlayerEndStick_t       g_orig_splayer_end_stick_shell     = nullptr;

FnUnitOnMessage_t         g_orig_horn_dequeue_songs          = nullptr;

InlineHook g_hk_uaiem_calc_search_rate;

FnUAiEmCalcSearchRate_t g_orig_uaiem_calc_search_rate = nullptr;

InlineHook g_hk_plmaster_update_slinger_aim_flags;

FnVoidPtr_t g_orig_plmaster_update_slinger_aim_flags = nullptr;

FnUAiEmSetTargetCombatState_t g_orig_uaiem_set_target_combat_state = nullptr;

FnSPlayerNotifyHitA_t           g_orig_splayer_notify_hit_a        = nullptr;

FnSPlayerNotifyHitB_t           g_orig_splayer_notify_hit_b        = nullptr;

FnShowDamageNumberRouter_t      g_orig_show_damage_number_router   = nullptr;

FnUAiEmCombatState_t            g_orig_uaiem_broadcast_combat_state = nullptr;

FnUAiEmCombatState_t            g_orig_uaiem_notify_alert_state     = nullptr;

thread_local void* g_search_eval_unit = nullptr;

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

void __fastcall Detour_ShowDamageNumberRouter(void* enemy, std::uint32_t damage, const float* pos,
                                              std::uint32_t dmgKind, std::uint32_t p5,
                                              std::uint32_t p6, std::uint32_t p7) {
    DetourActiveGuard guard;
    const auto* source = GetShellDamageSourceContext();
    if (!source) source = CurrentSimContext();
    if (source && dmgKind == 0U && source != g_focus.GetViewFocusContext()) return;
    g_orig_show_damage_number_router(enemy, damage, pos, dmgKind, p5, p6, p7);
}

void __fastcall Detour_UShellBaseOnMessage(void* shell, void* msg) {
    DetourActiveGuard guard;
    RunCollisionMessage(shell, msg, g_orig_ushell_base_on_message, ObjectBoundary::ShellSource);
}

void __fastcall Detour_UShellAskill016DodgeOnMessage(void* shell, void* msg) {
    DetourActiveGuard guard;
    RunCollisionMessage(shell, msg, g_orig_ushell_dodge_on_message, ObjectBoundary::ShellSource);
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

void* __fastcall Detour_MonsterSearchTarget(void* players) {
    DetourActiveGuard guard;
    auto* unit = g_search_eval_unit;
    if (IsUnitLive(unit) && (CRefAt<std::uint8_t>(unit, kOffUnitTagBit) & 1U) != 0U) return unit;
    return Detour_SPlayerGetMainPlayer(players);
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

void __fastcall Detour_UWpBowgunMove(void* wp) {
    RunWeaponMove(g_orig_uwp_bowgun_move, wp);
}

using WeaponChangeFn = void(__fastcall*)(void*, std::uint32_t, std::uint32_t);

WeaponChangeFn g_orig_change_weapon = nullptr;

void __fastcall Detour_PlayerChangeWeapon(void* player, std::uint32_t type, std::uint32_t id) {
    DetourActiveGuard guard;
    auto* actor = IsUnitLive(player) ? g_players.FindByPlayer(player) : nullptr;
    SimContextScope scope(actor, kSimFlagNone, 0.0f, actor != nullptr);
    PlayerPresentationScope presentation(actor);
    g_orig_change_weapon(player, type, id);
}

void __fastcall Detour_UEnemyOnMessage(void* enemy, void* msg) {
    DetourActiveGuard guard;
    RunCarveMessage(enemy, msg, g_orig_uenemy_on_message);
}

void __fastcall Detour_UEmDetachPartsOnMessage(void* part, void* msg) {
    DetourActiveGuard guard;
    RunCarveMessage(part, msg, g_orig_uem_detach_parts_on_message);
}

void __fastcall Detour_SendShellBreakableDmg(void* enemy, void* shell, std::uint8_t dmg) {
    DetourActiveGuard guard;
    const auto* source = GetShellDamageSourceContext();
    const auto* actor = CurrentSimContext();
    if ((actor && !actor->HasNetworkAuthority()) || (source && !source->HasNetworkAuthority())) return;
    g_orig_send_shell_breakable_dmg(enemy, shell, dmg);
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

void __fastcall Detour_SPlayerEndStickShell(void* sPl, void* shell, std::uint8_t flag) {
    DetourActiveGuard guard;
    if (!CurrentContextHasWorldAuthority()) return;
    g_orig_splayer_end_stick_shell(sPl, shell, flag);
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

void __fastcall Detour_MonsterNotice(void* enemy, void* source, std::uint8_t kind, std::uint8_t mask) {
    DetourActiveGuard guard;
    MonsterNotice(enemy, source, kind, mask, g_orig_monster_notice);
}

void __fastcall Detour_PlMasterUpdateSlingerAimFlags(void* ctrl) {
    DetourActiveGuard guard;
    auto* ctx = FindControllerContext(ctrl);
    SimContextScope execScope(ctx);
    g_orig_plmaster_update_slinger_aim_flags(ctrl);
}

template<std::uintptr_t Rva>
FnUnitOnMessage_t g_owned_message = nullptr;

template<std::uintptr_t Rva>
void __fastcall Detour_OwnedMessage(void* object, void* message) {
    DetourActiveGuard guard;
    RunObjectMessage(object, message, g_owned_message<Rva>);
}

template<std::uintptr_t Rva>
FnActorHitEffect g_hit_effect = nullptr;

template<std::uintptr_t Rva>
std::uint64_t __fastcall Detour_HitEffect(void* enemy, void* hit) {
    DetourActiveGuard guard;
    return RunActorHitEffect(enemy, hit, g_hit_effect<Rva>);
}

std::uint8_t __fastcall Detour_MonsterHitCounterAuthority(void* players, void* player) {
    DetourActiveGuard guard;
    return IsWorldHitSource(player) || IsHostMainPlayer(players, player);
}

void __fastcall Detour_MonsterHitTransport(void* enemy, std::uint32_t record) {
    DetourActiveGuard guard;
    SendActorHitReaction(enemy, record);
}

std::uint8_t __fastcall Detour_InitPlayerPart(void* players, void* player) {
    DetourActiveGuard guard;
    if (IsHostMainPlayer(players, player)) return 1U;
    if (!FindInitializingActor(player)) return 0U;
    const auto* parts = CRefAt<void*>(player, 0x126C8U);
    return parts && IsUnitLive(CRefAt<void*>(parts, 0x3F0U));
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

} // namespace

bool InstallWeaponsCombatHooks(HookArena& arena) {
    bool ok = true;
    ok = ok && InstallTrampolineHook(
        arena, g_hk_ushell_base_on_message, "uShellBase::onMessage", g_base + kRvaHookUShellBaseOnMessage,
        kPrologueUShellBaseOnMessage, sizeof(kPrologueUShellBaseOnMessage),
        reinterpret_cast<void*>(&Detour_UShellBaseOnMessage),
        reinterpret_cast<void**>(&g_orig_ushell_base_on_message));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_show_damage_number_router, "ShowDamageNumberRouter", g_base + kRvaHookShowDamageNumberRouter,
        kPrologueShowDamageNumberRouter, sizeof(kPrologueShowDamageNumberRouter),
        reinterpret_cast<void*>(&Detour_ShowDamageNumberRouter),
        reinterpret_cast<void**>(&g_orig_show_damage_number_router));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_ushell_dodge_on_message, "uShellAskill016Dodge::onMessage",
        g_base + kRvaHookUShellAskill016DodgeOnMessage,
        kPrologueUShellAskill016DodgeOnMessage, sizeof(kPrologueUShellAskill016DodgeOnMessage),
        reinterpret_cast<void*>(&Detour_UShellAskill016DodgeOnMessage),
        reinterpret_cast<void**>(&g_orig_ushell_dodge_on_message));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hitstop, "uPlayer::hitstopTrigger", g_base + kRvaHookHitstopTrigger,
        kPrologueHitstopTrigger, sizeof(kPrologueHitstopTrigger),
        reinterpret_cast<void*>(&Detour_HitstopTrigger),
        reinterpret_cast<void**>(&g_orig_hitstop));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_em_dmg_auth, "cEmDamageCheck::onlineAuth", g_base + kRvaHookEmDamageAuth,
        kPrologueEmDamageAuth, sizeof(kPrologueEmDamageAuth),
        reinterpret_cast<void*>(&Detour_EmDamageAuth),
        reinterpret_cast<void**>(&g_orig_em_dmg_auth));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_plmaster_aim_is_view_call, "PlMaster::updateAimEffect cross-player fade", g_base + kRvaHookPlMasterAimIsViewCall,
        kProloguePlMasterAimIsViewCall, sizeof(kProloguePlMasterAimIsViewCall),
        reinterpret_cast<void*>(&Detour_PlMasterAimIsViewCall));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uwp00_01_move, "uWp00_01::move", g_base + kRvaHookUWp00_01Move,
        kPrologueUWp00_01Move, sizeof(kPrologueUWp00_01Move),
        reinterpret_cast<void*>(&Detour_UWp00_01Move),
        reinterpret_cast<void**>(&g_orig_uwp00_01_move));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uwp02_03_move, "uWp01::move", g_base + kRvaHookUWp02_03Move,
        kPrologueUWp02_03Move, sizeof(kPrologueUWp02_03Move),
        reinterpret_cast<void*>(&Detour_UWp02_03Move),
        reinterpret_cast<void**>(&g_orig_uwp02_03_move));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uwp02_move, "uWp02::move", g_base + kRvaHookUWp02Move,
        kPrologueUWp02Move, sizeof(kPrologueUWp02Move),
        reinterpret_cast<void*>(&Detour_UWp02Move),
        reinterpret_cast<void**>(&g_orig_uwp02_move));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uhuman_claw_init, "uHumanClaw::init", g_base + kRvaHookUHumanClawInit,
        kPrologueUHumanClawInit, sizeof(kPrologueUHumanClawInit),
        reinterpret_cast<void*>(&Detour_UHumanClawInit),
        reinterpret_cast<void**>(&g_orig_uhuman_claw_init));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uhuman_claw_move, "uHumanClaw::move", g_base + kRvaHookUHumanClawMove,
        kPrologueUHumanClawMove, sizeof(kPrologueUHumanClawMove),
        reinterpret_cast<void*>(&Detour_UHumanClawMove),
        reinterpret_cast<void**>(&g_orig_uhuman_claw_move));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uwp08_move, "uWp08::move", g_base + kRvaHookUWp08Move,
        kPrologueUWp08Move, sizeof(kPrologueUWp08Move),
        reinterpret_cast<void*>(&Detour_UWp08Move),
        reinterpret_cast<void**>(&g_orig_uwp08_move));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uwp04_move, "uWp04::move", g_base + kRvaHookUWp04Move,
        kPrologueUWp04Move, sizeof(kPrologueUWp04Move),
        reinterpret_cast<void*>(&Detour_UWp04Move),
        reinterpret_cast<void**>(&g_orig_uwp04_move));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uwp05_move, "uWp05::move", g_base + kRvaHookUWp05Move,
        kPrologueUWp05Move, sizeof(kPrologueUWp05Move),
        reinterpret_cast<void*>(&Detour_UWp05Move),
        reinterpret_cast<void**>(&g_orig_uwp05_move));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uwp06_move, "uWp06::move", g_base + kRvaHookUWp06Move,
        kPrologueUWp06Move, sizeof(kPrologueUWp06Move),
        reinterpret_cast<void*>(&Detour_UWp06Move),
        reinterpret_cast<void**>(&g_orig_uwp06_move));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uwp07_move, "uWp07::move", g_base + kRvaHookUWp07Move,
        kPrologueUWp07Move, sizeof(kPrologueUWp07Move),
        reinterpret_cast<void*>(&Detour_UWp07Move),
        reinterpret_cast<void**>(&g_orig_uwp07_move));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uwp09a_move, "uWp09A::move", g_base + kRvaHookUWp09AMove,
        kPrologueUWp09AMove, sizeof(kPrologueUWp09AMove),
        reinterpret_cast<void*>(&Detour_UWp09AMove),
        reinterpret_cast<void**>(&g_orig_uwp09a_move));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uwp09b_move, "uWp09B::move", g_base + kRvaHookUWp09BMove,
        kPrologueUWp09BMove, sizeof(kPrologueUWp09BMove),
        reinterpret_cast<void*>(&Detour_UWp09BMove),
        reinterpret_cast<void**>(&g_orig_uwp09b_move));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uwp10_move, "uWp10::move", g_base + kRvaHookUWp10Move,
        kPrologueUWp10Move, sizeof(kPrologueUWp10Move),
        reinterpret_cast<void*>(&Detour_UWp10Move),
        reinterpret_cast<void**>(&g_orig_uwp10_move));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uwp10_insect_move, "uWp10Insect::move", g_base + kRvaHookUWp10InsectMove,
        kPrologueUWp10InsectMove, sizeof(kPrologueUWp10InsectMove),
        reinterpret_cast<void*>(&Detour_UWp10InsectMove),
        reinterpret_cast<void**>(&g_orig_uwp10_insect_move));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uwp10_insect_outer_move, "uWp10Insect::move (outer)", g_base + kRvaHookUWp10InsectOuterMove,
        kPrologueUWp10InsectOuterMove, sizeof(kPrologueUWp10InsectOuterMove),
        reinterpret_cast<void*>(&Detour_UWp10InsectOuterMove),
        reinterpret_cast<void**>(&g_orig_uwp10_insect_outer_move));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uwp11_move, "uWp11::move", g_base + kRvaHookUWp11Move,
        kPrologueUWp11Move, sizeof(kPrologueUWp11Move),
        reinterpret_cast<void*>(&Detour_UWp11Move),
        reinterpret_cast<void**>(&g_orig_uwp11_move));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uwp11_late_move, "uWp11::lateMove", g_base + kRvaHookUWp11LateMove,
        kPrologueUWp11LateMove, sizeof(kPrologueUWp11LateMove),
        reinterpret_cast<void*>(&Detour_UWp11LateMove),
        reinterpret_cast<void**>(&g_orig_uwp11_late_move));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uwp12_update_scope_zoom, "uWp12::updateScopeZoom", g_base + kRvaHookUWp12UpdateScopeZoom,
        kPrologueUWp12UpdateScopeZoom, sizeof(kPrologueUWp12UpdateScopeZoom),
        reinterpret_cast<void*>(&Detour_UWp12UpdateScopeZoom),
        reinterpret_cast<void**>(&g_orig_uwp12_update_scope_zoom));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uwp_bowgun_move, "uWpBowgun::move", g_base + kRvaHookUWpBowgunMove,
        kPrologueUWpBowgunMove, sizeof(kPrologueUWpBowgunMove),
        reinterpret_cast<void*>(&Detour_UWpBowgunMove),
        reinterpret_cast<void**>(&g_orig_uwp_bowgun_move));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uenemy_on_message, "uEnemy::onMessage", g_base + kRvaHookUEnemyOnMessage,
        kPrologueUEnemyOnMessage, sizeof(kPrologueUEnemyOnMessage),
        reinterpret_cast<void*>(&Detour_UEnemyOnMessage),
        reinterpret_cast<void**>(&g_orig_uenemy_on_message));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uem_detach_parts_on_message, "uEmDetachParts::onMessage", g_base + kRvaHookUEmDetachPartsOnMessage,
        kPrologueUEmDetachPartsOnMessage, sizeof(kPrologueUEmDetachPartsOnMessage),
        reinterpret_cast<void*>(&Detour_UEmDetachPartsOnMessage),
        reinterpret_cast<void**>(&g_orig_uem_detach_parts_on_message));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_send_shell_breakable_dmg, "uEnemy::sendShellBreakableDmg", g_base + kRvaHookSendShellBreakableDmg,
        kPrologueSendShellBreakableDmg, sizeof(kPrologueSendShellBreakableDmg),
        reinterpret_cast<void*>(&Detour_SendShellBreakableDmg),
        reinterpret_cast<void**>(&g_orig_send_shell_breakable_dmg));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_change_weapon, "uPlayer::changeWeapon", g_base + kRvaHookPlayerChangeWeapon,
        kProloguePlayerChangeWeapon, sizeof(kProloguePlayerChangeWeapon),
        reinterpret_cast<void*>(&Detour_PlayerChangeWeapon),
        reinterpret_cast<void**>(&g_orig_change_weapon));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_enemy_scalar_controller, "EnemyScalar native controller", g_base + kRvaHookEnemyScalarController,
        kPrologueEnemyScalarController, sizeof(kPrologueEnemyScalarController),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_enemy_distance_controller, "EnemyDistance native controller", g_base + kRvaHookEnemyDistanceController,
        kPrologueEnemyDistanceController, sizeof(kPrologueEnemyDistanceController),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_enemy_scalar_view, "EnemyScalarView", g_base + kRvaHookEnemyScalarView,
        kPrologueEnemyScalarView, sizeof(kPrologueEnemyScalarView),
        reinterpret_cast<void*>(&Detour_ViewedActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_enemy_distance_view, "EnemyDistanceView", g_base + kRvaHookEnemyDistanceView,
        kPrologueEnemyDistanceView, sizeof(kPrologueEnemyDistanceView),
        reinterpret_cast<void*>(&Detour_ViewedActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_viewed_weapon_status, "Weapon resource viewed notifications", g_base + kRvaHookViewedWeaponStatus,
        kPrologueViewedWeaponStatus, sizeof(kPrologueViewedWeaponStatus),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_weapon_init_owner, "Weapon Init Owner", g_base + kRvaHookWeaponInitOwner,
        kPrologueWeaponInitOwner, sizeof(kPrologueWeaponInitOwner),
        reinterpret_cast<void*>(&Detour_InitializingPlayer));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_monster_hit_counter_authority, "Monster Hit Counter Authority", g_base + kRvaHookMonsterHitCounterAuthority,
        kPrologueMonsterHitCounterAuthority, sizeof(kPrologueMonsterHitCounterAuthority),
        reinterpret_cast<void*>(&Detour_MonsterHitCounterAuthority));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_monster_hit_transport, "Monster Hit Transport", g_base + kRvaHookMonsterHitTransport,
        kPrologueMonsterHitTransport, sizeof(kPrologueMonsterHitTransport),
        reinterpret_cast<void*>(&Detour_MonsterHitTransport));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_float_shell_timer_controller, "Float Shell Timer Controller", g_base + kRvaHookFloatShellTimerController,
        kPrologueFloatShellTimerController, sizeof(kPrologueFloatShellTimerController),
        reinterpret_cast<void*>(&Detour_LocalController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_weapon_motion_owner, "Weapon Motion Owner", g_base + kRvaHookWeaponMotionOwner,
        kPrologueWeaponMotionOwner, sizeof(kPrologueWeaponMotionOwner),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_weapon_motion_actor, "Weapon Motion Actor", g_base + kRvaHookWeaponMotionActor,
        kPrologueWeaponMotionActor, sizeof(kPrologueWeaponMotionActor),
        reinterpret_cast<void*>(&Detour_SPlayerGetMainPlayer));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_wp00_message, "uWp00 message", g_base + kRvaHookWp00Message,
        kPrologueWp00Message, sizeof(kPrologueWp00Message),
        reinterpret_cast<void*>(&Detour_OwnedMessage<kRvaHookWp00Message>), reinterpret_cast<void**>(&g_owned_message<kRvaHookWp00Message>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_wp01_message, "uWp01 message", g_base + kRvaHookWp01Message,
        kPrologueWp01Message, sizeof(kPrologueWp01Message),
        reinterpret_cast<void*>(&Detour_OwnedMessage<kRvaHookWp01Message>), reinterpret_cast<void**>(&g_owned_message<kRvaHookWp01Message>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_wp02_message, "uWp02 message", g_base + kRvaHookWp02Message,
        kPrologueWp02Message, sizeof(kPrologueWp02Message),
        reinterpret_cast<void*>(&Detour_OwnedMessage<kRvaHookWp02Message>), reinterpret_cast<void**>(&g_owned_message<kRvaHookWp02Message>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_wp03_message, "uWp03 message", g_base + kRvaHookWp03Message,
        kPrologueWp03Message, sizeof(kPrologueWp03Message),
        reinterpret_cast<void*>(&Detour_OwnedMessage<kRvaHookWp03Message>), reinterpret_cast<void**>(&g_owned_message<kRvaHookWp03Message>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_wp04_message, "uWp04 message", g_base + kRvaHookWp04Message,
        kPrologueWp04Message, sizeof(kPrologueWp04Message),
        reinterpret_cast<void*>(&Detour_OwnedMessage<kRvaHookWp04Message>), reinterpret_cast<void**>(&g_owned_message<kRvaHookWp04Message>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_shared_weapon_message, "Shared Weapon Message", g_base + kRvaHookSharedWeaponMessage,
        kPrologueSharedWeaponMessage, sizeof(kPrologueSharedWeaponMessage),
        reinterpret_cast<void*>(&Detour_OwnedMessage<kRvaHookSharedWeaponMessage>), reinterpret_cast<void**>(&g_owned_message<kRvaHookSharedWeaponMessage>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_wp06_message, "uWp06 message", g_base + kRvaHookWp06Message,
        kPrologueWp06Message, sizeof(kPrologueWp06Message),
        reinterpret_cast<void*>(&Detour_OwnedMessage<kRvaHookWp06Message>), reinterpret_cast<void**>(&g_owned_message<kRvaHookWp06Message>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_wp08_message, "uWp08 message", g_base + kRvaHookWp08Message,
        kPrologueWp08Message, sizeof(kPrologueWp08Message),
        reinterpret_cast<void*>(&Detour_OwnedMessage<kRvaHookWp08Message>), reinterpret_cast<void**>(&g_owned_message<kRvaHookWp08Message>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_wp09_message, "uWp09 message", g_base + kRvaHookWp09Message,
        kPrologueWp09Message, sizeof(kPrologueWp09Message),
        reinterpret_cast<void*>(&Detour_OwnedMessage<kRvaHookWp09Message>), reinterpret_cast<void**>(&g_owned_message<kRvaHookWp09Message>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_wp10_message, "uWp10 message", g_base + kRvaHookWp10Message,
        kPrologueWp10Message, sizeof(kPrologueWp10Message),
        reinterpret_cast<void*>(&Detour_OwnedMessage<kRvaHookWp10Message>), reinterpret_cast<void**>(&g_owned_message<kRvaHookWp10Message>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_bowgun_message, "Bowgun Message", g_base + kRvaHookBowgunMessage,
        kPrologueBowgunMessage, sizeof(kPrologueBowgunMessage),
        reinterpret_cast<void*>(&Detour_OwnedMessage<kRvaHookBowgunMessage>), reinterpret_cast<void**>(&g_owned_message<kRvaHookBowgunMessage>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_arrow_message, "Arrow Message", g_base + kRvaHookArrowMessage,
        kPrologueArrowMessage, sizeof(kPrologueArrowMessage),
        reinterpret_cast<void*>(&Detour_CollisionMessage<kRvaHookArrowMessage, ObjectBoundary::ShellSource>), reinterpret_cast<void**>(&g_collision_message<kRvaHookArrowMessage>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_slinger_message, "Slinger Message", g_base + kRvaHookSlingerMessage,
        kPrologueSlingerMessage, sizeof(kPrologueSlingerMessage),
        reinterpret_cast<void*>(&Detour_CollisionMessage<kRvaHookSlingerMessage, ObjectBoundary::ShellSource>), reinterpret_cast<void**>(&g_collision_message<kRvaHookSlingerMessage>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_gunlance_shell_message, "Gunlance Shell Message", g_base + kRvaHookGunlanceShellMessage,
        kPrologueGunlanceShellMessage, sizeof(kPrologueGunlanceShellMessage),
        reinterpret_cast<void*>(&Detour_CollisionMessage<kRvaHookGunlanceShellMessage, ObjectBoundary::ShellSource>), reinterpret_cast<void**>(&g_collision_message<kRvaHookGunlanceShellMessage>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_kinsect_dust_message, "Kinsect Dust Message", g_base + kRvaHookKinsectDustMessage,
        kPrologueKinsectDustMessage, sizeof(kPrologueKinsectDustMessage),
        reinterpret_cast<void*>(&Detour_CollisionMessage<kRvaHookKinsectDustMessage, ObjectBoundary::ShellSource>), reinterpret_cast<void**>(&g_collision_message<kRvaHookKinsectDustMessage>));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_player_part_init_actor, "Player Part Init Actor", g_base + kRvaHookPlayerPartInitActor,
        kProloguePlayerPartInitActor, sizeof(kProloguePlayerPartInitActor),
        reinterpret_cast<void*>(&Detour_InitPlayerPart));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_hit_effect_view, "Hit Effect View", g_base + kRvaHookHitEffectView,
        kPrologueHitEffectView, sizeof(kPrologueHitEffectView),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_shell_hit_view, "Shell Hit View", g_base + kRvaHookShellHitView,
        kPrologueShellHitView, sizeof(kPrologueShellHitView),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_effect_hit_actor, "Effect Hit Actor", g_base + kRvaHookEffectHitActor,
        kPrologueEffectHitActor, sizeof(kPrologueEffectHitActor),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_float_shell_recipient, "Float Shell Recipient", g_base + kRvaHookFloatShellRecipient,
        kPrologueFloatShellRecipient, sizeof(kPrologueFloatShellRecipient),
        reinterpret_cast<void*>(&Detour_CollisionRecipient));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_float_shell_source_controller, "Float Shell Source Controller", g_base + kRvaHookFloatShellSourceController,
        kPrologueFloatShellSourceController, sizeof(kPrologueFloatShellSourceController),
        reinterpret_cast<void*>(&Detour_LocalController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_arrow_deferred_source, "Arrow Deferred Source", g_base + kRvaHookArrowDeferredSource,
        kPrologueArrowDeferredSource, sizeof(kPrologueArrowDeferredSource),
        reinterpret_cast<void*>(&Detour_ShellClosureSource));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_slinger_deferred_source, "Slinger Deferred Source", g_base + kRvaHookSlingerDeferredSource,
        kPrologueSlingerDeferredSource, sizeof(kPrologueSlingerDeferredSource),
        reinterpret_cast<void*>(&Detour_ShellClosureSource));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_monster_search_target, "Monster Search Target", g_base + kRvaHookMonsterSearchTarget,
        kPrologueMonsterSearchTarget, sizeof(kPrologueMonsterSearchTarget),
        reinterpret_cast<void*>(&Detour_MonsterSearchTarget));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_float_shell_grant, "Float Shell Grant", g_base + kRvaHookFloatShellGrant,
        kPrologueFloatShellGrant, sizeof(kPrologueFloatShellGrant),
        reinterpret_cast<void*>(&Detour_FloatShellGrant));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_shell_phase_two, "Shell Phase Two", g_base + kRvaHookShellPhaseTwo,
        kPrologueShellPhaseTwo, sizeof(kPrologueShellPhaseTwo),
        reinterpret_cast<void*>(&Detour_OwnedTick<kRvaHookShellPhaseTwo, ObjectBoundary::Shell>),
        reinterpret_cast<void**>(&g_owned_tick<kRvaHookShellPhaseTwo>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_shell_phase_three, "Shell Phase Three", g_base + kRvaHookShellPhaseThree,
        kPrologueShellPhaseThree, sizeof(kPrologueShellPhaseThree),
        reinterpret_cast<void*>(&Detour_OwnedTick<kRvaHookShellPhaseThree, ObjectBoundary::Shell>),
        reinterpret_cast<void**>(&g_owned_tick<kRvaHookShellPhaseThree>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_main_weapon_init, "Main Weapon Init", g_base + kRvaHookMainWeaponInit,
        kPrologueMainWeaponInit, sizeof(kPrologueMainWeaponInit),
        reinterpret_cast<void*>(&Detour_OwnedTick<kRvaHookMainWeaponInit, ObjectBoundary::WeaponInit>),
        reinterpret_cast<void**>(&g_owned_tick<kRvaHookMainWeaponInit>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_bow_weapon_init, "Bow Weapon Init", g_base + kRvaHookBowWeaponInit,
        kPrologueBowWeaponInit, sizeof(kPrologueBowWeaponInit),
        reinterpret_cast<void*>(&Detour_OwnedTick<kRvaHookBowWeaponInit, ObjectBoundary::WeaponInit>),
        reinterpret_cast<void**>(&g_owned_tick<kRvaHookBowWeaponInit>), 13U);

    ok = ok && InstallTrampolineHook(
        arena, g_hk_bowgun_weapon_init, "Bowgun Weapon Init", g_base + kRvaHookBowgunWeaponInit,
        kPrologueBowgunWeaponInit, sizeof(kPrologueBowgunWeaponInit),
        reinterpret_cast<void*>(&Detour_OwnedTick<kRvaHookBowgunWeaponInit, ObjectBoundary::WeaponInit>),
        reinterpret_cast<void**>(&g_owned_tick<kRvaHookBowgunWeaponInit>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hunting_horn_late_move, "Hunting Horn Late Move", g_base + kRvaHookHuntingHornLateMove,
        kPrologueHuntingHornLateMove, sizeof(kPrologueHuntingHornLateMove),
        reinterpret_cast<void*>(&Detour_OwnedTick<kRvaHookHuntingHornLateMove, ObjectBoundary::Object>),
        reinterpret_cast<void**>(&g_owned_tick<kRvaHookHuntingHornLateMove>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_gunlance_shell_phase_two, "Gunlance Shell Phase Two", g_base + kRvaHookGunlanceShellPhaseTwo,
        kPrologueGunlanceShellPhaseTwo, sizeof(kPrologueGunlanceShellPhaseTwo),
        reinterpret_cast<void*>(&Detour_OwnedTick<kRvaHookGunlanceShellPhaseTwo, ObjectBoundary::Shell>),
        reinterpret_cast<void**>(&g_owned_tick<kRvaHookGunlanceShellPhaseTwo>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_gunner_shell_phase_two, "Gunner Shell Phase Two", g_base + kRvaHookGunnerShellPhaseTwo,
        kPrologueGunnerShellPhaseTwo, sizeof(kPrologueGunnerShellPhaseTwo),
        reinterpret_cast<void*>(&Detour_OwnedTick<kRvaHookGunnerShellPhaseTwo, ObjectBoundary::Shell>),
        reinterpret_cast<void**>(&g_owned_tick<kRvaHookGunnerShellPhaseTwo>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_wyvernblast_shot_hit, "Wyvernblast Shot Hit", g_base + kRvaHookWyvernblastShotHit,
        kPrologueWyvernblastShotHit, sizeof(kPrologueWyvernblastShotHit),
        reinterpret_cast<void*>(&Detour_ShellCallback<kRvaHookWyvernblastShotHit, void, std::uint32_t, void*, void*>),
        reinterpret_cast<void**>(&g_shell_callback<kRvaHookWyvernblastShotHit, void, std::uint32_t, void*, void*>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_kinsect_marking_hit, "Kinsect Marking Hit", g_base + kRvaHookKinsectMarkingHit,
        kPrologueKinsectMarkingHit, sizeof(kPrologueKinsectMarkingHit),
        reinterpret_cast<void*>(&Detour_ShellCallback<kRvaHookKinsectMarkingHit, std::uint64_t, void*>),
        reinterpret_cast<void**>(&g_shell_callback<kRvaHookKinsectMarkingHit, std::uint64_t, void*>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_arrow_create_hit_shell, "Arrow Create Hit Shell", g_base + kRvaHookArrowCreateHitShell,
        kPrologueArrowCreateHitShell, sizeof(kPrologueArrowCreateHitShell),
        reinterpret_cast<void*>(&Detour_ShellCallback<kRvaHookArrowCreateHitShell, void*, void*, void*>),
        reinterpret_cast<void**>(&g_shell_callback<kRvaHookArrowCreateHitShell, void*, void*, void*>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_slinger_create_hit_shell, "Slinger Create Hit Shell", g_base + kRvaHookSlingerCreateHitShell,
        kPrologueSlingerCreateHitShell, sizeof(kPrologueSlingerCreateHitShell),
        reinterpret_cast<void*>(&Detour_ShellCallback<kRvaHookSlingerCreateHitShell, void*, void*, void*>),
        reinterpret_cast<void**>(&g_shell_callback<kRvaHookSlingerCreateHitShell, void*, void*, void*>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_slinger_check_hit, "Slinger Check Hit", g_base + kRvaHookSlingerCheckHit,
        kPrologueSlingerCheckHit, sizeof(kPrologueSlingerCheckHit),
        reinterpret_cast<void*>(&Detour_ShellCallback<kRvaHookSlingerCheckHit, std::uint8_t, void*, void*, void*>),
        reinterpret_cast<void**>(&g_shell_callback<kRvaHookSlingerCheckHit, std::uint8_t, void*, void*, void*>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_long_sword_counter_shell_message, "Long Sword Counter Shell Message", g_base + kRvaHookLongSwordCounterShellMessage,
        kPrologueLongSwordCounterShellMessage, sizeof(kPrologueLongSwordCounterShellMessage),
        reinterpret_cast<void*>(&Detour_CollisionMessage<kRvaHookLongSwordCounterShellMessage, ObjectBoundary::ShellSource>),
        reinterpret_cast<void**>(&g_collision_message<kRvaHookLongSwordCounterShellMessage>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_heavy_bowgun_move, "Heavy Bowgun Move", g_base + kRvaHookHeavyBowgunMove,
        kPrologueHeavyBowgunMove, sizeof(kPrologueHeavyBowgunMove),
        reinterpret_cast<void*>(&Detour_OwnedTick<kRvaHookHeavyBowgunMove, ObjectBoundary::Object>),
        reinterpret_cast<void**>(&g_owned_tick<kRvaHookHeavyBowgunMove>), 14U);

    ok = ok && InstallTrampolineHook(
        arena, g_hk_light_bowgun_move, "Light Bowgun Move", g_base + kRvaHookLightBowgunMove,
        kPrologueLightBowgunMove, sizeof(kPrologueLightBowgunMove),
        reinterpret_cast<void*>(&Detour_OwnedTick<kRvaHookLightBowgunMove, ObjectBoundary::Object>),
        reinterpret_cast<void**>(&g_owned_tick<kRvaHookLightBowgunMove>), 14U);

    ok = ok && InstallTrampolineHook(
        arena, g_hk_arrow_hit_reaction, "Arrow Hit Reaction", g_base + kRvaHookArrowHitReaction,
        kPrologueArrowHitReaction, sizeof(kPrologueArrowHitReaction),
        reinterpret_cast<void*>(&Detour_OwnedTick<kRvaHookArrowHitReaction, ObjectBoundary::ShellSchedule>),
        reinterpret_cast<void**>(&g_owned_tick<kRvaHookArrowHitReaction>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_slinger_hit_reaction, "Slinger Hit Reaction", g_base + kRvaHookSlingerHitReaction,
        kPrologueSlingerHitReaction, sizeof(kPrologueSlingerHitReaction),
        reinterpret_cast<void*>(&Detour_OwnedTick<kRvaHookSlingerHitReaction, ObjectBoundary::ShellSchedule>),
        reinterpret_cast<void**>(&g_owned_tick<kRvaHookSlingerHitReaction>), 10U);

    ok = ok && InstallTrampolineHook(
        arena, g_hk_float_shell_move, "Float Shell Move", g_base + kRvaHookFloatShellMove,
        kPrologueFloatShellMove, sizeof(kPrologueFloatShellMove),
        reinterpret_cast<void*>(&Detour_OwnedTick<kRvaHookFloatShellMove, ObjectBoundary::Shell>),
        reinterpret_cast<void**>(&g_owned_tick<kRvaHookFloatShellMove>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_claw_message, "Claw Message", g_base + kRvaHookClawMessage,
        kPrologueClawMessage, sizeof(kPrologueClawMessage),
        reinterpret_cast<void*>(&Detour_OwnedMessage<kRvaHookClawMessage>),
        reinterpret_cast<void**>(&g_owned_message<kRvaHookClawMessage>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_kinsect_message, "Kinsect Message", g_base + kRvaHookKinsectMessage,
        kPrologueKinsectMessage, sizeof(kPrologueKinsectMessage),
        reinterpret_cast<void*>(&Detour_OwnedMessage<kRvaHookKinsectMessage>),
        reinterpret_cast<void**>(&g_owned_message<kRvaHookKinsectMessage>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_monster_collision_message, "Monster Collision Message", g_base + kRvaHookMonsterCollisionMessage,
        kPrologueMonsterCollisionMessage, sizeof(kPrologueMonsterCollisionMessage),
        reinterpret_cast<void*>(&Detour_CollisionMessage<kRvaHookMonsterCollisionMessage, ObjectBoundary::WorldRecipient>),
        reinterpret_cast<void**>(&g_collision_message<kRvaHookMonsterCollisionMessage>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_shell_breakable_message, "Shell Breakable Message", g_base + kRvaHookShellBreakableMessage,
        kPrologueShellBreakableMessage, sizeof(kPrologueShellBreakableMessage),
        reinterpret_cast<void*>(&Detour_CollisionMessage<kRvaHookShellBreakableMessage, ObjectBoundary::ShellHit>),
        reinterpret_cast<void**>(&g_collision_message<kRvaHookShellBreakableMessage>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_float_shell_message, "Float Shell Message", g_base + kRvaHookFloatShellMessage,
        kPrologueFloatShellMessage, sizeof(kPrologueFloatShellMessage),
        reinterpret_cast<void*>(&Detour_CollisionMessage<kRvaHookFloatShellMessage, ObjectBoundary::ShellSource>),
        reinterpret_cast<void**>(&g_collision_message<kRvaHookFloatShellMessage>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_monster_hit_counter, "Monster Hit Counter", g_base + kRvaHookMonsterHitCounter,
        kPrologueMonsterHitCounter, sizeof(kPrologueMonsterHitCounter),
        reinterpret_cast<void*>(&Detour_HitEffect<kRvaHookMonsterHitCounter>),
        reinterpret_cast<void**>(&g_hit_effect<kRvaHookMonsterHitCounter>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_monster_hit_reaction, "Monster Hit Reaction", g_base + kRvaHookMonsterHitReaction,
        kPrologueMonsterHitReaction, sizeof(kPrologueMonsterHitReaction),
        reinterpret_cast<void*>(&Detour_HitEffect<kRvaHookMonsterHitReaction>),
        reinterpret_cast<void**>(&g_hit_effect<kRvaHookMonsterHitReaction>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_gunlance_collision_query, "Gunlance Collision Query", g_base + kRvaHookGunlanceCollisionQuery,
        kPrologueGunlanceCollisionQuery, sizeof(kPrologueGunlanceCollisionQuery),
        reinterpret_cast<void*>(&Detour_GunlanceCollisionQuery),
        reinterpret_cast<void**>(&g_orig_gunlance_collision_query));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_gunlance_collision_update, "Gunlance Collision Update", g_base + kRvaHookGunlanceCollisionUpdate,
        kPrologueGunlanceCollisionUpdate, sizeof(kPrologueGunlanceCollisionUpdate),
        reinterpret_cast<void*>(&Detour_GunlanceCollisionUpdate),
        reinterpret_cast<void**>(&g_orig_gunlance_collision_update));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_gunlance_shot_message, "Gunlance Shot Message", g_base + kRvaHookGunlanceShotMessage,
        kPrologueGunlanceShotMessage, sizeof(kPrologueGunlanceShotMessage),
        reinterpret_cast<void*>(&Detour_CollisionMessage<kRvaHookGunlanceShotMessage, ObjectBoundary::ShellSource>),
        reinterpret_cast<void**>(&g_collision_message<kRvaHookGunlanceShotMessage>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_gunlance_stake_spawn, "Gunlance Stake Spawn", g_base + kRvaHookGunlanceStakeSpawn,
        kPrologueGunlanceStakeSpawn, sizeof(kPrologueGunlanceStakeSpawn),
        reinterpret_cast<void*>(&Detour_GunlanceStakeSpawn),
        reinterpret_cast<void**>(&g_orig_gunlance_stake_spawn));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_float_shell_slot_first, "Float Shell Slot First", g_base + kRvaHookFloatShellSlotFirst,
        kPrologueFloatShellSlotFirst, sizeof(kPrologueFloatShellSlotFirst),
        reinterpret_cast<void*>(&Detour_FloatShellPlayerSlot));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_float_shell_slot_second, "Float Shell Slot Second", g_base + kRvaHookFloatShellSlotSecond,
        kPrologueFloatShellSlotSecond, sizeof(kPrologueFloatShellSlotSecond),
        reinterpret_cast<void*>(&Detour_FloatShellPlayerSlot));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_horn_dequeue_songs, "uWp05::dequeueSongs", g_base + kRvaHookHornDequeueSongs,
        kPrologueHornDequeueSongs, sizeof(kPrologueHornDequeueSongs),
        reinterpret_cast<void*>(&Detour_HornDequeueSongs),
        reinterpret_cast<void**>(&g_orig_horn_dequeue_songs));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_horn_recital_self_vfx, "uWp05::recitalSelfVfx", g_base + kRvaHookHornRecitalSelfVfx,
        kPrologueHornRecitalSelfVfx, sizeof(kPrologueHornRecitalSelfVfx),
        reinterpret_cast<void*>(&Detour_HornRecitalSelfVfx));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_arrow_closure_clone, "Arrow Closure Clone", g_base + kRvaHookArrowClosureClone,
        kPrologueArrowClosureClone, sizeof(kPrologueArrowClosureClone),
        reinterpret_cast<void*>(&Detour_ShellClosureClone<kRvaHookArrowClosureClone>),
        reinterpret_cast<void**>(&g_shell_closure_clone<kRvaHookArrowClosureClone>), 3U);

    ok = ok && InstallTrampolineHook(
        arena, g_hk_slinger_closure_clone, "Slinger Closure Clone", g_base + kRvaHookSlingerClosureClone,
        kPrologueSlingerClosureClone, sizeof(kPrologueSlingerClosureClone),
        reinterpret_cast<void*>(&Detour_ShellClosureClone<kRvaHookSlingerClosureClone>),
        reinterpret_cast<void**>(&g_shell_closure_clone<kRvaHookSlingerClosureClone>), 3U);

    ok = ok && InstallTrampolineHook(
        arena, g_hk_shell_closure_invoke, "Shell Closure Invoke", g_base + kRvaHookShellClosureInvoke,
        kPrologueShellClosureInvoke, sizeof(kPrologueShellClosureInvoke),
        reinterpret_cast<void*>(&Detour_ShellClosureInvoke),
        reinterpret_cast<void**>(&g_orig_shell_closure_invoke));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_splayer_reg_stick_shell, "sPlayer::regStickShell", g_base + kRvaHookSPlayerRegStickShell,
        kPrologueSPlayerRegStickShell, sizeof(kPrologueSPlayerRegStickShell),
        reinterpret_cast<void*>(&Detour_SPlayerRegStickShell),
        reinterpret_cast<void**>(&g_orig_splayer_reg_stick_shell));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_ushell_setbomb_detonate, "uShellPlSetBomb::detonate", g_base + kRvaHookUShellSetBombDetonate,
        kPrologueUShellSetBombDetonate, sizeof(kPrologueUShellSetBombDetonate),
        reinterpret_cast<void*>(&Detour_UShellSetBombDetonate),
        reinterpret_cast<void**>(&g_orig_ushell_setbomb_detonate));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_splayer_end_stick_shell, "sPlayer::endStickShell", g_base + kRvaHookSPlayerEndStickShell,
        kPrologueSPlayerEndStickShell, sizeof(kPrologueSPlayerEndStickShell),
        reinterpret_cast<void*>(&Detour_SPlayerEndStickShell),
        reinterpret_cast<void**>(&g_orig_splayer_end_stick_shell));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uaiem_set_target_combat_state, "uAiEm::setTargetCombatState", g_base + kRvaHookUAiEmSetTargetCombatState,
        kPrologueUAiEmSetTargetCombatState, sizeof(kPrologueUAiEmSetTargetCombatState),
        reinterpret_cast<void*>(&Detour_UAiEmSetTargetCombatState),
        reinterpret_cast<void**>(&g_orig_uaiem_set_target_combat_state));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_splayer_notify_hit_a, "sPlayer::notifyHitA", g_base + kRvaHookSPlayerNotifyHitA,
        kPrologueSPlayerNotifyHitA, sizeof(kPrologueSPlayerNotifyHitA),
        reinterpret_cast<void*>(&Detour_SPlayerNotifyHitA),
        reinterpret_cast<void**>(&g_orig_splayer_notify_hit_a));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_splayer_notify_hit_b, "sPlayer::notifyHitB", g_base + kRvaHookSPlayerNotifyHitB,
        kPrologueSPlayerNotifyHitB, sizeof(kPrologueSPlayerNotifyHitB),
        reinterpret_cast<void*>(&Detour_SPlayerNotifyHitB),
        reinterpret_cast<void**>(&g_orig_splayer_notify_hit_b));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uaiem_broadcast_combat_state, "uAiEm::broadcastCombatState",
        g_base + kRvaHookUAiEmBroadcastCombatState,
        kPrologueUAiEmBroadcastCombatState, sizeof(kPrologueUAiEmBroadcastCombatState),
        reinterpret_cast<void*>(&Detour_UAiEmBroadcastCombatState),
        reinterpret_cast<void**>(&g_orig_uaiem_broadcast_combat_state));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uaiem_notify_alert_state, "uAiEm::notifyAlertState",
        g_base + kRvaHookUAiEmNotifyAlertState,
        kPrologueUAiEmNotifyAlertState, sizeof(kPrologueUAiEmNotifyAlertState),
        reinterpret_cast<void*>(&Detour_UAiEmNotifyAlertState),
        reinterpret_cast<void**>(&g_orig_uaiem_notify_alert_state));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_plmaster_update_slinger_aim_flags, "PlMaster::updateSlingerAimFlags",
        g_base + kRvaHookPlMasterUpdateSlingerAimFlags,
        kProloguePlMasterUpdateSlingerAimFlags, sizeof(kProloguePlMasterUpdateSlingerAimFlags),
        reinterpret_cast<void*>(&Detour_PlMasterUpdateSlingerAimFlags),
        reinterpret_cast<void**>(&g_orig_plmaster_update_slinger_aim_flags));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uaiem_calc_search_rate, "uAiEm::calcSearchRate",
        g_base + kRvaHookUAiEmCalcSearchRate,
        kPrologueUAiEmCalcSearchRate, sizeof(kPrologueUAiEmCalcSearchRate),
        reinterpret_cast<void*>(&Detour_UAiEmCalcSearchRate),
        reinterpret_cast<void**>(&g_orig_uaiem_calc_search_rate));

    ok = ok && InstallDirectReplaceHook(
        g_hk_uaiem_consume, "uAiEm::consumeCombatState", g_base + kRvaHookUAiEmConsumeCombatState,
        kPrologueUAiEmConsumeCombatState, sizeof(kPrologueUAiEmConsumeCombatState),
        reinterpret_cast<void*>(&Detour_UAiEmConsumeCombatState));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uaiem_detach, "uAiEm::detachParent", g_base + kRvaHookUAiEmDetachParent,
        kPrologueUAiEmDetachParent, sizeof(kPrologueUAiEmDetachParent),
        reinterpret_cast<void*>(&Detour_UAiEmDetachParent),
        reinterpret_cast<void**>(&g_orig_uaiem_detach), 14U);

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uaiem_destructor, "uAiEm::~uAiEm", g_base + kRvaHookUAiEmDestructor,
        kPrologueUAiEmDestructor, sizeof(kPrologueUAiEmDestructor),
        reinterpret_cast<void*>(&Detour_UAiEmDestructor),
        reinterpret_cast<void**>(&g_orig_uaiem_destructor));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_monster_notice, "uEnemy::monsterNotice", g_base + kRvaHookMonsterNotice,
        kPrologueMonsterNotice, sizeof(kPrologueMonsterNotice),
        reinterpret_cast<void*>(&Detour_MonsterNotice),
        reinterpret_cast<void**>(&g_orig_monster_notice), 5U);

    return ok;
}

bool RemoveWeaponsCombatHooks() {
    bool allRestored = true;
    allRestored = RemoveHook(g_hk_shell_closure_invoke) && allRestored;
    allRestored = RemoveHook(g_hk_slinger_closure_clone) && allRestored;
    allRestored = RemoveHook(g_hk_arrow_closure_clone) && allRestored;
    allRestored = RemoveHook(g_hk_horn_recital_self_vfx) && allRestored;
    allRestored = RemoveHook(g_hk_horn_dequeue_songs) && allRestored;
    allRestored = RemoveHook(g_hk_float_shell_slot_second) && allRestored;
    allRestored = RemoveHook(g_hk_float_shell_slot_first) && allRestored;
    allRestored = RemoveHook(g_hk_gunlance_stake_spawn) && allRestored;
    allRestored = RemoveHook(g_hk_gunlance_shot_message) && allRestored;
    allRestored = RemoveHook(g_hk_gunlance_collision_update) && allRestored;
    allRestored = RemoveHook(g_hk_gunlance_collision_query) && allRestored;
    allRestored = RemoveHook(g_hk_monster_hit_reaction) && allRestored;
    allRestored = RemoveHook(g_hk_monster_hit_counter) && allRestored;
    allRestored = RemoveHook(g_hk_float_shell_message) && allRestored;
    allRestored = RemoveHook(g_hk_shell_breakable_message) && allRestored;
    allRestored = RemoveHook(g_hk_monster_collision_message) && allRestored;
    allRestored = RemoveHook(g_hk_kinsect_message) && allRestored;
    allRestored = RemoveHook(g_hk_claw_message) && allRestored;
    allRestored = RemoveHook(g_hk_float_shell_move) && allRestored;
    allRestored = RemoveHook(g_hk_slinger_hit_reaction) && allRestored;
    allRestored = RemoveHook(g_hk_arrow_hit_reaction) && allRestored;
    allRestored = RemoveHook(g_hk_light_bowgun_move) && allRestored;
    allRestored = RemoveHook(g_hk_heavy_bowgun_move) && allRestored;
    allRestored = RemoveHook(g_hk_long_sword_counter_shell_message) && allRestored;
    allRestored = RemoveHook(g_hk_slinger_check_hit) && allRestored;
    allRestored = RemoveHook(g_hk_slinger_create_hit_shell) && allRestored;
    allRestored = RemoveHook(g_hk_arrow_create_hit_shell) && allRestored;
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
    allRestored = RemoveHook(g_hk_float_shell_grant) && allRestored;
    allRestored = RemoveHook(g_hk_monster_search_target) && allRestored;
    allRestored = RemoveHook(g_hk_slinger_deferred_source) && allRestored;
    allRestored = RemoveHook(g_hk_arrow_deferred_source) && allRestored;
    allRestored = RemoveHook(g_hk_float_shell_source_controller) && allRestored;
    allRestored = RemoveHook(g_hk_float_shell_recipient) && allRestored;
    allRestored = RemoveHook(g_hk_effect_hit_actor) && allRestored;
    allRestored = RemoveHook(g_hk_shell_hit_view) && allRestored;
    allRestored = RemoveHook(g_hk_hit_effect_view) && allRestored;
    allRestored = RemoveHook(g_hk_player_part_init_actor) && allRestored;
    allRestored = RemoveHook(g_hk_weapon_init_owner) && allRestored;
    allRestored = RemoveHook(g_hk_monster_hit_counter_authority) && allRestored;
    allRestored = RemoveHook(g_hk_monster_hit_transport) && allRestored;
    allRestored = RemoveHook(g_hk_float_shell_timer_controller) && allRestored;
    allRestored = RemoveHook(g_hk_weapon_motion_owner) && allRestored;
    allRestored = RemoveHook(g_hk_weapon_motion_actor) && allRestored;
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
    allRestored = RemoveHook(g_hk_uaiem_calc_search_rate) && allRestored;
    allRestored = RemoveHook(g_hk_plmaster_update_slinger_aim_flags) && allRestored;
    allRestored = RemoveHook(g_hk_uaiem_notify_alert_state) && allRestored;
    allRestored = RemoveHook(g_hk_uaiem_broadcast_combat_state) && allRestored;
    allRestored = RemoveHook(g_hk_splayer_notify_hit_b) && allRestored;
    allRestored = RemoveHook(g_hk_splayer_notify_hit_a) && allRestored;
    allRestored = RemoveHook(g_hk_uaiem_set_target_combat_state) && allRestored;
    allRestored = RemoveHook(g_hk_splayer_end_stick_shell) && allRestored;
    allRestored = RemoveHook(g_hk_ushell_setbomb_detonate) && allRestored;
    allRestored = RemoveHook(g_hk_splayer_reg_stick_shell) && allRestored;
    allRestored = RemoveHook(g_hk_change_weapon) && allRestored;
    allRestored = RemoveHook(g_hk_enemy_scalar_controller) && allRestored;
    allRestored = RemoveHook(g_hk_enemy_distance_controller) && allRestored;
    allRestored = RemoveHook(g_hk_enemy_scalar_view) && allRestored;
    allRestored = RemoveHook(g_hk_enemy_distance_view) && allRestored;
    allRestored = RemoveHook(g_hk_viewed_weapon_status) && allRestored;
    allRestored = RemoveHook(g_hk_send_shell_breakable_dmg) && allRestored;
    allRestored = RemoveHook(g_hk_uem_detach_parts_on_message) && allRestored;
    allRestored = RemoveHook(g_hk_uenemy_on_message) && allRestored;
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
    allRestored = RemoveHook(g_hk_uaiem_consume) && allRestored;
    allRestored = RemoveHook(g_hk_uaiem_detach) && allRestored;
    allRestored = RemoveHook(g_hk_uaiem_destructor) && allRestored;
    allRestored = RemoveHook(g_hk_monster_notice) && allRestored;
    allRestored = RemoveHook(g_hk_plmaster_aim_is_view_call) && allRestored;
    allRestored = RemoveHook(g_hk_em_dmg_auth) && allRestored;
    allRestored = RemoveHook(g_hk_hitstop) && allRestored;
    allRestored = RemoveHook(g_hk_show_damage_number_router) && allRestored;
    allRestored = RemoveHook(g_hk_ushell_base_on_message) && allRestored;
    allRestored = RemoveHook(g_hk_ushell_dodge_on_message) && allRestored;
    return allRestored;
}

} // namespace mhw_ally
