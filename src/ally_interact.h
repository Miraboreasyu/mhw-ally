#pragma once

// ============================================================================
//  Scene Object Interaction (Wingdrake / Slinger / Gather / Carve / Camp / Wedge) & Isolation
// ============================================================================

#include "engine_1523.h"

#include <cstdint>

namespace mhw_ally {

struct AllyFrameInput;
struct LocalPlayerContext;

enum AllyInteractKind : std::int32_t {
    kInteractNone          = 0,
    kInteractGather        = 1, // uGm000: slinger stones, dropped pods, herbs, ore, bones, shinies
    kInteractWingdrake     = 2, // uEnemy LifeRideManager (priority 0x0B, msgType 5, Wingdrake IDs only)
    kInteractCarve         = 3, // uEnemy (+0x1DE70) & uEmDetachParts (+0x7640) cEmPopHolder (msgType 2, prio 3/7/8)
    kInteractCampWingdrake = 4, // uGm063 / uGm063_200 camp transport wingdrake (msgType 3, specialType 0xA8)
    kInteractWedgeBeetle   = 5  // uAnimal036 wedge beetle grapple (msgType 3)
};

// Clear per-ally pickup/carve/camp-intro isolation tables (call on despawn / area change).
void ResetAllyInteractState(LocalPlayerContext& ctx);

// Clear per-ally gathering/slinger & carve quota tables without wiping area-scoped flags
// (safe to call on replay restart so Ally gets a fresh quota for finite nodes).
void ResetAllyInteractQuotas(LocalPlayerContext& ctx);

void PrepareAllyInteractFrame(LocalPlayerContext& ctx, void* ally, const AllyFrameInput* frameInput);
void CaptureAllyActBtnCandidate(LocalPlayerContext& ctx, void* passiveObj, const float* pos3);
void RunAllySActBtnMove(LocalPlayerContext& ctx, void* sActBtn, FnVoidPtr_t origMove);

// Hook helpers called from game_hooks.cpp detours.
// Bool handlers return true if the call was handled/suppressed for ally (caller must NOT call original).
bool HandleAllyGimmickOnMessage(void* gm, void* msg);
bool HandleAllyWedgeBeetleOnMessage(void* beetle, void* msg, FnUnitOnMessage_t origOnMessage);
bool HandleAllyUGm000OnMessage(void* gm, void* msg);
bool HandleAllyEnemyOnMessage(void* enemy, void* msg);
bool HandleAllyDetachPartsOnMessage(void* part, void* msg);
bool HandleAllyLifeRideRequest(void* enemy, void* player);
bool HandleAllyCancelSlot1(void* btnMsg);
void OnSActBtnUnregister(void* passiveObj);

// Camp Wingdrake (cYokuryuWarp::onEnter 0x140EF6FB0) host gm+0xD10 isolation helpers.
bool BeginAllyYokuryuWarpOnEnter(void* transObj, LocalPlayerContext*& outCtx, void*& outGm, std::uint8_t& outSavedD10);
void EndAllyYokuryuWarpOnEnter(LocalPlayerContext* ctx, void* gm, std::uint8_t savedD10, bool didSwap);

struct AllyYokuryuWarpScope {
    LocalPlayerContext* ctx = nullptr;
    void*        gm      = nullptr;
    std::uint8_t saved   = 0U;
    bool         swapped = false;

    explicit AllyYokuryuWarpScope(void* transObj) {
        swapped = BeginAllyYokuryuWarpOnEnter(transObj, ctx, gm, saved);
    }
    ~AllyYokuryuWarpScope() {
        EndAllyYokuryuWarpOnEnter(ctx, gm, saved, swapped);
    }

    AllyYokuryuWarpScope(const AllyYokuryuWarpScope&) = delete;
    AllyYokuryuWarpScope& operator=(const AllyYokuryuWarpScope&) = delete;
};

// Farcaster (cActUseItemModoridama::onUpdate 0x1417A8040) fade-wait bypass & camp fast-travel dispatch.
// Called right after original returns origRes; returns updated action-finished boolean.
bool HandleAllyModoridamaUpdate(void* act, bool origRes);

} // namespace mhw_ally
