#pragma once

// ============================================================================
//  Scene Object Interaction (Wingdrake / Slinger / Gather / Carve / Camp / Wedge) & Isolation
// ============================================================================

#include "mhw_ally/engine/functions.h"

#include <cstdint>

namespace mhw_ally {

void* ReadNpcServiceUnlockSave(void* userData);

void CommitActorSiegeArea(void* players, std::int32_t area);

struct AllyFrameInput;
struct LocalPlayerContext;

constexpr std::uint32_t kInteractMaskStageGimmick = (1U << 6);

enum AllyInteractKind : std::int32_t {
    kInteractNone          = 0,
    kInteractGather        = 1, // uGm000: slinger stones, dropped pods, herbs, ore, bones, shinies
    kInteractWingdrake     = 2, // uEnemy LifeRideManager (priority 0x0B, msgType 5, Wingdrake IDs only)
    kInteractCarve         = 3, // uEnemy (+0x1DE70) & uEmDetachParts (+0x7640) cEmPopHolder (msgType 2, prio 3/7/8)
    kInteractCampWingdrake = 4, // uGm063 / uGm063_200 camp transport wingdrake (msgType 3, specialType 0xA8)
    kInteractWedgeBeetle   = 5, // uAnimal036 wedge beetle grapple (msgType 3)
    kInteractStageGimmick  = 6
};

// Clear per-ally pickup/carve/camp-intro isolation tables (call on despawn / area change).
void ResetAllyInteractState(LocalPlayerContext& ctx);

// Clear per-ally gathering/slinger & carve quota tables without wiping area-scoped flags
// (safe to call on replay restart so Ally gets a fresh quota for finite nodes).
void ResetAllyInteractQuotas(LocalPlayerContext& ctx);

void ObserveInteractionActions(LocalPlayerContext& ctx, void* ally);
void QueueInteraction(void* registry, void* passive, const float* position);
void MoveInteractionSlots(void* registry, FnVoidPtr_t move, FnSActBtnPushCand_t push);
void CheckInteractionPassive(void* passive, FnVoidPtr_t original);
void ResetInteractionRegistry(void* registry, FnVoidPtr_t original);
using RegisterInteractionFn = std::uint32_t(__fastcall*)(void*, std::uint32_t, std::uint32_t, void*);
std::uint32_t RegisterInteraction(void* registry, std::uint32_t priority, std::uint32_t slot,
                                  void* owner, RegisterInteractionFn original);

// Hook helpers called from game_hooks.cpp detours.
// Bool handlers return true if the call was handled/suppressed for ally (caller must NOT call original).
bool HandleAllyGimmickOnMessage(void* gm, void* msg, LocalPlayerContext*& sender, std::uint32_t& msgId);
void RunWedgeMessage(void* beetle, void* message, FnUnitOnMessage_t original);
std::int32_t EvaluateWedgeScore(void* beetle);
void UpdateWedgeCollider(void* beetle, FnVoidPtr_t original);
std::uint8_t RequestGimmickBroadcast(void* players, void* player);
void DeliverGimmickBroadcasts(void* gimmicks, FnVoidPtr_t original);
void ClearInteractionStage();
void RunGatherMessage(void* gimmick, void* message, FnUnitOnMessage_t original);
void InitializeScenePick(const void* pick);
void PopulateScenePick(void* pick, void* lottery, FnUnitOnMessage_t original);
std::uint32_t RollSceneLoot(void* nativeSeed);
void RunCarveMessage(void* unit, void* message, FnUnitOnMessage_t original);
const void* PeekActorPick(void* native);
void* DequeueScenePick(void* native, void* output);
void CommitActorCarve(void* holder);
std::uint8_t CanActorCarve(void* holder, std::uint32_t variant, FnEmPopHolderCanCarve_t original);
void RetireCarveResource(void* enemy, void* unit, FnUnitOnMessage_t original);
void DisableGatherResource(void* gimmick, std::uintptr_t target);
void RunActorInteraction(void* action, FnVoidPtr_t original);
std::uint8_t CanRegisterHouseBed(void* players, void* player);
void RegisterActorPassives(void* controller, FnVoidPtr_t original);
void RunBatteryUpdate(void* battery, FnVoidPtr_t original);
extern "C" void StoreBatteryYaw();
extern "C" void StoreBatteryPitch();
void RunOverlapGimmick(void* gimmick, void* message, FnUnitOnMessage_t original);
void RunLifeRideRequest(void* enemy, void* player, FnUEnemyLifeRideReq_t original);
void AssignLifeRideOccupant(void* manager, void* player, FnUEnemyLifeRideReq_t original);
void UpdateLifeRideOccupancy(void* manager, FnVoidPtr_t original);
void* ResolveCampSelectionOperand();
void RunTimelineInteraction(void* receiver, void* command, FnUnitOnMessage_t original);
void SendLifeRidePacket(void* network, void* packet, std::uint32_t session);
void CancelInteraction(void* buttonMessage, FnVoidPtr_t original);
void UnregisterInteraction(void* registry, void* passive, FnSActBtnUnregister_t original);

void RunYokuryuWarp(void* transition, FnVoidPtr_t original);
extern "C" void GatherRequestRbx();
extern "C" void GatherFlagsRsi();
extern "C" void GatherFlagsReadEcx();
extern "C" void GatherFlagsReadEax();
extern "C" void GatherStoreEcxRbx();
extern "C" void GatherStoreEcxRsi();
extern "C" void GatherStoreR13Rsi();
extern "C" void GatherStoreEaxRsi();
extern "C" void CompareGm063Intro();
extern "C" void WriteGm063Intro();

std::uint8_t RunFarcasterAction(void* action, FnModoridamaUpdate_t original);
std::uint8_t CanCompleteFarcaster(void* players, void* player);

} // namespace mhw_ally
