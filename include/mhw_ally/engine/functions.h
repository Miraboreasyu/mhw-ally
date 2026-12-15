#pragma once

// ============================================================================
//  MHW:I 15.23 Engine Call Targets & Function Typedefs
// ============================================================================

#include <cstddef>
#include <cstdint>

namespace mhw_ally {

constexpr std::uintptr_t kRvaFnSTimeRebuildEffects = 0x1B81DA0U;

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
constexpr std::uintptr_t kRvaFnCopyHudNotification = 0x24B980U;
constexpr std::uintptr_t kRvaFnHudShowNotification = 0x1D94D30U;
constexpr std::uintptr_t kRvaFnCameraEventParticipant = 0x1B41F30U;
constexpr std::uintptr_t kRvaFnRespawnAudioEvent = 0x2300900U;
constexpr std::uintptr_t kRvaFnRespawnAudioTransition = 0x2300420U;
constexpr std::uintptr_t kRvaFnCameraShakeConstruct = 0x289B70U;
constexpr std::uintptr_t kRvaFnCameraShakeDestroy = 0x289CD0U;
constexpr std::uintptr_t kRvaFnCameraShakeClear = 0x28A610U;
constexpr std::uintptr_t kRvaFnCameraShakeSelect = 0x28A2A0U;
constexpr std::uintptr_t kRvaFnFindCompanion = 0x1B32E40U;
constexpr std::uintptr_t kRvaFnCameraEventCompanion = 0x1B39640U;
constexpr std::uintptr_t kRvaFnCameraEventOtherCompanions = 0x1B39770U;
constexpr std::uintptr_t kRvaFnApplyHudOperation = 0x1AD5640U;
constexpr std::uintptr_t kRvaFnActorBgm = 0x1B977A0U;
constexpr std::uintptr_t kRvaFnPlMasterVftEndFrame       = 0x1196A80U; // cHumanControllerPlMaster endFrame slot (vft[9])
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
constexpr std::uintptr_t kRvaFnUMhGuiDraw                     = 0x1FB59F0U; // void(void* uMhGui, void* drawCtx) (uMhGUI::draw vft[+0x60])
constexpr std::uintptr_t kRvaFnCGuiDraw                       = 0x2353030U; // void(void* cGui, void* drawCtx) (cGUI::draw vft[+0x60])
constexpr std::uintptr_t kRvaFnCGuiObjSetHide                 = 0x2343310U; // void(void* cGuiObj, std::uint8_t hide)
constexpr std::uintptr_t kRvaFnSceneViewCtxSyncStageVol       = 0x255D770U; // void(void* viewCtx) (cSceneViewContext::syncStageVolumetric)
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
constexpr std::uintptr_t kRvaFnSFadeMove = 0x1A8A7F0U;
constexpr std::uintptr_t kRvaFnCFadeConstruct           = 0x0FCC180U;
constexpr std::uintptr_t kRvaFnCFadeDestroy             = 0x0FCC210U;
constexpr std::uintptr_t kRvaFnCFadeConfigure           = 0x0FCC390U;
constexpr std::uintptr_t kRvaFnCFadeStop                = 0x0FCC460U;
constexpr std::uintptr_t kRvaFnCFadeAdvance             = 0x0FCC650U;
constexpr std::uintptr_t kRvaFnPlMasterWideRange         = 0x119F9D0U; // void(PlMaster*)
constexpr std::uintptr_t kRvaFnCatEntrustHasSkill        = 0x11C4680U;
constexpr std::uintptr_t kRvaFnCatEntrustApply           = 0x0ADE350U;
constexpr std::uintptr_t kRvaFnUPlayerHealHp             = 0x1F628C0U;
constexpr std::uintptr_t kRvaFnGetSkillDisplayName       = 0x0ED17A0U;
constexpr std::uintptr_t kRvaFnGetUiMessageText          = 0x18BBDB0U;
constexpr std::uintptr_t kRvaFnFormatUiString256         = 0x03052C0U;
constexpr std::uintptr_t kRvaFnPouchCampHudRefresh      = 0x1ADFF80U;
constexpr std::uintptr_t kRvaFnModifyPouchSlots        = 0x1895930U;
constexpr std::uintptr_t kRvaFnPopPickDequeue = 0x12E25E0U;
constexpr std::uintptr_t kRvaFnPopPickHasItem = 0x12E25C0U;
constexpr std::uintptr_t kRvaFnPopPickQuestCredit = 0x1B74020U;
constexpr std::uintptr_t kRvaFnPopPickPouchFullSwap = 0x1894CA0U;
constexpr std::uintptr_t kRvaFnPopPickRandom = 0x2174E30U;
constexpr std::uintptr_t kRvaFnPopPickPeek = 0x12E2590U;
constexpr std::uintptr_t kRvaFnNativeCarveCommit = 0x0AFE790U;
constexpr std::uintptr_t kRvaFnCarveGuidingLandsLure = 0x134A110U;
constexpr std::uintptr_t kRvaFnGatherDisable = 0x1CF3E00U;
constexpr std::uintptr_t kRvaFnGatherDeactivate = 0x1CEC550U;
constexpr std::uintptr_t kRvaFnCaptureClearDisplay = 0x0303BD0U;
constexpr std::uintptr_t kRvaFnPlayerSetupVisual = 0x12F98F0U;
constexpr std::uintptr_t kRvaFnCaptureOperation = 0x119BF50U;
constexpr std::uintptr_t kRvaFnResolveActionPlayer = 0x1782090U;
constexpr std::uintptr_t kRvaFnSoundQuestActive = 0x1B58A00U;
constexpr std::uintptr_t kRvaFnSoundQuestId = 0x1B57A10U;
constexpr std::uintptr_t kRvaFnUAiEmCombatPrework          = 0x1BA58C0U;
constexpr std::uintptr_t kRvaFnUPlayerTargetedEmAt         = 0x2038F30U;
constexpr std::uintptr_t kRvaFnSPlayerGetLocalPlayerAt     = 0x1B42430U;
constexpr std::uintptr_t kRvaFnSMhNetworkResolveSession    = 0x1B0DEE0U;
constexpr std::uintptr_t kRvaFnMonsterNoticeGate          = 0x05DC320U;
constexpr std::uintptr_t kRvaFnSendCombatStatePacket      = 0x1B0E2B0U;
constexpr std::uintptr_t kRvaFnSMhNetworkLocalMember      = 0x1B007F0U;
constexpr std::uintptr_t kRvaFnCombatMgrResetRemoteAggro  = 0x1681CC0U;
constexpr std::uintptr_t kRvaFnCombatMgrAddAggro          = 0x1680E40U;

// SubDisplay & Independent SceneViewContext engine functions (verified 15.23)
constexpr std::uintptr_t kRvaFnIsDx11                     = 0x24E9620U; // bool()
constexpr std::uintptr_t kRvaFnIsDx12                     = 0x24E9630U; // bool()
constexpr std::uintptr_t kRvaFnDrawCtxBeginSubScope       = 0x23C3410U; // void(void* drawCtx, u32 id, const char* name)
constexpr std::uintptr_t kRvaFnDrawCtxEndSubScope         = 0x23CA730U; // void(void* drawCtx)
constexpr std::uintptr_t kRvaFnSurfaceAlloc               = 0x25539F0U; // void*(size_t size)
constexpr std::uintptr_t kRvaFnDx12SwapSurfaceCtor        = 0x24E6C50U; // void*(void* mem, const u64 rtvs[3], void* const res[3], u32 fmt)
constexpr std::uintptr_t kRvaFnDx11SwapSurfaceCtor        = 0x25527B0U; // void*(void* mem, void* d3d11Tex2d)
constexpr std::uintptr_t kRvaFnSurfaceRelease             = 0x2554F90U; // void(void* surface)
constexpr std::uintptr_t kRvaFnRenderTargetAlloc          = 0x239BA30U; // void*(size_t size, u32 align)
constexpr std::uintptr_t kRvaFnRenderTargetCtor           = 0x239B2B0U; // void*(void* mem, void* surface, const u32 sizeWH[2])
constexpr std::uintptr_t kRvaFnSceneViewCtxAlloc          = 0x255C6B0U; // void*(size_t size, u32 align)
constexpr std::uintptr_t kRvaFnSceneViewCtxCtor           = 0x255BA70U; // void*(void* mem, const void* desc0x1C)
constexpr std::uintptr_t kRvaFnSceneViewCtxSetScale       = 0x255D700U; // void(void* viewCtx, float scale)

constexpr std::uintptr_t kRvaRetPlMasterPreMoveReqGesture = 0x11A388DU; // exact ret RVA of call 0x1420449D0 in PlMaster::preMove (auto-sheathe loop)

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

using FnRenderBackendPred_t           = std::uint8_t(__fastcall*)();
using FnDrawCtxBeginSubScope_t        = void(__fastcall*)(void* drawCtx, std::uint32_t id, const char* name);
using FnDrawCtxEndSubScope_t          = void(__fastcall*)(void* drawCtx);
using FnSurfaceAlloc_t                = void*(__fastcall*)(std::size_t size);
using FnDx12SwapSurfaceCtor_t         = void*(__fastcall*)(void* mem, const std::uint64_t* rtvHandles3,
                                                           void* const* resources3, std::uint32_t fmtOrZero);
using FnDx11SwapSurfaceCtor_t         = void*(__fastcall*)(void* mem, void* d3d11Tex2d);
using FnSurfaceRelease_t              = void(__fastcall*)(void* surface);
using FnRenderTargetAlloc_t           = void*(__fastcall*)(std::size_t size, std::uint32_t align);
using FnRenderTargetCtor_t            = void*(__fastcall*)(void* mem, void* surface, const std::uint32_t* sizeWH2);
using FnSceneViewCtxAlloc_t           = void*(__fastcall*)(std::size_t size, std::uint32_t align);
using FnSceneViewCtxCtor_t            = void*(__fastcall*)(void* mem, const void* desc0x1C);
using FnSceneViewCtxSetScale_t        = void(__fastcall*)(void* viewCtx, float scale);
using FnSMhRenderResolveDisplay_t     = void(__fastcall*)(void* sMhRender, void* drawCtx, std::uint32_t displayIdx);
using FnRenderDevicePresent_t         = std::uint8_t(__fastcall*)(void* device, std::uint32_t syncInterval,
                                                                  std::uint8_t flags);


} // namespace mhw_ally
