// ============================================================================
//  Player Core Hooks (sPlayer, uPlayer, PlMaster, cUnit, uHuman)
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
#include "mhw_ally/core/log.h"
#include "mhw_ally/gameplay/world_delivery.h"
#include "mhw_ally/engine/hooks/player_combat_rvas.h"

#include <intrin.h>
#include <algorithm>
#include <cmath>
#include <cstring>

namespace mhw_ally {

FnSPlayerGetMainPlayer_t  g_orig_splayer_get_main_player     = nullptr;
FnUnitOnMessage_t         g_orig_uplayer_on_message          = nullptr;
FnCpObjCollGetCollNode_t      g_orig_cpobjcoll_get_coll_node       = nullptr;

namespace {

constexpr std::uint8_t kPrologueLocalActionState[5] = {0xE8, 0xF8, 0xA3, 0x3F, 0x00};

constexpr std::uint8_t kPrologueActorCleanup[5] = {0xE8, 0xC3, 0xEA, 0x3E, 0x00};

constexpr std::uint8_t kPrologueActorGeometry[5] = {0xE8, 0xD1, 0x8D, 0x3D, 0x00};

constexpr std::uint8_t kProloguePlayerCollisionInitActor[5] = {0xE8, 0x72, 0xAD, 0xB0, 0xFF};

constexpr std::uint8_t kProloguePlayerExpiryActor[5] = {0xE8, 0xEB, 0x8D, 0xB0, 0xFF};

constexpr std::uint8_t kProloguePlayerSuppressActor[5] = {0xE8, 0x27, 0x86, 0xB0, 0xFF};

constexpr std::uint8_t kPrologueHealthNotificationView[5] = {0xE8, 0xD8, 0x8F, 0xBC, 0xFF};

constexpr std::uint8_t kPrologueEffectViewActor[5] = {0xE8, 0x2E, 0xEF, 0x87, 0x01};

constexpr std::uint8_t kProloguePlayerBuildController[5] = {0xE8, 0x1A, 0xB0, 0xB0, 0xFF};

constexpr std::uint8_t kProloguePlayerInitialReset[5] = {0xE8, 0x19, 0xAB, 0xB0, 0xFF};

constexpr std::uint8_t kProloguePlayerRespawnActor[5] = {0xE8, 0xC4, 0xD7, 0xB0, 0xFF};

constexpr std::uint8_t kProloguePlayerPhaseTwoController[5] = {0xE8, 0x17, 0xD6, 0x95, 0xFF};

constexpr std::uint8_t kProloguePlayerCleanupController[5] = {0xE8, 0x1E, 0x08, 0x97, 0xFF};

constexpr std::uint8_t kProloguePlayerDeathController[5] = {0xE8, 0x0C, 0xDB, 0x96, 0xFF};

constexpr std::uint8_t kPrologueHumanUnitPhaseTwo[16] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x80, 0xB9, 0x59, 0x05, 0x00, 0x00, 0x00, 0x48, 0x8B, 0xD9};

constexpr std::uint8_t kPrologueHumanUnitPhaseThree[16] = {0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x80, 0xB9, 0x59, 0x05, 0x00, 0x00, 0x00, 0x48, 0x8B, 0xD9};

constexpr std::uint8_t kPrologueSchedulerPlayerAddonApply[17] = {0x48, 0x89, 0x5C, 0x24, 0x20, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0x99, 0x38, 0x01, 0x00, 0x00};

constexpr std::uint8_t kPrologueWindCollisionMessage[16] = {0x48, 0x89, 0x5C, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0xFA, 0x48, 0x8B, 0xD9};

constexpr std::uint8_t kPrologueHotWindCollisionMessage[16] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0xDA, 0x48, 0x8B, 0xF9};

constexpr std::uint8_t kPrologueHotWindLaserMessage[16] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0xDA, 0x48, 0x8B, 0xF9};

constexpr std::uint8_t kPrologueDragonEnergyMessage[16] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0x02, 0x48, 0x8B, 0xF9};

constexpr std::uint8_t kPrologueUPlayerStartGradualHeal[15] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x0F, 0x29, 0x74, 0x24, 0x30};

constexpr std::uint8_t kPrologueUPlayerCancelGradualHeal[14] = {0x85, 0xD2, 0x0F, 0x88, 0x87, 0x00, 0x00, 0x00, 0x48, 0x89, 0x5C, 0x24, 0x10, 0x56};

constexpr std::uint8_t kPrologueActorCleanupAction[14] = {0x40, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xF9, 0xBA, 0x9B, 0x00, 0x00, 0x00};

constexpr std::uint8_t kPrologueActorGeometryUpdate[16] = {0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x40, 0x48, 0x8B, 0xDA, 0x48, 0x8B, 0xF9};

constexpr std::uint8_t kProloguePlMasterPreMove[19] = {
    0x48, 0x8B, 0xC4, 0x55, 0x57, 0x48, 0x8D, 0xA8, 0x08, 0xFF, 0xFF, 0xFF,
    0x48, 0x81, 0xEC, 0xE8, 0x01, 0x00, 0x00,
};

constexpr std::uint8_t kProloguePlayerRespawn[14] = {
    0x48, 0x89, 0x74, 0x24, 0x18, 0x57, 0x48, 0x83, 0xEC, 0x30, 0x83, 0x49,
    0x14, 0x01,
};

constexpr std::uint8_t kProloguePlayerControllerCleanup[15] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x6C, 0x24, 0x10, 0x48, 0x89,
    0x74, 0x24, 0x18,
};

constexpr std::uint8_t kPrologueResolvePlayerSpawnPosition[5] = {
    0xE8, 0xD9, 0xC1, 0xA7, 0xFF,
};

constexpr std::uint8_t kProloguePlayerSourceLatch[5] = {
    0xE8, 0xC0, 0x28, 0x96, 0xFF,
};

constexpr std::uint8_t kProloguePlayerDeath[14] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0xE8, 0x72, 0x78,
    0xF2, 0xFF,
};

constexpr std::uint8_t kProloguePlayerControllerInit[14] = {
    0x48, 0x89, 0x5C, 0x24, 0x10, 0x48, 0x89, 0x6C, 0x24, 0x18, 0x56, 0x57,
    0x41, 0x56,
};

constexpr std::uint8_t kPrologueSPlayerTick[15] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x48, 0x89, 0x68, 0x10, 0x48, 0x89, 0x70, 0x18
};

constexpr std::uint8_t kPrologueSPlayerGetMainPlayer[16] = {
    0x45, 0x33, 0xC9, 0x4C, 0x8D, 0x41, 0x50, 0x66, 0x0F, 0x1F, 0x84, 0x00, 0x00, 0x00, 0x00, 0x00
};

constexpr std::uint8_t kPrologueSPlayerIsMainPlayer[14] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xDA, 0x48, 0x85, 0xD2, 0x75, 0x08
};

constexpr std::uint8_t kPrologueUPlayerInit[16] = {
    0x40, 0x57, 0x48, 0x81, 0xEC, 0x80, 0x00, 0x00, 0x00, 0x48, 0x8B, 0x91, 0x00, 0x26, 0x01, 0x00
};

constexpr std::uint8_t kPrologueUPlayerMove[15] = {
    0x48, 0x8B, 0xC4, 0x48, 0x89, 0x58, 0x08, 0x48, 0x89, 0x68, 0x10, 0x48, 0x89, 0x70, 0x18
};

constexpr std::uint8_t kPrologueUPlayerLateMove[14] = {
    0x48, 0x8B, 0xC4, 0x53, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x68, 0x48, 0x89, 0x78, 0x18
};

constexpr std::uint8_t kPrologueUPlayerOnMessage[20] = {
    0x40, 0x55, 0x56, 0x41, 0x56, 0x48, 0x8D, 0xAC, 0x24, 0xB0,
    0xFE, 0xFF, 0xFF, 0x48, 0x81, 0xEC, 0x50, 0x02, 0x00, 0x00
};

constexpr std::uint8_t kPrologueCUnitExecMovePhase2[14] = {
    0x83, 0x79, 0x0C, 0x08, 0x75, 0x24, 0xF6, 0x41, 0x14, 0x01, 0x74, 0x1E, 0x48, 0x8B
};

constexpr std::uint8_t kPrologueGetHmCtrlIfMain[12] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x48, 0x8B, 0xD1
};

constexpr std::uint8_t kPrologueGetPlSlave[14] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x48, 0x85, 0xC9, 0x74, 0x28
};

constexpr std::uint8_t kPrologueGetPlSlave2[14] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9, 0x48, 0x85, 0xC9, 0x74, 0x20
};

constexpr std::uint8_t kPrologueUPlayerResetState[19] = {
    0x48, 0x8B, 0xC4, 0x55, 0x53, 0x57, 0x41, 0x54, 0x48, 0x8D, 0x68, 0xA1, 0x48, 0x81, 0xEC, 0xE8, 0x00, 0x00, 0x00
};

constexpr std::uint8_t kPrologueSPlayerOnNetMemberJoin[16] = {
    0x40, 0x56, 0x41, 0x56, 0x41, 0x57, 0x48, 0x83, 0xEC, 0x40,
    0x4C, 0x8B, 0xF9, 0x45, 0x8B, 0xF0
};

constexpr std::uint8_t kPrologueCBtnMsgCancelSlot1[16] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x30, 0x83, 0xB9, 0x34, 0x02, 0x00, 0x00, 0x02, 0x48, 0x8B, 0xD9
};

constexpr std::uint8_t kPrologueWedgeScore[5] = {
    0xE8, 0x6C, 0xF4, 0xFF, 0xFF
};

constexpr std::uint8_t kProloguePlayerSetupVisualCall[5] = {
    0xE8, 0x8E, 0x68, 0x2B, 0xFF
};

constexpr std::uint8_t kProloguePlayerSetupController[5] = {
    0xE8, 0xCE, 0x25, 0x96, 0xFF
};

constexpr std::uint8_t kProloguePlMasterPostMove[16] = {
    0x48, 0x8B, 0xC4, 0x55, 0x57, 0x48, 0x8D, 0x68, 0xA1, 0x48, 0x81, 0xEC, 0xD8, 0x00, 0x00, 0x00,
};

constexpr std::uint8_t kProloguePlMasterCommandUpdate[5] = {0xE8, 0xD0, 0x27, 0x0A, 0x00};

constexpr std::uint8_t kProloguePlMasterEventMove[14] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x60, 0x48, 0x8B, 0xD9, 0xE8, 0x52, 0x6A, 0xFF, 0xFF,
};

constexpr std::uint8_t kPrologueUPlayerEventMove[20] = {
    0x48, 0x89, 0x5C, 0x24, 0x08, 0x57, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x8B, 0xD9,
    0x48, 0x8B, 0x0D, 0x8C, 0x55, 0xFD, 0x02,
};

constexpr std::uint8_t kPrologueCpObjCollGetCollNode[19] = {
    0x40, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x8B, 0xC2, 0x48, 0x8D, 0x1C, 0xC1, 0x48, 0x8B, 0x8B, 0xD0, 0x00, 0x00, 0x00
};

InlineHook g_hk_splayer_tick;

InlineHook g_hk_splayer_get_main_player;

InlineHook g_hk_is_main_player;

InlineHook g_hk_uplayer_init;

InlineHook g_hk_uplayer_move;

InlineHook g_hk_uplayer_late_move;

InlineHook g_hk_uplayer_on_message;

InlineHook g_hk_cunit_exec_move_phase2;

InlineHook g_hk_get_hm_ctrl;

InlineHook g_hk_get_pl_slave;

InlineHook g_hk_get_pl_slave2;

InlineHook g_hk_uplayer_reset_state;

InlineHook g_hk_cbtnmsg_cancel_slot1;

InlineHook g_hk_wedge_score;

InlineHook g_hk_player_setup_visual_call;

InlineHook g_hk_player_setup_controller;

InlineHook g_hk_local_action_state;

InlineHook g_hk_actor_cleanup;

InlineHook g_hk_actor_geometry;

InlineHook g_hk_player_collision_init_actor;

InlineHook g_hk_player_expiry_actor;

InlineHook g_hk_player_suppress_actor;

InlineHook g_hk_health_notification_view;

InlineHook g_hk_effect_view_actor;

InlineHook g_hk_player_build_controller;

InlineHook g_hk_player_initial_reset;

InlineHook g_hk_player_respawn_actor;

InlineHook g_hk_player_phase_two_controller;

InlineHook g_hk_player_cleanup_controller;

InlineHook g_hk_player_death_controller;

InlineHook g_hk_human_unit_phase_two;

InlineHook g_hk_human_unit_phase_three;

InlineHook g_hk_wind_collision_message;

InlineHook g_hk_hot_wind_collision_message;

InlineHook g_hk_hot_wind_laser_message;

InlineHook g_hk_dragon_energy_message;

InlineHook g_hk_actor_cleanup_action;

InlineHook g_hk_actor_geometry_update;

InlineHook g_hk_uplayer_start_gradual_heal;

InlineHook g_hk_uplayer_cancel_gradual_heal;

InlineHook g_hk_scheduler_player_addon_apply;

InlineHook g_hk_pl_master_pre_move;

FnVoidPtr_t g_orig_pl_master_pre_move = nullptr;

InlineHook g_hk_player_respawn;

FnVoidPtr_t g_orig_player_respawn = nullptr;

InlineHook g_hk_player_controller_cleanup;

FnVoidPtr_t g_orig_player_controller_cleanup = nullptr;

InlineHook g_hk_resolve_player_spawn_position;

InlineHook g_hk_player_source_latch;

InlineHook g_hk_player_death;

FnVoidPtr_t g_orig_player_death = nullptr;

InlineHook g_hk_player_controller_init;

FnVoidPtr_t g_orig_player_controller_init = nullptr;

InlineHook g_hk_plmaster_post_move;

InlineHook g_hk_plmaster_command_update;

InlineHook g_hk_plmaster_event_move;

InlineHook g_hk_uplayer_event_move;

InlineHook g_hk_cpobjcoll_get_coll_node;

FnSPlayerTick_t           g_orig_splayer_tick                = nullptr;

FnUPlayerInit_t           g_orig_uplayer_init                = nullptr;

FnVoidPtr_t               g_orig_uplayer_move                = nullptr;

FnVoidPtr_t               g_orig_uplayer_late_move           = nullptr;

FnVoidPtr_t               g_orig_plmaster_post_move          = nullptr;

FnVoidPtr_t               g_orig_plmaster_event_move         = nullptr;

FnVoidPtr_t               g_orig_uplayer_event_move          = nullptr;

FnUPlayerResetState_t     g_orig_uplayer_reset_state         = nullptr;

FnVoidPtr_t               g_orig_cbtnmsg_cancel_slot1        = nullptr;

FnUPlayerStartGradualHeal_t g_orig_uplayer_start_gradual_heal = nullptr;

FnUPlayerCancelGradualHeal_t g_orig_uplayer_cancel_gradual_heal = nullptr;

InlineHook g_hk_splayer_on_net_member_join;

FnSPlayerOnNetMemberJoin_t g_orig_splayer_on_net_member_join = nullptr;

void __fastcall Detour_SPlayerTick(void* sPl) {
    DetourActiveGuard guard;
    if (g_shutting_down.load(std::memory_order_acquire)) {
        g_orig_splayer_tick(sPl);
        return;
    }
    g_game_main_tid.store(GetCurrentThreadId(), std::memory_order_release);
    if (sPl) {
        void* mainPl = GetHostMainPlayer(sPl);
        void* mainCtrl = mainPl ? CRefAt<void*>(mainPl, kOffUPlayerHmCtrl) : nullptr;
        void* mainCam = mainPl ? CRefAt<void*>(mainPl, kOffUPlayerCamera) : nullptr;
        g_players.SyncHostHandles(mainPl, mainCtrl, mainCam);
        if (g_retiring_for_unload.load(std::memory_order_acquire)) {
            DespawnAllAlliesMainThread("shutdown");
        } else {
            TickAllyLifecyclePre(sPl);
        }
    }
    {
        HostSimContextScope scope;
        g_orig_splayer_tick(sPl);
    }
    if (g_players.AnyActiveAlly()) TickLocalPlayerTransients();
    const auto* quest = ReadGlobalPtr(g_base, kRvaGlobalSQuest);
    if (!quest || !IsQuestStatActive(quest)) {
        g_players.ForEachActiveAlly([](LocalPlayerContext& ctx) {
            std::lock_guard<std::mutex> lock(ctx.quest_stats.mutex);
            ctx.quest_stats.record.fill(0U);
        });
    }
    if (sPl) {
        TickAllyLifecyclePost(sPl);
    }
    if (!g_shutting_down.load(std::memory_order_acquire)) {
        g_game_tick_seq.fetch_add(1, std::memory_order_release);
    }
}

void __fastcall Detour_UPlayerInit(void* pl) {
    DetourActiveGuard guard;
    {
        auto* owner = g_players.FindByPlayer(pl);
        SimContextScope scope(owner);
        PlayerPresentationScope presentation(owner, owner && owner->HasWorldAuthority() && ShouldForceHostFocus());
        g_orig_uplayer_init(pl);
    }
    if (g_retiring_for_unload.load(std::memory_order_acquire) ||
        g_shutting_down.load(std::memory_order_acquire)) return;
    if (auto* ctx = g_players.FindAllyByPlayer(pl); ctx &&
        ctx->identity.state.load(std::memory_order_acquire) == kStateWaitingInit &&
        ctx->identity.ctrl.load(std::memory_order_acquire)) {
        FinishAllyPlMasterUpgrade(*ctx, pl);
    }
}

class OwnedUnitContextScope {
public:
    explicit OwnedUnitContextScope(LocalPlayerContext* owner) noexcept
        : executor_(owner),
          source_(owner, owner && !CurrentSourceContext()) {}

private:
    SimContextScope executor_;
    SourceContextScope source_;
};

void __fastcall Detour_UPlayerMove(void* pl) {
    DetourActiveGuard guard;
    auto* ctx = g_players.FindByPlayer(pl);
    OwnedUnitContextScope execScope(ctx);
    PlayerPresentationScope presentation(ctx, ctx && ctx->HasWorldAuthority() && ShouldForceHostFocus());
    if (ctx && !ctx->ResidesInNativeSingletons() && ctx->IsActive() &&
        !ctx->cam_col.obj_coll.load(std::memory_order_acquire) && HasLiveAllyCamera(*ctx)) {
        EnsureAllyCameraColIsolated(*ctx, CRefAt<void*>(pl, kOffUPlayerCamera));
    }
    g_orig_uplayer_move(pl);
    if (ctx && ctx == g_focus.GetControlFocusContext() && !g_shutting_down.load(std::memory_order_acquire) &&
        IsInputRecordingActive() && IsUnitLive(pl)) {
        void* mainCtrl = CRefAt<void*>(pl, kOffUPlayerHmCtrl);
        float dt = CRefAt<float>(pl, kOffUnitDeltaSec);
        if (void* sUnit = ReadGlobalPtr(g_base, kRvaGlobalSMhUnit)) {
            const float unscaledDt = CRefAt<float>(sUnit, kOffSMhUnitMoveLine10DeltaSec);
            if (std::isfinite(unscaledDt) && unscaledDt > 0.0f) {
                dt = unscaledDt;
            }
        }
        RecordHostPreCamTick(pl, mainCtrl, dt);
    }
}

void __fastcall Detour_UPlayerLateMove(void* pl) {
    DetourActiveGuard guard;
    auto* owner = g_players.FindByPlayer(pl);
    const PlayerContextRef generation(owner);
    {
        OwnedUnitContextScope execScope(owner);
        g_orig_uplayer_late_move(pl);
    }
    if (auto* slot = generation.Get(); slot && slot->IsRuntimeTicketSpawned() && slot->IsActive()) RunAllyPostLateMove(*slot, pl);
}

void __fastcall Detour_PlayerControllerInit(void* ctrl) {
    DetourActiveGuard guard;
    auto* player = CRefAt<void*>(ctrl, kOffPlMasterPlayerPtr);
    auto* owner = g_players.FindByPlayer(player);
    SimContextScope scope(owner);
    g_orig_player_controller_init(ctrl);
    if (owner && owner->IsRuntimeTicketSpawned() && !owner->identity.ctrl.load(std::memory_order_acquire)) {
        RegisterLocalPlMaster(*owner, ctrl);
    }
}

void __fastcall Detour_PlMasterPreMove(void* ctrl) {
    DetourActiveGuard guard;
    RunNativePlayerPreMove(ctrl, g_orig_pl_master_pre_move);
}

void __fastcall Detour_PlMasterPostMove(void* ctrl) {
    DetourActiveGuard guard;
    RunNativePlayerPostMove(ctrl, g_orig_plmaster_post_move);
}

void __fastcall Detour_PlMasterCommandUpdate(void* command) {
    DetourActiveGuard guard;
    RunNativeCommandUpdate(command);
}

void __fastcall Detour_UPlayerEventMove(void* pl) {
    DetourActiveGuard guard;
    auto* owner = g_players.FindByPlayer(pl);
    OwnedUnitContextScope scope(owner);
    PlayerPresentationScope presentation(owner, owner && owner->HasWorldAuthority() && ShouldForceHostFocus());
    g_orig_uplayer_event_move(pl);
}

void __fastcall Detour_PlMasterEventMove(void* ctrl) {
    DetourActiveGuard guard;
    RunNativeControllerEventMove(ctrl, FindControllerContext(ctrl), g_orig_plmaster_event_move);
}

void __fastcall Detour_CUnitExecMovePhase2(void* unit) {
    DetourActiveGuard guard;
    if (!unit) return;
    if (CRefAt<std::int32_t>(unit, 0x0CU) != 8) return;
    if ((CRefAt<std::uint8_t>(unit, 0x14U) & 1U) == 0U) return;
    void* sUnit = ReadGlobalPtr(g_base, kRvaGlobalSMhUnit);
    if (!sUnit) return;
    if ((CRefAt<std::uint64_t>(unit, 0x40U) & ~CRefAt<std::uint64_t>(sUnit, 0x4A48U)) != 0ULL) return;
    void** vft = CRefAt<void**>(unit, 0U);
    if (!vft || !vft[0x50U / 8U]) return;
    const bool hasActiveAlly = g_players.AnyActiveAlly();
    const auto vftRva = reinterpret_cast<std::uintptr_t>(vft) - g_base;
    for (std::size_t idx = 0; idx < std::size(kWwiseZoneVftRvas); ++idx) {
        if (vftRva != kWwiseZoneVftRvas[idx]) continue;
        g_wwise_zone_units[idx].store(unit, std::memory_order_release);
        if (hasActiveAlly) {
            void* targetPl = ResolveViewFocusPlayer();
            if (CRefAt<void*>(unit, kOffUWwiseZonePlayerRef) != targetPl) {
                void* csMgr = EngineFn<FnCUnitRefGetMgr_t>(g_base, kRvaFnCUnitRefGetMgr)();
                EngineFn<FnCUnitRefAssign_t>(g_base, kRvaFnCUnitRefAssign)(
                    csMgr, targetPl, static_cast<std::uint8_t*>(unit) + kOffUWwiseZonePlayerRef);
            }
        }
        break;
    }
    auto* ctx = g_players.FindOwnerContext(unit);
    OwnedUnitContextScope execScope(ctx);
    reinterpret_cast<FnVoidPtr_t>(vft[0x50U / 8U])(unit);
}

void __fastcall Detour_UPlayerOnMessage(void* pl, void* msg) {
    DetourActiveGuard guard;
    auto* actor = g_players.FindByPlayer(pl);
    const PlayerContextRef recipient(actor);
    MessageContextScope messageScope(actor);
    SimContextScope actorScope(actor);
    PlayerPresentationScope presentation(actor, actor && actor->HasWorldAuthority() && ShouldForceHostFocus());
    if (auto* slot = CurrentProjectedContext(); slot && slot->IsActive()) {
        auto& ctx = *slot;
        const float prevAugCd = CRefAt<float>(pl, kOffUPlayerHealthAugCd);
        if (msg && CRefAt<const void*>(msg, 0U) == reinterpret_cast<const void*>(g_base + kRvaVftMsgFastTravel48) &&
            CRefAt<std::int32_t>(msg, 0x30U) == 7) {
            ctx.telemetry.scene_farcaster_warps.fetch_add(1, std::memory_order_relaxed);
        }
        g_orig_uplayer_on_message(pl, msg);
        if (recipient.Get() != &ctx || !IsUnitLive(pl)) return;
        const float newAugCd = CRefAt<float>(pl, kOffUPlayerHealthAugCd);
        if (prevAugCd <= 0.0f && newAugCd > 0.0f &&
            ctx.telemetry.health_aug_procs.fetch_add(1, std::memory_order_relaxed) == 0ULL) {
            Logf("[AUG ] Native Ally health regen augment triggered (cd=%.2fs).", newAugCd);
        }
        return;
    }

    std::uint32_t msgId = 0U;
    if (actor && actor->HasWorldAuthority() && msg && !g_shutting_down.load(std::memory_order_acquire)) {
        void** msgVft = CRefAt<void**>(msg, 0U);
        if (msgVft && msgVft[1]) {
            using FnGetMsgId_t = std::uint32_t(__fastcall*)(const void*);
            msgId = reinterpret_cast<FnGetMsgId_t>(msgVft[1])(msg);
        }
    }
    g_orig_uplayer_on_message(pl, msg);
    if (msgId != 0x48U || !recipient.Get() || g_shutting_down.load(std::memory_order_acquire)) return;

    const std::uintptr_t callerRva = reinterpret_cast<std::uintptr_t>(_ReturnAddress()) - g_base;
    g_players.ForEachActiveAlly([&](LocalPlayerContext& ctx) {
        void* ally = ctx.identity.player.load(std::memory_order_acquire);
        if (!ally || ally == pl || !IsUnitLive(ally) ||
            EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUPlayerIsDead)(ally) != 0U) {
            return;
        }

        // Mirror Host fast-travel / Camp Wingdrake ONLY in Mirror mode; non-mirror uses P0.5 independent dispatch.
        if (!IsEffectiveMirrorMode(ctx)) {
            return;
        }
        // Skip Host cart-respawn fast-travel messages originating inside uPlayer::resetState.
        if (callerRva >= 0x2045350U && callerRva < 0x2045950U) {
            return;
        }
        const std::int32_t warpMode = CRefAt<std::int32_t>(msg, 0x30U);
        if (warpMode == 7 && !ctx.policy.enable_farcaster_warp.load(std::memory_order_relaxed)) {
            ctx.telemetry.farcaster_host_warps_blocked.fetch_add(1, std::memory_order_relaxed);
            return;
        }
        void* gm = CRefAt<void*>(pl, kOffUPlayerBtnMsgSlot2Owner);
        if (gm && IsUnitLive(gm)) {
            void* csMgr = EngineFn<FnCUnitRefGetMgr_t>(g_base, kRvaFnCUnitRefGetMgr)();
            EngineFn<FnCUnitRefAssign_t>(g_base, kRvaFnCUnitRefAssign)(
                csMgr, gm, reinterpret_cast<std::uint8_t*>(ally) + kOffUPlayerBtnMsgSlot2Owner);
            RefAt<std::int32_t>(ally, kOffUPlayerBtnMsgSlot2State) = 1;
        }
        {
            MessageContextScope mirrorMessage(&ctx);
            SimContextScope execScope(&ctx);
            g_orig_uplayer_on_message(ally, msg);
        }
        ctx.telemetry.scene_wingdrake_rides.fetch_add(1, std::memory_order_relaxed);
        Logf("[WING ] Mirrored msg 0x48 (mode=%d, gm=%p) to ally.", warpMode, gm);
    });
}

std::uint8_t __fastcall Detour_PlayerBuildController(void* players, void* player) {
    DetourActiveGuard guard;
    if (IsHostMainPlayer(players, player)) return 1U;
    auto* owner = g_players.FindAllyByPlayer(player);
    return owner && IsUnitLive(player) && !g_shutting_down.load(std::memory_order_acquire) &&
        !g_retiring_for_unload.load(std::memory_order_acquire) &&
        owner->identity.state.load(std::memory_order_acquire) == kStateWaitingInit;
}

std::uint8_t __fastcall Detour_PlayerInitialReset(void* players, void* player) {
    DetourActiveGuard guard;
    if (IsHostMainPlayer(players, player)) return 1U;
    auto* owner = g_players.FindAllyByPlayer(player);
    return owner && IsUnitLive(player) && !g_shutting_down.load(std::memory_order_acquire) &&
        !g_retiring_for_unload.load(std::memory_order_acquire) &&
        owner->identity.ctrl.load(std::memory_order_acquire) != nullptr;
}

std::uint8_t __fastcall Detour_PlayerRespawnActor(void* players, void* player) {
    DetourActiveGuard guard;
    if (IsHostMainPlayer(players, player)) return 1U;
    auto* owner = g_players.FindAllyByPlayer(player);
    return owner && ResolveLocalPlMaster(*owner, player);
}

void* __fastcall Detour_GetPlSlave(void* pl) {
    DetourActiveGuard guard;
    if (!pl || g_players.FindAllyByPlayer(pl)) {
        return nullptr;
    }
    void* sPl = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
    if (IsHostMainPlayer(sPl, pl)) {
        return nullptr;
    }
    if (CRefAt<std::uint8_t>(pl, 0x8934U) != 0U) {
        return nullptr;
    }
    return CRefAt<void*>(pl, kOffUPlayerHmCtrl);
}

void* __fastcall Detour_GetPlSlave2(void* pl) {
    DetourActiveGuard guard;
    if (!pl || g_players.FindAllyByPlayer(pl)) {
        return nullptr;
    }
    void* sPl = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
    if (IsHostMainPlayer(sPl, pl)) {
        return nullptr;
    }
    return CRefAt<void*>(pl, kOffUPlayerHmCtrl);
}

void __fastcall Detour_PlayerDeath(void* pl) {
    DetourActiveGuard guard;
    auto* owner = g_players.FindByPlayer(pl);
    OwnedUnitContextScope scope(owner);
    PlayerPresentationScope presentation(owner, owner && owner->HasWorldAuthority() && ShouldForceHostFocus());
    if (owner) owner->identity.awaiting_respawn.store(true, std::memory_order_release);
    g_orig_player_death(pl);
}

void __fastcall Detour_PlayerRespawn(void* pl) {
    DetourActiveGuard guard;
    OwnedUnitContextScope scope(g_players.FindByPlayer(pl));
    g_orig_player_respawn(pl);
}

void __fastcall Detour_PlayerControllerCleanup(void* ctrl) {
    DetourActiveGuard guard;
    SimContextScope scope(FindControllerContext(ctrl));
    g_orig_player_controller_cleanup(ctrl);
}

void __fastcall Detour_UPlayerResetState(void* pl, std::uint8_t isInit) {
    DetourActiveGuard guard;
    auto* owner = g_players.FindByPlayer(pl);
    SimContextScope scope(owner);
    PlayerPresentationScope presentation(owner, owner && owner->HasWorldAuthority() && ShouldForceHostFocus());
    RunNativePlayerReset(pl, isInit, g_orig_uplayer_reset_state);
}

void __fastcall Detour_SPlayerOnNetMemberJoin(void* sPl, std::int32_t memberIdx, std::uint32_t session) {
    DetourActiveGuard guard;
    g_orig_splayer_on_net_member_join(sPl, memberIdx, session);
    ReconcileAllySessionMemberIndices(sPl);
}

std::int32_t __fastcall Detour_WedgeScore(void* beetle) {
    DetourActiveGuard guard;
    return EvaluateWedgeScore(beetle);
}

void __fastcall Detour_PlayerSetupVisual(void* unit) {
    DetourActiveGuard guard;
    if (IsCurrentContextViewFocus()) EngineFn<FnVoidPtr_t>(g_base, kRvaFnPlayerSetupVisual)(unit);
}

void __fastcall Detour_CBtnMsgCancelSlot1(void* btnMsg) {
    DetourActiveGuard guard;
    CancelInteraction(btnMsg, g_orig_cbtnmsg_cancel_slot1);
}

void __fastcall Detour_ResolvePlayerSpawnPosition(void* area, std::int32_t member, float* position, float* rotation) {
    DetourActiveGuard guard;
    ResolveResetSpawnPosition(area, member, position, rotation);
}

void* __fastcall Detour_CpObjCollGetCollNode(void* objColl, std::uint32_t slot, std::uint32_t nodeIdx) {
    DetourActiveGuard guard;
    if (slot == 0U && objColl) {
        auto* ctx = g_players.FindAllyByObjColl(objColl);
        if (ctx && nodeIdx < ctx->cam_col.node_count && ctx->cam_col.orig_geom[nodeIdx]) {
            PatchLiveCameraColGeoms(*ctx, objColl);
            return ctx->cam_col.c_coll_node[nodeIdx];
        }
    }
    return g_orig_cpobjcoll_get_coll_node(objColl, slot, nodeIdx);
}

FnVoidPtr_t g_orig_scheduler_player_addon_apply = nullptr;

void __fastcall Detour_SchedulerPlayerAddonApply(void* addon) {
    DetourActiveGuard guard;
    auto* actor = addon ? FindLiveLocalActor(CRefAt<void*>(addon, 0x138U)) : nullptr;
    ObjectContextScope scope(actor, actor);
    g_orig_scheduler_player_addon_apply(addon);
}

void __fastcall Detour_UPlayerStartGradualHeal(void* pl, const void* healParam, float multiplier,
                                               std::uint32_t itemId, std::int32_t casterIdx) {
    DetourActiveGuard guard;
    auto* recipientCtx = g_players.FindByPlayer(pl);
    SimContextScope scope(recipientCtx);
    std::int32_t safeSlot = casterIdx;
    if (safeSlot < 0 || safeSlot >= 4) {
        if (const auto* src = CurrentSourceContext()) {
            safeSlot = static_cast<std::int32_t>(src->identity.slot_id & 3U);
        } else if (recipientCtx) {
            safeSlot = static_cast<std::int32_t>(recipientCtx->identity.slot_id & 3U);
        } else {
            safeSlot &= 3;
        }
    }
    g_orig_uplayer_start_gradual_heal(pl, healParam, multiplier, itemId, safeSlot);
}

void __fastcall Detour_UPlayerCancelGradualHeal(void* pl, std::int32_t casterIdx) {
    DetourActiveGuard guard;
    if (!pl || casterIdx < 0) return;
    auto* recipientCtx = g_players.FindByPlayer(pl);
    SimContextScope scope(recipientCtx);
    std::int32_t safeSlot = casterIdx;
    if (safeSlot >= 4) {
        const auto query = EngineFn<FnUPlayerGetIndexInSession_t>(g_base, kRvaFnUPlayerGetIndexInSession);
        bool matched = false;
        for (std::uint32_t slot = 0U; slot < kMaxLocalPlayers; ++slot) {
            auto& cand = g_players.Slot(slot);
            void* candPl = cand.identity.player.load(std::memory_order_acquire);
            if (!candPl || !cand.IsActive() || !IsUnitLive(candPl)) continue;
            if (query(candPl, 0x80U) == casterIdx) {
                safeSlot = static_cast<std::int32_t>(slot & 3U);
                matched = true;
                if (candPl == pl &&
                    CRefAt<std::uint32_t>(pl, 0xEBDCU + static_cast<std::size_t>(safeSlot) * 0x40U) != 0U) {
                    RefAt<std::uint32_t>(pl, 0x8948U) |= 0x8000U;
                }
                break;
            }
        }
        if (!matched) return;
    }
    g_orig_uplayer_cancel_gradual_heal(pl, safeSlot);
}

FnUPlayerU8_t g_orig_actor_cleanup_action = nullptr;

std::uint8_t __fastcall Detour_ActorCleanupAction(void* action) {
    DetourActiveGuard guard;
    auto* actor = FindLiveLocalActor(CRefAt<void*>(action, 0x28U));
    ObjectContextScope scope(actor, actor);
    PlayerPresentationScope presentation(actor);
    return g_orig_actor_cleanup_action(action);
}

FnUnitOnMessage_t g_orig_actor_geometry_update = nullptr;

void __fastcall Detour_ActorGeometryUpdate(void* actorObject, void* target) {
    DetourActiveGuard guard;
    auto* actor = FindObjectActor(actorObject);
    ObjectContextScope scope(actor, actor);
    g_orig_actor_geometry_update(actorObject, target);
}

} // namespace

void* __fastcall Detour_GetHmControllerIfMainPlayer(void* player) {
    DetourActiveGuard guard;
    auto* players = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
    if (auto* hud = CurrentHudFocusContext()) {
        return hud->IsHost()
            ? (IsHostMainPlayer(players, player) ? CRefAt<void*>(player, kOffUPlayerHmCtrl) : nullptr)
            : ResolveLocalPlMaster(*hud, player);
    }
    if (IsHostMainPlayer(players, player)) return CRefAt<void*>(player, kOffUPlayerHmCtrl);
    auto* owner = g_players.FindAllyByPlayer(player);
    return owner ? ResolveLocalPlMaster(*owner, player) : nullptr;
}

void* __fastcall Detour_LocalController(void* player) {
    DetourActiveGuard guard;
    if (auto* owner = g_players.FindByPlayer(player)) {
        if (auto* controller = ResolveLocalPlMaster(*owner, player)) return controller;
    }
    auto* players = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
    return IsHostMainPlayer(players, player) ? CRefAt<void*>(player, kOffUPlayerHmCtrl) : nullptr;
}

extern "C" void* __fastcall ResolvePlayerSourceLatch(void* player, const void* message) {
    DetourActiveGuard guard;
    const auto* payload = CRefAt<void*>(message, 0x10U);
    const auto* source = CRefAt<void*>(payload, 0x20U);
    if (IsUnitLive(source) && (CRefAt<std::uint64_t>(source, 0x60U) & 0x400U) != 0U &&
        !IsUnitLive(CRefAt<void*>(source, 0xB40U))) return nullptr;
    if (auto* owner = g_players.FindByPlayer(player)) {
        if (auto* ctrl = ResolveLocalPlMaster(*owner, player)) return ctrl;
    }
    auto* players = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
    return IsHostMainPlayer(players, player) ? CRefAt<void*>(player, kOffUPlayerHmCtrl) : nullptr;
}

void* __fastcall Detour_SPlayerGetMainPlayer(void* players) {
    DetourActiveGuard guard;
    if (players) {
        if (auto* pinned = PinnedPouchContext()) {
            auto* player = pinned->identity.player.load(std::memory_order_acquire);
            return CurrentSimContext() == pinned && IsUnitLive(player) ? player : nullptr;
        }
        if (auto* owner = CurrentProjectedContext(); owner && owner->IsActive()) {
            if (auto* player = owner->identity.player.load(std::memory_order_acquire); IsUnitLive(player)) return player;
        }
    }
    return g_orig_splayer_get_main_player(players);
}

std::uint8_t __fastcall Detour_SPlayerIsMainPlayer(void* players, void* player) {
    DetourActiveGuard guard;
    if (!player || !players) return 0U;
    if (auto* hud = CurrentHudFocusContext()) {
        return hud->IsHost() ? IsHostMainPlayer(players, player)
                            : hud->identity.player.load(std::memory_order_acquire) == player;
    }
    if (IsHostMainPlayer(players, player)) return 1U;
    const auto* owner = CurrentProjectedContext();
    return owner && owner->IsActive() && owner->identity.player.load(std::memory_order_acquire) == player &&
        IsUnitLive(player);
}

std::uint8_t __fastcall Detour_InitializingPlayer(void* players, void* player) {
    DetourActiveGuard guard;
    return FindInitializingActor(player) != nullptr || IsHostMainPlayer(players, player);
}

bool IsPlayerCodeReady() {
    return std::memcmp(reinterpret_cast<const void*>(g_base + kRvaHookSPlayerTick),
                       kPrologueSPlayerTick, sizeof(kPrologueSPlayerTick)) == 0 &&
           std::memcmp(reinterpret_cast<const void*>(g_base + kRvaHookSPlayerIsMainPlayer),
                       kPrologueSPlayerIsMainPlayer, sizeof(kPrologueSPlayerIsMainPlayer)) == 0;
}

bool InstallPlayerHooks(HookArena& arena) {
    bool ok = true;
    ok = ok && InstallTrampolineHook(
        arena, g_hk_splayer_get_main_player, "sPlayer::getMainPlayer", g_base + kRvaHookSPlayerGetMainPlayer,
        kPrologueSPlayerGetMainPlayer, sizeof(kPrologueSPlayerGetMainPlayer),
        reinterpret_cast<void*>(&Detour_SPlayerGetMainPlayer),
        reinterpret_cast<void**>(&g_orig_splayer_get_main_player));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_splayer_tick, "sPlayer::tick", g_base + kRvaHookSPlayerTick,
        kPrologueSPlayerTick, sizeof(kPrologueSPlayerTick),
        reinterpret_cast<void*>(&Detour_SPlayerTick),
        reinterpret_cast<void**>(&g_orig_splayer_tick));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uplayer_init, "uPlayer::init", g_base + kRvaHookUPlayerInit,
        kPrologueUPlayerInit, sizeof(kPrologueUPlayerInit),
        reinterpret_cast<void*>(&Detour_UPlayerInit),
        reinterpret_cast<void**>(&g_orig_uplayer_init));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uplayer_move, "uPlayer::move", g_base + kRvaHookUPlayerMove,
        kPrologueUPlayerMove, sizeof(kPrologueUPlayerMove),
        reinterpret_cast<void*>(&Detour_UPlayerMove),
        reinterpret_cast<void**>(&g_orig_uplayer_move));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uplayer_late_move, "uPlayer::lateMove", g_base + kRvaHookUPlayerLateMove,
        kPrologueUPlayerLateMove, sizeof(kPrologueUPlayerLateMove),
        reinterpret_cast<void*>(&Detour_UPlayerLateMove),
        reinterpret_cast<void**>(&g_orig_uplayer_late_move));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uplayer_on_message, "uPlayer::onMessage", g_base + kRvaHookUPlayerOnMessage,
        kPrologueUPlayerOnMessage, sizeof(kPrologueUPlayerOnMessage),
        reinterpret_cast<void*>(&Detour_UPlayerOnMessage),
        reinterpret_cast<void**>(&g_orig_uplayer_on_message));

    ok = ok && InstallDirectReplaceHook(
        g_hk_cunit_exec_move_phase2, "cUnit::execMovePhase2", g_base + kRvaHookCUnitExecMovePhase2,
        kPrologueCUnitExecMovePhase2, sizeof(kPrologueCUnitExecMovePhase2),
        reinterpret_cast<void*>(&Detour_CUnitExecMovePhase2));

    ok = ok && InstallDirectReplaceHook(
        g_hk_get_hm_ctrl, "uPlayer::getHmControllerIfMainPlayer", g_base + kRvaHookGetHmCtrlIfMain,
        kPrologueGetHmCtrlIfMain, sizeof(kPrologueGetHmCtrlIfMain),
        reinterpret_cast<void*>(&Detour_GetHmControllerIfMainPlayer));

    ok = ok && InstallDirectReplaceHook(
        g_hk_is_main_player, "sPlayer::isMainPlayer", g_base + kRvaHookSPlayerIsMainPlayer,
        kPrologueSPlayerIsMainPlayer, sizeof(kPrologueSPlayerIsMainPlayer),
        reinterpret_cast<void*>(&Detour_SPlayerIsMainPlayer));

    ok = ok && InstallDirectReplaceHook(
        g_hk_get_pl_slave, "uPlayer::getPlSlave", g_base + kRvaHookGetPlSlave,
        kPrologueGetPlSlave, sizeof(kPrologueGetPlSlave),
        reinterpret_cast<void*>(&Detour_GetPlSlave));

    ok = ok && InstallDirectReplaceHook(
        g_hk_get_pl_slave2, "uPlayer::getPlSlave2", g_base + kRvaHookGetPlSlave2,
        kPrologueGetPlSlave2, sizeof(kPrologueGetPlSlave2),
        reinterpret_cast<void*>(&Detour_GetPlSlave2));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uplayer_reset_state, "uPlayer::resetState", g_base + kRvaHookUPlayerResetState,
        kPrologueUPlayerResetState, sizeof(kPrologueUPlayerResetState),
        reinterpret_cast<void*>(&Detour_UPlayerResetState),
        reinterpret_cast<void**>(&g_orig_uplayer_reset_state));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_cbtnmsg_cancel_slot1, "cButtonMessage::cancelSlot1", g_base + kRvaHookCBtnMsgCancelSlot1,
        kPrologueCBtnMsgCancelSlot1, sizeof(kPrologueCBtnMsgCancelSlot1),
        reinterpret_cast<void*>(&Detour_CBtnMsgCancelSlot1),
        reinterpret_cast<void**>(&g_orig_cbtnmsg_cancel_slot1));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_wedge_score, "uAnimal036 actor score", g_base + kRvaHookWedgeScore,
        kPrologueWedgeScore, sizeof(kPrologueWedgeScore),
        reinterpret_cast<void*>(&Detour_WedgeScore));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_player_setup_visual_call, "Player setup visual publication", g_base + kRvaHookPlayerSetupVisualCall,
        kProloguePlayerSetupVisualCall, sizeof(kProloguePlayerSetupVisualCall),
        reinterpret_cast<void*>(&Detour_PlayerSetupVisual));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_player_setup_controller, "PlayerSetup native controller", g_base + kRvaHookPlayerSetupController,
        kProloguePlayerSetupController, sizeof(kProloguePlayerSetupController),
        reinterpret_cast<void*>(&Detour_InteractionController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_local_action_state, "Local Action State", g_base + kRvaHookLocalActionState,
        kPrologueLocalActionState, sizeof(kPrologueLocalActionState),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_actor_cleanup, "Actor Cleanup", g_base + kRvaHookActorCleanup,
        kPrologueActorCleanup, sizeof(kPrologueActorCleanup),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_actor_geometry, "Actor Geometry", g_base + kRvaHookActorGeometry,
        kPrologueActorGeometry, sizeof(kPrologueActorGeometry),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_player_collision_init_actor, "Player Collision Init Actor", g_base + kRvaHookPlayerCollisionInitActor,
        kProloguePlayerCollisionInitActor, sizeof(kProloguePlayerCollisionInitActor),
        reinterpret_cast<void*>(&Detour_InitializingPlayer));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_player_expiry_actor, "Player Expiry Actor", g_base + kRvaHookPlayerExpiryActor,
        kProloguePlayerExpiryActor, sizeof(kProloguePlayerExpiryActor),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_player_suppress_actor, "Player Suppress Actor", g_base + kRvaHookPlayerSuppressActor,
        kProloguePlayerSuppressActor, sizeof(kProloguePlayerSuppressActor),
        reinterpret_cast<void*>(&Detour_IsLocalActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_health_notification_view, "Health Notification View", g_base + kRvaHookHealthNotificationView,
        kPrologueHealthNotificationView, sizeof(kPrologueHealthNotificationView),
        reinterpret_cast<void*>(&Detour_ViewedListenerActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_effect_view_actor, "Effect View Actor", g_base + kRvaHookEffectViewActor,
        kPrologueEffectViewActor, sizeof(kPrologueEffectViewActor),
        reinterpret_cast<void*>(&Detour_ViewedActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_player_build_controller, "Player Build Controller", g_base + kRvaHookPlayerBuildController,
        kProloguePlayerBuildController, sizeof(kProloguePlayerBuildController),
        reinterpret_cast<void*>(&Detour_PlayerBuildController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_player_initial_reset, "Player Initial Reset", g_base + kRvaHookPlayerInitialReset,
        kProloguePlayerInitialReset, sizeof(kProloguePlayerInitialReset),
        reinterpret_cast<void*>(&Detour_PlayerInitialReset));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_player_respawn_actor, "Player Respawn Actor", g_base + kRvaHookPlayerRespawnActor,
        kProloguePlayerRespawnActor, sizeof(kProloguePlayerRespawnActor),
        reinterpret_cast<void*>(&Detour_PlayerRespawnActor));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_player_phase_two_controller, "Player Phase Two Controller", g_base + kRvaHookPlayerPhaseTwoController,
        kProloguePlayerPhaseTwoController, sizeof(kProloguePlayerPhaseTwoController),
        reinterpret_cast<void*>(&Detour_LocalController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_player_cleanup_controller, "Player Cleanup Controller", g_base + kRvaHookPlayerCleanupController,
        kProloguePlayerCleanupController, sizeof(kProloguePlayerCleanupController),
        reinterpret_cast<void*>(&Detour_LocalController));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_player_death_controller, "Player Death Controller", g_base + kRvaHookPlayerDeathController,
        kProloguePlayerDeathController, sizeof(kProloguePlayerDeathController),
        reinterpret_cast<void*>(&Detour_LocalController));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_human_unit_phase_two, "Human Unit Phase Two", g_base + kRvaHookHumanUnitPhaseTwo,
        kPrologueHumanUnitPhaseTwo, sizeof(kPrologueHumanUnitPhaseTwo),
        reinterpret_cast<void*>(&Detour_OwnedTick<kRvaHookHumanUnitPhaseTwo, ObjectBoundary::Object>),
        reinterpret_cast<void**>(&g_owned_tick<kRvaHookHumanUnitPhaseTwo>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_human_unit_phase_three, "Human Unit Phase Three", g_base + kRvaHookHumanUnitPhaseThree,
        kPrologueHumanUnitPhaseThree, sizeof(kPrologueHumanUnitPhaseThree),
        reinterpret_cast<void*>(&Detour_OwnedTick<kRvaHookHumanUnitPhaseThree, ObjectBoundary::Object>),
        reinterpret_cast<void**>(&g_owned_tick<kRvaHookHumanUnitPhaseThree>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_scheduler_player_addon_apply, "Scheduler Player Addon Apply", g_base + kRvaHookSchedulerPlayerAddonApply,
        kPrologueSchedulerPlayerAddonApply, sizeof(kPrologueSchedulerPlayerAddonApply),
        reinterpret_cast<void*>(&Detour_SchedulerPlayerAddonApply),
        reinterpret_cast<void**>(&g_orig_scheduler_player_addon_apply));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_wind_collision_message, "Wind Collision Message", g_base + kRvaHookWindCollisionMessage,
        kPrologueWindCollisionMessage, sizeof(kPrologueWindCollisionMessage),
        reinterpret_cast<void*>(&Detour_CollisionMessage<kRvaHookWindCollisionMessage, ObjectBoundary::ShellRecipient>),
        reinterpret_cast<void**>(&g_collision_message<kRvaHookWindCollisionMessage>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hot_wind_collision_message, "Hot Wind Collision Message", g_base + kRvaHookHotWindCollisionMessage,
        kPrologueHotWindCollisionMessage, sizeof(kPrologueHotWindCollisionMessage),
        reinterpret_cast<void*>(&Detour_CollisionMessage<kRvaHookHotWindCollisionMessage, ObjectBoundary::ShellRecipient>),
        reinterpret_cast<void**>(&g_collision_message<kRvaHookHotWindCollisionMessage>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_hot_wind_laser_message, "Hot Wind Laser Message", g_base + kRvaHookHotWindLaserMessage,
        kPrologueHotWindLaserMessage, sizeof(kPrologueHotWindLaserMessage),
        reinterpret_cast<void*>(&Detour_CollisionMessage<kRvaHookHotWindLaserMessage, ObjectBoundary::ShellRecipient>),
        reinterpret_cast<void**>(&g_collision_message<kRvaHookHotWindLaserMessage>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_dragon_energy_message, "Dragon Energy Message", g_base + kRvaHookDragonEnergyMessage,
        kPrologueDragonEnergyMessage, sizeof(kPrologueDragonEnergyMessage),
        reinterpret_cast<void*>(&Detour_CollisionMessage<kRvaHookDragonEnergyMessage, ObjectBoundary::ShellRecipient>),
        reinterpret_cast<void**>(&g_collision_message<kRvaHookDragonEnergyMessage>));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uplayer_start_gradual_heal, "uPlayer::startGradualHeal", g_base + kRvaHookUPlayerStartGradualHeal,
        kPrologueUPlayerStartGradualHeal, sizeof(kPrologueUPlayerStartGradualHeal),
        reinterpret_cast<void*>(&Detour_UPlayerStartGradualHeal),
        reinterpret_cast<void**>(&g_orig_uplayer_start_gradual_heal));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uplayer_cancel_gradual_heal, "uPlayer::cancelGradualHeal", g_base + kRvaHookUPlayerCancelGradualHeal,
        kPrologueUPlayerCancelGradualHeal, sizeof(kPrologueUPlayerCancelGradualHeal),
        reinterpret_cast<void*>(&Detour_UPlayerCancelGradualHeal),
        reinterpret_cast<void**>(&g_orig_uplayer_cancel_gradual_heal), 4U);

    ok = ok && InstallTrampolineHook(
        arena, g_hk_actor_cleanup_action, "Actor Cleanup Action", g_base + kRvaHookActorCleanupAction,
        kPrologueActorCleanupAction, sizeof(kPrologueActorCleanupAction),
        reinterpret_cast<void*>(&Detour_ActorCleanupAction),
        reinterpret_cast<void**>(&g_orig_actor_cleanup_action));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_actor_geometry_update, "Actor Geometry Update", g_base + kRvaHookActorGeometryUpdate,
        kPrologueActorGeometryUpdate, sizeof(kPrologueActorGeometryUpdate),
        reinterpret_cast<void*>(&Detour_ActorGeometryUpdate),
        reinterpret_cast<void**>(&g_orig_actor_geometry_update));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_pl_master_pre_move, "PlMaster::preMove", g_base + kRvaHookPlMasterPreMove,
        kProloguePlMasterPreMove, sizeof(kProloguePlMasterPreMove),
        reinterpret_cast<void*>(&Detour_PlMasterPreMove), reinterpret_cast<void**>(&g_orig_pl_master_pre_move));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_player_respawn, "uPlayer::respawn", g_base + kRvaHookPlayerRespawn,
        kProloguePlayerRespawn, sizeof(kProloguePlayerRespawn),
        reinterpret_cast<void*>(&Detour_PlayerRespawn), reinterpret_cast<void**>(&g_orig_player_respawn));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_player_controller_cleanup, "PlMaster::cleanup", g_base + kRvaHookPlayerControllerCleanup,
        kProloguePlayerControllerCleanup, sizeof(kProloguePlayerControllerCleanup),
        reinterpret_cast<void*>(&Detour_PlayerControllerCleanup), reinterpret_cast<void**>(&g_orig_player_controller_cleanup));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_resolve_player_spawn_position, "reset camp spawn lookup", g_base + kRvaHookResolvePlayerSpawnPosition,
        kPrologueResolvePlayerSpawnPosition, sizeof(kPrologueResolvePlayerSpawnPosition),
        reinterpret_cast<void*>(&Detour_ResolvePlayerSpawnPosition));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_player_source_latch, "uPlayer source latch controller", g_base + kRvaHookPlayerSourceLatch,
        kProloguePlayerSourceLatch, sizeof(kProloguePlayerSourceLatch),
        reinterpret_cast<void*>(&DispatchPlayerSourceLatch));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_player_death, "uPlayer::onDead", g_base + kRvaHookPlayerDeath,
        kProloguePlayerDeath, sizeof(kProloguePlayerDeath),
        reinterpret_cast<void*>(&Detour_PlayerDeath), reinterpret_cast<void**>(&g_orig_player_death), 10U);

    ok = ok && InstallTrampolineHook(
        arena, g_hk_player_controller_init, "PlMaster::init", g_base + kRvaHookPlayerControllerInit,
        kProloguePlayerControllerInit, sizeof(kProloguePlayerControllerInit),
        reinterpret_cast<void*>(&Detour_PlayerControllerInit), reinterpret_cast<void**>(&g_orig_player_controller_init));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_plmaster_post_move, "PlMaster::postMove", g_base + kRvaHookPlMasterPostMove,
        kProloguePlMasterPostMove, sizeof(kProloguePlMasterPostMove),
        reinterpret_cast<void*>(&Detour_PlMasterPostMove), reinterpret_cast<void**>(&g_orig_plmaster_post_move));

    ok = ok && InstallRelativeCallHook(
        arena, g_hk_plmaster_command_update, "PlMaster::postCmd command update", g_base + kRvaHookPlMasterCommandUpdate,
        kProloguePlMasterCommandUpdate, sizeof(kProloguePlMasterCommandUpdate),
        reinterpret_cast<void*>(&Detour_PlMasterCommandUpdate));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_plmaster_event_move, "PlMaster::eventDemoMove", g_base + kRvaHookPlMasterEventMove,
        kProloguePlMasterEventMove, sizeof(kProloguePlMasterEventMove),
        reinterpret_cast<void*>(&Detour_PlMasterEventMove), reinterpret_cast<void**>(&g_orig_plmaster_event_move), 10U);

    ok = ok && InstallTrampolineHook(
        arena, g_hk_uplayer_event_move, "uPlayer::eventDemoMove", g_base + kRvaHookUPlayerEventMove,
        kPrologueUPlayerEventMove, sizeof(kPrologueUPlayerEventMove),
        reinterpret_cast<void*>(&Detour_UPlayerEventMove), reinterpret_cast<void**>(&g_orig_uplayer_event_move), 16U);

    ok = ok && InstallTrampolineHook(
        arena, g_hk_cpobjcoll_get_coll_node, "cpObjCollision::getCollNode", g_base + kRvaHookCpObjCollGetCollNode,
        kPrologueCpObjCollGetCollNode, sizeof(kPrologueCpObjCollGetCollNode),
        reinterpret_cast<void*>(&Detour_CpObjCollGetCollNode),
        reinterpret_cast<void**>(&g_orig_cpobjcoll_get_coll_node));

    ok = ok && InstallTrampolineHook(
        arena, g_hk_splayer_on_net_member_join, "sPlayer::onNetworkMemberJoin",
        g_base + kRvaHookSPlayerOnNetMemberJoin,
        kPrologueSPlayerOnNetMemberJoin, sizeof(kPrologueSPlayerOnNetMemberJoin),
        reinterpret_cast<void*>(&Detour_SPlayerOnNetMemberJoin),
        reinterpret_cast<void**>(&g_orig_splayer_on_net_member_join));

    return ok;
}

bool RemovePlayerHooks() {
    bool allRestored = true;
    allRestored = RemoveHook(g_hk_actor_geometry_update) && allRestored;
    allRestored = RemoveHook(g_hk_actor_cleanup_action) && allRestored;
    allRestored = RemoveHook(g_hk_uplayer_cancel_gradual_heal) && allRestored;
    allRestored = RemoveHook(g_hk_uplayer_start_gradual_heal) && allRestored;
    allRestored = RemoveHook(g_hk_dragon_energy_message) && allRestored;
    allRestored = RemoveHook(g_hk_hot_wind_laser_message) && allRestored;
    allRestored = RemoveHook(g_hk_hot_wind_collision_message) && allRestored;
    allRestored = RemoveHook(g_hk_wind_collision_message) && allRestored;
    allRestored = RemoveHook(g_hk_scheduler_player_addon_apply) && allRestored;
    allRestored = RemoveHook(g_hk_human_unit_phase_three) && allRestored;
    allRestored = RemoveHook(g_hk_human_unit_phase_two) && allRestored;
    allRestored = RemoveHook(g_hk_player_death_controller) && allRestored;
    allRestored = RemoveHook(g_hk_player_cleanup_controller) && allRestored;
    allRestored = RemoveHook(g_hk_player_phase_two_controller) && allRestored;
    allRestored = RemoveHook(g_hk_player_respawn_actor) && allRestored;
    allRestored = RemoveHook(g_hk_player_initial_reset) && allRestored;
    allRestored = RemoveHook(g_hk_player_build_controller) && allRestored;
    allRestored = RemoveHook(g_hk_effect_view_actor) && allRestored;
    allRestored = RemoveHook(g_hk_health_notification_view) && allRestored;
    allRestored = RemoveHook(g_hk_player_suppress_actor) && allRestored;
    allRestored = RemoveHook(g_hk_player_expiry_actor) && allRestored;
    allRestored = RemoveHook(g_hk_player_collision_init_actor) && allRestored;
    allRestored = RemoveHook(g_hk_actor_geometry) && allRestored;
    allRestored = RemoveHook(g_hk_actor_cleanup) && allRestored;
    allRestored = RemoveHook(g_hk_local_action_state) && allRestored;
    allRestored = RemoveHook(g_hk_splayer_on_net_member_join) && allRestored;
    allRestored = RemoveHook(g_hk_cpobjcoll_get_coll_node) && allRestored;
    allRestored = RemoveHook(g_hk_pl_master_pre_move) && allRestored;
    allRestored = RemoveHook(g_hk_player_respawn) && allRestored;
    allRestored = RemoveHook(g_hk_player_controller_cleanup) && allRestored;
    allRestored = RemoveHook(g_hk_resolve_player_spawn_position) && allRestored;
    allRestored = RemoveHook(g_hk_player_source_latch) && allRestored;
    allRestored = RemoveHook(g_hk_player_death) && allRestored;
    allRestored = RemoveHook(g_hk_player_controller_init) && allRestored;
    allRestored = RemoveHook(g_hk_plmaster_post_move) && allRestored;
    allRestored = RemoveHook(g_hk_plmaster_command_update) && allRestored;
    allRestored = RemoveHook(g_hk_plmaster_event_move) && allRestored;
    allRestored = RemoveHook(g_hk_uplayer_event_move) && allRestored;
    allRestored = RemoveHook(g_hk_wedge_score) && allRestored;
    allRestored = RemoveHook(g_hk_player_setup_visual_call) && allRestored;
    allRestored = RemoveHook(g_hk_player_setup_controller) && allRestored;
    allRestored = RemoveHook(g_hk_cbtnmsg_cancel_slot1) && allRestored;
    allRestored = RemoveHook(g_hk_uplayer_reset_state) && allRestored;
    allRestored = RemoveHook(g_hk_get_pl_slave2) && allRestored;
    allRestored = RemoveHook(g_hk_get_pl_slave) && allRestored;
    allRestored = RemoveHook(g_hk_is_main_player) && allRestored;
    allRestored = RemoveHook(g_hk_get_hm_ctrl) && allRestored;
    allRestored = RemoveHook(g_hk_cunit_exec_move_phase2) && allRestored;
    allRestored = RemoveHook(g_hk_uplayer_on_message) && allRestored;
    allRestored = RemoveHook(g_hk_uplayer_late_move) && allRestored;
    allRestored = RemoveHook(g_hk_uplayer_move) && allRestored;
    allRestored = RemoveHook(g_hk_uplayer_init) && allRestored;
    allRestored = RemoveHook(g_hk_splayer_tick) && allRestored;
    allRestored = RemoveHook(g_hk_splayer_get_main_player) && allRestored;
    return allRestored;
}

} // namespace mhw_ally
