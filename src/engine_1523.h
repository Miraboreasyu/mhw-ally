#pragma once

// ============================================================================
//  Verified MHW:I 15.23 (ImageBase = 0x140000000) RVAs, Offsets & Typedefs
// ============================================================================

#include <cstddef>
#include <cstdint>

namespace mhw_ally {

// Globals
constexpr std::uintptr_t kRvaGlobalSEnemy            = 0x500CF40U; // sEnemy* (+0x38 uAiEm*[0x80])
constexpr std::uintptr_t kRvaGlobalSEventDemo        = 0x500DE70U; // sEventDemo* (+0x58 state >= 2 = cutscene/departure)
constexpr std::uintptr_t kRvaGlobalSTime = 0x5013830U;
constexpr std::uintptr_t kRvaGlobalSMhSound = 0x500E940U;
constexpr std::uintptr_t kRvaFnSTimeRebuildEffects = 0x1B81DA0U;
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

// Engine call targets (15.23)
constexpr std::uintptr_t kRvaFnUAnimal036Score           = 0x1BF2110U;
constexpr std::uintptr_t kRvaFnCSystemUnlock              = 0x0246100U; // void(void* cSystem)
constexpr std::uintptr_t kRvaFnCamInterpSetWpTable        = 0x136EB90U; // void(void* camInterpAt1380, void* ppWeaponCamSetting)
constexpr std::uintptr_t kRvaFnSPlayerAllocSlot          = 0x1B454F0U; // bool(sPlayer*, u64 id, u64 unk80, int memberIdx)
constexpr std::uintptr_t kRvaFnSPlayerGetAvailableIdx    = 0x1B417C0U; // u64(sPlayer*, int memberIdx, u32 session) (-1 if free)
constexpr std::uintptr_t kRvaFnSPlayerSubmitTickets      = 0x1B485B0U; // void(sPlayer*, u64 id, void* createInfo, int* outMask, void* unk)
constexpr std::uintptr_t kRvaFnSPlayerTicketsReady       = 0x1B42E40U; // bool(sPlayer*, u64 id)
constexpr std::uintptr_t kRvaFnSPlayerGetSlotCreateInfo  = 0x1B42300U; // void*(sPlayer*, u64 id)
constexpr std::uintptr_t kRvaFnSPlayerRegisterPlayer     = 0x1B45930U; // u64(sPlayer*, void* pl, u64 id)
constexpr std::uintptr_t kRvaFnSPlayerRemoveSlot         = 0x1B48C20U; // void(sPlayer*, u64 id)
constexpr std::uintptr_t kRvaFnSPlayerRebuildGlobalList  = 0x1B48D60U; // void(sPlayer*)
constexpr std::uintptr_t kRvaFnSPlayerSetPosRot          = 0x1C03AA0U; // void(void* pl, const float pos[3], const float quat[4])
constexpr std::uintptr_t kRvaFnMonsterStatCategory = 0x139F7D0U;
constexpr std::uintptr_t kRvaFnExtraQuestMonsterIds = 0x030F150U;
constexpr std::uintptr_t kRvaFnCUserDataCtor = 0x13447F0U;
constexpr std::uintptr_t kRvaFnEquipWorkCtor = 0x0B1B6F0U;
constexpr std::uintptr_t kRvaFnActiveEquipBoxIndex = 0x1354930U;
constexpr std::uintptr_t kRvaFnFillCreateInfoExtras = 0x19A81E0U;
constexpr std::uintptr_t kRvaHookTicketCreateInfoExtras = 0x1B48675U;
constexpr std::uintptr_t kRvaFnSetInitialSpawnTransform = 0x2044EE0U;
constexpr std::uintptr_t kRvaFnGetKinsectById = 0x197E690U;
constexpr std::uintptr_t kRvaFnCUserDataDtor = 0x1347680U;
constexpr std::uintptr_t kRvaFnItemGetPouchType = 0x1897610U;
constexpr std::uintptr_t kRvaFnSQuestStatTail            = 0x1B6DF30U; // void(void* sQuest) (tail helper for sQuest::inc*)

constexpr std::uintptr_t kRvaFnUPlayerAlloc              = 0x2032F20U; // void*(size_t size, u32 align)
constexpr std::uintptr_t kRvaFnUPlayerCtor               = 0x2031B40U; // void*(void* mem)
constexpr std::uintptr_t kRvaFnUPlayerWriteBackCreateInf = 0x2044960U; // void(void* pl, void* createInfo)
constexpr std::uintptr_t kRvaFnUPlayerPostCreateSetup    = 0x2041700U; // void(void* pl, u32 p2, bool p3)

constexpr std::uintptr_t kRvaFnSMhUnitAddBottom          = 0x2219070U; // void(sMhUnit*, int line, void* unit, u32 flags, u8 p5)
constexpr std::uintptr_t kRvaFnSMhUnitKill               = 0x2219370U; // bool(sMhUnit*, void* unit)
constexpr std::uintptr_t kRvaFnSMhRenderRemoveFilter     = 0x2279650U; // void(void* sRender, void* uFilter) (idempotent)

constexpr std::uintptr_t kRvaFnPlMasterAlloc             = 0x11933B0U; // void*(size_t size, u32 align)
constexpr std::uintptr_t kRvaFnPlMasterCtor              = 0x11927A0U; // void*(void* mem)
constexpr std::uintptr_t kRvaFnPlMasterSetPlayer         = 0x1189220U; // void(void* ctrl, void* pl)
constexpr std::uintptr_t kRvaFnPlMasterKillSubCam        = 0x1197130U; // void(void* plMaster, float dur)
constexpr std::uintptr_t kRvaFnPlBaseInit                = 0x11905A0U; // void(void* ctrl) (cHumanControllerPl::init)
constexpr std::uintptr_t kRvaFnPlMasterUpdateTimers      = 0x1190B90U; // void(void* ctrl)
constexpr std::uintptr_t kRvaFnPlMasterPostCmd           = 0x118E350U; // void(void* ctrl)
constexpr std::uintptr_t kRvaHookPlMasterCommandUpdate  = 0x118E3DBU;
constexpr std::uintptr_t kRvaFnPlMasterToggleSprint      = 0x11A9920U; // void(void* ctrl) (L3 toggle sprint -> cmd 0x87)
constexpr std::uintptr_t kRvaFnPlMasterUpdateSlingerAimFlags = 0x11A46A0U; // void(void* ctrl)
constexpr std::uintptr_t kRvaFnPlMasterToggleAim         = 0x11A9580U; // void(void* ctrl) (toggle slinger aim -> cmd 0x83)
constexpr std::uintptr_t kRvaFnPlMasterDashTurn          = 0x11A8750U; // void(void* ctrl) (dash/turn timer -> flag 0xBE)
constexpr std::uintptr_t kRvaFnPlMasterBaseEndFrame      = 0x118D4E0U; // void(void* ctrl) (uHuman::setSpecialFlag(pl, 0xcb))
constexpr std::uintptr_t kRvaFnCmdCtrlUpdate             = 0x1230BB0U; // void(void* cmdCtrl)
constexpr std::uintptr_t kRvaFnCmdQueryMark              = 0x122FD50U; // u8(void* cmdCtrl, u32 cmdId) (marks mCmds[7/9])
constexpr std::uintptr_t kRvaFnCmdQueryPeek              = 0x122FD90U; // u8(void* cmdCtrl, u32 cmdId) (read-only)
constexpr std::uintptr_t kRvaFnCmdIsBufferable           = 0x1230100U; // bool(void* cmdCtrl, u32 cmdId)
constexpr std::uintptr_t kRvaFnCmdSet83                  = 0x12301F0U; // void(void* cmdCtrl) (mCmds[0].mBit[4] |= 0x08)
constexpr std::uintptr_t kRvaFnCmdSet87                  = 0x1230210U; // void(void* cmdCtrl) (mCmds[0].mBit[4] |= 0x80)
constexpr std::uintptr_t kRvaFnActionCtrlDoAction        = 0x0269CE0U; // bool(cActionController*, ActionInfo*)
constexpr std::uintptr_t kRvaFnTransitionSyncCurrent     = 0x026BD00U; // void(void* transCtrl, void* actCtrl)
constexpr std::uintptr_t kRvaFnGetCurrentActionId        = 0x1BFF740U; // int32_t(void* pl, u32 layer)
constexpr std::uintptr_t kRvaFnGetCurrentActionSet       = 0x1BFF760U; // int32_t(void* pl, u32 layer)
constexpr std::uintptr_t kRvaFnUPlayerGetMotionInput2    = 0x1F620A0U; // void*(void* pl)
constexpr std::uintptr_t kRvaFnUPlayerGetWeaponType      = 0x1F627F0U; // int32_t(void* pl)
constexpr std::uintptr_t kRvaFnUPlayerGetActionCat       = 0x1F61F50U; // int32_t(void* pl, u32 layer)
constexpr std::uintptr_t kRvaFnUPlayerIsDead             = 0x1F631C0U; // u8(void* pl)
constexpr std::uintptr_t kRvaFnUPlayerSetHp              = 0x1F72AB0U; // void(void* pl, float hp)
constexpr std::uintptr_t kRvaFnUPlayerIsRiding           = 0x2039040U; // u8(void* pl)
constexpr std::uintptr_t kRvaFnSUserDataGetSave          = 0x1B8DBB0U; // void*(void* sUserData)
constexpr std::uintptr_t kRvaFnItemGetPouchCount         = 0x1896DF0U; // int32_t(u32 itemId, u32 mode)
constexpr std::uintptr_t kRvaFnItemIsInfinite            = 0x1897FE0U; // u8(u32 itemId)
constexpr std::uintptr_t kRvaFnPlMasterInitMashGacha     = 0x122E140U; // void(void* mashCtrlAt4B30)
constexpr std::uintptr_t kRvaFnUPlayerUpdateMaxHp        = 0x1F79CD0U; // void(void* pl)
constexpr std::uintptr_t kRvaFnWeaponGaugeUpdate         = 0x0AE7170U; // void(void* gaugeAtEEB8, float dt)
constexpr std::uintptr_t kRvaFnSlingerUpdateCap          = 0x1323CA0U; // void(void* cSlingerAmmoHolder)
constexpr std::uintptr_t kRvaFnStatusMgrSyncPrev         = 0x11CB000U; // void(void* mHumStatusManager)
constexpr std::uintptr_t kRvaFnStatusMgrTickProlonger    = 0x11CB010U; // void(void* mHumStatusManager)
constexpr std::uintptr_t kRvaFnStatusMgrClearAilments    = 0x11BF3D0U; // void(void* mHumStatusManager, u8 flag)
constexpr std::uintptr_t kRvaFnStatusMgrClearBlight      = 0x11BFF80U; // void(void* mHumStatusManager)
constexpr std::uintptr_t kRvaFnStatusMgrClearDebuff      = 0x11BFD50U; // void(void* mHumStatusManager, u8 flag)
constexpr std::uintptr_t kRvaFnStatusMgrGetDisplayAtk    = 0x11C0480U; // float(const void* mHumStatusManager)
constexpr std::uintptr_t kRvaFnStatusMgrGetDisplayElem   = 0x11C05C0U; // int32_t(const void* mHumStatusManager)
constexpr std::uintptr_t kRvaFnStatusMgrGetDisplayAff    = 0x11C0820U; // float(const void* mHumStatusManager)
constexpr std::uintptr_t kRvaFnStatusMgrGetTotalDef      = 0x11C0B40U; // float(const void* mHumStatusManager, u8 flag)
constexpr std::uintptr_t kRvaFnDmgCheckReset             = 0x12179F0U; // void(void* cpHmDamageCheck)
constexpr std::uintptr_t kRvaFnBowgunUpdateMagazine      = 0x214E1E0U; // void(void* uWpBowgun)
constexpr std::uintptr_t kRvaFnResourceAddRef           = 0x2216E40U;
constexpr std::uintptr_t kRvaFnResourceRelease          = 0x22174D0U;
constexpr std::uintptr_t kRvaFnPlMasterUpdateAimFade    = 0x11A6D50U;
constexpr std::uintptr_t kRvaFnPlCamCtrlIsAimView       = 0x129FBE0U;
constexpr std::uintptr_t kRvaFnStickShellListAdd        = 0x0CE1EF0U;
constexpr std::uintptr_t kRvaFnPlMasterVftPreMove        = 0x11A2860U; // cHumanControllerPlMaster preMove slot (vft[6])
constexpr std::uintptr_t kRvaFnPlMasterVftPostMove       = 0x119A390U; // cHumanControllerPlMaster postMove slot (vft[8])
constexpr std::uintptr_t kRvaFnStageSetCameraPhase = 0x1AB2D60U;
constexpr std::uintptr_t kRvaHookPlMasterPreMove = 0x11A2860U;
constexpr std::uintptr_t kRvaHookPlayerRespawn = 0x2035020U;
constexpr std::uintptr_t kRvaHookPlayerControllerCleanup = 0x11938D0U;
constexpr std::uintptr_t kRvaFnCopyHudNotification = 0x24B980U;
constexpr std::uintptr_t kRvaFnHudShowNotification = 0x1D94D30U;
constexpr std::uintptr_t kRvaFnCameraEventParticipant = 0x1B41F30U;
constexpr std::uintptr_t kRvaFnRespawnAudioEvent = 0x2300900U;
constexpr std::uintptr_t kRvaFnRespawnAudioTransition = 0x2300420U;
constexpr std::uintptr_t kRvaHookPlayerRenderFade = 0x11A2CE6U;
constexpr std::uintptr_t kRvaHookCopyHudNotification = 0x1AE55C2U;
constexpr std::uintptr_t kRvaHookReceiveHudNotification = 0x1AD4B70U;
constexpr std::uintptr_t kRvaHookHudEventCode = 0x1AE8130U;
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
constexpr std::uintptr_t kRvaFnCameraShakeConstruct = 0x289B70U;
constexpr std::uintptr_t kRvaFnCameraShakeDestroy = 0x289CD0U;
constexpr std::uintptr_t kRvaFnCameraShakeClear = 0x28A610U;
constexpr std::uintptr_t kRvaFnCameraShakeSelect = 0x28A2A0U;
constexpr std::uintptr_t kRvaFnFindCompanion = 0x1B32E40U;
constexpr std::uintptr_t kRvaFnCameraEventCompanion = 0x1B39640U;
constexpr std::uintptr_t kRvaFnCameraEventOtherCompanions = 0x1B39770U;
constexpr std::uintptr_t kRvaHookCameraShakeAdd = 0x289D40U;
constexpr std::uintptr_t kRvaHookCameraShakeSelect = 0x1AC4582U;
constexpr std::uintptr_t kRvaHookCurrentCompanion = 0x1B32580U;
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
constexpr std::uintptr_t kRvaHookWideRangeControllerDelivery = 0x11A2660U;
constexpr std::uintptr_t kRvaHookWideRangeNativeTarget = 0x11A27B2U;
constexpr std::size_t kOffPlMasterPendingWideRangeItem = 0x4FBCU;
constexpr std::uintptr_t kRvaHookResolvePlayerSpawnPosition = 0x20456D2U;
constexpr std::uintptr_t kRvaHookInterpolationInstantOutput = 0x1F7E7D0U;
constexpr std::uintptr_t kRvaHookInterpolationDirectOutput = 0x1F7E81CU;
constexpr std::uintptr_t kRvaHookInterpolationStartOutput = 0x1F7E874U;
constexpr std::uintptr_t kRvaHookInterpolationDirty = 0x1F7E83EU;
constexpr std::uintptr_t kRvaHookInterpolationCameraMatrix = 0x1F7E061U;
constexpr std::uintptr_t kRvaHookInterpolationStopOutput = 0x1F7E61DU;
constexpr std::uintptr_t kRvaHookInterpolationActiveCheck = 0x1F7E5EAU;
constexpr std::uintptr_t kRvaHookHudMessage = 0x1FB7D30U;
constexpr std::uintptr_t kRvaHookHudTutorialMessage = 0x1E60A90U;
constexpr std::uintptr_t kRvaHookHudTutorialPartsMessage = 0x1E61FD0U;
constexpr std::uintptr_t kRvaHookScheduleHudOperation = 0x1AE7490U;
constexpr std::uintptr_t kRvaFnApplyHudOperation = 0x1AD5640U;
constexpr std::uintptr_t kRvaHookHudClose = 0x1AE5700U;
constexpr std::uintptr_t kRvaHookHudCharacterModel = 0x1D5C8E0U;
constexpr std::uintptr_t kRvaHookHudSelectWindowTick = 0x1D8EA10U;
constexpr std::uintptr_t kRvaHookHudSelectWindowLoad = 0x1D8EFF0U;
constexpr std::uintptr_t kRvaHookHudSelectWindowQueue = 0x1D8EE40U;
constexpr std::uintptr_t kRvaHookHudSelectWindowCleanup = 0x1D8DD10U;
constexpr std::uintptr_t kRvaHookHudSelectWindowCleanupFade = 0x1D8DD67U;
constexpr std::uintptr_t kRvaHookHudSelectWindowStartFade = 0x1D8EBD5U;
constexpr std::uintptr_t kRvaHookHudSelectWindowEndFade = 0x1D8EC17U;
constexpr std::uintptr_t kRvaHookHudPhotoSetup = 0x572C40U;
constexpr std::uintptr_t kRvaHookHudCustomizeSetup = 0xABD290U;
constexpr std::uintptr_t kRvaHookHudTalkChoiceSetup = 0xABE120U;
constexpr std::uintptr_t kRvaHookHudLoginBonusSetup = 0x10AB870U;
constexpr std::uintptr_t kRvaHookHudStartMenuIconSetup = 0x10AD460U;
constexpr std::uintptr_t kRvaHookHudQuestInfoSetup = 0x1E43B70U;
constexpr std::uintptr_t kRvaHookHudItemBaseSetup = 0x1E27140U;
constexpr std::uintptr_t kRvaHookHudQuestInfoTick = 0x1E447C0U;
constexpr std::uintptr_t kRvaHookPlayerSourceLatch = 0x2042D4BU;
constexpr std::uintptr_t kRvaHookPlayerDeath = 0x2037AC0U;
constexpr std::uintptr_t kRvaHookPlayerCameraLens = 0x129F800U;
constexpr std::uintptr_t kRvaHookStagePhaseOwner = 0x1768685U;
constexpr std::uintptr_t kRvaHookTravelTimeEffectReset = 0x17AB30BU;
constexpr std::uintptr_t kRvaHookTravelRenderFade = 0x17639A2U;
constexpr std::uintptr_t kRvaHookPlayerCameraFadeRequest = 0x1AC3A10U;
constexpr std::uintptr_t kRvaHookPlayerCameraRestoreRequest = 0x1AC51E0U;
constexpr std::uintptr_t kRvaHookHudIconBarterTick = 0x56F830U;
constexpr std::uintptr_t kRvaHookHudPhotoInput = 0x573530U;
constexpr std::uintptr_t kRvaHookHudItemBaseTick = 0x1E27690U;
constexpr std::uintptr_t kRvaHookHudTutorialTick = 0x1E60700U;
constexpr std::uintptr_t kRvaHookHudTutorialPartsTick = 0x1E61EF0U;
constexpr std::uintptr_t kRvaHookHudVoiceChatTick = 0x1E62730U;
constexpr std::uintptr_t kRvaHookHudRadarTick = 0x1E50270U;
constexpr std::uintptr_t kRvaHookHudPopIconTick = 0x1E3B1A0U;
constexpr std::uintptr_t kRvaHookHudTargetCameraShow = 0x1E5DD40U;
constexpr std::uintptr_t kRvaHookHudTargetCameraUpdate = 0x1E5DE50U;
constexpr std::uintptr_t kRvaHookHudTargetCameraActivate = 0x1E5EA50U;
constexpr std::uintptr_t kRvaHookHudTargetCameraSetup = 0x1E5EB20U;
constexpr std::uintptr_t kRvaHookHudTutorialInput = 0x1E5F7C0U;
constexpr std::uintptr_t kRvaHookPlayerControllerInit = 0x11A11C0U;
constexpr std::uintptr_t kRvaHookPlayerInitTimeEffects = 0x11A148AU;
constexpr std::uintptr_t kRvaHookPlayerInitSoundOutput = 0x2037E3CU;
constexpr std::uintptr_t kRvaFnActorBgm = 0x1B977A0U;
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
constexpr std::uintptr_t kRvaHookPlMasterPostMove        = 0x119A390U;
constexpr std::uintptr_t kRvaFnPlMasterVftEndFrame       = 0x1196A80U; // cHumanControllerPlMaster endFrame slot (vft[9])
constexpr std::uintptr_t kRvaHookPlMasterEventMove       = 0x1196A80U;
constexpr std::uintptr_t kRvaHookUPlayerEventMove        = 0x20388D0U;
constexpr std::uintptr_t kRvaHookEventRenderPosition    = 0x1196CAEU;
constexpr std::uintptr_t kRvaHookEventRenderReload      = 0x1196CFFU;
constexpr std::uintptr_t kRvaFnPlMasterVftOnActionStart  = 0x11959A0U; // cHumanControllerPlMaster onActionStart slot (vft[10])
constexpr std::uintptr_t kRvaFnPlMasterVftOnActionEnd    = 0x1195F40U; // cHumanControllerPlMaster onActionEnd slot (vft[11])

constexpr std::uintptr_t kRvaFnCollCreateNodeFromIdx     = 0x12DE0F0U; // void(void* cpObjColl, u32 grp, u32 idx, u8 en, u8 p5)
constexpr std::uintptr_t kRvaFnUHumanIsCrouchHurtbox     = 0x1F5B000U; // u8(void* pl, int32_t layer)
constexpr std::uintptr_t kRvaFnUHumanSetSpecialFlag      = 0x1F604B0U; // void(void* pl, u32 flagId) (bit 0 = local PlMaster sim!)
constexpr std::uintptr_t kRvaFnSlingerSetAmmo            = 0x1322F20U; // void(cSlingerAmmoHolder*, u32 ammoId, u32 count, u8 uiFlag)
constexpr std::uintptr_t kRvaFnSlingerClearAmmo          = 0x1323200U; // void(cSlingerAmmoHolder*)
constexpr std::uintptr_t kRvaFnUEnemyIsDead              = 0x1CB94F0U; // bool(void* enemy)
constexpr std::uintptr_t kRvaFnScopeMouseWheel = 0x0488890U;
constexpr std::uintptr_t kRvaFnHitInfoSource = 0x12DBE50U;
constexpr std::uintptr_t kRvaFnSendMonsterHitReaction = 0x1CC9450U;
constexpr std::uintptr_t kRvaFnFloatShellGrantEffect = 0x0AEDB00U;
constexpr std::uintptr_t kRvaFnWideRangeItemPrompt = 0x1A52450U;
constexpr std::uintptr_t kRvaFnWideRangeItemResult = 0x1A55880U;
constexpr std::uintptr_t kRvaFnGuiTransitionOpen = 0x1FB7CF0U;
constexpr std::uintptr_t kRvaFnGuiTransitionDefault = 0x177EEE0U;
constexpr std::uintptr_t kRvaFnGuiTransitionAlternate = 0x177F090U;
constexpr std::uintptr_t kRvaFnSiegeAreaCommit = 0x1B465B0U;
constexpr std::uintptr_t kRvaFnActorCameraGeometry = 0x1F9D6F0U;
constexpr std::uintptr_t kRvaFnActorCompanionFlag = 0x1B34540U;
constexpr std::uintptr_t kRvaFnUEnemyWasCreatedByMe      = 0x1CBB480U; // bool(void* enemy)

constexpr std::uintptr_t kRvaFnPlMasterGetActiveMantle   = 0x118F7D0U; // int32_t(void* ctrl)
constexpr std::uintptr_t kRvaFnPlMasterSlingerPouchSync  = 0x11A8980U; // void(void* ctrl)
constexpr std::uintptr_t kRvaFnUPlayerIsMounted          = 0x1F5AE50U; // u8(void* pl, u32 p2)
constexpr std::uintptr_t kRvaFnUPlayerIsStunned1         = 0x1F5ADD0U; // u8(void* pl, u32 p2)
constexpr std::uintptr_t kRvaFnUPlayerIsStunned2         = 0x1F5AF10U; // u8(void* pl, u32 p2)
constexpr std::uintptr_t kRvaFnUPlayerIsBoundOrMounted   = 0x1F5ACB0U; // u8(void* pl, u32 p2)
constexpr std::uintptr_t kRvaFnUPlayerCanAutoSheathe     = 0x20394D0U; // u8(void* pl)
constexpr std::uintptr_t kRvaFnGetCurrentActionFlags     = 0x1BFF6F0U; // void*(void* unit, u32 layer)
constexpr std::uintptr_t kRvaFnCmdIsAllowedA             = 0x1230000U; // u8(void* cmdCtrl, u32 cmdId)
constexpr std::uintptr_t kRvaFnDmgCheckReduceStun        = 0x121C880U; // void(void* dmgCheck, float amount)
constexpr std::uintptr_t kRvaFnUserDataGetPouchSize      = 0x1355A80U; // u32(void* save, int32_t pouchType)
constexpr std::uintptr_t kRvaFnUserDataGetPouchSlot      = 0x13558E0U; // void*(void* save, int32_t pouchType, u32 idx)

constexpr std::uintptr_t kRvaFnStamMgrGetRuntimeMax      = 0x0F246E0U; // float(void* stamMgr) (returns stamMgr+0x74)
constexpr std::uintptr_t kRvaFnPlMasterTransFilter       = 0x1196260U; // PlMaster transition filter callback (Snowman/Mud/Web + cmd 0x83 gates)
constexpr std::uintptr_t kRvaFnStamMgrGetCap             = 0x12FDAF0U; // float(void* stamMgr) (Fatalis/base max stamina cap)
constexpr std::uintptr_t kRvaFnStamMgrResetHunger        = 0x12FDDF0U; // void(void* stamMgr, float ratio, u8 force)
constexpr std::uintptr_t kRvaFnStamMgrSetStamina         = 0x12FDE10U; // void(void* stamMgr, float stamina)
constexpr std::uintptr_t kRvaFnStamMgrSetMaxStamina      = 0x12FDE30U; // void(void* stamMgr, float maxStam)
constexpr std::uintptr_t kRvaFnLifeRideGetRider          = 0x1680200U; // void*(void* lifeRideMgr) (current live rider uPlayer*)
constexpr std::uintptr_t kRvaFnLifeRideAttach            = 0x16B2C40U; // void(void* lifeRideMgr, void* pl) (local Wingdrake hitch without packet)
constexpr std::uintptr_t kRvaFnCanSprintCancel           = 0x1782460U; // u8(void* pl, void* cmdCtrl) (PlMaster::preMove L476 sprint-cancel check)
constexpr std::uintptr_t kRvaFnItemGetMaxStack           = 0x18974D0U; // int32_t(u32 itemId) (rItemData carry maxStack, 0 if invalid)
constexpr std::uintptr_t kRvaFnInteractionHint = 0x1AE5300U;
constexpr std::uintptr_t kRvaFnActBtnAssignEntry = 0x1A42040U;
constexpr std::uintptr_t kRvaFnActBtnUpdatePrompt = 0x0CE47F0U;
constexpr std::uintptr_t kRvaFnPadClearFrame = 0x18D7B60U;
constexpr std::uintptr_t kRvaFnPadCopyFrame = 0x18D7C40U;
constexpr std::uintptr_t kRvaFnPadUpdateBindings = 0x1B16B80U;
constexpr std::uintptr_t kRvaFnPadBlendInput = 0x1B17080U;
constexpr std::uintptr_t kRvaFnPadUpdateRepeat = 0x1B172F0U;
constexpr std::uintptr_t kRvaFnSMhPadIsActionTrig = 0x1B16860U;
constexpr std::uintptr_t kRvaFnSMhKbIsActionTrig = 0x0485D40U;
constexpr std::uintptr_t kRvaFnSMhMouseIsActionTrig = 0x0489550U;
constexpr std::uintptr_t kRvaFnUPlayerGetSkillParamI32   = 0x1922190U; // int32_t(void* pl, u32 skillId, u32 paramIdx, u8 p4)
constexpr std::uintptr_t kRvaFnWideRangeCheckArea        = 0x19A3220U; // u8(int32_t areaA, int32_t areaB, u8 sameAreaReq)
constexpr std::uintptr_t kRvaFnWideRangeCheckFlag        = 0x19A3290U; // u8(void* caster, void* target, u32 flagId)
constexpr std::uintptr_t kRvaFnGetDefaultBaseHp          = 0x19A57A0U; // float() (100.0f base max HP)
constexpr std::uintptr_t kRvaFnGetDefaultBaseStamina     = 0x19A57B0U; // float() (100.0f base max stamina)
constexpr std::uintptr_t kRvaFnWideRangeGetParam         = 0x19A7570U; // void(void* caster, u32 itemId, float* outRadius, float* outMult)
constexpr std::uintptr_t kRvaFnSPlayerMarkSlotReset      = 0x1B40B40U; // void(void* sPlayer, void* pl) (sets sPlayer slot +0x3B8 = 1)
constexpr std::uintptr_t kRvaFnSQuestIsPreservingStam    = 0x1B59C70U; // u8(void* sQuest)
constexpr std::uintptr_t kRvaFnUAiEmHasInitParent        = 0x1BA5480U; // u8(void* uAiEm)
constexpr std::uintptr_t kRvaFnUAiEmGetParent            = 0x1BAD520U; // void*(void* uAiEm)
constexpr std::uintptr_t kRvaFnUAiEmIsLargeMonster       = 0x1BAE4E0U; // u8(void* uAiEm)
constexpr std::uintptr_t kRvaFnSetCharMdlFlagBit         = 0x1BFF450U; // void(void* pl, u32 bit) (uCharacterModel +0x6158 bit & callback)
constexpr std::uintptr_t kRvaFnMonsterGetId              = 0x1CB4FB0U; // int32_t(void* enemy)
constexpr std::uintptr_t kRvaFnUPlayerLoadSlingerMdl     = 0x1F57EC0U; // void(void* pl, const SlingerMdlArg* arg) (load 3D pod model/VFX & arm constraint)
constexpr std::uintptr_t kRvaFnUPlayerHideSlingerArm     = 0x1F5B8F0U; // void(void* pl) (pl+0xE16E = 0)
constexpr std::uintptr_t kRvaFnUPlayerShowSlingerArm     = 0x1F6F490U; // void(void* pl) (pl+0xE16E = 1)
constexpr std::uintptr_t kRvaFnUPlayerSetBaseMaxHp       = 0x1F72570U; // void(void* pl, float baseMaxHp)
constexpr std::uintptr_t kRvaFnUPlayerSetHpRatio         = 0x1F72AD0U; // void(void* pl, float ratio)
constexpr std::uintptr_t kRvaFnUPlayerResetWpSubState    = 0x1F72E70U; // void(void* pl, u32 p2, u32 p3, u8 p4) (PlMaster::onChangeWeapon reset +0xECB0..ECB8)
constexpr std::uintptr_t kRvaFnUPlayerUseHealingItem     = 0x1F75920U; // u8(void* pl, u32 itemId, int32_t casterIdx, float mult, u8* outWideEligible)
constexpr std::uintptr_t kRvaFnUPlayerGetIndexInSession  = 0x2038C30U; // int32_t(void* pl, u32 sessionMask)
constexpr std::uintptr_t kRvaFnUPlayerRefreshQuestMotion = 0x2039730U; // void(void* pl)
constexpr std::uintptr_t kRvaFnUPlayerRefreshAreaFlags   = 0x2045E10U; // void(void* pl)
constexpr std::uintptr_t kRvaFnMtDefaultAllocatorGet     = 0x216F3F0U; // void*(const void* dti)
constexpr std::uintptr_t kRvaFnCompMgrFind                    = 0x2227D10U; // void*(void* compMgr, const void* dti, std::uint32_t idx) (cComponentManager::find)
constexpr std::uintptr_t kRvaFnHealthMgrGetMaxHp              = 0x1216920U; // float(void* healthMgr) (cpHealthManager::GetMaxHP)
constexpr std::uintptr_t kRvaFnHudItemWinRefreshItems         = 0x1E2E620U; // void(void* itemWin) (uGUIHudItemWindow::refreshItems)
constexpr std::uintptr_t kRvaFnHudItemWinRefreshAmmo          = 0x1E2EE10U; // void(void* itemWin) (uGUIHudItemWindow::refreshAmmo)
constexpr std::uintptr_t kRvaFnHudItemWinRebuildAmmoRows      = 0x1E2CDE0U;
constexpr std::uintptr_t kRvaFnPlMasterSetBallistaAmmo        = 0x1194740U;
constexpr std::uintptr_t kRvaFnCUnitRefAssign            = 0x2229160U; // void(void* csMgr, void* unit, void* refSlot)
constexpr std::uintptr_t kRvaFnCUnitRefGetMgr            = 0x2229230U; // void*()
constexpr std::uintptr_t kRvaFnHornCheckInRange          = 0x2128B40U; // u8(const void* hornWp, const void* targetPos, int32_t targetArea, u8 sameAreaReq)
constexpr std::uintptr_t kRvaFnHornApplySong             = 0x0AEDCE0U; // void(void* musicCtrl, int32_t songId, int32_t maestroLv, u8 isRemote, const void* caster12600, u32 horn9FC)
constexpr std::uintptr_t kRvaFnHornCanShowSongToast      = 0x0AEEAD0U; // u8(const void* musicCtrl, int32_t songId)
constexpr std::uintptr_t kRvaFnHornShowSongToast         = 0x19A2DC0U; // void(void* player, int32_t songId)

// v0.4.0 Engine call targets (P0.1/P0.2/P0.3/P0.4/P0.5/P1.2/P1.4/P2.1 — all verified in mhw.db & text_1523.bin)
constexpr std::uintptr_t kRvaFnActionCtrlGetCurAction    = 0x026A420U; // void*(cActionController*)
constexpr std::uintptr_t kRvaFnActionCtrlGetCurTime      = 0x026A490U; // float(cActionController*)
constexpr std::uintptr_t kRvaFnSafiComputeSetSkillId     = 0x0B1BF70U; // u32(const cEquipWork*)
constexpr std::uintptr_t kRvaFnKitchenGetDefBonus        = 0x0CD43F0U; // i32(const cPlKitchenEffect*)
constexpr std::uintptr_t kRvaFnKitchenGetAtkBonus        = 0x0CD4410U; // i32(const cPlKitchenEffect*)
constexpr std::uintptr_t kRvaFnKitchenGetElemResBonus    = 0x0CD4440U; // i32(const cPlKitchenEffect*)
constexpr std::uintptr_t kRvaFnKitchenGetHpBonus         = 0x0CD4460U; // i32(const cPlKitchenEffect*)
constexpr std::uintptr_t kRvaFnKitchenGetStamBonus       = 0x0CD4480U; // i32(const cPlKitchenEffect*)
constexpr std::uintptr_t kRvaFnPlMasterGetMantleMaxTime  = 0x118F7F0U; // float(PlMaster*, i32 mantleId)
constexpr std::uintptr_t kRvaFnCreateInfoCopyFrom        = 0x12576C0U; // void*(cPlayerCreateInfo* dst, const cPlayerCreateInfo* src)
constexpr std::uintptr_t kRvaFnAimRaySetPrimary          = 0x1320760U; // void(void* aimRay, const void* rangeParam, u32 mode, u8 en)
constexpr std::uintptr_t kRvaFnAimRaySetSecondary        = 0x1320780U; // void(void* aimRay, const void* rangeParam, u32 mode, u8 en)
constexpr std::uintptr_t kRvaFnAimRaySetTargetHint       = 0x13207A0U; // u8(void* aimRay, const float* hitPos3, u8 isMonster)
constexpr std::uintptr_t kRvaFnAimRayUpdate              = 0x1320960U; // void(void* aimRay, float dt)
constexpr std::uintptr_t kRvaFnSlingerGetKind            = 0x13233F0U; // i32(cSlingerAmmoHolder*, u32 idx) (0x14/0x15/0x17 = net/rod/bbq)
constexpr std::uintptr_t kRvaFnLayeredArmorGetEntry      = 0x1672160U; // const void*(u32 layeredId) (cLayeredArmorGroup*; +0x18[slot] -> +0x1E u16 modelId)
constexpr std::uintptr_t kRvaFnMantleIsPlus              = 0x1672C20U; // u8(i32 mantleId)
constexpr std::uintptr_t kRvaFnUPlayerIsClawAim          = 0x1782590U; // u8(uPlayer*)
constexpr std::uintptr_t kRvaFnItemMakeGetEntry          = 0x18973E0U; // const void*(u32 recipeIdx) (cItemMake*)
constexpr std::uintptr_t kRvaFnItemMakeGetCount          = 0x1897400U; // u32()
constexpr std::uintptr_t kRvaFnBowCoatingIdxToItemId     = 0x1980190U; // u32(i32 idx) (0..5 -> 0xAD..0xB4)
constexpr std::uintptr_t kRvaFnBowCoatingItemIdToIdx     = 0x19801F0U; // i32(u32 itemId)
constexpr std::uintptr_t kRvaFnCreateInfoCtor            = 0x199FA20U; // void*(cPlayerCreateInfo*)
constexpr std::uintptr_t kRvaFnQuantizeAngle             = 0x19A0410U; // u32(float deg)
constexpr std::uintptr_t kRvaFnDequantizeAngle           = 0x19A0450U; // float(u32 idx)
constexpr std::uintptr_t kRvaFnSessionToCampSlot         = 0x19A3730U; // i32(i32 memberIdx)
constexpr std::uintptr_t kRvaFnAreaGetCampSpawn          = 0x1AC0AF0U; // void*(sMhArea*, u32 campIdx) (sArea + 0xAA70 + idx * 0x110)
constexpr std::uintptr_t kRvaFnAreaGetRespawnTransform   = 0x1AC18B0U;
constexpr std::uintptr_t kRvaFnSWwiseBgmOnRespawn         = 0x1B976F0U;
constexpr std::uintptr_t kRvaFnSPlayerClearKitchenEffect = 0x1B415E0U; // void(sPlayer*, u64 steamId)
constexpr std::uintptr_t kRvaFnSPlayerGetKitchenEffect   = 0x1B41F50U; // void*(sPlayer*, u64 steamId) (&slot->mKitchenEffect)
constexpr std::uintptr_t kRvaFnSPlayerApplyKitchenEffect = 0x1B45350U; // void(sPlayer*, uPlayer*)
constexpr std::uintptr_t kRvaFnUAiEmGetTarget            = 0x1BAE000U; // void*(uAiEm*) (current cUnit* target)
constexpr std::uintptr_t kRvaFnUAiEmIsInCombat           = 0x1BAE5D0U; // u8(uAiEm*)
constexpr std::uintptr_t kRvaFnUEnemyIsConditionActive   = 0x1CB9250U; // u8(uEnemy*, i32 condId)
constexpr std::uintptr_t kRvaFnCampIsUnlocked            = 0x1D18820U; // u8(uCamp*) (*(i32*)(camp + 0xC2C) == 2)
constexpr std::uintptr_t kRvaFnUPlayerGetBaseMaxHp       = 0x1F62060U; // float(uPlayer*) (*(float*)(pl + 0x7628))
constexpr std::uintptr_t kRvaFnUPlayerIsRangedSlingerAim = 0x1F636E0U; // u8(uPlayer*)
constexpr std::uintptr_t kRvaFnUPlayerGetAimMode         = 0x2036020U; // i32(uPlayer*)
constexpr std::uintptr_t kRvaFnWeaponGetSharpnessLevel   = 0x2117110U; // u32(uWeaponMain*) (0=Red..6=Purple)
constexpr std::uintptr_t kRvaFnWeaponGetSharpnessMax     = 0x2117380U; // i32(uWeaponMain*)
constexpr std::uintptr_t kRvaFnBowIsCoatingAllowed       = 0x21441D0U; // u8(uWp11*, u32 idx)
constexpr std::uintptr_t kRvaFnBowgunHasSpecialAmmo      = 0x214B8F0U; // u8(uWpGun*)
constexpr std::uintptr_t kRvaFnBowgunIsAmmoSupported     = 0x214DF80U; // u8(uWpGun*, u32 idx)
constexpr std::uintptr_t kRvaFnBowgunSetSpecialAmmo      = 0x214EC40U; // void(uWpGun*, u8 en)
constexpr std::uintptr_t kRvaFnVecToYawRad               = 0x2178220U; // float(const float* vec3) (atan2f(x, z))
constexpr std::uintptr_t kRvaFnUModelGetMotion           = 0x22361B0U; // void*(uModel*, u32 layer) (nAnimation::Motion*)

// v0.4.1 Engine call targets (st504 Bugs 2/3/4 -- all verified exact starts in mhw.db & text_1523.bin)
constexpr std::uintptr_t kRvaFnPlSkillCtrlRebuild        = 0x12F82B0U; // void(void* skillCtrl, const void* equipBuf0x2F4) (cpPlSkillController::buildSkills)
constexpr std::uintptr_t kRvaFnSkillEquipSlotCtor        = 0x13A0120U; // void*(void* slot0x54) (POD ctor for 1 of 9 slots in 0x2F4 equipBuf; no dtor)
constexpr std::uintptr_t kRvaFnUPlayerBuildSkillEquip    = 0x19A7450U; // void(const void* pl, void* outEquipBuf0x2F4) (extracts 9x0x54 slots from mCreateInfo)
constexpr std::uintptr_t kRvaFnGetCurrentAction          = 0x1BFF720U; // const ActionInfoPod*(void* unit, u32 layer) (uCharacterModel::getCurrentAction)
constexpr std::uintptr_t kRvaFnUPlayerGetMotionInput     = 0x1F62080U; // void*(void* pl) (layer 0 nTimelineParam::PlMotionInput*)
constexpr std::uintptr_t kRvaFnUPlayerGetAimTargetPos    = 0x1F62510U; // const float*(const void* pl) (active aim target slot: 0x7D70..0x7DA0 or 0x7D40)
constexpr std::uintptr_t kRvaFnSMhUnitGetGroup           = 0x221A960U; // void*(void* sUnit, u32 groupIdx) (group 0x22: +0x08 u32 count, +0x18 void** units)
constexpr std::uintptr_t kRvaFnSMhUnitNewUnit            = 0x0A7E980U; // void*(void* sUnit, const void* dti)
constexpr std::uintptr_t kRvaFnPlCamCtrlGetHubIdx        = 0x129F7C0U; // int8_t(void* camCtrl, uint8_t flag)
constexpr std::uintptr_t kRvaFnPlCamCtrlMove             = 0x12A0530U; // void(void* camCtrl)
constexpr std::uintptr_t kRvaFnPlFilterEvtCtrlMove       = 0x12BA6A0U; // void(void* filterEvtCtrl)
constexpr std::uintptr_t kRvaFnPlFilterEvtCtrlMark       = 0x12B90C0U;
constexpr std::uintptr_t kRvaFnPlMasterProduceFilterEvt  = 0x11A9AB0U;
constexpr std::uintptr_t kRvaFnPlCameraEventUpdate       = 0x0585C20U;
constexpr std::uintptr_t kRvaFnPlMasterEndCameraEvent    = 0x1195880U;
constexpr std::uintptr_t kRvaFnEmSetCameraEventFlag      = 0x04C62A0U;
constexpr std::uintptr_t kRvaFnCombatSlotHasGauge        = 0x1681880U; // u8(void* slot)
constexpr std::uintptr_t kRvaFnCombatMgrCheckDisengage  = 0x1681930U; // u8(void* cm, int32_t idx)
constexpr std::uintptr_t kRvaFnCombatSlotCheckReacquire = 0x16819F0U; // u8(void* slot)
constexpr std::uintptr_t kRvaFnCombatMgrClearAggro      = 0x1681DD0U; // void(void* cm, int32_t idx)
constexpr std::uintptr_t kRvaFnCombatMgrRearm           = 0x1681E50U; // void(void* cm, int32_t idx)
constexpr std::uintptr_t kRvaFnCombatMgrBoostTimer      = 0x1681E80U; // void(void* cm, int32_t idx)
constexpr std::uintptr_t kRvaFnSMhNetworkIsOnline       = 0x1B02720U; // u8(void* sNet, uint32_t session)
constexpr std::uintptr_t kRvaFnPlCamCtrlInit             = 0x12A8A90U; // void(void* camCtrl, void* plMaster, void* uPlayer, void* uMhCam, void* cmdCtrl)
constexpr std::uintptr_t kRvaFnCamInterpInitRes          = 0x136EBD0U; // void(void* camInterpAt1380)
constexpr std::uintptr_t kRvaFnCamInterpUpdate           = 0x136ECF0U; // void(void* camInterpAt1380, uint8_t isInit)
constexpr std::uintptr_t kRvaFnUPlayerAttachCamera       = 0x1F725A0U; // void(void* uPlayer, void* uMhCam)
constexpr std::uintptr_t kRvaFnUMhCamApplyViewPreset     = 0x1FA0FE0U; // void(void* uMhCam, uint32_t presetIdx)

// Hook sites (153 total, 131 Trampoline and 22 DirectReplace)
// MoveLine 0x16 cUnit::draw (vft+0x60)
constexpr std::uintptr_t kRvaHookUNewDofFilterDraw        = 0x24233B0U; // void(void* fUnit, void* drawCtx) (draws vignette CBVignetting + DOF)
constexpr std::uintptr_t kRvaHookURadialBlurFilterDraw    = 0x2481900U; // void(void* fUnit, void* drawCtx)
constexpr std::uintptr_t kRvaHookUDepthColorFilterDraw    = 0x1C27A40U; // void(void* fUnit, void* drawCtx)

constexpr std::uintptr_t kRvaHookSCameraSetActiveCamRaw       = 0x0245CE0U; // void(void* sCam, int32_t vpIdx, void* cam)
constexpr std::uintptr_t kRvaHookSMhCameraBlendToCam          = 0x1AC3840U; // void(void* sMhCam, void* targetCam, const void* blendParam)
constexpr std::uintptr_t kRvaHookSMhCameraReturnToMain        = 0x1AC38D0U; // void(void* sMhCam, const void* blendParam)
constexpr std::uintptr_t kRvaHookSMhCameraReturnToMain2       = 0x1AC4CE0U; // void(void* sMhCam, const void* blendParam)
constexpr std::uintptr_t kRvaHookSMhCameraReturnToMainInstant = 0x1AC4DD0U; // void(void* sMhCam)
constexpr std::uintptr_t kRvaHookSWwiseBgmManagerMove         = 0x1B96DA0U; // void(void* sWwiseBgmMgr) (vtable-only)
constexpr std::uintptr_t kRvaHookSWwiseSpacialDataMove        = 0x1B9DF60U; // void(void* sWwiseSpacial)
constexpr std::uintptr_t kRvaHookUGuiHudSlingerApplyMsg       = 0x1E5AE00U; // void(void* gui, void* slingerHolder, int32_t mode)
constexpr std::uintptr_t kRvaHookCCamShakeMgrUpdate       = 0x028A300U; // void(void* shakeMgr)
constexpr std::uintptr_t kRvaHookSCameraWorldToScreen     = 0x13A5AD0U; // void*(void* outXY, const float* worldPos, int32_t viewportIdx)
constexpr std::uintptr_t kRvaHookSMhGuiHidePopIcon        = 0x1AD94B0U; // void(void* sGui) (DirectReplace)
constexpr std::uintptr_t kRvaHookSMhGuiShowPopIcon        = 0x1AE9260U; // void(void* sGui, void* popParam)
constexpr std::uintptr_t kRvaHookSMhWwiseUpdateListener   = 0x1B20A10U; // void(void* sMhWwiseMgr)
constexpr std::uintptr_t kRvaHookUMhGuiMove                   = 0x1FB6A70U; // void(void*) (uMhGUI::move)
constexpr std::uintptr_t kRvaHookUMhGuiMoveAfter              = 0x1FB72D0U; // void(void*) (uMhGUI::moveAfter)
constexpr std::uintptr_t kRvaHookSMhGuiProcessRadialItem      = 0x1AEA0F0U; // void(void*) (sMhGUI::processRadialItem)
constexpr std::uintptr_t kRvaHookSMhGuiUpdateItemBar          = 0x1AE99C0U; // void(void*) (sMhGUI::updateItemBar)
constexpr std::uintptr_t kRvaHookStatusSideBarLoadStartMenu   = 0x1EE7AB0U; // void(void* uGUIStatusSideBar)
constexpr std::uintptr_t kRvaHookStatusSideBarRefresh         = 0x1EEBB20U; // void(void* uGUIStatusSideBar)

constexpr std::uintptr_t kRvaHookSQuestInc170F8 = 0x1B4D4D0U;
constexpr std::uintptr_t kRvaHookSQuestInc170F4 = 0x1B4D6D0U;
constexpr std::uintptr_t kRvaHookSQuestInc170F0 = 0x1B4D6F0U;
constexpr std::uintptr_t kRvaHookSQuestInc170FC = 0x1B4D710U;
constexpr std::uintptr_t kRvaHookSQuestInc170EC = 0x1B4D790U;
constexpr std::uintptr_t kRvaHookSQuestInc17100 = 0x1B4D7B0U;
constexpr std::uintptr_t kRvaHookSQuestInc170DC = 0x1B4D8E0U;
constexpr std::uintptr_t kRvaHookSQuestInc170E8 = 0x1B4D900U;
constexpr std::uintptr_t kRvaHookSQuestInc17128 = 0x1B4D760U;
constexpr std::uintptr_t kRvaHookSQuestInc17108 = 0x1B4D890U;
constexpr std::uintptr_t kRvaHookSQuestAddElapsed = 0x1B4D490U;
constexpr std::uintptr_t kRvaHookSQuestInc170B0 = 0x1B4D730U;
constexpr std::uintptr_t kRvaHookSQuestPublishStats = 0x1B6DF30U;
constexpr std::uintptr_t kRvaHookSQuestMonsterStat1708C = 0x1B4D4F0U;
constexpr std::uintptr_t kRvaHookSQuestMonsterStat170D0 = 0x1B4D680U;
constexpr std::uintptr_t kRvaHookSQuestMonsterStat1709C = 0x1B4D830U;
constexpr std::uintptr_t kRvaHookSPlayerTick             = 0x1B42FD0U; // void(sPlayer*)
constexpr std::uintptr_t kRvaHookSPlayerGetMainPlayer    = 0x1B42010U; // void*(sPlayer*)
constexpr std::uintptr_t kRvaHookSPlayerIsMainPlayer     = 0x1B42DA0U; // u8(sPlayer*, uPlayer*)
constexpr std::uintptr_t kRvaHookSPlayerSetAreaSlot      = 0x1B463A0U; // void(sPlayer*, u64 steamId, int32_t areaVal)
constexpr std::uintptr_t kRvaHookSPlayerRegStickShell    = 0x1B45600U; // void(sPlayer*, uShellBase*, u64, ...) (isolate ally stick-shells/Wyvernblast)
constexpr std::uintptr_t kRvaHookSPlayerEndStickShell    = 0x1B45DF0U; // void(sPlayer*, uShellBase*, u8)
constexpr std::uintptr_t kRvaHookSaveSetTutorialBit      = 0x1360DA0U; // void(cUserData*, u32 bit) (isolate host save bit during ally Wyvernblast)
constexpr std::uintptr_t kRvaHookSaveUnlockGuildCardBit  = 0x1367B60U; // void(void* save, u32 bit)
constexpr std::uintptr_t kRvaHookSaveSetProgressBit      = 0x135E3F0U; // void(void* save, u32 bit)
constexpr std::uintptr_t kRvaHookSaveRecordItemFound     = 0x1351920U; // void(void* save, u32 itemId)
constexpr std::uintptr_t kRvaHookUShellSetBombDetonate   = 0x20F6B50U; // void(uShellPlSetBomb*, u32 explIdx, u64 hitKind, void* hitSrc)
constexpr std::uintptr_t kRvaHookUShellBaseOnMessage     = 0x2080810U; // void(uShellBase*, void* msg)
constexpr std::uintptr_t kRvaHookUShellAskill016DodgeOnMessage = 0x2077A30U;
constexpr std::uintptr_t kRvaHookPlMasterAimFadeCall     = 0x11A6AB2U;
constexpr std::uintptr_t kRvaHookPlMasterAimIsViewCall   = 0x11A6CDFU;
constexpr std::uintptr_t kRvaHookCameraEventEndMonsterCall = 0x0585BA9U;
constexpr std::uintptr_t kRvaHookCUnitExecMovePhase2     = 0x2228F20U; // void(cUnit*) (Pass 2 lateMove dispatch)
constexpr std::uintptr_t kRvaHookUPlayerInit             = 0x2037B50U; // void(uPlayer*)
constexpr std::uintptr_t kRvaHookUPlayerMove             = 0x20397F0U; // void(uPlayer*) (Pass 1 move)
constexpr std::uintptr_t kRvaHookUPlayerLateMove         = 0x20402D0U; // void(uPlayer*) (normal gameplay post-resetPerFrame hook)
constexpr std::uintptr_t kRvaHookUPlayerOnMessage        = 0x2042140U; // void(uPlayer*, void* msg)
constexpr std::uintptr_t kRvaHookUPlayerResetState       = 0x2045350U; // void(uPlayer*, u8 isInit)
constexpr std::uintptr_t kRvaHookHitstopTrigger          = 0x2035720U; // void(uPlayer*, cObjHitInfo*, int mode)
constexpr std::uintptr_t kRvaHookEmDamageAuth            = 0x02C48B0U; // u64(cEmDamageCheck*, cObjHitInfo*, void**, void*)
constexpr std::uintptr_t kRvaHookSendShellBreakableDmg   = 0x1CC9870U; // void(uEnemy*, void* shell, u8 dmg)
constexpr std::uintptr_t kRvaHookGetHmCtrlIfMain         = 0x19A5610U; // void*(uPlayer*)
constexpr std::uintptr_t kRvaHookGetPlSlave              = 0x19A5680U; // void*(uPlayer*) (must return null for ally!)
constexpr std::uintptr_t kRvaHookGetPlSlave2             = 0x19A56C0U; // void*(uPlayer*) (must return null for ally!)
constexpr std::uintptr_t kRvaHookCanEvalTransitions      = 0x118D510U; // u8(cHumanController*)
constexpr std::uintptr_t kRvaHookAStageFinalize          = 0x0249C10U; // void(aStage*)
constexpr std::uintptr_t kRvaHookALobbyFinalize          = 0x025C710U; // void(aLobby/aHub*)
constexpr std::uintptr_t kRvaHookRequestGesture          = 0x20449D0U; // void(uPlayer*, u32 gestureOrPoseId, u8 subFlag)
constexpr std::uintptr_t kRvaHookRequestItem             = 0x11A1140U; // void(PlMaster*, u32 itemOrToolId)
constexpr std::uintptr_t kRvaHookSTimeKillEffects        = 0x1B83340U; // void(sTime*) (suppress during ally PlMaster dtor)
constexpr std::uintptr_t kRvaHookSMhGuiSelectAmmoItem    = 0x1ADEA90U; // void(sMhGUI*, u32 ammoItemId)
constexpr std::uintptr_t kRvaHookHudItemWinPaintAmmo     = 0x1E2E850U;
constexpr std::uintptr_t kRvaHookShowDamageNumberRouter = 0x1CC6010U;
constexpr std::uintptr_t kRvaHookSMhGuiNotify            = 0x1AE5300U; // void(sMhGUI*, int32_t notifyId, u8 p3)
constexpr std::uintptr_t kRvaHookSMhGuiPopup             = 0x1ADD370U; // void(sMhGUI*, u64 p2, void* p3)
constexpr std::uintptr_t kRvaHookSMhGuiPopup2            = 0x1AD6070U; // void(sMhGUI*, void* p2, void* p3, void* p4, u8 p5)
constexpr std::uintptr_t kRvaHookSMhGuiItemToast         = 0x1AD5FC0U; // void(sMhGUI*, void* p2)
constexpr std::uintptr_t kRvaHookSMhGuiOpenStartMenu     = 0x1192410U; // void(sMhGUI*, void* p2, void* p3, u64 p4)
constexpr std::uintptr_t kRvaHookSMhGuiDisplayPopup      = 0x1AE33D0U; // void(sMhGUI*, const char* msg, float p3, float p4, u8 p5, float p6, float p7)
constexpr std::uintptr_t kRvaHookUGuiCraftExecute        = 0x10BC470U; // void(uGUICraft*, int32_t count)
constexpr std::uintptr_t kRvaHookRadialCraftCanMake      = 0x18BC610U;
constexpr std::uintptr_t kRvaHookRadialCraftSetup        = 0x10BD0F0U;
constexpr std::uintptr_t kRvaHookRadialCraftRun          = 0x10BD6C0U;
constexpr std::uintptr_t kRvaHookSMhNetworkDispatchPacket = 0x1B0DF00U; // void(sMhNetwork*, void* pkt, u32 flags, u32 p4, u32 session)
constexpr std::uintptr_t kRvaHookPlMasterSendItemPresentRequest = 0x119FCE0U;
constexpr std::uintptr_t kRvaHookPlMasterSendPacket              = 0x119FDE0U;
constexpr std::uintptr_t kRvaHookPadRawDown = 0x1B16380U;
constexpr std::uintptr_t kRvaHookPadRawRepeat = 0x1B163B0U;
constexpr std::uintptr_t kRvaHookPadRawTrigger = 0x1B16420U;
constexpr std::uintptr_t kRvaHookPadRawTriggerOnly = 0x1B16490U;
constexpr std::uintptr_t kRvaHookPadUiDown = 0x1B164C0U;
constexpr std::uintptr_t kRvaHookPadUiTrigger = 0x1B16580U;
constexpr std::uintptr_t kRvaHookPadActionDown = 0x1B16640U;
constexpr std::uintptr_t kRvaHookPadActionRelease = 0x1B167A0U;
constexpr std::uintptr_t kRvaHookPadActionRepeat = 0x1B16800U;
constexpr std::uintptr_t kRvaHookPadActionTrigger = 0x1B16860U;
constexpr std::uintptr_t kRvaHookPadSetInputMask = 0x1B16F80U;
constexpr std::uintptr_t kRvaHookPadSetUiMask = 0x1B16FE0U;
constexpr std::uintptr_t kRvaHookPadSetRepeat = 0x1B17050U;
constexpr std::uintptr_t kRvaHookMouseActionHeld = 0x0489030U;
constexpr std::uintptr_t kRvaHookMouseRawActionTrigger = 0x0489670U;
constexpr std::uintptr_t kRvaHookKbActionDown = 0x0485AA0U;
constexpr std::uintptr_t kRvaHookKbActionTrigger = 0x0485D40U;
constexpr std::uintptr_t kRvaHookKbActionRelease = 0x0485AF0U;
constexpr std::uintptr_t kRvaHookKbActionRepeat = 0x0485B40U;
constexpr std::uintptr_t kRvaHookKbUiDown = 0x0485A20U;
constexpr std::uintptr_t kRvaHookKbUiTrigger = 0x0485C80U;
constexpr std::uintptr_t kRvaHookMouseRawDown = 0x0489080U;
constexpr std::uintptr_t kRvaHookMouseRawRelease = 0x04891A0U;
constexpr std::uintptr_t kRvaHookMouseRawRepeat = 0x0489270U;
constexpr std::uintptr_t kRvaHookMouseRawTrigger = 0x0489520U;
constexpr std::uintptr_t kRvaHookKbActionHeld = 0x0485A60U;
constexpr std::uintptr_t kRvaHookKbRawActionTrigger = 0x0485CC0U;
constexpr std::uintptr_t kRvaHookMouseActionDown = 0x04890B0U;
constexpr std::uintptr_t kRvaHookMouseActionRelease = 0x04891D0U;
constexpr std::uintptr_t kRvaHookMouseActionRepeat = 0x04892A0U;
constexpr std::uintptr_t kRvaHookMouseActionTrigger = 0x0489550U;
constexpr std::uintptr_t kRvaHookGuiPadUpdate = 0x0544170U;
constexpr std::uintptr_t kRvaHookCameraInputUpdate = 0x10AA1A0U;
constexpr std::uintptr_t kRvaHookGuiControllerInput = 0x1B28180U;
constexpr std::uintptr_t kRvaHookGuiKeyboardInput = 0x1E27300U;
constexpr std::uintptr_t kRvaHookGuiCursorInput = 0x1E359E0U;
constexpr std::uintptr_t kRvaHookTickSubmitTickets = 0x1B43825U;
constexpr std::uintptr_t kRvaHookPadLeftMagnitude = 0x1B15C90U;
constexpr std::uintptr_t kRvaHookPadLeftX = 0x1B15DA0U;
constexpr std::uintptr_t kRvaHookPadLeftY = 0x1B15E70U;
constexpr std::uintptr_t kRvaHookPadLeftTrigger = 0x1B15F40U;
constexpr std::uintptr_t kRvaHookPadRightMagnitude = 0x1B15FD0U;
constexpr std::uintptr_t kRvaHookPadRightX = 0x1B160E0U;
constexpr std::uintptr_t kRvaHookPadRightY = 0x1B161B0U;
constexpr std::uintptr_t kRvaHookPadRightTrigger = 0x1B16280U;
constexpr std::uintptr_t kRvaHookPadRawDownFallback = 0x1B16310U;
constexpr std::uintptr_t kRvaHookPadResetRepeat = 0x1B16F60U;
constexpr std::uintptr_t kRvaHookKeyboardMove = 0x0485D90U;
constexpr std::uintptr_t kRvaHookPadActionHeld = 0x1B166A0U;
constexpr std::uintptr_t kRvaHookSaveSerializeSlot = 0x136BEF0U;
constexpr std::uintptr_t kRvaHookSMhPadMove = 0x1B168C0U;
constexpr std::uintptr_t kRvaHookSUserDataPackSlots = 0x1B8EEF0U;
constexpr std::uintptr_t kRvaHookSMhPadRumbleB           = 0x1B16EE0U; // void(sMhPad*, void* p2)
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
constexpr std::uintptr_t kRvaFnSFadeMove = 0x1A8A7F0U;
constexpr std::uintptr_t kRvaFnCFadeConstruct           = 0x0FCC180U;
constexpr std::uintptr_t kRvaFnCFadeDestroy             = 0x0FCC210U;
constexpr std::uintptr_t kRvaFnCFadeConfigure           = 0x0FCC390U;
constexpr std::uintptr_t kRvaFnCFadeStop                = 0x0FCC460U;
constexpr std::uintptr_t kRvaFnCFadeAdvance             = 0x0FCC650U;
constexpr std::uintptr_t kRvaHookClearGuideTarget        = 0x1B30AA0U;
constexpr std::uintptr_t kRvaHookSChatAutoShoutout       = 0x1A52450U; // void(sChat*, u32 shoutId)
constexpr std::uintptr_t kRvaHookSChatShowMessage        = 0x1A540D0U; // void(sChat*, const char* msg, float p3, u32 p4, u8 p5)
constexpr std::uintptr_t kRvaHookSChatWideRangeMsg       = 0x1A55880U; // void(sChat*, u32 msgKind, int32_t playerIdx)
constexpr std::uintptr_t kRvaHookSChatWishlistProgress   = 0x1A55E20U; // void(sChat*, int32_t slot, int32_t cur, int32_t req, u32 item, u8 done)
constexpr std::uintptr_t kRvaHookSQuestIncItemUsed       = 0x1B4D920U; // void(sQuest*)
constexpr std::uintptr_t kRvaHookSQuestIncStatByIdx      = 0x1B4D8C0U; // void(sQuest*, int32_t idx)
constexpr std::uintptr_t kRvaHookSQuestAddStatD8         = 0x1B4D7D0U; // void(sQuest*, int32_t delta)
constexpr std::uintptr_t kRvaHookSQuestRecordMount       = 0x1B4D7F0U; // void(sQuest*)
constexpr std::uintptr_t kRvaHookSQuestIncStatE0         = 0x1B4D810U; // void(sQuest*)
constexpr std::uintptr_t kRvaFnPlMasterWideRange         = 0x119F9D0U; // void(PlMaster*)
constexpr std::uintptr_t kRvaHookWideRangeParamsCall     = 0x119F9FAU;
constexpr std::uintptr_t kRvaHookCatEntrust              = 0x11960C0U; // void(PlMaster*)
constexpr std::uintptr_t kRvaFnCatEntrustHasSkill        = 0x11C4680U;
constexpr std::uintptr_t kRvaFnCatEntrustApply           = 0x0ADE350U;
constexpr std::uintptr_t kRvaFnUPlayerHealHp             = 0x1F628C0U;
constexpr std::uintptr_t kRvaFnGetSkillDisplayName       = 0x0ED17A0U;
constexpr std::uintptr_t kRvaFnGetUiMessageText          = 0x18BBDB0U;
constexpr std::uintptr_t kRvaFnFormatUiString256         = 0x03052C0U;
constexpr std::uintptr_t kRvaHookUPlayerConsumeItem      = 0x1F7BEE0U; // void(uPlayer*, int32_t count) (consumable deduct + Wide-Range 0x4000)
constexpr std::uintptr_t kRvaHookModifyItemPouch         = 0x18951E0U; // int32_t(u32 itemId, int32_t delta, int32_t mode, u64 p4)
constexpr std::uintptr_t kRvaHookPouchCampHudRefresh    = 0x18955B5U;
constexpr std::uintptr_t kRvaFnPouchCampHudRefresh      = 0x1ADFF80U;
constexpr std::uintptr_t kRvaHookPouchCampHudRefreshFn  = 0x1ADFF80U;
constexpr std::uintptr_t kRvaHookApplyPouchHudRefresh   = 0x1AD5040U;
constexpr std::uintptr_t kRvaHookRadialShortcutRefresh  = 0x10AB3D0U;
constexpr std::uintptr_t kRvaFnModifyPouchSlots        = 0x1895930U;
constexpr std::uintptr_t kRvaHookUWp00_01Move            = 0x211C410U; // void(void* wp) (GS/SnS)
constexpr std::uintptr_t kRvaHookUWp02_03Move            = 0x211E3A0U; // uWp01::move (Sword & Shield)
constexpr std::uintptr_t kRvaHookUWp02Move               = 0x211F780U;
constexpr std::uintptr_t kRvaHookUHumanClawInit          = 0x0AD8FD0U;
constexpr std::uintptr_t kRvaHookUHumanClawMove          = 0x0AD9BC0U;
constexpr std::uintptr_t kRvaHookUWp08Move               = 0x21237B0U; // void(void* wp) (SA)
constexpr std::uintptr_t kRvaHookUWp04Move               = 0x2126400U; // void(void* wp) (Hammer)
constexpr std::uintptr_t kRvaHookUWp05Move               = 0x2128C20U; // void(void* wp) (HH)
constexpr std::uintptr_t kRvaHookUWp06Move               = 0x212A910U; // void(void* wp) (Lance)
constexpr std::uintptr_t kRvaHookUWp07Move               = 0x212DED0U; // void(void* wp) (GL)
constexpr std::uintptr_t kRvaHookUWp09AMove              = 0x2131CC0U; // void(void* wp) (CB variant A)
constexpr std::uintptr_t kRvaHookUWp09BMove              = 0x2133A70U; // void(void* wp) (CB variant B)
constexpr std::uintptr_t kRvaHookUWp10Move               = 0x2136400U; // void(void* wp) (IG)
constexpr std::uintptr_t kRvaHookUWp10InsectMove         = 0x213D3D0U; // void(void* insect) (Kinsect)
constexpr std::uintptr_t kRvaHookUWp10InsectOuterMove    = 0x213CA40U;
constexpr std::uintptr_t kRvaHookUWp11Move               = 0x2144210U; // void(void* wp) (Bow coating tick)
constexpr std::uintptr_t kRvaHookUWp11LateMove           = 0x2144EC0U; // void(void* wp) (Bow coating consume on shot)
constexpr std::uintptr_t kRvaHookUWp12UpdateScopeZoom    = 0x21474E0U; // void(void* wp) (HBG special scope)
constexpr std::uintptr_t kRvaHookUWpBowgunMove           = 0x214DFA0U; // void(void* wp) (Bowgun reload tick)
constexpr std::uintptr_t kRvaHookUGimmickOnMessage       = 0x1CEC870U; // void(uGimmick*, void* msg)
constexpr std::uintptr_t kRvaHookUGmBatteryMove          = 0x102BF80U;
constexpr std::uintptr_t kRvaHookUGm030_008OnMessage     = 0x100A640U;
constexpr std::uintptr_t kRvaHookUGm030_201OnMessage     = 0x0A7DC20U;
constexpr std::uintptr_t kRvaHookUGm034OnMessage         = 0x1010DB0U;
constexpr std::uintptr_t kRvaHookUGm174OnMessage         = 0x0A99BF0U;
constexpr std::uintptr_t kRvaHookUAnimal036UpdateAimCol  = 0x1BF2D80U;
constexpr std::uintptr_t kRvaHookUAnimal036OnMessage     = 0x1BF2C70U;
constexpr std::uintptr_t kRvaHookUGm000OnMessage         = 0x1CF31C0U; // void(uGm000*, void* msg) (suppress ally 0x0D/0x0E/0x0F/0x46)
constexpr std::uintptr_t kRvaHookUEnemyOnMessage         = 0x1CC80F0U; // void(uEnemy*, void* msg)
constexpr std::uintptr_t kRvaHookUEmDetachPartsOnMessage = 0x1C88B70U; // void(uEmDetachParts*, void* msg) (severed tail carve isolation)
constexpr std::uintptr_t kRvaHookUEnemyLifeRideRequest   = 0x1CC6980U; // void(uEnemy*, uPlayer*) (Wingdrake local hitch, no net packet)
constexpr std::uintptr_t kRvaHookCBtnMsgCancelSlot1      = 0x179F400U; // void(cButtonMessage*) (skip host sMhGUI cancel for ally)
constexpr std::uintptr_t kRvaHookSActBtnUnregister       = 0x1A42A70U; // void(sActBtn*, PassiveObject*) (evict per-ally interact quota cache)
constexpr std::uintptr_t kRvaHookLifeRideClaimPacket = 0x1CC6A49U;
constexpr std::uintptr_t kRvaHookLifeRideNotifyPacket = 0x1CC6AA5U;
constexpr std::uintptr_t kRvaHookFarcasterCompleteActor = 0x17A8994U;
constexpr std::uintptr_t kRvaHookShuffleBagController = 0x1F5A84AU;
constexpr std::uintptr_t kRvaHookActBtnPromptController = 0x1A43354U;
constexpr std::uintptr_t kRvaHookGm005OverlapActor = 0x1D050CEU;
constexpr std::uintptr_t kRvaHookGm005OverlapHint = 0x1D0512DU;
constexpr std::uintptr_t kRvaHookUGm005OnMessage = 0x1D05000U;
constexpr std::uintptr_t kRvaFnPopPickDequeue = 0x12E25E0U;
constexpr std::uintptr_t kRvaFnPopPickHasItem = 0x12E25C0U;
constexpr std::uintptr_t kRvaHookPopPickGrant = 0x18989E0U;
constexpr std::uintptr_t kRvaHookPopPickQuestCredit = 0x1898E27U;
constexpr std::uintptr_t kRvaFnPopPickQuestCredit = 0x1B74020U;
constexpr std::uintptr_t kRvaHookPopPickPouchFullSwap = 0x1898F2EU;
constexpr std::uintptr_t kRvaFnPopPickPouchFullSwap = 0x1894CA0U;
constexpr std::uintptr_t kRvaHookBountyAdvance = 0x0F160A0U;
constexpr std::uintptr_t kRvaFnPopPickRandom = 0x2174E30U;
constexpr std::uintptr_t kRvaFnPopPickPeek = 0x12E2590U;
constexpr std::uintptr_t kRvaFnNativeCarveCommit = 0x0AFE790U;
constexpr std::uintptr_t kRvaHookCarveGuidingLandsLure = 0x0AFE965U;
constexpr std::uintptr_t kRvaFnCarveGuidingLandsLure = 0x134A110U;
constexpr std::uintptr_t kRvaFnGatherDisable = 0x1CF3E00U;
constexpr std::uintptr_t kRvaFnGatherDeactivate = 0x1CEC550U;
constexpr std::uintptr_t kRvaFnCaptureClearDisplay = 0x0303BD0U;
constexpr std::uintptr_t kRvaFnPlayerSetupVisual = 0x12F98F0U;
constexpr std::uintptr_t kRvaFnCaptureOperation = 0x119BF50U;
constexpr std::uintptr_t kRvaFnResolveActionPlayer = 0x1782090U;
constexpr std::uintptr_t kRvaFnSoundQuestActive = 0x1B58A00U;
constexpr std::uintptr_t kRvaFnSoundQuestId = 0x1B57A10U;
constexpr std::uintptr_t kRvaHookPassiveCheck = 0x13E61D0U;
constexpr std::uintptr_t kRvaHookActBtnResetRegistry = 0x1A42880U;
constexpr std::uintptr_t kRvaHookActBtnRegister = 0x1A428D0U;
constexpr std::uintptr_t kRvaHookActBtnUpdatePrompt = 0x1A4341AU;
constexpr std::uintptr_t kRvaHookPassiveRegistrationActor = 0x125AB1EU;
constexpr std::uintptr_t kRvaHookGm063IntroRead = 0x10232A9U;
constexpr std::uintptr_t kRvaHookGm063IntroCommit = 0x0EF7232U;
constexpr std::uintptr_t kRvaHookGm063IntroReset = 0x10236CEU;
constexpr std::uintptr_t kRvaHookWedgeScore = 0x1BF2C9FU;
constexpr std::uintptr_t kRvaHookGimmickBroadcastRequest = 0x12F8263U;
constexpr std::uintptr_t kRvaHookGimmickBroadcast = 0x1A9B920U;
constexpr std::uintptr_t kRvaHookCampFoodSit = 0x0EECF90U;
constexpr std::uintptr_t kRvaHookCampFoodEat = 0x0EED340U;
constexpr std::uintptr_t kRvaHookHouseBedBegin = 0x0EEF570U;
constexpr std::uintptr_t kRvaHookHouseBedEnd = 0x0EEF870U;
constexpr std::uintptr_t kRvaHookCampFoodSitActor = 0x0EED02DU;
constexpr std::uintptr_t kRvaHookCampFoodEatActor = 0x0EED382U;
constexpr std::uintptr_t kRvaHookCampFoodControllerActor = 0x0EED3A2U;
constexpr std::uintptr_t kRvaHookCampFoodHint = 0x0EED078U;
constexpr std::uintptr_t kRvaHookHouseBedBeginActor = 0x0EEF624U;
constexpr std::uintptr_t kRvaHookHouseBedEndActor = 0x0EEF8A4U;
constexpr std::uintptr_t kRvaHookPlayerChangeWeapon = 0x1F5A410U;
constexpr std::uintptr_t kRvaHookWeaponListenerActor = 0x1F5A76BU;
constexpr std::uintptr_t kRvaHookPlayerSoundEquip = 0x2041700U;
constexpr std::uintptr_t kRvaHookSoundEquipActor = 0x20417B1U;
constexpr std::uintptr_t kRvaHookActorSoundPublish = 0x20417BAU;
constexpr std::uintptr_t kRvaHookQuestSoundOverride = 0x204180AU;
constexpr std::uintptr_t kRvaHookInstancingActionActor = 0x173966AU;
constexpr std::uintptr_t kRvaHookActInstancingPublish = 0x173967AU;
constexpr std::uintptr_t kRvaHookQuestTimeAction = 0x175B1C0U;
constexpr std::uintptr_t kRvaHookQuestTimeAuthority = 0x175B354U;
constexpr std::uintptr_t kRvaHookQuestTimeLed = 0x175B46EU;
constexpr std::uintptr_t kRvaHookFishingCast = 0x11B41C0U;
constexpr std::uintptr_t kRvaHookFishingRelease = 0x11AD9C0U;
constexpr std::uintptr_t kRvaHookFishingPrepare = 0x1754693U;
constexpr std::uintptr_t kRvaHookFishingHooked = 0x119C040U;
constexpr std::uintptr_t kRvaHookFishingBite = 0x1D34090U;
constexpr std::uintptr_t kRvaHookFishingReel = 0x1D34300U;
constexpr std::uintptr_t kRvaHookFishingPulse = 0x1A8D630U;
constexpr std::uintptr_t kRvaHookFishingProfile = 0x1A8D670U;
constexpr std::uintptr_t kRvaHookFishingActionController = 0x175467BU;
constexpr std::uintptr_t kRvaHookFishingTimingPlayer = 0x1A8CBB3U;
constexpr std::uintptr_t kRvaHookFishingTimingCtrl = 0x1A8CBC0U;
constexpr std::uintptr_t kRvaHookFishingPosePlayer = 0x1A8CE2BU;
constexpr std::uintptr_t kRvaHookFishingPoseCtrl = 0x1A8CE38U;
constexpr std::uintptr_t kRvaHookFishingRecoveryPlayer = 0x1A8D34BU;
constexpr std::uintptr_t kRvaHookFishingRecoveryCtrl = 0x1A8D358U;
constexpr std::uintptr_t kRvaHookFishingRodPlayer = 0x1A8D38BU;
constexpr std::uintptr_t kRvaHookFishingRodCtrl = 0x1A8D398U;
constexpr std::uintptr_t kRvaHookFishingRangePlayer = 0x1A8D3DFU;
constexpr std::uintptr_t kRvaHookFishingRangeCtrl = 0x1A8D3F5U;
constexpr std::uintptr_t kRvaHookFishingResetPlayer = 0x1A8D50BU;
constexpr std::uintptr_t kRvaHookFishingResetCtrl = 0x1A8D518U;
constexpr std::uintptr_t kRvaHookFishingRumblePlayer = 0x1A8D640U;
constexpr std::uintptr_t kRvaHookFishingRumbleCtrl = 0x1A8D64DU;
constexpr std::uintptr_t kRvaHookFishingProfilePlayer = 0x1A8D6A1U;
constexpr std::uintptr_t kRvaHookFishingProfileCtrl = 0x1A8D6AEU;
constexpr std::uintptr_t kRvaHookPopPickConstruct = 0x12E22B0U;
constexpr std::uintptr_t kRvaHookPopPickPopulate = 0x12E26B0U;
constexpr std::uintptr_t kRvaHookPopPickRandomCall = 0x189896BU;
constexpr std::uintptr_t kRvaHookGatherPeek = 0x1CF3257U;
constexpr std::uintptr_t kRvaHookGatherDequeue = 0x1CF390AU;
constexpr std::uintptr_t kRvaHookCarveDequeue = 0x0AFE7EBU;
constexpr std::uintptr_t kRvaHookEnemyCarveCommit = 0x1CC833DU;
constexpr std::uintptr_t kRvaHookDetachCarveCommit = 0x1C88BD6U;
constexpr std::uintptr_t kRvaHookGatherConsumeResource = 0x1CF3AA0U;
constexpr std::uintptr_t kRvaHookGatherDeactivateResource = 0x1CF3A7DU;
constexpr std::uintptr_t kRvaHookGatherCancelRequest = 0x1CF322EU;
constexpr std::uintptr_t kRvaHookGatherCommitRequest = 0x1CF3280U;
constexpr std::uintptr_t kRvaHookGatherSetRequest = 0x1CF3265U;
constexpr std::uintptr_t kRvaHookGatherStartCache = 0x1CF325FU;
constexpr std::uintptr_t kRvaHookGatherCommitCache = 0x1CF3A2CU;
constexpr std::uintptr_t kRvaHookGatherCommitItem = 0x1CF3A26U;
constexpr std::uintptr_t kRvaHookGatherCommitFlagsRead = 0x1CF37F5U;
constexpr std::uintptr_t kRvaHookGatherCommitFlagsReadResult = 0x1CF3A33U;
constexpr std::uintptr_t kRvaHookGatherCommitFlagsEarly = 0x1CF3817U;
constexpr std::uintptr_t kRvaHookGatherCommitFlagsActive = 0x1CF38E8U;
constexpr std::uintptr_t kRvaHookGatherCommitFlagsResult = 0x1CF3A46U;
constexpr std::uintptr_t kRvaHookGatherCommitFlagsEnd = 0x1CF3D78U;
constexpr std::uintptr_t kRvaHookPassiveRegistration = 0x125AA00U;
constexpr std::uintptr_t kRvaHookBatteryOccupant = 0x102BFB5U;
constexpr std::uintptr_t kRvaHookBallistaActionActor = 0x172EDBEU;
constexpr std::uintptr_t kRvaHookCaptureDisplay = 0x1AE4D30U;
constexpr std::uintptr_t kRvaHookCaptureClearDisplay = 0x119BFDCU;
constexpr std::uintptr_t kRvaHookCaptureNetClearDisplay = 0x203962DU;
constexpr std::uintptr_t kRvaHookPlayerSetupVisualCall = 0x204305DU;
constexpr std::uintptr_t kRvaHookCaptureFirstController = 0x1754CF0U;
constexpr std::uintptr_t kRvaHookCaptureSecondController = 0x17550B3U;
constexpr std::uintptr_t kRvaHookRadialItemController = 0x1AEA217U;
constexpr std::uintptr_t kRvaHookEnemyScalarController = 0x1CB4395U;
constexpr std::uintptr_t kRvaHookEnemyDistanceController = 0x1CB9397U;
constexpr std::uintptr_t kRvaHookItemHudController = 0x1E2B6B2U;
constexpr std::uintptr_t kRvaHookPlayerSetupController = 0x204303DU;
constexpr std::uintptr_t kRvaHookNpcModeController = 0x1BC2CC0U;
constexpr std::uintptr_t kRvaHookNpcServiceUnlockSave = 0x1FEAC76U;
constexpr std::uintptr_t kRvaHookPopIconController = 0x0283C7DU;
constexpr std::uintptr_t kRvaHookAreaHintController = 0x0286294U;
constexpr std::uintptr_t kRvaHookCompanionViewController = 0x1B3CEE7U;
constexpr std::uintptr_t kRvaHookEnemyScalarView = 0x1CB4388U;
constexpr std::uintptr_t kRvaHookEnemyDistanceView = 0x1CB938AU;
constexpr std::uintptr_t kRvaHookCompanionView = 0x1B3CEDAU;
constexpr std::uintptr_t kRvaHookPopIconView = 0x0283C64U;
constexpr std::uintptr_t kRvaHookAreaHintView = 0x0286289U;
constexpr std::uintptr_t kRvaHookItemHudView = 0x1E2B6A7U;
constexpr std::uintptr_t kRvaHookActionStartListener = 0x12190DBU;
constexpr std::uintptr_t kRvaHookActionEndListener = 0x121EE4CU;
constexpr std::uintptr_t kRvaHookAreaBeginListener = 0x173CF14U;
constexpr std::uintptr_t kRvaHookAreaEndListener = 0x173CFDAU;
constexpr std::uintptr_t kRvaHookActionResetListener = 0x18908EBU;
constexpr std::uintptr_t kRvaHookWeaponStatusListener = 0x1F778F0U;
constexpr std::uintptr_t kRvaHookBallistaActionAmmo = 0x172EDCBU;
constexpr std::uintptr_t kRvaHookBallistaReadyAmmo = 0x1D247FEU;
constexpr std::uintptr_t kRvaHookBallistaShotAmmo = 0x1D2482EU;
constexpr std::uintptr_t kRvaHookLifeRideAssign = 0x16B2C40U;
constexpr std::uintptr_t kRvaHookLifeRideUpdate = 0x16B2CA0U;
constexpr std::uintptr_t kRvaHookTimelineTimeEnd = 0x1259750U;
constexpr std::uintptr_t kRvaHookTimelineTimeStart = 0x1259850U;
constexpr std::uintptr_t kRvaHookTimelineEvent = 0x1259D60U;
constexpr std::uintptr_t kRvaHookTimelineCampSelectActor = 0x125A239U;
constexpr std::uintptr_t kRvaHookCampSelectionOperand = 0x125A246U;
constexpr std::uintptr_t kRvaHookTimelineTimeActor = 0x125A53BU;
constexpr std::uintptr_t kRvaHookPopIconUpdate = 0x0283C50U;
constexpr std::uintptr_t kRvaHookCaptureFirstActor = 0x1754D05U;
constexpr std::uintptr_t kRvaHookCaptureSecondActor = 0x17550D0U;
constexpr std::uintptr_t kRvaHookBallistaAction = 0x172ED80U;
constexpr std::uintptr_t kRvaHookViewedBallistaAmmoFirst = 0x06130A2U;
constexpr std::uintptr_t kRvaHookViewedBallistaAmmoSecond = 0x061312AU;
constexpr std::uintptr_t kRvaHookBatteryYaw = 0x102C137U;
constexpr std::uintptr_t kRvaHookBatteryPitch = 0x102C143U;
constexpr std::uintptr_t kRvaHookSoundWriter = 0x1B1B940U;
constexpr std::uintptr_t kRvaHookCanActorCarve = 0x0AFE450U;
constexpr std::uintptr_t kRvaHookRetireCarveResource = 0x1CAE6E0U;
constexpr std::uintptr_t kRvaHookWorldCampOperation = 0x125A1E0U;
constexpr std::uintptr_t kRvaHookViewedAssistChat = 0x11B2F5CU;
constexpr std::uintptr_t kRvaHookViewedWeaponStatus = 0x21181C2U;
constexpr std::uintptr_t kRvaHookGuiTransitionCopy = 0x0259080U;
constexpr std::uintptr_t kRvaHookTransitionAction = 0x1786A80U;
constexpr std::uintptr_t kRvaHookGuiTransitionQueueDefault = 0x1786DB8U;
constexpr std::uintptr_t kRvaHookGuiTransitionQueueAlternate = 0x1786DBFU;
constexpr std::uintptr_t kRvaHookGuiTransitionOpen = 0x1AD9DC9U;
constexpr std::uintptr_t kRvaHookWeaponInitOwner = 0x211636CU;
constexpr std::uintptr_t kRvaHookGimmickCollisionReceiver = 0x1CFC95DU;
constexpr std::uintptr_t kRvaHookMonsterHitCounterAuthority = 0x04C6081U;
constexpr std::uintptr_t kRvaHookMonsterHitTransport = 0x04D34CAU;
constexpr std::uintptr_t kRvaHookFloatShellTimerController = 0x2103F23U;
constexpr std::uintptr_t kRvaHookWeaponMotionOwner = 0x210F120U;
constexpr std::uintptr_t kRvaHookWeaponMotionActor = 0x210F134U;
constexpr std::uintptr_t kRvaHookPlayerPartsScene = 0x203C780U;
constexpr std::uintptr_t kRvaHookSecondaryPartsScene = 0x204D4A0U;
constexpr std::uintptr_t kRvaHookWp00Message = 0x211CBF0U;
constexpr std::uintptr_t kRvaHookWp01Message = 0x211E8A0U;
constexpr std::uintptr_t kRvaHookWp02Message = 0x2120A70U;
constexpr std::uintptr_t kRvaHookWp03Message = 0x2124B20U;
constexpr std::uintptr_t kRvaHookWp04Message = 0x2127100U;
constexpr std::uintptr_t kRvaHookSharedWeaponMessage = 0x210FD60U;
constexpr std::uintptr_t kRvaHookWp06Message = 0x212B780U;
constexpr std::uintptr_t kRvaHookWp08Message = 0x21325C0U;
constexpr std::uintptr_t kRvaHookWp09Message = 0x2134C00U;
constexpr std::uintptr_t kRvaHookWp10Message = 0x2137440U;
constexpr std::uintptr_t kRvaHookBowgunMessage = 0x214EB80U;
constexpr std::uintptr_t kRvaHookArrowMessage = 0x20E5FA0U;
constexpr std::uintptr_t kRvaHookSlingerMessage = 0x20FE930U;
constexpr std::uintptr_t kRvaHookGunlanceShellMessage = 0x20ED6B0U;
constexpr std::uintptr_t kRvaHookKinsectDustMessage = 0x20F32B0U;
constexpr std::uintptr_t kRvaHookWideRangeItemPrompt = 0x11B37F9U;
constexpr std::uintptr_t kRvaHookWideRangeItemResult = 0x11B3876U;
constexpr std::uintptr_t kRvaHookWideRangeItemStat = 0x11B3899U;
constexpr std::uintptr_t kRvaHookTimelineCompanionFlag = 0x125A419U;
constexpr std::uintptr_t kRvaHookScopeMouseWheelRead = 0x2147597U;
constexpr std::uintptr_t kRvaHookScopeMouseWheelScale = 0x2147619U;
constexpr std::uintptr_t kRvaHookWideRangeItemActor = 0x11B378DU;
constexpr std::uintptr_t kRvaHookTimelineStageTransaction = 0x1259F11U;
constexpr std::uintptr_t kRvaHookTimelineCompanionEvent = 0x125A36FU;
constexpr std::uintptr_t kRvaHookTimelineCompanionFlags = 0x125A3B0U;
constexpr std::uintptr_t kRvaHookSiegeAreaRelease = 0x172E645U;
constexpr std::uintptr_t kRvaHookSiegeAreaEnter = 0x172E711U;
constexpr std::uintptr_t kRvaHookStageActorUpdate = 0x1746774U;
constexpr std::uintptr_t kRvaHookLocalActionState = 0x17489A3U;
constexpr std::uintptr_t kRvaHookSiegeAreaRead = 0x174B38BU;
constexpr std::uintptr_t kRvaHookActorCleanup = 0x17542D8U;
constexpr std::uintptr_t kRvaHookCompanionDismiss = 0x1766252U;
constexpr std::uintptr_t kRvaHookActorGeometry = 0x1769FCAU;
constexpr std::uintptr_t kRvaHookStageAreaRelease = 0x17742C4U;
constexpr std::uintptr_t kRvaHookMusicStopView = 0x177493BU;
constexpr std::uintptr_t kRvaHookMusicFourthView = 0x1774959U;
constexpr std::uintptr_t kRvaHookMusicThirdView = 0x17749A2U;
constexpr std::uintptr_t kRvaHookMusicSecondView = 0x17749E8U;
constexpr std::uintptr_t kRvaHookMusicFirstView = 0x1774A1FU;
constexpr std::uintptr_t kRvaHookStageItemAction = 0x1774AA8U;
constexpr std::uintptr_t kRvaHookCompanionProgress = 0x177707EU;
constexpr std::uintptr_t kRvaHookTransitionQueueActor = 0x1786D7FU;
constexpr std::uintptr_t kRvaHookStageQuestFlag = 0x179284BU;
constexpr std::uintptr_t kRvaHookCompanionExit = 0x17985FEU;
constexpr std::uintptr_t kRvaHookPlayerCollisionInitActor = 0x2038029U;
constexpr std::uintptr_t kRvaHookPlayerPartInitActor = 0x203814CU;
constexpr std::uintptr_t kRvaHookPlayerExpiryActor = 0x2039FB0U;
constexpr std::uintptr_t kRvaHookPlayerSuppressActor = 0x203A774U;
constexpr std::uintptr_t kRvaHookPlayerStageStateActor = 0x2045EBEU;
constexpr std::uintptr_t kRvaHookHitEffectView = 0x02BD9E4U;
constexpr std::uintptr_t kRvaHookClawSceneView = 0x0AD9BF3U;
constexpr std::uintptr_t kRvaHookControllerValueView = 0x12FDEC8U;
constexpr std::uintptr_t kRvaHookDeathUpdateInput = 0x1750DDCU;
constexpr std::uintptr_t kRvaHookDeathUpdateFade = 0x1750E03U;
constexpr std::uintptr_t kRvaHookDeathEndInput = 0x175151CU;
constexpr std::uintptr_t kRvaHookDeathEndFade = 0x17515A4U;
constexpr std::uintptr_t kRvaHookHealthNotificationView = 0x1F79DC3U;
constexpr std::uintptr_t kRvaHookPlayerUnitSceneView = 0x203C7A1U;
constexpr std::uintptr_t kRvaHookPlayerSecondarySceneView = 0x204D4EBU;
constexpr std::uintptr_t kRvaHookShellHitView = 0x2080A91U;
constexpr std::uintptr_t kRvaHookWeaponSceneView = 0x210E91EU;
constexpr std::uintptr_t kRvaHookWeaponChildSceneView = 0x211FEE6U;
constexpr std::uintptr_t kRvaHookKinsectSceneView = 0x213CAF2U;
constexpr std::uintptr_t kRvaHookEffectViewActor = 0x02C30DDU;
constexpr std::uintptr_t kRvaHookCameraEffectViewActor = 0x1216594U;
constexpr std::uintptr_t kRvaHookEffectHitActor = 0x02BD642U;
constexpr std::uintptr_t kRvaHookLightingEffectController = 0x0B42346U;
constexpr std::uintptr_t kRvaHookLightingResetController = 0x0B4272DU;
constexpr std::uintptr_t kRvaHookMusicActionLightingController = 0x1774B0BU;
constexpr std::uintptr_t kRvaHookRespawnLightingController = 0x2035611U;
constexpr std::uintptr_t kRvaHookPlayerInitLightingController = 0x20380DEU;
constexpr std::uintptr_t kRvaHookFloatShellRecipient = 0x210411CU;
constexpr std::uintptr_t kRvaHookFloatShellSourceController = 0x21041A5U;
constexpr std::uintptr_t kRvaHookArrowDeferredSource = 0x20E5D9AU;
constexpr std::uintptr_t kRvaHookSlingerDeferredSource = 0x20FE83AU;
constexpr std::uintptr_t kRvaHookQuestExitCameraActor = 0x2042E26U;
constexpr std::uintptr_t kRvaHookQuestExitCameraController = 0x2042E32U;
constexpr std::uintptr_t kRvaHookMonsterSearchTarget = 0x04A875BU;
constexpr std::uintptr_t kRvaHookResetCameraActor = 0x1AC39C0U;
constexpr std::uintptr_t kRvaHookPlayerBuildController = 0x2037D81U;
constexpr std::uintptr_t kRvaHookPlayerInitialReset = 0x2038282U;
constexpr std::uintptr_t kRvaHookPlayerRespawnActor = 0x20355D7U;
constexpr std::uintptr_t kRvaHookControllerPostCommandActor = 0x118E3BBU;
constexpr std::uintptr_t kRvaHookPlayerInitWorldLighting = 0x20380B9U;
constexpr std::uintptr_t kRvaHookStageCameraWorldActor = 0x128ED8CU;
constexpr std::uintptr_t kRvaHookStageCameraWorldParticipant = 0x11A6D1CU;
constexpr std::uintptr_t kRvaHookPlayerPhaseTwoController = 0x2047FF4U;
constexpr std::uintptr_t kRvaHookPlayerCleanupController = 0x2034DEDU;
constexpr std::uintptr_t kRvaHookWideRangeRecipientController = 0x2038341U;
constexpr std::uintptr_t kRvaHookPlayerDeathController = 0x2037AFFU;
constexpr std::uintptr_t kRvaHookHudStatusController = 0x1D9EE28U;
constexpr std::uintptr_t kRvaHookHudSelectionController = 0x1E249B2U;
constexpr std::uintptr_t kRvaHookSiegeAreaCommit = 0x172E760U;
constexpr std::uintptr_t kRvaHookActorCameraGeometry = 0x176A112U;
constexpr std::uintptr_t kRvaHookFloatShellGrant = 0x210415DU;
constexpr std::uintptr_t kRvaHookRendererViewController1B19A30 = 0x1B19A48U;
constexpr std::uintptr_t kRvaHookRendererViewController1B19B40 = 0x1B19B58U;
constexpr std::uintptr_t kRvaHookRendererViewController1B19C60 = 0x1B19C78U;
constexpr std::uintptr_t kRvaHookRendererViewController1B19D00 = 0x1B19D25U;
constexpr std::uintptr_t kRvaHookRendererViewController1B19DA0 = 0x1B19DC5U;
constexpr std::uintptr_t kRvaHookQuestExitReceiver1 = 0x1B6DE50U;
constexpr std::uintptr_t kRvaHookQuestExitReceiver2 = 0x1B70556U;
constexpr std::uintptr_t kRvaHookQuestExitReceiver3 = 0x1B70A44U;
constexpr std::uintptr_t kRvaHookQuestExitReceiver4 = 0x1B718C4U;
constexpr std::uintptr_t kRvaHookQuestExitReceiver5 = 0x1B61187U;
constexpr std::uintptr_t kRvaHookHumanUnitPhaseTwo = 0x1FBD010U;
constexpr std::uintptr_t kRvaHookHumanUnitPhaseThree = 0x1FBD220U;
constexpr std::uintptr_t kRvaHookShellPhaseTwo = 0x20801D0U;
constexpr std::uintptr_t kRvaHookShellPhaseThree = 0x2083220U;
constexpr std::uintptr_t kRvaHookMainWeaponInit = 0x2116310U;
constexpr std::uintptr_t kRvaHookBowWeaponInit = 0x2143E90U;
constexpr std::uintptr_t kRvaHookBowgunWeaponInit = 0x214D270U;
constexpr std::uintptr_t kRvaHookHuntingHornLateMove = 0x2128790U;
constexpr std::uintptr_t kRvaHookGunlanceShellPhaseTwo = 0x20EBDB0U;
constexpr std::uintptr_t kRvaHookGunnerShellPhaseTwo = 0x20F1150U;
constexpr std::uintptr_t kRvaHookWyvernblastShotHit = 0x20F8040U;
constexpr std::uintptr_t kRvaHookKinsectMarkingHit = 0x2104460U;
constexpr std::uintptr_t kRvaHookCaptureNetHit = 0x20E0CB0U;
constexpr std::uintptr_t kRvaHookArrowCreateHitShell = 0x20E59A0U;
constexpr std::uintptr_t kRvaHookSlingerCreateHitShell = 0x20FE420U;
constexpr std::uintptr_t kRvaHookSlingerCheckHit = 0x20FE700U;
constexpr std::uintptr_t kRvaHookLongSwordCounterShellMessage = 0x21038B0U;
constexpr std::uintptr_t kRvaHookSchedulerPlayerAddonApply = 0x20745A0U;
constexpr std::uintptr_t kRvaHookWeaponSceneMove = 0x210E8C0U;
constexpr std::uintptr_t kRvaHookHeavyBowgunMove = 0x2146720U;
constexpr std::uintptr_t kRvaHookLightBowgunMove = 0x21487F0U;
constexpr std::uintptr_t kRvaHookArrowHitReaction = 0x20E5A80U;
constexpr std::uintptr_t kRvaHookSlingerHitReaction = 0x20FE4B0U;
constexpr std::uintptr_t kRvaHookFloatShellMove = 0x2103EF0U;
constexpr std::uintptr_t kRvaHookClawMessage = 0x0ADA030U;
constexpr std::uintptr_t kRvaHookKinsectMessage = 0x213FDF0U;
constexpr std::uintptr_t kRvaHookMonsterCollisionMessage = 0x1C38E80U;
constexpr std::uintptr_t kRvaHookGimmickCollisionMessage = 0x1CFC840U;
constexpr std::uintptr_t kRvaHookShellBreakableMessage = 0x20862B0U;
constexpr std::uintptr_t kRvaHookWindCollisionMessage = 0x2097310U;
constexpr std::uintptr_t kRvaHookHotWindCollisionMessage = 0x2097690U;
constexpr std::uintptr_t kRvaHookHotWindLaserMessage = 0x20977A0U;
constexpr std::uintptr_t kRvaHookDragonEnergyMessage = 0x2099560U;
constexpr std::uintptr_t kRvaHookFloatShellMessage = 0x2104030U;
constexpr std::uintptr_t kRvaHookMonsterHitCounter = 0x04C6050U;
constexpr std::uintptr_t kRvaHookMonsterHitReaction = 0x04D32E0U;
constexpr std::uintptr_t kRvaHookGunlanceCollisionQuery = 0x20EB3C0U;
constexpr std::uintptr_t kRvaHookGunlanceCollisionUpdate = 0x20EFAB0U;
constexpr std::uintptr_t kRvaHookArrowClosureClone = 0x20E5170U;
constexpr std::uintptr_t kRvaHookSlingerClosureClone = 0x20FD810U;
constexpr std::uintptr_t kRvaHookShellClosureInvoke = 0x20E51B0U;
constexpr std::uintptr_t kRvaHookDeathEndAction = 0x17514D0U;
constexpr std::uintptr_t kRvaHookCompanionDismissAction = 0x1766200U;
constexpr std::uintptr_t kRvaHookCompanionExitAction = 0x17985C0U;
constexpr std::uintptr_t kRvaHookCompanionProgressAction = 0x1776FB0U;
constexpr std::uintptr_t kRvaHookSiegeAreaAction = 0x172E680U;
constexpr std::uintptr_t kRvaHookStageMusicAction = 0x1774900U;
constexpr std::uintptr_t kRvaHookActorCleanupAction = 0x1754270U;
constexpr std::uintptr_t kRvaHookActorGeometryUpdate = 0x1769FB0U;
constexpr std::uintptr_t kRvaHookDeathEndFadeCompletion = 0x175154FU;
constexpr std::uintptr_t kRvaHookActorCleanupSceneFlag = 0x1754475U;
constexpr std::uintptr_t kRvaDataSceneModePriority = 0x33FC860U;
constexpr std::uintptr_t kRvaHookSceneSetWeaponMode = 0x1B1A8F0U;
constexpr std::uintptr_t kRvaHookSceneUpdateWeaponMode = 0x1B1A6D0U;
constexpr std::uintptr_t kRvaHookSceneCopyWeapon = 0x1B1AAE0U;
constexpr std::uintptr_t kRvaHookSceneCopyPlayer = 0x1B1AA70U;
constexpr std::uintptr_t kRvaHookSceneCopyPlayerFields = 0x1B1A620U;
constexpr std::uintptr_t kRvaHookSActBtnMove = 0x1A42F50U;
constexpr std::uintptr_t kRvaHookSActBtnPushCandidate = 0x1A43690U;
constexpr std::uintptr_t kRvaHookSActBtnHudReset = 0x0CE4680U;
constexpr std::uintptr_t kRvaHookSActBtnHudSetVis = 0x0CE4780U;
constexpr std::uintptr_t kRvaHookSMhGuiActBtnCycleIcon = 0x1AE4230U;
constexpr std::uintptr_t kRvaHookSOtomoActBtnPopup = 0x1B37640U;
constexpr std::uintptr_t kRvaHookPopupCompanionCheck = 0x1B3767EU;
constexpr std::uintptr_t kRvaHookPopupCompanionUse = 0x1B376A9U;
// v0.4.0 Hook sites (+5 Trampoline hooks: P0.4 / P0.5 / P1.1 / P1.2)
constexpr std::uintptr_t kRvaHookYokuryuWarpOnEnter      = 0x0EF6FB0U; // void(void* transObj) (14B clean; isolate uGm063_200 +0xD10 intro flag)
constexpr std::uintptr_t kRvaHookCmdCtrlCalcStickDir     = 0x122EF00U; // void(void* cmdCtrl) (19B clean; virtual camera basis when cam_rel==1)
constexpr std::uintptr_t kRvaHookModoridamaUpdate        = 0x17A8040U; // u8(void* act) (15B clean; Farcaster fade-wait bypass for ally)
constexpr std::uintptr_t kRvaHookSUserDataGetSave        = 0x1B8DBB0U; // void*(sUserData*)
constexpr std::uintptr_t kRvaHookUAiEmSetTargetCombatState = 0x1BB4B60U; // u8(uAiEm*, uPlayer*, i32 state) (15B clean; block online cPacketEmStateMessage for ally)
constexpr std::uintptr_t kRvaHookUAiEmCalcSearchRate    = 0x1BAA560U;
// v0.4.1 Hook sites (+2 Trampoline hooks: Bug 3 pure-local Gesture & Pose transition isolation)
constexpr std::uintptr_t kRvaHookActGestureOnEval        = 0x1932C80U; // int32_t(void* transObj) (17B clean; bypass host sMhPad+0xE68/+0xE88 for ally)
constexpr std::uintptr_t kRvaHookActPoseOnEval           = 0x1932FF0U; // int32_t(void* transObj) (17B clean; bypass host sMhPad+0xE68/+0xE88 for ally)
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
constexpr std::uintptr_t kRvaHookCpObjCollGetCollNode     = 0x12DC780U; // void*(cpObjCollision*, uint32_t slot, uint32_t nodeIdx)

// Foundation Batch 1 virtual pad reads and native PlMaster side-effect isolation
constexpr std::uintptr_t kRvaHookSMhCameraMove = 0x1AC42F0U;
constexpr std::uintptr_t kRvaHookSCameraDraw = 0x228E770U;
constexpr std::uintptr_t kRvaHookPlMasterReadPad = 0x11A9C50U;
constexpr std::uintptr_t kRvaHookPlMasterUpdateSlingerAimFlags = 0x11A46A0U;
constexpr std::uintptr_t kRvaHookCmdRStickSetKbAxes       = 0x122E270U;
constexpr std::uintptr_t kRvaHookSQuestIncStatAction      = 0x1B4D650U;
constexpr std::uintptr_t kRvaHookSMhTelemetryRecord       = 0x2738590U;
constexpr std::uintptr_t kRvaHookLedRecordArgument = 0x2738530U;
constexpr std::uintptr_t kRvaHookLedSubmit = 0x2738390U;

// Foundation Batch 2 health augment sinks and keyboard/mouse hold thresholds
constexpr std::uintptr_t kRvaHookSPlayerNotifyHitA        = 0x1B40E70U;
constexpr std::uintptr_t kRvaHookSPlayerNotifyHitB        = 0x1B41000U;
constexpr std::uintptr_t kRvaHookSQuestAddMonsterDamage  = 0x1B4D550U;

// Foundation Batch 4 command controller peripheral isolation
constexpr std::uintptr_t kRvaHookUAiEmBroadcastCombatState = 0x1BB4870U; // void(uAiEm*, int32_t state)
constexpr std::uintptr_t kRvaHookUAiEmConsumeCombatState   = 0x1BB7CF0U;
constexpr std::uintptr_t kRvaHookUAiEmDetachParent         = 0x1BA5410U;
constexpr std::uintptr_t kRvaHookUAiEmDestructor           = 0x1BA8E90U;
constexpr std::uintptr_t kRvaHookCombatStatePacketCall     = 0x1BB4A08U;
constexpr std::uintptr_t kRvaHookMonsterNotice             = 0x1CC5790U;
constexpr std::uintptr_t kRvaFnUAiEmCombatPrework          = 0x1BA58C0U;
constexpr std::uintptr_t kRvaFnUPlayerTargetedEmAt         = 0x2038F30U;
constexpr std::uintptr_t kRvaFnSPlayerGetLocalPlayerAt     = 0x1B42430U;
constexpr std::uintptr_t kRvaHookSPlayerOnNetMemberJoin    = 0x1B448C0U;
constexpr std::uintptr_t kRvaFnSMhNetworkResolveSession    = 0x1B0DEE0U;
constexpr std::uintptr_t kRvaFnMonsterNoticeGate          = 0x05DC320U;
constexpr std::uintptr_t kRvaFnSendCombatStatePacket      = 0x1B0E2B0U;
constexpr std::uintptr_t kRvaFnSMhNetworkLocalMember      = 0x1B007F0U;
constexpr std::uintptr_t kRvaFnCombatMgrResetRemoteAggro  = 0x1681CC0U;
constexpr std::uintptr_t kRvaFnCombatMgrAddAggro          = 0x1680E40U;
constexpr std::uintptr_t kRvaDataCombatRemoteAggro        = 0x2F127C4U;
constexpr std::uintptr_t kRvaHookQuestExitImmediateReturnCall      = 0x1B6DE82U;
constexpr std::uintptr_t kRvaHookQuestExitReturnCall       = 0x1B70587U;
constexpr std::uintptr_t kRvaHookQuestExitFailCall         = 0x1B70A71U;
constexpr std::uintptr_t kRvaHookQuestExitAbandonCall          = 0x1B718F5U;
constexpr std::uintptr_t kRvaHookQuestExitUpdateCall       = 0x1B611B4U;
constexpr std::uintptr_t kRvaHookUAiEmNotifyAlertState     = 0x1BB4D10U; // void(uAiEm*, int32_t state)
constexpr std::uintptr_t kRvaHookPlMasterPhase2CamAndFilter = 0x11A9AB0U; // void(PlMaster*)
constexpr std::uintptr_t kRvaHookGunlanceShotMessage     = 0x20EC5D0U; // void(uShellPlGunLanceShot*, void* msg)
constexpr std::uintptr_t kRvaHookGunlanceStakeSpawn      = 0x20EB430U; // void*(uShellPlGunLanceShot*)
constexpr std::uintptr_t kRvaHookFloatShellSlotFirst     = 0x21040C2U; // call uPlayer::getIndexInSession in uShellPlFloat::onMessage
constexpr std::uintptr_t kRvaHookFloatShellSlotSecond    = 0x21040D7U; // call uPlayer::getIndexInSession in uShellPlFloat::onMessage
constexpr std::uintptr_t kRvaHookUPlayerStartGradualHeal = 0x1F58170U; // void(uPlayer*, const void* param, float mult, u32 itemId, int32_t casterIdx)
constexpr std::uintptr_t kRvaHookUPlayerCancelGradualHeal = 0x1F60560U; // void(uPlayer*, int32_t casterIdx)
constexpr std::uintptr_t kRvaHookHornDequeueSongs        = 0x2128DC0U; // void(uWp05*, void* packet)
constexpr std::uintptr_t kRvaHookHornRecitalSelfVfx      = 0x2128830U; // call sPlayer::isMainPlayer in uWp05::recitalVfxLoop

constexpr std::size_t kOffSMhGuiHudPopIcon                = 0x13E08U;   // uGUIHudPopIcon* sMhGUI::mHudPopIcon
constexpr std::size_t kOffWeaponCamSetting               = 0x1D80U;    // rCameraSetting* uWeaponMain::mCamSetting (Page 1)

constexpr std::uintptr_t kRvaRetPlMasterPreMoveReqGesture = 0x11A388DU; // exact ret RVA of call 0x1420449D0 in PlMaster::preMove (auto-sheathe loop)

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
constexpr std::size_t kOffSMhCameraActive                = 0x58U;     // uMhCamera* active camera on sMhCamera
constexpr std::size_t kOffSMhCameraVp0ActiveFlag         = 0x70U;
constexpr std::size_t kOffSMhCameraInterpCam             = 0x1DB0U;
constexpr std::size_t kOffInterpCamActive                = 0x1A0U;
constexpr std::size_t kOffInterpCamFromRef               = 0x1A8U;
constexpr std::size_t kOffInterpCamToRef                 = 0x1C0U;

constexpr std::size_t kOffSMhRenderPassThroughNear       = 0xE940U;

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

// Typed engine function pointers
struct ActionInfoPod {
    std::int32_t actionSet;
    std::int32_t actionId;
};

using FnSPlayerAllocSlot_t       = std::uint8_t(__fastcall*)(void* sPl, std::uint64_t id, std::uint64_t unk80, int32_t memberIdx);
using FnSPlayerOnNetMemberJoin_t = void(__fastcall*)(void* sPl, std::int32_t memberIdx, std::uint32_t session);
using FnSMhNetworkResolveSession_t = std::uint32_t(__fastcall*)(void* sMhNetwork, std::uint32_t session);
using FnSPlayerGetAvailableIdx_t = std::uint64_t(__fastcall*)(void* sPl, int32_t memberIdx, std::uint32_t session);
using FnSPlayerSubmitTickets_t   = void(__fastcall*)(void* sPl, std::uint64_t id, void* createInfo, int32_t* outMask, void* unk);
using FnSPlayerTicketsReady_t    = std::uint8_t(__fastcall*)(void* sPl, std::uint64_t id);
using FnSPlayerGetSlotInfo_t     = void*(__fastcall*)(void* sPl, std::uint64_t id);
using FnSPlayerRegisterPlayer_t  = std::uint64_t(__fastcall*)(void* sPl, void* pl, std::uint64_t id);
using FnSPlayerRemoveSlot_t      = void(__fastcall*)(void* sPl, std::uint64_t id);
using FnSPlayerRebuildList_t     = void(__fastcall*)(void* sPl);
using FnSPlayerGetMainPlayer_t   = void*(__fastcall*)(void* sPl);
using FnSPlayerIsMainPlayer_t    = std::uint8_t(__fastcall*)(void* sPl, void* pl);
using FnSPlayerSetPosRot_t       = void(__fastcall*)(void* pl, const float* pos3, const float* quat4);

using FnUPlayerAlloc_t           = void*(__fastcall*)(std::size_t size, std::uint32_t align);
using FnUPlayerCtor_t            = void*(__fastcall*)(void* mem);
using FnUPlayerWriteBack_t       = void(__fastcall*)(void* pl, void* createInfo);
using FnUPlayerPostSetup_t       = void(__fastcall*)(void* pl, std::uint32_t p2, bool p3);

using FnSMhUnitAddBottom_t       = void(__fastcall*)(void* sUnit, int32_t line, void* unit, std::uint32_t flags, std::uint8_t p5);
using FnSMhUnitKill_t            = bool(__fastcall*)(void* sUnit, void* unit);
using FnSMhRenderFilter_t        = void(__fastcall*)(void* sRender, void* filterUnit);
using FnCpObjCollGetCollNode_t   = void*(__fastcall*)(void* objColl, std::uint32_t slot, std::uint32_t nodeIdx);

using FnPlMasterAlloc_t          = void*(__fastcall*)(std::size_t size, std::uint32_t align);
using FnPlMasterCtor_t           = void*(__fastcall*)(void* mem);
using FnPlMasterSetPlayer_t      = void(__fastcall*)(void* ctrl, void* pl);
using FnPlMasterKillSubCam_t     = void(__fastcall*)(void* plMaster, float dur);
using FnPlBaseInit_t             = void(__fastcall*)(void* ctrl);
using FnPlMasterUpdateTimers_t   = void(__fastcall*)(void* ctrl);
using FnPlMasterPostCmd_t        = void(__fastcall*)(void* ctrl);
using FnPlMasterBaseEndFrame_t   = void(__fastcall*)(void* ctrl);
using FnPlBaseOnActionStart_t    = void(__fastcall*)(void* ctrl, const std::int32_t* action);
using FnPlMasterDtor_t           = void*(__fastcall*)(void* ctrl, std::uint64_t flags);
using FnCmdCtrlUpdate_t          = void(__fastcall*)(void* cmdCtrl);
using FnCmdQuery_t               = std::uint8_t(__fastcall*)(void* cmdCtrl, std::uint32_t cmdId);
using FnActionCtrlDoAction_t     = bool(__fastcall*)(void* actCtrl, const ActionInfoPod* action);
using FnTransitionSyncCurrent_t  = void(__fastcall*)(void* transCtrl, void* actCtrl);
using FnGetCurrentActionSet_t    = std::int32_t(__fastcall*)(void* pl, std::uint32_t layer);
using FnUPlayerGetMotionInput_t  = void*(__fastcall*)(void* pl);
using FnUPlayerGetWpType_t       = std::int32_t(__fastcall*)(void* pl);
using FnUPlayerU8_t              = std::uint8_t(__fastcall*)(void* pl);
using FnUPlayerU8U32_t           = std::uint8_t(__fastcall*)(void* pl, std::uint32_t arg);
using FnUPlayerSetHp_t           = void(__fastcall*)(void* pl, float hp);
using FnStatusMgrClearU8_t       = void(__fastcall*)(void* statusMgr, std::uint8_t flag);
using FnSUserDataGetSave_t       = void*(__fastcall*)(void* sUserData);
using FnItemGetPouchCount_t      = std::int32_t(__fastcall*)(std::uint32_t itemId, std::uint32_t mode);
using FnItemIsInfinite_t         = std::uint8_t(__fastcall*)(std::uint32_t itemId);
using FnVoidPtr_t                = void(__fastcall*)(void* obj);
using FnVoidPtrU32_t             = void(__fastcall*)(void* obj, std::uint32_t param);
using FnWeaponGaugeUpdate_t      = void(__fastcall*)(void* gauge, float dt);

using FnCollCreateNodeFromIdx_t  = void(__fastcall*)(void* cpObjColl, std::uint32_t grp, std::uint32_t idx, std::uint8_t enable, std::uint8_t p5);
using FnUHumanIsCrouchHurtbox_t  = std::uint8_t(__fastcall*)(void* pl, int32_t layer);
using FnUHumanSetSpecialFlag_t   = void(__fastcall*)(void* pl, std::uint32_t flagId);
using FnSlingerSetAmmo_t         = void(__fastcall*)(void* holder, std::uint32_t ammoId, std::uint32_t count, std::uint8_t uiFlag);
using FnSlingerClearAmmo_t       = void(__fastcall*)(void* holder);
using FnUEnemyIsDead_t           = std::uint8_t(__fastcall*)(void* enemy);
using FnUEnemyWasCreatedByMe_t   = bool(__fastcall*)(void* enemy);

using FnSPlayerTick_t            = void(__fastcall*)(void* sPl);
using FnUPlayerInit_t            = void(__fastcall*)(void* pl);
using FnHitstopTrigger_t         = void(__fastcall*)(void* pl, void* hitInfo, int32_t mode);
using FnEmDamageAuth_t           = std::uint64_t(__fastcall*)(void* dmgCheck, void* hitInfo, void** attackerPtr, void* outParam);
using FnAStageFinalize_t         = void(__fastcall*)(void* aStage);
using FnRequestGesture_t         = void(__fastcall*)(void* pl, std::uint32_t gestureId, std::uint8_t subFlag);
using FnRequestItem_t            = void(__fastcall*)(void* ctrl, std::uint32_t itemId);
using FnUPlayerResetState_t      = void(__fastcall*)(void* pl, std::uint8_t isInit);
using FnSMhGuiSelectAmmo_t       = void(__fastcall*)(void* sGui, std::uint32_t ammoItemId);
using FnShowDamageNumberRouter_t = void(__fastcall*)(void* enemy, std::uint32_t damage, const float* pos,
    std::uint32_t kind, std::uint32_t p5, std::uint32_t p6, std::uint32_t p7);
using FnPlMasterGetActiveMantle_t = std::int32_t(__fastcall*)(void* ctrl);
using FnGetCurrentActionFlags_t  = void*(__fastcall*)(void* unit, std::uint32_t layer);
using FnStaminaDecrease_t        = void(__fastcall*)(void* stamMgr, float amount);
using FnModifyItemPouch_t           = std::int32_t(__fastcall*)(std::uint32_t itemId, std::int32_t delta, std::int32_t mode, std::uint64_t p4);
using FnUserDataGetPouchSize_t      = std::uint32_t(__fastcall*)(void* save, std::int32_t pouchType);
using FnUserDataGetPouchSlot_t      = void*(__fastcall*)(void* save, std::int32_t pouchType, std::uint32_t idx);
using FnUnitOnMessage_t             = void(__fastcall*)(void* unit, void* msg);
using FnSPlayerSetAreaSlot_t        = void(__fastcall*)(void* sPl, std::uint64_t steamId, std::int32_t areaVal);
using FnSPlayerMarkSlotReset_t      = void(__fastcall*)(void* sPl, void* pl);
using FnSendShellBreakableDmg_t     = void(__fastcall*)(void* enemy, void* shell, std::uint8_t dmg);
using FnUPlayerConsumeItem_t        = void(__fastcall*)(void* pl, std::int32_t count);
using FnUEnemyLifeRideReq_t         = void(__fastcall*)(void* enemy, void* pl);
using FnSActBtnUnregister_t         = void(__fastcall*)(void* sActBtn, void* passiveObj);
using FnSActBtnPushCand_t = void(__fastcall*)(void* sActBtn, void* passiveObj, const float* pos3);
using FnSActBtnHudSetVis_t = void(__fastcall*)(void* hud, std::uint8_t visible);
using FnSMhKbMouseAction_t = std::uint8_t(__fastcall*)(void* device, std::uint32_t actionIdx);
using FnSOtomoActBtnPopup_t = void(__fastcall*)(void* sOtomo, std::uint32_t p2, std::uint32_t p3,
                                              std::uint8_t p4, std::uint8_t p5);
using FnEmPopHolderCanCarve_t = std::uint8_t(__fastcall*)(void* hag, std::uint32_t carveType);
using FnItemGetMaxStack_t           = std::int32_t(__fastcall*)(std::uint32_t itemId);
using FnUPlayerGetSkillParamI32_t   = std::int32_t(__fastcall*)(void* pl, std::uint32_t skillId, std::uint32_t paramIdx, std::uint8_t p4);
using FnFloatVoid_t                 = float(__fastcall*)();
using FnFloatPtr_t                  = float(__fastcall*)(void* obj);
using FnStamMgrResetHunger_t        = void(__fastcall*)(void* stamMgr, float ratio, std::uint8_t force);
using FnWideRangeGetParam_t         = void(__fastcall*)(void* caster, std::uint32_t itemId, float* outRadius, float* outMult);
using FnWideRangeCheckFlag_t        = std::uint8_t(__fastcall*)(void* caster, void* target, std::uint32_t flagId);
using FnWideRangeCheckArea_t        = std::uint8_t(__fastcall*)(std::int32_t areaA, std::int32_t areaB, std::uint8_t sameAreaReq);
using FnUPlayerUseHealingItem_t     = std::uint8_t(__fastcall*)(void* pl, std::uint32_t itemId, std::int32_t casterIdx, float mult, std::uint8_t* outWideEligible);
using FnUPlayerStartGradualHeal_t   = void(__fastcall*)(void* pl, const void* healParam, float multiplier, std::uint32_t itemId, std::int32_t casterIdx);
using FnUPlayerCancelGradualHeal_t  = void(__fastcall*)(void* pl, std::int32_t casterIdx);
using FnHornCheckInRange_t          = std::uint8_t(__fastcall*)(const void* hornWp, const void* targetPos, std::int32_t targetArea, std::uint8_t sameAreaReq);
using FnHornApplySong_t             = void(__fastcall*)(void* musicCtrl, std::int32_t songId, std::int32_t maestroLevel, std::uint8_t isRemote, const void* casterParam12600, std::uint32_t hornParam9FC);
using FnHornCanShowSongToast_t      = std::uint8_t(__fastcall*)(const void* musicCtrl, std::int32_t songId);
using FnHornShowSongToast_t         = void(__fastcall*)(void* player, std::int32_t songId);
using FnUPlayerGetIndexInSession_t  = std::int32_t(__fastcall*)(void* pl, std::uint32_t sessionMask);
using FnMonsterGetId_t              = std::int32_t(__fastcall*)(void* enemy);
using FnLifeRideGetRider_t          = void*(__fastcall*)(void* lifeRideMgr);
using FnLifeRideAttach_t            = void(__fastcall*)(void* lifeRideMgr, void* pl);
using FnUAiEmGetParent_t            = void*(__fastcall*)(void* uAiEm);
using FnMtAllocatorGet_t            = void*(__fastcall*)(const void* dti);
using FnMtAllocatorFree_t           = void(__fastcall*)(void* allocator, void* ptr);
using FnCanSprintCancel_t           = std::uint8_t(__fastcall*)(void* pl, void* cmdCtrl);
using FnSetCharMdlFlagBit_t         = void(__fastcall*)(void* pl, std::uint32_t bit);
using FnUPlayerResetWpSubState_t    = void(__fastcall*)(void* pl, std::uint32_t p2, std::uint32_t p3, std::uint8_t p4);
using FnWeaponSetHubDisplay_t       = void(__fastcall*)(void* wp, std::uint8_t hubDisplay);
using FnUPlayerLoadSlingerMdl_t     = void(__fastcall*)(void* pl, const void* slingerMdlArg);
using FnSaveSetTutorialBit_t        = void(__fastcall*)(void* save, std::uint32_t bit);
using FnSPlayerRegStickShell_t      = void(__fastcall*)(void* sPl, void* shell, std::uint64_t type, void* attachUnit,
                                                        std::uint32_t p5, std::uint32_t p6, const void* mat, std::uint8_t p8);
using FnUShellSetBombDetonate_t     = void(__fastcall*)(void* shell, std::uint32_t explIdx, std::uint64_t hitKind, void* hitSource);
using FnCompMgrFind_t                = void*(__fastcall*)(void* compMgr, const void* dti, std::uint32_t idx);
using FnHealthMgrGetMaxHp_t          = float(__fastcall*)(void* healthMgr);
using FnCUnitRefGetMgr_t            = void*(__fastcall*)();
using FnCUnitRefAssign_t            = void(__fastcall*)(void* csMgr, void* unit, void* refSlot);
using FnUGuiCraftExecute_t          = void(__fastcall*)(void* uiCraft, std::int32_t count);
using FnRadialCraftCanMake_t         = std::uint8_t(__fastcall*)(std::uint32_t itemId);
using FnRadialCraftSetup_t           = void(__fastcall*)(void* uiCraft, std::uint32_t recipeId, std::int32_t mode);
using FnRadialCraftRun_t             = void(__fastcall*)(void* uiCraft, std::uint8_t craftAll);
using FnUAiEmCalcSearchRate_t        = float(__fastcall*)(void* aiEm, void* unit, std::int32_t sessionIdx, std::uint64_t p4);
using FnSMhNetworkDispatchPkt_t     = void(__fastcall*)(void* sNet, void* pkt, std::uint32_t flags, std::uint32_t p4, std::uint32_t session);
using FnPlMasterSendItemPresentRequest_t = void(__fastcall*)(void* ctrl, std::uint8_t target,
                                                            std::uint16_t item, std::uint8_t count);
using FnPlMasterSendPacket_t = void(__fastcall*)(void* ctrl, void* pkt, std::uint32_t session);
using FnSPlayerEndStick_t           = void(__fastcall*)(void* sPl, void* shell, std::uint8_t flag);
using FnSMhPadRumbleB_t             = void(__fastcall*)(void* sPad, void* p2);
using FnUnitDraw_t                  = void(__fastcall*)(void* fUnit, void* drawCtx);
using FnSCameraDraw_t = void(__fastcall*)(void* sCam, void* drawCtx, void* viewCtx, std::uint32_t passIdx);
using FnSCameraSetActiveCamRaw_t    = void(__fastcall*)(void* sCam, std::int32_t vpIdx, void* cam);
using FnSMhCameraBlendToCam_t       = void(__fastcall*)(void* sMhCam, void* targetCam, const void* blendParam);
using FnSMhCameraReturnToMain_t     = void(__fastcall*)(void* sMhCam, const void* blendParam);
using FnUGuiHudSlingerApplyMsg_t    = void(__fastcall*)(void* gui, void* slingerHolder, std::int32_t mode);
using FnSMhPadGetStick_t            = float(__fastcall*)(void* sPad, std::int32_t stickIdx, std::int32_t padIdx);
using FnSMhPadIsRawBtn_t            = std::uint8_t(__fastcall*)(void* sPad, std::int32_t layerIdx,
                                                             std::uint32_t rawBitMask, std::int32_t padIdx);
using FnSMhMouseIsActionHeldThresh_t = std::uint8_t(__fastcall*)(void* mouse, std::uint32_t actionIdx, float thresh);
using FnSMhPadIsAction_t            = std::uint8_t(__fastcall*)(void* sPad, std::uint32_t actionIdx, std::int32_t padIdx);
using FnCmdRStickSetKbAxes_t        = void(__fastcall*)(void* rStick, std::uint8_t downFlag, std::uint8_t leftFlag,
                                                      std::uint8_t rightFlag, std::uint8_t upFlag);
using FnSPlayerNotifyHitA_t         = void(__fastcall*)(void* sPl, void* target);
using FnSPlayerNotifyHitB_t         = void(__fastcall*)(void* sPl, std::uint32_t drawnFlag);
using FnSQuestAddMonsterDamage_t    = void(__fastcall*)(void* sQuest, std::int32_t monsterId, std::int32_t dmg);
using FnSQuestIncStatAction_t       = void(__fastcall*)(void* sQuest, std::uint32_t idx);
using FnSMhTelemetryRecord_t        = void(__fastcall*)(void* mgr, std::uint32_t idx);
using FnSMhGuiNotify_t              = void(__fastcall*)(void* sGui, std::int32_t notifyId, std::uint8_t p3);
using FnSMhGuiPopup_t               = void(__fastcall*)(void* sGui, std::uint64_t p2, void* p3);
using FnSMhGuiPopup2_t              = void(__fastcall*)(void* sGui, void* p2, void* p3, void* p4, std::uint8_t p5);
using FnSMhGuiItemToast_t           = void(__fastcall*)(void* sGui, void* p2);
using FnSMhGuiOpenStartMenu_t       = void(__fastcall*)(void* sGui, void* p2, void* p3, std::uint64_t p4);
using FnSMhGuiDisplayPopup_t        = void(__fastcall*)(void* sGui, const char* msg, float p3, float p4, std::uint8_t p5, float p6, float p7);
using FnSScreenBlurSetAB_t          = void(__fastcall*)(void* blur, float p2, std::uint32_t p3);
using FnCFadeStart_t               = void(__fastcall*)(void* fade, float duration, float from, float to,
                                                       std::uint32_t startEase, std::uint32_t endEase);
using FnAreaGetRespawnTransform_t  = void(__fastcall*)(void* area, std::int32_t campSlot, float* pos, float* quat);

struct FastTravelMsg48 {
    void* vft;
    void* sender;
    float destPos[4];
    float destQuat[4];
    std::int32_t mode;
    std::uint32_t pad34;
};
static_assert(sizeof(FastTravelMsg48) == 0x38U);
using FnSChatAutoShout_t            = void(__fastcall*)(void* sChat, std::uint32_t shoutId);
using FnSChatShowMsg_t              = void(__fastcall*)(void* sChat, const char* msg, float p3, std::uint32_t p4, std::uint8_t p5);
using FnSChatWideRangeMsg_t         = void(__fastcall*)(void* sChat, std::uint32_t msgKind, std::int32_t playerIdx);
using FnSaveU32_t                   = void(__fastcall*)(void* save, std::uint32_t arg);
using FnSQuestStatI32_t             = void(__fastcall*)(void* sQuest, std::int32_t arg);

// v0.4.0 Engine function typedefs
using FnItemMakeGetEntry_t          = const void*(__fastcall*)(std::uint32_t recipeIdx);
using FnItemMakeGetCount_t          = std::uint32_t(__fastcall*)();
using FnAimRaySetRange_t            = void(__fastcall*)(void* aimRay, const void* rangeParam, std::uint32_t mode, std::uint8_t enable);
using FnAimRaySetTargetHint_t       = std::uint8_t(__fastcall*)(void* aimRay, const float* hitPos3, std::uint8_t isMonster);
using FnAimRayUpdate_t              = void(__fastcall*)(void* aimRay, float dt);
using FnSlingerGetKind_t            = std::int32_t(__fastcall*)(void* slingerHolder, std::uint32_t idx);
using FnBowgunSetSpecialAmmo_t      = void(__fastcall*)(void* wp, std::uint8_t enable);
using FnWeaponU8U32_t               = std::uint8_t(__fastcall*)(void* wp, std::uint32_t idx);
using FnBowCoatingIdxToItemId_t     = std::uint32_t(__fastcall*)(std::int32_t idx);
using FnBowCoatingItemIdToIdx_t     = std::int32_t(__fastcall*)(std::uint32_t itemId);
using FnVecToYawRad_t               = float(__fastcall*)(const float* vec3);
using FnQuantizeAngle_t             = std::uint32_t(__fastcall*)(float deg);
using FnDequantizeAngle_t           = float(__fastcall*)(std::uint32_t idx);
using FnUAiEmGetTarget_t            = void*(__fastcall*)(void* uAiEm);
using FnUAiEmSetTargetCombatState_t = std::uint8_t(__fastcall*)(void* uAiEm, void* pl, std::int32_t state);
using FnSPlayerGetKitchenEffect_t   = void*(__fastcall*)(void* sPl, std::uint64_t steamId);
using FnSPlayerApplyKitchenEffect_t = void(__fastcall*)(void* sPl, void* pl);
using FnKitchenGetBonusI32_t        = std::int32_t(__fastcall*)(const void* kitchenEffect);
using FnCreateInfoCopyFrom_t        = void*(__fastcall*)(void* dst, const void* src);
using FnSafiComputeSetSkillId_t     = std::uint32_t(__fastcall*)(const void* cEquipWork);
using FnLayeredArmorGetEntry_t      = const void*(__fastcall*)(std::uint32_t layeredId);
using FnMantleIsPlus_t              = std::uint8_t(__fastcall*)(std::int32_t mantleId);
using FnActionCtrlGetCurAction_t    = void*(__fastcall*)(void* actCtrl);
using FnUModelGetMotion_t           = void*(__fastcall*)(void* model, std::uint32_t layer);
using FnWeaponGetSharpnessMax_t     = std::int32_t(__fastcall*)(void* wp);
using FnWeaponGetSharpnessLevel_t   = std::uint32_t(__fastcall*)(void* wp);
using FnPlMasterGetMantleMaxTime_t  = float(__fastcall*)(void* ctrl, std::int32_t mantleId);
using FnUEnemyIsConditionActive_t   = std::uint8_t(__fastcall*)(void* enemy, std::int32_t condId);
using FnModoridamaUpdate_t          = std::uint8_t(__fastcall*)(void* act);
using FnAreaGetCampSpawn_t          = void*(__fastcall*)(void* sArea, std::uint32_t campIdx);
using FnSessionToCampSlot_t         = std::int32_t(__fastcall*)(std::int32_t memberIdx);

// v0.4.1 Engine function typedefs (st504 Bugs 2/3/4)
using FnActGestureEval_t            = std::int32_t(__fastcall*)(void* transObj);
using FnGetCurrentAction_t          = const ActionInfoPod*(__fastcall*)(void* unit, std::uint32_t layer);
using FnUPlayerGetAimTargetPos_t    = const float*(__fastcall*)(const void* pl);
using FnSMhUnitGetGroup_t           = void*(__fastcall*)(void* sUnit, std::uint32_t groupIdx);
using FnSkillEquipSlotCtor_t        = void*(__fastcall*)(void* slot0x54);
using FnUPlayerBuildSkillEquip_t    = void(__fastcall*)(const void* pl, void* outEquipBuf);
using FnPlSkillCtrlRebuild_t        = void(__fastcall*)(void* skillCtrl, const void* equipBuf);
using FnSMhUnitNewUnit_t            = void*(__fastcall*)(void* sUnit, const void* dti);
using FnPlCamCtrlGetHubIdx_t        = std::int8_t(__fastcall*)(void* camCtrl, std::uint8_t flag);
using FnPlCamCtrlInit_t             = void(__fastcall*)(void* camCtrl, void* plMaster, void* uPlayer, void* uMhCam, void* cmdCtrl);
using FnCamInterpUpdate_t           = void(__fastcall*)(void* camInterp, std::uint8_t isInit);
using FnUPlayerAttachCamera_t       = void(__fastcall*)(void* uPlayer, void* uMhCam);
using FnUMhCamApplyViewPreset_t     = void(__fastcall*)(void* uMhCam, std::uint32_t presetIdx);
using FnCCamShakeMgrStop_t          = void(__fastcall*)(void* shakeMgr, std::int32_t idx);
using FnPlCamCtrlReadMouseDelta_t   = float*(__fastcall*)(void* camCtrl, float* outVec2);
using FnSMhCamAddShake_t            = std::uint32_t(__fastcall*)(void* sMhCam, const void* param, const float* pos);
using FnCamInterpSetWpTable_t         = void(__fastcall*)(void* camInterp, void* ppWeaponCamSetting);
using FnSCameraWorldToScreen_t        = void*(__fastcall*)(void* outXY, const float* worldPos, std::int32_t viewportIdx);
using FnSMhGuiShowPopIcon_t           = void(__fastcall*)(void* sGui, void* popParam);
using FnSMhNetworkIsOnline_t          = std::uint8_t(__fastcall*)(void* sNet, std::uint32_t session);
using FnUAiEmCombatState_t            = void(__fastcall*)(void* aiEm, std::int32_t state);
using FnCombatMgrIdxU8_t              = std::uint8_t(__fastcall*)(void* cm, std::int32_t idx);
using FnCombatMgrIdxVoid_t            = void(__fastcall*)(void* cm, std::int32_t idx);

// Low-level memory & engine lookup helpers
template <typename T>
inline T& RefAt(void* base, std::size_t off) {
    return *reinterpret_cast<T*>(reinterpret_cast<std::uint8_t*>(base) + off);
}

template <typename T>
inline const T& CRefAt(const void* base, std::size_t off) {
    return *reinterpret_cast<const T*>(reinterpret_cast<const std::uint8_t*>(base) + off);
}

inline void* ReadGlobalPtr(std::uintptr_t base, std::uintptr_t rva) {
    if (!base) return nullptr;
    return *reinterpret_cast<void* const*>(base + rva);
}

template <typename Fn>
inline Fn EngineFn(std::uintptr_t base, std::uintptr_t rva) {
    return reinterpret_cast<Fn>(base + rva);
}

inline bool IsUnitLive(const void* unit) {
    if (!unit) return false;
    return (CRefAt<std::uint8_t>(unit, kOffUnitFlags) & 0x0EU) != 0;
}

inline std::int32_t GetCurrentAreaId(std::uintptr_t base) {
    void* area = ReadGlobalPtr(base, kRvaGlobalSMhArea);
    if (!area) return -1;
    return CRefAt<std::int32_t>(area, kOffSMhAreaAreaId);
}

inline bool IsQuestExiting(std::uintptr_t base) {
    const void* sQuest = ReadGlobalPtr(base, kRvaGlobalSQuest);
    if (!sQuest) return false;
    const auto gen = CRefAt<std::uint32_t>(sQuest, kOffSQuestGeneralState);
    return (gen >= 4U && gen <= 0xCU) || gen == 0xEU || gen == 0x11U || gen == 0x14U ||
           (gen == 2U && CRefAt<std::uint32_t>(sQuest, kOffSQuestState) >= 3U);
}

inline std::uint32_t GetEventDemoState(std::uintptr_t base) {
    void* demo = ReadGlobalPtr(base, kRvaGlobalSEventDemo);
    if (!demo) return 0U;
    return CRefAt<std::uint32_t>(demo, 0x58U);
}

// Safely look up a registered uPlayer* in sPlayer's 24-slot table without dereferencing pl.
inline void* FindRegisteredPlayerBySteamId(const void* sPl, std::uint64_t steamId) {
    if (!sPl) return nullptr;
    for (std::size_t i = 0; i < 24U; ++i) {
        const auto* slot = reinterpret_cast<const std::uint8_t*>(sPl) + 0x50U + i * 0x740U;
        if (CRefAt<std::int32_t>(slot, 0U) >= 0 || CRefAt<std::int32_t>(slot, 4U) >= 0) {
            if (CRefAt<std::uint64_t>(slot - 8, 0U) == steamId) {
                return CRefAt<void*>(slot, 8U);
            }
        }
    }
    return nullptr;
}

} // namespace mhw_ally
