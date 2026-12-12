#pragma once

#include "mhw_ally/engine/functions.h"

namespace mhw_ally {

struct LocalPlayerContext;

using MonsterNoticeFn = void(__fastcall*)(void*, void*, std::uint8_t, std::uint8_t);

std::uint8_t SetTargetCombatState(void* ai, void* player, std::int32_t state,
                                  FnUAiEmSetTargetCombatState_t original);
void BroadcastCombatState(void* ai, std::int32_t state, FnUAiEmCombatState_t original);
void NotifyAlertState(void* ai, std::int32_t state, FnUAiEmCombatState_t original);
void ConsumePendingCombatState(void* ai);
void MigrateCombatMemberSlot(std::int32_t oldIdx, std::int32_t newIdx);
void ForgetCombatAI(void* ai);
void ClearPendingCombatStates();
std::uint8_t RunQuestTimeAction(void* action, FnUPlayerU8_t original);
std::uint8_t RecordQuestTimeForActor(void* players, void* player);
void SendCombatStatePacket(void* network, void* packet, std::uint32_t session);

void MonsterNotice(void* enemy, void* source, std::uint8_t kind, std::uint8_t mask,
                   MonsterNoticeFn original);
void WideRangeParamsAndLocalDelivery(void* caster, std::uint32_t item, float* radius, float* multiplier);
void RunNativeWideRangeDelivery(void* ctrl, LocalPlayerContext* caster, FnVoidPtr_t original);
std::uint8_t DeliverNativeWideRangeItem(void* player, std::uint32_t item, std::int32_t member,
                                       float multiplier, std::uint8_t* payload);
void DeliverLocalHornSongs(void* hornWp, const std::int32_t (&songs)[3]);
void CatEntrust(void* ctrl, FnVoidPtr_t original);

void* ResolveQuestExitReceiver(void* nativeReceiver);
void DispatchQuestExit(void* nativeReceiver, void* message);
bool IsDispatchingQuestExit();

} // namespace mhw_ally
