#include "ally_lifecycle.h"

#include "ally_hud.h"
#include "ally_input.h"
#include "ally_interact.h"
#include "ally_pouch.h"
#include "ally_sim.h"
#include "ally_state.h"
#include "engine_1523.h"
#include "game_hooks.h"
#include "hook_engine.h"
#include "log.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>

namespace mhw_ally {
namespace {

SRWLOCK g_ally_dtor_lock = SRWLOCK_INIT;
std::atomic<FnPlMasterDtor_t> g_orig_plmaster_dtor{nullptr};

void* __fastcall Detour_AllyPlMasterDtor(void* ctrl, std::uint64_t flags) {
    DetourActiveGuard active;
    AcquireSRWLockExclusive(&g_ally_dtor_lock);
    auto* pending = ctrl ? g_players.BeginPendingDtor(ctrl) : nullptr;
    ReleaseSRWLockExclusive(&g_ally_dtor_lock);

    STimeSuppressScope guard;
    const auto origDtor = g_orig_plmaster_dtor.load(std::memory_order_acquire);
    void* result = origDtor(ctrl, flags);
    if (pending) pending->ctrl.store(nullptr, std::memory_order_release);
    return result;
}

bool InitAllyPlMasterFilters(void* ctrl) {
    void* filterCtrl = reinterpret_cast<std::uint8_t*>(ctrl) + kOffPlMasterFilterCtrl;
    void** filterVft = CRefAt<void**>(filterCtrl, 0);
    if (filterVft && filterVft[5]) {
        reinterpret_cast<void(__fastcall*)(void*)>(filterVft[5])(filterCtrl);
    }
    void* filterEvtCtrl = reinterpret_cast<std::uint8_t*>(ctrl) + kOffPlMasterFilterEvtCtrl;
    void** filterEvtVft = CRefAt<void**>(filterEvtCtrl, 0);
    if (filterEvtVft && filterEvtVft[5]) {
        reinterpret_cast<void(__fastcall*)(void*, void*)>(filterEvtVft[5])(filterEvtCtrl, filterCtrl);
    }
    if (void* sRender = ReadGlobalPtr(g_base, kRvaGlobalSMhRender)) {
        auto removeFilter = EngineFn<FnSMhRenderFilter_t>(g_base, kRvaFnSMhRenderRemoveFilter);
        for (std::size_t off : kPlFilterUnitOffsets) {
            void* fUnit = CRefAt<void*>(filterCtrl, off);
            if (fUnit) removeFilter(sRender, fUnit);
        }
    }
    return true;
}

int32_t PickFreeMemberIndex(void* sPl) {
    if (!sPl) return -1;
    auto getOwnerByMemberIdx = EngineFn<FnSPlayerGetAvailableIdx_t>(g_base, kRvaFnSPlayerGetAvailableIdx);
    for (int32_t idx = 1; idx < 16; ++idx) {
        if (getOwnerByMemberIdx(sPl, idx, 0x80U) == 0xFFFFFFFFFFFFFFFFULL) {
            return idx;
        }
    }
    return -1;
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

void AbortPlMasterUpgrade(LocalPlayerContext& ctx, void* pl, void* ctrl, const char* why) {
    Logf("[ALLY] UpgradeAllyToPlMaster aborted: %s (pl=%p, ctrl=%p).", why, pl, ctrl);
    void* cam = ctx.identity.cam.exchange(nullptr, std::memory_order_acq_rel);
    ReleaseAllyCameraCol(ctx, cam);
    void* dummyParent = ctrl ? CRefAt<void*>(ctrl, kOffPlMasterCamCtrl + kOffPlCamCtrlDummyParent) : nullptr;
    if (pl) {
        RefAt<void*>(pl, kOffUPlayerHmCtrl)    = nullptr;
        RefAt<void*>(pl, kOffUPlayerHmCtrlDup) = nullptr;
    }
    ctx.identity.ctrl.store(nullptr, std::memory_order_release);
    if (ctrl) {
        DestroyPlMasterWithSTimeGuard(ctrl);
    }
    KillAllyCameraAndDummy(cam, dummyParent);
    ctx.identity.req_despawn.store(true, std::memory_order_release);
}

void FreePlMasterRawMem(void* mem) {
    if (!mem) return;
    void* alloc = EngineFn<FnMtAllocatorGet_t>(g_base, kRvaFnMtDefaultAllocatorGet)(
        reinterpret_cast<const void*>(g_base + kRvaDtiPlMaster));
    if (!alloc) return;
    void** allocVft = CRefAt<void**>(alloc, 0);
    if (allocVft && allocVft[kOffAllocatorVftFree / 8U]) {
        reinterpret_cast<FnMtAllocatorFree_t>(allocVft[kOffAllocatorVftFree / 8U])(alloc, mem);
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
    ResetAllyInteractState(ctx);
    ctx.identity.ticket_wait_frames = 0;
    ctx.identity.spawn_area_id = -1;
    ctx.identity.member_idx = -1;
    ctx.input.active_pulse_bit = -1;
    ctx.input.active_pulse_rem = 0;
    ctx.identity.dead_elapsed_sec = 0.0f;
    ctx.identity.prev_dmg_react_id = 0;
    ctx.input.virtual_pad = {};
    ctx.policy.prev_host_slinger_id = 0xFFFFFFFFU;
    ctx.policy.prev_host_slinger_cnt = 0U;
    ctx.interact.has_picked_slinger = false;
    ctx.interact.used_gm063_intro = false;
    ctx.interact.prev_wingdrake = false;
    ctx.identity.req_apply_meal.store(false, std::memory_order_relaxed);
    ctx.identity.last_applied_revive_count = 0ULL;
    ctx.policy.pending_mirror_item_id = 0U;
    ctx.policy.pending_mirror_item_shortcut = 0U;
    ctx.policy.pending_mirror_item_frames = 0;
    if (!g_players.AnyNonIdleAlly()) ResetMpMissTracer();
    ctx.ResetTelemetry();
}

void RegisterAllyTransFilter(void* ctrl) {
    // Mirror PlMaster::init (0x1411A11C0 L152-171): register pure-local filter 0x141196260
    // (Snowman/Mud/Web locks & cmd 0x83 gates) into ctrl+0xC68 as a 64B MSVC SBO std::function.
    const std::uint64_t fIdx = CRefAt<std::uint64_t>(ctrl, 0xC68U);
    const std::uint64_t tIdx = CRefAt<std::uint64_t>(ctrl, 0xD70U);
    if (fIdx >= 4ULL || tIdx >= 4ULL) {
        return;
    }
    const std::int32_t nextTok = CRefAt<std::int32_t>(ctrl, 0xD88U) + 1;
    RefAt<std::int32_t>(ctrl, 0xD88U) = nextTok;
    RefAt<std::int32_t>(ctrl, 0xD78U + static_cast<std::size_t>(tIdx) * 4U) = nextTok;
    RefAt<std::uint64_t>(ctrl, 0xD70U) = tIdx + 1ULL;

    auto* slot = reinterpret_cast<std::uint8_t*>(ctrl) + 0xC70U + static_cast<std::size_t>(fIdx) * 0x40U;
    std::memset(slot, 0, 0x40U);
    RefAt<std::uintptr_t>(slot, 0x00U) = g_base + kRvaVftPlMasterTransFilterFn;
    RefAt<std::uintptr_t>(slot, 0x08U) = g_base + kRvaFnPlMasterTransFilter;
    RefAt<void*>(slot, 0x18U)          = ctrl;
    RefAt<void*>(slot, 0x38U)          = slot;
    RefAt<std::uint64_t>(ctrl, 0xC68U) = fIdx + 1ULL;
    RefAt<std::int32_t>(ctrl, 0x58DCU) = nextTok;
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

void ApplyHostMySetToCreateInfo(void* ci, const void* save, std::int32_t mySetIdx) {
    if (!ci || !save || mySetIdx < 0 || mySetIdx >= static_cast<std::int32_t>(kMaxEquipMySets)) {
        return;
    }
    const auto* entry = reinterpret_cast<const std::uint8_t*>(save) +
                        kOffSaveEquipMySets +
                        static_cast<std::size_t>(mySetIdx) * kSizeCEquipMySetParam;
    const auto* equipBox = reinterpret_cast<const std::uint8_t*>(save) + kOffSaveEquipBox;

    const std::uint32_t wpBoxIdx = CRefAt<std::uint32_t>(entry, 0x10CU);
    if (wpBoxIdx >= kMaxEquipBoxSlots) {
        Logf("[LOADOUT] Host MySet #%d has no weapon (boxIdx=%u); keeping Host current gear.",
             mySetIdx, static_cast<unsigned>(wpBoxIdx));
        return;
    }
    const auto* wpWork = equipBox + static_cast<std::size_t>(wpBoxIdx) * kSizeCEquipWork;
    if (CRefAt<std::int32_t>(wpWork, 0x18U) != 1) {
        Logf("[LOADOUT] Host MySet #%d weapon slot %u is not a weapon; keeping Host current gear.",
             mySetIdx, static_cast<unsigned>(wpBoxIdx));
        return;
    }

    // Weapon core fields
    const std::uint32_t wpType = CRefAt<std::uint32_t>(wpWork, 0x20U);
    const std::uint32_t wpId   = CRefAt<std::uint32_t>(wpWork, 0x24U);
    RefAt<std::uint32_t>(ci, kOffCreateInfoWpType) = wpType;
    RefAt<std::uint32_t>(ci, kOffCreateInfoWpId)   = wpId;

    for (std::size_t j = 0; j < 3U; ++j) {
        RefAt<std::int32_t>(ci, kOffCreateInfoWpDecos + j * 4U) =
            CRefAt<std::int32_t>(entry, 0x130U + j * 4U);
    }

    if (wpType == 10U) {
        // Insect Glaive: MySet +0x19C holds Kinsect boxIdx in cEquipWork
        for (std::size_t m = 0; m < 5U; ++m) {
            RefAt<std::uint32_t>(ci, kOffCreateInfoWpCustomMods + m * 4U) = 0xFFFFFFFFU;
        }
        const std::uint32_t kinBoxIdx = CRefAt<std::uint32_t>(entry, 0x19CU);
        if (kinBoxIdx < kMaxEquipBoxSlots) {
            const auto* kinWork = equipBox + static_cast<std::size_t>(kinBoxIdx) * kSizeCEquipWork;
            if (CRefAt<std::int32_t>(kinWork, 0x18U) == 4) {
                RefAt<std::uint32_t>(ci, kOffCreateInfoWpCustomMods + 0U) =
                    CRefAt<std::uint32_t>(kinWork, 0x24U);
                const std::int32_t kinElem = CRefAt<std::int32_t>(kinWork, 0x3CU);
                RefAt<std::uint32_t>(ci, kOffCreateInfoWpCustomMods + 4U) =
                    (kinElem >= 0 && kinElem < 10) ? static_cast<std::uint32_t>(kinElem) : 0U;
            }
        }
    } else {
        for (std::size_t m = 0; m < 5U; ++m) {
            RefAt<std::uint32_t>(ci, kOffCreateInfoWpCustomMods + m * 4U) =
                CRefAt<std::uint32_t>(entry, 0x19CU + m * 4U);
        }
    }

    for (std::size_t s = 0; s < 3U; ++s) {
        RefAt<std::uint32_t>(ci, kOffCreateInfoHrAugments + s * 4U) =
            CRefAt<std::uint32_t>(wpWork, 0x50U + s * 4U);
    }
    std::memcpy(reinterpret_cast<std::uint8_t*>(ci) + kOffCreateInfoMrAugments, wpWork + 0x68U, 8U);
    std::memcpy(reinterpret_cast<std::uint8_t*>(ci) + kOffCreateInfoCustomUpgrades, wpWork + 0x7AU, 12U);
    RefAt<std::int32_t>(ci, kOffCreateInfoLayeredWpBase) =
        static_cast<std::int32_t>(CRefAt<std::int16_t>(wpWork, 0x86U));
    RefAt<std::int32_t>(ci, kOffCreateInfoLayeredWpParts) =
        static_cast<std::int32_t>(CRefAt<std::int16_t>(wpWork, 0x88U));
    std::memcpy(reinterpret_cast<std::uint8_t*>(ci) + kOffCreateInfoSafiAwakenings, wpWork + 0x8AU, 12U);
    std::memset(reinterpret_cast<std::uint8_t*>(ci) + kOffCreateInfoSafiSetSkillId, 0, 20U);
    RefAt<std::uint32_t>(ci, kOffCreateInfoSafiSetSkillId) =
        EngineFn<FnSafiComputeSetSkillId_t>(g_base, kRvaFnSafiComputeSetSkillId)(wpWork);
    RefAt<std::int32_t>(ci, kOffCreateInfoPendantId) = CRefAt<std::int32_t>(entry, 0x2A8U);

    // Armor (slots 1..5 -> indices 0..4) & Charm (slot 6 -> index 5)
    std::uint32_t augMask = 0U;
    for (std::size_t a = 0; a < 6U; ++a) {
        const std::size_t slot = a + 1U;
        const std::uint32_t boxIdx = CRefAt<std::uint32_t>(entry, 0x10CU + slot * 4U);
        bool validPiece = false;
        if (boxIdx < kMaxEquipBoxSlots) {
            const auto* armWork = equipBox + static_cast<std::size_t>(boxIdx) * kSizeCEquipWork;
            const std::int32_t eqType = CRefAt<std::int32_t>(armWork, 0x18U);
            validPiece = (a < 5U) ? (eqType == 0) : (eqType == 2 || eqType == 0);
            if (validPiece) {
                RefAt<std::uint32_t>(ci, kOffCreateInfoArmorIds + a * 4U) =
                    CRefAt<std::uint32_t>(armWork, 0x24U);
                RefAt<std::uint32_t>(ci, kOffCreateInfoArmorLevels + a * 4U) =
                    CRefAt<std::uint32_t>(armWork, 0x28U);
                if (CRefAt<std::uint32_t>(armWork, 0x50U) != 0U ||
                    CRefAt<std::uint32_t>(armWork, 0x54U) != 0U ||
                    CRefAt<std::uint32_t>(armWork, 0x58U) != 0U) {
                    augMask |= (1U << a);
                }
            }
        }
        if (!validPiece) {
            RefAt<std::uint32_t>(ci, kOffCreateInfoArmorIds + a * 4U)    = 0xFFFFFFFFU;
            RefAt<std::uint32_t>(ci, kOffCreateInfoArmorLevels + a * 4U) = 0U;
        }
        for (std::size_t j = 0; j < 3U; ++j) {
            RefAt<std::int32_t>(ci, kOffCreateInfoArmorDecos + (a * 3U + j) * 4U) =
                validPiece ? CRefAt<std::int32_t>(entry, 0x130U + slot * 12U + j * 4U) : -1;
        }
    }
    RefAt<std::uint32_t>(ci, kOffCreateInfoArmorAugMask) = augMask;

    // Layered armor (entry + 0x270[6]) -> cLayeredArmorGroup* (+0x18 + i*8 -> piecePtr -> +0x1E u16 modelId)
    auto getLayered = EngineFn<FnLayeredArmorGetEntry_t>(g_base, kRvaFnLayeredArmorGetEntry);
    for (std::size_t i = 0; i < 6U; ++i) {
        const std::int32_t layId = CRefAt<std::int32_t>(entry, 0x270U + i * 4U);
        std::uint32_t modelId = 0xFFFFFFFFU;
        if (layId >= 0 && layId < 1024) {
            if (const void* layGroup = getLayered(static_cast<std::uint32_t>(layId))) {
                if (const void* piece = CRefAt<const void*>(layGroup, 0x18U + i * 8U)) {
                    modelId = static_cast<std::uint32_t>(CRefAt<std::uint16_t>(piece, 0x1EU));
                }
            }
        }
        RefAt<std::uint32_t>(ci, kOffCreateInfoLayeredArmorIds + i * 4U) = modelId;
    }

    // Specialized Tools / Mantles (entry + 0x128[2], decos at slots 7 & 8)
    auto mantleIsPlus = EngineFn<FnMantleIsPlus_t>(g_base, kRvaFnMantleIsPlus);
    for (std::size_t m = 0; m < 2U; ++m) {
        const std::int32_t rawToolId = CRefAt<std::int32_t>(entry, 0x128U + m * 4U);
        const std::int32_t toolId = (rawToolId >= 0 && rawToolId < 128) ? rawToolId : -1;
        RefAt<std::int32_t>(ci, kOffCreateInfoMantleIds + m * 4U) = toolId;
        RefAt<std::uint8_t>(ci, kOffCreateInfoMantleIsPlus + m) =
            (toolId >= 0) ? (mantleIsPlus(toolId) != 0U ? 1U : 0U) : 0U;
        const std::size_t slot = 7U + m;
        for (std::size_t j = 0; j < 3U; ++j) {
            RefAt<std::int32_t>(ci, kOffCreateInfoMantleDecos + (m * 3U + j) * 4U) =
                (toolId >= 0) ? CRefAt<std::int32_t>(entry, 0x130U + slot * 12U + j * 4U) : -1;
        }
    }

    Logf("[LOADOUT] Built Ally CreateInfo from Host MySet #%d (wpType=%u, wpId=%u).",
         mySetIdx, static_cast<unsigned>(wpType), static_cast<unsigned>(wpId));
}

void ApplyCustomSpecToCreateInfo(void* ci, const MhwAllyLoadoutSpec& spec) {
    if (!ci) return;

    if ((spec.flags & MHW_ALLY_LOADOUT_FLAG_WEAPON) != 0U) {
        if (spec.wpType <= 13U) {
            RefAt<std::uint32_t>(ci, kOffCreateInfoWpType) = spec.wpType;
            RefAt<std::uint32_t>(ci, kOffCreateInfoWpId)   = spec.wpId;
        }
        for (std::size_t j = 0; j < 3U; ++j) {
            RefAt<std::int32_t>(ci, kOffCreateInfoWpDecos + j * 4U) = spec.wpDecos[j];
        }
        for (std::size_t m = 0; m < 5U; ++m) {
            RefAt<std::uint32_t>(ci, kOffCreateInfoWpCustomMods + m * 4U) = spec.wpCustomMods[m];
        }
        for (std::size_t s = 0; s < 3U; ++s) {
            RefAt<std::uint32_t>(ci, kOffCreateInfoHrAugments + s * 4U) = spec.hrAugments[s];
        }
        std::memcpy(reinterpret_cast<std::uint8_t*>(ci) + kOffCreateInfoMrAugments, spec.mrAugmentLevels, 8U);
        std::memcpy(reinterpret_cast<std::uint8_t*>(ci) + kOffCreateInfoCustomUpgrades, spec.customUpgradeSteps, 12U);
        std::memcpy(reinterpret_cast<std::uint8_t*>(ci) + kOffCreateInfoSafiAwakenings, spec.safiAwakenings, 12U);
        std::memset(reinterpret_cast<std::uint8_t*>(ci) + kOffCreateInfoSafiSetSkillId, 0, 20U);

        std::uint32_t safiSetSkill = spec.safiSetSkillId;
        if (safiSetSkill == 0U) {
            alignas(8) std::uint8_t tmpWork[kSizeCEquipWork]{};
            RefAt<std::int32_t>(tmpWork, 0x18U)  = 1; // mEquipType = Weapon (required by 0x140B1BF70)
            RefAt<std::uint32_t>(tmpWork, 0x20U) = CRefAt<std::uint32_t>(ci, kOffCreateInfoWpType);
            RefAt<std::uint32_t>(tmpWork, 0x24U) = CRefAt<std::uint32_t>(ci, kOffCreateInfoWpId);
            std::memcpy(tmpWork + 0x8AU, spec.safiAwakenings, 12U);
            safiSetSkill = EngineFn<FnSafiComputeSetSkillId_t>(g_base, kRvaFnSafiComputeSetSkillId)(tmpWork);
        }
        RefAt<std::uint32_t>(ci, kOffCreateInfoSafiSetSkillId) = safiSetSkill;
        if (spec.layeredWpBase >= -1) {
            RefAt<std::int32_t>(ci, kOffCreateInfoLayeredWpBase) = spec.layeredWpBase;
        }
        if (spec.layeredWpParts >= -1) {
            RefAt<std::int32_t>(ci, kOffCreateInfoLayeredWpParts) = spec.layeredWpParts;
        }
        if (spec.pendantId >= -1) {
            RefAt<std::int32_t>(ci, kOffCreateInfoPendantId) = spec.pendantId;
        }
    }

    if ((spec.flags & MHW_ALLY_LOADOUT_FLAG_ARMOR) != 0U) {
        for (std::size_t a = 0; a < 6U; ++a) {
            RefAt<std::uint32_t>(ci, kOffCreateInfoArmorIds + a * 4U)    = spec.armorIds[a];
            RefAt<std::uint32_t>(ci, kOffCreateInfoArmorLevels + a * 4U) = spec.armorLevels[a];
            for (std::size_t j = 0; j < 3U; ++j) {
                RefAt<std::int32_t>(ci, kOffCreateInfoArmorDecos + (a * 3U + j) * 4U) = spec.armorDecos[a][j];
            }
        }
        RefAt<std::uint32_t>(ci, kOffCreateInfoArmorAugMask) = spec.armorAugmentMask & 0x3FU;
    }

    if ((spec.flags & MHW_ALLY_LOADOUT_FLAG_LAYERED_ARMOR) != 0U) {
        for (std::size_t i = 0; i < 6U; ++i) {
            RefAt<std::uint32_t>(ci, kOffCreateInfoLayeredArmorIds + i * 4U) = spec.layeredArmorIds[i];
        }
    }

    if ((spec.flags & MHW_ALLY_LOADOUT_FLAG_MANTLES) != 0U) {
        for (std::size_t m = 0; m < 2U; ++m) {
            const std::int32_t toolId = (spec.mantleIds[m] >= 0 && spec.mantleIds[m] < 128)
                                            ? spec.mantleIds[m]
                                            : -1;
            RefAt<std::int32_t>(ci, kOffCreateInfoMantleIds + m * 4U) = toolId;
            RefAt<std::uint8_t>(ci, kOffCreateInfoMantleIsPlus + m) =
                (toolId >= 0 && spec.mantleIsPlus[m] != 0U) ? 1U : 0U;
            for (std::size_t j = 0; j < 3U; ++j) {
                RefAt<std::int32_t>(ci, kOffCreateInfoMantleDecos + (m * 3U + j) * 4U) =
                    (toolId >= 0) ? spec.mantleDecos[m][j] : -1;
            }
        }
    }

    Logf("[LOADOUT] Built Ally CreateInfo from CustomFields (flags=0x%X, wpType=%u, wpId=%u).",
         static_cast<unsigned>(spec.flags),
         static_cast<unsigned>(CRefAt<std::uint32_t>(ci, kOffCreateInfoWpType)),
         static_cast<unsigned>(CRefAt<std::uint32_t>(ci, kOffCreateInfoWpId)));
}

void BuildAllyCreateInfoForSpawn(LocalPlayerContext& ctx, void* outCreateInfo, const void* hostCreateInfo) {
    EngineFn<FnVoidPtr_t>(g_base, kRvaFnCreateInfoCtor)(outCreateInfo);
    EngineFn<FnCreateInfoCopyFrom_t>(g_base, kRvaFnCreateInfoCopyFrom)(outCreateInfo, hostCreateInfo);

    MhwAllyLoadoutSpec spec{};
    ctx.inventory.GetLoadoutSpec(spec);
    if (spec.loadoutMode == MHW_ALLY_LOADOUT_MODE_HOST_MYSET) {
        if (void* sUserData = ReadGlobalPtr(g_base, kRvaGlobalSUserData)) {
            if (void* save = EngineFn<FnSUserDataGetSave_t>(g_base, kRvaFnSUserDataGetSave)(sUserData)) {
                ApplyHostMySetToCreateInfo(outCreateInfo, save, spec.hostMySetIndex);
            }
        }
    } else if (spec.loadoutMode == MHW_ALLY_LOADOUT_MODE_CUSTOM_FIELDS) {
        ApplyCustomSpecToCreateInfo(outCreateInfo, spec);
    }
}

} // namespace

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
    const auto prevState = ctx.identity.state.exchange(kStateIdle, std::memory_order_acq_rel);
    g_focus.ClearIfSlot(ctx.identity.slot_id);
    RebindAllTrackedHudToHost();
    void* pl = ctx.identity.player.load(std::memory_order_acquire);
    SyncAudioFocusPlayer(pl);
    SyncViewFocusFilterUnits(pl);
    void* ctrl = ctx.identity.ctrl.exchange(nullptr, std::memory_order_acq_rel);
    void* cam = ctx.identity.cam.exchange(nullptr, std::memory_order_acq_rel);
    void* dummyParent = ctx.identity.dummy_parent.exchange(nullptr, std::memory_order_acq_rel);
    const bool playerLive = IsUnitLive(pl);
    if (playerLive && ctrl && CRefAt<void*>(pl, kOffUPlayerHmCtrl) == ctrl) {
        dummyParent = CRefAt<void*>(ctrl, kOffPlMasterCamCtrl + kOffPlCamCtrlDummyParent);
    }
    ReleaseGlobalCameraRefs(cam);
    ctx.identity.player.store(nullptr, std::memory_order_release);
    ResetAllyLocalState(ctx, cam);

    // Keep g_allyPlMasterVft attached so uPlayer::~uPlayer invokes Detour_AllyPlMasterDtor
    // (vft[0]) and suppresses sTime::killEffects on the host's global sTime singleton.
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
    if (g_shutting_down.load(std::memory_order_acquire)) return;
    if (ctx.identity.req_despawn.exchange(false, std::memory_order_acq_rel)) {
        DespawnAllyMainThread(ctx, "user_request");
        return;
    }
    if (ctx.identity.state.load(std::memory_order_acquire) != kStateIdle) {
        const std::uint32_t demoState = GetEventDemoState(g_base);
        const int32_t curArea = GetCurrentAreaId(g_base);
        if (demoState >= 2U) {
            DespawnAllyMainThread(ctx, "event_demo_start");
        } else if (IsQuestExiting(g_base)) {
            DespawnAllyMainThread(ctx, "quest_exit");
        } else if (curArea <= 0 || (ctx.identity.spawn_area_id > 0 && curArea != ctx.identity.spawn_area_id)) {
            DespawnAllyMainThread(ctx, "area_changed");
        }
    }
}

static void TickOneAllyPost(LocalPlayerContext& ctx, void* sPl) {
    if (!sPl || g_shutting_down.load(std::memory_order_acquire) ||
        g_retiring_for_unload.load(std::memory_order_acquire)) return;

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
        const std::uint8_t okSlot = EngineFn<FnSPlayerAllocSlot_t>(g_base, kRvaFnSPlayerAllocSlot)(
            sPl, ctx.identity.synthetic_steam_id, 0x80ULL, memberIdx);
        if (!okSlot) {
            Logf("[ALLY] Spawn failed: allocSlot returned 0 (memberIdx=%d).", memberIdx);
            return;
        }

        void* hostCreateInfo = reinterpret_cast<std::uint8_t*>(mainPl) + kOffUPlayerCreateInfo;
        alignas(16) std::uint8_t localCreateInfo[kSizePlayerCreateInfo]{};
        BuildAllyCreateInfoForSpawn(ctx, localCreateInfo, hostCreateInfo);
        EngineFn<FnSPlayerSubmitTickets_t>(g_base, kRvaFnSPlayerSubmitTickets)(
            sPl, ctx.identity.synthetic_steam_id, localCreateInfo, nullptr, nullptr);

        ctx.identity.member_idx = memberIdx;
        ctx.identity.ticket_wait_frames = 0;
        ctx.identity.spawn_area_id = GetCurrentAreaId(g_base);
        ctx.identity.state.store(kStateLoadingTickets, std::memory_order_release);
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

        RefreshMoveLine10Serial();
        EngineFn<FnSMhUnitAddBottom_t>(g_base, kRvaFnSMhUnitAddBottom)(sUnit, 10, pl, 0x20010000U, 0);
        EngineFn<FnSPlayerRegisterPlayer_t>(g_base, kRvaFnSPlayerRegisterPlayer)(sPl, pl, ctx.identity.synthetic_steam_id);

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
        EngineFn<FnUPlayerWriteBack_t>(g_base, kRvaFnUPlayerWriteBackCreateInf)(pl, slotInfo ? slotInfo : fallbackInfo);
        // Pass instant=true (0x141258710) since tickets were already awaited: avoids async reload
        // state 1->2 fade-out (uHuman::setSpecialFlag(3)) and sets pl+0x1261C/+0x12630 bit 2 immediately.
        EngineFn<FnUPlayerPostSetup_t>(g_base, kRvaFnUPlayerPostCreateSetup)(pl, 0U, true);

        Logf("[ALLY] Created uPlayer=%p (slot=%u) via addBottom(10) after %d ticket frames; waiting for init.",
             pl, ctx.identity.slot_id, ctx.identity.ticket_wait_frames);
    }
}

// Surgically remove ONLY `targetCtrl`'s closures from a 4-slot cActionController callback list (0x128 bytes).
// Preserves Entry #0 registered by uCharacterModel::ctor / uHuman::init (uPlayer::onActionStart -> uHuman::onActionStart
// -> FUN_141f776d0 [weapon drawn 0x76A8 / wp->0xAA1 hand-binding / mAnimSpeed reset], uHuman::onActionEnd, uHuman::onSubActionStart).
std::size_t RemoveControllerCallbacksFromList(void* cbList, const void* targetCtrl) {
    if (!cbList || !targetCtrl) return 0U;
    auto* base = reinterpret_cast<std::uint8_t*>(cbList);
    std::uint64_t count = CRefAt<std::uint64_t>(base, 0x00U);
    if (count == 0ULL || count > 4ULL) return 0U;

    std::uint64_t idCount = CRefAt<std::uint64_t>(base, 0x108U);
    const void* const plBaseCbVft = reinterpret_cast<const void*>(g_base + kRvaVftPlBaseActCbFn);

    using FnMove_t   = void*(__fastcall*)(void* self, void* dstBuf);
    using FnDelete_t = void(__fastcall*)(void* self, std::uint8_t dealloc);

    std::size_t removed = 0U;
    for (std::uint64_t i = 0; i < count; ) {
        auto* slot = base + 0x08U + static_cast<std::size_t>(i) * 0x40U;
        void** fnObj = CRefAt<void**>(slot, 0x38U);
        bool matchesTarget = false;
        if (fnObj && fnObj[0] == plBaseCbVft) {
            const void* capturedThis = CRefAt<const void*>(fnObj, 0x18U);
            matchesTarget = (capturedThis == targetCtrl);
        }
        if (!matchesTarget) {
            ++i;
            continue;
        }

        // Destroy matched closure via std::_Func_base::_Delete_this(fnObj != slot) (vft[4], +0x20).
        void** vft = reinterpret_cast<void**>(fnObj[0]);
        if (vft && vft[4]) {
            reinterpret_cast<FnDelete_t>(vft[4])(fnObj, (static_cast<void*>(fnObj) != static_cast<void*>(slot)) ? 1U : 0U);
        }
        RefAt<void*>(slot, 0x38U) = nullptr;

        // Compact any subsequent slots down via std::_Func_base::_Move (vft[1]) + _Delete_this (vft[4]).
        for (std::uint64_t j = i + 1; j < count; ++j) {
            auto* dstSlot = base + 0x08U + static_cast<std::size_t>(j - 1) * 0x40U;
            auto* srcSlot = base + 0x08U + static_cast<std::size_t>(j) * 0x40U;
            void** srcFn  = CRefAt<void**>(srcSlot, 0x38U);
            if (srcFn) {
                void** srcVft = reinterpret_cast<void**>(srcFn[0]);
                void* moved = (srcVft && srcVft[1])
                    ? reinterpret_cast<FnMove_t>(srcVft[1])(srcFn, dstSlot)
                    : nullptr;
                RefAt<void*>(dstSlot, 0x38U) = moved;
                if (srcVft && srcVft[4]) {
                    reinterpret_cast<FnDelete_t>(srcVft[4])(
                        srcFn, (static_cast<void*>(srcFn) != static_cast<void*>(srcSlot)) ? 1U : 0U);
                }
                RefAt<void*>(srcSlot, 0x38U) = nullptr;
            } else {
                RefAt<void*>(dstSlot, 0x38U) = nullptr;
            }
            if (j < idCount && j < 4ULL) {
                RefAt<std::uint32_t>(base, 0x110U + static_cast<std::size_t>(j - 1) * 4U) =
                    CRefAt<std::uint32_t>(base, 0x110U + static_cast<std::size_t>(j) * 4U);
            }
        }

        --count;
        RefAt<std::uint64_t>(base, 0x00U) = count;
        if (idCount > 0ULL) {
            --idCount;
            RefAt<std::uint64_t>(base, 0x108U) = idCount;
        }
        ++removed;
    }
    return removed;
}

void UpgradeAllyToPlMaster(LocalPlayerContext& ctx, void* pl) {
    auto& entries = ctx.identity.pending_dtors;
    const auto pending = std::find_if(std::begin(entries), std::end(entries), [](const PendingDtorPair& entry) {
        return entry.ctrl.load(std::memory_order_acquire) == nullptr;
    });
    if (pending == std::end(entries)) {
        Logf("[ALLY] PlMaster upgrade aborted: destructor tracking full (slot=%u).", ctx.identity.slot_id);
        ctx.identity.req_despawn.store(true, std::memory_order_release);
        return;
    }
    // 1) Free vanilla cHumanControllerPlSlave created by !isMainPlayer branch
    //    AND surgically remove ONLY its dangling mActionController callback closures
    //    (preserving Entry #0 registered by uCharacterModel::ctor & uHuman::init!).
    void* oldSlave = CRefAt<void*>(pl, kOffUPlayerHmCtrl);
    if (oldSlave) {
        using FnDtor_t = void*(__fastcall*)(void*, std::uint64_t);
        void** slaveVft = CRefAt<void**>(oldSlave, 0);
        if (slaveVft && slaveVft[0]) {
            reinterpret_cast<FnDtor_t>(slaveVft[0])(oldSlave, 1ULL);
        }
        RefAt<void*>(pl, kOffUPlayerHmCtrl)    = nullptr;
        RefAt<void*>(pl, kOffUPlayerHmCtrlDup) = nullptr;
    }
    {
        constexpr std::size_t kCbLists[4] = {
            kOffUPlayerActCbList0, kOffUPlayerActCbList1,
            kOffUPlayerActCbList2, kOffUPlayerActCbList3
        };
        std::size_t totalRemoved = 0U;
        std::size_t totalKept = 0U;
        for (std::size_t off : kCbLists) {
            void* cbList = reinterpret_cast<std::uint8_t*>(pl) + off;
            totalRemoved += RemoveControllerCallbacksFromList(cbList, oldSlave);
            totalKept += static_cast<std::size_t>(CRefAt<std::uint64_t>(cbList, 0x00U));
        }
        Logf("[ALLY] Action callback cleanup: removed=%zu oldSlave closures, preserved=%zu engine Entry#0 closures.",
             totalRemoved, totalKept);
        RefAt<std::uint32_t>(pl, kOffUPlayerSlaveFlags) &= ~0x8002U;
        if (void* statusMgr = CRefAt<void*>(pl, kOffUPlayerStatusMgr)) {
            RefAt<std::uint8_t>(statusMgr, kOffStatusMgrSafiTickFlag) = 1U;
        }
    }

    // 2) Allocate & construct real cHumanControllerPlMaster (0x5F20 bytes)
    void* mem = EngineFn<FnPlMasterAlloc_t>(g_base, kRvaFnPlMasterAlloc)(kSizePlMaster, 0x10U);
    if (!mem) {
        AbortPlMasterUpgrade(ctx, pl, nullptr, "PlMaster alloc failed");
        return;
    }
    void* ctrl = EngineFn<FnPlMasterCtor_t>(g_base, kRvaFnPlMasterCtor)(mem);
    if (!ctrl) {
        FreePlMasterRawMem(mem);
        AbortPlMasterUpgrade(ctx, pl, nullptr, "PlMaster ctor failed");
        return;
    }

    // Validate & prepare cloned vtable BEFORE attaching PlMaster to uPlayer
    void** origVft = CRefAt<void**>(ctrl, 0);
    if (!origVft || !origVft[0]) {
        AbortPlMasterUpgrade(ctx, pl, ctrl, "PlMaster missing orig vtable or dtor slot");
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
                tmpVft[i] = reinterpret_cast<void*>(&Detour_AllyPlMasterUpdate);
                preSlot = i;
            } else if (fnAddr == addrPostMove) {
                tmpVft[i] = reinterpret_cast<void*>(&Detour_AllyPlMasterPostMove);
                postSlot = i;
            } else if (fnAddr == addrEndFrame) {
                tmpVft[i] = reinterpret_cast<void*>(&Detour_AllyPlMasterEndFrame);
                endSlot = i;
            } else if (fnAddr == addrOnActionStart) {
                tmpVft[i] = reinterpret_cast<void*>(&Detour_AllyPlMasterOnActionStart);
                startSlot = i;
            } else if (fnAddr == addrOnActionEnd) {
                tmpVft[i] = reinterpret_cast<void*>(&Detour_AllyPlMasterOnActionEnd);
                stopSlot = i;
            }
        }
        if (preSlot < 0 || postSlot < 0 || endSlot < 0 || startSlot < 0 || stopSlot < 0) {
            AbortPlMasterUpgrade(ctx, pl, ctrl, "PlMaster vtable slot scan incomplete");
            return;
        }
        std::memcpy(g_allyPlMasterVft, tmpVft, sizeof(g_allyPlMasterVft));
        g_orig_plmaster_dtor.store(reinterpret_cast<FnPlMasterDtor_t>(origVft[0]), std::memory_order_release);
        g_allyPlMasterVftReady.store(true, std::memory_order_release);
    }

    EngineFn<FnPlMasterSetPlayer_t>(g_base, kRvaFnPlMasterSetPlayer)(ctrl, pl);
    if (void* wp = CRefAt<void*>(pl, kOffUPlayerCurWeapon); wp && IsUnitLive(wp)) {
        const auto wpType = CRefAt<std::int32_t>(wp, kOffUWeaponType);
        if (wpType == 12 || wpType == 13) {
            void* resource = CRefAt<void*>(pl, 0xE6B0U);
            auto& aimResource = RefAt<void*>(ctrl, 0x4948U);
            if (aimResource != resource) {
                if (resource) EngineFn<FnVoidPtr_t>(g_base, kRvaFnResourceAddRef)(resource);
                if (aimResource) EngineFn<FnVoidPtr_t>(g_base, kRvaFnResourceRelease)(aimResource);
                aimResource = resource;
            }
            RefAt<std::uint64_t>(ctrl, 0x4950U) = 0x7DAU;
            RefAt<std::uint32_t>(ctrl, 0x4958U) = 1U;
        }
    }
    RefAt<void*>(pl, kOffUPlayerHmCtrl)    = ctrl;
    RefAt<void*>(pl, kOffUPlayerHmCtrlDup) = ctrl;

    // Publish ctx.identity.ctrl AFTER g_orig_uplayer_init finished so PlBase::init's transition setup sees it
    ctx.identity.orig_vft.store(origVft, std::memory_order_release);
    ctx.identity.ctrl.store(ctrl, std::memory_order_release);

    // 3) Run PlBase::init, transition filter 0x141196260, native off-screen camera & cPlCameraController init,
    //    mash-out gacha init, zero caches & isolate filter units
    EngineFn<FnPlBaseInit_t>(g_base, kRvaFnPlBaseInit)(ctrl);
    RegisterAllyTransFilter(ctrl);

    void* allyCam = CRefAt<void*>(pl, kOffUPlayerCamera);
    bool camCtrlReady = false;
    if (allyCam && IsUnitLive(allyCam)) {
        if (void* csMgr = EngineFn<FnCUnitRefGetMgr_t>(g_base, kRvaFnCUnitRefGetMgr)()) {
            EngineFn<FnCUnitRefAssign_t>(g_base, kRvaFnCUnitRefAssign)(
                csMgr, allyCam, reinterpret_cast<std::uint8_t*>(ctrl) + kOffPlMasterCamRef);
        }
        EngineFn<FnVoidPtr_t>(g_base, kRvaFnCamInterpInitRes)(
            reinterpret_cast<std::uint8_t*>(allyCam) + kOffUMhCamInterp);
        if (void* wp = CRefAt<void*>(pl, kOffUPlayerCurWeapon); wp && IsUnitLive(wp)) {
            EngineFn<FnCamInterpSetWpTable_t>(g_base, kRvaFnCamInterpSetWpTable)(
                reinterpret_cast<std::uint8_t*>(allyCam) + kOffUMhCamInterp,
                reinterpret_cast<std::uint8_t*>(wp) + kOffWeaponCamSetting);
        }
        std::uint32_t presetIdx = 0U;
        if (CRefAt<char>(pl, kOffUPlayerIsHubMode) != 0) {
            presetIdx = static_cast<std::uint32_t>(static_cast<std::uint8_t>(
                EngineFn<FnPlCamCtrlGetHubIdx_t>(g_base, kRvaFnPlCamCtrlGetHubIdx)(
                    reinterpret_cast<std::uint8_t*>(ctrl) + kOffPlMasterCamCtrl, 0U)));
        }
        EngineFn<FnUMhCamApplyViewPreset_t>(g_base, kRvaFnUMhCamApplyViewPreset)(allyCam, presetIdx);
        EngineFn<FnPlCamCtrlInit_t>(g_base, kRvaFnPlCamCtrlInit)(
            reinterpret_cast<std::uint8_t*>(ctrl) + kOffPlMasterCamCtrl,
            ctrl,
            pl,
            allyCam,
            reinterpret_cast<std::uint8_t*>(ctrl) + kOffPlMasterCmdCtrl);
        camCtrlReady = true;
    }

    EngineFn<FnVoidPtr_t>(g_base, kRvaFnPlMasterInitMashGacha)(reinterpret_cast<std::uint8_t*>(ctrl) + 0x4B30U);

    // Run PlMaster::onChangeWeapon (0x141195FD0 L56-64) post-steps skipped while PlSlave was attached in uPlayer::init.
    if (void* wp = CRefAt<void*>(pl, kOffUPlayerCurWeapon); wp && IsUnitLive(wp)) {
        void** wpVft = CRefAt<void**>(wp, 0);
        if (wpVft && wpVft[0x290U / 8U]) {
            const std::uint8_t hubDisplay = (CRefAt<std::int32_t>(pl, 0x13E70U) == 1) ? 1U : 0U;
            reinterpret_cast<FnWeaponSetHubDisplay_t>(wpVft[0x290U / 8U])(wp, hubDisplay);
        }
    }
    EngineFn<FnUPlayerResetWpSubState_t>(g_base, kRvaFnUPlayerResetWpSubState)(pl, 0U, 0U, 0U);

    RefAt<std::uint64_t>(ctrl, 0x4C98U) = 0ULL;
    RefAt<std::uint64_t>(ctrl, 0x4DE0U) = 0ULL;
    RefAt<std::uint64_t>(ctrl, 0x4E08U) = 0ULL;
    RefAt<std::uint64_t>(ctrl, 0x4E60U) = 0ULL;
    RefAt<std::uint64_t>(ctrl, 0x4EA8U) = 0ULL;
    std::memset(reinterpret_cast<std::uint8_t*>(ctrl) + 0x4EB0U, 0, 0x40U);

    InitAllyPlMasterFilters(ctrl);
    ctx.identity.dummy_parent.store(CRefAt<void*>(ctrl, kOffPlMasterCamCtrl + kOffPlCamCtrlDummyParent),
                                    std::memory_order_release);
    RecordPendingDtor(*pending, pl, ctrl);

    // 4) Enable local-PlMaster flag, synchronous skill rebuild (Focus/Fatalis/etc. live on frame 0),
    //    meal + Fatalis 4pc 200 HP/Stam init, hurtbox & idle action BEFORE publishing kStateActive
    RefAt<std::uint8_t>(ctrl, 0x4A46U) = 1U;
    RefAt<std::uint8_t>(ctrl, 0x4C7BU) = 1U;
    if (!camCtrlReady) {
        RefAt<std::uint32_t>(ctrl, 0x3388U) = 0x66U;
    }
    RefAt<std::uint8_t>(pl, kOffUPlayerRumbleFlag) = 0U;
    EngineFn<FnUHumanSetSpecialFlag_t>(g_base, kRvaFnUHumanSetSpecialFlag)(pl, 0U);
    RebuildAllySkillsSync(pl);
    ApplyAllyMealBuffs(ctx, ReadGlobalPtr(g_base, kRvaGlobalSPlayer), pl);
    SyncAllyHurtbox(pl, ctx.policy.enable_hurtbox.load(std::memory_order_relaxed));

    void* actCtrl = reinterpret_cast<std::uint8_t*>(pl) + kOffUPlayerActionCtrl;
    RefAt<std::uint8_t>(pl, kOffUPlayerActionEnabled) = 1;
    const ActionInfoPod idleAction{1, 0};
    const bool didIdle = EngineFn<FnActionCtrlDoAction_t>(g_base, kRvaFnActionCtrlDoAction)(actCtrl, &idleAction);
    EngineFn<FnTransitionSyncCurrent_t>(g_base, kRvaFnTransitionSyncCurrent)(
        reinterpret_cast<std::uint8_t*>(ctrl) + 0xA00U, actCtrl);

    const bool mirror = IsEffectiveMirrorMode(ctx);
    float ox, oz;
    DefaultNonMirrorOffset(ctx.identity.slot_id, ox, oz);
    if (mirror) {
        ox = ctx.policy.mirror_offset_x.load(std::memory_order_relaxed);
        oz = ctx.policy.mirror_offset_z.load(std::memory_order_relaxed);
    }
    TeleportAllyToHost(pl, ox, oz);

    // Populate ally's private Virtual Pouch (custom loadout pouch or host snapshot) & align initial ranged/slinger state
    {
        MhwAllyLoadoutSpec spec{};
        ctx.inventory.GetLoadoutSpec(spec);
        if ((spec.flags & MHW_ALLY_LOADOUT_FLAG_CUSTOM_POUCH) != 0U && spec.customPouchCount > 0U) {
            ctx.inventory.pouch.LoadCustomItems(spec.customPouch, spec.customPouchCount);
            Logf("[POUCH] Loaded %u custom loadout items into ally virtual pouch.",
                 static_cast<unsigned>(spec.customPouchCount));
        } else {
            ctx.inventory.pouch.SnapshotFromHost(g_base);
        }
    }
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
    if (mirror) {
        if (void* sPl = ReadGlobalPtr(g_base, kRvaGlobalSPlayer)) {
            if (void* mainPl = GetHostMainPlayer(sPl); mainPl && mainPl != pl && IsUnitLive(mainPl)) {
                SyncAllyCombatTargetsFromHost(ctx, pl, mainPl);
            }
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

void TickAllyLifecyclePre(void* sPl) {
    g_players.ForEachAlly([&](LocalPlayerContext& ctx) { TickOneAllyPre(ctx, sPl); });
}

void TickAllyLifecyclePost(void* sPl) {
    g_players.ForEachAlly([&](LocalPlayerContext& ctx) { TickOneAllyPost(ctx, sPl); });
}

void DespawnAllAlliesMainThread(const char* reason) {
    g_focus.ResetToHost();
    RebindAllTrackedHudToHost();
    const bool finalizing = reason && (std::strcmp(reason, "stage_finalize") == 0 ||
                                       std::strcmp(reason, "lobby_finalize") == 0);
    if (finalizing) {
        ClearTrackedHudUnits();
    }
    g_players.ForEachAlly([&](LocalPlayerContext& ctx) {
        if (ctx.IsNonIdle()) DespawnAllyMainThread(ctx, reason);
    });
    if (finalizing) ResetActiveFilterCtrlCache();
}

void RestoreAllAllyVtablesForUnload(bool loaderLockSafe) {
    g_focus.ResetToHost();
    if (!loaderLockSafe && g_hooks_ok.load(std::memory_order_acquire)) SyncViewFocusFilterUnits();
    g_players.ForEachAlly([loaderLockSafe](LocalPlayerContext& ctx) {
        ReleaseAllyCameraCol(ctx, ctx.identity.cam.load(std::memory_order_acquire));
        RestoreAllyVtableForUnload(ctx, loaderLockSafe);
    });
}

} // namespace mhw_ally
