// ============================================================================
//  Input Hooks (Pad, Keyboard, Mouse, Command Controller & GUI Input)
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
#include "mhw_ally/engine/hooks/input_rvas.h"
#include "mhw_ally/engine/hooks/player_combat_rvas.h"

#include <cmath>

namespace mhw_ally {

namespace {

constexpr std::uint8_t kPrologueScopeMouseWheelRead[5] = {0xE8, 0xF4, 0x12, 0x34, 0xFE};

constexpr std::uint8_t kPrologueScopeMouseWheelScale[5] = {0xE8, 0x72, 0x12, 0x34, 0xFE};

constexpr std::uint8_t kPrologueControllerValueView[5] = {0xE8, 0xD3, 0x4E, 0x84, 0x00};

constexpr std::uint8_t kPrologueControllerPostCommandActor[5] = {0xE8, 0xE0, 0x49, 0x9B, 0x00};

constexpr std::uint8_t kProloguePlMasterReadPad[15] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x10, 0x48, 0x89, 0x68, 0x18, 0x48, 0x89, 0x70, 0x20
};

constexpr std::uint8_t kPrologueCanEvalTransitions[16] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x91, 0x90, 0x0D, 0x00, 0x00, 0x48, 0x8B, 0xD9
};

constexpr std::uint8_t kProloguePadRawDown[15] = {
    0x41, 0x8B, 0xC1, 0x4C, 0x69, 0xD0, 0xD0, 0x08, 0x00, 0x00, 0x8B, 0xC2, 0x4C, 0x03, 0xD1
};

constexpr std::uint8_t kProloguePadRawRepeat[16] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x41, 0x8B, 0xC1, 0x4C, 0x69, 0xD0, 0xD0, 0x08, 0x00, 0x00
};

constexpr std::uint8_t kProloguePadRawTrigger[19] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x41, 0x8B, 0xC1, 0x41, 0x8B, 0xD8, 0x4C, 0x69, 0xD0, 0xD0, 0x08, 0x00, 0x00
};

constexpr std::uint8_t kProloguePadRawTriggerOnly[15] = {
    0x41, 0x8B, 0xC1, 0x4C, 0x69, 0xD0, 0xD0, 0x08, 0x00, 0x00, 0x8B, 0xC2, 0x4C, 0x03, 0xD1
};

constexpr std::uint8_t kProloguePadUiDown[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18
};

constexpr std::uint8_t kProloguePadUiTrigger[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18
};

constexpr std::uint8_t kProloguePadActionDown[15] = {
    0x41, 0x8B, 0xC0, 0x4C, 0x8B, 0xC9, 0x4C, 0x69, 0xC0, 0xD0, 0x08, 0x00, 0x00, 0x85, 0xD2
};

constexpr std::uint8_t kProloguePadActionRelease[15] = {
    0x41, 0x8B, 0xC0, 0x4C, 0x8B, 0xC9, 0x4C, 0x69, 0xC0, 0xD0, 0x08, 0x00, 0x00, 0x85, 0xD2
};

constexpr std::uint8_t kProloguePadActionRepeat[15] = {
    0x41, 0x8B, 0xC0, 0x4C, 0x8B, 0xC9, 0x4C, 0x69, 0xC0, 0xD0, 0x08, 0x00, 0x00, 0x85, 0xD2
};

constexpr std::uint8_t kProloguePadActionTrigger[15] = {
    0x41, 0x8B, 0xC0, 0x4C, 0x8B, 0xC9, 0x4C, 0x69, 0xC0, 0xD0, 0x08, 0x00, 0x00, 0x85, 0xD2
};

constexpr std::uint8_t kProloguePadSetInputMask[16] = {
    0x44, 0x8B, 0xCA, 0x41, 0x8B, 0xC0, 0x48, 0x69, 0xD0, 0xD0, 0x08, 0x00, 0x00, 0x48, 0x03, 0xD1
};

constexpr std::uint8_t kProloguePadSetUiMask[16] = {
    0x8B, 0xC2, 0x48, 0x69, 0xD0, 0xD0, 0x08, 0x00, 0x00, 0x8B, 0x84, 0x0A, 0x58, 0x0E, 0x00, 0x00
};

constexpr std::uint8_t kProloguePadSetRepeat[16] = {
    0x8B, 0x44, 0x24, 0x28, 0x4C, 0x69, 0xC0, 0x1A, 0x01, 0x00, 0x00, 0x8B, 0xC2, 0x4C, 0x03, 0xC0
};

constexpr std::uint8_t kPrologueMouseActionHeld[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x0F, 0x29, 0x74, 0x24, 0x20
};

constexpr std::uint8_t kPrologueMouseRawActionTrigger[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18
};

constexpr std::uint8_t kPrologueKbActionDown[17] = {
    0x4C, 0x8B, 0x05, 0xB1, 0xEA, 0xD3, 0x04, 0x4C, 0x8B, 0xC9, 0x41, 0x8B, 0x80, 0x58, 0x0E, 0x00, 0x00
};

constexpr std::uint8_t kPrologueKbActionTrigger[17] = {
    0x4C, 0x8B, 0x05, 0x11, 0xE8, 0xD3, 0x04, 0x4C, 0x8B, 0xC9, 0x41, 0x8B, 0x80, 0x58, 0x0E, 0x00, 0x00
};

constexpr std::uint8_t kPrologueKbActionRelease[17] = {
    0x4C, 0x8B, 0x05, 0x61, 0xEA, 0xD3, 0x04, 0x4C, 0x8B, 0xC9, 0x41, 0x8B, 0x80, 0x58, 0x0E, 0x00, 0x00
};

constexpr std::uint8_t kPrologueKbActionRepeat[17] = {
    0x4C, 0x8B, 0x05, 0x11, 0xEA, 0xD3, 0x04, 0x4C, 0x8B, 0xC9, 0x41, 0x8B, 0x80, 0x58, 0x0E, 0x00, 0x00
};

constexpr std::uint8_t kPrologueKbUiDown[14] = {
    0x48, 0x8B, 0x05, 0x31, 0xEB, 0xD3, 0x04, 0xF6, 0x80, 0x68, 0x0E, 0x00, 0x00, 0x01
};

constexpr std::uint8_t kPrologueKbUiTrigger[14] = {
    0x48, 0x8B, 0x05, 0xD1, 0xE8, 0xD3, 0x04, 0xF6, 0x80, 0x68, 0x0E, 0x00, 0x00, 0x01
};

constexpr std::uint8_t kPrologueMouseRawDown[14] = {
    0x4C, 0x8B, 0x05, 0xD1, 0xB4, 0xD3, 0x04, 0x41, 0x8B, 0x80, 0x58, 0x0E, 0x00, 0x00
};

constexpr std::uint8_t kPrologueMouseRawRelease[14] = {
    0x4C, 0x8B, 0x05, 0xB1, 0xB3, 0xD3, 0x04, 0x41, 0x8B, 0x80, 0x58, 0x0E, 0x00, 0x00
};

constexpr std::uint8_t kPrologueMouseRawRepeat[14] = {
    0x4C, 0x8B, 0x05, 0xE1, 0xB2, 0xD3, 0x04, 0x41, 0x8B, 0x80, 0x58, 0x0E, 0x00, 0x00
};

constexpr std::uint8_t kPrologueMouseRawTrigger[14] = {
    0x4C, 0x8B, 0x05, 0x31, 0xB0, 0xD3, 0x04, 0x41, 0x8B, 0x80, 0x58, 0x0E, 0x00, 0x00
};

constexpr std::uint8_t kPrologueKbActionHeld[14] = {
    0x4C, 0x8B, 0x05, 0xF1, 0xEA, 0xD3, 0x04, 0x41, 0x8B, 0x80, 0x58, 0x0E, 0x00, 0x00
};

constexpr std::uint8_t kPrologueKbRawActionTrigger[18] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x44, 0x8B, 0xDA, 0x48, 0x8B, 0xD9, 0x48, 0x8B, 0x15, 0x86, 0xE8, 0xD3, 0x04
};

constexpr std::uint8_t kPrologueMouseActionDown[14] = {
    0x48, 0x83, 0xEC, 0x08, 0x4C, 0x8B, 0xC9, 0x48, 0x8B, 0x0D, 0x9A, 0xB4, 0xD3, 0x04
};

constexpr std::uint8_t kPrologueMouseActionRelease[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x4C, 0x8B, 0xC9, 0x48, 0x8B, 0x0D, 0x79, 0xB3, 0xD3, 0x04
};

constexpr std::uint8_t kPrologueMouseActionRepeat[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x4C, 0x8B, 0xC9, 0x48, 0x8B, 0x0D, 0xA9, 0xB2, 0xD3, 0x04
};

constexpr std::uint8_t kPrologueMouseActionTrigger[14] = {
    0x48, 0x83, 0xEC, 0x08, 0x4C, 0x8B, 0x05, 0xFD, 0xAF, 0xD3, 0x04, 0x4C, 0x8B, 0xC9
};

constexpr std::uint8_t kPrologueGuiPadUpdate[16] = {
    0x40, 0x57, 0x48, 0x83, 0xEC, 0x50, 0x48, 0x8B, 0xF9, 0x48, 0x8D, 0x91, 0x60, 0x1D, 0x00, 0x00
};

constexpr std::uint8_t kPrologueCameraInputUpdate[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20
};

constexpr std::uint8_t kPrologueGuiControllerInput[16] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x68, 0x20, 0x41, 0x56, 0x48, 0x81, 0xEC, 0xB0, 0x00, 0x00, 0x00
};

constexpr std::uint8_t kPrologueGuiKeyboardInput[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x48, 0x89, 0x74, 0x24, 0x20
};

constexpr std::uint8_t kPrologueGuiCursorInput[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18
};

constexpr std::uint8_t kProloguePadLeftMagnitude[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};

constexpr std::uint8_t kProloguePadLeftX[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};

constexpr std::uint8_t kProloguePadLeftY[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};

constexpr std::uint8_t kProloguePadLeftTrigger[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};

constexpr std::uint8_t kProloguePadRightMagnitude[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};

constexpr std::uint8_t kProloguePadRightX[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};

constexpr std::uint8_t kProloguePadRightY[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};

constexpr std::uint8_t kProloguePadRightTrigger[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};

constexpr std::uint8_t kProloguePadRawDownFallback[16] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x41, 0x8B, 0xC1, 0x4C, 0x69, 0xD0, 0xD0, 0x08, 0x00, 0x00
};

constexpr std::uint8_t kProloguePadResetRepeat[16] = {
    0x8B, 0xC2, 0x48, 0x81, 0xC1, 0xF0, 0x11, 0x00, 0x00, 0x48, 0x69, 0xD0, 0xD0, 0x08, 0x00, 0x00
};

constexpr std::uint8_t kPrologueKeyboardMove[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20
};

constexpr std::uint8_t kProloguePadActionHeld[16] = {
    0x44, 0x8B, 0xD2, 0x4C, 0x8B, 0xC1, 0x85, 0xD2, 0x75, 0x5E, 0x8B, 0x81, 0xAC, 0x0B, 0x00, 0x00
};

constexpr std::uint8_t kPrologueSMhPadMove[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18
};

constexpr std::uint8_t kPrologueSMhPadRumbleB[16] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x48, 0x8B, 0xFA
};

constexpr std::uint8_t kPrologueCmdCtrlCalcStickDir[19] = {
    0x4C, 0x8B, 0xDC, 0x49, 0x89, 0x7B, 0x18, 0x55, 0x49, 0x8D, 0x6B, 0xE8, 0x48, 0x81, 0xEC, 0x10, 0x01, 0x00, 0x00
};

constexpr std::uint8_t kPrologueCmdRStickSetKbAxes[16] = {
    0xF3, 0x0F, 0x10, 0x15, 0xF8, 0x1B, 0xC2, 0x01, 0x45, 0x84, 0xC0, 0x74, 0x05, 0x0F, 0x28, 0xCA
};

InlineHook g_hk_can_eval_trans;

InlineHook g_hk_scope_mouse_wheel_read;

InlineHook g_hk_scope_mouse_wheel_scale;

InlineHook g_hk_controller_value_view;

InlineHook g_hk_controller_post_command_actor;

InlineHook g_hk_pad_raw_down;

InlineHook g_hk_pad_raw_repeat;

InlineHook g_hk_pad_raw_trigger;

InlineHook g_hk_pad_raw_trigger_only;

InlineHook g_hk_pad_ui_down;

InlineHook g_hk_pad_ui_trigger;

InlineHook g_hk_pad_action_down;

InlineHook g_hk_pad_action_release;

InlineHook g_hk_pad_action_repeat;

InlineHook g_hk_pad_action_trigger;

InlineHook g_hk_pad_set_input_mask;

InlineHook g_hk_pad_set_ui_mask;

InlineHook g_hk_pad_set_repeat;

InlineHook g_hk_mouse_action_held;

InlineHook g_hk_mouse_raw_action_trigger;

InlineHook g_hk_kb_action_down;

InlineHook g_hk_kb_action_trigger;

InlineHook g_hk_kb_action_release;

InlineHook g_hk_kb_action_repeat;

InlineHook g_hk_kb_ui_down;

InlineHook g_hk_kb_ui_trigger;

InlineHook g_hk_mouse_raw_down;

InlineHook g_hk_mouse_raw_release;

InlineHook g_hk_mouse_raw_repeat;

InlineHook g_hk_mouse_raw_trigger;

InlineHook g_hk_kb_action_held;

InlineHook g_hk_kb_raw_action_trigger;

InlineHook g_hk_mouse_action_down;

InlineHook g_hk_mouse_action_release;

InlineHook g_hk_mouse_action_repeat;

InlineHook g_hk_mouse_action_trigger;

InlineHook g_hk_gui_pad_update;

InlineHook g_hk_camera_input_update;

InlineHook g_hk_gui_controller_input;

InlineHook g_hk_gui_keyboard_input;

InlineHook g_hk_gui_cursor_input;

InlineHook g_hk_pad_left_magnitude;

InlineHook g_hk_pad_left_x;

InlineHook g_hk_pad_left_y;

InlineHook g_hk_pad_left_trigger;

InlineHook g_hk_pad_right_magnitude;

InlineHook g_hk_pad_right_x;

InlineHook g_hk_pad_right_y;

InlineHook g_hk_pad_right_trigger;

InlineHook g_hk_pad_raw_down_fallback;

InlineHook g_hk_pad_reset_repeat;

InlineHook g_hk_keyboard_move;

InlineHook g_hk_pad_action_held;

InlineHook g_hk_smhpad_move;

InlineHook g_hk_smhpad_rumble_b;

InlineHook g_hk_cmd_ctrl_calc_stick_dir;

InlineHook g_hk_cmd_rstick_set_kb_axes;

InlineHook g_hk_plmaster_read_pad;

FnVoidPtr_t g_orig_plmaster_read_pad = nullptr;

using FnPadSetMask = void(__fastcall*)(void*, std::uint32_t, std::uint32_t);

using FnPadSetRepeat = void(__fastcall*)(void*, std::uint32_t, float, std::uint32_t, std::uint32_t);

FnSMhPadIsRawBtn_t g_orig_pad_raw_down = nullptr;

FnSMhPadIsRawBtn_t g_orig_pad_raw_repeat = nullptr;

FnSMhPadIsRawBtn_t g_orig_pad_raw_trigger = nullptr;

FnSMhPadIsRawBtn_t g_orig_pad_raw_trigger_only = nullptr;

FnSMhPadIsAction_t g_orig_pad_ui_down = nullptr;

FnSMhPadIsAction_t g_orig_pad_ui_trigger = nullptr;

FnSMhPadIsAction_t g_orig_pad_action_down = nullptr;

FnSMhPadIsAction_t g_orig_pad_action_release = nullptr;

FnSMhPadIsAction_t g_orig_pad_action_repeat = nullptr;

FnSMhPadIsAction_t g_orig_pad_action_trigger = nullptr;

FnPadSetMask g_orig_pad_set_input_mask = nullptr;

FnVoidPtrU32_t g_orig_pad_set_ui_mask = nullptr;

FnPadSetRepeat g_orig_pad_set_repeat = nullptr;

using FnMouseActionHeld = std::uint8_t(__fastcall*)(void*, std::uint32_t, float);

FnMouseActionHeld g_orig_mouse_action_held = nullptr;

FnSMhKbMouseAction_t g_orig_mouse_raw_action_trigger = nullptr;

FnVoidPtr_t g_orig_gui_pad_update = nullptr;

FnVoidPtr_t g_orig_camera_input_update = nullptr;

FnVoidPtr_t g_orig_gui_controller_input = nullptr;

using FnGuiInputResult = std::uint64_t(__fastcall*)(void*);

FnGuiInputResult g_orig_gui_keyboard_input = nullptr;

FnUPlayerU8_t g_orig_gui_cursor_input = nullptr;

FnSMhPadGetStick_t g_orig_pad_left_magnitude = nullptr;

FnSMhPadGetStick_t g_orig_pad_left_x = nullptr;

FnSMhPadGetStick_t g_orig_pad_left_y = nullptr;

FnSMhPadGetStick_t g_orig_pad_left_trigger = nullptr;

FnSMhPadGetStick_t g_orig_pad_right_magnitude = nullptr;

FnSMhPadGetStick_t g_orig_pad_right_x = nullptr;

FnSMhPadGetStick_t g_orig_pad_right_y = nullptr;

FnSMhPadGetStick_t g_orig_pad_right_trigger = nullptr;

FnSMhPadIsRawBtn_t g_orig_pad_raw_down_fallback = nullptr;

FnVoidPtrU32_t g_orig_pad_reset_repeat = nullptr;

FnVoidPtr_t g_orig_keyboard_move = nullptr;

FnVoidPtr_t g_orig_smhpad_move = nullptr;

FnSMhPadRumbleB_t         g_orig_smhpad_rumble_b             = nullptr;

FnVoidPtr_t                   g_orig_cmd_ctrl_calc_stick_dir     = nullptr;

std::uint8_t __fastcall Detour_ControllerPostCommandActor(void* players, void* player) {
    DetourActiveGuard guard;
    if (IsHostMainPlayer(players, player)) return 1U;
    auto* owner = CurrentProjectedContext();
    return owner && ResolveLocalPlMaster(*owner, player);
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

std::int32_t __fastcall Detour_ScopeMouseWheel(void* mouse) {
    DetourActiveGuard guard;
    return ReadScopeMouseWheel(mouse);
}

template <typename Fn>
struct InputCall;

template <typename Result, typename... Args>
struct InputCall<Result(__fastcall*)(Args...)> {
    template <auto& Original>
    static Result __fastcall Invoke(Args... args) {
        DetourActiveGuard guard;
        InputQueryScope scope;
        return Original(args...);
    }
};

template <typename Fn, Fn& Original>
auto __fastcall OwnedGuiInputCall(void* gui) {
    DetourActiveGuard guard;
    auto* owner = CurrentSimContext();
    SimContextScope scope(owner ? owner : CurrentControlFocusContext());
    return Original(gui);
}

void __fastcall Detour_PadSetInputMask(void* pad, std::uint32_t layer, std::uint32_t index) {
    DetourActiveGuard guard;
    InputQueryScope scope;
    g_orig_pad_set_input_mask(pad, layer, index);
}

void __fastcall Detour_KeyboardMove(void* keyboard) {
    DetourActiveGuard guard;
    TickPhysicalKeyboard(keyboard, g_orig_keyboard_move);
}

std::uint8_t __fastcall Detour_PadActionHeld(void* pad, std::uint32_t action,
                                            float threshold, std::uint32_t padIndex) {
    DetourActiveGuard guard;
    InputQueryScope scope;
    const auto padBase = static_cast<std::size_t>(padIndex) * 0x8D0U;
    const auto down = CRefAt<std::uint32_t>(pad, padBase + 0xDA0U);
    if (action < 2U) {
        const auto swap = CRefAt<std::uint32_t>(pad, 0xBACU + 4U * action);
        if (swap == 0x2000U || swap == 0x4000U) {
            const auto timer = swap == 0x2000U ? 0xE04U : 0xE08U;
            return (down & swap) != 0U && !(threshold > CRefAt<float>(pad, padBase + timer));
        }
    }
    const auto map = CRefAt<std::uint32_t>(pad, padBase + 0x10F4U + static_cast<std::size_t>(action) * 4U);
    return (down & (1U << (map & 31U))) != 0U &&
           !(threshold > CRefAt<float>(pad, padBase + 0xDD0U + static_cast<std::size_t>(map) * 4U));
}

bool IsKbMouseInputBlocked(bool ui) {
    const auto* pad = ReadGlobalPtr(g_base, kRvaGlobalSMhPad);
    if (ui) return (ReadInputBlockMask() & 1U) != 0U;
    return ((CRefAt<std::uint32_t>(pad, kOffSMhPadLayerMaskCur) | CRefAt<std::uint32_t>(pad, kOffSMhPadLayerMaskPrev)) & 2U) != 0U;
}

bool TestKbBit(const void* kb, std::size_t offset, std::uint32_t action) {
    return (CRefAt<std::uint32_t>(kb, offset + (action >> 5U) * 4U) & (1U << (action & 31U))) != 0U;
}

template <std::size_t Offset, bool Ui>
std::uint8_t __fastcall BankedKbBit(void* kb, std::uint32_t action) {
    DetourActiveGuard guard;
    InputQueryScope scope;
    return !IsKbMouseInputBlocked(Ui) && TestKbBit(kb, Offset, action);
}

std::uint8_t __fastcall Detour_KbActionHeld(void* kb, std::uint32_t action, float duration) {
    DetourActiveGuard guard;
    InputQueryScope scope;
    return !IsKbMouseInputBlocked(false) &&
           !(duration > CRefAt<float>(kb, 0x1420U + static_cast<std::size_t>(action) * 4U));
}

std::uint8_t __fastcall Detour_KbRawActionTrigger(void* kb, std::uint32_t mask) {
    DetourActiveGuard guard;
    InputQueryScope scope;
    if (IsKbMouseInputBlocked(false)) return 0U;
    const auto* bindings = reinterpret_cast<const std::uint32_t*>(g_base + kRvaDataKbPadActionMap);
    const auto count = *reinterpret_cast<const std::uint32_t*>(g_base + kRvaDataKbPadActionMapCount);
    for (std::size_t i = 0; i < count; ++i) {
        if ((mask & bindings[i * 2U]) != 0U && TestKbBit(kb, 0x13F0U, bindings[i * 2U + 1U])) {
            return 1U;
        }
    }
    return 0U;
}

template <std::size_t Offset>
std::uint8_t __fastcall BankedMouseMask(void* mouse, std::uint32_t mask) {
    DetourActiveGuard guard;
    InputQueryScope scope;
    return !IsKbMouseInputBlocked(false) && (CRefAt<std::uint32_t>(mouse, Offset) & mask) != 0U;
}

template <std::size_t Offset>
std::uint8_t __fastcall BankedMouseAction(void* mouse, std::uint32_t action) {
    DetourActiveGuard guard;
    InputQueryScope scope;
    if (IsKbMouseInputBlocked(false)) return 0U;
    const std::size_t binding = 0x440U + static_cast<std::size_t>(action) * 0x20U;
    const auto count = CRefAt<std::uint64_t>(mouse, binding + 0x10U);
    const auto* masks = reinterpret_cast<const std::uint32_t*>(g_base + kRvaDataMouseBtnMaskTable);
    const auto pressed = CRefAt<std::uint32_t>(mouse, Offset);
    bool hit = false;
    for (std::size_t i = 0; i < count; ++i) {
        const auto button = CRefAt<std::int32_t>(mouse, binding + i * 4U);
        if (button < 0) continue;
        if (button == 5 || button == 6) {
            const auto wheel = CRefAt<std::int32_t>(mouse, 0x17CU);
            const bool moved = button == 5 ? wheel > 0 : wheel < 0;
            if constexpr (Offset == 0x180U) return moved;
            if constexpr (Offset != 0x188U) return 0U;
            hit |= moved;
        } else {
            hit |= (pressed & masks[button]) != 0U;
        }
    }
    return hit;
}

void __fastcall Detour_SMhPadMove(void* pad) {
    DetourActiveGuard guard;
    TickPhysicalInput(pad, g_orig_smhpad_move);
}

void __fastcall Detour_SMhPadRumbleB(void* sPad, void* p2) {
    DetourActiveGuard guard;
    InputQueryScope scope;
    if (!IsCurrentContextControlFocus()) return;
    g_orig_smhpad_rumble_b(sPad, p2);
}

void __fastcall Detour_CmdCtrlCalcStickDir(void* cmdCtrl) {
    DetourActiveGuard guard;
    auto* slot = CurrentSimContext();
    if (!cmdCtrl || !slot || slot->UsesNativeHardwareDriver() || CRefAt<std::uint8_t>(cmdCtrl, 0x9E3U) == 0U) {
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

void __fastcall Detour_PlMasterReadPad(void* ctrl) {
    DetourActiveGuard guard;
    auto* ctx = FindControllerContext(ctrl);
    ReadPlayerPad(ctrl, ctx, g_orig_plmaster_read_pad);
}

void __fastcall Detour_CmdRStickSetKbAxes(void* rStick, std::uint8_t downFlag, std::uint8_t leftFlag,
                                        std::uint8_t rightFlag, std::uint8_t upFlag) {
    DetourActiveGuard guard;
    if (!rStick) return;
    if (!IsCurrentContextControlFocus()) {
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

} // namespace

bool InstallInputHooks(HookArena& arena) {
    bool ok = true;
    ok = ok && InstallDirectReplaceHook(
        g_hk_can_eval_trans, "cHumanController::canEvalTransitions", g_base + kRvaHookCanEvalTransitions,
        kPrologueCanEvalTransitions, sizeof(kPrologueCanEvalTransitions),
        reinterpret_cast<void*>(&Detour_CanEvalTransitions));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_scope_mouse_wheel_read, "Scope Mouse Wheel Read", g_base + kRvaHookScopeMouseWheelRead,
        kPrologueScopeMouseWheelRead, sizeof(kPrologueScopeMouseWheelRead),
        reinterpret_cast<void*>(&Detour_ScopeMouseWheel));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_scope_mouse_wheel_scale, "Scope Mouse Wheel Scale", g_base + kRvaHookScopeMouseWheelScale,
        kPrologueScopeMouseWheelScale, sizeof(kPrologueScopeMouseWheelScale),
        reinterpret_cast<void*>(&Detour_ScopeMouseWheel));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_controller_value_view, "Controller Value View", g_base + kRvaHookControllerValueView,
        kPrologueControllerValueView, sizeof(kPrologueControllerValueView),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_controller_post_command_actor, "Controller Post Command Actor", g_base + kRvaHookControllerPostCommandActor,
        kPrologueControllerPostCommandActor, sizeof(kPrologueControllerPostCommandActor),
        reinterpret_cast<void*>(&Detour_ControllerPostCommandActor));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_pad_raw_down, "sMhPad::rawDown", g_base + kRvaHookPadRawDown,
        kProloguePadRawDown, sizeof(kProloguePadRawDown),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_raw_down)>::Invoke<g_orig_pad_raw_down>),
        reinterpret_cast<void**>(&g_orig_pad_raw_down));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_pad_raw_repeat, "sMhPad::rawRepeat", g_base + kRvaHookPadRawRepeat,
        kProloguePadRawRepeat, sizeof(kProloguePadRawRepeat),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_raw_repeat)>::Invoke<g_orig_pad_raw_repeat>),
        reinterpret_cast<void**>(&g_orig_pad_raw_repeat));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_pad_raw_trigger, "sMhPad::rawTrigger", g_base + kRvaHookPadRawTrigger,
        kProloguePadRawTrigger, sizeof(kProloguePadRawTrigger),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_raw_trigger)>::Invoke<g_orig_pad_raw_trigger>),
        reinterpret_cast<void**>(&g_orig_pad_raw_trigger));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_pad_raw_trigger_only, "sMhPad::rawTriggerWithoutFallback", g_base + kRvaHookPadRawTriggerOnly,
        kProloguePadRawTriggerOnly, sizeof(kProloguePadRawTriggerOnly),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_raw_trigger_only)>::Invoke<g_orig_pad_raw_trigger_only>),
        reinterpret_cast<void**>(&g_orig_pad_raw_trigger_only));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_pad_ui_down, "sMhPad::uiDown", g_base + kRvaHookPadUiDown,
        kProloguePadUiDown, sizeof(kProloguePadUiDown),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_ui_down)>::Invoke<g_orig_pad_ui_down>),
        reinterpret_cast<void**>(&g_orig_pad_ui_down));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_pad_ui_trigger, "sMhPad::uiTrigger", g_base + kRvaHookPadUiTrigger,
        kProloguePadUiTrigger, sizeof(kProloguePadUiTrigger),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_ui_trigger)>::Invoke<g_orig_pad_ui_trigger>),
        reinterpret_cast<void**>(&g_orig_pad_ui_trigger));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_pad_action_down, "sMhPad::actionDown", g_base + kRvaHookPadActionDown,
        kProloguePadActionDown, sizeof(kProloguePadActionDown),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_action_down)>::Invoke<g_orig_pad_action_down>),
        reinterpret_cast<void**>(&g_orig_pad_action_down));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_pad_action_release, "sMhPad::actionRelease", g_base + kRvaHookPadActionRelease,
        kProloguePadActionRelease, sizeof(kProloguePadActionRelease),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_action_release)>::Invoke<g_orig_pad_action_release>),
        reinterpret_cast<void**>(&g_orig_pad_action_release));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_pad_action_repeat, "sMhPad::actionRepeat", g_base + kRvaHookPadActionRepeat,
        kProloguePadActionRepeat, sizeof(kProloguePadActionRepeat),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_action_repeat)>::Invoke<g_orig_pad_action_repeat>),
        reinterpret_cast<void**>(&g_orig_pad_action_repeat));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_pad_action_trigger, "sMhPad::actionTrigger", g_base + kRvaHookPadActionTrigger,
        kProloguePadActionTrigger, sizeof(kProloguePadActionTrigger),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_action_trigger)>::Invoke<g_orig_pad_action_trigger>),
        reinterpret_cast<void**>(&g_orig_pad_action_trigger));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_pad_set_input_mask, "sMhPad::setInputMask", g_base + kRvaHookPadSetInputMask,
        kProloguePadSetInputMask, sizeof(kProloguePadSetInputMask),
        reinterpret_cast<void*>(&Detour_PadSetInputMask),
        reinterpret_cast<void**>(&g_orig_pad_set_input_mask));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_pad_set_ui_mask, "sMhPad::setUiMask", g_base + kRvaHookPadSetUiMask,
        kProloguePadSetUiMask, sizeof(kProloguePadSetUiMask),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_set_ui_mask)>::Invoke<g_orig_pad_set_ui_mask>),
        reinterpret_cast<void**>(&g_orig_pad_set_ui_mask));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_pad_set_repeat, "sMhPad::setRepeat", g_base + kRvaHookPadSetRepeat,
        kProloguePadSetRepeat, sizeof(kProloguePadSetRepeat),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_set_repeat)>::Invoke<g_orig_pad_set_repeat>),
        reinterpret_cast<void**>(&g_orig_pad_set_repeat));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_mouse_action_held, "sMhMouse::actionHeld", g_base + kRvaHookMouseActionHeld,
        kPrologueMouseActionHeld, sizeof(kPrologueMouseActionHeld),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_mouse_action_held)>::Invoke<g_orig_mouse_action_held>),
        reinterpret_cast<void**>(&g_orig_mouse_action_held));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_mouse_raw_action_trigger, "sMhMouse::rawActionTrigger", g_base + kRvaHookMouseRawActionTrigger,
        kPrologueMouseRawActionTrigger, sizeof(kPrologueMouseRawActionTrigger),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_mouse_raw_action_trigger)>::Invoke<g_orig_mouse_raw_action_trigger>),
        reinterpret_cast<void**>(&g_orig_mouse_raw_action_trigger));

    ok = ok && InstallDirectReplaceHook(
        g_hk_kb_action_down, "sMhKb::actionDown", g_base + kRvaHookKbActionDown,
        kPrologueKbActionDown, sizeof(kPrologueKbActionDown),
        reinterpret_cast<void*>(&BankedKbBit<0x13E0U, false>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_kb_action_trigger, "sMhKb::actionTrigger", g_base + kRvaHookKbActionTrigger,
        kPrologueKbActionTrigger, sizeof(kPrologueKbActionTrigger),
        reinterpret_cast<void*>(&BankedKbBit<0x13F0U, false>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_kb_action_release, "sMhKb::actionRelease", g_base + kRvaHookKbActionRelease,
        kPrologueKbActionRelease, sizeof(kPrologueKbActionRelease),
        reinterpret_cast<void*>(&BankedKbBit<0x1400U, false>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_kb_action_repeat, "sMhKb::actionRepeat", g_base + kRvaHookKbActionRepeat,
        kPrologueKbActionRepeat, sizeof(kPrologueKbActionRepeat),
        reinterpret_cast<void*>(&BankedKbBit<0x1410U, false>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_kb_ui_down, "sMhKb::uiDown", g_base + kRvaHookKbUiDown,
        kPrologueKbUiDown, sizeof(kPrologueKbUiDown),
        reinterpret_cast<void*>(&BankedKbBit<0x26C8U, true>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_kb_ui_trigger, "sMhKb::uiTrigger", g_base + kRvaHookKbUiTrigger,
        kPrologueKbUiTrigger, sizeof(kPrologueKbUiTrigger),
        reinterpret_cast<void*>(&BankedKbBit<0x26D0U, true>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_mouse_raw_down, "sMhMouse::rawDown", g_base + kRvaHookMouseRawDown,
        kPrologueMouseRawDown, sizeof(kPrologueMouseRawDown),
        reinterpret_cast<void*>(&BankedMouseMask<0x180U>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_mouse_raw_release, "sMhMouse::rawRelease", g_base + kRvaHookMouseRawRelease,
        kPrologueMouseRawRelease, sizeof(kPrologueMouseRawRelease),
        reinterpret_cast<void*>(&BankedMouseMask<0x18CU>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_mouse_raw_repeat, "sMhMouse::rawRepeat", g_base + kRvaHookMouseRawRepeat,
        kPrologueMouseRawRepeat, sizeof(kPrologueMouseRawRepeat),
        reinterpret_cast<void*>(&BankedMouseMask<0x194U>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_mouse_raw_trigger, "sMhMouse::rawTrigger", g_base + kRvaHookMouseRawTrigger,
        kPrologueMouseRawTrigger, sizeof(kPrologueMouseRawTrigger),
        reinterpret_cast<void*>(&BankedMouseMask<0x188U>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_kb_action_held, "sMhKb::actionHeld", g_base + kRvaHookKbActionHeld,
        kPrologueKbActionHeld, sizeof(kPrologueKbActionHeld),
        reinterpret_cast<void*>(&Detour_KbActionHeld));

    ok = ok && InstallDirectReplaceHook(
        g_hk_kb_raw_action_trigger, "sMhKb::rawActionTrigger", g_base + kRvaHookKbRawActionTrigger,
        kPrologueKbRawActionTrigger, sizeof(kPrologueKbRawActionTrigger),
        reinterpret_cast<void*>(&Detour_KbRawActionTrigger));

    ok = ok && InstallDirectReplaceHook(
        g_hk_mouse_action_down, "sMhMouse::actionDown", g_base + kRvaHookMouseActionDown,
        kPrologueMouseActionDown, sizeof(kPrologueMouseActionDown),
        reinterpret_cast<void*>(&BankedMouseAction<0x180U>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_mouse_action_release, "sMhMouse::actionRelease", g_base + kRvaHookMouseActionRelease,
        kPrologueMouseActionRelease, sizeof(kPrologueMouseActionRelease),
        reinterpret_cast<void*>(&BankedMouseAction<0x18CU>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_mouse_action_repeat, "sMhMouse::actionRepeat", g_base + kRvaHookMouseActionRepeat,
        kPrologueMouseActionRepeat, sizeof(kPrologueMouseActionRepeat),
        reinterpret_cast<void*>(&BankedMouseAction<0x194U>));

    ok = ok && InstallDirectReplaceHook(
        g_hk_mouse_action_trigger, "sMhMouse::actionTrigger", g_base + kRvaHookMouseActionTrigger,
        kPrologueMouseActionTrigger, sizeof(kPrologueMouseActionTrigger),
        reinterpret_cast<void*>(&BankedMouseAction<0x188U>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_gui_pad_update, "GUI pad update", g_base + kRvaHookGuiPadUpdate,
        kPrologueGuiPadUpdate, sizeof(kPrologueGuiPadUpdate),
        reinterpret_cast<void*>(&OwnedGuiInputCall<decltype(g_orig_gui_pad_update), g_orig_gui_pad_update>),
        reinterpret_cast<void**>(&g_orig_gui_pad_update));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_camera_input_update, "Camera input update", g_base + kRvaHookCameraInputUpdate,
        kPrologueCameraInputUpdate, sizeof(kPrologueCameraInputUpdate),
        reinterpret_cast<void*>(&OwnedGuiInputCall<decltype(g_orig_camera_input_update), g_orig_camera_input_update>),
        reinterpret_cast<void**>(&g_orig_camera_input_update));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_gui_controller_input, "GUI controller input", g_base + kRvaHookGuiControllerInput,
        kPrologueGuiControllerInput, sizeof(kPrologueGuiControllerInput),
        reinterpret_cast<void*>(&OwnedGuiInputCall<decltype(g_orig_gui_controller_input), g_orig_gui_controller_input>),
        reinterpret_cast<void**>(&g_orig_gui_controller_input));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_gui_keyboard_input, "GUI keyboard input", g_base + kRvaHookGuiKeyboardInput,
        kPrologueGuiKeyboardInput, sizeof(kPrologueGuiKeyboardInput),
        reinterpret_cast<void*>(&OwnedGuiInputCall<decltype(g_orig_gui_keyboard_input), g_orig_gui_keyboard_input>),
        reinterpret_cast<void**>(&g_orig_gui_keyboard_input));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_gui_cursor_input, "GUI cursor input", g_base + kRvaHookGuiCursorInput,
        kPrologueGuiCursorInput, sizeof(kPrologueGuiCursorInput),
        reinterpret_cast<void*>(&OwnedGuiInputCall<decltype(g_orig_gui_cursor_input), g_orig_gui_cursor_input>),
        reinterpret_cast<void**>(&g_orig_gui_cursor_input));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_pad_left_magnitude, "sMhPad::leftMagnitude", g_base + kRvaHookPadLeftMagnitude,
        kProloguePadLeftMagnitude, sizeof(kProloguePadLeftMagnitude),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_left_magnitude)>::Invoke<g_orig_pad_left_magnitude>),
        reinterpret_cast<void**>(&g_orig_pad_left_magnitude));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_pad_left_x, "sMhPad::leftX", g_base + kRvaHookPadLeftX,
        kProloguePadLeftX, sizeof(kProloguePadLeftX),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_left_x)>::Invoke<g_orig_pad_left_x>),
        reinterpret_cast<void**>(&g_orig_pad_left_x));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_pad_left_y, "sMhPad::leftY", g_base + kRvaHookPadLeftY,
        kProloguePadLeftY, sizeof(kProloguePadLeftY),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_left_y)>::Invoke<g_orig_pad_left_y>),
        reinterpret_cast<void**>(&g_orig_pad_left_y));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_pad_left_trigger, "sMhPad::leftTrigger", g_base + kRvaHookPadLeftTrigger,
        kProloguePadLeftTrigger, sizeof(kProloguePadLeftTrigger),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_left_trigger)>::Invoke<g_orig_pad_left_trigger>),
        reinterpret_cast<void**>(&g_orig_pad_left_trigger));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_pad_right_magnitude, "sMhPad::rightMagnitude", g_base + kRvaHookPadRightMagnitude,
        kProloguePadRightMagnitude, sizeof(kProloguePadRightMagnitude),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_right_magnitude)>::Invoke<g_orig_pad_right_magnitude>),
        reinterpret_cast<void**>(&g_orig_pad_right_magnitude));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_pad_right_x, "sMhPad::rightX", g_base + kRvaHookPadRightX,
        kProloguePadRightX, sizeof(kProloguePadRightX),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_right_x)>::Invoke<g_orig_pad_right_x>),
        reinterpret_cast<void**>(&g_orig_pad_right_x));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_pad_right_y, "sMhPad::rightY", g_base + kRvaHookPadRightY,
        kProloguePadRightY, sizeof(kProloguePadRightY),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_right_y)>::Invoke<g_orig_pad_right_y>),
        reinterpret_cast<void**>(&g_orig_pad_right_y));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_pad_right_trigger, "sMhPad::rightTrigger", g_base + kRvaHookPadRightTrigger,
        kProloguePadRightTrigger, sizeof(kProloguePadRightTrigger),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_right_trigger)>::Invoke<g_orig_pad_right_trigger>),
        reinterpret_cast<void**>(&g_orig_pad_right_trigger));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_pad_raw_down_fallback, "sMhPad::rawDownWithFallback", g_base + kRvaHookPadRawDownFallback,
        kProloguePadRawDownFallback, sizeof(kProloguePadRawDownFallback),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_raw_down_fallback)>::Invoke<g_orig_pad_raw_down_fallback>),
        reinterpret_cast<void**>(&g_orig_pad_raw_down_fallback));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_pad_reset_repeat, "sMhPad::resetRepeat", g_base + kRvaHookPadResetRepeat,
        kProloguePadResetRepeat, sizeof(kProloguePadResetRepeat),
        reinterpret_cast<void*>(&InputCall<decltype(g_orig_pad_reset_repeat)>::Invoke<g_orig_pad_reset_repeat>),
        reinterpret_cast<void**>(&g_orig_pad_reset_repeat));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_keyboard_move, "sMhKb::move", g_base + kRvaHookKeyboardMove,
        kPrologueKeyboardMove, sizeof(kPrologueKeyboardMove),
        reinterpret_cast<void*>(&Detour_KeyboardMove),
        reinterpret_cast<void**>(&g_orig_keyboard_move));

    ok = ok && InstallDirectReplaceHook(
        g_hk_pad_action_held, "sMhPad::actionHeld", g_base + kRvaHookPadActionHeld,
        kProloguePadActionHeld, sizeof(kProloguePadActionHeld),
        reinterpret_cast<void*>(&Detour_PadActionHeld));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_smhpad_move, "sMhPad::move", g_base + kRvaHookSMhPadMove,
        kPrologueSMhPadMove, sizeof(kPrologueSMhPadMove),
        reinterpret_cast<void*>(&Detour_SMhPadMove),
        reinterpret_cast<void**>(&g_orig_smhpad_move));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_smhpad_rumble_b, "sMhPad::rumbleB", g_base + kRvaHookSMhPadRumbleB,
        kPrologueSMhPadRumbleB, sizeof(kPrologueSMhPadRumbleB),
        reinterpret_cast<void*>(&Detour_SMhPadRumbleB),
        reinterpret_cast<void**>(&g_orig_smhpad_rumble_b));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_cmd_ctrl_calc_stick_dir, "cPlayerCommandController::calcStickDir", g_base + kRvaHookCmdCtrlCalcStickDir,
        kPrologueCmdCtrlCalcStickDir, sizeof(kPrologueCmdCtrlCalcStickDir),
        reinterpret_cast<void*>(&Detour_CmdCtrlCalcStickDir),
        reinterpret_cast<void**>(&g_orig_cmd_ctrl_calc_stick_dir));

    ok = ok && InstallDirectReplaceHook(
        g_hk_cmd_rstick_set_kb_axes, "CmdRStick::setKbAxes", g_base + kRvaHookCmdRStickSetKbAxes,
        kPrologueCmdRStickSetKbAxes, sizeof(kPrologueCmdRStickSetKbAxes),
        reinterpret_cast<void*>(&Detour_CmdRStickSetKbAxes));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_plmaster_read_pad, "PlMaster::readPadIntoVPad", g_base + kRvaHookPlMasterReadPad,
        kProloguePlMasterReadPad, sizeof(kProloguePlMasterReadPad),
        reinterpret_cast<void*>(&Detour_PlMasterReadPad),
        reinterpret_cast<void**>(&g_orig_plmaster_read_pad));

    return ok;
}

bool RemoveInputHooks() {
    bool allRestored = true;
    allRestored = RemoveHook(g_hk_controller_post_command_actor) && allRestored;
    allRestored = RemoveHook(g_hk_controller_value_view) && allRestored;
    allRestored = RemoveHook(g_hk_scope_mouse_wheel_read) && allRestored;
    allRestored = RemoveHook(g_hk_scope_mouse_wheel_scale) && allRestored;
    allRestored = RemoveHook(g_hk_plmaster_read_pad) && allRestored;
    allRestored = RemoveHook(g_hk_cmd_rstick_set_kb_axes) && allRestored;
    allRestored = RemoveHook(g_hk_cmd_ctrl_calc_stick_dir) && allRestored;
    allRestored = RemoveHook(g_hk_pad_raw_down) && allRestored;
    allRestored = RemoveHook(g_hk_pad_raw_repeat) && allRestored;
    allRestored = RemoveHook(g_hk_pad_raw_trigger) && allRestored;
    allRestored = RemoveHook(g_hk_pad_raw_trigger_only) && allRestored;
    allRestored = RemoveHook(g_hk_pad_ui_down) && allRestored;
    allRestored = RemoveHook(g_hk_pad_ui_trigger) && allRestored;
    allRestored = RemoveHook(g_hk_pad_action_down) && allRestored;
    allRestored = RemoveHook(g_hk_pad_action_release) && allRestored;
    allRestored = RemoveHook(g_hk_pad_action_repeat) && allRestored;
    allRestored = RemoveHook(g_hk_pad_action_trigger) && allRestored;
    allRestored = RemoveHook(g_hk_pad_set_input_mask) && allRestored;
    allRestored = RemoveHook(g_hk_pad_set_ui_mask) && allRestored;
    allRestored = RemoveHook(g_hk_pad_set_repeat) && allRestored;
    allRestored = RemoveHook(g_hk_mouse_action_held) && allRestored;
    allRestored = RemoveHook(g_hk_mouse_raw_action_trigger) && allRestored;
    allRestored = RemoveHook(g_hk_kb_action_down) && allRestored;
    allRestored = RemoveHook(g_hk_kb_action_trigger) && allRestored;
    allRestored = RemoveHook(g_hk_kb_action_release) && allRestored;
    allRestored = RemoveHook(g_hk_kb_action_repeat) && allRestored;
    allRestored = RemoveHook(g_hk_kb_ui_down) && allRestored;
    allRestored = RemoveHook(g_hk_kb_ui_trigger) && allRestored;
    allRestored = RemoveHook(g_hk_mouse_raw_down) && allRestored;
    allRestored = RemoveHook(g_hk_mouse_raw_release) && allRestored;
    allRestored = RemoveHook(g_hk_mouse_raw_repeat) && allRestored;
    allRestored = RemoveHook(g_hk_mouse_raw_trigger) && allRestored;
    allRestored = RemoveHook(g_hk_kb_action_held) && allRestored;
    allRestored = RemoveHook(g_hk_kb_raw_action_trigger) && allRestored;
    allRestored = RemoveHook(g_hk_mouse_action_down) && allRestored;
    allRestored = RemoveHook(g_hk_mouse_action_release) && allRestored;
    allRestored = RemoveHook(g_hk_mouse_action_repeat) && allRestored;
    allRestored = RemoveHook(g_hk_mouse_action_trigger) && allRestored;
    allRestored = RemoveHook(g_hk_gui_pad_update) && allRestored;
    allRestored = RemoveHook(g_hk_camera_input_update) && allRestored;
    allRestored = RemoveHook(g_hk_gui_controller_input) && allRestored;
    allRestored = RemoveHook(g_hk_gui_keyboard_input) && allRestored;
    allRestored = RemoveHook(g_hk_gui_cursor_input) && allRestored;
    allRestored = RemoveHook(g_hk_pad_left_magnitude) && allRestored;
    allRestored = RemoveHook(g_hk_pad_left_x) && allRestored;
    allRestored = RemoveHook(g_hk_pad_left_y) && allRestored;
    allRestored = RemoveHook(g_hk_pad_left_trigger) && allRestored;
    allRestored = RemoveHook(g_hk_pad_right_magnitude) && allRestored;
    allRestored = RemoveHook(g_hk_pad_right_x) && allRestored;
    allRestored = RemoveHook(g_hk_pad_right_y) && allRestored;
    allRestored = RemoveHook(g_hk_pad_right_trigger) && allRestored;
    allRestored = RemoveHook(g_hk_pad_raw_down_fallback) && allRestored;
    allRestored = RemoveHook(g_hk_pad_reset_repeat) && allRestored;
    allRestored = RemoveHook(g_hk_keyboard_move) && allRestored;
    allRestored = RemoveHook(g_hk_pad_action_held) && allRestored;
    allRestored = RemoveHook(g_hk_smhpad_move) && allRestored;
    allRestored = RemoveHook(g_hk_smhpad_rumble_b) && allRestored;
    allRestored = RemoveHook(g_hk_can_eval_trans) && allRestored;
    return allRestored;
}

} // namespace mhw_ally
