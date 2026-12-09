#pragma once

// ============================================================================
//  Scene Object Interaction (Wingdrake / Slinger / Gather / Carve / Camp / Wedge) & Isolation
// ============================================================================

#include <cstdint>

namespace mhw_ally {

struct AllyFrameInput;

enum AllyInteractKind : std::int32_t {
    kInteractNone          = 0,
    kInteractGather        = 1, // uGm000: slinger stones, dropped pods, herbs, ore, bones, shinies
    kInteractWingdrake     = 2, // uEnemy LifeRideManager (priority 0x0B, msgType 5, Wingdrake IDs only)
    kInteractCarve         = 3, // uEnemy (+0x1DE70) & uEmDetachParts (+0x7640) cEmPopHolder (msgType 2, prio 3/7/8)
    kInteractCampWingdrake = 4, // uGm063 / uGm063_200 camp transport wingdrake (msgType 3, specialType 0xA8)
    kInteractWedgeBeetle   = 5  // uGimmick wedge beetle grapple (msgType 3, specialType 0x24)
};

// Clear per-ally pickup/carve/camp-intro isolation tables (call on despawn / area change).
void ResetAllyInteractState();

// Clear per-ally gathering/slinger & carve quota tables without wiping area-scoped flags
// (safe to call on replay restart so Ally gets a fresh quota for finite nodes).
void ResetAllyInteractQuotas();

// Scan sActBtn::Instance (under mCS) around ally and dispatch best safe target directly
// into ally's PlMaster transition caches + cButtonMessage slots (zero host HUD/gimmick mutation).
// Must be called AFTER Pass 2 cButtonMessage::resetPerFrame (0x14179F4B0), e.g. in EndFrame.
// frameInput may be nullptr (defaults to kInteractPolicyDefault / persistent config).
void TickAllySceneInteract(void* ally, void* ctrl, const AllyFrameInput* frameInput = nullptr);

// Hook helpers called from game_hooks.cpp detours.
// Bool handlers return true if the call was handled/suppressed for ally (caller must NOT call original).
bool HandleAllyGimmickOnMessage(void* gm, void* msg);
bool HandleAllyUGm000OnMessage(void* gm, void* msg);
bool HandleAllyEnemyOnMessage(void* enemy, void* msg);
bool HandleAllyDetachPartsOnMessage(void* part, void* msg);
bool HandleAllyLifeRideRequest(void* enemy, void* player);
bool HandleAllyCancelSlot1(void* btnMsg);
void OnSActBtnUnregister(void* passiveObj);

// Camp Wingdrake (cYokuryuWarp::onEnter 0x140EF6FB0) host gm+0xD10 isolation helpers.
bool BeginAllyYokuryuWarpOnEnter(void* transObj, void*& outGm, std::uint8_t& outSavedD10);
void EndAllyYokuryuWarpOnEnter(void* gm, std::uint8_t savedD10, bool didSwap);

struct AllyYokuryuWarpScope {
    void*        gm      = nullptr;
    std::uint8_t saved   = 0U;
    bool         swapped = false;

    explicit AllyYokuryuWarpScope(void* transObj) {
        swapped = BeginAllyYokuryuWarpOnEnter(transObj, gm, saved);
    }
    ~AllyYokuryuWarpScope() {
        EndAllyYokuryuWarpOnEnter(gm, saved, swapped);
    }

    AllyYokuryuWarpScope(const AllyYokuryuWarpScope&) = delete;
    AllyYokuryuWarpScope& operator=(const AllyYokuryuWarpScope&) = delete;
};

// Farcaster (cActUseItemModoridama::onUpdate 0x1417A8040) fade-wait bypass & camp fast-travel dispatch.
// Called right after original returns origRes; returns updated action-finished boolean.
bool HandleAllyModoridamaUpdate(void* act, bool origRes);

} // namespace mhw_ally
