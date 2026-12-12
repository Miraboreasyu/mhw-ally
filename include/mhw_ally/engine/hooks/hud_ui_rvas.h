#pragma once

// ============================================================================
//  MHW:I 15.23 Hook RVAs — HUD, GUI, Chat & Radial Menus
// ============================================================================

#include <cstdint>

namespace mhw_ally {

constexpr std::uintptr_t kRvaHookCopyHudNotification = 0x1AE55C2U;
constexpr std::uintptr_t kRvaHookReceiveHudNotification = 0x1AD4B70U;
constexpr std::uintptr_t kRvaHookHudEventCode = 0x1AE8130U;
constexpr std::uintptr_t kRvaHookHudMessage = 0x1FB7D30U;
constexpr std::uintptr_t kRvaHookHudTutorialMessage = 0x1E60A90U;
constexpr std::uintptr_t kRvaHookHudTutorialPartsMessage = 0x1E61FD0U;
constexpr std::uintptr_t kRvaHookScheduleHudOperation = 0x1AE7490U;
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
constexpr std::uintptr_t kRvaHookURadialBlurFilterDraw    = 0x2481900U; // void(void* fUnit, void* drawCtx)
constexpr std::uintptr_t kRvaHookUGuiHudSlingerApplyMsg       = 0x1E5AE00U; // void(void* gui, void* slingerHolder, int32_t mode)
constexpr std::uintptr_t kRvaHookSMhGuiHidePopIcon        = 0x1AD94B0U; // void(void* sGui) (DirectReplace)
constexpr std::uintptr_t kRvaHookSMhGuiShowPopIcon        = 0x1AE9260U; // void(void* sGui, void* popParam)
constexpr std::uintptr_t kRvaHookUMhGuiMove                   = 0x1FB6A70U; // void(void*) (uMhGUI::move)
constexpr std::uintptr_t kRvaHookUMhGuiMoveAfter              = 0x1FB72D0U; // void(void*) (uMhGUI::moveAfter)
constexpr std::uintptr_t kRvaHookSMhGuiProcessRadialItem      = 0x1AEA0F0U; // void(void*) (sMhGUI::processRadialItem)
constexpr std::uintptr_t kRvaHookSMhGuiUpdateItemBar          = 0x1AE99C0U; // void(void*) (sMhGUI::updateItemBar)
constexpr std::uintptr_t kRvaHookStatusSideBarLoadStartMenu   = 0x1EE7AB0U; // void(void* uGUIStatusSideBar)
constexpr std::uintptr_t kRvaHookStatusSideBarRefresh         = 0x1EEBB20U; // void(void* uGUIStatusSideBar)
constexpr std::uintptr_t kRvaHookSaveSetTutorialBit      = 0x1360DA0U; // void(cUserData*, u32 bit) (isolate host save bit during ally Wyvernblast)
constexpr std::uintptr_t kRvaHookSMhGuiSelectAmmoItem    = 0x1ADEA90U; // void(sMhGUI*, u32 ammoItemId)
constexpr std::uintptr_t kRvaHookHudItemWinPaintAmmo     = 0x1E2E850U;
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
constexpr std::uintptr_t kRvaHookSChatAutoShoutout       = 0x1A52450U; // void(sChat*, u32 shoutId)
constexpr std::uintptr_t kRvaHookSChatShowMessage        = 0x1A540D0U; // void(sChat*, const char* msg, float p3, u32 p4, u8 p5)
constexpr std::uintptr_t kRvaHookSChatWideRangeMsg       = 0x1A55880U; // void(sChat*, u32 msgKind, int32_t playerIdx)
constexpr std::uintptr_t kRvaHookSChatWishlistProgress   = 0x1A55E20U; // void(sChat*, int32_t slot, int32_t cur, int32_t req, u32 item, u8 done)
constexpr std::uintptr_t kRvaHookPouchCampHudRefresh    = 0x18955B5U;
constexpr std::uintptr_t kRvaHookPouchCampHudRefreshFn  = 0x1ADFF80U;
constexpr std::uintptr_t kRvaHookApplyPouchHudRefresh   = 0x1AD5040U;
constexpr std::uintptr_t kRvaHookRadialShortcutRefresh  = 0x10AB3D0U;
constexpr std::uintptr_t kRvaHookRadialItemController = 0x1AEA217U;
constexpr std::uintptr_t kRvaHookItemHudController = 0x1E2B6B2U;
constexpr std::uintptr_t kRvaHookPopIconController = 0x0283C7DU;
constexpr std::uintptr_t kRvaHookAreaHintController = 0x0286294U;
constexpr std::uintptr_t kRvaHookPopIconView = 0x0283C64U;
constexpr std::uintptr_t kRvaHookAreaHintView = 0x0286289U;
constexpr std::uintptr_t kRvaHookItemHudView = 0x1E2B6A7U;
constexpr std::uintptr_t kRvaHookPopIconUpdate = 0x0283C50U;
constexpr std::uintptr_t kRvaHookViewedAssistChat = 0x11B2F5CU;
constexpr std::uintptr_t kRvaHookGuiTransitionCopy = 0x0259080U;
constexpr std::uintptr_t kRvaHookTransitionAction = 0x1786A80U;
constexpr std::uintptr_t kRvaHookGuiTransitionQueueDefault = 0x1786DB8U;
constexpr std::uintptr_t kRvaHookGuiTransitionQueueAlternate = 0x1786DBFU;
constexpr std::uintptr_t kRvaHookGuiTransitionOpen = 0x1AD9DC9U;
constexpr std::uintptr_t kRvaHookHudStatusController = 0x1D9EE28U;
constexpr std::uintptr_t kRvaHookHudSelectionController = 0x1E249B2U;
constexpr std::uintptr_t kRvaHookSActBtnHudReset = 0x0CE4680U;
constexpr std::uintptr_t kRvaHookSActBtnHudSetVis = 0x0CE4780U;
constexpr std::uintptr_t kRvaHookSMhGuiActBtnCycleIcon = 0x1AE4230U;
constexpr std::uintptr_t kRvaHookSOtomoActBtnPopup = 0x1B37640U;
constexpr std::uintptr_t kRvaHookPopupCompanionCheck = 0x1B3767EU;
constexpr std::uintptr_t kRvaHookPopupCompanionUse = 0x1B376A9U;

} // namespace mhw_ally
