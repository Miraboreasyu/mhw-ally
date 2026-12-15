// ============================================================================
//  Render, Fade, Filter, Lighting, Time & Telemetry Hooks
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
#include "mhw_ally/presentation/ally_subdisplay.h"
#include "mhw_ally/presentation/ally_time.h"
#include "mhw_ally/gameplay/ally_sim.h"
#include "mhw_ally/engine/memory.h"
#include "mhw_ally/gameplay/world_delivery.h"
#include "mhw_ally/engine/hooks/camera_render_rvas.h"
#include "mhw_ally/engine/hooks/hud_ui_rvas.h"
#include "mhw_ally/engine/hooks/player_combat_rvas.h"

namespace mhw_ally {

namespace {

constexpr std::uint8_t kProloguePlayerPartsScene[15] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18};

constexpr std::uint8_t kPrologueSecondaryPartsScene[16] = {0x40, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x81, 0xB0, 0x09, 0x00, 0x00, 0x48, 0x8B, 0xF9};

constexpr std::uint8_t kPrologueClawSceneView[5] = {0xE8, 0xA8, 0x91, 0x06, 0x01};

constexpr std::uint8_t kPrologueDeathUpdateFade[5] = {0xE8, 0x98, 0x1F, 0x3F, 0x00};

constexpr std::uint8_t kPrologueDeathEndFade[5] = {0xE8, 0xF7, 0x17, 0x3F, 0x00};

constexpr std::uint8_t kProloguePlayerUnitSceneView[5] = {0xE8, 0xFA, 0x65, 0xB0, 0xFF};

constexpr std::uint8_t kProloguePlayerSecondarySceneView[5] = {0xE8, 0xB0, 0x58, 0xAF, 0xFF};

constexpr std::uint8_t kPrologueWeaponSceneView[5] = {0xE8, 0x7D, 0x44, 0xA3, 0xFF};

constexpr std::uint8_t kPrologueWeaponChildSceneView[5] = {0xE8, 0xB5, 0x2E, 0xA2, 0xFF};

constexpr std::uint8_t kPrologueKinsectSceneView[5] = {0xE8, 0xA9, 0x62, 0xA0, 0xFF};

constexpr std::uint8_t kPrologueCameraEffectViewActor[5] = {0xE8, 0x77, 0xBA, 0x92, 0x00};

constexpr std::uint8_t kPrologueLightingEffectController[5] = {0xE8, 0xC5, 0x32, 0xE6, 0x00};

constexpr std::uint8_t kPrologueLightingResetController[5] = {0xE8, 0xDE, 0x2E, 0xE6, 0x00};

constexpr std::uint8_t kPrologueMusicActionLightingController[5] = {0xE8, 0x00, 0x0B, 0x23, 0x00};

constexpr std::uint8_t kPrologueRespawnLightingController[5] = {0xE8, 0xFA, 0xFF, 0x96, 0xFF};

constexpr std::uint8_t kProloguePlayerInitLightingController[5] = {0xE8, 0x2D, 0xD5, 0x96, 0xFF};

constexpr std::uint8_t kProloguePlayerInitWorldLighting[5] = {0xE8, 0xE2, 0xAC, 0xB0, 0xFF};

constexpr std::uint8_t kPrologueRendererViewController1B19A30[5] = {0xE8, 0xC3, 0xBB, 0xE8, 0xFF};

constexpr std::uint8_t kPrologueRendererViewController1B19B40[5] = {0xE8, 0xB3, 0xBA, 0xE8, 0xFF};

constexpr std::uint8_t kPrologueRendererViewController1B19C60[5] = {0xE8, 0x93, 0xB9, 0xE8, 0xFF};

constexpr std::uint8_t kPrologueRendererViewController1B19D00[5] = {0xE8, 0xE6, 0xB8, 0xE8, 0xFF};

constexpr std::uint8_t kPrologueRendererViewController1B19DA0[5] = {0xE8, 0x46, 0xB8, 0xE8, 0xFF};

constexpr std::uint8_t kPrologueWeaponSceneMove[17] = {0x48, 0x8B, 0xC4, 0x57, 0x41, 0x54, 0x48, 0x81, 0xEC, 0xA8, 0x00, 0x00, 0x00, 0x48, 0x89, 0x58, 0x08};

constexpr std::uint8_t kPrologueDeathEndFadeCompletion[7] = {0x80, 0xB8, 0x00, 0x02, 0x00, 0x00, 0x00};

constexpr std::uint8_t kPrologueActorCleanupSceneFlag[7] = {0x48, 0x8B, 0x05, 0xEC, 0xFE, 0xA6, 0x03};

constexpr std::uint8_t kPrologueSceneSetWeaponMode[18] = {0x48, 0x63, 0x81, 0xDC, 0xEB, 0x00, 0x00, 0x3B, 0xC2, 0x74, 0x1A, 0x4C, 0x8D, 0x0D, 0x5E, 0x1F, 0x8E, 0x01};

constexpr std::uint8_t kPrologueSceneUpdateWeaponMode[15] = {0x8B, 0x81, 0xDC, 0xEB, 0x00, 0x00, 0x48, 0x8B, 0xD1, 0x39, 0x81, 0xE0, 0xEB, 0x00, 0x00};

constexpr std::uint8_t kPrologueSceneCopyWeapon[15] = {0x8B, 0x81, 0xCC, 0xEB, 0x00, 0x00, 0x4C, 0x8B, 0xCA, 0x89, 0x82, 0xC0, 0x02, 0x00, 0x00};

constexpr std::uint8_t kPrologueSceneCopyPlayer[15] = {0x8B, 0x81, 0xC8, 0xEB, 0x00, 0x00, 0x4C, 0x8B, 0xCA, 0x89, 0x82, 0xC0, 0x02, 0x00, 0x00};

constexpr std::uint8_t kPrologueSceneCopyPlayerFields[18] = {0x8B, 0x81, 0xC8, 0xEB, 0x00, 0x00, 0x89, 0x82, 0xC0, 0x02, 0x00, 0x00, 0x8B, 0x81, 0x9C, 0xEB, 0x00, 0x00};

constexpr std::uint8_t kPrologueSCameraDraw[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x56, 0x41, 0x54, 0x41, 0x55
};

constexpr std::uint8_t kPrologueSMhRenderResolveDisplay[18] = {
    0x48, 0x8B, 0xC4, 0x55, 0x53, 0x56, 0x57, 0x48, 0x8D, 0x68, 0xA1, 0x48, 0x81, 0xEC, 0xB8, 0x00, 0x00, 0x00
};

constexpr std::uint8_t kPrologueRenderDevicePresent[19] = {
    0x48, 0x89, 0x5C, 0x24, 0x18, 0x48, 0x89, 0x7C, 0x24, 0x20, 0x41, 0x56, 0x48, 0x81, 0xEC, 0x80, 0x00, 0x00, 0x00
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

constexpr std::uint8_t kPrologueSCameraWorldToScreen[14] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x55, 0x57, 0x41, 0x56
};

constexpr std::uint8_t kProloguePlayerRenderFade[5] = {
    0xE8, 0x65, 0x79, 0x97, 0x00,
};

constexpr std::uint8_t kProloguePreMoveRenderOrigin[7] = {
    0x48, 0x8B, 0x0D, 0x84, 0x00, 0x02, 0x04,
};

constexpr std::uint8_t kProloguePreMoveRenderPosition[7] = {
    0x48, 0x8B, 0x0D, 0x2B, 0x00, 0x02, 0x04,
};

constexpr std::uint8_t kProloguePlayerInitLightOutput[7] = {
    0x48, 0x8B, 0x05, 0xD3, 0xBB, 0x18, 0x03,
};

constexpr std::uint8_t kProloguePlayerLightOutput[7] = {
    0x48, 0x8B, 0x0D, 0xE5, 0x9A, 0x18, 0x03,
};

constexpr std::uint8_t kProloguePlayerLightScaleOutput[7] = {
    0x48, 0x8B, 0x05, 0x02, 0x9A, 0x18, 0x03,
};

constexpr std::uint8_t kPrologueCameraEventRenderOutput[7] = {
    0x48, 0x8B, 0x05, 0x10, 0xE8, 0xC3, 0x04,
};

constexpr std::uint8_t kPrologueFadeArrival[7] = {
    0x48, 0x8B, 0x0D, 0xAA, 0x7A, 0x86, 0x03,
};

constexpr std::uint8_t kPrologueFadeTravelStart[7] = {
    0x48, 0x8B, 0x15, 0x8A, 0x75, 0x86, 0x03,
};

constexpr std::uint8_t kPrologueFadeTravelRestart[7] = {
    0x48, 0x8B, 0x0D, 0xF1, 0x74, 0x86, 0x03,
};

constexpr std::uint8_t kPrologueFadeFarcasterStart[7] = {
    0x48, 0x8B, 0x0D, 0xA4, 0x55, 0x86, 0x03,
};

constexpr std::uint8_t kPrologueFadeFarcasterState[7] = {
    0x48, 0x8B, 0x15, 0x89, 0x55, 0x86, 0x03,
};

constexpr std::uint8_t kPrologueFadeEventStart[7] = {
    0x48, 0x8B, 0x0D, 0x14, 0x82, 0xA8, 0x04,
};

constexpr std::uint8_t kPrologueFadePreMove[7] = {
    0x48, 0x8B, 0x05, 0x17, 0xB2, 0xE6, 0x03,
};

constexpr std::uint8_t kPrologueTimeEffectUpdate[19] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x40, 0x80, 0x79, 0x72, 0x00, 0x48, 0x8B,
    0xD9, 0x0F, 0x84, 0xD5, 0x02, 0x00, 0x00,
};

constexpr std::uint8_t kPrologueTimeEffectReset[5] = {
    0xE8, 0xCF, 0xE2, 0x9E, 0x00,
};

constexpr std::uint8_t kPrologueTimeEffectsClearRequest[7] = {
    0x48, 0x8B, 0x05, 0x5B, 0xA0, 0xDB, 0x03,
};

constexpr std::uint8_t kPrologueTimeEffectsStartRequest[7] = {
    0x48, 0x8B, 0x05, 0x88, 0x9F, 0xDB, 0x03,
};

constexpr std::uint8_t kPrologueTimeEffectsStartLatch[7] = {
    0x48, 0x8B, 0x05, 0x7D, 0x9F, 0xDB, 0x03,
};

constexpr std::uint8_t kPrologueTimeEffectsEventRequest[7] = {
    0x48, 0x8B, 0x05, 0x1A, 0x93, 0xDB, 0x03,
};

constexpr std::uint8_t kPrologueTimeEffectsEventLatch[7] = {
    0x48, 0x8B, 0x05, 0x0F, 0x93, 0xDB, 0x03,
};

constexpr std::uint8_t kPrologueTravelTimeEffectReset[5] = {
    0xE8, 0x90, 0x6A, 0x3D, 0x00,
};

constexpr std::uint8_t kPrologueTravelRenderFade[5] = {
    0xE8, 0xA9, 0x6C, 0x3B, 0x00,
};

constexpr std::uint8_t kProloguePlayerInitTimeEffects[5] = {
    0xE8, 0x11, 0x09, 0x9E, 0x00,
};

constexpr std::uint8_t kPrologueFadeTravelWait[7] = {
    0x48, 0x8B, 0x05, 0x3E, 0x74, 0x86, 0x03,
};

constexpr std::uint8_t kPrologueFadeEventPhaseFirst[7] = {
    0x48, 0x8B, 0x05, 0x19, 0x54, 0xFD, 0x02,
};

constexpr std::uint8_t kPrologueFadeEventPhaseSecond[7] = {
    0x48, 0x8B, 0x05, 0xEB, 0x53, 0xFD, 0x02,
};

constexpr std::uint8_t kPrologueFadeEventPhaseThird[7] = {
    0x48, 0x8B, 0x05, 0xAC, 0x53, 0xFD, 0x02,
};

constexpr std::uint8_t kPrologueFadeEventPhaseFourth[7] = {
    0x48, 0x8B, 0x05, 0x8A, 0x53, 0xFD, 0x02,
};

constexpr std::uint8_t kPrologueFadeEventEnable[7] = {
    0x48, 0x8B, 0x05, 0x92, 0xCB, 0x05, 0x03,
};

constexpr std::uint8_t kPrologueFadeEventDisable[7] = {
    0x48, 0x8B, 0x05, 0x73, 0xCC, 0x05, 0x03,
};

constexpr std::uint8_t kPrologueSTimeKillEffects[17] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8D, 0x99, 0x90, 0x00, 0x00, 0x00
};

constexpr std::uint8_t kProloguePlMasterAimFadeCall[5] = {0xE8, 0x99, 0x02, 0x00, 0x00};

constexpr std::uint8_t kPrologueSScreenBlurSetA[17] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x33, 0xC0, 0xF3, 0x0F, 0x11, 0x49, 0x30, 0x48, 0x89, 0x41, 0x34
};

constexpr std::uint8_t kPrologueSScreenBlurSetB[17] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x33, 0xFF, 0xF3, 0x0F, 0x11, 0x49, 0x34
};

constexpr std::uint8_t kPrologueCFadeStart[14] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0xF3, 0x0F, 0x11, 0x49, 0x34, 0x48, 0x8B, 0xD9
};

constexpr std::uint8_t kPrologueCActDieCompareFade[7] = {
    0x80, 0xB8, 0x00, 0x02, 0x00, 0x00, 0x00,
};

constexpr std::uint8_t kPrologueEventRenderPosition[7] = {0x48, 0x8B, 0x0D, 0xB3, 0xD6, 0x02, 0x04};

constexpr std::uint8_t kPrologueEventRenderReload[7] = {0x48, 0x8B, 0x0D, 0x62, 0xD6, 0x02, 0x04};

constexpr std::uint8_t kPrologueDofFarOutput[7] = {0x48, 0x8B, 0x05, 0xB3, 0x78, 0xF1, 0x03};

constexpr std::uint8_t kPrologueDofNearOutput[7] = {0x48, 0x8B, 0x05, 0xA4, 0x78, 0xF1, 0x03};

constexpr std::uint8_t kPrologueDofFarScaleOutput[7] = {0x48, 0x8B, 0x05, 0x90, 0x78, 0xF1, 0x03};

constexpr std::uint8_t kPrologueDofNearScaleOutput[7] = {0x48, 0x8B, 0x05, 0x7C, 0x78, 0xF1, 0x03};

constexpr std::uint8_t kPrologueDofResetFarOutput[7] = {0x48, 0x8B, 0x05, 0x85, 0x25, 0x21, 0x03};

constexpr std::uint8_t kPrologueDofResetNearOutput[7] = {0x48, 0x8B, 0x05, 0x74, 0x25, 0x21, 0x03};

constexpr std::uint8_t kPrologueDofResetFarScaleOutput[7] = {0x48, 0x8B, 0x05, 0x63, 0x25, 0x21, 0x03};

constexpr std::uint8_t kPrologueDofResetNearScaleOutput[7] = {0x48, 0x8B, 0x05, 0x52, 0x25, 0x21, 0x03};

constexpr std::uint8_t kPrologueSFadeStopChannelCall[5] = {0xE8, 0x42, 0x1B, 0x54, 0xFF};

constexpr std::uint8_t kPrologueSFadeAdvanceChannelCall[5] = {0xE8, 0x18, 0x1D, 0x54, 0xFF};

constexpr std::uint8_t kPrologueUImagePlaneFilterDraw[14] = {
    0x48, 0x8B, 0xC4, 0x55, 0x53, 0x56, 0x57, 0x48, 0x8D, 0xA8, 0xE8, 0xFB, 0xFF, 0xFF,
};

constexpr std::uint8_t kPrologueCUnitFilterDrawDispatch[7] = {0x49, 0x8B, 0xC8, 0x48, 0xFF, 0x60, 0x60};

constexpr std::uint8_t kPrologueSMhTelemetryRecord[14] = {
    0x4C, 0x8B, 0xC1, 0x3B, 0x51, 0x48, 0x73, 0x53, 0x8B, 0xD2, 0x48, 0xC1, 0xE2, 0x05
};

constexpr std::uint8_t kPrologueLedRecordArgument[14] = {
    0x4C, 0x8B, 0xC9, 0x3B, 0x51, 0x48, 0x73, 0x55, 0x8B, 0xD2, 0x48, 0xC1, 0xE2, 0x05,
};

constexpr std::uint8_t kPrologueLedSubmit[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18,
};

constexpr std::uint8_t kProloguePlMasterPhase2CamAndFilter[16] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x48, 0x81, 0xC1, 0x10, 0x14, 0x00, 0x00
};

InlineHook g_hk_stime_kill;

InlineHook g_hk_player_parts_scene;

InlineHook g_hk_secondary_parts_scene;

InlineHook g_hk_claw_scene_view;

InlineHook g_hk_death_update_fade;

InlineHook g_hk_death_end_fade;

InlineHook g_hk_player_unit_scene_view;

InlineHook g_hk_player_secondary_scene_view;

InlineHook g_hk_weapon_scene_view;

InlineHook g_hk_weapon_child_scene_view;

InlineHook g_hk_kinsect_scene_view;

InlineHook g_hk_camera_effect_view_actor;

InlineHook g_hk_lighting_effect_controller;

InlineHook g_hk_lighting_reset_controller;

InlineHook g_hk_music_action_lighting_controller;

InlineHook g_hk_respawn_lighting_controller;

InlineHook g_hk_player_init_lighting_controller;

InlineHook g_hk_player_init_world_lighting;

InlineHook g_hk_renderer_view_controller1b19a30;

InlineHook g_hk_renderer_view_controller1b19b40;

InlineHook g_hk_renderer_view_controller1b19c60;

InlineHook g_hk_renderer_view_controller1b19d00;

InlineHook g_hk_renderer_view_controller1b19da0;

InlineHook g_hk_weapon_scene_move;

InlineHook g_hk_death_end_fade_completion;

InlineHook g_hk_actor_cleanup_scene_flag;

InlineHook g_hk_scene_set_weapon_mode;

InlineHook g_hk_scene_update_weapon_mode;

InlineHook g_hk_scene_copy_weapon;

InlineHook g_hk_scene_copy_player;

InlineHook g_hk_scene_copy_player_fields;

InlineHook g_hk_plmaster_aim_fade_call;

InlineHook g_hk_sscreenblur_set_a;

InlineHook g_hk_sscreenblur_set_b;

InlineHook g_hk_cfade_start;

InlineHook g_hk_cact_die_compare_fade;

InlineHook g_hk_player_render_fade;

InlineHook g_hk_pre_move_render_origin;

InlineHook g_hk_pre_move_render_position;

InlineHook g_hk_player_init_light_output;

InlineHook g_hk_player_light_output;

InlineHook g_hk_player_light_scale_output;

InlineHook g_hk_camera_event_render_output;

InlineHook g_hk_fade_arrival;

InlineHook g_hk_fade_travel_start;

InlineHook g_hk_fade_travel_restart;

InlineHook g_hk_fade_farcaster_start;

InlineHook g_hk_fade_farcaster_state;

InlineHook g_hk_fade_event_start;

InlineHook g_hk_fade_pre_move;

InlineHook g_hk_time_effect_update;

FnVoidPtr_t g_orig_time_effect_update = nullptr;

InlineHook g_hk_time_effect_reset;

InlineHook g_hk_time_effects_clear_request;

InlineHook g_hk_time_effects_start_request;

InlineHook g_hk_time_effects_start_latch;

InlineHook g_hk_time_effects_event_request;

InlineHook g_hk_time_effects_event_latch;

InlineHook g_hk_travel_time_effect_reset;

InlineHook g_hk_travel_render_fade;

InlineHook g_hk_player_init_time_effects;

InlineHook g_hk_fade_travel_wait;

InlineHook g_hk_fade_event_phase_first;

InlineHook g_hk_fade_event_phase_second;

InlineHook g_hk_fade_event_phase_third;

InlineHook g_hk_fade_event_phase_fourth;

InlineHook g_hk_fade_event_enable;

InlineHook g_hk_fade_event_disable;

InlineHook g_hk_event_render_position;

InlineHook g_hk_event_render_reload;

InlineHook g_hk_sfade_stop_channel;

InlineHook g_hk_sfade_advance_channel;

InlineHook g_hk_uimage_plane_filter_draw;

InlineHook g_hk_cunit_filter_draw_dispatch;

InlineHook g_hk_dof_far_output;

InlineHook g_hk_dof_near_output;

InlineHook g_hk_dof_far_scale_output;

InlineHook g_hk_dof_near_scale_output;

InlineHook g_hk_dof_reset_far_output;

InlineHook g_hk_dof_reset_near_output;

InlineHook g_hk_dof_reset_far_scale_output;

InlineHook g_hk_dof_reset_near_scale_output;

InlineHook g_hk_smhtelemetry_record;

InlineHook g_hk_plmaster_phase2_cam_and_filter;

FnVoidPtr_t               g_orig_stime_kill_effects          = nullptr;

InlineHook g_hk_scamera_draw;

FnSCameraDraw_t g_orig_scamera_draw = nullptr;

InlineHook g_hk_smhrender_resolve_display;

FnSMhRenderResolveDisplay_t g_orig_smhrender_resolve_display = nullptr;

InlineHook g_hk_render_device_present;

FnRenderDevicePresent_t g_orig_render_device_present = nullptr;

InlineHook g_hk_unew_dof_filter_draw;

FnUnitDraw_t g_orig_unew_dof_filter_draw = nullptr;

InlineHook g_hk_uradial_blur_filter_draw;

FnUnitDraw_t g_orig_uradial_blur_filter_draw = nullptr;

InlineHook g_hk_udepth_color_filter_draw;

FnUnitDraw_t g_orig_udepth_color_filter_draw = nullptr;

FnUnitDraw_t g_orig_uimage_plane_filter_draw = nullptr;

InlineHook g_hk_led_record_argument;

InlineHook g_hk_led_submit;

FnVoidPtr_t g_orig_led_submit = nullptr;

InlineHook g_hk_scamera_world_to_screen;

FnSCameraWorldToScreen_t g_orig_scamera_world_to_screen = nullptr;

FnSScreenBlurSetAB_t      g_orig_sscreenblur_set_a           = nullptr;

FnSScreenBlurSetAB_t      g_orig_sscreenblur_set_b           = nullptr;

FnCFadeStart_t           g_orig_cfade_start                = nullptr;

FnVoidPtr_t                     g_orig_plmaster_phase2_cam_and_filter = nullptr;

void* __fastcall Detour_InitLightingController(void* player) {
    if (auto* owner = CurrentProjectedContext(); owner && owner->identity.player.load() == player) {
        DetourActiveGuard guard;
        return owner->identity.ctrl.load(std::memory_order_acquire);
    }
    return Detour_LocalController(player);
}

void __fastcall Detour_PlMasterAimFadeCall(void* ctrl) {
    DetourActiveGuard guard;
    if (CRefAt<void*>(ctrl, kOffPlMasterParentPtr) != ResolveViewFocusPlayer()) return;
    auto* ctx = FindControllerContext(ctrl);
    SimContextScope execScope(ctx);
    EngineFn<FnVoidPtr_t>(g_base, kRvaFnPlMasterUpdateAimFade)(ctrl);
}

void __fastcall Detour_STimeKillEffects(void* sTime) {
    DetourActiveGuard guard;
    if (IsSuppressingSTimeKill()) return;
    KillTimeEffects(sTime, g_orig_stime_kill_effects);
}

void __fastcall Detour_TimeEffectUpdate(void* time) {
    DetourActiveGuard guard;
    UpdateTimeEffectRequests(time, g_orig_time_effect_update);
}

void __fastcall Detour_TimeEffectReset(void* time) {
    DetourActiveGuard guard;
    RebuildTimeEffects(time, false);
}

void __fastcall Detour_StageTimeEffects(void* time) {
    DetourActiveGuard guard;
    RebuildTimeEffects(time, true);
}

void __fastcall Detour_PlayerRenderFade(void* render, float amount) {
    DetourActiveGuard guard;
    PreparePlayerRenderFade(render, amount);
}

void* __fastcall Detour_SCameraWorldToScreen(void* outXY, const float* worldPos, std::int32_t viewportIdx) {
    DetourActiveGuard guard;
    return g_orig_scamera_world_to_screen(outXY, worldPos, viewportIdx);
}

void __fastcall Detour_SScreenBlurSetA(void* blur, float p2, std::uint32_t p3) {
    DetourActiveGuard guard;
    StartPlayerLinearFade(blur, p2, p3, g_orig_sscreenblur_set_a);
}

void __fastcall Detour_SScreenBlurSetB(void* blur, float p2, std::uint32_t p3) {
    DetourActiveGuard guard;
    StartPlayerLinearFade(blur, p2, p3, g_orig_sscreenblur_set_b);
}

void __fastcall Detour_CFadeStart(void* fade, float duration, float from, float to,
                                std::uint32_t startEase, std::uint32_t endEase) {
    DetourActiveGuard guard;
    StartPlayerBlendFade(fade, duration, from, to, startEase, endEase, g_orig_cfade_start);
}

template <std::uintptr_t NativeChannelOperation>
void __fastcall Detour_SFadeChannel(void* fade) {
    DetourActiveGuard guard;
    EngineFn<FnVoidPtr_t>(g_base, NativeChannelOperation)(fade);
    TickPlayerFades(fade);
}

void __fastcall Detour_UImagePlaneFilterDraw(void* imagePlane, void* drawCtx) {
    DetourActiveGuard guard;
    const auto* defaultView = ShouldForceHostFocus() ? &g_players.Host() : &PresentationView();
    bool skipAll = false;
    const auto* view = ResolveDrawContextPlayerView(drawCtx, defaultView, &skipAll);
    if (skipAll) return;
    if (ShouldDrawPlayerFade(imagePlane, view)) g_orig_uimage_plane_filter_draw(imagePlane, drawCtx);
}

void __fastcall Detour_PlMasterPhase2CamAndFilter(void* ctrl) {
    DetourActiveGuard guard;
    auto* owner = FindControllerContext(ctrl);
    SimContextScope scope(owner);
    PlayerPresentationScope presentation(owner, owner && owner->HasWorldAuthority() && ShouldForceHostFocus());
    g_orig_plmaster_phase2_cam_and_filter(ctrl);
}

void __fastcall Detour_SCameraDraw(void* sCam, void* drawCtx, void* viewCtx, std::uint32_t passIdx) {
    DetourActiveGuard guard;
    ObserveLegacyViewportDraw(sCam, drawCtx, passIdx);
    g_orig_scamera_draw(sCam, drawCtx, viewCtx, passIdx);
}

void __fastcall Detour_SMhRenderResolveDisplay(void* sMhRender, void* drawCtx, std::uint32_t displayIdx) {
    DetourActiveGuard guard;
    OnSubDisplayResolve(sMhRender, drawCtx, displayIdx, g_orig_smhrender_resolve_display, g_orig_scamera_draw);
}

std::uint8_t __fastcall Detour_RenderDevicePresent(void* device, std::uint32_t syncInterval, std::uint8_t flags) {
    DetourActiveGuard guard;
    const std::uint8_t ok = g_orig_render_device_present(device, syncInterval, flags);
    if (ok != 0U) {
        OnSubDisplayPresent(device, flags);
    }
    return ok;
}

bool ShouldSkipLocalPlayerFilterDraw(const void* unit, const void* drawCtx) {
    const auto& defaultView = ShouldForceHostFocus() ? g_players.Host() : PresentationView();
    bool skipAll = false;
    const auto* view = ResolveDrawContextPlayerView(drawCtx, &defaultView, &skipAll);
    if (skipAll) return true;
    return IsHiddenPlayerFilter(unit, view ? *view : defaultView);
}

void __fastcall Detour_UNewDofFilterDraw(void* fUnit, void* drawCtx) {
    DetourActiveGuard guard;
    if (ShouldSkipLocalPlayerFilterDraw(fUnit, drawCtx)) return;
    g_orig_unew_dof_filter_draw(fUnit, drawCtx);
}

void __fastcall Detour_URadialBlurFilterDraw(void* fUnit, void* drawCtx) {
    DetourActiveGuard guard;
    if (ShouldSkipLocalPlayerFilterDraw(fUnit, drawCtx)) return;
    g_orig_uradial_blur_filter_draw(fUnit, drawCtx);
}

void __fastcall Detour_UDepthColorFilterDraw(void* fUnit, void* drawCtx) {
    DetourActiveGuard guard;
    if (ShouldSkipLocalPlayerFilterDraw(fUnit, drawCtx)) return;
    g_orig_udepth_color_filter_draw(fUnit, drawCtx);
}

void __fastcall Detour_SMhTelemetryRecord(void* mgr, std::uint32_t idx) {
    DetourActiveGuard guard;
    RecordLedRequest(mgr, idx, 0U, false);
}

void __fastcall Detour_LedRecordArgument(void* mgr, std::uint32_t idx, std::uint32_t argument) {
    DetourActiveGuard guard;
    RecordLedRequest(mgr, idx, argument, true);
}

void __fastcall Detour_LedSubmit(void* mgr) {
    DetourActiveGuard guard;
    SubmitLedRequests(mgr, g_orig_led_submit);
}

void* __fastcall Detour_RendererViewController(void* nativePlayer) {
    DetourActiveGuard guard;
    return QueryViewController(nativePlayer);
}

FnVoidPtr_t g_orig_scene_update_weapon_mode = nullptr;

using SceneCopy = void(__fastcall*)(void*, void*, std::uint8_t);

SceneCopy g_orig_scene_copy_weapon = nullptr;

SceneCopy g_orig_scene_copy_player = nullptr;

FnUnitOnMessage_t g_orig_scene_copy_player_fields = nullptr;

FnVoidPtr_t g_orig_player_parts_scene = nullptr;

FnVoidPtr_t g_orig_secondary_parts_scene = nullptr;

void __fastcall Detour_PlayerPartsScene(void* player) {
    DetourActiveGuard guard;
    RunActorScene(player, player, g_orig_player_parts_scene);
}

void __fastcall Detour_SecondaryPartsScene(void* object) {
    DetourActiveGuard guard;
    RunActorScene(object, CRefAt<void*>(object, 0x998U), g_orig_secondary_parts_scene);
}

void __fastcall Detour_SceneSetWeaponMode(void* scene, std::int32_t mode) {
    DetourActiveGuard guard;
    SetActorSceneMode(scene, mode);
}

void __fastcall Detour_SceneUpdateWeaponMode(void* scene) {
    DetourActiveGuard guard;
    UpdateActorSceneModes(scene, g_orig_scene_update_weapon_mode);
}

void __fastcall Detour_SceneCopyWeapon(void* scene, void* object, std::uint8_t nativeView) {
    DetourActiveGuard guard;
    CopyActorScene(scene, object, nativeView, g_orig_scene_copy_weapon);
}

void __fastcall Detour_SceneCopyPlayer(void* scene, void* object, std::uint8_t nativeView) {
    DetourActiveGuard guard;
    CopyActorScene(scene, object, nativeView, g_orig_scene_copy_player);
}

void __fastcall Detour_SceneCopyPlayerFields(void* scene, void* object) {
    DetourActiveGuard guard;
    CopyActorSceneFields(scene, object, g_orig_scene_copy_player_fields);
}

} // namespace

extern "C" void __fastcall DrawPlayerFilterUnit(void* unit, void* drawCtx, FnUnitDraw_t draw) {
    DetourActiveGuard guard;
    const auto target = reinterpret_cast<std::uintptr_t>(draw) - g_base;
    switch (target) {
    case kRvaFnUMhGuiDraw:
    case kRvaFnCGuiDraw: {
        // All uMhGUI / cGUI units are single-instance and bake 3D->2D coordinates strictly for VP[0]
        // (0x1418BBB60 hardcodes viewportIdx == 0). Skip compositing VP[0]'s Pass 0x10 2D HUD/nameplates
        // onto secondary viewport VP[3] (SubDisplay / PiP / Split).
        if (drawCtx) {
            const std::uint32_t vpIdx =
                (CRefAt<std::uint32_t>(drawCtx, kOffDrawCtxViewportBits) >> 16U) & 0xFU;
            if (vpIdx == kAllySecondaryViewportIdx) {
                return;
            }
        }
        break;
    }
    case kRvaHookUNewDofFilterDraw:
    case kRvaHookURadialBlurFilterDraw:
    case kRvaHookUDepthColorFilterDraw:
        if (ShouldSkipLocalPlayerFilterDraw(unit, drawCtx)) return;
        break;
    case kRvaHookUImagePlaneFilterDraw: {
        const auto* defaultView = ShouldForceHostFocus() ? &g_players.Host() : &PresentationView();
        bool skipAll = false;
        const auto* view = ResolveDrawContextPlayerView(drawCtx, defaultView, &skipAll);
        if (skipAll || !ShouldDrawPlayerFade(unit, view)) return;
        break;
    }
    default:
        break;
    }
    draw(unit, drawCtx);
}

bool InstallRenderFadeHooks(HookArena& arena) {
    bool ok = true;
    ok = ok && InstallRelativeCallHook(
        arena, g_hk_plmaster_aim_fade_call, "PlMaster::updateAimEffect camera fade", g_base + kRvaHookPlMasterAimFadeCall,
        kProloguePlMasterAimFadeCall, sizeof(kProloguePlMasterAimFadeCall),
        reinterpret_cast<void*>(&Detour_PlMasterAimFadeCall));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_stime_kill, "sTime::killEffects", g_base + kRvaHookSTimeKillEffects,
        kPrologueSTimeKillEffects, sizeof(kPrologueSTimeKillEffects),
        reinterpret_cast<void*>(&Detour_STimeKillEffects),
        reinterpret_cast<void**>(&g_orig_stime_kill_effects));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_player_parts_scene, "Player Parts Scene", g_base + kRvaHookPlayerPartsScene,
        kProloguePlayerPartsScene, sizeof(kProloguePlayerPartsScene),
        reinterpret_cast<void*>(&Detour_PlayerPartsScene), reinterpret_cast<void**>(&g_orig_player_parts_scene));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_secondary_parts_scene, "Secondary Parts Scene", g_base + kRvaHookSecondaryPartsScene,
        kPrologueSecondaryPartsScene, sizeof(kPrologueSecondaryPartsScene),
        reinterpret_cast<void*>(&Detour_SecondaryPartsScene), reinterpret_cast<void**>(&g_orig_secondary_parts_scene));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_claw_scene_view, "Claw Scene View", g_base + kRvaHookClawSceneView,
        kPrologueClawSceneView, sizeof(kPrologueClawSceneView),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_death_update_fade, "Death Update Fade", g_base + kRvaHookDeathUpdateFade,
        kPrologueDeathUpdateFade, sizeof(kPrologueDeathUpdateFade),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_death_end_fade, "Death End Fade", g_base + kRvaHookDeathEndFade,
        kPrologueDeathEndFade, sizeof(kPrologueDeathEndFade),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_player_unit_scene_view, "Player Unit Scene View", g_base + kRvaHookPlayerUnitSceneView,
        kProloguePlayerUnitSceneView, sizeof(kProloguePlayerUnitSceneView),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_player_secondary_scene_view, "Player Secondary Scene View", g_base + kRvaHookPlayerSecondarySceneView,
        kProloguePlayerSecondarySceneView, sizeof(kProloguePlayerSecondarySceneView),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_weapon_scene_view, "Weapon Scene View", g_base + kRvaHookWeaponSceneView,
        kPrologueWeaponSceneView, sizeof(kPrologueWeaponSceneView),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_weapon_child_scene_view, "Weapon Child Scene View", g_base + kRvaHookWeaponChildSceneView,
        kPrologueWeaponChildSceneView, sizeof(kPrologueWeaponChildSceneView),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_kinsect_scene_view, "Kinsect Scene View", g_base + kRvaHookKinsectSceneView,
        kPrologueKinsectSceneView, sizeof(kPrologueKinsectSceneView),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_camera_effect_view_actor, "Camera Effect View Actor", g_base + kRvaHookCameraEffectViewActor,
        kPrologueCameraEffectViewActor, sizeof(kPrologueCameraEffectViewActor),
        reinterpret_cast<void*>(&Detour_ViewedActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_lighting_effect_controller, "Lighting Effect Controller", g_base + kRvaHookLightingEffectController,
        kPrologueLightingEffectController, sizeof(kPrologueLightingEffectController),
        reinterpret_cast<void*>(&Detour_LocalController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_lighting_reset_controller, "Lighting Reset Controller", g_base + kRvaHookLightingResetController,
        kPrologueLightingResetController, sizeof(kPrologueLightingResetController),
        reinterpret_cast<void*>(&Detour_LocalController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_music_action_lighting_controller, "Music Action Lighting Controller", g_base + kRvaHookMusicActionLightingController,
        kPrologueMusicActionLightingController, sizeof(kPrologueMusicActionLightingController),
        reinterpret_cast<void*>(&Detour_LocalController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_respawn_lighting_controller, "Respawn Lighting Controller", g_base + kRvaHookRespawnLightingController,
        kPrologueRespawnLightingController, sizeof(kPrologueRespawnLightingController),
        reinterpret_cast<void*>(&Detour_LocalController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_player_init_lighting_controller, "Player Init Lighting Controller", g_base + kRvaHookPlayerInitLightingController,
        kProloguePlayerInitLightingController, sizeof(kProloguePlayerInitLightingController),
        reinterpret_cast<void*>(&Detour_InitLightingController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_player_init_world_lighting, "Player Init World Lighting", g_base + kRvaHookPlayerInitWorldLighting,
        kProloguePlayerInitWorldLighting, sizeof(kProloguePlayerInitWorldLighting),
        reinterpret_cast<void*>(&Detour_WorldAuthorityPlayer));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_renderer_view_controller1b19a30, "Renderer View Controller1B19A30", g_base + kRvaHookRendererViewController1B19A30,
        kPrologueRendererViewController1B19A30, sizeof(kPrologueRendererViewController1B19A30),
        reinterpret_cast<void*>(&Detour_RendererViewController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_renderer_view_controller1b19b40, "Renderer View Controller1B19B40", g_base + kRvaHookRendererViewController1B19B40,
        kPrologueRendererViewController1B19B40, sizeof(kPrologueRendererViewController1B19B40),
        reinterpret_cast<void*>(&Detour_RendererViewController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_renderer_view_controller1b19c60, "Renderer View Controller1B19C60", g_base + kRvaHookRendererViewController1B19C60,
        kPrologueRendererViewController1B19C60, sizeof(kPrologueRendererViewController1B19C60),
        reinterpret_cast<void*>(&Detour_RendererViewController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_renderer_view_controller1b19d00, "Renderer View Controller1B19D00", g_base + kRvaHookRendererViewController1B19D00,
        kPrologueRendererViewController1B19D00, sizeof(kPrologueRendererViewController1B19D00),
        reinterpret_cast<void*>(&Detour_RendererViewController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_renderer_view_controller1b19da0, "Renderer View Controller1B19DA0", g_base + kRvaHookRendererViewController1B19DA0,
        kPrologueRendererViewController1B19DA0, sizeof(kPrologueRendererViewController1B19DA0),
        reinterpret_cast<void*>(&Detour_RendererViewController));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_weapon_scene_move, "Weapon Scene Move", g_base + kRvaHookWeaponSceneMove,
        kPrologueWeaponSceneMove, sizeof(kPrologueWeaponSceneMove),
        reinterpret_cast<void*>(&Detour_OwnedTick<kRvaHookWeaponSceneMove, ObjectBoundary::WeaponInit>),
        reinterpret_cast<void**>(&g_owned_tick<kRvaHookWeaponSceneMove>));

    ok = ok && InstallByteCompareHook(
        arena, g_hk_death_end_fade_completion, "Death End Fade Completion", g_base + kRvaHookDeathEndFadeCompletion,
        kPrologueDeathEndFadeCompletion, sizeof(kPrologueDeathEndFadeCompletion),
        reinterpret_cast<void*>(&CompareDeathFadeCompletion));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_actor_cleanup_scene_flag, "Actor Cleanup Scene Flag", g_base + kRvaHookActorCleanupSceneFlag,
        kPrologueActorCleanupSceneFlag, sizeof(kPrologueActorCleanupSceneFlag),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallDirectReplaceHook(
        g_hk_scene_set_weapon_mode, "Scene Set Weapon Mode", g_base + kRvaHookSceneSetWeaponMode,
        kPrologueSceneSetWeaponMode, sizeof(kPrologueSceneSetWeaponMode),
        reinterpret_cast<void*>(&Detour_SceneSetWeaponMode));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_scene_update_weapon_mode, "Scene Update Weapon Mode", g_base + kRvaHookSceneUpdateWeaponMode,
        kPrologueSceneUpdateWeaponMode, sizeof(kPrologueSceneUpdateWeaponMode),
        reinterpret_cast<void*>(&Detour_SceneUpdateWeaponMode),
        reinterpret_cast<void**>(&g_orig_scene_update_weapon_mode));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_scene_copy_weapon, "Scene Copy Weapon", g_base + kRvaHookSceneCopyWeapon,
        kPrologueSceneCopyWeapon, sizeof(kPrologueSceneCopyWeapon),
        reinterpret_cast<void*>(&Detour_SceneCopyWeapon),
        reinterpret_cast<void**>(&g_orig_scene_copy_weapon));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_scene_copy_player, "Scene Copy Player", g_base + kRvaHookSceneCopyPlayer,
        kPrologueSceneCopyPlayer, sizeof(kPrologueSceneCopyPlayer),
        reinterpret_cast<void*>(&Detour_SceneCopyPlayer),
        reinterpret_cast<void**>(&g_orig_scene_copy_player));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_scene_copy_player_fields, "Scene Copy Player Fields", g_base + kRvaHookSceneCopyPlayerFields,
        kPrologueSceneCopyPlayerFields, sizeof(kPrologueSceneCopyPlayerFields),
        reinterpret_cast<void*>(&Detour_SceneCopyPlayerFields),
        reinterpret_cast<void**>(&g_orig_scene_copy_player_fields));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_sscreenblur_set_a, "sScreenBlur::setA", g_base + kRvaHookSScreenBlurSetA,
        kPrologueSScreenBlurSetA, sizeof(kPrologueSScreenBlurSetA),
        reinterpret_cast<void*>(&Detour_SScreenBlurSetA),
        reinterpret_cast<void**>(&g_orig_sscreenblur_set_a));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_sscreenblur_set_b, "sScreenBlur::setB", g_base + kRvaHookSScreenBlurSetB,
        kPrologueSScreenBlurSetB, sizeof(kPrologueSScreenBlurSetB),
        reinterpret_cast<void*>(&Detour_SScreenBlurSetB),
        reinterpret_cast<void**>(&g_orig_sscreenblur_set_b));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_cfade_start, "cFade::startFade", g_base + kRvaHookCFadeStart,
        kPrologueCFadeStart, sizeof(kPrologueCFadeStart),
        reinterpret_cast<void*>(&Detour_CFadeStart),
        reinterpret_cast<void**>(&g_orig_cfade_start));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_dof_far_output, "DofFar output", g_base + kRvaHookDofFarOutput,
        kPrologueDofFarOutput, sizeof(kPrologueDofFarOutput),
        reinterpret_cast<void*>(&LoadPlayerDofOutput));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_dof_near_output, "DofNear output", g_base + kRvaHookDofNearOutput,
        kPrologueDofNearOutput, sizeof(kPrologueDofNearOutput),
        reinterpret_cast<void*>(&LoadPlayerDofOutput));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_dof_far_scale_output, "DofFarScale output", g_base + kRvaHookDofFarScaleOutput,
        kPrologueDofFarScaleOutput, sizeof(kPrologueDofFarScaleOutput),
        reinterpret_cast<void*>(&LoadPlayerDofOutput));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_dof_near_scale_output, "DofNearScale output", g_base + kRvaHookDofNearScaleOutput,
        kPrologueDofNearScaleOutput, sizeof(kPrologueDofNearScaleOutput),
        reinterpret_cast<void*>(&LoadPlayerDofOutput));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_dof_reset_far_output, "DofResetFar output", g_base + kRvaHookDofResetFarOutput,
        kPrologueDofResetFarOutput, sizeof(kPrologueDofResetFarOutput),
        reinterpret_cast<void*>(&LoadPlayerDofResetStart));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_dof_reset_near_output, "DofResetNear output", g_base + kRvaHookDofResetNearOutput,
        kPrologueDofResetNearOutput, sizeof(kPrologueDofResetNearOutput),
        reinterpret_cast<void*>(&LoadPlayerDofResetOutput));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_dof_reset_far_scale_output, "DofResetFarScale output", g_base + kRvaHookDofResetFarScaleOutput,
        kPrologueDofResetFarScaleOutput, sizeof(kPrologueDofResetFarScaleOutput),
        reinterpret_cast<void*>(&LoadPlayerDofResetOutput));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_dof_reset_near_scale_output, "DofResetNearScale output", g_base + kRvaHookDofResetNearScaleOutput,
        kPrologueDofResetNearScaleOutput, sizeof(kPrologueDofResetNearScaleOutput),
        reinterpret_cast<void*>(&LoadPlayerDofResetOutput));

    ok = ok && InstallByteCompareHook(
        arena, g_hk_cact_die_compare_fade, "cActDie fade completion", g_base + kRvaHookCActDieCompareFade,
        kPrologueCActDieCompareFade, sizeof(kPrologueCActDieCompareFade),
        reinterpret_cast<void*>(&CompareDeathFadeCompletion));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_player_render_fade, "preMove render fade reset", g_base + kRvaHookPlayerRenderFade,
        kProloguePlayerRenderFade, sizeof(kProloguePlayerRenderFade),
        reinterpret_cast<void*>(&Detour_PlayerRenderFade));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_pre_move_render_origin, "PreMoveRenderOrigin", g_base + kRvaHookPreMoveRenderOrigin,
        kProloguePreMoveRenderOrigin, sizeof(kProloguePreMoveRenderOrigin),
        reinterpret_cast<void*>(&LoadActorProjectionRcx));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_pre_move_render_position, "PreMoveRenderPosition", g_base + kRvaHookPreMoveRenderPosition,
        kProloguePreMoveRenderPosition, sizeof(kProloguePreMoveRenderPosition),
        reinterpret_cast<void*>(&LoadActorProjectionRcx));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_player_init_light_output, "PlayerInitLightOutput", g_base + kRvaHookPlayerInitLightOutput,
        kProloguePlayerInitLightOutput, sizeof(kProloguePlayerInitLightOutput),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_player_light_output, "PlayerLightOutput", g_base + kRvaHookPlayerLightOutput,
        kProloguePlayerLightOutput, sizeof(kProloguePlayerLightOutput),
        reinterpret_cast<void*>(&LoadActorProjectionRcx));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_player_light_scale_output, "PlayerLightScaleOutput", g_base + kRvaHookPlayerLightScaleOutput,
        kProloguePlayerLightScaleOutput, sizeof(kProloguePlayerLightScaleOutput),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_camera_event_render_output, "CameraEventRenderOutput", g_base + kRvaHookCameraEventRenderOutput,
        kPrologueCameraEventRenderOutput, sizeof(kPrologueCameraEventRenderOutput),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_fade_arrival, "FadeArrival", g_base + kRvaHookFadeArrival,
        kPrologueFadeArrival, sizeof(kPrologueFadeArrival),
        reinterpret_cast<void*>(&LoadActorProjectionRcx));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_fade_travel_start, "FadeTravelStart", g_base + kRvaHookFadeTravelStart,
        kPrologueFadeTravelStart, sizeof(kPrologueFadeTravelStart),
        reinterpret_cast<void*>(&LoadActorProjectionRdx));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_fade_travel_restart, "FadeTravelRestart", g_base + kRvaHookFadeTravelRestart,
        kPrologueFadeTravelRestart, sizeof(kPrologueFadeTravelRestart),
        reinterpret_cast<void*>(&LoadActorProjectionRcx));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_fade_farcaster_start, "FadeFarcasterStart", g_base + kRvaHookFadeFarcasterStart,
        kPrologueFadeFarcasterStart, sizeof(kPrologueFadeFarcasterStart),
        reinterpret_cast<void*>(&LoadActorProjectionRcx));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_fade_farcaster_state, "FadeFarcasterState", g_base + kRvaHookFadeFarcasterState,
        kPrologueFadeFarcasterState, sizeof(kPrologueFadeFarcasterState),
        reinterpret_cast<void*>(&LoadActorProjectionRdx));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_fade_event_start, "FadeEventStart", g_base + kRvaHookFadeEventStart,
        kPrologueFadeEventStart, sizeof(kPrologueFadeEventStart),
        reinterpret_cast<void*>(&LoadActorProjectionRcx));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_fade_pre_move, "FadePreMove", g_base + kRvaHookFadePreMove,
        kPrologueFadePreMove, sizeof(kPrologueFadePreMove),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_time_effect_update, "sTime::updateEffectParameters", g_base + kRvaHookTimeEffectUpdate,
        kPrologueTimeEffectUpdate, sizeof(kPrologueTimeEffectUpdate),
        reinterpret_cast<void*>(&Detour_TimeEffectUpdate), reinterpret_cast<void**>(&g_orig_time_effect_update), 15U);

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_time_effect_reset, "PlMaster reset time effects", g_base + kRvaHookTimeEffectReset,
        kPrologueTimeEffectReset, sizeof(kPrologueTimeEffectReset),
        reinterpret_cast<void*>(&Detour_TimeEffectReset));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_time_effects_clear_request, "TimeEffectsClearRequest", g_base + kRvaHookTimeEffectsClearRequest,
        kPrologueTimeEffectsClearRequest, sizeof(kPrologueTimeEffectsClearRequest),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_time_effects_start_request, "TimeEffectsStartRequest", g_base + kRvaHookTimeEffectsStartRequest,
        kPrologueTimeEffectsStartRequest, sizeof(kPrologueTimeEffectsStartRequest),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_time_effects_start_latch, "TimeEffectsStartLatch", g_base + kRvaHookTimeEffectsStartLatch,
        kPrologueTimeEffectsStartLatch, sizeof(kPrologueTimeEffectsStartLatch),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_time_effects_event_request, "TimeEffectsEventRequest", g_base + kRvaHookTimeEffectsEventRequest,
        kPrologueTimeEffectsEventRequest, sizeof(kPrologueTimeEffectsEventRequest),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_time_effects_event_latch, "TimeEffectsEventLatch", g_base + kRvaHookTimeEffectsEventLatch,
        kPrologueTimeEffectsEventLatch, sizeof(kPrologueTimeEffectsEventLatch),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_travel_time_effect_reset, "travel stage time effects", g_base + kRvaHookTravelTimeEffectReset,
        kPrologueTravelTimeEffectReset, sizeof(kPrologueTravelTimeEffectReset),
        reinterpret_cast<void*>(&Detour_StageTimeEffects));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_travel_render_fade, "travel render fade reset", g_base + kRvaHookTravelRenderFade,
        kPrologueTravelRenderFade, sizeof(kPrologueTravelRenderFade),
        reinterpret_cast<void*>(&Detour_PlayerRenderFade));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_player_init_time_effects, "PlMaster init time effects", g_base + kRvaHookPlayerInitTimeEffects,
        kProloguePlayerInitTimeEffects, sizeof(kProloguePlayerInitTimeEffects),
        reinterpret_cast<void*>(&Detour_StageTimeEffects));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_fade_travel_wait, "FadeTravelWait", g_base + kRvaHookFadeTravelWait,
        kPrologueFadeTravelWait, sizeof(kPrologueFadeTravelWait),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_fade_event_phase_first, "FadeEventPhaseFirst", g_base + kRvaHookFadeEventPhaseFirst,
        kPrologueFadeEventPhaseFirst, sizeof(kPrologueFadeEventPhaseFirst),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_fade_event_phase_second, "FadeEventPhaseSecond", g_base + kRvaHookFadeEventPhaseSecond,
        kPrologueFadeEventPhaseSecond, sizeof(kPrologueFadeEventPhaseSecond),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_fade_event_phase_third, "FadeEventPhaseThird", g_base + kRvaHookFadeEventPhaseThird,
        kPrologueFadeEventPhaseThird, sizeof(kPrologueFadeEventPhaseThird),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_fade_event_phase_fourth, "FadeEventPhaseFourth", g_base + kRvaHookFadeEventPhaseFourth,
        kPrologueFadeEventPhaseFourth, sizeof(kPrologueFadeEventPhaseFourth),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_fade_event_enable, "FadeEventEnable", g_base + kRvaHookFadeEventEnable,
        kPrologueFadeEventEnable, sizeof(kPrologueFadeEventEnable),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_fade_event_disable, "FadeEventDisable", g_base + kRvaHookFadeEventDisable,
        kPrologueFadeEventDisable, sizeof(kPrologueFadeEventDisable),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_event_render_position, "PlMaster event render position", g_base + kRvaHookEventRenderPosition,
        kPrologueEventRenderPosition, sizeof(kPrologueEventRenderPosition),
        reinterpret_cast<void*>(&LoadPlayerEventRenderOutput));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_event_render_reload, "PlMaster event render reload", g_base + kRvaHookEventRenderReload,
        kPrologueEventRenderReload, sizeof(kPrologueEventRenderReload),
        reinterpret_cast<void*>(&LoadPlayerEventRenderOutput));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_sfade_stop_channel, "sFade::move stop channel", g_base + kRvaHookSFadeStopChannelCall,
        kPrologueSFadeStopChannelCall, sizeof(kPrologueSFadeStopChannelCall),
        reinterpret_cast<void*>(&Detour_SFadeChannel<kRvaFnCFadeStop>));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_sfade_advance_channel, "sFade::move advance channel", g_base + kRvaHookSFadeAdvanceChannelCall,
        kPrologueSFadeAdvanceChannelCall, sizeof(kPrologueSFadeAdvanceChannelCall),
        reinterpret_cast<void*>(&Detour_SFadeChannel<kRvaFnCFadeAdvance>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uimage_plane_filter_draw, "uImagePlaneFilter::draw", g_base + kRvaHookUImagePlaneFilterDraw,
        kPrologueUImagePlaneFilterDraw, sizeof(kPrologueUImagePlaneFilterDraw),
        reinterpret_cast<void*>(&Detour_UImagePlaneFilterDraw),
        reinterpret_cast<void**>(&g_orig_uimage_plane_filter_draw));

    ok = ok && InstallDrawDispatchHook(
        arena, g_hk_cunit_filter_draw_dispatch, "cUnit filter draw dispatch", g_base + kRvaHookCUnitFilterDrawDispatch,
        kPrologueCUnitFilterDrawDispatch, sizeof(kPrologueCUnitFilterDrawDispatch),
        reinterpret_cast<void*>(&DispatchFilterDraw));

    ok = ok && InstallDirectReplaceHook(
        g_hk_smhtelemetry_record, "sMhTelemetry::record", g_base + kRvaHookSMhTelemetryRecord,
        kPrologueSMhTelemetryRecord, sizeof(kPrologueSMhTelemetryRecord),
        reinterpret_cast<void*>(&Detour_SMhTelemetryRecord));

    ok = ok && InstallDirectReplaceHook(
        g_hk_led_record_argument, "sLED::recordArgument", g_base + kRvaHookLedRecordArgument,
        kPrologueLedRecordArgument, sizeof(kPrologueLedRecordArgument),
        reinterpret_cast<void*>(&Detour_LedRecordArgument));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_led_submit, "sLED::submit", g_base + kRvaHookLedSubmit,
        kPrologueLedSubmit, sizeof(kPrologueLedSubmit),
        reinterpret_cast<void*>(&Detour_LedSubmit), reinterpret_cast<void**>(&g_orig_led_submit));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_plmaster_phase2_cam_and_filter, "PlMaster::phase2CamAndFilter",
        g_base + kRvaHookPlMasterPhase2CamAndFilter,
        kProloguePlMasterPhase2CamAndFilter, sizeof(kProloguePlMasterPhase2CamAndFilter),
        reinterpret_cast<void*>(&Detour_PlMasterPhase2CamAndFilter),
        reinterpret_cast<void**>(&g_orig_plmaster_phase2_cam_and_filter));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_scamera_draw, "sCamera::draw", g_base + kRvaHookSCameraDraw,
        kPrologueSCameraDraw, sizeof(kPrologueSCameraDraw),
        reinterpret_cast<void*>(&Detour_SCameraDraw),
        reinterpret_cast<void**>(&g_orig_scamera_draw));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_smhrender_resolve_display, "sMhRender::resolveDisplay",
        g_base + kRvaHookSMhRenderResolveDisplay,
        kPrologueSMhRenderResolveDisplay, sizeof(kPrologueSMhRenderResolveDisplay),
        reinterpret_cast<void*>(&Detour_SMhRenderResolveDisplay),
        reinterpret_cast<void**>(&g_orig_smhrender_resolve_display));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_render_device_present, "cRenderDevice::Present",
        g_base + kRvaHookRenderDevicePresent,
        kPrologueRenderDevicePresent, sizeof(kPrologueRenderDevicePresent),
        reinterpret_cast<void*>(&Detour_RenderDevicePresent),
        reinterpret_cast<void**>(&g_orig_render_device_present));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_unew_dof_filter_draw, "uNewDofFilter::draw", g_base + kRvaHookUNewDofFilterDraw,
        kPrologueUNewDofFilterDraw, sizeof(kPrologueUNewDofFilterDraw),
        reinterpret_cast<void*>(&Detour_UNewDofFilterDraw),
        reinterpret_cast<void**>(&g_orig_unew_dof_filter_draw));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uradial_blur_filter_draw, "uRadialBlurFilter::draw", g_base + kRvaHookURadialBlurFilterDraw,
        kPrologueURadialBlurFilterDraw, sizeof(kPrologueURadialBlurFilterDraw),
        reinterpret_cast<void*>(&Detour_URadialBlurFilterDraw),
        reinterpret_cast<void**>(&g_orig_uradial_blur_filter_draw));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_udepth_color_filter_draw, "uDepthColorFilter::draw", g_base + kRvaHookUDepthColorFilterDraw,
        kPrologueUDepthColorFilterDraw, sizeof(kPrologueUDepthColorFilterDraw),
        reinterpret_cast<void*>(&Detour_UDepthColorFilterDraw),
        reinterpret_cast<void**>(&g_orig_udepth_color_filter_draw));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_scamera_world_to_screen, "sCamera::worldToScreen",
        g_base + kRvaHookSCameraWorldToScreen,
        kPrologueSCameraWorldToScreen, sizeof(kPrologueSCameraWorldToScreen),
        reinterpret_cast<void*>(&Detour_SCameraWorldToScreen),
        reinterpret_cast<void**>(&g_orig_scamera_world_to_screen));

    return ok;
}

bool RemoveRenderFadeHooks() {
    bool allRestored = true;
    allRestored = RemoveHook(g_hk_scene_copy_player_fields) && allRestored;
    allRestored = RemoveHook(g_hk_scene_copy_player) && allRestored;
    allRestored = RemoveHook(g_hk_scene_copy_weapon) && allRestored;
    allRestored = RemoveHook(g_hk_scene_update_weapon_mode) && allRestored;
    allRestored = RemoveHook(g_hk_scene_set_weapon_mode) && allRestored;
    allRestored = RemoveHook(g_hk_actor_cleanup_scene_flag) && allRestored;
    allRestored = RemoveHook(g_hk_death_end_fade_completion) && allRestored;
    allRestored = RemoveHook(g_hk_weapon_scene_move) && allRestored;
    allRestored = RemoveHook(g_hk_renderer_view_controller1b19da0) && allRestored;
    allRestored = RemoveHook(g_hk_renderer_view_controller1b19d00) && allRestored;
    allRestored = RemoveHook(g_hk_renderer_view_controller1b19c60) && allRestored;
    allRestored = RemoveHook(g_hk_renderer_view_controller1b19b40) && allRestored;
    allRestored = RemoveHook(g_hk_renderer_view_controller1b19a30) && allRestored;
    allRestored = RemoveHook(g_hk_player_init_world_lighting) && allRestored;
    allRestored = RemoveHook(g_hk_player_init_lighting_controller) && allRestored;
    allRestored = RemoveHook(g_hk_respawn_lighting_controller) && allRestored;
    allRestored = RemoveHook(g_hk_music_action_lighting_controller) && allRestored;
    allRestored = RemoveHook(g_hk_lighting_reset_controller) && allRestored;
    allRestored = RemoveHook(g_hk_lighting_effect_controller) && allRestored;
    allRestored = RemoveHook(g_hk_camera_effect_view_actor) && allRestored;
    allRestored = RemoveHook(g_hk_kinsect_scene_view) && allRestored;
    allRestored = RemoveHook(g_hk_weapon_child_scene_view) && allRestored;
    allRestored = RemoveHook(g_hk_weapon_scene_view) && allRestored;
    allRestored = RemoveHook(g_hk_player_secondary_scene_view) && allRestored;
    allRestored = RemoveHook(g_hk_player_unit_scene_view) && allRestored;
    allRestored = RemoveHook(g_hk_death_end_fade) && allRestored;
    allRestored = RemoveHook(g_hk_death_update_fade) && allRestored;
    allRestored = RemoveHook(g_hk_claw_scene_view) && allRestored;
    allRestored = RemoveHook(g_hk_player_parts_scene) && allRestored;
    allRestored = RemoveHook(g_hk_secondary_parts_scene) && allRestored;
    allRestored = RemoveHook(g_hk_led_submit) && allRestored;
    allRestored = RemoveHook(g_hk_led_record_argument) && allRestored;
    allRestored = RemoveHook(g_hk_scamera_world_to_screen) && allRestored;
    allRestored = RemoveHook(g_hk_udepth_color_filter_draw) && allRestored;
    allRestored = RemoveHook(g_hk_uradial_blur_filter_draw) && allRestored;
    allRestored = RemoveHook(g_hk_unew_dof_filter_draw) && allRestored;
    allRestored = RemoveHook(g_hk_render_device_present) && allRestored;
    allRestored = RemoveHook(g_hk_smhrender_resolve_display) && allRestored;
    allRestored = RemoveHook(g_hk_scamera_draw) && allRestored;
    allRestored = RemoveHook(g_hk_plmaster_phase2_cam_and_filter) && allRestored;
    allRestored = RemoveHook(g_hk_smhtelemetry_record) && allRestored;
    allRestored = RemoveHook(g_hk_cfade_start) && allRestored;
    allRestored = RemoveHook(g_hk_cact_die_compare_fade) && allRestored;
    allRestored = RemoveHook(g_hk_player_render_fade) && allRestored;
    allRestored = RemoveHook(g_hk_pre_move_render_origin) && allRestored;
    allRestored = RemoveHook(g_hk_pre_move_render_position) && allRestored;
    allRestored = RemoveHook(g_hk_player_init_light_output) && allRestored;
    allRestored = RemoveHook(g_hk_player_light_output) && allRestored;
    allRestored = RemoveHook(g_hk_player_light_scale_output) && allRestored;
    allRestored = RemoveHook(g_hk_camera_event_render_output) && allRestored;
    allRestored = RemoveHook(g_hk_fade_arrival) && allRestored;
    allRestored = RemoveHook(g_hk_fade_travel_start) && allRestored;
    allRestored = RemoveHook(g_hk_fade_travel_restart) && allRestored;
    allRestored = RemoveHook(g_hk_fade_farcaster_start) && allRestored;
    allRestored = RemoveHook(g_hk_fade_farcaster_state) && allRestored;
    allRestored = RemoveHook(g_hk_fade_event_start) && allRestored;
    allRestored = RemoveHook(g_hk_fade_pre_move) && allRestored;
    allRestored = RemoveHook(g_hk_time_effect_update) && allRestored;
    allRestored = RemoveHook(g_hk_time_effect_reset) && allRestored;
    allRestored = RemoveHook(g_hk_time_effects_clear_request) && allRestored;
    allRestored = RemoveHook(g_hk_time_effects_start_request) && allRestored;
    allRestored = RemoveHook(g_hk_time_effects_start_latch) && allRestored;
    allRestored = RemoveHook(g_hk_time_effects_event_request) && allRestored;
    allRestored = RemoveHook(g_hk_time_effects_event_latch) && allRestored;
    allRestored = RemoveHook(g_hk_travel_time_effect_reset) && allRestored;
    allRestored = RemoveHook(g_hk_travel_render_fade) && allRestored;
    allRestored = RemoveHook(g_hk_player_init_time_effects) && allRestored;
    allRestored = RemoveHook(g_hk_fade_travel_wait) && allRestored;
    allRestored = RemoveHook(g_hk_fade_event_phase_first) && allRestored;
    allRestored = RemoveHook(g_hk_fade_event_phase_second) && allRestored;
    allRestored = RemoveHook(g_hk_fade_event_phase_third) && allRestored;
    allRestored = RemoveHook(g_hk_fade_event_phase_fourth) && allRestored;
    allRestored = RemoveHook(g_hk_fade_event_enable) && allRestored;
    allRestored = RemoveHook(g_hk_fade_event_disable) && allRestored;
    allRestored = RemoveHook(g_hk_event_render_position) && allRestored;
    allRestored = RemoveHook(g_hk_event_render_reload) && allRestored;
    allRestored = RemoveHook(g_hk_sfade_stop_channel) && allRestored;
    allRestored = RemoveHook(g_hk_sfade_advance_channel) && allRestored;
    allRestored = RemoveHook(g_hk_uimage_plane_filter_draw) && allRestored;
    allRestored = RemoveHook(g_hk_cunit_filter_draw_dispatch) && allRestored;
    allRestored = RemoveHook(g_hk_dof_far_output) && allRestored;
    allRestored = RemoveHook(g_hk_dof_near_output) && allRestored;
    allRestored = RemoveHook(g_hk_dof_far_scale_output) && allRestored;
    allRestored = RemoveHook(g_hk_dof_near_scale_output) && allRestored;
    allRestored = RemoveHook(g_hk_dof_reset_far_output) && allRestored;
    allRestored = RemoveHook(g_hk_dof_reset_near_output) && allRestored;
    allRestored = RemoveHook(g_hk_dof_reset_far_scale_output) && allRestored;
    allRestored = RemoveHook(g_hk_dof_reset_near_scale_output) && allRestored;
    allRestored = RemoveHook(g_hk_sscreenblur_set_b) && allRestored;
    allRestored = RemoveHook(g_hk_sscreenblur_set_a) && allRestored;
    allRestored = RemoveHook(g_hk_stime_kill) && allRestored;
    allRestored = RemoveHook(g_hk_plmaster_aim_fade_call) && allRestored;
    return allRestored;
}

} // namespace mhw_ally
