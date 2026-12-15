#pragma once

// ============================================================================
//  MHW:I 15.23 Verified Struct Sizes & Field Offsets
// ============================================================================

#include <cstddef>
#include <cstdint>

namespace mhw_ally {

// Struct offsets (verified 15.23)
constexpr std::size_t kSizeUPlayer                       = 0x13EE0U;
constexpr std::size_t kSizePlMaster                      = 0x5F20U;
constexpr std::size_t kOffSMhUnitMoveLine10Attr          = 10U * 0xF8U + 0x98U; // 0xA48: mMoveLine[10].mAttr (bit 0 = MT parallel)
constexpr std::size_t kOffSMhUnitMoveLine10DeltaSec      = 10U * 0xF8U + 0xA4U; // 0xA54: float mMoveLine[10].mDeltaSec (unscaled by hitstop; copied to unit+0x68 before vft[+0xE8])
constexpr std::size_t kOffSMhAreaAreaId                  = 0xD328U;  // int32_t mAreaID
constexpr std::size_t kOffSMhPadRawChord                = 0xCE8U;   // uint32_t, command controller checks bits 0xC00
constexpr std::size_t kOffSMhPadLayerMaskCur            = 0xE58U;   // uint32_t (bit 0 = pad all-mask, bit 1 = KB/mouse menu mask)
constexpr std::size_t kOffSMhPadMenuBlockA              = 0xE68U;   // uint32_t
constexpr std::size_t kOffSMhPadLayerMaskPrev           = 0xE78U;   // uint32_t (prev frame of +0xE58)
constexpr std::size_t kOffSMhPadMenuBlockB              = 0xE88U;   // uint32_t
constexpr std::size_t kOffSMhGuiRStickBlock             = 0x146D0U; // uint8_t
constexpr std::size_t kOffSMhGuiMenuBlock               = 0x146D6U; // uint8_t
constexpr std::size_t kOffSMhGuiSlingerReticleFlag      = 0x1472EU; // uint8_t
constexpr std::size_t kOffSMhGuiGhillieFlag              = 0x14779U; // uint8_t sMhGUI ghillie HUD indicator
constexpr std::size_t kOffSPlayerMountStamHud = 0xB020U; // float mount stamina HUD gauge written/zeroed in PlMaster::postMove
constexpr std::size_t kOffSQuestGeneralState             = 0x38U;    // uint32_t mGeneralQuestState (1=Hub, 2=Quest, 4..0xC=QuestExit/Fade/Finalize, 0xD=Expedition, 0xE/0x11/0x14=Return)
constexpr std::size_t kOffSQuestQuestId                  = 0x4CU;
constexpr std::size_t kOffSQuestState                    = 0x54U;    // uint32_t mQuestState (2=Running, >=3=Clear/Fail/Abandon/Return)
constexpr std::size_t kOffSQuestIconId                   = 0x7CU;    // uint32_t sQuest::mIconId (bit 10 = 0x400 infinite stamina)
constexpr std::size_t kOffSEnemyAiList                   = 0x38U;    // uAiEm*[0x80]
constexpr std::size_t kMaxSEnemyAiSlots                  = 0x80U;
constexpr std::size_t kOffSActBtnCS                      = 0x08U;    // CRITICAL_SECTION sActBtn::mCS
constexpr std::size_t kOffSActBtnEntries                 = 0x40U;    // sActBtn entry array start
constexpr std::size_t kStrideSActBtnEntry                = 0xA0U;    // sActBtn entry stride
constexpr std::size_t kMaxSActBtnEntries                 = 0x5DCU;   // max sActBtn entries (1500)
constexpr std::size_t kOffSActBtnCount                   = 0x3A9C0U; // uint64_t live sActBtn entry count
constexpr std::size_t kOffSActBtnCandidates = 0x3AAF8U;
constexpr std::size_t kOffSActBtnCandidateCount = 0x3ABB8U;
constexpr std::size_t kOffSActBtnPrevCount = 0x3AC20U;
constexpr std::size_t kOffSActBtnPrevSelected = 0x3AC28U;
constexpr std::size_t kOffSPlayerInteractSuppressA = 0xB008U;
constexpr std::size_t kOffSPlayerInteractSuppressB = 0xB00CU;
constexpr std::size_t kOffUGm000PickCacheE04 = 0xE04U;
constexpr std::size_t kMaxSActBtnCandidates = 24U;
constexpr std::size_t kOffAllocatorVftFree               = 0x68U;    // MtDefaultAllocator::vft->Free (slot 13)

constexpr std::size_t kOffUnitFlags                      = 0x0CU;    // uint8_t (bits 1..3 live)
constexpr std::size_t kOffUnitTagBit                     = 0x60U;    // uint64_t (bit 0 = player, bit 1 = enemy)
constexpr std::size_t kOffUnitDeltaSec                   = 0x68U;    // float mDeltaSec
constexpr std::size_t kOffUPlayerPos                     = 0x160U;   // float[4] mPos
constexpr std::size_t kOffUPlayerQuat                    = 0x170U;   // float[4] mQuat
constexpr std::size_t kOffUPlayerForward                 = 0x230U;   // float[4] mModelMatrix forward basis
constexpr std::size_t kOffUPlayerObjColl                 = 0x6A8U;   // cpObjCollision*
constexpr std::size_t kOffUPlayerCollPos                 = 0xA50U;   // float[4] collision capsule pos
constexpr std::size_t kOffUPlayerHmCtrl                  = 0x14F8U;  // cHumanControllerPlMaster*
constexpr std::size_t kOffUPlayerPrevPos                 = 0x1520U;  // float[4] prev pos
constexpr std::size_t kOffUPlayerActionCtrl              = 0x61C8U;  // cActionController
constexpr std::size_t kOffUPlayerActionSet               = 0x6274U;  // int32_t current action set (layer 0)
constexpr std::size_t kOffUPlayerActionId                = 0x6278U;  // int32_t current action id (layer 0)
constexpr std::size_t kOffUPlayerActCbList0              = 0x62A8U;  // cActionController callback list 0 (onActionStart)
constexpr std::size_t kOffUPlayerActCbList1              = 0x63D0U;  // cActionController callback list 1 (onActionEnd)
constexpr std::size_t kOffUPlayerActCbList2              = 0x64F8U;  // cActionController callback list 2 (onActionCancel)
constexpr std::size_t kOffUPlayerActionEnabled           = 0x6876U;  // uint8_t mActionController.enabled (+0x61C8+0x6AE)
constexpr std::size_t kOffUPlayerActCbList3              = 0x6958U;  // secondary action callback list 3
constexpr std::size_t kOffUPlayerIsHubMode               = 0x7626U;  // uint8_t (1 = hub, 0 = quest/training)
constexpr std::size_t kOffUPlayerHealthMgr               = 0x7630U;  // cpHealthManager* (+0x60 maxHp, +0x64 curHp)
constexpr std::size_t kOffUPlayerStaminaMgr              = 0x7638U;  // cpStaminaManager* (+0x69 consumeFlag, +0x6C cur, +0x70 baseMax, +0x74 runtimeMax)
constexpr std::size_t kOffStamMgrRuntimeMax              = 0x74U;    // float canonical runtime stamina cap (cpStaminaController)
constexpr std::size_t kOffUPlayerDmgCheck                = 0x7658U;  // cpHmDamageCheck* (+0x6C reactionId)
constexpr std::size_t kOffUPlayerWpDrawn                 = 0x76A8U;  // uint8_t (1 = weapon drawn)
constexpr std::size_t kOffSActBtnHud     = 0x3AC40U; // sActBtnHud* on sActBtn
constexpr std::size_t kOffUMhGuiState    = 0x1D04U;  // int32_t, set after onSetupGui
constexpr std::size_t kOffUPlayerCompMgr = 0x70U;    // embedded cComponentManager
constexpr std::size_t kOffUPlayerCurWeapon               = 0x76B0U;  // uWeaponMain*
constexpr std::size_t kOffUPlayerWpParam                 = 0x7810U;  // cWpXXParam*
constexpr std::size_t kOffUPlayerStatusMgr               = 0x7D20U;  // cHumStatusManager*
constexpr std::size_t kOffStatusMgrFatalisBoost          = 0x7C0U;   // uint8_t Fatalis Legend 4pc 200 HP/Stam flag
constexpr std::size_t kOffStatusMgrSafiTickFlag          = 0x9B9U;   // uint8_t Safi/Dragonvein heal timer gate (zeroed by PlSlave::init)
constexpr std::size_t kOffUPlayerAimVec3D                = 0x7DB0U;  // float[12] (0x7DB0 3D aim, 0x7DC0 XZ aim, 0x7DD0 3D unit target dir)
constexpr std::size_t kOffUPlayerAimLerpFlag             = 0x7DE0U;  // uint8_t (remote-player aim lerp active)
constexpr std::size_t kOffUPlayerSlingerHolder           = 0x7E10U;  // cSlingerAmmoHolder (+0x3F8 ammoId, +0x10+id*0x18 count)
constexpr std::size_t kOffSlingerHolderOwner             = 0x3F0U;
constexpr std::size_t kOffSlingerHolderType              = 0x3F8U;
constexpr std::size_t kOffSlingerHolderInfFlag           = 0x470U;
constexpr std::size_t kOffUPlayerLifeRideEm              = 0x7918U;  // uEnemy* ridden Wingdrake (31000)
constexpr std::size_t kOffUPlayerBtnMsg                  = 0x7940U;  // nHm::cButtonMessage (slot states +0x230..+0x240)
constexpr std::size_t kOffCBtnMsgPlayerPtr               = 0x08U;    // uPlayer* owner of nHm::cButtonMessage
constexpr std::size_t kOffCBtnMsgOwnerSlot1              = 0x170U;   // cUnit* active target in slot 1 (pickup/gather/carve)
constexpr std::size_t kOffCBtnMsgOwnerSlot4              = 0x1B8U;   // cUnit* active target in slot 4 (wingdrake)
constexpr std::size_t kOffCBtnMsgSlot1State              = 0x234U;   // int32_t slot 1 state (0=idle, 1=armed, 2=active)
constexpr std::size_t kOffCBtnMsgSlot4State              = 0x240U;   // int32_t slot 4 state
constexpr std::size_t kOffUPlayerBtnMsgSlot2Owner        = 0x7AC8U;  // cUnit* cButtonMessage slot 2 owner (uGm063 Camp Wingdrake)
constexpr std::size_t kOffUPlayerBtnMsgSlot2State        = 0x7B78U;  // int32_t slot 2 state
constexpr std::size_t kOffUPlayerVftActBtnMsg            = 0x438U;   // uPlayer::vft[0x438 / 8] (0x142040F90)
constexpr std::size_t kOffUPlayerSpecialFlags0           = 0x8938U;  // uint32_t (bit 0 = local PlMaster sim; required by cpHmDamageCheck!)
constexpr std::size_t kOffUPlayerSpecialFlags1           = 0x893CU;  // uint32_t (bit 3 = 0x23 Slinger Aim/Burst, bit 4 = 0x24, bit 5 = 0x25)
constexpr std::size_t kOffUPlayerSpecialFlags7           = 0x8954U;  // uint32_t (bit 30 = special hurtbox posture)
constexpr std::size_t kOffUPlayerSlaveFlags              = 0x8A00U;  // uint32_t (PlSlave::init sets 0x8002; bit 13 = 0x2000)
constexpr std::size_t kOffUPlayerHitstopState            = 0xB2E0U;  // int32_t (-1 off, 0 pre, 1 ramp, 2 post)
constexpr std::size_t kOffUPlayerSlingerVisFlag          = 0xE16EU;  // uint8_t (1 = slinger arm pods/gimmick loaded & visible)
constexpr std::size_t kOffUPlayerSlingerEquip            = 0xEEC0U;  // void* (slinger equip subobject; required by setAmmo/clearAmmo)
constexpr std::size_t kOffUPlayerSteamId                 = 0x12600U; // uint64_t
constexpr std::size_t kOffUPlayerHmCtrlDup               = 0x12608U; // cHumanControllerPlMaster* (duplicate slot)
constexpr std::size_t kOffUPlayerRumbleFlag              = 0x12950U; // uint8_t
constexpr std::size_t kOffUPlayerTargetedEmList          = 0x129D8U; // cTargetedEmInfo[64] (stride 0x30: +0x08 uAiEm*, +0x20 state)
constexpr std::size_t kOffUPlayerTargetedEmCount         = 0x135D8U; // uint64_t active combat target count
constexpr std::size_t kOffUPlayerReticlePos              = 0x13620U; // float[4] reticle world pos
constexpr std::size_t kOffUPlayerHealthAugCd             = 0x13630U; // float Health Regen Augment cooldown (decayed in uPlayer::move @ 0x1420399C9)
constexpr std::size_t kOffUPlayerCreateInfo              = 0x13690U; // nPl::cPlayerCreateInfo
constexpr std::size_t kOffUPlayerFastTravelMode          = 0x139B0U; // int32_t pending fast-travel mode (-1 idle, >=0 active)
constexpr std::size_t kOffUPlayerYokuryuUnit            = 0x139F0U; // uAccessoryYokuryu* Camp Wingdrake unit

constexpr std::size_t kOffPlMasterCmdCtrl                = 0x10U;    // cPlayerCommandController
constexpr std::size_t kOffPlMasterVPadBits               = 0x28U;    // uint64_t (46 virtual buttons)
constexpr std::size_t kOffPlMasterVPadLStickX            = 0x30U;    // float
constexpr std::size_t kOffPlMasterVPadLStickY            = 0x34U;    // float
constexpr std::size_t kOffPlMasterVPadRStickX            = 0x38U;    // float
constexpr std::size_t kOffPlMasterVPadRStickY            = 0x3CU;    // float
constexpr std::size_t kOffPlMasterPadButtons             = 0x58U;    // cPadButton[46] (46 * 0x28 = 0x730 bytes)
constexpr std::size_t kSizePlMasterPadButtons            = 46U * 0x28U;
constexpr std::size_t kOffPlMasterCamRelative            = 0x9F3U;   // uint8_t (1=camera-rel, 0=world XZ)
constexpr std::size_t kOffPlMasterParentPtr              = 0xD90U;   // uHuman* base parent
constexpr std::size_t kOffPlMasterPlayerPtr              = 0xDB0U;   // uPlayer*
constexpr std::size_t kOffPlMasterFilterCtrl             = 0x1028U;
constexpr std::size_t kOffPlMasterFilterEvtCtrl          = 0x10D8U;
constexpr std::size_t kPlFilterUnitOffsets[]             = {0x58U, 0x70U, 0x88U};
constexpr std::size_t kOffWeaponOwnerPtr                 = 0x9B0U;   // uPlayer* on uWeaponMain / uWp11 / uWpBowgun
constexpr std::size_t kOffKinsectOwnerPlayer             = 0x9F8U;
constexpr std::size_t kOffHumanClawOwnerPlayer           = 0x1830U;
constexpr std::size_t kOffUWeaponSubUnitPtr              = 0x2208U;  // cUnit* sub-weapon unit on SnS/DB/CB
constexpr std::size_t kOffUWp10KinsectPtr                = 0x2350U;  // uWp10Insect* on Insect Glaive uWp10
constexpr std::size_t kOffUShellOwnerPlayer              = 0xB40U;   // uPlayer* owner on uShellBase (Wyvernblast / Sticky / WSB)
constexpr std::size_t kOffUShellObjColl                  = 0xBA8U;
constexpr std::size_t kOffShellObjCollSource             = 0x1D8U;
constexpr std::size_t kOffCmdCtrlPadButtons              = 0x48U;    // cPadButton[46] (relative to cmdCtrl; stride 0x28)

constexpr std::size_t kOffUGimmickPassiveObj             = 0x480U;   // nActBtn::PassiveObject (+0x40 angleMode, +0x50 pos, +0x60 fwd, +0x74 angleDeg, +0x78 en, +0x79 active)
constexpr std::size_t kOffUGimmickSpecialType            = 0x8D8U;   // uint32_t (0x84 = non-pouch/slinger)
constexpr std::size_t kOffPlMasterBallistaAmmo           = 0x4934U;
constexpr std::size_t kOffSMhGuiBallistaAmmo             = 0x1497CU;
constexpr bool IsBallistaAmmo(std::uint32_t itemId) { return itemId == 0xCAU || itemId == 0xCBU; }
constexpr std::size_t kOffUAnimal036Score                = 0x1B70U;
constexpr std::size_t kOffUGm000PopPickData              = 0xCC0U;   // cPopPickData (+0x08 ring[16]*0xC, +0xC8 head, +0xD0 ringCnt, +0xDC remPicks, +0xE0 isInfinite)
constexpr std::size_t kOffUGm000PickItem                 = 0xDD0U;   // int32_t mPickItem
constexpr std::size_t kOffUGm000GetNum                   = 0xDD8U;   // uint32_t mGetNum
constexpr std::size_t kOffUGm000FlagsE14                 = 0xE14U;   // uint32_t (bit 13 = disabled/exhausted)
constexpr std::size_t kOffUEnemyLifeRideMgr              = 0x1C210U; // nEmRide::LifeRideManager (+0x20 rider uPlayer*, +0x40 PassiveObject)
constexpr std::size_t kOffUEnemyHagitori                 = 0x1DE70U; // cEmPopHolder / cEmHagitori (+0xA20 cPopPickData, +0xAFC remCarves, +0xB00 isInfinite)
constexpr std::size_t kOffUEmDetachHagitori              = 0x7640U;  // cEmPopHolder on severed tail uEmDetachParts

// v0.4.0 Verified Struct Sizes & Offsets (P0.1/P0.2/P0.3/P0.4/P0.5/P1.1/P1.4/P2.1)
constexpr std::size_t kSizeCUserData                     = 0x26CC00U; // cUserData save slot size
constexpr std::size_t kOffSaveEquipBox                   = 0x41068U;  // cEquipWork[2500] (stride 0x98)
constexpr std::size_t kOffSaveEquipped                  = 0xA8U;
constexpr std::size_t kOffSaveEquippedTools             = 0xC4U;
constexpr std::size_t kOffSaveLayeredArmor              = 0xE7434U;
constexpr std::size_t kOffSaveArmorPigment              = 0xE9280U;
constexpr std::size_t kOffSaveLayeredPigment            = 0xE92A0U;
constexpr std::size_t kOffSaveMantleBox                  = 0xE92E8U;  // cEquipWork[128] (stride 0x98, indexed by toolId)
constexpr std::size_t kOffSaveItemOrder                 = 0xEDF38U;  // Item order, ammo order and predecessor table
constexpr std::size_t kOffSaveQuestShortcuts            = 0xF45B8U;  // Names, four palettes and controller page
constexpr std::size_t kOffSaveHubShortcuts              = 0xF493CU;  // Names and four palettes, aligned slots at +0xF49C0
constexpr std::size_t kOffSaveArenaEquip                = 0x2691A0U;
constexpr std::size_t kOffSaveEquipMySets                = 0x10CBE8U; // cEquipMySetParam[224] (stride 0x2B0)
constexpr std::size_t kSizeCEquipWork                    = 0x98U;
constexpr std::size_t kSizeCEquipMySetParam              = 0x2B0U;
constexpr std::size_t kMaxEquipBoxSlots                  = 2500U;
constexpr std::size_t kMaxEquipMySets                    = 224U;

constexpr std::size_t kOffSPlayerSlotKitchenEffect       = 0x3A0U;    // cPlKitchenEffect (size 0x28) inside sPlayer::cPlayerInfo (stride 0x740)
constexpr std::size_t kSizePlKitchenEffect               = 0x28U;
constexpr std::size_t kOffSPlayerSlotKitchenDirty        = 0x3C8U;    // uint8_t dirty flag consumed by sPlayer::applyKitchenEffect
constexpr std::size_t kOffStatusMgrKitchenEffectPtr      = 0x18U;     // cPlKitchenEffect* on cHumStatusManager
constexpr std::size_t kOffStatusMgrMoxieActive           = 0x7C6U;    // uint8_t Felyne Moxie active flag on cHumStatusManager
constexpr std::int32_t kFoodSkillIdFelyneMoxie           = 0x27;
constexpr std::int32_t kFoodSkillIdFelyneFoodie          = 0x1C;

constexpr std::size_t kSizePlayerCreateInfo              = 0x270U;    // nPl::cPlayerCreateInfo
constexpr std::size_t kOffCreateInfoArmorIds             = 0xACU;     // uint32_t[6] (Head..Legs, Charm)
constexpr std::size_t kOffCreateInfoLayeredArmorIds      = 0xC4U;     // uint32_t[6] layered model IDs
constexpr std::size_t kOffCreateInfoArmorDecos           = 0xDCU;     // int32_t[6][3]
constexpr std::size_t kOffCreateInfoArmorLevels          = 0x124U;    // uint32_t[6]
constexpr std::size_t kOffCreateInfoArmorAugMask         = 0x148U;    // uint32_t 6-bit limit-break bitmask
constexpr std::size_t kOffCreateInfoArmorColors         = 0x150U;    // float[6][4]
constexpr std::size_t kOffCreateInfoPigmentMask         = 0x1B8U;
constexpr std::size_t kOffCreateInfoRainbowMask         = 0x1C8U;
constexpr std::size_t kOffCreateInfoWpType               = 0x1D0U;    // uint32_t (0..13)
constexpr std::size_t kOffCreateInfoWpId                 = 0x1D4U;    // uint32_t
constexpr std::size_t kOffCreateInfoWpDecos              = 0x1D8U;    // int32_t[3]
constexpr std::size_t kOffCreateInfoWpCustomMods         = 0x1E4U;    // uint32_t[5] (Bowgun mods OR IG [0]=kinsectId, [1]=elemLvl)
constexpr std::size_t kOffCreateInfoHrAugments           = 0x1F8U;    // uint32_t[3]
constexpr std::size_t kOffCreateInfoMantleIds            = 0x204U;    // int32_t[2]
constexpr std::size_t kOffCreateInfoMantleIsPlus         = 0x20CU;    // uint8_t[2]
constexpr std::size_t kOffCreateInfoMantleDecos          = 0x210U;    // int32_t[2][3]
constexpr std::size_t kOffCreateInfoHasIceborne          = 0x228U;    // uint8_t
constexpr std::size_t kOffCreateInfoPendantId            = 0x22CU;    // int32_t
constexpr std::size_t kOffCreateInfoSafiSetSkillId       = 0x230U;    // uint32_t[5] ([0] via 0x0B1BF70U)
constexpr std::size_t kOffCreateInfoLayeredWpBase        = 0x244U;    // int32_t
constexpr std::size_t kOffCreateInfoLayeredWpParts       = 0x248U;    // int32_t
constexpr std::size_t kOffCreateInfoCustomUpgrades       = 0x24CU;    // uint8_t[12]
constexpr std::size_t kOffCreateInfoMrAugments           = 0x258U;    // uint8_t[8]
constexpr std::size_t kOffCreateInfoSafiAwakenings       = 0x260U;    // uint16_t[6]
constexpr std::size_t kOffCreateInfoIsArenaPreset        = 0x26CU;    // uint8_t

constexpr std::size_t kOffUPlayerAimHitPos0              = 0x7D30U;   // float[4] primary aim hit world pos
constexpr std::size_t kOffUPlayerAimHitPos1              = 0x7D40U;   // float[4] secondary aim hit world pos
constexpr std::size_t kOffUPlayerAimTargetUnit           = 0x7DF0U;   // cUnitPtr aimed target unit (use CUnitRefAssign!)
constexpr std::size_t kOffUPlayerAimTargetIdx            = 0x7E08U;   // int32_t aimed part/sub index
constexpr std::size_t kOffUPlayerAimSlotSel0             = 0x82D0U;   // int32_t action-driven aim slot selector 0
constexpr std::size_t kOffUPlayerAimSlotSel1             = 0x82D8U;   // int32_t action-driven aim slot selector 1
constexpr std::size_t kOffUPlayerAimRay                  = 0x12700U;  // embedded camera-free aim raycaster
constexpr std::size_t kOffUPlayerAimMode                 = 0x128F0U;  // int32_t aim mode from uPlayer::getAimMode
constexpr std::size_t kOffUPlayerTargetedEmActiveCount   = 0x135F0U;  // uint64_t active large-monster combat count

constexpr std::size_t kOffPlMasterActiveMantleId         = 0xE04U;    // int32_t active mantle ID (0..19)
constexpr std::size_t kOffPlMasterMantleCooldowns        = 0xE0CU;    // float[20] per-mantle remaining cooldown
constexpr std::size_t kOffPlMasterMantleTimers           = 0xEFCU;    // float[20] per-mantle remaining active timer

constexpr std::size_t kOffUWeaponType                    = 0x9F8U;    // int32_t weapon type (0..13) on uWeaponMain
constexpr std::size_t kOffUWeaponSharpnessCur            = 0x20F8U;   // int32_t current sharpness on melee uWeaponMain
constexpr std::size_t kOffUWpBowChargeLevel              = 0x23B4U;   // int32_t Bow current charge level
constexpr std::size_t kOffUWpBowChargeMax                = 0x23B8U;   // int32_t Bow max charge level
constexpr std::size_t kOffUWpBowActiveCoatingIdx         = 0x23C8U;   // int32_t Bow applied coating index (-1 or 0..5)
constexpr std::size_t kOffUWpBowSelectedCoatingItem      = 0x23CCU;   // uint32_t Bow cursor coating item ID (0 or 0xAD..0xB4)
constexpr std::size_t kOffUWpGunSpecialLoaded            = 0x2350U;   // uint8_t Bowgun special ammo loaded flag
constexpr std::size_t kOffUWpGunSpecialType              = 0x2354U;   // int32_t HBG special ammo type (1=Wyvernheart)
constexpr std::size_t kOffUWpGunSpecialGauge             = 0x2358U;   // float HBG Wyvernheart gauge
constexpr std::size_t kOffUWpGunSpecialStock             = 0x235CU;   // int32_t HBG Wyvernsnipe stock
constexpr std::size_t kOffUWpGunAmmoArray                = 0x23A0U;   // cAmmo[0x29] (+0x08 mag, +0x0C reserve, +0x10 cap)
constexpr std::size_t kStrideUWpGunAmmo                  = 0x18U;
constexpr std::size_t kOffUWpGunCurAmmoIdx               = 0x27C8U;   // uint32_t Bowgun current ammo slot index
constexpr std::size_t kOffUWpGunShotAmmoIdx              = 0x27D0U;   // uint32_t Bowgun latched shot ammo index
constexpr std::size_t kOffUWpGunReloadAmmoIdx            = 0x27D4U;   // uint32_t Bowgun latched reload ammo index
constexpr std::size_t kOffUWpGunSelAmmoItemId            = 0x27DCU;   // uint32_t Bowgun selected ammo item ID
constexpr std::size_t kOffUWpLbgWyvernblastStock         = 0x2848U;   // int32_t LBG Wyvernblast mine stock
constexpr std::size_t kOffUWpLbgWyvernblastTimer         = 0x284CU;   // float LBG Wyvernblast recharge timer

constexpr std::size_t kOffCBtnMsgSlot2State              = 0x238U;    // int32_t slot 2 state (relative to cButtonMessage +0x7940)
constexpr std::size_t kOffUGm063QuestStageGate           = 0xC40U;    // int32_t quest stage gate on uGm063
constexpr std::size_t kOffUGm063IntroUsedFlag            = 0xD10U;    // uint8_t intro drop used flag on uGm063_200
constexpr std::size_t kOffSCampListEntries               = 0x38U;     // sCampList entry array (stride 0x18, max 16)
constexpr std::size_t kStrideSCampListEntry              = 0x18U;
constexpr std::size_t kMaxSCampListEntries               = 16U;
constexpr std::size_t kOffMotionCurFrame                 = 0x5CU;     // float nAnimation::Motion::mFrame
constexpr std::size_t kOffMotionMaxFrame                 = 0x64U;     // float nAnimation::Motion::mFrameMax

constexpr std::size_t kOffUEnemyHealthMgr                = 0x7670U;   // cpHealthManager* on uEnemy (NOT 0x7630!)
constexpr std::size_t kOffUEnemyMonsterId                = 0x12280U;  // int32_t monster ID
constexpr std::size_t kOffUEnemySubId                    = 0x12290U;  // int32_t monster sub-ID
constexpr std::size_t kOffUEnemyCombatMgr                = 0x12298U;  // cEmCombatManager
constexpr std::size_t kOffUEnemyDetectThreshold          = 0x12568U;  // float mDetectThreshold (cm + 0x2D0)
constexpr std::size_t kOffUEnemyInCombat                 = 0x125E1U;  // uint8_t mInCombat (cm + 0x349)
constexpr std::size_t kOffCombatMgrSearchTimeout         = 0x34CU;    // float lost-sight timeout inside cEmCombatManager
constexpr std::size_t kOffCombatMgrTargetList            = 0x10U;     // target slots[0..7] inside cEmCombatManager
constexpr std::int32_t kCombatMemberCount               = 8;
constexpr std::size_t kStrideCombatTarget                = 0x58U;     // +0x08 target, +0x0C aggro, +0x10 inCombat, +0x40/41 stealth, +0x44 force, +0x50 lastState
constexpr std::size_t kOffCombatTargetState              = 0x50U;     // int32_t last dispatched combat state (em + 0x122F8 + idx*0x58)
constexpr std::size_t kOffUAiEmPendingCombatState        = 0xB10U;    // int32_t queued host combat state on uAiEm
constexpr std::size_t kOffUEnemyCondList                 = 0x1BC40U;  // cEmCondition*[25]
constexpr std::size_t kOffUEnemyAngryParam               = 0x1BD08U;  // cEmAngryParam
constexpr std::size_t kOffUEnemyAngryState               = 0x1BE44U;  // int32_t (1 = enraged)
constexpr std::size_t kOffUEnemyAngryTimer               = 0x1BE54U;  // float elapsed enrage seconds
constexpr std::size_t kOffUEnemyAngryDurA                = 0x1BE58U;  // float base enrage duration
constexpr std::size_t kOffUEnemyAngryDurB                = 0x1BE5CU;  // float bonus enrage duration
constexpr std::size_t kOffUEnemyMountMgr                 = 0x1C138U;  // nEmRide::MountManager (pass to kRvaFnLifeRideGetRider)
constexpr std::size_t kOffUEnemyDeadFlags                = 0x1EA80U;  // uint32_t (bit 10 = dead)

// v0.4.1 Verified Struct Sizes & Offsets (st504 Bugs 2/3/4)
constexpr std::size_t kOffUnitGroupCount                 = 0x08U;     // uint32_t count in sMhUnit::getGroup(sUnit, groupIdx)
constexpr std::size_t kOffUnitGroupUnits                 = 0x18U;     // void** unit pointer array in sMhUnit::getGroup
constexpr std::uint32_t kUnitGroupAimTargets             = 0x22U;     // UnitGroup 0x22 (large monsters, st504 em062/pole/barrels, wedge beetles)

constexpr std::size_t kOffObjCollNodeCount               = 0x158U;    // uint32_t active cNode count on cpObjCollision
constexpr std::size_t kOffObjCollNodeArray               = 0x168U;    // void** cNode* array on cpObjCollision
constexpr std::size_t kOffCollNodeGeomCount              = 0x58U;     // uint32_t cGeom count on cpObjCollision::cNode
constexpr std::size_t kOffCollNodeGeomArray              = 0x68U;     // void** cGeom* array on cpObjCollision::cNode
constexpr std::size_t kOffCollNodeSCollNode              = 0x80U;     // sCollision::NodeObject* (+0x98 nodeAttr)
constexpr std::size_t kOffCollNodeResCollNode            = 0xA0U;     // cCollNode* / cCollNodeEm* (mpCollNode)
constexpr std::size_t kOffCollNodeAttackParam            = 0xA8U;     // mpAttackParam (non-null on attack hitboxes, null on hurtboxes)
constexpr std::size_t kOffCollNodeDestroyReq             = 0xB0U;     // uint8_t mDestroyReq on cpObjCollision::cNode
constexpr std::size_t kOffCollNodeEnabled                = 0xB1U;     // uint8_t active/enabled flag on cpObjCollision::cNode
constexpr std::size_t kOffNodeObjAttr                    = 0x98U;     // uint32_t nodeAttr on sCollision::NodeObject (bit 0x01 dmg, 0x02 atk, 0x30 push)
constexpr std::size_t kOffCollEmAttr                     = 0x98U;     // uint32_t mEmAttr on cCollNodeEm (bit 0x80 = IGNORE_HIT)
constexpr std::size_t kOffCollGeomSrc                    = 0x08U;     // void* mpSrcGeom
constexpr std::size_t kOffCollGeomShape                  = 0x18U;     // void* mpShape (MtGeometry*: +0x08 i32 type: 5=Sphere, 6/9/19=Capsule/Cyl/LSS, 8=OBB)
constexpr std::size_t kOffCollGeomPartActive             = 0x38U;     // uint8_t mPartActive on cpObjCollision::cGeom

constexpr std::size_t kOffCpObjCollSlot0Res              = 0xD0U;
constexpr std::size_t kOffCpObjCollNodeCount             = kOffObjCollNodeCount;
constexpr std::size_t kOffCpObjCollNodeData              = kOffObjCollNodeArray;
constexpr std::size_t kOffSCollNodeGeomCount             = kOffCollNodeGeomCount;
constexpr std::size_t kOffSCollNodeGeomData              = kOffCollNodeGeomArray;
constexpr std::size_t kOffCGeomCollGeomPtr               = kOffCollGeomSrc;
constexpr std::size_t kOffCGeomCollNodePtr               = 0x10U;
constexpr std::size_t kOffCCollNodeRCollGeom             = 0x08U;
constexpr std::size_t kOffRCollGeomCount                 = 0xB0U;
constexpr std::size_t kOffRCollGeomData                  = 0xC0U;

constexpr std::size_t kOffUPlayerSkillCtrl               = 0x126D8U;  // cpPlSkillController*
constexpr std::size_t kOffUPlayerClawTargetUnit          = 0x13600U;  // cUnitPtr (24B, NOT float[4]!) aimed claw/ranged target unit
constexpr std::size_t kOffUPlayerClawTargetValid         = 0x13618U;  // uint8_t aimed claw/ranged target in-range valid flag
constexpr std::size_t kOffUPlayerAimRefinedFlag          = 0x1361BU;  // uint8_t 1 when cpObjCollision ray refined 0x7D30/0x7D40
constexpr std::size_t kOffUPlayerWwiseSpatialParam       = 0x13BB4U;
constexpr std::size_t kOffUPlayerGestureId               = 0x13CC0U;  // int32_t active/requested gesture or pose ID (-1 = none)
constexpr std::size_t kOffUPlayerGestureSubFlag          = 0x13CCCU;  // uint8_t gesture/pose sub-variant flag (0x141734FF0)

constexpr std::size_t kOffPlMasterItemQueueState         = 0x1388U;   // int32_t auto-sheathe queue state (0=none, 1=item, 2=gesture)
constexpr std::size_t kOffPlMasterQueuedGestureId        = 0x5EF8U;   // int32_t queued gesture ID for auto-sheathe state 2 (-1 = none)
constexpr std::size_t kOffUPlayerCamera                  = 0x7690U;   // uMhCamera* CUnitRef
constexpr std::size_t kOffPlMasterCamCtrl                = 0x1410U;   // cPlCameraController
constexpr std::size_t kOffPlMasterCamRef                 = 0x46D0U;   // uMhCamera* CUnitRef on PlMaster
constexpr std::size_t kOffPlCamCtrlDummyParent           = 0x1E68U;   // uDummyParent* CUnitRef relative to camCtrl
constexpr std::size_t kOffPlCamCtrlCamera                = 0x1E90U;
constexpr std::size_t kOffPlCamCtrlActCtrl               = 0x1EC8U;   // cActionController relative to camCtrl (ctrl+0x32D8)
constexpr std::size_t kOffPlCamCtrlMouseStart            = 0x3198U;   // stick/mouse delta block (+0x3198..+0x31BF) relative to camCtrl
constexpr std::size_t kOffUMhCamEyePos                   = 0x150U;    // float[4]
constexpr std::size_t kOffUMhCamTargetPos                = 0x170U;    // float[4]
constexpr std::size_t kOffUMhCamOwnerPlayer              = 0x250U;    // uPlayer* CUnitRef
constexpr std::size_t kOffUMhCamTargetPlayer             = 0x268U;    // uPlayer* CUnitRef
constexpr std::size_t kOffUMhCamForward                  = 0x330U;    // float[4]
constexpr std::size_t kOffUMhCamSmoothTarget             = 0x3B0U;    // float[4]
constexpr std::size_t kOffUMhCamPitchDeg                 = 0x998U;    // float deg (positive looks DOWN)
constexpr std::size_t kOffUMhCamYawDeg                   = 0x99CU;    // float deg (0=+Z, +90=+X)
constexpr std::size_t kOffUMhCamForcePitchDeg            = 0xA08U;    // float deg
constexpr std::size_t kOffUMhCamForceYawDeg              = 0xA0CU;    // float deg
constexpr std::size_t kOffUMhCamForceReq                 = 0xA10U;    // uint8_t (1=force-sync in 0x141FA37E0)
constexpr std::size_t kOffUMhCamObjColl                  = 0x1260U;   // cpObjCollision*
constexpr std::size_t kOffUMhCamInterp                   = 0x1380U;   // cInterpolationParam
constexpr std::size_t kOffUMhCamWorkPitchDeg             = 0x1530U;   // float deg
constexpr std::size_t kOffUMhCamWorkYawDeg               = 0x1534U;   // float deg
constexpr std::size_t kOffUMhCamAutoTerrainPitch         = 0x15E8U;   // uint8_t (0=disable auto terrain pitch drift)
constexpr std::size_t kOffSCameraViewportBase            = 0x50U;     // cViewport[8] array on sCamera
constexpr std::size_t kSizeSCameraViewport               = 0x1A0U;    // stride per cViewport
constexpr std::size_t kCountSCameraViewports             = 8U;
constexpr std::size_t kAllySecondaryViewportIdx          = 3U;        // avoids sMhCamera native slots 0..2
constexpr std::size_t kOffSMhCameraActive                = 0x58U;     // uMhCamera* active camera (+ vp * 0x1A0)
constexpr std::size_t kOffSCameraVpRenderTarget          = 0x68U;     // offscreen target (+ vp * 0x1A0); null = main backbuffer
constexpr std::size_t kOffSMhCameraVp0ActiveFlag         = 0x70U;     // uint8_t active flag (+ vp * 0x1A0)
constexpr std::size_t kOffSCameraVpClipFlag              = 0x71U;     // uint8_t clip-plane bit (+ vp * 0x1A0)
constexpr std::size_t kOffSCameraVpPriority              = 0x73U;     // uint8_t priority (+ vp * 0x1A0; default 7 - vp)
constexpr std::size_t kOffSCameraVpLayoutMode            = 0x74U;     // uint8_t (0=Full,1=Custom,2/3=Top/Bot,4/5=L/R,6..9=Quad)
constexpr std::size_t kOffSCameraVpPassIdx               = 0x75U;     // uint8_t render pass index (+ vp * 0x1A0)
constexpr std::size_t kOffSCameraVpRectLeft              = 0x78U;     // int32_t left   (+ vp * 0x1A0)
constexpr std::size_t kOffSCameraVpRectTop               = 0x7CU;     // int32_t top    (+ vp * 0x1A0)
constexpr std::size_t kOffSCameraVpRectRight             = 0x80U;     // int32_t right  (+ vp * 0x1A0)
constexpr std::size_t kOffSCameraVpRectBottom            = 0x84U;     // int32_t bottom (+ vp * 0x1A0)
constexpr std::size_t kOffSCameraScreenLeft              = 0xD50U;    // int32_t main screen left
constexpr std::size_t kOffSCameraScreenTop               = 0xD54U;    // int32_t main screen top
constexpr std::size_t kOffSCameraScreenRight             = 0xD58U;    // int32_t main screen right
constexpr std::size_t kOffSCameraScreenBottom            = 0xD5CU;    // int32_t main screen bottom
constexpr std::size_t kOffSCameraSubAspectLeft           = 0xD60U;    // int32_t custom aspect rect left (mLayoutMode == 0x0A)
constexpr std::size_t kOffSCameraSubAspectTop            = 0xD64U;    // int32_t custom aspect rect top
constexpr std::size_t kOffSCameraSubAspectRight          = 0xD68U;    // int32_t custom aspect rect right
constexpr std::size_t kOffSCameraSubAspectBottom         = 0xD6CU;    // int32_t custom aspect rect bottom
constexpr std::uint8_t kVpLayoutModeSubDisplayAspect     = 0x0AU;     // full viewCtx canvas + custom aspect from 0xD60..0xD6C
constexpr std::size_t kOffSMhCameraInterpCam             = 0x1DB0U;
constexpr std::size_t kOffSMhCameraVpUnitRefs            = 0x1DE0U;   // cUnitRef[8] camera refs (stride 0x18)
constexpr std::size_t kSizeCUnitRef                      = 0x18U;
constexpr std::size_t kOffDrawCtxState154                = 0x154U;    // uint32_t pass/viewport state on cDrawContext
constexpr std::size_t kOffDrawCtxViewportBits            = 0x158U;    // uint32_t bits [19:16] = active vpIdx in sCamera::draw
constexpr std::size_t kOffDrawCtxClipMask                = 0x198U;    // uint8_t per-viewport clip bitmask on cDrawContext
constexpr std::size_t kOffInterpCamActive                = 0x1A0U;
constexpr std::size_t kOffInterpCamFromRef               = 0x1A8U;
constexpr std::size_t kOffInterpCamToRef                 = 0x1C0U;

constexpr std::size_t kOffSMhRenderDevice                = 0x78U;     // cRenderDevice*
constexpr std::size_t kOffSMhRenderAsyncComputeActive    = 0xA2U;     // uint8_t per-frame latched Async Compute flag (0x14229340F)
constexpr std::size_t kOffSMhRenderDx12AsyncSplitActive  = 0xA4U;     // uint8_t per-frame latched DX12 Async Compute split flag (0x142293428)
constexpr std::size_t kOffSMhRenderCfgFlagA6             = 0xA6U;     // uint8_t (read by createSceneViewCtx)
constexpr std::size_t kOffSMhRenderCfgFlagB4             = 0xB4U;     // uint8_t (bit 1 read by createSceneViewCtx)
constexpr std::size_t kOffSMhRenderCfgFlagBC             = 0xBCU;     // uint8_t (read by createSceneViewCtx)
constexpr std::size_t kOffSMhRenderPresentRectLeft       = 0x188U;    // int32_t[4] present rect (left, top, right, bottom)
constexpr std::size_t kOffSMhRenderInternalW             = 0x198U;    // uint32_t internal scene render width
constexpr std::size_t kOffSMhRenderInternalH             = 0x19CU;    // uint32_t internal scene render height
constexpr std::size_t kOffSMhRenderViewCtxFlags          = 0x1DCU;    // uint32_t base flags for cSceneViewContext
constexpr std::size_t kOffSMhRenderViewCtxFloatA         = 0x1F4U;    // float param A for cSceneViewContext
constexpr std::size_t kOffSMhRenderViewCtxFloatB         = 0x204U;    // float param B for cSceneViewContext
constexpr std::size_t kOffSMhRenderIsHdrOutput           = 0x21AU;    // uint8_t (1 = HDR resolve shader)
constexpr std::size_t kOffSMhRenderPassThroughNear       = 0xE940U;
constexpr std::size_t kOffSMhRenderOutputW               = 0x1F448U;  // uint32_t active display resolve width
constexpr std::size_t kOffSMhRenderOutputH               = 0x1F44CU;  // uint32_t active display resolve height
constexpr std::size_t kOffSMhRenderMainViewCtx           = 0x1F450U;  // cSceneViewContext*
constexpr std::size_t kOffSMhRenderDisplayTargets        = 0x41B90U;  // cRenderTarget*[2] ([0]=main, [1]=sub)

constexpr std::size_t kOffRenderDeviceD3d12Device        = 0x18U;     // ID3D12Device* (DX12)
constexpr std::size_t kOffRenderDeviceD3d12CmdQueue      = 0x20U;     // ID3D12CommandQueue* (DX12)
constexpr std::size_t kOffRenderDeviceD3d12Fence         = 0x168U;    // ID3D12Fence* (DX12)
constexpr std::size_t kOffRenderDeviceD3d12LastSignaledFence = 0x1E0U; // uint64_t last signaled main fence value (DX12)
constexpr std::size_t kOffRenderDeviceMainHwnd           = 0x1460U;   // HWND main game window
constexpr std::size_t kOffRenderDeviceDx12SwapChain0     = 0x1470U;   // IDXGISwapChain3* (DX12 slot 0)
constexpr std::size_t kOffRenderDeviceDx11SwapChain0     = 0x1488U;   // IDXGISwapChain* (DX11 slot 0)

constexpr std::size_t kSizeSceneViewContext              = 0x6E0U;
constexpr std::size_t kOffSceneViewCtxSubObj648          = 0x648U;    // SubObj648* per-stage tile/volumetric UAV bundle
constexpr std::size_t kOffSceneViewCtxVolCaps            = 0x650U;    // uint32_t[3] stage volumetric quality caps
constexpr std::size_t kOffSceneViewCtxVolMode            = 0x65CU;    // int32_t active stage volumetric mode
constexpr std::size_t kOffSubObj648TileMode              = 0x5CU;     // int32_t active stage tile-divisor mode inside SubObj648
constexpr std::size_t kOffSceneViewCtxScale              = 0x6B0U;    // float dynamic resolution scale
constexpr std::size_t kOffSceneViewCtxScaleChanged       = 0x6BCU;    // uint8_t scale dirty flag
constexpr std::size_t kSizeDx12SwapChainSurface          = 0x68U;
constexpr std::size_t kOffDx12SwapSurfaceCurBackBufIdx   = 0x2CU;    // uint32_t active slot (0..2; ctor sets 0xFFFFFFFF!)
constexpr std::size_t kSizeDx11SwapChainSurface          = 0x18U;
constexpr std::size_t kSizeCRenderTarget                 = 0x78U;
constexpr std::size_t kOffCRenderTargetLastFrame         = 0x40U;     // int64_t last used frame stamp
constexpr std::size_t kOffMtRenderObjVftRelease          = 0x28U;     // vft[5] Release() on cRenderTarget & cSceneViewContext

constexpr std::size_t kOffSWwiseBgmPlayerRef             = 0x50U;
constexpr std::size_t kOffSWwiseBgmAltPlayerRef          = 0x600U;
constexpr std::size_t kOffSWwiseSpacialPlayerRef         = 0xF40U;
constexpr std::size_t kOffUWwiseZonePlayerRef            = 0x1D8U;
constexpr std::size_t kOffSWwiseSpacialZoneParam         = 0x90U;

constexpr std::size_t kSizeSkillEquipSlot                = 0x54U;     // 1 slot initialized by kRvaFnSkillEquipSlotCtor
constexpr std::size_t kCountSkillEquipSlots              = 9U;        // 1 weapon + 6 armor/charm + 2 mantles
constexpr std::size_t kSizeSkillEquipBuf                 = kCountSkillEquipSlots * kSizeSkillEquipSlot; // 0x2F4 bytes

constexpr std::uint32_t kSkillIdWideRange                = 0x52U;    // Wide-Range skill ID
constexpr std::uint32_t kSkillIdFatalisLegend            = 0xDEU;    // Fatalis Legend (4pc 200 HP/Stam) skill ID
constexpr std::int32_t kAreaIdTrainingArea               = 0x1F8;    // st504 Training Area (infinite stamina)
constexpr std::uint64_t kAllyFakeSteamId                 = 0x01100001DEADA11FULL;
constexpr std::size_t   kPlMasterVftCloneCount           = 64U;


constexpr std::size_t kOffPlMasterPendingWideRangeItem = 0x4FBCU;
constexpr std::size_t kOffSMhGuiHudPopIcon                = 0x13E08U;   // uGUIHudPopIcon* sMhGUI::mHudPopIcon
constexpr std::size_t kOffWeaponCamSetting               = 0x1D80U;    // rCameraSetting* uWeaponMain::mCamSetting (Page 1)

} // namespace mhw_ally
