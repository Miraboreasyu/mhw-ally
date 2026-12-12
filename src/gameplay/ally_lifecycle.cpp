#include "mhw_ally/gameplay/ally_lifecycle.h"

#include "mhw_ally/presentation/ally_fade.h"
#include "mhw_ally/presentation/ally_hud.h"
#include "mhw_ally/gameplay/ally_input.h"
#include "mhw_ally/gameplay/ally_interact.h"
#include "mhw_ally/gameplay/ally_loadout.h"
#include "mhw_ally/gameplay/ally_pouch.h"
#include "mhw_ally/presentation/ally_presentation.h"
#include "mhw_ally/gameplay/ally_sim.h"
#include "mhw_ally/core/ally_state.h"
#include "mhw_ally/presentation/ally_time.h"
#include "mhw_ally/engine/functions.h"
#include "mhw_ally/engine/globals.h"
#include "mhw_ally/engine/memory.h"
#include "mhw_ally/engine/offsets.h"
#include "mhw_ally/hooks/game_hooks.h"
#include "mhw_ally/core/hook_engine.h"
#include "mhw_ally/core/log.h"
#include "mhw_ally/gameplay/world_delivery.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>

namespace mhw_ally {
namespace {

SRWLOCK g_ally_dtor_lock = SRWLOCK_INIT;
std::atomic<FnPlMasterDtor_t> g_orig_plmaster_dtor{nullptr};

void RetireAllyFocus(LocalPlayerContext& owner, bool wasViewed) {
    const bool wasViewSlot = g_focus.GetViewFocusSlot() == owner.identity.slot_id;
    g_focus.ClearIfSlot(owner.identity.slot_id);
    if ((wasViewSlot || wasViewed) && !g_focus.IsViewingAlly()) {
        RestoreHostPresentation();
    }
}

void* __fastcall Detour_AllyPlMasterDtor(void* ctrl, std::uint64_t flags) {
    DetourActiveGuard active;
    if (auto* owner = g_players.FindAllyByCtrl(ctrl)) {
        RetireAllyFocus(*owner, &PresentationView() == owner);
        owner->identity.req_despawn.store(true, std::memory_order_release);
    }
    AcquireSRWLockExclusive(&g_ally_dtor_lock);
    auto* pending = ctrl ? g_players.BeginPendingDtor(ctrl) : nullptr;
    ReleaseSRWLockExclusive(&g_ally_dtor_lock);

    STimeSuppressScope guard;
    const auto origDtor = g_orig_plmaster_dtor.load(std::memory_order_acquire);
    void* result = origDtor(ctrl, flags);
    if (pending) pending->ctrl.store(nullptr, std::memory_order_release);
    return result;
}

std::uint32_t ResolveActiveNetworkSession() {
    void* net = ReadGlobalPtr(g_base, kRvaGlobalSMhNetwork);
    if (!net) return 0U;
    const std::uint32_t resolved = EngineFn<FnSMhNetworkResolveSession_t>(
        g_base, kRvaFnSMhNetworkResolveSession)(net, 0x80U);
    return resolved <= 1U ? resolved : 0U;
}

int32_t PickFreeMemberIndexForSession(void* sPl, std::uint32_t session, int32_t maxSlots) {
    if (!sPl || maxSlots <= 0) return -1;
    auto getOwnerByMemberIdx = EngineFn<FnSPlayerGetAvailableIdx_t>(g_base, kRvaFnSPlayerGetAvailableIdx);
    for (int32_t idx = maxSlots - 1; idx >= 0; --idx) {
        if (getOwnerByMemberIdx(sPl, idx, session) == 0xFFFFFFFFFFFFFFFFULL) {
            return idx;
        }
    }
    return -1;
}

int32_t PickFreeMemberIndex(void* sPl) {
    if (!sPl) return -1;
    constexpr int32_t kMaxHunterSessionSlots = 4;
    auto getOwnerByMemberIdx = EngineFn<FnSPlayerGetAvailableIdx_t>(g_base, kRvaFnSPlayerGetAvailableIdx);
    int32_t fallback = -1;
    // Allocate from high slots (3 -> 2 -> 1 -> 0) so joining network peers (assigned 1, 2, 3
    // from sMhNetwork) do not collide with local Allies on memberIdx / cEmCombatManager slots.
    for (int32_t idx = kMaxHunterSessionSlots - 1; idx >= 0; --idx) {
        if (getOwnerByMemberIdx(sPl, idx, 0x80U) != 0xFFFFFFFFFFFFFFFFULL) continue;
        if (getOwnerByMemberIdx(sPl, idx, 0U) == 0xFFFFFFFFFFFFFFFFULL &&
            getOwnerByMemberIdx(sPl, idx, 1U) == 0xFFFFFFFFFFFFFFFFULL) {
            return idx;
        }
        if (fallback < 0) fallback = idx;
    }
    return fallback;
}

void KillAllyCameraAndDummy(void* cam, void* dummyParent) {
    void* sUnit = ReadGlobalPtr(g_base, kRvaGlobalSMhUnit);
    if (!sUnit) return;
    if (dummyParent && IsUnitLive(dummyParent)) {
        EngineFn<FnSMhUnitKill_t>(g_base, kRvaFnSMhUnitKill)(sUnit, dummyParent);
    }
    if (cam && IsUnitLive(cam)) {
        EngineFn<FnSMhUnitKill_t>(g_base, kRvaFnSMhUnitKill)(sUnit, cam);
    }
}

void RecordPendingDtor(PendingDtorPair& entry, void* pl, void* ctrl) {
    AcquireSRWLockExclusive(&g_ally_dtor_lock);
    if (!g_shutting_down.load(std::memory_order_acquire)) {
        entry.pl.store(pl, std::memory_order_release);
        entry.ctrl.store(ctrl, std::memory_order_release);
        RefAt<void**>(ctrl, 0) = g_allyPlMasterVft;
    }
    ReleaseSRWLockExclusive(&g_ally_dtor_lock);
}

void ResetAllyLocalState(LocalPlayerContext& ctx, void* cam) {
    ReleaseAllyCameraCol(ctx, cam);
    RefreshMoveLine10Serial();
    if (CurrentMoveSimContext() == &ctx) ClearMoveSimContext();
    ctx.inventory.pouch.Clear();
    ctx.inventory.working_save.Reset();
    ctx.identity.initial_reset_pending = false;
    ctx.identity.clear_initial_spawn_override_on_reset = false;
    ResetAllyInteractState(ctx);
    ctx.identity.ticket_wait_frames = 0;
    ctx.identity.spawn_area_id = -1;
    ctx.identity.member_idx = -1;
    ctx.ResetTransientState();
    ctx.identity.prev_dmg_react_id = 0;
    ctx.policy.prev_host_slinger_id = 0xFFFFFFFFU;
    ctx.policy.prev_host_slinger_cnt = 0U;
    ctx.interact.has_picked_slinger = false;
    ctx.interact.prev_wingdrake = false;
    ctx.identity.req_apply_meal.store(false, std::memory_order_relaxed);
    ctx.identity.last_applied_revive_count = 0ULL;
    ctx.identity.awaiting_respawn.store(false, std::memory_order_relaxed);
    ctx.policy.pending_mirror_item_id = 0U;
    ctx.policy.pending_mirror_item_shortcut = 0U;
    ctx.policy.pending_mirror_item_frames = 0;
    ctx.ResetTelemetry();
}

void RebuildAllySkillsSync(void* pl) {
    // Mirror cpPlSkillController::move (0x1412F8150): synchronously populate Ally's skill table
    // from mCreateInfo BEFORE ApplyAllyMealBuffs / InitAllyFatalisStats and frame-0 combat actions,
    // eliminating the post-spawn zero-Focus / zero-Fatalis window. Pure POD slots (no dtor).
    if (!pl) return;
    void* skillCtrl = CRefAt<void*>(pl, kOffUPlayerSkillCtrl);
    if (!skillCtrl) return;

    alignas(16) std::uint8_t equipBuf[kSizeSkillEquipBuf]{};
    auto slotCtor = EngineFn<FnSkillEquipSlotCtor_t>(g_base, kRvaFnSkillEquipSlotCtor);
    for (std::size_t i = 0U; i < kCountSkillEquipSlots; ++i) {
        slotCtor(equipBuf + i * kSizeSkillEquipSlot);
    }
    EngineFn<FnUPlayerBuildSkillEquip_t>(g_base, kRvaFnUPlayerBuildSkillEquip)(pl, equipBuf);
    EngineFn<FnPlSkillCtrlRebuild_t>(g_base, kRvaFnPlSkillCtrlRebuild)(skillCtrl, equipBuf);

    RefAt<std::uint32_t>(pl, 0x1261CU) |= 4U;
    RefAt<std::uint32_t>(pl, 0x12630U) |= 4U;
    RefAt<std::uint32_t>(pl, 0x1262CU) |= 3U;
    RefAt<std::uint32_t>(pl, 0x12640U) |= 3U;
}

void InitAllyFatalisStats(void* pl) {
    // Mirror uPlayer::resetState (0x142045350 L42-63) Fatalis Legend 4pc 200 HP / 200 Stamina init.
    if (void* statusMgr = CRefAt<void*>(pl, kOffUPlayerStatusMgr)) {
        RefAt<std::uint8_t>(statusMgr, kOffStatusMgrFatalisBoost) = 0U;
    }
    void* pPlParam = ReadGlobalPtr(g_base, kRvaGlobalPlParam);
    const std::int32_t fatalisLvl = EngineFn<FnUPlayerGetSkillParamI32_t>(
        g_base, kRvaFnUPlayerGetSkillParamI32)(pl, kSkillIdFatalisLegend, 1U, 0U);
    if (fatalisLvl > 0 && CRefAt<char>(pl, kOffUPlayerIsHubMode) == 0 && pPlParam) {
        if (void* statusMgr = CRefAt<void*>(pl, kOffUPlayerStatusMgr)) {
            RefAt<std::uint8_t>(statusMgr, kOffStatusMgrFatalisBoost) = 1U;
        }
        const float fatHp = CRefAt<float>(pPlParam, 0x31CU);
        EngineFn<FnUPlayerSetHp_t>(g_base, kRvaFnUPlayerSetBaseMaxHp)(pl, fatHp);
        EngineFn<FnVoidPtr_t>(g_base, kRvaFnUPlayerUpdateMaxHp)(pl);
        EngineFn<FnUPlayerSetHp_t>(g_base, kRvaFnUPlayerSetHpRatio)(pl, 1.0f);
        if (void* stamMgr = CRefAt<void*>(pl, kOffUPlayerStaminaMgr)) {
            const float fatStam = EngineFn<FnFloatPtr_t>(g_base, kRvaFnStamMgrGetCap)(stamMgr);
            EngineFn<FnStaminaDecrease_t>(g_base, kRvaFnStamMgrSetMaxStamina)(stamMgr, fatStam);
            EngineFn<FnStamMgrResetHunger_t>(g_base, kRvaFnStamMgrResetHunger)(stamMgr, 1.0f, 1U);
            EngineFn<FnStaminaDecrease_t>(g_base, kRvaFnStamMgrSetStamina)(
                stamMgr, CRefAt<float>(stamMgr, kOffStamMgrRuntimeMax));
        }
    }
}

constexpr std::size_t kHasInitialSpawnTransform = 0x13DC0U;
constexpr std::size_t kInitialSpawnPosition = 0x13DD0U;
constexpr std::size_t kInitialSpawnRotation = 0x13DE0U;
constexpr std::size_t kInitialSpawnInstant = 0x13DF0U;
constexpr std::size_t kInitialArrivalResetMode = 0x139B8U;
constexpr std::size_t kOffSMhAreaIsHubStage = 0xD2EAU;

} // namespace

static void PrepareTicketSpawn(LocalPlayerContext& ctx, void* pl, const void* host) {
    if (IsUnitLive(host) && host != pl) {
        // Seed initial world transform before uPlayer::init builds collision/lighting so Hub,
        // Gathering Hub (st402/st405) and Training Area (st504) never start at (0, 0, 0) in void.
        EngineFn<FnSPlayerSetPosRot_t>(g_base, kRvaFnSPlayerSetPosRot)(
            pl, &CRefAt<float>(host, kOffUPlayerPos), &CRefAt<float>(host, kOffUPlayerQuat));
        if (const auto* area = ReadGlobalPtr(g_base, kRvaGlobalSMhArea);
            area && CRefAt<std::uint8_t>(area, kOffSMhAreaIsHubStage) != 0U) {
            // Mirror aStage::placePlayer (0x14113D708): triggers native msg 0x47 (mode 5) Hub
            // arrival & ground-collision snap inside uPlayer::resetState (0x14204581E..0x142045883).
            RefAt<std::int32_t>(pl, kInitialArrivalResetMode) = 5;
        }
    }
    const bool inheritSpawn = IsUnitLive(host) && CRefAt<std::uint8_t>(host, kHasInitialSpawnTransform) != 0U &&
                              CRefAt<std::uint8_t>(pl, kHasInitialSpawnTransform) == 0U;
    if (inheritSpawn) {
        // The stage start event sets this override only on the real main player.
        using SetSpawn = void(__fastcall*)(void*, const float*, const float*, std::uint8_t);
        EngineFn<SetSpawn>(g_base, kRvaFnSetInitialSpawnTransform)(
            pl, &CRefAt<float>(host, kInitialSpawnPosition), &CRefAt<float>(host, kInitialSpawnRotation),
            CRefAt<std::uint8_t>(host, kInitialSpawnInstant));
    }
    ctx.identity.clear_initial_spawn_override_on_reset = true;
    ctx.identity.initial_reset_pending = true;
}

void PreparePlayerInitialReset(LocalPlayerContext& ctx, void* pl) {
    if (!ctx.identity.initial_reset_pending) return;
    ctx.identity.initial_reset_pending = false;
    RebuildAllySkillsSync(pl);
    ctx.inventory.pouch.OnActorSkillsReady();
}

void ClearPlayerInitialSpawnOverride(LocalPlayerContext& ctx, void* pl) {
    if (!ctx.identity.clear_initial_spawn_override_on_reset) return;
    ctx.identity.clear_initial_spawn_override_on_reset = false;
    RefAt<std::uint8_t>(pl, kHasInitialSpawnTransform) = 0U;
}

void ResolveResetSpawnPosition(void* area, std::int32_t member, float* position, float* rotation) {
    const auto spawn = EngineFn<FnAreaGetRespawnTransform_t>(g_base, kRvaFnAreaGetRespawnTransform);
    const auto validMember = [](std::int32_t index) { return index >= 0 && index < 16; };
    if (!CurrentSimContext()) {
        spawn(area, member, position, rotation);
        return;
    }
    const auto tryMember = [&](std::int32_t index) {
        if (!validMember(index)) return false;
        spawn(area, index, position, rotation);
        const bool finite = std::isfinite(position[0]) && std::isfinite(position[1]) && std::isfinite(position[2]);
        return finite && (index == 0 || position[0] != 0.0f || position[1] != 0.0f || position[2] != 0.0f);
    };
    if (tryMember(member)) return;
    // Some stage/camp data populates only the real local hunter's entry.
    auto* host = GetHostMainPlayer(ReadGlobalPtr(g_base, kRvaGlobalSPlayer));
    auto hostMember = IsUnitLive(host) ? EngineFn<FnUPlayerGetIndexInSession_t>(
        g_base, kRvaFnUPlayerGetIndexInSession)(host, 0x80U) : 0;
    hostMember = EngineFn<FnSessionToCampSlot_t>(g_base, kRvaFnSessionToCampSlot)(hostMember);
    if (hostMember != member && tryMember(hostMember)) return;
    spawn(area, 0, position, rotation);
}

void ApplyAllyMealBuffs(LocalPlayerContext& ctx, void* sPl, void* pl) {
    if (!pl || !IsUnitLive(pl)) return;
    if (!sPl) {
        InitAllyFatalisStats(pl);
        return;
    }

    void* allyKitchen = EngineFn<FnSPlayerGetKitchenEffect_t>(
        g_base, kRvaFnSPlayerGetKitchenEffect)(sPl, ctx.identity.synthetic_steam_id);
    if (!allyKitchen) {
        InitAllyFatalisStats(pl);
        return;
    }

    MhwAllyLoadoutSpec spec{};
    ctx.inventory.GetLoadoutSpec(spec);
    const MhwAllyMealSpec& meal = spec.meal;

    auto* kitchenBytes = reinterpret_cast<std::uint8_t*>(allyKitchen);
    auto* dirtyByte    = kitchenBytes + kSizePlKitchenEffect; // slot + 0x3C8U

    // Reset base max HP & runtime max stamina to vanilla defaults BEFORE calling
    // sPlayer::applyKitchenEffect (0x141B45350 is additive on pl+0x7628 and stamMgr+0x74!).
    const bool inQuest = (CRefAt<char>(pl, kOffUPlayerIsHubMode) == 0);
    if (inQuest) {
        const float defHp   = EngineFn<FnFloatVoid_t>(g_base, kRvaFnGetDefaultBaseHp)();
        const float defStam = EngineFn<FnFloatVoid_t>(g_base, kRvaFnGetDefaultBaseStamina)();
        if (void* statusMgr = CRefAt<void*>(pl, kOffUPlayerStatusMgr)) {
            RefAt<std::uint8_t>(statusMgr, kOffStatusMgrFatalisBoost) = 0U;
            RefAt<std::uint8_t>(statusMgr, kOffStatusMgrMoxieActive)  = 0U;
        }
        EngineFn<FnUPlayerSetHp_t>(g_base, kRvaFnUPlayerSetBaseMaxHp)(pl, defHp);
        EngineFn<FnVoidPtr_t>(g_base, kRvaFnUPlayerUpdateMaxHp)(pl);
        if (void* stamMgr = CRefAt<void*>(pl, kOffUPlayerStaminaMgr)) {
            EngineFn<FnStaminaDecrease_t>(g_base, kRvaFnStamMgrSetMaxStamina)(stamMgr, defStam);
        }
    } else if (void* statusMgr = CRefAt<void*>(pl, kOffUPlayerStatusMgr)) {
        RefAt<std::uint8_t>(statusMgr, kOffStatusMgrMoxieActive) = 0U;
    }

    // Preserve cPlKitchenEffect::vft at +0x00; write ONLY fields +0x08..+0x27.
    bool applyDirty = false;
    if (meal.mealMode == MHW_ALLY_MEAL_MODE_NONE) {
        std::memset(kitchenBytes + 0x08U, 0, 0x14U);
        RefAt<std::int32_t>(allyKitchen, 0x1CU) = MHW_ALLY_FOOD_SKILL_NONE;
        RefAt<std::int32_t>(allyKitchen, 0x20U) = MHW_ALLY_FOOD_SKILL_NONE;
        RefAt<std::int32_t>(allyKitchen, 0x24U) = MHW_ALLY_FOOD_SKILL_NONE;
        *dirtyByte = 0U;
    } else if (meal.mealMode == MHW_ALLY_MEAL_MODE_INHERIT_HOST) {
        bool copiedHost = false;
        void* mainPl = GetHostMainPlayer(sPl);
        if (mainPl && mainPl != pl && IsUnitLive(mainPl)) {
            const std::uint64_t hostSteamId = CRefAt<std::uint64_t>(mainPl, kOffUPlayerSteamId);
            if (void* hostKitchen = EngineFn<FnSPlayerGetKitchenEffect_t>(
                    g_base, kRvaFnSPlayerGetKitchenEffect)(sPl, hostSteamId)) {
                std::memcpy(kitchenBytes + 0x08U,
                            reinterpret_cast<const std::uint8_t*>(hostKitchen) + 0x08U,
                            kSizePlKitchenEffect - 0x08U);
                copiedHost = true;
            }
        }
        if (!copiedHost) {
            std::memset(kitchenBytes + 0x08U, 0, 0x14U);
            RefAt<std::int32_t>(allyKitchen, 0x1CU) = MHW_ALLY_FOOD_SKILL_NONE;
            RefAt<std::int32_t>(allyKitchen, 0x20U) = MHW_ALLY_FOOD_SKILL_NONE;
            RefAt<std::int32_t>(allyKitchen, 0x24U) = MHW_ALLY_FOOD_SKILL_NONE;
        }
        applyDirty = inQuest && copiedHost;
    } else {
        // MHW_ALLY_MEAL_MODE_CUSTOM
        RefAt<std::uint32_t>(allyKitchen, 0x08U) = meal.hpLevel;
        RefAt<std::uint32_t>(allyKitchen, 0x0CU) = meal.stamLevel;
        RefAt<std::uint32_t>(allyKitchen, 0x10U) = meal.atkLevel;
        RefAt<std::uint32_t>(allyKitchen, 0x14U) = meal.elemResLevel;
        RefAt<std::uint32_t>(allyKitchen, 0x18U) = meal.defLevel;
        RefAt<std::int32_t>(allyKitchen, 0x1CU)  = meal.foodSkills[0];
        RefAt<std::int32_t>(allyKitchen, 0x20U)  = meal.foodSkills[1];
        RefAt<std::int32_t>(allyKitchen, 0x24U)  = meal.foodSkills[2];
        applyDirty = inQuest;
    }

    // Bind statusMgr + 0x18 -> allyKitchen and apply HP/Stamina meal bonus cleanly.
    *dirtyByte = applyDirty ? 1U : 0U;
    EngineFn<FnSPlayerApplyKitchenEffect_t>(g_base, kRvaFnSPlayerApplyKitchenEffect)(sPl, pl);

    // Sync Felyne Moxie flag directly on statusMgr+0x7C6 (0x141B45FA0 skips non-mainPlayer).
    if (void* statusMgr = CRefAt<void*>(pl, kOffUPlayerStatusMgr)) {
        bool hasMoxie = false;
        if (meal.mealMode != MHW_ALLY_MEAL_MODE_NONE) {
            for (std::size_t off : {0x1CU, 0x20U, 0x24U}) {
                if (CRefAt<std::int32_t>(allyKitchen, off) == kFoodSkillIdFelyneMoxie) {
                    hasMoxie = true;
                    break;
                }
            }
        }
        RefAt<std::uint8_t>(statusMgr, kOffStatusMgrMoxieActive) = hasMoxie ? 1U : 0U;
    }

    // Clamp HP/Stamina whenever no meal bonus was applied in quest mode (NONE or INHERIT_HOST fallback).
    if (inQuest && !applyDirty) {
        if (void* hpMgr = CRefAt<void*>(pl, kOffUPlayerHealthMgr)) {
            const float maxHp = CRefAt<float>(hpMgr, 0x60U);
            const float curHp = CRefAt<float>(hpMgr, 0x64U);
            if (maxHp > 0.0f && curHp > maxHp) {
                EngineFn<FnUPlayerSetHp_t>(g_base, kRvaFnUPlayerSetHp)(pl, maxHp);
            }
        }
        if (void* stamMgr = CRefAt<void*>(pl, kOffUPlayerStaminaMgr)) {
            const float maxStam = CRefAt<float>(stamMgr, kOffStamMgrRuntimeMax);
            const float curStam = CRefAt<float>(stamMgr, 0x6CU);
            if (maxStam > 0.0f && curStam > maxStam) {
                EngineFn<FnStaminaDecrease_t>(g_base, kRvaFnStamMgrSetStamina)(stamMgr, maxStam);
            }
        }
    }

    // Fatalis Legend 4pc runs AFTER meal so 200/200 HP/Stam takes precedence while keeping
    // Meal Attack/Defense/ElemRes Up & Felyne skills intact.
    InitAllyFatalisStats(pl);
    ctx.telemetry.meal_applies.fetch_add(1, std::memory_order_relaxed);
    Logf("[MEAL ] Applied ally meal (mode=%u, hpLv=%u, stamLv=%u, atkLv=%u, elemLv=%u, defLv=%u, sk=%d/%d/%d).",
         static_cast<unsigned>(meal.mealMode),
         static_cast<unsigned>(CRefAt<std::uint32_t>(allyKitchen, 0x08U)),
         static_cast<unsigned>(CRefAt<std::uint32_t>(allyKitchen, 0x0CU)),
         static_cast<unsigned>(CRefAt<std::uint32_t>(allyKitchen, 0x10U)),
         static_cast<unsigned>(CRefAt<std::uint32_t>(allyKitchen, 0x14U)),
         static_cast<unsigned>(CRefAt<std::uint32_t>(allyKitchen, 0x18U)),
         CRefAt<std::int32_t>(allyKitchen, 0x1CU),
         CRefAt<std::int32_t>(allyKitchen, 0x20U),
         CRefAt<std::int32_t>(allyKitchen, 0x24U));
}

static void SetMoveLine10Serial(bool serial) {
    void* sUnit = ReadGlobalPtr(g_base, kRvaGlobalSMhUnit);
    if (!sUnit) return;
    std::uint32_t& attr = RefAt<std::uint32_t>(sUnit, kOffSMhUnitMoveLine10Attr);
    if (serial) {
        if ((attr & 1U) != 0U) {
            g_saved_line10_mt_bit = true;
            attr &= ~1U;
        }
    } else if (g_saved_line10_mt_bit) {
        attr |= 1U;
        g_saved_line10_mt_bit = false;
    }
}

void RefreshMoveLine10Serial() {
    SetMoveLine10Serial(g_players.AnyNonIdleAlly());
}

void RestoreMoveLine10Threading() {
    SetMoveLine10Serial(false);
}

void SnapAllyCameraImmediate(void* ally, void* cam, float pitchDeg, float yawDeg) {
    if (!ally || !cam || !IsUnitLive(ally) || !IsUnitLive(cam)) return;
    if (!std::isfinite(pitchDeg) || !std::isfinite(yawDeg)) return;

    constexpr float kPi = 3.14159265358979323846f;
    constexpr float kDegToRad = kPi / 180.0f;
    pitchDeg = std::clamp(pitchDeg, -85.0f, 85.0f);
    yawDeg = std::fmod(yawDeg + 180.0f, 360.0f);
    if (yawDeg < 0.0f) yawDeg += 360.0f;
    yawDeg -= 180.0f;

    const float pr = pitchDeg * kDegToRad;
    const float yr = yawDeg * kDegToRad;
    const float cp = std::cos(pr);
    const float fx = cp * std::sin(yr);
    const float fy = -std::sin(pr);
    const float fz = cp * std::cos(yr);

    RefAt<float>(cam, kOffUMhCamPitchDeg)         = pitchDeg;
    RefAt<float>(cam, kOffUMhCamYawDeg)           = yawDeg;
    RefAt<float>(cam, kOffUMhCamWorkPitchDeg)     = pitchDeg;
    RefAt<float>(cam, kOffUMhCamWorkYawDeg)       = yawDeg;
    RefAt<float>(cam, kOffUMhCamForcePitchDeg)    = pitchDeg;
    RefAt<float>(cam, kOffUMhCamForceYawDeg)      = yawDeg;
    RefAt<std::uint8_t>(cam, kOffUMhCamForceReq) = 1U;
    RefAt<std::uint8_t>(cam, kOffUMhCamAutoTerrainPitch) = 0U;

    auto setVec4 = [](void* dst, float x, float y, float z, float w) {
        float* f = reinterpret_cast<float*>(dst);
        f[0] = x;
        f[1] = y;
        f[2] = z;
        f[3] = w;
    };
    setVec4(reinterpret_cast<std::uint8_t*>(cam) + kOffUMhCamForward, fx, fy, fz, 0.0f);

    const float* allyPos = &CRefAt<float>(ally, kOffUPlayerPos);
    const float bx = allyPos[0];
    const float by = allyPos[1] + 150.0f;
    const float bz = allyPos[2];
    setVec4(reinterpret_cast<std::uint8_t*>(cam) + kOffUMhCamSmoothTarget, bx, by, bz, 0.0f);
    setVec4(reinterpret_cast<std::uint8_t*>(cam) + kOffUMhCamEyePos,
            bx - fx * 300.0f, by - fy * 300.0f, bz - fz * 300.0f, 0.0f);
    setVec4(reinterpret_cast<std::uint8_t*>(cam) + kOffUMhCamTargetPos,
            bx + fx * 300.0f, by + fy * 300.0f, bz + fz * 300.0f, 0.0f);
}

void DefaultNonMirrorOffset(std::uint32_t slotId, float& outX, float& outZ) {
    outX = slotId == 1U ? 150.0f : (slotId == 2U ? -150.0f : 0.0f);
    outZ = slotId == 3U ? -150.0f : 0.0f;
}

void DespawnAllyMainThread(LocalPlayerContext& ctx, const char* reason) {
    const bool wasViewed = &PresentationView() == &ctx;
    const auto prevState = ctx.identity.state.exchange(kStateIdle, std::memory_order_acq_rel);
    RetireAllyFocus(ctx, wasViewed);
    ctx.identity.generation.fetch_add(1, std::memory_order_acq_rel);
    ExpireTimeEffectsFor(ctx);
    RetirePlayerFade(ctx);
    RetirePlayerPresentation(ctx);
    void* pl = ctx.identity.player.load(std::memory_order_acquire);
    SyncAudioFocusPlayer(pl);
    void* ctrl = ctx.identity.ctrl.exchange(nullptr, std::memory_order_acq_rel);
    RetirePlayerFilterUnits(ctrl);
    void* cam = ctx.identity.cam.exchange(nullptr, std::memory_order_acq_rel);
    void* dummyParent = ctx.identity.dummy_parent.exchange(nullptr, std::memory_order_acq_rel);
    const bool playerLive = IsUnitLive(pl);
    if (playerLive && ctrl && CRefAt<void*>(pl, kOffUPlayerHmCtrl) == ctrl) {
        dummyParent = CRefAt<void*>(ctrl, kOffPlMasterCamCtrl + kOffPlCamCtrlDummyParent);
    }
    ReleaseGlobalCameraRefs(cam);
    ctx.identity.player.store(nullptr, std::memory_order_release);
    ResetAllyLocalState(ctx, cam);

    // The cloned destructor retains the slot's ownership through deferred unit destruction.
    if (playerLive) {
        if (void* sUnit = ReadGlobalPtr(g_base, kRvaGlobalSMhUnit)) {
            EngineFn<FnSMhUnitKill_t>(g_base, kRvaFnSMhUnitKill)(sUnit, pl);
        }
    }
    KillAllyCameraAndDummy(cam, dummyParent);

    if (prevState != kStateIdle) {
        if (void* sPl = ReadGlobalPtr(g_base, kRvaGlobalSPlayer)) {
            EngineFn<FnSPlayerRemoveSlot_t>(g_base, kRvaFnSPlayerRemoveSlot)(sPl, ctx.identity.synthetic_steam_id);
            EngineFn<FnSPlayerRebuildList_t>(g_base, kRvaFnSPlayerRebuildGlobalList)(sPl);
        }
        Logf("[ALLY] Despawned ally (slot=%u, reason=%s, prevState=%d, pl=%p).", ctx.identity.slot_id, reason, prevState, pl);
    }
}

void RestoreAllyVtableForUnload(LocalPlayerContext& ctx, bool loaderLockSafe) {
    void** origVft = ctx.identity.orig_vft.load(std::memory_order_acquire);
    if (!origVft) return;
    if (loaderLockSafe) {
        if (!TryAcquireSRWLockExclusive(&g_ally_dtor_lock)) return;
    } else {
        AcquireSRWLockExclusive(&g_ally_dtor_lock);
    }
    for (auto& entry : ctx.identity.pending_dtors) {
        void* ctrl = entry.ctrl.load(std::memory_order_acquire);
        void* pl = entry.pl.load(std::memory_order_acquire);
        if (!ctrl || !pl) continue;
        if (IsUnitLive(pl) && CRefAt<void*>(pl, kOffUPlayerHmCtrl) != ctrl) continue;
        RefAt<void**>(ctrl, 0) = origVft;
        entry.pl.store(nullptr, std::memory_order_release);
        entry.ctrl.store(nullptr, std::memory_order_release);
    }
    ReleaseSRWLockExclusive(&g_ally_dtor_lock);
}

bool HasAnyPendingAllyDtors() {
    for (std::uint32_t slot = kPrimaryAllySlotId; slot < kMaxLocalPlayers; ++slot) {
        for (const auto& entry : g_players.Slot(slot).identity.pending_dtors) {
            if (entry.ctrl.load(std::memory_order_acquire)) return true;
        }
    }
    return false;
}

void TeleportAllyToHost(void* ally, float offsetX, float offsetZ) {
    if (!ally || !IsUnitLive(ally)) return;
    void* sPl = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
    if (!sPl) return;
    void* mainPl = GetHostMainPlayer(sPl);
    if (!mainPl || !IsUnitLive(mainPl) || mainPl == ally) return;

    float pos[3] = {
        CRefAt<float>(mainPl, kOffUPlayerPos + 0) + offsetX,
        CRefAt<float>(mainPl, kOffUPlayerPos + 4),
        CRefAt<float>(mainPl, kOffUPlayerPos + 8) + offsetZ
    };
    const float* quat = &CRefAt<float>(mainPl, kOffUPlayerQuat);
    EngineFn<FnSPlayerSetPosRot_t>(g_base, kRvaFnSPlayerSetPosRot)(ally, pos, quat);
}

static void TickOneAllyPre(LocalPlayerContext& ctx, void* /*sPl*/) {
    if (g_shutting_down.load(std::memory_order_acquire) || IsQuestExiting(g_base) ||
        IsDispatchingQuestExit()) return;
    if (ctx.identity.req_despawn.exchange(false, std::memory_order_acq_rel)) {
        DespawnAllyMainThread(ctx, "user_request");
        return;
    }
    if (ctx.identity.state.load(std::memory_order_acquire) != kStateIdle) {
        const std::uint32_t demoState = GetEventDemoState(g_base);
        const int32_t curArea = GetCurrentAreaId(g_base);
        if (demoState >= 2U) {
            DespawnAllyMainThread(ctx, "event_demo_start");
        } else if (curArea <= 0 || (ctx.identity.spawn_area_id > 0 && curArea != ctx.identity.spawn_area_id)) {
            DespawnAllyMainThread(ctx, "area_changed");
        }
    }
}

static void TickOneAllyPost(LocalPlayerContext& ctx, void* sPl) {
    if (!sPl || g_shutting_down.load(std::memory_order_acquire) ||
        g_retiring_for_unload.load(std::memory_order_acquire) ||
        IsQuestExiting(g_base) || IsDispatchingQuestExit()) return;

    const int32_t curState = ctx.identity.state.load(std::memory_order_acquire);
    if (curState == kStateWaitingInit || curState == kStateActive) {
        void* pl = ctx.identity.player.load(std::memory_order_acquire);
        void* regPl = FindRegisteredPlayerBySteamId(sPl, ctx.identity.synthetic_steam_id);
        if (!pl || regPl != pl || !IsUnitLive(pl)) {
            DespawnAllyMainThread(ctx, "lost_registration");
        } else {
            RefreshMoveLine10Serial();
        }
    }

    if (ctx.identity.req_refill_pouch.exchange(false, std::memory_order_acq_rel)) {
        ctx.inventory.pouch.SnapshotFromHost(g_base);
        RefreshControlledItemWindow(ctx);
        Logf("[POUCH] Refilled ally virtual pouch from host (%u unique items/ammo).",
             static_cast<unsigned>(ctx.inventory.pouch.EntryCount()));
    }

    if (ctx.IsActive()) {
        void* pl = ctx.identity.player.load(std::memory_order_acquire);
        const bool alive = (pl != nullptr && IsUnitLive(pl) &&
                            EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUPlayerIsDead)(pl) == 0U);
        if (ctx.identity.req_apply_meal.exchange(false, std::memory_order_acq_rel) && alive) {
            ApplyAllyMealBuffs(ctx, sPl, pl);
        }
        const std::uint64_t curRevives = ctx.telemetry.revive_count.load(std::memory_order_acquire);
        if (curRevives != ctx.identity.last_applied_revive_count && alive) {
            ctx.identity.last_applied_revive_count = curRevives;
            MhwAllyLoadoutSpec spec{};
            ctx.inventory.GetLoadoutSpec(spec);
            if (spec.meal.reapplyOnRevive != 0U && spec.meal.mealMode != MHW_ALLY_MEAL_MODE_NONE) {
                ApplyAllyMealBuffs(ctx, sPl, pl);
            }
        }
    } else {
        ctx.identity.req_apply_meal.store(false, std::memory_order_relaxed);
    }

    if (ctx.identity.req_teleport.exchange(false, std::memory_order_acq_rel)) {
        void* pl = ctx.identity.player.load(std::memory_order_acquire);
        if (pl && IsUnitLive(pl)) {
            const bool mirror = IsEffectiveMirrorMode(ctx);
            float ox, oz;
            DefaultNonMirrorOffset(ctx.identity.slot_id, ox, oz);
            if (mirror) {
                ox = ctx.policy.mirror_offset_x.load(std::memory_order_relaxed);
                oz = ctx.policy.mirror_offset_z.load(std::memory_order_relaxed);
            }
            TeleportAllyToHost(pl, ox, oz);
        }
    }

    if (ctx.identity.req_spawn.exchange(false, std::memory_order_acq_rel)) {
        if (!ctx.IsRuntimeTicketSpawned() || !ctx.inventory.working_save.EnsureInit()) return;
        if (g_retiring_for_unload.load(std::memory_order_acquire) || IsQuestExiting(g_base)) return;
        if (ctx.identity.state.load(std::memory_order_acquire) != kStateIdle) {
            DespawnAllyMainThread(ctx, "respawn");
        }
        if (GetCurrentAreaId(g_base) <= 0 || GetEventDemoState(g_base) >= 2U) {
            Logf("[ALLY] Spawn aborted: unavailable area or cutscene active (areaId=%d, demo=%u).",
                 GetCurrentAreaId(g_base), GetEventDemoState(g_base));
            return;
        }
        void* mainPl = GetHostMainPlayer(sPl);
        if (!mainPl || !IsUnitLive(mainPl)) {
            Logf("[ALLY] Spawn aborted: mainPlayer unavailable.");
            return;
        }
        if (g_players.IsSyntheticSteamId(CRefAt<std::uint64_t>(mainPl, kOffUPlayerSteamId))) {
            Logf("[ALLY] Spawn aborted: unexpected SteamId collision.");
            return;
        }

        const int32_t memberIdx = PickFreeMemberIndex(sPl);
        if (memberIdx < 0) {
            Logf("[ALLY] Spawn aborted: no free sPlayer memberIdx slot.");
            return;
        }
        HostSimContextScope hostScope;
        auto* user = ReadGlobalPtr(g_base, kRvaGlobalSUserData);
        auto* hostSave = user ? EngineFn<FnSUserDataGetSave_t>(g_base, kRvaFnSUserDataGetSave)(user) : nullptr;
        if (!hostSave) return;
        auto allocSlot = EngineFn<FnSPlayerAllocSlot_t>(g_base, kRvaFnSPlayerAllocSlot);
        const std::uint8_t okSlot = allocSlot(sPl, ctx.identity.synthetic_steam_id, 0x80ULL, memberIdx);
        if (!okSlot) {
            Logf("[ALLY] Spawn failed: allocSlot returned 0 (memberIdx=%d).", memberIdx);
            return;
        }
        auto getOwnerByMemberIdx = EngineFn<FnSPlayerGetAvailableIdx_t>(g_base, kRvaFnSPlayerGetAvailableIdx);
        const std::uint32_t activeSess = ResolveActiveNetworkSession();
        for (const std::uint32_t sess : {0U, 1U}) {
            if (sess == activeSess) continue;
            if (getOwnerByMemberIdx(sPl, memberIdx, sess) == 0xFFFFFFFFFFFFFFFFULL) {
                allocSlot(sPl, ctx.identity.synthetic_steam_id, sess, memberIdx);
            } else {
                const int32_t maxSessSlots = (sess == 0U) ? 16 : 4;
                const int32_t altIdx = PickFreeMemberIndexForSession(sPl, sess, maxSessSlots);
                if (altIdx >= 0) {
                    allocSlot(sPl, ctx.identity.synthetic_steam_id, sess, altIdx);
                }
            }
        }

        void* hostCreateInfo = reinterpret_cast<std::uint8_t*>(mainPl) + kOffUPlayerCreateInfo;
        ctx.identity.member_idx = memberIdx;
        ctx.identity.ticket_wait_frames = 0;
        ctx.identity.spawn_area_id = GetCurrentAreaId(g_base);
        ctx.identity.state.store(kStateLoadingTickets, std::memory_order_release);
        MhwAllyLoadoutSpec spec{};
        ctx.inventory.GetLoadoutSpec(spec);
        if ((spec.flags & MHW_ALLY_LOADOUT_FLAG_CUSTOM_POUCH) != 0U && spec.customPouchCount > 0U) {
            ctx.inventory.pouch.LoadCustomItems(spec.customPouch, spec.customPouchCount, true);
        }
        void* workingSave;
        {
            SimContextScope scope(&ctx);
            workingSave = ctx.inventory.working_save.GetSynced(hostSave, ctx);
        }
        if (!workingSave) {
            DespawnAllyMainThread(ctx, "save_unavailable");
            return;
        }
        SubmitSpawnTickets(ctx, sPl, hostCreateInfo, workingSave, hostSave, spec);

        Logf("[ALLY] Spawn initiated (slot=%u): slot allocated & tickets submitted (memberIdx=%d, mainPl=%p, area=st%d).",
             ctx.identity.slot_id, memberIdx, mainPl, ctx.identity.spawn_area_id);
        return;
    }

    if (ctx.identity.state.load(std::memory_order_acquire) == kStateLoadingTickets) {
        ++ctx.identity.ticket_wait_frames;
        const std::uint8_t ready = EngineFn<FnSPlayerTicketsReady_t>(g_base, kRvaFnSPlayerTicketsReady)(
            sPl, ctx.identity.synthetic_steam_id);
        if (!ready) {
            if (ctx.identity.ticket_wait_frames > 600) {
                Logf("[ALLY] Ticket wait timeout after 600 frames; cancelling spawn.");
                DespawnAllyMainThread(ctx, "ticket_timeout");
            }
            return;
        }

        void* sUnit  = ReadGlobalPtr(g_base, kRvaGlobalSMhUnit);
        void* mainPl = GetHostMainPlayer(sPl);
        if (!sUnit || !mainPl || !IsUnitLive(mainPl)) {
            DespawnAllyMainThread(ctx, "missing_singletons");
            return;
        }

        void* mem = EngineFn<FnUPlayerAlloc_t>(g_base, kRvaFnUPlayerAlloc)(kSizeUPlayer, 0x10U);
        if (!mem) {
            Logf("[ALLY] uPlayer::Allocator::Alloc failed.");
            DespawnAllyMainThread(ctx, "alloc_failed");
            return;
        }
        void* pl = EngineFn<FnUPlayerCtor_t>(g_base, kRvaFnUPlayerCtor)(mem);
        if (!pl) {
            Logf("[ALLY] uPlayer::ctor returned null.");
            DespawnAllyMainThread(ctx, "ctor_failed");
            return;
        }

        ctx.identity.generation.fetch_add(1, std::memory_order_acq_rel);
        RefreshMoveLine10Serial();
        EngineFn<FnSMhUnitAddBottom_t>(g_base, kRvaFnSMhUnitAddBottom)(sUnit, 10, pl, 0x20010000U, 0);
        EngineFn<FnSPlayerRegisterPlayer_t>(g_base, kRvaFnSPlayerRegisterPlayer)(sPl, pl, ctx.identity.synthetic_steam_id);
        const auto registeredIndex = EngineFn<FnUPlayerGetIndexInSession_t>(
            g_base, kRvaFnUPlayerGetIndexInSession)(pl, 0x80U);
        if (registeredIndex != ctx.identity.member_idx) {
            ctx.identity.player.store(pl, std::memory_order_release);
            DespawnAllyMainThread(ctx, "combat_index_mismatch");
            return;
        }

        void* cam = EngineFn<FnSMhUnitNewUnit_t>(g_base, kRvaFnSMhUnitNewUnit)(
            sUnit, reinterpret_cast<const void*>(g_base + kRvaDtiUMhCamera));
        if (!cam) {
            Logf("[ALLY] uMhCamera allocation failed; cancelling spawn.");
            EngineFn<FnSMhUnitKill_t>(g_base, kRvaFnSMhUnitKill)(sUnit, pl);
            DespawnAllyMainThread(ctx, "cam_alloc_failed");
            return;
        }
        EngineFn<FnSMhUnitAddBottom_t>(g_base, kRvaFnSMhUnitAddBottom)(sUnit, 0x10, cam, 0x400000U, 0);
        if (void* csMgr = EngineFn<FnCUnitRefGetMgr_t>(g_base, kRvaFnCUnitRefGetMgr)()) {
            EngineFn<FnCUnitRefAssign_t>(g_base, kRvaFnCUnitRefAssign)(
                csMgr, pl, reinterpret_cast<std::uint8_t*>(cam) + kOffUMhCamTargetPlayer);
        }
        EngineFn<FnUPlayerAttachCamera_t>(g_base, kRvaFnUPlayerAttachCamera)(pl, cam);
        EnsureAllyCameraColIsolated(ctx, cam);
        ctx.identity.cam.store(cam, std::memory_order_release);

        ctx.identity.player.store(pl, std::memory_order_release);
        ctx.identity.state.store(kStateWaitingInit, std::memory_order_release);

        void* slotInfo = EngineFn<FnSPlayerGetSlotInfo_t>(g_base, kRvaFnSPlayerGetSlotCreateInfo)(
            sPl, ctx.identity.synthetic_steam_id);
        void* fallbackInfo = reinterpret_cast<std::uint8_t*>(mainPl) + kOffUPlayerCreateInfo;
        SimContextScope scope(&ctx);
        EngineFn<FnUPlayerWriteBack_t>(g_base, kRvaFnUPlayerWriteBackCreateInf)(pl, slotInfo ? slotInfo : fallbackInfo);
        PrepareTicketSpawn(ctx, pl, mainPl);
        // Pass instant=true (0x141258710) since tickets were already awaited: avoids async reload
        // state 1->2 fade-out (uHuman::setSpecialFlag(3)) and sets pl+0x1261C/+0x12630 bit 2 immediately.
        auto* sound = ctx.HasWorldAuthority() ? nullptr : ReadGlobalPtr(g_base, kRvaGlobalSMhSound);
        const auto savedStageSound = sound ? CRefAt<std::uint32_t>(sound, 0x430U) : 0U;
        EngineFn<FnUPlayerPostSetup_t>(g_base, kRvaFnUPlayerPostCreateSetup)(pl, 0U, true);
        if (sound) RefAt<std::uint32_t>(sound, 0x430U) = savedStageSound;

        Logf("[ALLY] Created uPlayer=%p (slot=%u) via addBottom(10) after %d ticket frames; waiting for init.",
             pl, ctx.identity.slot_id, ctx.identity.ticket_wait_frames);
    }
}

void RegisterLocalPlMaster(LocalPlayerContext& ctx, void* ctrl) {
    auto* pl = CRefAt<void*>(ctrl, kOffPlMasterPlayerPtr);
    auto** origVft = CRefAt<void**>(ctrl, 0U);
    auto& entries = ctx.identity.pending_dtors;
    const auto pending = std::find_if(std::begin(entries), std::end(entries), [](const PendingDtorPair& entry) {
        return entry.ctrl.load(std::memory_order_acquire) == nullptr;
    });
    if (pending == std::end(entries)) {
        ctx.identity.req_despawn.store(true, std::memory_order_release);
        return;
    }

    if (!g_allyPlMasterVftReady.load(std::memory_order_acquire)) {
        const std::uintptr_t addrPreMove       = g_base + kRvaFnPlMasterVftPreMove;
        const std::uintptr_t addrPostMove      = g_base + kRvaFnPlMasterVftPostMove;
        const std::uintptr_t addrEndFrame      = g_base + kRvaFnPlMasterVftEndFrame;
        const std::uintptr_t addrOnActionStart = g_base + kRvaFnPlMasterVftOnActionStart;
        const std::uintptr_t addrOnActionEnd   = g_base + kRvaFnPlMasterVftOnActionEnd;
        int preSlot = -1, postSlot = -1, endSlot = -1, startSlot = -1, stopSlot = -1;

        void* tmpVft[kPlMasterVftCloneCount];
        std::memcpy(tmpVft, origVft, sizeof(tmpVft));
        tmpVft[0] = reinterpret_cast<void*>(&Detour_AllyPlMasterDtor);
        for (int i = 1; i < 32; ++i) {
            const auto fnAddr = reinterpret_cast<std::uintptr_t>(origVft[i]);
            if (fnAddr == addrPreMove) {
                preSlot = i;
            } else if (fnAddr == addrPostMove) {
                postSlot = i;
            } else if (fnAddr == addrEndFrame) {
                endSlot = i;
            } else if (fnAddr == addrOnActionStart) {
                tmpVft[i] = reinterpret_cast<void*>(&Detour_AllyPlMasterOnActionStart);
                startSlot = i;
            } else if (fnAddr == addrOnActionEnd) {
                tmpVft[i] = reinterpret_cast<void*>(&Detour_AllyPlMasterOnActionEnd);
                stopSlot = i;
            }
        }
        if (preSlot != 6 || postSlot != 8 || endSlot != 9 || startSlot < 0 || stopSlot < 0) {
            Logf("[ALLY] Native PlMaster vtable layout mismatch (slot=%u).", ctx.identity.slot_id);
            ctx.identity.req_despawn.store(true, std::memory_order_release);
            return;
        }
        std::memcpy(g_allyPlMasterVft, tmpVft, sizeof(g_allyPlMasterVft));
        g_orig_plmaster_dtor.store(reinterpret_cast<FnPlMasterDtor_t>(origVft[0]), std::memory_order_release);
        g_allyPlMasterVftReady.store(true, std::memory_order_release);
    }

    ctx.identity.orig_vft.store(origVft, std::memory_order_release);
    ctx.identity.ctrl.store(ctrl, std::memory_order_release);
    ctx.identity.dummy_parent.store(CRefAt<void*>(ctrl, kOffPlMasterCamCtrl + kOffPlCamCtrlDummyParent),
                                    std::memory_order_release);
    RecordPendingDtor(*pending, pl, ctrl);
}

void FinishAllyPlMasterUpgrade(LocalPlayerContext& ctx, void* pl) {
    auto* ctrl = ctx.identity.ctrl.load(std::memory_order_acquire);
    auto* allyCam = ctx.identity.cam.load(std::memory_order_acquire);
    const bool camCtrlReady = IsUnitLive(allyCam) &&
        CRefAt<void*>(ctrl, kOffPlMasterCamCtrl + kOffPlCamCtrlCamera) == allyCam;
    ApplyAllyMealBuffs(ctx, ReadGlobalPtr(g_base, kRvaGlobalSPlayer), pl);
    SyncAllyHurtbox(pl, ctx.policy.enable_hurtbox.load(std::memory_order_relaxed));

    void* actCtrl = reinterpret_cast<std::uint8_t*>(pl) + kOffUPlayerActionCtrl;
    RefAt<std::uint8_t>(pl, kOffUPlayerActionEnabled) = 1;
    const ActionInfoPod idleAction{1, 0};
    const bool nativeArrival = CRefAt<std::int32_t>(pl, kOffUPlayerFastTravelMode) >= 0 ||
        (CRefAt<std::int32_t>(pl, kOffUPlayerActionSet) == 1 && CRefAt<std::int32_t>(pl, kOffUPlayerActionId) == 0x42);
    const bool didIdle = !nativeArrival &&
        EngineFn<FnActionCtrlDoAction_t>(g_base, kRvaFnActionCtrlDoAction)(actCtrl, &idleAction);
    EngineFn<FnTransitionSyncCurrent_t>(g_base, kRvaFnTransitionSyncCurrent)(
        reinterpret_cast<std::uint8_t*>(ctrl) + 0xA00U, actCtrl);

    const bool mirror = IsEffectiveMirrorMode(ctx);
    {
        SimContextScope pouchScope(&ctx);
        void* sPl = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
        void* mainPl = sPl ? GetHostMainPlayer(sPl) : nullptr;
        if (mainPl == pl || (mainPl && !IsUnitLive(mainPl))) {
            mainPl = nullptr;
        }
        if (mirror && mainPl) {
            if (!camCtrlReady) {
                SyncAllyAimFromHost(ctx, pl, mainPl, ctx.policy.mirror_copy_pos.load(std::memory_order_relaxed));
            }
            if (ctx.policy.mirror_sync_slinger.load(std::memory_order_relaxed)) {
                SyncAllySlingerFromHost(ctx, pl, mainPl);
            }
        }
        SyncAllyRangedWeaponState(ctx, pl, mainPl, mirror, 0U, -2, true);
    }

    ctx.identity.state.store(kStateActive, std::memory_order_release);
    if (camCtrlReady && allyCam && IsUnitLive(allyCam)) {
        {
            SimContextScope execScope(&ctx);
            EngineFn<FnCamInterpUpdate_t>(g_base, kRvaFnCamInterpUpdate)(
                reinterpret_cast<std::uint8_t*>(allyCam) + kOffUMhCamInterp, 1U);
        }
        void* hostCam = nullptr;
        if (void* sPl = ReadGlobalPtr(g_base, kRvaGlobalSPlayer)) {
            if (void* mainPl = GetHostMainPlayer(sPl); mainPl && mainPl != pl && IsUnitLive(mainPl)) {
                hostCam = CRefAt<void*>(mainPl, kOffUPlayerCamera);
            }
        }
        if (!hostCam || !IsUnitLive(hostCam) || !IsUMhCameraDti(hostCam)) {
            if (void* sCam = ReadGlobalPtr(g_base, kRvaGlobalSMhCamera)) {
                void* cand = CRefAt<void*>(sCam, kOffSMhCameraActive);
                if (cand && IsUnitLive(cand) && IsUMhCameraDti(cand)) {
                    hostCam = cand;
                }
            }
        }
        if (hostCam && hostCam != allyCam && IsUnitLive(hostCam) && IsUMhCameraDti(hostCam)) {
            const float hp = CRefAt<float>(hostCam, kOffUMhCamPitchDeg);
            const float hy = CRefAt<float>(hostCam, kOffUMhCamYawDeg);
            SnapAllyCameraImmediate(pl, allyCam, hp, hy);
        } else {
            const float* fwd = &CRefAt<float>(pl, kOffUPlayerForward);
            constexpr float kRadToDeg = 180.0f / 3.14159265358979323846f;
            const float yawDeg = std::atan2(fwd[0], fwd[2]) * kRadToDeg;
            SnapAllyCameraImmediate(pl, allyCam, 10.0f, yawDeg);
        }
    }
    const char isHub = CRefAt<char>(pl, kOffUPlayerIsHubMode);
    void* sUnitDbg = ReadGlobalPtr(g_base, kRvaGlobalSMhUnit);
    const std::uint32_t l10Attr = sUnitDbg ? CRefAt<std::uint32_t>(sUnitDbg, kOffSMhUnitMoveLine10Attr) : 0U;
    Logf("[ALLY] Ally ACTIVE! pl=%p ctrl=%p cam=%p camCtrl=%d (slot=%u, isHub=%d, didIdle=%d, set=%d, id=%d, l10Attr=0x%X, tid=%lu).",
         pl, ctrl, allyCam, camCtrlReady ? 1 : 0, ctx.identity.slot_id,
         static_cast<int>(isHub), didIdle ? 1 : 0,
         CRefAt<int32_t>(pl, kOffUPlayerActionSet), CRefAt<int32_t>(pl, kOffUPlayerActionId),
         static_cast<unsigned>(l10Attr), static_cast<unsigned long>(GetCurrentThreadId()));
}

void ReconcileAllySessionMemberIndices(void* sPl) {
    if (!sPl || !g_base || g_shutting_down.load(std::memory_order_acquire) || !g_players.AnyNonIdleAlly()) {
        return;
    }
    constexpr std::size_t kSlotCount = 24U;
    constexpr std::size_t kSlotStride = 0x740U;
    const std::uint32_t activeSess = ResolveActiveNetworkSession();

    const auto findAllyBySteamId = [](std::uint64_t steamId) -> LocalPlayerContext* {
        LocalPlayerContext* matched = nullptr;
        g_players.ForEachAlly([&](LocalPlayerContext& ctx) {
            if (ctx.identity.synthetic_steam_id == steamId) matched = &ctx;
        });
        return matched;
    };

    const auto collectUsedMask = [&](std::uint32_t sess, bool includeAllies) -> std::uint32_t {
        std::uint32_t mask = 0U;
        for (std::size_t i = 0U; i < kSlotCount; ++i) {
            const auto* entry = static_cast<const std::uint8_t*>(sPl) + 0x40U + i * kSlotStride;
            const auto idx0 = CRefAt<std::int32_t>(entry, 0x10U);
            const auto idx1 = CRefAt<std::int32_t>(entry, 0x14U);
            if (idx0 < 0 && idx1 < 0) continue;
            const auto steamId = CRefAt<std::uint64_t>(entry, 0x08U);
            if (!includeAllies && g_players.IsSyntheticSteamId(steamId)) continue;
            const auto idx = CRefAt<std::int32_t>(entry, 0x10U + sess * 4U);
            if (idx >= 0 && idx < 16) mask |= (1U << static_cast<std::uint32_t>(idx));
        }
        return mask;
    };

    for (const std::uint32_t sess : {1U, 0U}) {
        const std::int32_t primaryMax = 4;
        const std::int32_t extendedMax = (sess == 0U && activeSess != 0U) ? 16 : 4;
        std::uint32_t usedMask = collectUsedMask(sess, false);

        for (std::size_t i = 0U; i < kSlotCount; ++i) {
            auto* entry = static_cast<std::uint8_t*>(sPl) + 0x40U + i * kSlotStride;
            const auto idx0 = CRefAt<std::int32_t>(entry, 0x10U);
            const auto idx1 = CRefAt<std::int32_t>(entry, 0x14U);
            if (idx0 < 0 && idx1 < 0) continue;
            const auto steamId = CRefAt<std::uint64_t>(entry, 0x08U);
            if (!g_players.IsSyntheticSteamId(steamId)) continue;

            auto& slotIdx = RefAt<std::int32_t>(entry, 0x10U + sess * 4U);
            const std::int32_t oldIdx = slotIdx;
            if (oldIdx < 0) continue;

            const auto oldBit = (oldIdx < 16) ? (1U << static_cast<std::uint32_t>(oldIdx)) : 0U;
            if (oldIdx < extendedMax && (usedMask & oldBit) == 0U) {
                usedMask |= oldBit;
                if (sess == activeSess) {
                    if (auto* ctx = findAllyBySteamId(steamId)) ctx->identity.member_idx = oldIdx;
                }
                continue;
            }

            std::int32_t newIdx = -1;
            for (std::int32_t cand = primaryMax - 1; cand >= 0; --cand) {
                if ((usedMask & (1U << static_cast<std::uint32_t>(cand))) == 0U) {
                    newIdx = cand;
                    break;
                }
            }
            if (newIdx < 0 && extendedMax > primaryMax) {
                for (std::int32_t cand = extendedMax - 1; cand >= primaryMax; --cand) {
                    if ((usedMask & (1U << static_cast<std::uint32_t>(cand))) == 0U) {
                        newIdx = cand;
                        break;
                    }
                }
            }

            if (newIdx < 0 && sess == 1U) {
                // Keep lobby memberIdx[0] valid (>= 0) so sPlayer does not treat the entry as free.
                auto& lobbyIdx = RefAt<std::int32_t>(entry, 0x10U);
                if (lobbyIdx < 0) {
                    const std::uint32_t lobbyUsed = collectUsedMask(0U, true);
                    for (std::int32_t cand = 15; cand >= 0; --cand) {
                        if ((lobbyUsed & (1U << static_cast<std::uint32_t>(cand))) == 0U) {
                            lobbyIdx = cand;
                            break;
                        }
                    }
                }
            }

            slotIdx = newIdx;
            if (newIdx >= 0) {
                usedMask |= (1U << static_cast<std::uint32_t>(newIdx));
            }
            if (sess == activeSess) {
                if (auto* ctx = findAllyBySteamId(steamId)) {
                    ctx->identity.member_idx = newIdx;
                }
                MigrateCombatMemberSlot(oldIdx, newIdx);
            }
            Logf("[ALLY] Reconciled ally (steamId=0x%llX) session=%u memberIdx %d -> %d on peer collision.",
                 static_cast<unsigned long long>(steamId), static_cast<unsigned>(sess), oldIdx, newIdx);
        }
    }
}

void TickAllyLifecyclePre(void* sPl) {
    ReconcileAllySessionMemberIndices(sPl);
    g_players.ForEachAlly([&](LocalPlayerContext& ctx) { TickOneAllyPre(ctx, sPl); });
}

void TickAllyLifecyclePost(void* sPl) {
    g_players.ForEachAlly([&](LocalPlayerContext& ctx) { TickOneAllyPost(ctx, sPl); });
}

void DespawnAllAlliesMainThread(const char* reason) {
    const bool finalizing = reason && (std::strcmp(reason, "stage_finalize") == 0 ||
                                       std::strcmp(reason, "lobby_finalize") == 0);
    g_players.ForEachAlly([&](LocalPlayerContext& ctx) {
        if (ctx.IsNonIdle()) DespawnAllyMainThread(ctx, reason);
    });
    g_focus.ResetToHost();
    if (finalizing) ClearTrackedHudUnits();
}

void RestoreAllAllyVtablesForUnload(bool loaderLockSafe) {
    g_focus.ResetToHost();
    g_players.ForEachAlly([loaderLockSafe](LocalPlayerContext& ctx) {
        ReleaseAllyCameraCol(ctx, ctx.identity.cam.load(std::memory_order_acquire));
        RestoreAllyVtableForUnload(ctx, loaderLockSafe);
    });
}

} // namespace mhw_ally
