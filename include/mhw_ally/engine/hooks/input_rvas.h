#pragma once

// ============================================================================
//  MHW:I 15.23 Hook RVAs — Pad, Keyboard, Mouse & Command Input
// ============================================================================

#include <cstdint>

namespace mhw_ally {

constexpr std::uintptr_t kRvaHookCanEvalTransitions      = 0x118D510U; // u8(cHumanController*)
constexpr std::uintptr_t kRvaHookPadRawDown = 0x1B16380U;
constexpr std::uintptr_t kRvaHookPadRawRepeat = 0x1B163B0U;
constexpr std::uintptr_t kRvaHookPadRawTrigger = 0x1B16420U;
constexpr std::uintptr_t kRvaHookPadRawTriggerOnly = 0x1B16490U;
constexpr std::uintptr_t kRvaHookPadActionDown = 0x1B16640U;
constexpr std::uintptr_t kRvaHookPadActionRelease = 0x1B167A0U;
constexpr std::uintptr_t kRvaHookPadActionRepeat = 0x1B16800U;
constexpr std::uintptr_t kRvaHookPadActionTrigger = 0x1B16860U;
constexpr std::uintptr_t kRvaHookPadSetInputMask = 0x1B16F80U;
constexpr std::uintptr_t kRvaHookPadSetUiMask = 0x1B16FE0U;
constexpr std::uintptr_t kRvaHookMouseActionHeld = 0x0489030U;
constexpr std::uintptr_t kRvaHookMouseRawActionTrigger = 0x0489670U;
constexpr std::uintptr_t kRvaHookKbActionDown = 0x0485AA0U;
constexpr std::uintptr_t kRvaHookKbActionTrigger = 0x0485D40U;
constexpr std::uintptr_t kRvaHookKbActionRelease = 0x0485AF0U;
constexpr std::uintptr_t kRvaHookKbActionRepeat = 0x0485B40U;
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
constexpr std::uintptr_t kRvaHookPadLeftMagnitude = 0x1B15C90U;
constexpr std::uintptr_t kRvaHookPadLeftX = 0x1B15DA0U;
constexpr std::uintptr_t kRvaHookPadLeftY = 0x1B15E70U;
constexpr std::uintptr_t kRvaHookPadLeftTrigger = 0x1B15F40U;
constexpr std::uintptr_t kRvaHookPadRightMagnitude = 0x1B15FD0U;
constexpr std::uintptr_t kRvaHookPadRightX = 0x1B160E0U;
constexpr std::uintptr_t kRvaHookPadRightY = 0x1B161B0U;
constexpr std::uintptr_t kRvaHookPadRightTrigger = 0x1B16280U;
constexpr std::uintptr_t kRvaHookPadRawDownFallback = 0x1B16310U;
constexpr std::uintptr_t kRvaHookPadActionHeld = 0x1B166A0U;
constexpr std::uintptr_t kRvaHookSMhPadMove = 0x1B168C0U;
constexpr std::uintptr_t kRvaHookSMhPadRumbleB           = 0x1B16EE0U; // void(sMhPad*, void* p2)
constexpr std::uintptr_t kRvaHookScopeMouseWheelRead = 0x2147597U;
constexpr std::uintptr_t kRvaHookScopeMouseWheelScale = 0x2147619U;
constexpr std::uintptr_t kRvaHookControllerValueView = 0x12FDEC8U;
constexpr std::uintptr_t kRvaHookControllerPostCommandActor = 0x118E3BBU;
constexpr std::uintptr_t kRvaHookPlMasterReadPad = 0x11A9C50U;
constexpr std::uintptr_t kRvaHookCmdRStickSetKbAxes       = 0x122E270U;

} // namespace mhw_ally
