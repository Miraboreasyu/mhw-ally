#pragma once

// ============================================================================
//  MHW:I 15.23 Global Singletons, DTIs & Native HUD Vtables
// ============================================================================

#include <cstdint>

namespace mhw_ally {

// Globals
constexpr std::uintptr_t kRvaGlobalSEnemy            = 0x500CF40U; // sEnemy* (+0x38 uAiEm*[0x80])
constexpr std::uintptr_t kRvaGlobalSEventDemo        = 0x500DE70U; // sEventDemo* (+0x58 state >= 2 = cutscene/departure)
constexpr std::uintptr_t kRvaGlobalSTime = 0x5013830U;
constexpr std::uintptr_t kRvaGlobalSMhSound = 0x500E940U;
constexpr std::uintptr_t kRvaGlobalSChat = 0x500CE70U;
constexpr std::uintptr_t kRvaGlobalSFade             = 0x500DED0U;
constexpr std::uintptr_t kRvaGlobalSCampList         = 0x500DF10U; // sCampList* (+0x38 camp entry[16], stride 0x18)
constexpr std::uintptr_t kRvaGlobalSPlayer           = 0x500ECA0U; // sPlayer*
constexpr std::uintptr_t kRvaGlobalSQuest            = 0x500ED30U; // sQuest* (+0x7C mIconId)
constexpr std::uintptr_t kRvaGlobalSUserData         = 0x5013950U; // sUserData*
constexpr std::uintptr_t kRvaGlobalSWwiseBgmManager  = 0x50139A0U; // sWwiseBgmManager* (+0x50/+0x600 player refs, +0x10A0 cached player pos)
constexpr std::uintptr_t kRvaGlobalCameraEventState  = 0x500E180U;
constexpr std::uintptr_t kRvaGlobalWaitingAreaTransition = 0x500EA70U;
constexpr std::uintptr_t kRvaGlobalSWwiseSpacialData = 0x5013C50U; // sWwiseSpacialData* (+0x90 zone param, +0xF40 player ref)
constexpr std::uintptr_t kRvaGlobalSMhUnit           = 0x51238C8U; // sMhUnit*
constexpr std::uintptr_t kRvaGlobalSInstancing = 0x51C5150U;
constexpr std::uintptr_t kRvaGlobalSFishing = 0x500DF70U;
constexpr std::uintptr_t kRvaGlobalSGimmick = 0x500DFC0U;
constexpr std::uintptr_t kRvaGlobalSActBtn           = 0x500CDA0U; // sActBtn* (+0x08 mCS, +0x40 entry array stride 0xA0, +0x3A9C0 live count, max 0x5DC)
constexpr std::uintptr_t kRvaGlobalSMhTelemetryClock = 0x51C4148U; // clock pointer for sMhTelemetry::record
constexpr std::uintptr_t kRvaGlobalSLed = 0x51D7340U;
constexpr std::uintptr_t kRvaGlobalSMhArea           = 0x51C42B8U; // sMhArea*
constexpr std::uintptr_t kRvaGlobalSMhRender         = 0x51C4368U; // sMhRender* (filter draw list)
constexpr std::uintptr_t kRvaGlobalSMhCamera         = 0x51C4400U; // sMhCamera* (+0x58 active cam, +0x150 pos, +0x170 target)
constexpr std::uintptr_t kRvaGlobalRenderCameraEyePos = 0x51C6F20U; // XMFLOAT4 active render camera eye pos written by sCamera::draw
constexpr std::uintptr_t kRvaGlobalSMhPad            = 0x51C4558U; // sMhPad* (menu block masks +0xE68/+0xE88)
constexpr std::uintptr_t kRvaGlobalSMhNetwork        = 0x51C46B8U; // sMhNetwork*
constexpr std::uintptr_t kRvaGlobalCSystemLockFlag   = 0x51C4108U; // uint8_t global cSystem critical-section lock flag
constexpr std::uintptr_t kRvaGlobalSMhKb = 0x51C53B0U;
constexpr std::uintptr_t kRvaGlobalSMhMouse = 0x51C53F0U;
constexpr std::uintptr_t kRvaGlobalSMhGui            = 0x51C4640U; // sMhGUI* (GUI open/input block flags)
constexpr std::uintptr_t kRvaGlobalSCollision        = 0x51C4C50U; // sCollision* (3D terrain & target aim raycast)
constexpr std::uintptr_t kRvaGlobalPlParam           = 0x5011F58U; // cPlayerParam* (+0x31C Fatalis maxHp, +0x334 base stam, +0x670 mount stam, +0x2714/+0x2760 stun, +0x44EC auto-sheathe, +0x6680..6690 0x11B cone)
constexpr std::uintptr_t kRvaGlobalItemHealParam     = 0x5011F68U; // cItemParam* (Wide-Range/item params)
constexpr std::uintptr_t kRvaGlobalRItemMake         = 0x5012008U; // rItemMake GenericListResource* (count at +0xB8)
constexpr std::uintptr_t kRvaPtrUGm063DtiName                 = 0x4F8C5F0U; // const char* "uGm063"
constexpr std::uintptr_t kRvaVftMsgFastTravel48      = 0x30BBCF8U; // PTR_FUN_1430bbcf8 (msg 0x48 Camp Wingdrake / Farcaster fast-travel)
constexpr std::uintptr_t kRvaVftMsgCombatState16     = 0x3408658U; // PTR_FUN_143408658 (msg 0x16 cTargetedEmInfo)
constexpr std::uintptr_t kRvaVftMsgQuestExit47        = 0x33FEBE8U;
constexpr std::uintptr_t kRvaGlobalMonsterNoticeGate = 0x4CD2AC0U;
constexpr std::uintptr_t kRvaDataSprintCancelActFlags = 0x32564D8U; // in-image uint64_t PlMaster::preMove L475 action-flag mask
constexpr std::uintptr_t kRvaDataBowgunAmmoTable     = 0x33D8340U; // in-image uint32_t[0x29] ammo index -> itemId
constexpr std::uintptr_t kRvaDataKbPadActionMap = 0x2F80C00U;
constexpr std::uintptr_t kRvaDataKbPadActionMapCount = 0x2F805D4U;
constexpr std::uintptr_t kRvaDataMouseBtnMaskTable   = 0x3E8CE90U; // in-image uint32_t button masks for sMhMouse::isActionDown
constexpr std::uintptr_t kRvaVftPlBaseActCbFn        = 0x322B9E8U; // _Func_impl vft for PlBase::init action callbacks (0x62A8..0x6958)
constexpr std::uintptr_t kRvaVftPlMasterTransFilterFn = 0x322BF68U; // _Func_impl vft for PlMaster::transFilter (0x141196260) on ctrl+0xC68
constexpr std::uintptr_t kRvaVftActBtnMsgCancel      = 0x336DAE0U; // PTR_FUN_14336dae0 (cancel msg 0x46 sent by cButtonMessage::cancelSlot1)
constexpr std::uintptr_t kRvaVftUGm063               = 0x32049E0U; // uGm063::vft (camp transport wingdrake)
constexpr std::uintptr_t kRvaVftUGm063_200           = 0x3204CD0U; // uGm063_200::vft (intro camp wingdrake, e.g. st417)
constexpr std::uintptr_t kRvaVftUEmDetachParts       = 0x343F6F0U; // uEmDetachParts::vft (severed tail unit)
constexpr std::uintptr_t kRvaDtiCollNodeEm           = 0x4C9A0A0U; // &cCollNodeEm::DTI::Instance (monster collision node)
constexpr std::uintptr_t kRvaDtiUGm063_200           = 0x4F8C5B0U; // &uGm063_200::DTI::Instance (parent = uGm063)
constexpr std::uintptr_t kRvaDtiUGm063               = 0x4F8C5E8U; // &uGm063::DTI::Instance (+0x08 -> "uGm063")
constexpr std::uintptr_t kRvaDtiPlMaster             = 0x4F9F158U; // &cHumanControllerPlMaster::DTI::Instance (for MtDefaultAllocator::Free)
constexpr std::uintptr_t kRvaDtiUEmDetachParts       = 0x5021F50U; // &uEmDetachParts::DTI::Instance (+0x08 -> "uEmDetachParts")
constexpr std::uintptr_t kRvaDtiCpHealthManager               = 0x4FA0940U;
constexpr std::uintptr_t kRvaDtiCpHmDamageCheck               = 0x4FA0980U;
constexpr std::uintptr_t kRvaDtiCpStaminaController           = 0x4FA3720U;

// Native HUD unit vtables.
constexpr std::uintptr_t kRvaVftUGuiHudGauge                  = 0x34708A8U;
constexpr std::uintptr_t kRvaVftUGuiHudExGauge                = 0x3470218U;
constexpr std::uintptr_t kRvaVftUGuiHudItemWindow             = 0x3471BE0U;
constexpr std::uintptr_t kRvaVftUGuiHudBowLockOn              = 0x346F470U;
constexpr std::uintptr_t kRvaVftUGuiHudBowgunLockOn           = 0x346EEC0U;
constexpr std::uintptr_t kRvaVftUGuiHudRodLockOn              = 0x34768B0U;
constexpr std::uintptr_t kRvaVftUGuiHudItemRingShortcut       = 0x2FAAA08U;
constexpr std::uintptr_t kRvaVftUGuiHudItemRingShortcutPC     = 0x2FAAD10U;
constexpr std::uintptr_t kRvaVftUGuiCraft                    = 0x3217970U;
constexpr std::uintptr_t kRvaVftUGuiItemMakeShortcut         = 0x3217D00U;
constexpr std::uintptr_t kRvaVftUEm043                       = 0x2F8CED8U;
constexpr std::uintptr_t kRvaVftUWwiseGenerator              = 0x34D8FA8U;
constexpr std::uintptr_t kRvaVftUWwiseTrigger                = 0x34D9638U;
constexpr std::uintptr_t kRvaVftUGuiHudSlinger                = 0x3476C50U;
constexpr std::uintptr_t kRvaVftUGuiHudRadar                  = 0x3475230U;
constexpr std::uintptr_t kRvaVftUGuiHudName                   = 0x34728E8U;
constexpr std::uintptr_t kRvaVftUGuiHudNameHead               = 0x3472FA8U;
constexpr std::uintptr_t kRvaVftUGuiHudIconHead               = 0x3471398U;
constexpr std::uintptr_t kRvaVftUGuiHudOperations             = 0x3473430U;
constexpr std::uintptr_t kRvaVftUGuiHudLockOn                 = 0x34724B8U;
constexpr std::uintptr_t kRvaVftUGuiHudWeaponLockOn           = 0x3216A18U;
constexpr std::uintptr_t kRvaVftUGuiHudBallistaLockOn         = 0x3214AD0U;
constexpr std::uintptr_t kRvaVftUGuiHudTargetCamera           = 0x34770B0U;
constexpr std::uintptr_t kRvaVftUGuiHudTrialList              = 0x32161A0U;
constexpr std::uintptr_t kRvaVftUGuiHudPopIcon                = 0x34738C0U;
constexpr std::uintptr_t kRvaVftUGuiHudPopInfo                = 0x3473E08U;
constexpr std::uintptr_t kRvaVftUGuiHudRideGauge              = 0x3476428U;
constexpr std::uintptr_t kRvaVftUGuiHudFrost                  = 0x2FAA538U;
constexpr std::uintptr_t kRvaVftUGuiHudActiveSkill            = 0x346EB20U;
constexpr std::uintptr_t kRvaVftUGuiHudDamage                 = 0x346FE00U;
constexpr std::uintptr_t kRvaVftUGuiHudBinoculars             = 0x3214E98U;
constexpr std::uintptr_t kRvaVftUGuiHudResultMenu             = 0x32156F8U;
constexpr std::uintptr_t kRvaVftUGuiHudIconBarter = 0x2FB0790U;
constexpr std::uintptr_t kRvaVftUGuiHudPhoto = 0x2FB0BD8U;
constexpr std::uintptr_t kRvaVftUGuiHudCustomize = 0x30A9FE0U;
constexpr std::uintptr_t kRvaVftUGuiHudWTalkChoice = 0x30AA348U;
constexpr std::uintptr_t kRvaVftUGuiHudLoginBonus = 0x3215378U;
constexpr std::uintptr_t kRvaVftUGuiHudStartMenuIcon = 0x3215AC0U;
constexpr std::uintptr_t kRvaVftUGuiHudItemBase = 0x3471890U;
constexpr std::uintptr_t kRvaVftUGuiHudQuestInfo = 0x3474858U;
constexpr std::uintptr_t kRvaVftUGuiHudTutorial = 0x3477600U;
constexpr std::uintptr_t kRvaVftUGuiHudTutorialParts = 0x3477D70U;
constexpr std::uintptr_t kRvaVftUGuiHudVoiceChat = 0x3478268U;
constexpr std::uintptr_t kRvaVftUGuiHudClock                  = 0x346F860U;
constexpr std::uintptr_t kRvaVftUGuiCharaMake = 0x3462130U;
constexpr std::uintptr_t kRvaVftUGuiCommonSelectWindow = 0x3465270U;
constexpr std::uintptr_t kRvaVftUGuiHudQuest                  = 0x34742F8U;
constexpr std::uintptr_t kRvaVftUGuiRingStatus                = 0x3229098U;
constexpr std::uintptr_t kRvaVftUGuiEquipPlMenu               = 0x346D968U;
constexpr std::uintptr_t kRvaVftUGuiStatusSideBar             = 0x3483D18U;

constexpr std::uintptr_t kRvaDtiUAnimal036           = 0x5015560U;
constexpr std::uintptr_t kRvaDtiUGm000               = 0x5028B40U; // &uGm000::DTI::Instance (verified at 0x141CF1205)
constexpr std::uintptr_t kRvaDtiUGimmick             = 0x5028A70U;
constexpr std::uintptr_t kRvaDtiUGm001_900           = 0x5028E10U;
constexpr std::uintptr_t kRvaDtiUGm001_901           = 0x4F16A00U;
constexpr std::uintptr_t kRvaDtiUGm004               = 0x5028E80U;
constexpr std::uintptr_t kRvaDtiUGm005               = 0x5028ED0U;
constexpr std::uintptr_t kRvaDtiUGm006               = 0x5028F20U;
constexpr std::uintptr_t kRvaDtiUGm007               = 0x5028F68U;
constexpr std::uintptr_t kRvaDtiUGm013               = 0x5029128U;
constexpr std::uintptr_t kRvaDtiUGm013Null           = 0x5029170U;
constexpr std::uintptr_t kRvaDtiUGm013_009           = 0x5029200U;
constexpr std::uintptr_t kRvaDtiUGm013_200           = 0x4F16A50U;
constexpr std::uintptr_t kRvaDtiUGm013_202           = 0x4F16A88U;
constexpr std::uintptr_t kRvaDtiUGm013_204           = 0x4F16AC0U;
constexpr std::uintptr_t kRvaDtiUGm030               = 0x4F8BDF0U;
constexpr std::uintptr_t kRvaDtiUGm900               = 0x5029688U;
constexpr std::uintptr_t kRvaDtiUGm901               = 0x50296C0U;
constexpr std::uintptr_t kRvaDtiUGm902               = 0x5029700U;
constexpr std::uintptr_t kRvaDtiUGm903               = 0x4F8C788U;
constexpr std::uintptr_t kRvaDtiUGm903_200           = 0x4F172D0U;
constexpr std::uintptr_t kRvaDtiUGm903_201           = 0x4F17308U;
constexpr std::uintptr_t kRvaDtiUGm904               = 0x4F8C7C0U;
constexpr std::uintptr_t kRvaDtiUGm905               = 0x4F8C7F8U;
constexpr std::uintptr_t kRvaDtiUGm906               = 0x4F8C830U;
constexpr std::uintptr_t kRvaDtiUGm907               = 0x4F8C8A0U;
constexpr std::uintptr_t kRvaDtiUGm908               = 0x4F8C8D8U;
constexpr std::uintptr_t kRvaDtiUGmFurniture         = 0x4F17340U;
constexpr std::uintptr_t kRvaDtiUInterpolationCamera = 0x502C3B8U;
constexpr std::uintptr_t kRvaDtiUMhCamera            = 0x502CCC0U; // &uMhCamera::DTI::Instance
constexpr std::uintptr_t kRvaDtiUShellBase           = 0x502EA40U; // &uShellBase::DTI::Instance (verified at 0x14207E230)
constexpr std::uintptr_t kRvaDtiUHumanClaw           = 0x4F17A80U;
constexpr std::uintptr_t kRvaDtiUWeaponMain          = 0x5031BB0U;
constexpr std::uintptr_t kRvaDtiUWp10Insect           = 0x5031F50U;
constexpr std::uintptr_t kRvaPtrUMhCameraDtiName     = 0x502CCC8U; // PTR_s_uMhCamera ("uMhCamera")
constexpr std::uintptr_t kRvaFloatCmdRStickNeg      = 0x2E4FE70U; // -1.0f for keyboard left/up
constexpr std::uintptr_t kRvaFloatCmdRStickPos      = 0x2E4FE58U; // +1.0f for keyboard right/down
constexpr std::uintptr_t kRvaDataSceneModePriority = 0x33FC860U;
constexpr std::uintptr_t kRvaDataCombatRemoteAggro        = 0x2F127C4U;



} // namespace mhw_ally
