// ============================================================================
//  Camera, Interpolation, Shake & Wwise Audio Hooks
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
#include "mhw_ally/engine/hooks/player_combat_rvas.h"

#include <cstring>

namespace mhw_ally {

FnSCameraSetActiveCamRaw_t g_orig_scamera_set_active_cam_raw = nullptr;

namespace {

constexpr std::uint8_t kPrologueMusicStopView[5] = {0xE8, 0x60, 0xE4, 0x3C, 0x00};

constexpr std::uint8_t kPrologueMusicFourthView[5] = {0xE8, 0x42, 0xE4, 0x3C, 0x00};

constexpr std::uint8_t kPrologueMusicThirdView[5] = {0xE8, 0xF9, 0xE3, 0x3C, 0x00};

constexpr std::uint8_t kPrologueMusicSecondView[5] = {0xE8, 0xB3, 0xE3, 0x3C, 0x00};

constexpr std::uint8_t kPrologueMusicFirstView[5] = {0xE8, 0x7C, 0xE3, 0x3C, 0x00};

constexpr std::uint8_t kPrologueDeathUpdateInput[5] = {0xE8, 0xBF, 0x1F, 0x3F, 0x00};

constexpr std::uint8_t kPrologueDeathEndInput[5] = {0xE8, 0x7F, 0x18, 0x3F, 0x00};

constexpr std::uint8_t kPrologueQuestExitCameraActor[5] = {0xE8, 0x75, 0xFF, 0xAF, 0xFF};

constexpr std::uint8_t kPrologueQuestExitCameraController[5] = {0xE8, 0xD9, 0x27, 0x96, 0xFF};

constexpr std::uint8_t kPrologueResetCameraActor[5] = {0xE8, 0x4B, 0xE6, 0x07, 0x00};

constexpr std::uint8_t kPrologueStageCameraWorldActor[5] = {0xE8, 0x0F, 0x40, 0x8B, 0x00};

constexpr std::uint8_t kPrologueStageCameraWorldParticipant[5] = {0xE8, 0x7F, 0xC0, 0x99, 0x00};

constexpr std::uint8_t kPrologueActorCameraGeometry[5] = {0xE8, 0xD9, 0x35, 0x83, 0x00};

constexpr std::uint8_t kPrologueDeathEndAction[14] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0xD9, 0xBA, 0x9B, 0x00, 0x00, 0x00};

constexpr std::uint8_t kPrologueStageMusicAction[14] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x51, 0x28};

// Verified 15.23 prologues. Trampolines copy raw bytes except for explicitly audited relative operands.
constexpr std::uint8_t kPrologueSMhCameraMove[19] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x20, 0x55, 0x48, 0x8D, 0x68, 0xB8, 0x48, 0x81, 0xEC, 0x40, 0x01, 0x00, 0x00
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

constexpr std::uint8_t kPrologueSMhWwiseUpdateListener[18] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x55, 0x48, 0x8D, 0x6C, 0x24, 0xA0, 0x48, 0x81, 0xEC, 0x60, 0x01, 0x00, 0x00
};

constexpr std::uint8_t kPrologueSWwiseBgmManagerMove[16] = {
    0x40, 0x53, 0x56, 0x41, 0x55, 0x48, 0x83, 0xEC, 0x60, 0x48, 0x8B, 0x51, 0x50, 0x4C, 0x8B, 0xE9
};

constexpr std::uint8_t kPrologueSWwiseSpacialDataMove[17] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x80, 0xB9, 0x79, 0x0F, 0x00, 0x00, 0x01
};

constexpr std::uint8_t kPrologueCCamShakeMgrUpdate[17] = {
    0x48, 0x8B, 0xC4, 0x55, 0x41, 0x56, 0x48, 0x81, 0xEC, 0x98, 0x00, 0x00, 0x00, 0x48, 0x89, 0x58, 0x10
};

constexpr std::uint8_t kPrologueCameraEventParticipant[5] = {
    0xE8, 0xB6, 0x83, 0x99, 0x00,
};

constexpr std::uint8_t kPrologueRespawnAudioEvent[5] = {
    0xE8, 0xC4, 0x91, 0x76, 0x00,
};

constexpr std::uint8_t kPrologueRespawnAudioTransition[5] = {
    0xE8, 0xB0, 0x8C, 0x76, 0x00,
};

constexpr std::uint8_t kPrologueCameraEventDirtyStart[7] = {
    0x48, 0x8B, 0x05, 0x1E, 0x85, 0xA8, 0x04,
};

constexpr std::uint8_t kPrologueCameraEventDirtyEnd[7] = {
    0x48, 0x8B, 0x05, 0x45, 0x86, 0xA8, 0x04,
};

constexpr std::uint8_t kPrologueCameraEventTransition[7] = {
    0x48, 0x8B, 0x0D, 0x24, 0x8F, 0xA8, 0x04,
};

constexpr std::uint8_t kPrologueCameraLensFallback[7] = {
    0x48, 0x8B, 0x05, 0xB1, 0x4B, 0xF2, 0x03,
};

constexpr std::uint8_t kPrologueCameraLensActive[7] = {
    0x48, 0x8B, 0x05, 0x80, 0x4B, 0xF2, 0x03,
};

constexpr std::uint8_t kPrologueCameraShakeAdd[15] = {
    0x4C, 0x89, 0x44, 0x24, 0x18, 0x48, 0x89, 0x54, 0x24, 0x10, 0x48, 0x89,
    0x4C, 0x24, 0x08,
};

constexpr std::uint8_t kPrologueCameraShakeSelect[5] = {
    0xE8, 0x19, 0x5D, 0x7C, 0xFE,
};

constexpr std::uint8_t kPrologueCameraEventCompanion[5] = {
    0xE8, 0xF0, 0xFA, 0x98, 0x00,
};

constexpr std::uint8_t kPrologueCameraEventOtherCompanions[5] = {
    0xE8, 0x14, 0xFC, 0x98, 0x00,
};

constexpr std::uint8_t kPrologueInterpolationCameraMove[18] = {
    0x4C, 0x8B, 0xDC, 0x53, 0x48, 0x81, 0xEC, 0xC0, 0x00, 0x00, 0x00, 0x80,
    0xB9, 0xA0, 0x01, 0x00, 0x00, 0x00,
};

constexpr std::uint8_t kProloguePlayerCameraRequest[15] = {
    0x40, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x80, 0x79, 0x30, 0x00, 0x48, 0x89,
    0x5C, 0x24, 0x50,
};

constexpr std::uint8_t kPrologueInterpolationInstantOutput[7] = {
    0x48, 0x8B, 0x05, 0x29, 0x5C, 0x24, 0x03,
};

constexpr std::uint8_t kPrologueInterpolationDirectOutput[7] = {
    0x48, 0x8B, 0x05, 0xDD, 0x5B, 0x24, 0x03,
};

constexpr std::uint8_t kPrologueInterpolationStartOutput[7] = {
    0x48, 0x8B, 0x05, 0x85, 0x5B, 0x24, 0x03,
};

constexpr std::uint8_t kPrologueInterpolationDirty[7] = {
    0x48, 0x8B, 0x05, 0x3B, 0xF9, 0x08, 0x03,
};

constexpr std::uint8_t kPrologueInterpolationCameraMatrix[7] = {
    0x48, 0x8B, 0x0D, 0x98, 0x63, 0x24, 0x03,
};

constexpr std::uint8_t kPrologueInterpolationStopOutput[7] = {
    0x48, 0x8B, 0x05, 0xDC, 0x5D, 0x24, 0x03,
};

constexpr std::uint8_t kPrologueInterpolationActiveCheck[7] = {
    0x48, 0x8B, 0x0D, 0x0F, 0x5E, 0x24, 0x03,
};

constexpr std::uint8_t kProloguePlayerCameraLens[16] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0x81, 0x90, 0x1E, 0x00,
    0x00, 0x48, 0x8B, 0xD9,
};

constexpr std::uint8_t kProloguePlayerCameraFadeRequest[15] = {
    0x40, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x80, 0x79, 0x30, 0x00, 0x48, 0x89,
    0x5C, 0x24, 0x40,
};

constexpr std::uint8_t kProloguePlayerCameraRestoreRequest[15] = {
    0x40, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x80, 0x79, 0x30, 0x00, 0x48, 0x89,
    0x5C, 0x24, 0x40,
};

constexpr std::uint8_t kProloguePlayerInitSoundOutput[7] = {
    0x48, 0x8B, 0x05, 0xFD, 0x6A, 0xFD, 0x02,
};

constexpr std::uint8_t kPrologueActiveCameraForOwner[17] = {
    0x48, 0x63, 0x05, 0x6D, 0x60, 0xA1, 0x01, 0x4C, 0x8B, 0xC1, 0x48, 0x69,
    0xC0, 0xA0, 0x01, 0x00, 0x00,
};

constexpr std::uint8_t kPrologueActorBgm[5] = {
    0xE8, 0x49, 0x4E, 0x45, 0x00,
};

constexpr std::uint8_t kPrologueEventActiveCameraOutput[7] = {
    0x48, 0x8B, 0x05, 0x82, 0x27, 0x21, 0x03,
};

constexpr std::uint8_t kPrologueWeaponListenerActor[5] = {
    0xE8, 0x30, 0x86, 0xBE, 0xFF
};

constexpr std::uint8_t kProloguePlayerSoundEquip[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89, 0x74, 0x24, 0x18
};

constexpr std::uint8_t kPrologueSoundEquipActor[5] = {
    0xE8, 0xEA, 0x15, 0xB0, 0xFF
};

constexpr std::uint8_t kPrologueActorSoundPublish[7] = {
    0x48, 0x8B, 0x05, 0x7F, 0xD1, 0xFC, 0x02
};

constexpr std::uint8_t kPrologueQuestSoundOverride[7] = {
    0x48, 0x8B, 0x05, 0x2F, 0xD1, 0xFC, 0x02
};

constexpr std::uint8_t kPrologueInstancingActionActor[5] = {
    0xE8, 0x31, 0x97, 0x40, 0x00
};

constexpr std::uint8_t kPrologueActInstancingPublish[7] = {
    0x48, 0x8B, 0x05, 0xCF, 0xBA, 0xA8, 0x03
};

constexpr std::uint8_t kPrologueActionStartListener[5] = {
    0xE8, 0xC0, 0x9C, 0x92, 0x00
};

constexpr std::uint8_t kPrologueActionEndListener[5] = {
    0xE8, 0x4F, 0x3F, 0x92, 0x00
};

constexpr std::uint8_t kPrologueAreaBeginListener[5] = {
    0xE8, 0x87, 0x5E, 0x40, 0x00
};

constexpr std::uint8_t kPrologueAreaEndListener[5] = {
    0xE8, 0xC1, 0x5D, 0x40, 0x00
};

constexpr std::uint8_t kPrologueActionResetListener[5] = {
    0xE8, 0xB0, 0x24, 0x2B, 0x00
};

constexpr std::uint8_t kPrologueWeaponStatusListener[5] = {
    0xE8, 0xAB, 0xB4, 0xBC, 0xFF
};

constexpr std::uint8_t kPrologueSoundWriter[6] = {
    0x89, 0x91, 0x30, 0x04, 0x00, 0x00
};

constexpr std::uint8_t kPrologueCameraEventEndMonsterCall[5] = {0xE8, 0xF2, 0x06, 0xF4, 0xFF};

constexpr std::uint8_t kPrologueCActDieUpdate[15] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x48, 0x8B, 0xD9, 0x33, 0xD2, 0x48, 0x8B, 0x49, 0x28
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

constexpr std::uint8_t kPrologueUMhCameraMove[15] = {
    0x40, 0x53, 0x48, 0x81, 0xEC, 0x80, 0x00, 0x00, 0x00, 0x8B, 0x81, 0xB0, 0x17, 0x00, 0x00
};

InlineHook g_hk_weapon_listener_actor;

InlineHook g_hk_player_sound_equip;

InlineHook g_hk_sound_equip_actor;

InlineHook g_hk_actor_sound_publish;

InlineHook g_hk_quest_sound_override;

InlineHook g_hk_instancing_action_actor;

InlineHook g_hk_act_instancing_publish;

InlineHook g_hk_action_start_listener;

InlineHook g_hk_action_end_listener;

InlineHook g_hk_area_begin_listener;

InlineHook g_hk_area_end_listener;

InlineHook g_hk_action_reset_listener;

InlineHook g_hk_weapon_status_listener;

InlineHook g_hk_sound_writer;

InlineHook g_hk_music_stop_view;

InlineHook g_hk_music_fourth_view;

InlineHook g_hk_music_third_view;

InlineHook g_hk_music_second_view;

InlineHook g_hk_music_first_view;

InlineHook g_hk_death_update_input;

InlineHook g_hk_death_end_input;

InlineHook g_hk_quest_exit_camera_actor;

InlineHook g_hk_quest_exit_camera_controller;

InlineHook g_hk_reset_camera_actor;

InlineHook g_hk_stage_camera_world_actor;

InlineHook g_hk_stage_camera_world_participant;

InlineHook g_hk_actor_camera_geometry;

InlineHook g_hk_death_end_action;

InlineHook g_hk_stage_music_action;

InlineHook g_hk_camera_event_end_monster_call;

InlineHook g_hk_cact_die_update;

InlineHook g_hk_camera_event_participant;

InlineHook g_hk_respawn_audio_event;

InlineHook g_hk_respawn_audio_transition;

InlineHook g_hk_camera_event_dirty_start;

InlineHook g_hk_camera_event_dirty_end;

InlineHook g_hk_camera_event_transition;

InlineHook g_hk_camera_lens_fallback;

InlineHook g_hk_camera_lens_active;

InlineHook g_hk_camera_shake_add;

FnAddCameraShake_t g_orig_camera_shake_add = nullptr;

InlineHook g_hk_camera_shake_select;

InlineHook g_hk_camera_event_companion;

InlineHook g_hk_camera_event_other_companions;

InlineHook g_hk_interpolation_camera_move;

FnVoidPtr_t g_orig_interpolation_camera_move = nullptr;

InlineHook g_hk_player_camera_request;

FnPlayerCameraRequest_t g_orig_player_camera_request = nullptr;

InlineHook g_hk_interpolation_instant_output;

InlineHook g_hk_interpolation_direct_output;

InlineHook g_hk_interpolation_start_output;

InlineHook g_hk_interpolation_dirty;

InlineHook g_hk_interpolation_camera_matrix;

InlineHook g_hk_interpolation_stop_output;

InlineHook g_hk_interpolation_active_check;

InlineHook g_hk_player_camera_lens;

FnFloatPtr_t g_orig_player_camera_lens = nullptr;

InlineHook g_hk_player_camera_fade_request;

FnCameraFadeRequest_t g_orig_player_camera_fade_request = nullptr;

InlineHook g_hk_player_camera_restore_request;

FnCameraFadeRequest_t g_orig_player_camera_restore_request = nullptr;

InlineHook g_hk_player_init_sound_output;

InlineHook g_hk_active_camera_for_owner;

FnSPlayerGetMainPlayer_t g_orig_active_camera_for_owner = nullptr;

InlineHook g_hk_actor_bgm;

InlineHook g_hk_event_active_camera_output;

InlineHook g_hk_ccamshakemgr_stop;

InlineHook g_hk_plcamctrl_sub99b50;

InlineHook g_hk_plcamctrl_move;

InlineHook g_hk_plcamctrl_update_auto_target;

InlineHook g_hk_plcamctrl_read_mouse_delta;

InlineHook g_hk_plcamctrl_update_render_dof;

InlineHook g_hk_smhcam_clear_all_shakes;

InlineHook g_hk_smhcam_add_shake;

InlineHook g_hk_umhcamera_move;

InlineHook g_hk_smhcamera_move;

FnVoidPtr_t g_orig_smhcamera_move = nullptr;

InlineHook g_hk_scamera_set_active_cam_raw;

InlineHook g_hk_smhcamera_blend_to_cam;

FnSMhCameraBlendToCam_t g_orig_smhcamera_blend_to_cam = nullptr;

InlineHook g_hk_smhcamera_return_to_main;

FnSMhCameraReturnToMain_t g_orig_smhcamera_return_to_main = nullptr;

InlineHook g_hk_smhcamera_return_to_main_2;

FnSMhCameraReturnToMain_t g_orig_smhcamera_return_to_main_2 = nullptr;

InlineHook g_hk_smhcamera_return_to_main_instant;

FnVoidPtr_t g_orig_smhcamera_return_to_main_instant = nullptr;

InlineHook g_hk_smhwwise_update_listener;

FnVoidPtr_t g_orig_smhwwise_update_listener = nullptr;

InlineHook g_hk_swwise_bgm_move;

FnVoidPtr_t g_orig_swwise_bgm_move = nullptr;

InlineHook g_hk_swwise_spacial_move;

FnVoidPtr_t g_orig_swwise_spacial_move = nullptr;

InlineHook g_hk_ccamshakemgr_update;

FnVoidPtr_t g_orig_ccamshakemgr_update = nullptr;

FnUPlayerU8_t            g_orig_cact_die_update            = nullptr;

FnCCamShakeMgrStop_t          g_orig_ccamshakemgr_stop             = nullptr;

FnVoidPtr_t                   g_orig_plcamctrl_sub99b50            = nullptr;

FnVoidPtr_t                   g_orig_plcamctrl_move                = nullptr;

FnVoidPtr_t                   g_orig_plcamctrl_update_auto_target  = nullptr;

FnPlCamCtrlReadMouseDelta_t   g_orig_plcamctrl_read_mouse_delta    = nullptr;

FnVoidPtr_t                   g_orig_plcamctrl_update_render_dof   = nullptr;

FnVoidPtr_t                   g_orig_smhcam_clear_all_shakes       = nullptr;

FnSMhCamAddShake_t            g_orig_smhcam_add_shake              = nullptr;

FnVoidPtr_t                   g_orig_umhcamera_move                = nullptr;

LocalPlayerContext* FindCameraControllerContext(void* camCtrl) {
    if (!camCtrl) return nullptr;
    auto* ctrl = static_cast<std::uint8_t*>(camCtrl) - kOffPlMasterCamCtrl;
    if (auto* ctx = g_players.FindByCtrl(ctrl)) return ctx;
    auto* cam = CRefAt<void*>(camCtrl, kOffPlCamCtrlCamera);
    if (auto* ctx = g_players.FindByCam(cam)) return ctx;
    const auto* host = GetHostMainPlayer(ReadGlobalPtr(g_base, kRvaGlobalSPlayer));
    return cam && IsUnitLive(host) && CRefAt<void*>(host, kOffUPlayerCamera) == cam ? &g_players.Host() : nullptr;
}

void* __fastcall Detour_ActiveCameraForOwner(void* cameraSystem) {
    DetourActiveGuard guard;
    return QueryPlayerActiveCamera(cameraSystem, g_orig_active_camera_for_owner);
}

void __fastcall Detour_ActorBgm(void* bgm) {
    DetourActiveGuard guard;
    if (IsCurrentContextViewFocus()) EngineFn<FnVoidPtr_t>(g_base, kRvaFnActorBgm)(bgm);
}

std::uint8_t __fastcall Detour_QuestExitCameraActor(void* players, void* player) {
    DetourActiveGuard guard;
    if (IsDispatchingQuestExit()) return IsCurrentContextViewFocus();
    return Detour_SPlayerIsMainPlayer(players, player);
}

void* __fastcall Detour_QuestExitCameraController(void* player) {
    DetourActiveGuard guard;
    if (IsDispatchingQuestExit() && !IsCurrentContextViewFocus()) return nullptr;
    return Detour_LocalController(player);
}

void* __fastcall Detour_ResetCameraActor(void* players) {
    DetourActiveGuard guard;
    if (auto* owner = CurrentProjectedContext()) {
        if (auto* player = owner->identity.player.load(std::memory_order_acquire); IsUnitLive(player)) return player;
    }
    return GetHostMainPlayer(players);
}

float __fastcall Detour_PlayerCameraLens(void* cameraController) {
    DetourActiveGuard guard;
    auto* owner = FindCameraControllerContext(cameraController);
    SimContextScope scope(owner);
    PlayerPresentationScope presentation(owner, owner && owner->HasWorldAuthority() && ShouldForceHostFocus());
    return g_orig_player_camera_lens(cameraController);
}

void* __fastcall Detour_CameraEventParticipant(void* players, std::uint32_t index) {
    DetourActiveGuard guard;
    using FnGet = void*(__fastcall*)(void*, std::uint32_t);
    auto* participant = EngineFn<FnGet>(g_base, kRvaFnCameraEventParticipant)(players, index);
    if (!IsPersonalCameraEvent()) return participant;
    auto* owner = CurrentSimContext();
    return owner && owner->identity.player.load(std::memory_order_acquire) == participant ? participant : nullptr;
}

void __fastcall Detour_RespawnAudioEvent(void* voice, void* event) {
    DetourActiveGuard guard;
    if (IsCurrentContextViewFocus()) EngineFn<void(__fastcall*)(void*, void*)>(g_base, kRvaFnRespawnAudioEvent)(voice, event);
}

void __fastcall Detour_RespawnAudioTransition(void* voice, void* stage, void* event) {
    DetourActiveGuard guard;
    if (IsCurrentContextViewFocus()) {
        EngineFn<void(__fastcall*)(void*, void*, void*)>(g_base, kRvaFnRespawnAudioTransition)(voice, stage, event);
    }
}

void __fastcall Detour_SMhWwiseUpdateListener(void* mgr) {
    DetourActiveGuard guard;
    RebindAudioFocus(nullptr, nullptr, true);
    g_orig_smhwwise_update_listener(mgr);
}

void __fastcall Detour_SWwiseBgmManagerMove(void* mgr) {
    DetourActiveGuard guard;
    RebindAudioFocus(mgr, nullptr, false);
    g_orig_swwise_bgm_move(mgr);
}

void __fastcall Detour_SWwiseSpacialDataMove(void* spacial) {
    DetourActiveGuard guard;
    RebindAudioFocus(nullptr, nullptr, true);
    g_orig_swwise_spacial_move(spacial);
}

void __fastcall Detour_CCamShakeMgrUpdate(void* shakeMgr) {
    DetourActiveGuard guard;
    UpdatePlayerCameraShakes(shakeMgr, g_orig_ccamshakemgr_update);
}

using SoundEquipFn = void(__fastcall*)(void*, std::int32_t, std::uint8_t);

SoundEquipFn g_orig_player_sound_equip = nullptr;

void __fastcall Detour_PlayerSoundEquip(void* player, std::int32_t kind, std::uint8_t flags) {
    DetourActiveGuard guard;
    auto* actor = IsUnitLive(player) ? g_players.FindByPlayer(player) : nullptr;
    SimContextScope scope(actor);
    g_orig_player_sound_equip(player, kind, flags);
    if (actor && IsUnitLive(player)) RecordSoundEquip(*actor, player);
}

std::uint8_t __fastcall Detour_CActDieUpdate(void* action) {
    DetourActiveGuard guard;
    return RunDeathAction(action, g_orig_cact_die_update);
}

void __fastcall Detour_CCamShakeMgrStop(void* shakeMgr, std::int32_t idx) {
    DetourActiveGuard guard;
    StopPlayerCameraShake(shakeMgr, idx, g_orig_ccamshakemgr_stop);
}

void __fastcall Detour_PlCamCtrlSub99B50(void* camCtrl) {
    DetourActiveGuard guard;
    if (CurrentProjectedContext()) {
        return;
    }
    g_orig_plcamctrl_sub99b50(camCtrl);
}

void __fastcall Detour_PlCamCtrlMove(void* camCtrl) {
    DetourActiveGuard guard;
    auto* ctx = FindCameraControllerContext(camCtrl);
    SimContextScope execScope(ctx);
    PlayerPresentationScope presentation(ctx, ctx && ctx->HasWorldAuthority() && ShouldForceHostFocus());
    g_orig_plcamctrl_move(camCtrl);
}

void __fastcall Detour_PlCamCtrlUpdateAutoTarget(void* camCtrl) {
    DetourActiveGuard guard;
    auto* ctx = FindCameraControllerContext(camCtrl);
    SimContextScope execScope(ctx, kSimFlagNone, 0.0f, ctx != nullptr);
    g_orig_plcamctrl_update_auto_target(camCtrl);
}

void __fastcall Detour_CameraEventEndMonsterCall(void* monster, std::uint8_t enabled) {
    DetourActiveGuard guard;
    using FnSetCameraEventFlag = void(__fastcall*)(void*, std::uint8_t);
    EngineFn<FnSetCameraEventFlag>(g_base, kRvaFnEmSetCameraEventFlag)(monster, enabled);
}

float* __fastcall Detour_PlCamCtrlReadMouseDelta(void* camCtrl, float* outVec2) {
    DetourActiveGuard guard;
    if (!IsCurrentContextControlFocus()) {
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
    UpdatePlayerDof(camCtrl, FindCameraControllerContext(camCtrl), g_orig_plcamctrl_update_render_dof);
}

void __fastcall Detour_SMhCamClearAllShakes(void* sMhCam) {
    DetourActiveGuard guard;
    if (!IsSuppressingSTimeKill()) ClearPlayerCameraShakes(sMhCam, g_orig_smhcam_clear_all_shakes);
}

std::uint32_t __fastcall Detour_SMhCamAddShake(void* sMhCam, const void* param, const float* pos) {
    DetourActiveGuard guard;
    return g_orig_smhcam_add_shake(sMhCam, param, pos);
}

std::uint32_t __fastcall Detour_CameraShakeAdd(void* manager, const void* param, const float* position) {
    DetourActiveGuard guard;
    return AddPlayerCameraShake(manager, param, position, g_orig_camera_shake_add);
}

void* __fastcall Detour_CameraShakeSelect(void* manager) {
    DetourActiveGuard guard;
    return GetPresentedCameraShake(manager);
}

void __fastcall Detour_CameraEventCompanion(void* system) {
    DetourActiveGuard guard;
    SetCameraEventCompanionFlags(system, false);
}

void __fastcall Detour_CameraEventOtherCompanions(void* system) {
    DetourActiveGuard guard;
    SetCameraEventCompanionFlags(system, true);
}

bool IsNonDesiredLocalPlayerCam(const void* cam, const LocalPlayerContext* desired) {
    if (!cam) return false;
    if (IsOtherPlayerCamera(cam, *desired)) return true;
    if (!desired->IsHost() && cam == GetLiveHostCamera()) return true;
    const auto* owner = g_players.FindAllyByCam(cam);
    return owner && owner != desired;
}

void ReconcileViewportCamera(void* sMhCam, const LocalPlayerContext* desired) {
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
    const bool worldCamera = ShouldForceHostFocus();
    auto* view = worldCamera ? &g_players.Host() : CurrentViewFocusContext();
    const PlayerContextRef generation(view);
    auto* active = worldCamera ? nullptr : GetPlayerActiveCamera(*view);
    if (active) {
        if (CRefAt<void*>(sMhCam, kOffSMhCameraActive) != active) {
            g_orig_scamera_set_active_cam_raw(sMhCam, 0, active);
        }
    } else {
        ReconcileViewportCamera(sMhCam, view);
    }
    if (generation.Get() != view) view = &g_players.Host();
    if (!worldCamera) {
        CommitPlayerCameraRequests(sMhCam, *view, g_orig_player_camera_request,
                                   g_orig_player_camera_fade_request, g_orig_player_camera_restore_request);
        CommitPlayerRenderState(*view);
        CommitPlayerDof(*view);
    }
    CommitPlayerEventPosition(*view);
    PublishPresentationView(*view);
    CommitTimeEffectPresentation(*view);
    SubmitHudPresentation(*view);
    SubmitPlayerChat(*view, g_orig_schat_show_message);
    if (IsSubDisplayEnabled()) {
        const bool newlyActivatedSub = SyncSubDisplayViewport(
            sMhCam, worldCamera ? nullptr : view, g_orig_scamera_set_active_cam_raw, GetLiveHostCamera());
        MoveCameraWithPlayerShakes(sMhCam, g_orig_smhcamera_move);
        FinalizeSubDisplayViewportMatrices(sMhCam, newlyActivatedSub);
    } else {
        ResetSubDisplayViewport(sMhCam, g_orig_scamera_set_active_cam_raw);
        const bool newlyActivatedVp3 = SyncLegacySecondaryViewport(
            sMhCam, worldCamera ? nullptr : view, g_orig_scamera_set_active_cam_raw, GetLiveHostCamera());
        MoveCameraWithPlayerShakes(sMhCam, g_orig_smhcamera_move);
        FinalizeLegacySecondaryViewportMatrices(sMhCam, newlyActivatedVp3);
    }
}

bool ShouldBlockCameraTarget(const void* cam) {
    if (ShouldForceHostFocus()) return CurrentProjectedContext() || g_players.FindAllyByCam(cam);
    return !IsCurrentContextViewFocus() || IsNonDesiredLocalPlayerCam(cam, g_focus.GetViewFocusContext());
}

void __fastcall Detour_SCameraSetActiveCamRaw(void* sCam, std::int32_t vpIdx, void* cam) {
    DetourActiveGuard guard;
    if (RecordPlayerActiveCamera(sCam, vpIdx, cam)) return;
    if (vpIdx == 0 && ShouldBlockCameraTarget(cam)) return;
    g_orig_scamera_set_active_cam_raw(sCam, vpIdx, cam);
}

bool IsWorldCameraRequest() {
    auto* owner = CurrentSimContext();
    return !owner || (owner->HasWorldAuthority() && ShouldForceHostFocus());
}

void __fastcall Detour_SMhCameraBlendToCam(void* sMhCam, void* targetCam, const void* blendParam) {
    DetourActiveGuard guard;
    BlendPlayerCamera(sMhCam, targetCam, blendParam, g_orig_smhcamera_blend_to_cam, IsWorldCameraRequest());
}

void __fastcall Detour_SMhCameraReturnToMain(void* sMhCam, const void* blendParam) {
    DetourActiveGuard guard;
    ReturnPlayerCamera(sMhCam, blendParam, g_orig_smhcamera_return_to_main, IsWorldCameraRequest());
}

void __fastcall Detour_SMhCameraReturnToMain2(void* sMhCam, const void* blendParam) {
    DetourActiveGuard guard;
    ReturnPlayerCamera(sMhCam, blendParam, g_orig_smhcamera_return_to_main_2, IsWorldCameraRequest());
}

void __fastcall Detour_SMhCameraReturnToMainInstant(void* sMhCam) {
    DetourActiveGuard guard;
    ReturnPlayerCameraInstant(sMhCam, g_orig_smhcamera_return_to_main_instant, IsWorldCameraRequest());
}

void __fastcall Detour_InterpolationCameraMove(void* camera) {
    DetourActiveGuard guard;
    MovePlayerInterpolation(camera, g_orig_interpolation_camera_move);
}

void __fastcall Detour_PlayerCameraRequest(void* system, std::uint32_t mode, float blend, float duration) {
    DetourActiveGuard guard;
    RequestPlayerCamera(system, mode, blend, duration, g_orig_player_camera_request);
}

void __fastcall Detour_PlayerCameraFadeRequest(void* system, float duration) {
    DetourActiveGuard guard;
    RequestPlayerCameraFade(system, duration, false, g_orig_player_camera_fade_request);
}

void __fastcall Detour_PlayerCameraRestoreRequest(void* system, float duration) {
    DetourActiveGuard guard;
    RequestPlayerCameraFade(system, duration, true, g_orig_player_camera_restore_request);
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
        if (g_focus.GetControlFocusContext() == &ctx && IsInputRecordingActive() &&
            !g_shutting_down.load(std::memory_order_acquire)) {
            CommitHostPostCamTick(CRefAt<float>(cam, kOffUMhCamPitchDeg), CRefAt<float>(cam, kOffUMhCamYawDeg));
        }
        return;
    }

    const bool recording = IsInputRecordingActive();
    void* mainPl = GetHostMainPlayer(ReadGlobalPtr(g_base, kRvaGlobalSPlayer));
    const bool hostCamera = cam && IsUnitLive(mainPl) && CRefAt<void*>(mainPl, kOffUPlayerCamera) == cam;
    if (hostCamera && !g_focus.GetControlFocusContext()->IsHost()) {
        if (void* hostCtrl = CRefAt<void*>(mainPl, kOffUPlayerHmCtrl)) {
            std::memset(static_cast<std::uint8_t*>(hostCtrl) + kOffPlMasterCamCtrl + kOffPlCamCtrlMouseStart,
                        0, 0x28U);
        }
    }
    {
        SimContextScope hostScope(hostCamera ? &g_players.Host() : nullptr);
        g_orig_umhcamera_move(cam);
    }
    if (hostCamera && g_focus.GetControlFocusContext()->IsHost() && recording &&
        !g_shutting_down.load(std::memory_order_acquire)) {
        CommitHostPostCamTick(CRefAt<float>(cam, kOffUMhCamPitchDeg), CRefAt<float>(cam, kOffUMhCamYawDeg));
    }
}

FnUPlayerU8_t g_orig_death_end_action = nullptr;

std::uint8_t __fastcall Detour_DeathEndAction(void* action) {
    DetourActiveGuard guard;
    return RunDeathAction(action, g_orig_death_end_action);
}

void __fastcall Detour_ActorCameraGeometry(void* camera, const void* geometry) {
    DetourActiveGuard guard;
    if (IsCurrentContextViewFocus()) {
        using Apply = void(__fastcall*)(void*, const void*);
        EngineFn<Apply>(g_base, kRvaFnActorCameraGeometry)(camera, geometry);
    }
}

} // namespace

bool InstallCameraAudioHooks(HookArena& arena) {
    bool ok = true;
    ok = ok && InstallRelativeCallHook(
        arena, g_hk_camera_event_end_monster_call, "cPlCameraEvent::end monster camera flag",
        g_base + kRvaHookCameraEventEndMonsterCall,
        kPrologueCameraEventEndMonsterCall, sizeof(kPrologueCameraEventEndMonsterCall),
        reinterpret_cast<void*>(&Detour_CameraEventEndMonsterCall));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_weapon_listener_actor, "Weapon change listener actor", g_base + kRvaHookWeaponListenerActor,
        kPrologueWeaponListenerActor, sizeof(kPrologueWeaponListenerActor),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_player_sound_equip, "uPlayer sound equip", g_base + kRvaHookPlayerSoundEquip,
        kProloguePlayerSoundEquip, sizeof(kProloguePlayerSoundEquip),
        reinterpret_cast<void*>(&Detour_PlayerSoundEquip),
        reinterpret_cast<void**>(&g_orig_player_sound_equip));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_sound_equip_actor, "Sound equip actor", g_base + kRvaHookSoundEquipActor,
        kPrologueSoundEquipActor, sizeof(kPrologueSoundEquipActor),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_actor_sound_publish, "Actor sound output", g_base + kRvaHookActorSoundPublish,
        kPrologueActorSoundPublish, sizeof(kPrologueActorSoundPublish),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_quest_sound_override, "Quest sound override", g_base + kRvaHookQuestSoundOverride,
        kPrologueQuestSoundOverride, sizeof(kPrologueQuestSoundOverride),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_instancing_action_actor, "Instancing action actor", g_base + kRvaHookInstancingActionActor,
        kPrologueInstancingActionActor, sizeof(kPrologueInstancingActionActor),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_act_instancing_publish, "Act instancing view output", g_base + kRvaHookActInstancingPublish,
        kPrologueActInstancingPublish, sizeof(kPrologueActInstancingPublish),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_action_start_listener, "ActionStartListener", g_base + kRvaHookActionStartListener,
        kPrologueActionStartListener, sizeof(kPrologueActionStartListener),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_action_end_listener, "ActionEndListener", g_base + kRvaHookActionEndListener,
        kPrologueActionEndListener, sizeof(kPrologueActionEndListener),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_area_begin_listener, "AreaBeginListener", g_base + kRvaHookAreaBeginListener,
        kPrologueAreaBeginListener, sizeof(kPrologueAreaBeginListener),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_area_end_listener, "AreaEndListener", g_base + kRvaHookAreaEndListener,
        kPrologueAreaEndListener, sizeof(kPrologueAreaEndListener),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_action_reset_listener, "ActionResetListener", g_base + kRvaHookActionResetListener,
        kPrologueActionResetListener, sizeof(kPrologueActionResetListener),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_weapon_status_listener, "WeaponStatusListener", g_base + kRvaHookWeaponStatusListener,
        kPrologueWeaponStatusListener, sizeof(kPrologueWeaponStatusListener),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));

    ok = ok && InstallInstructionCallHook(
        arena, g_hk_sound_writer, "sMhSound view-owned setter", g_base + kRvaHookSoundWriter,
        kPrologueSoundWriter, sizeof(kPrologueSoundWriter),
        reinterpret_cast<void*>(&StoreSoundOperand));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_music_stop_view, "Music Stop View", g_base + kRvaHookMusicStopView,
        kPrologueMusicStopView, sizeof(kPrologueMusicStopView),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_music_fourth_view, "Music Fourth View", g_base + kRvaHookMusicFourthView,
        kPrologueMusicFourthView, sizeof(kPrologueMusicFourthView),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_music_third_view, "Music Third View", g_base + kRvaHookMusicThirdView,
        kPrologueMusicThirdView, sizeof(kPrologueMusicThirdView),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_music_second_view, "Music Second View", g_base + kRvaHookMusicSecondView,
        kPrologueMusicSecondView, sizeof(kPrologueMusicSecondView),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_music_first_view, "Music First View", g_base + kRvaHookMusicFirstView,
        kPrologueMusicFirstView, sizeof(kPrologueMusicFirstView),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_death_update_input, "Death Update Input", g_base + kRvaHookDeathUpdateInput,
        kPrologueDeathUpdateInput, sizeof(kPrologueDeathUpdateInput),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_death_end_input, "Death End Input", g_base + kRvaHookDeathEndInput,
        kPrologueDeathEndInput, sizeof(kPrologueDeathEndInput),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_quest_exit_camera_actor, "Quest Exit Camera Actor", g_base + kRvaHookQuestExitCameraActor,
        kPrologueQuestExitCameraActor, sizeof(kPrologueQuestExitCameraActor),
        reinterpret_cast<void*>(&Detour_QuestExitCameraActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_quest_exit_camera_controller, "Quest Exit Camera Controller", g_base + kRvaHookQuestExitCameraController,
        kPrologueQuestExitCameraController, sizeof(kPrologueQuestExitCameraController),
        reinterpret_cast<void*>(&Detour_QuestExitCameraController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_reset_camera_actor, "Reset Camera Actor", g_base + kRvaHookResetCameraActor,
        kPrologueResetCameraActor, sizeof(kPrologueResetCameraActor),
        reinterpret_cast<void*>(&Detour_ResetCameraActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_stage_camera_world_actor, "Stage Camera World Actor", g_base + kRvaHookStageCameraWorldActor,
        kPrologueStageCameraWorldActor, sizeof(kPrologueStageCameraWorldActor),
        reinterpret_cast<void*>(&Detour_WorldAuthorityPlayer));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_stage_camera_world_participant, "Stage Camera World Participant", g_base + kRvaHookStageCameraWorldParticipant,
        kPrologueStageCameraWorldParticipant, sizeof(kPrologueStageCameraWorldParticipant),
        reinterpret_cast<void*>(&Detour_WorldAuthorityPlayer));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_actor_camera_geometry, "Actor Camera Geometry", g_base + kRvaHookActorCameraGeometry,
        kPrologueActorCameraGeometry, sizeof(kPrologueActorCameraGeometry),
        reinterpret_cast<void*>(&Detour_ActorCameraGeometry));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_death_end_action, "Death End Action", g_base + kRvaHookDeathEndAction,
        kPrologueDeathEndAction, sizeof(kPrologueDeathEndAction),
        reinterpret_cast<void*>(&Detour_DeathEndAction),
        reinterpret_cast<void**>(&g_orig_death_end_action));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_stage_music_action, "Stage Music Action", g_base + kRvaHookStageMusicAction,
        kPrologueStageMusicAction, sizeof(kPrologueStageMusicAction),
        reinterpret_cast<void*>(&Detour_ActorAction<void, kRvaHookStageMusicAction>),
        reinterpret_cast<void**>(&g_actor_action<void, kRvaHookStageMusicAction>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_cact_die_update, "cActDie::onUpdate", g_base + kRvaHookCActDieUpdate,
        kPrologueCActDieUpdate, sizeof(kPrologueCActDieUpdate),
        reinterpret_cast<void*>(&Detour_CActDieUpdate),
        reinterpret_cast<void**>(&g_orig_cact_die_update));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_camera_event_participant, "phase 2 camera event participant", g_base + kRvaHookCameraEventParticipant,
        kPrologueCameraEventParticipant, sizeof(kPrologueCameraEventParticipant),
        reinterpret_cast<void*>(&Detour_CameraEventParticipant));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_respawn_audio_event, "respawn audio event", g_base + kRvaHookRespawnAudioEvent,
        kPrologueRespawnAudioEvent, sizeof(kPrologueRespawnAudioEvent),
        reinterpret_cast<void*>(&Detour_RespawnAudioEvent));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_respawn_audio_transition, "respawn audio transition", g_base + kRvaHookRespawnAudioTransition,
        kPrologueRespawnAudioTransition, sizeof(kPrologueRespawnAudioTransition),
        reinterpret_cast<void*>(&Detour_RespawnAudioTransition));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_camera_event_dirty_start, "CameraEventDirtyStart", g_base + kRvaHookCameraEventDirtyStart,
        kPrologueCameraEventDirtyStart, sizeof(kPrologueCameraEventDirtyStart),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_camera_event_dirty_end, "CameraEventDirtyEnd", g_base + kRvaHookCameraEventDirtyEnd,
        kPrologueCameraEventDirtyEnd, sizeof(kPrologueCameraEventDirtyEnd),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_camera_event_transition, "CameraEventTransition", g_base + kRvaHookCameraEventTransition,
        kPrologueCameraEventTransition, sizeof(kPrologueCameraEventTransition),
        reinterpret_cast<void*>(&LoadActorProjectionRcx));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_camera_lens_fallback, "CameraLensFallback", g_base + kRvaHookCameraLensFallback,
        kPrologueCameraLensFallback, sizeof(kPrologueCameraLensFallback),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_camera_lens_active, "CameraLensActive", g_base + kRvaHookCameraLensActive,
        kPrologueCameraLensActive, sizeof(kPrologueCameraLensActive),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_camera_shake_add, "cCamShakeMgr::add", g_base + kRvaHookCameraShakeAdd,
        kPrologueCameraShakeAdd, sizeof(kPrologueCameraShakeAdd),
        reinterpret_cast<void*>(&Detour_CameraShakeAdd), reinterpret_cast<void**>(&g_orig_camera_shake_add));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_camera_shake_select, "sMhCamera shake output", g_base + kRvaHookCameraShakeSelect,
        kPrologueCameraShakeSelect, sizeof(kPrologueCameraShakeSelect),
        reinterpret_cast<void*>(&Detour_CameraShakeSelect));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_camera_event_companion, "phase 2 camera event companion", g_base + kRvaHookCameraEventCompanion,
        kPrologueCameraEventCompanion, sizeof(kPrologueCameraEventCompanion),
        reinterpret_cast<void*>(&Detour_CameraEventCompanion));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_camera_event_other_companions, "phase 2 camera event companions", g_base + kRvaHookCameraEventOtherCompanions,
        kPrologueCameraEventOtherCompanions, sizeof(kPrologueCameraEventOtherCompanions),
        reinterpret_cast<void*>(&Detour_CameraEventOtherCompanions));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_interpolation_camera_move, "uInterpolationCamera::move", g_base + kRvaHookInterpolationCameraMove,
        kPrologueInterpolationCameraMove, sizeof(kPrologueInterpolationCameraMove),
        reinterpret_cast<void*>(&Detour_InterpolationCameraMove), reinterpret_cast<void**>(&g_orig_interpolation_camera_move));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_player_camera_request, "sMhCamera owned request", g_base + kRvaHookPlayerCameraRequest,
        kProloguePlayerCameraRequest, sizeof(kProloguePlayerCameraRequest),
        reinterpret_cast<void*>(&Detour_PlayerCameraRequest), reinterpret_cast<void**>(&g_orig_player_camera_request));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_interpolation_instant_output, "InterpolationInstantOutput", g_base + kRvaHookInterpolationInstantOutput,
        kPrologueInterpolationInstantOutput, sizeof(kPrologueInterpolationInstantOutput),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_interpolation_direct_output, "InterpolationDirectOutput", g_base + kRvaHookInterpolationDirectOutput,
        kPrologueInterpolationDirectOutput, sizeof(kPrologueInterpolationDirectOutput),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_interpolation_start_output, "InterpolationStartOutput", g_base + kRvaHookInterpolationStartOutput,
        kPrologueInterpolationStartOutput, sizeof(kPrologueInterpolationStartOutput),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_interpolation_dirty, "InterpolationDirty", g_base + kRvaHookInterpolationDirty,
        kPrologueInterpolationDirty, sizeof(kPrologueInterpolationDirty),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_interpolation_camera_matrix, "InterpolationCameraMatrix", g_base + kRvaHookInterpolationCameraMatrix,
        kPrologueInterpolationCameraMatrix, sizeof(kPrologueInterpolationCameraMatrix),
        reinterpret_cast<void*>(&LoadActorProjectionRcx));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_interpolation_stop_output, "InterpolationStopOutput", g_base + kRvaHookInterpolationStopOutput,
        kPrologueInterpolationStopOutput, sizeof(kPrologueInterpolationStopOutput),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_interpolation_active_check, "InterpolationActiveCheck", g_base + kRvaHookInterpolationActiveCheck,
        kPrologueInterpolationActiveCheck, sizeof(kPrologueInterpolationActiveCheck),
        reinterpret_cast<void*>(&LoadActorProjectionRcx));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_player_camera_lens, "cPlCameraController lens ratio", g_base + kRvaHookPlayerCameraLens,
        kProloguePlayerCameraLens, sizeof(kProloguePlayerCameraLens),
        reinterpret_cast<void*>(&Detour_PlayerCameraLens), reinterpret_cast<void**>(&g_orig_player_camera_lens));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_player_camera_fade_request, "sMhCamera fade request", g_base + kRvaHookPlayerCameraFadeRequest,
        kProloguePlayerCameraFadeRequest, sizeof(kProloguePlayerCameraFadeRequest),
        reinterpret_cast<void*>(&Detour_PlayerCameraFadeRequest), reinterpret_cast<void**>(&g_orig_player_camera_fade_request));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_player_camera_restore_request, "sMhCamera restore request", g_base + kRvaHookPlayerCameraRestoreRequest,
        kProloguePlayerCameraRestoreRequest, sizeof(kProloguePlayerCameraRestoreRequest),
        reinterpret_cast<void*>(&Detour_PlayerCameraRestoreRequest), reinterpret_cast<void**>(&g_orig_player_camera_restore_request));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_player_init_sound_output, "uPlayer init sound latch", g_base + kRvaHookPlayerInitSoundOutput,
        kProloguePlayerInitSoundOutput, sizeof(kProloguePlayerInitSoundOutput),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_active_camera_for_owner, "sMhCamera effective active camera", g_base + kRvaHookActiveCameraForOwner,
        kPrologueActiveCameraForOwner, sizeof(kPrologueActiveCameraForOwner),
        reinterpret_cast<void*>(&Detour_ActiveCameraForOwner), reinterpret_cast<void**>(&g_orig_active_camera_for_owner), 3U);

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_actor_bgm, "actor action BGM", g_base + kRvaHookActorBgm,
        kPrologueActorBgm, sizeof(kPrologueActorBgm),
        reinterpret_cast<void*>(&Detour_ActorBgm));

    ok = ok && InstallPointerLoadHook(
        arena, g_hk_event_active_camera_output, "event active camera", g_base + kRvaHookEventActiveCameraOutput,
        kPrologueEventActiveCameraOutput, sizeof(kPrologueEventActiveCameraOutput),
        reinterpret_cast<void*>(&LoadActorProjectionRax));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_ccamshakemgr_stop, "cCamShakeMgr::stop", g_base + kRvaHookCCamShakeMgrStop,
        kPrologueCCamShakeMgrStop, sizeof(kPrologueCCamShakeMgrStop),
        reinterpret_cast<void*>(&Detour_CCamShakeMgrStop),
        reinterpret_cast<void**>(&g_orig_ccamshakemgr_stop));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_plcamctrl_sub99b50, "cPlCameraController::sub99B50", g_base + kRvaHookPlCamCtrlSub99B50,
        kProloguePlCamCtrlSub99B50, sizeof(kProloguePlCamCtrlSub99B50),
        reinterpret_cast<void*>(&Detour_PlCamCtrlSub99B50),
        reinterpret_cast<void**>(&g_orig_plcamctrl_sub99b50));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_plcamctrl_move, "cPlCameraController::move", g_base + kRvaHookPlCamCtrlMove,
        kProloguePlCamCtrlMove, sizeof(kProloguePlCamCtrlMove),
        reinterpret_cast<void*>(&Detour_PlCamCtrlMove),
        reinterpret_cast<void**>(&g_orig_plcamctrl_move));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_plcamctrl_update_auto_target, "cPlCameraController::updateAutoTarget",
        g_base + kRvaHookPlCamCtrlUpdateAutoTarget,
        kProloguePlCamCtrlUpdateAutoTarget, sizeof(kProloguePlCamCtrlUpdateAutoTarget),
        reinterpret_cast<void*>(&Detour_PlCamCtrlUpdateAutoTarget),
        reinterpret_cast<void**>(&g_orig_plcamctrl_update_auto_target));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_plcamctrl_read_mouse_delta, "cPlCameraController::readMouseDelta",
        g_base + kRvaHookPlCamCtrlReadMouseDelta,
        kProloguePlCamCtrlReadMouseDelta, sizeof(kProloguePlCamCtrlReadMouseDelta),
        reinterpret_cast<void*>(&Detour_PlCamCtrlReadMouseDelta),
        reinterpret_cast<void**>(&g_orig_plcamctrl_read_mouse_delta));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_plcamctrl_update_render_dof, "cPlCameraController::updateRenderDof",
        g_base + kRvaHookPlCamCtrlUpdateRenderDof,
        kProloguePlCamCtrlUpdateRenderDof, sizeof(kProloguePlCamCtrlUpdateRenderDof),
        reinterpret_cast<void*>(&Detour_PlCamCtrlUpdateRenderDof),
        reinterpret_cast<void**>(&g_orig_plcamctrl_update_render_dof));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_smhcam_clear_all_shakes, "sMhCamera::clearAllShakes",
        g_base + kRvaHookSMhCamClearAllShakes,
        kPrologueSMhCamClearAllShakes, sizeof(kPrologueSMhCamClearAllShakes),
        reinterpret_cast<void*>(&Detour_SMhCamClearAllShakes),
        reinterpret_cast<void**>(&g_orig_smhcam_clear_all_shakes));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_smhcam_add_shake, "sMhCamera::addShake",
        g_base + kRvaHookSMhCamAddShake,
        kPrologueSMhCamAddShake, sizeof(kPrologueSMhCamAddShake),
        reinterpret_cast<void*>(&Detour_SMhCamAddShake),
        reinterpret_cast<void**>(&g_orig_smhcam_add_shake));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_umhcamera_move, "uMhCamera::move",
        g_base + kRvaHookUMhCameraMove,
        kPrologueUMhCameraMove, sizeof(kPrologueUMhCameraMove),
        reinterpret_cast<void*>(&Detour_UMhCameraMove),
        reinterpret_cast<void**>(&g_orig_umhcamera_move));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_scamera_set_active_cam_raw, "sCamera::setActiveCamRaw",
        g_base + kRvaHookSCameraSetActiveCamRaw,
        kPrologueSCameraSetActiveCamRaw, sizeof(kPrologueSCameraSetActiveCamRaw),
        reinterpret_cast<void*>(&Detour_SCameraSetActiveCamRaw),
        reinterpret_cast<void**>(&g_orig_scamera_set_active_cam_raw));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_smhcamera_move, "sMhCamera::move", g_base + kRvaHookSMhCameraMove,
        kPrologueSMhCameraMove, sizeof(kPrologueSMhCameraMove),
        reinterpret_cast<void*>(&Detour_SMhCameraMove),
        reinterpret_cast<void**>(&g_orig_smhcamera_move));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_smhcamera_blend_to_cam, "sMhCamera::blendToCam",
        g_base + kRvaHookSMhCameraBlendToCam,
        kPrologueSMhCameraBlendToCam, sizeof(kPrologueSMhCameraBlendToCam),
        reinterpret_cast<void*>(&Detour_SMhCameraBlendToCam),
        reinterpret_cast<void**>(&g_orig_smhcamera_blend_to_cam));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_smhcamera_return_to_main, "sMhCamera::returnToMainPlayerCam",
        g_base + kRvaHookSMhCameraReturnToMain,
        kPrologueSMhCameraReturnToMain, sizeof(kPrologueSMhCameraReturnToMain),
        reinterpret_cast<void*>(&Detour_SMhCameraReturnToMain),
        reinterpret_cast<void**>(&g_orig_smhcamera_return_to_main));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_smhcamera_return_to_main_2, "sMhCamera::returnToMainPlayerCam2",
        g_base + kRvaHookSMhCameraReturnToMain2,
        kPrologueSMhCameraReturnToMain2, sizeof(kPrologueSMhCameraReturnToMain2),
        reinterpret_cast<void*>(&Detour_SMhCameraReturnToMain2),
        reinterpret_cast<void**>(&g_orig_smhcamera_return_to_main_2));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_smhcamera_return_to_main_instant, "sMhCamera::returnToMainPlayerCamInstant",
        g_base + kRvaHookSMhCameraReturnToMainInstant,
        kPrologueSMhCameraReturnToMainInstant, sizeof(kPrologueSMhCameraReturnToMainInstant),
        reinterpret_cast<void*>(&Detour_SMhCameraReturnToMainInstant),
        reinterpret_cast<void**>(&g_orig_smhcamera_return_to_main_instant), 10U);

    ok = ok && InstallTrampolineHook(
        arena, g_hk_smhwwise_update_listener, "sMhWwiseManager::updateListener",
        g_base + kRvaHookSMhWwiseUpdateListener,
        kPrologueSMhWwiseUpdateListener, sizeof(kPrologueSMhWwiseUpdateListener),
        reinterpret_cast<void*>(&Detour_SMhWwiseUpdateListener),
        reinterpret_cast<void**>(&g_orig_smhwwise_update_listener));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_swwise_bgm_move, "sWwiseBgmManager::move",
        g_base + kRvaHookSWwiseBgmManagerMove,
        kPrologueSWwiseBgmManagerMove, sizeof(kPrologueSWwiseBgmManagerMove),
        reinterpret_cast<void*>(&Detour_SWwiseBgmManagerMove),
        reinterpret_cast<void**>(&g_orig_swwise_bgm_move));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_swwise_spacial_move, "sWwiseSpacialData::move",
        g_base + kRvaHookSWwiseSpacialDataMove,
        kPrologueSWwiseSpacialDataMove, sizeof(kPrologueSWwiseSpacialDataMove),
        reinterpret_cast<void*>(&Detour_SWwiseSpacialDataMove),
        reinterpret_cast<void**>(&g_orig_swwise_spacial_move));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_ccamshakemgr_update, "cCamShakeMgr::update",
        g_base + kRvaHookCCamShakeMgrUpdate,
        kPrologueCCamShakeMgrUpdate, sizeof(kPrologueCCamShakeMgrUpdate),
        reinterpret_cast<void*>(&Detour_CCamShakeMgrUpdate),
        reinterpret_cast<void**>(&g_orig_ccamshakemgr_update));

    return ok;
}

bool RemoveCameraAudioHooks() {
    bool allRestored = true;
    allRestored = RemoveHook(g_hk_stage_music_action) && allRestored;
    allRestored = RemoveHook(g_hk_death_end_action) && allRestored;
    allRestored = RemoveHook(g_hk_actor_camera_geometry) && allRestored;
    allRestored = RemoveHook(g_hk_stage_camera_world_participant) && allRestored;
    allRestored = RemoveHook(g_hk_stage_camera_world_actor) && allRestored;
    allRestored = RemoveHook(g_hk_reset_camera_actor) && allRestored;
    allRestored = RemoveHook(g_hk_quest_exit_camera_controller) && allRestored;
    allRestored = RemoveHook(g_hk_quest_exit_camera_actor) && allRestored;
    allRestored = RemoveHook(g_hk_death_end_input) && allRestored;
    allRestored = RemoveHook(g_hk_death_update_input) && allRestored;
    allRestored = RemoveHook(g_hk_music_first_view) && allRestored;
    allRestored = RemoveHook(g_hk_music_second_view) && allRestored;
    allRestored = RemoveHook(g_hk_music_third_view) && allRestored;
    allRestored = RemoveHook(g_hk_music_fourth_view) && allRestored;
    allRestored = RemoveHook(g_hk_music_stop_view) && allRestored;
    allRestored = RemoveHook(g_hk_ccamshakemgr_update) && allRestored;
    allRestored = RemoveHook(g_hk_swwise_spacial_move) && allRestored;
    allRestored = RemoveHook(g_hk_swwise_bgm_move) && allRestored;
    allRestored = RemoveHook(g_hk_smhwwise_update_listener) && allRestored;
    allRestored = RemoveHook(g_hk_smhcamera_return_to_main_instant) && allRestored;
    allRestored = RemoveHook(g_hk_smhcamera_return_to_main_2) && allRestored;
    allRestored = RemoveHook(g_hk_smhcamera_return_to_main) && allRestored;
    allRestored = RemoveHook(g_hk_smhcamera_blend_to_cam) && allRestored;
    allRestored = RemoveHook(g_hk_scamera_set_active_cam_raw) && allRestored;
    allRestored = RemoveHook(g_hk_smhcamera_move) && allRestored;
    allRestored = RemoveHook(g_hk_umhcamera_move) && allRestored;
    allRestored = RemoveHook(g_hk_smhcam_add_shake) && allRestored;
    allRestored = RemoveHook(g_hk_smhcam_clear_all_shakes) && allRestored;
    allRestored = RemoveHook(g_hk_plcamctrl_update_render_dof) && allRestored;
    allRestored = RemoveHook(g_hk_plcamctrl_read_mouse_delta) && allRestored;
    allRestored = RemoveHook(g_hk_plcamctrl_update_auto_target) && allRestored;
    allRestored = RemoveHook(g_hk_plcamctrl_move) && allRestored;
    allRestored = RemoveHook(g_hk_plcamctrl_sub99b50) && allRestored;
    allRestored = RemoveHook(g_hk_ccamshakemgr_stop) && allRestored;
    allRestored = RemoveHook(g_hk_cact_die_update) && allRestored;
    allRestored = RemoveHook(g_hk_camera_event_participant) && allRestored;
    allRestored = RemoveHook(g_hk_respawn_audio_event) && allRestored;
    allRestored = RemoveHook(g_hk_respawn_audio_transition) && allRestored;
    allRestored = RemoveHook(g_hk_camera_event_dirty_start) && allRestored;
    allRestored = RemoveHook(g_hk_camera_event_dirty_end) && allRestored;
    allRestored = RemoveHook(g_hk_camera_event_transition) && allRestored;
    allRestored = RemoveHook(g_hk_camera_lens_fallback) && allRestored;
    allRestored = RemoveHook(g_hk_camera_lens_active) && allRestored;
    allRestored = RemoveHook(g_hk_camera_shake_add) && allRestored;
    allRestored = RemoveHook(g_hk_camera_shake_select) && allRestored;
    allRestored = RemoveHook(g_hk_camera_event_companion) && allRestored;
    allRestored = RemoveHook(g_hk_camera_event_other_companions) && allRestored;
    allRestored = RemoveHook(g_hk_interpolation_camera_move) && allRestored;
    allRestored = RemoveHook(g_hk_player_camera_request) && allRestored;
    allRestored = RemoveHook(g_hk_interpolation_instant_output) && allRestored;
    allRestored = RemoveHook(g_hk_interpolation_direct_output) && allRestored;
    allRestored = RemoveHook(g_hk_interpolation_start_output) && allRestored;
    allRestored = RemoveHook(g_hk_interpolation_dirty) && allRestored;
    allRestored = RemoveHook(g_hk_interpolation_camera_matrix) && allRestored;
    allRestored = RemoveHook(g_hk_interpolation_stop_output) && allRestored;
    allRestored = RemoveHook(g_hk_interpolation_active_check) && allRestored;
    allRestored = RemoveHook(g_hk_player_camera_lens) && allRestored;
    allRestored = RemoveHook(g_hk_player_camera_fade_request) && allRestored;
    allRestored = RemoveHook(g_hk_player_camera_restore_request) && allRestored;
    allRestored = RemoveHook(g_hk_player_init_sound_output) && allRestored;
    allRestored = RemoveHook(g_hk_active_camera_for_owner) && allRestored;
    allRestored = RemoveHook(g_hk_actor_bgm) && allRestored;
    allRestored = RemoveHook(g_hk_event_active_camera_output) && allRestored;
    allRestored = RemoveHook(g_hk_weapon_listener_actor) && allRestored;
    allRestored = RemoveHook(g_hk_player_sound_equip) && allRestored;
    allRestored = RemoveHook(g_hk_sound_equip_actor) && allRestored;
    allRestored = RemoveHook(g_hk_actor_sound_publish) && allRestored;
    allRestored = RemoveHook(g_hk_quest_sound_override) && allRestored;
    allRestored = RemoveHook(g_hk_instancing_action_actor) && allRestored;
    allRestored = RemoveHook(g_hk_act_instancing_publish) && allRestored;
    allRestored = RemoveHook(g_hk_action_start_listener) && allRestored;
    allRestored = RemoveHook(g_hk_action_end_listener) && allRestored;
    allRestored = RemoveHook(g_hk_area_begin_listener) && allRestored;
    allRestored = RemoveHook(g_hk_area_end_listener) && allRestored;
    allRestored = RemoveHook(g_hk_action_reset_listener) && allRestored;
    allRestored = RemoveHook(g_hk_weapon_status_listener) && allRestored;
    allRestored = RemoveHook(g_hk_sound_writer) && allRestored;
    allRestored = RemoveHook(g_hk_camera_event_end_monster_call) && allRestored;
    return allRestored;
}

} // namespace mhw_ally
