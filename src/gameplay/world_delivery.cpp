#include "mhw_ally/gameplay/world_delivery.h"
#include "mhw_ally/presentation/ally_presentation.h"

#include "mhw_ally/gameplay/ally_lifecycle.h"
#include "mhw_ally/core/ally_state.h"
#include "mhw_ally/hooks/game_hooks.h"
#include "mhw_ally/core/player_context.h"
#include "mhw_ally/engine/functions.h"
#include "mhw_ally/engine/globals.h"
#include "mhw_ally/engine/hooks/hud_ui_rvas.h"
#include "mhw_ally/engine/hooks/interact_world_rvas.h"
#include "mhw_ally/engine/hooks/player_combat_rvas.h"
#include "mhw_ally/engine/memory.h"
#include "mhw_ally/engine/offsets.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstring>
#include <mutex>
#include <unordered_map>
#include <utility>
#include <vector>

namespace mhw_ally {
namespace {

constexpr std::uint32_t kCurrentSession = 0x80U;
constexpr std::size_t kPlayerArea = 0x7890U;

struct Participant {
    LocalPlayerContext* ctx = nullptr;
    void* player = nullptr;
    void* ctrl = nullptr;
    std::uint64_t generation = 0;

    bool IsLive() const {
        return ctx && player &&
            ctx->identity.generation.load(std::memory_order_acquire) == generation &&
            ctx->identity.player.load(std::memory_order_acquire) == player &&
            ctx->identity.ctrl.load(std::memory_order_acquire) == ctrl &&
            ctx->IsActive() && IsUnitLive(player);
    }
};

using Participants = std::array<Participant, kMaxLocalPlayers>;

struct WideRangeDelivery {
    PlayerContextRef caster;
    std::uint32_t item = 0;
    std::int32_t member = -1;
    Participants recipients{};
};

std::mutex g_wide_range_mutex;
std::array<WideRangeDelivery, kMaxLocalPlayers> g_wide_range_deliveries;
thread_local const WideRangeDelivery* g_native_wide_range = nullptr;

Participants CaptureParticipants() {
    Participants result{};
    for (std::uint32_t slot = 0; slot < result.size(); ++slot) {
        auto& ctx = g_players.Slot(slot);
        const auto generation = ctx.identity.generation.load(std::memory_order_acquire);
        Participant entry{&ctx, ctx.identity.player.load(std::memory_order_acquire),
                          ctx.identity.ctrl.load(std::memory_order_acquire), generation};
        if (!entry.IsLive()) continue;
        bool duplicate = false;
        for (std::uint32_t other = 0; other < slot; ++other) {
            if (result[other].player == entry.player) duplicate = true;
        }
        if (!duplicate) result[slot] = entry;
    }
    return result;
}

bool IsOnline(std::uint32_t session) {
    void* network = ReadGlobalPtr(g_base, kRvaGlobalSMhNetwork);
    return network && EngineFn<FnSMhNetworkIsOnline_t>(g_base, kRvaFnSMhNetworkIsOnline)(network, session);
}

std::int32_t SessionIndex(void* player, std::uint32_t session) {
    return EngineFn<FnUPlayerGetIndexInSession_t>(g_base, kRvaFnUPlayerGetIndexInSession)(player, session);
}

void* LocalPlayerAt(std::int32_t index, std::uint32_t session) {
    using GetLocalPlayer = void*(__fastcall*)(void*, std::int32_t, std::uint32_t);
    void* manager = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
    return manager && index >= 0
        ? EngineFn<GetLocalPlayer>(g_base, kRvaFnSPlayerGetLocalPlayerAt)(manager, index, session)
        : nullptr;
}

std::int32_t CombatIndex(const Participant& target) {
    const auto index = SessionIndex(target.player, kCurrentSession);
    if (index < 0 || index >= kCombatMemberCount || LocalPlayerAt(index, kCurrentSession) != target.player) {
        return -1;
    }
    return index;
}

// The map's address entry is the current incarnation. Every read, write and
// post-callback clear is checked against the incarnation captured by that event.
struct CombatAIKey {
    void* address;
    std::uint64_t generation;
};

struct PendingState {
    std::uint64_t playerGen = 0;
    std::int32_t state = 0;
};

struct CombatAIState {
    std::uint64_t generation = 0;
    std::array<PendingState, kMaxLocalPlayers> pendingState{};
    bool consuming = false;
};

std::mutex g_combat_mutex;
std::unordered_map<void*, CombatAIState> g_combat_ai;
std::uint64_t g_ai_generation = 0;

CombatAIKey TrackCombatAI(void* ai) {
    std::lock_guard<std::mutex> lock(g_combat_mutex);
    auto [entry, inserted] = g_combat_ai.try_emplace(ai);
    if (inserted) entry->second.generation = ++g_ai_generation;
    return {ai, entry->second.generation};
}

// Caller holds g_combat_mutex.
CombatAIState* FindCombatAI(CombatAIKey key) {
    const auto entry = g_combat_ai.find(key.address);
    return entry != g_combat_ai.end() && entry->second.generation == key.generation ? &entry->second : nullptr;
}

bool HasTargetRecord(void* player, const void* ai) {
    using TargetRecordFn = const void*(__fastcall*)(void*, std::uint32_t);
    const auto recordAt = EngineFn<TargetRecordFn>(g_base, kRvaFnUPlayerTargetedEmAt);
    const auto count = CRefAt<std::uint32_t>(player, kOffUPlayerTargetedEmCount);
    for (std::uint32_t i = 0; i < count; ++i) {
        if (CRefAt<const void*>(recordAt(player, i), 0x08U) == ai && IsUnitLive(ai)) return true;
    }
    return false;
}

enum class CombatProducer { SetTarget, MissingRecord };

void UpdateOnlineCombatGauge(void* ai, void* manager, std::int32_t index, std::int32_t state) {
    if (!IsOnline(0U)) return;
    using LocalMemberFn = std::int32_t(__fastcall*)(void*, std::uint32_t);
    void* network = ReadGlobalPtr(g_base, kRvaGlobalSMhNetwork);
    const auto localMember = EngineFn<LocalMemberFn>(g_base, kRvaFnSMhNetworkLocalMember)(network, 0U);
    if (localMember == CRefAt<std::int32_t>(ai, 0x1D6B4U)) return;

    if (state == 1 || state == 2 || state == 7) {
        using AddAggroFn = void(__fastcall*)(void*, std::int32_t, float);
        const auto boost = CRefAt<float>(reinterpret_cast<const void*>(g_base), kRvaDataCombatRemoteAggro);
        EngineFn<AddAggroFn>(g_base, kRvaFnCombatMgrAddAggro)(manager, index, boost);
        EngineFn<FnCombatMgrIdxVoid_t>(g_base, kRvaFnCombatMgrRearm)(manager, index);
    } else {
        EngineFn<FnCombatMgrIdxVoid_t>(g_base, kRvaFnCombatMgrResetRemoteAggro)(manager, index);
        const auto offset = kOffCombatMgrTargetList + static_cast<std::size_t>(index) * kStrideCombatTarget;
        RefAt<std::uint8_t>(manager, offset + 0x10U) = 0;
    }
}

std::uint8_t UpdateCombatState(const Participant& target, CombatAIKey key, void* parent,
                               std::int32_t state, CombatProducer producer) {
    const auto index = CombatIndex(target);
    if (index < 0) return 0U;
    const bool found = HasTargetRecord(target.player, key.address);
    if (found && producer == CombatProducer::MissingRecord) return 0U;
    if (!target.IsLive()) return 0U;

    auto* manager = static_cast<std::uint8_t*>(parent) + kOffUEnemyCombatMgr;
    {
        std::lock_guard<std::mutex> lock(g_combat_mutex);
        auto* ai = FindCombatAI(key);
        if (!ai) return 0U;
        const auto offset = kOffCombatMgrTargetList + static_cast<std::size_t>(index) * kStrideCombatTarget;
        auto& lastState = RefAt<std::int32_t>(manager, offset + kOffCombatTargetState);
        if (found && lastState == state) return 0U;
        lastState = state;
        // The setter queues 3 and 6 only for an existing record. Alert's
        // missing-record branch stores the raw state unconditionally.
        if (producer == CombatProducer::MissingRecord || found || (state != 3 && state != 6)) {
            ai->pendingState[target.ctx->identity.slot_id] = {target.generation, state};
        }
    }
    if (producer == CombatProducer::SetTarget) UpdateOnlineCombatGauge(key.address, manager, index, state);
    return 1U;
}

void* CombatParent(void* ai) {
    return EngineFn<FnUAiEmGetParent_t>(g_base, kRvaFnUAiEmGetParent)(ai);
}

void DispatchPlayerMessage(void* player, void* message, LocalPlayerContext* ctx) {
    SimContextScope scope(ctx);
    MessageContextScope receiver(ctx);
    const auto vft = CRefAt<void* const*>(player, 0U);
    using ReceiverFn = void(__fastcall*)(void*, void*);
    reinterpret_cast<ReceiverFn>(vft[0xA0U / sizeof(void*)])(player, message);
}

void DispatchCombatState(void* player, LocalPlayerContext* ctx, void* ai, std::int32_t state) {
    struct {
        const void* vft;
        void* sender;
        void* target;
        std::int32_t state;
    } message{reinterpret_cast<void*>(g_base + kRvaVftMsgCombatState16), ai, ai, state};
    static_assert(sizeof(message) == 0x20U && offsetof(decltype(message), state) == 0x18U);
    DispatchPlayerMessage(player, &message, ctx);
    if (ctx) ctx->telemetry.combat_states_received.fetch_add(1, std::memory_order_relaxed);
}

float SquaredDistance(const void* a, const void* b) {
    const auto& first = CRefAt<float[4]>(a, kOffUPlayerPos);
    const auto& second = CRefAt<float[4]>(b, kOffUPlayerPos);
    const float x = first[0] - second[0];
    const float y = first[1] - second[1];
    const float z = first[2] - second[2];
    return x * x + y * y + z * z;
}

bool IsSupportRecipient(const Participant& target, void* caster) {
    if (!target.IsLive() || target.player == caster) return false;
    return !EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUPlayerIsRiding)(target.player) &&
           !EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUPlayerIsDead)(target.player);
}

struct QuestExitDispatch {
    struct Receipt {
        void* player = nullptr;
        std::uint64_t generation = 0;
    };

    QuestExitDispatch* previous;
    void* quest;
    std::uint32_t generalState;
    std::uint32_t phase;
    std::uint32_t result;
    std::array<Receipt, kMaxLocalPlayers> delivered{};

    void Deliver(void* player, void* message, LocalPlayerContext* ctx, std::uint64_t generation) {
        if (ctx) {
            auto& receipt = delivered[ctx->identity.slot_id];
            if (receipt.player == player && receipt.generation == generation) return;
            receipt = {player, generation};
        }
        DispatchPlayerMessage(player, message, ctx);
    }
};

thread_local QuestExitDispatch* g_quest_exit = nullptr;

} // namespace

std::uint8_t SetTargetCombatState(void* ai, void* player, std::int32_t state,
                                  FnUAiEmSetTargetCombatState_t original) {
    if (!player) return 0U;
    auto* ctx = g_players.FindByPlayer(player);
    if (g_shutting_down.load(std::memory_order_acquire) || !ctx || !ctx->IsActive() ||
        (ctx->IsHost() && ctx->identity.player.load(std::memory_order_acquire) != player)) {
        return original(ai, player, state);
    }
    const Participant target{ctx, player, ctx->identity.ctrl.load(std::memory_order_acquire),
                             ctx->identity.generation.load(std::memory_order_acquire)};
    if (!target.IsLive()) return 0U;
    void* parent = CombatParent(ai);
    return parent ? UpdateCombatState(target, TrackCombatAI(ai), parent, state, CombatProducer::SetTarget) : 0U;
}

void BroadcastCombatState(void* ai, std::int32_t state, FnUAiEmCombatState_t original) {
    if (g_shutting_down.load(std::memory_order_acquire) || IsOnline(0U)) {
        original(ai, state);
        return;
    }
    const auto participants = CaptureParticipants();
    const auto setter = EngineFn<FnUAiEmSetTargetCombatState_t>(g_base, kRvaHookUAiEmSetTargetCombatState);
    if (!participants[kHostSlotId].player) {
        if (void* host = GetHostMainPlayer(ReadGlobalPtr(g_base, kRvaGlobalSPlayer))) setter(ai, host, state);
    }
    for (const auto& target : participants) {
        if (target.IsLive()) setter(ai, target.player, state);
    }
}

void NotifyAlertState(void* ai, std::int32_t state, FnUAiEmCombatState_t original) {
    if (g_shutting_down.load(std::memory_order_acquire)) {
        original(ai, state);
        return;
    }
    const auto participants = CaptureParticipants();
    if (!participants[kHostSlotId].player) {
        HostSimContextScope host;
        original(ai, state);
    }
    void* parent = CombatParent(ai);
    if (!parent) return;
    const auto key = TrackCombatAI(ai);
    for (const auto& target : participants) {
        if (target.IsLive()) UpdateCombatState(target, key, parent, state, CombatProducer::MissingRecord);
    }
}

void ForgetCombatAI(void* ai) {
    std::lock_guard<std::mutex> lock(g_combat_mutex);
    g_combat_ai.erase(ai);
}

void ClearPendingCombatStates() {
    std::lock_guard<std::mutex> lock(g_combat_mutex);
    g_combat_ai.clear();
}

void MigrateCombatMemberSlot(std::int32_t oldIdx, std::int32_t newIdx) {
    if (oldIdx < 0 || oldIdx >= 4 || oldIdx == newIdx || !g_base) return;
    std::vector<void*> liveAi;
    {
        std::lock_guard<std::mutex> lock(g_combat_mutex);
        liveAi.reserve(g_combat_ai.size());
        for (const auto& kv : g_combat_ai) {
            if (IsUnitLive(kv.first)) liveAi.push_back(kv.first);
        }
    }
    for (void* ai : liveAi) {
        void* enemy = CombatParent(ai);
        if (!IsUnitLive(enemy)) continue;
        auto* cm = static_cast<std::uint8_t*>(enemy) + kOffUEnemyCombatMgr;
        auto* oldSlot = cm + kOffCombatMgrTargetList + static_cast<std::size_t>(oldIdx) * kStrideCombatTarget;
        if (newIdx >= 0 && newIdx < 4) {
            auto* newSlot = cm + kOffCombatMgrTargetList + static_cast<std::size_t>(newIdx) * kStrideCombatTarget;
            std::memcpy(newSlot + 0x08U, oldSlot + 0x08U, kStrideCombatTarget - 0x08U);
        }
        std::memset(oldSlot + 0x08U, 0, kStrideCombatTarget - 0x08U);

        auto& activeBits = RefAt<std::uint32_t>(cm, 0x354U);
        const std::uint32_t oldBit32 = 1U << static_cast<std::uint32_t>(oldIdx);
        const bool hadActiveBit = (activeBits & oldBit32) != 0U;
        activeBits &= ~oldBit32;
        if (hadActiveBit && newIdx >= 0 && newIdx < 4) {
            activeBits |= (1U << static_cast<std::uint32_t>(newIdx));
        }

        if (CRefAt<std::uintptr_t>(enemy, 0U) == g_base + kRvaVftUEm043) {
            const auto oldBit8 = static_cast<std::uint8_t>(1U << static_cast<std::uint32_t>(oldIdx));
            for (const std::size_t maskOff : {std::size_t{0x20C70U}, std::size_t{0x20C71U}, std::size_t{0x20C72U}}) {
                auto& mask = RefAt<std::uint8_t>(enemy, maskOff);
                const bool wasSet = (mask & oldBit8) != 0U;
                mask = static_cast<std::uint8_t>(mask & ~oldBit8);
                if (wasSet && newIdx >= 0 && newIdx < 4) {
                    mask = static_cast<std::uint8_t>(mask | static_cast<std::uint8_t>(1U << static_cast<std::uint32_t>(newIdx)));
                }
            }
        }
    }
}

void ConsumePendingCombatState(void* address) {
    EngineFn<FnVoidPtr_t>(g_base, kRvaFnUAiEmCombatPrework)(address);
    CombatAIKey key{address, 0};
    {
        std::lock_guard<std::mutex> lock(g_combat_mutex);
        auto entry = g_combat_ai.find(address);
        if (entry == g_combat_ai.end() && g_players.AnyNonIdleAlly()) {
            auto [inserted, _] = g_combat_ai.try_emplace(address);
            inserted->second.generation = ++g_ai_generation;
            entry = inserted;
        }
        if (entry != g_combat_ai.end()) {
            if (entry->second.consuming) return;
            entry->second.consuming = true;
            key.generation = entry->second.generation;
        }
    }

    // Native fallback also covers work queued before installation and native online events.
    auto& nativeState = RefAt<std::int32_t>(address, kOffUAiEmPendingCombatState);
    if (nativeState != 0) {
        if (void* player = GetHostMainPlayer(ReadGlobalPtr(g_base, kRvaGlobalSPlayer))) {
            DispatchCombatState(player, g_players.FindByPlayer(player), address, nativeState);
        }
        std::lock_guard<std::mutex> lock(g_combat_mutex);
        if (key.generation != 0 && !FindCombatAI(key)) return;
        nativeState = 0;
    }
    if (key.generation == 0) return;

    const auto participants = CaptureParticipants();
    for (std::size_t slot = 0; slot < participants.size(); ++slot) {
        const auto& target = participants[slot];
        PendingState pending;
        {
            std::lock_guard<std::mutex> lock(g_combat_mutex);
            auto* ai = FindCombatAI(key);
            if (!ai) return;
            auto& cell = ai->pendingState[slot];
            if (!target.player || cell.playerGen != target.generation) cell = {};
            pending = cell;
        }
        if (pending.state == 0) continue;
        if (target.IsLive()) DispatchCombatState(target.player, target.ctx, address, pending.state);
        {
            std::lock_guard<std::mutex> lock(g_combat_mutex);
            auto* ai = FindCombatAI(key);
            if (!ai) return;
            auto& cell = ai->pendingState[slot];
            if (cell.playerGen == pending.playerGen) cell = {};
        }
    }
    std::lock_guard<std::mutex> lock(g_combat_mutex);
    if (auto* ai = FindCombatAI(key)) ai->consuming = false;
}

std::uint8_t RunQuestTimeAction(void* action, FnUPlayerU8_t original) {
    const auto* player = CRefAt<void*>(action, 0x28U);
    auto* actor = IsUnitLive(player) ? g_players.FindByPlayer(player) : nullptr;
    SimContextScope scope(actor);
    if (!actor || !actor->HasWorldAuthority()) return original(action);

    // The native world append updates the index and payload together.
    static std::recursive_mutex records;
    std::lock_guard<std::recursive_mutex> lock(records);
    return original(action);
}

std::uint8_t RecordQuestTimeForActor(void* players, void* player) {
    auto* actor = CurrentSimContext();
    if (!actor || actor->HasWorldAuthority() || actor->identity.player.load(std::memory_order_acquire) != player) {
        return IsHostMainPlayer(players, player) ? 1U : 0U;
    }
    if (auto* user = ReadGlobalPtr(g_base, kRvaGlobalSUserData)) {
        if (void* save = EngineFn<void*(__fastcall*)(void*)>(g_base, kRvaFnSUserDataGetSave)(user)) {
            EngineFn<FnVoidPtrU32_t>(g_base, kRvaHookSaveUnlockGuildCardBit)(save, 0x2CU);
        }
    }
    RecordLedRequest(ReadGlobalPtr(g_base, kRvaGlobalSLed), 0x27U, 0U, false);
    return 0U;
}

void SendCombatStatePacket(void* network, void* packet, std::uint32_t session) {
    const auto index = CRefAt<std::uint8_t>(packet, 0x20U);
    const auto* owner = g_players.FindByPlayer(LocalPlayerAt(index, kCurrentSession));
    if (owner && !owner->HasNetworkAuthority()) return;
    using SendFn = void(__fastcall*)(void*, void*, std::uint32_t);
    EngineFn<SendFn>(g_base, kRvaFnSendCombatStatePacket)(network, packet, session);
}

void MonsterNotice(void* enemy, void* source, std::uint8_t kind, std::uint8_t mask,
                   MonsterNoticeFn original) {
    if (!source) return;
    if (g_shutting_down.load(std::memory_order_acquire) || IsOnline(0U)) {
        original(enemy, source, kind, mask);
        return;
    }
    const auto recipients = CaptureParticipants();
    if (std::none_of(recipients.begin(), recipients.end(), [](const Participant& p) { return p.player; })) {
        original(enemy, source, kind, mask);
        return;
    }
    constexpr std::int32_t notices[] = {0xFF, 0x100, 0x101, 0x102, 0x103, 0x105, 0x107, 0x108, 0x109};
    if (kind == 0U || kind > std::size(notices)) return;

    const auto sourceIndex = SessionIndex(source, 0U);
    auto* sourceCtx = g_players.FindByPlayer(source);
    void* indexedSource = LocalPlayerAt(sourceIndex, 0U);
    if (sourceCtx && indexedSource != source) {
        indexedSource = LocalPlayerAt(SessionIndex(source, kCurrentSession), kCurrentSession);
        if (indexedSource != source) indexedSource = nullptr;
    }
    std::array<bool, kMaxLocalPlayers> accepted{};
    for (std::size_t slot = 0; slot < recipients.size(); ++slot) {
        const auto& target = recipients[slot];
        if (!target.IsLive()) continue;
        const auto index = SessionIndex(target.player, 0U);
        const bool same = sourceIndex >= 0 && index >= 0 ? sourceIndex == index
            : sourceCtx ? source == target.player : sourceIndex == index;
        if ((mask & 1U) == 0U && same == ((mask & 2U) != 0U)) continue;
        if ((mask & 4U) != 0U) {
            if (!indexedSource) continue;
            const auto area = CRefAt<std::int32_t>(indexedSource, kPlayerArea);
            if ((area == -1 || area != CRefAt<std::int32_t>(target.player, kPlayerArea)) &&
                SquaredDistance(indexedSource, target.player) >= 4000000.0f) continue;
        }
        accepted[slot] = true;
    }
    if ((mask & 8U) != 0U) {
        using NoticeGate = std::uint8_t(__fastcall*)(void*, std::uint32_t);
        void* manager = ReadGlobalPtr(g_base, kRvaGlobalMonsterNoticeGate);
        if (!EngineFn<NoticeGate>(g_base, kRvaFnMonsterNoticeGate)(manager, 1U)) return;
    }
    const auto notify = EngineFn<FnSMhGuiNotify_t>(g_base, kRvaHookSMhGuiNotify);
    if (void* gui = ReadGlobalPtr(g_base, kRvaGlobalSMhGui)) {
        for (std::size_t slot = 0; slot < recipients.size(); ++slot) {
            const auto& target = recipients[slot];
            if (!accepted[slot] || !target.IsLive()) continue;
            SimContextScope scope(target.ctx);
            MessageContextScope owner(target.ctx, sourceCtx);
            notify(gui, notices[kind - 1U], 0U);
        }
    }
}

void WideRangeParamsAndLocalDelivery(void* caster, std::uint32_t item, float* radius, float* multiplier) {
    EngineFn<FnWideRangeGetParam_t>(g_base, kRvaFnWideRangeGetParam)(caster, item, radius, multiplier);
    auto* casterCtx = g_players.FindByPlayer(caster);
    if (!casterCtx || !casterCtx->IsActive() || g_shutting_down.load(std::memory_order_acquire)) return;
    const auto recipients = CaptureParticipants();
    const auto casterIndex = SessionIndex(caster, kCurrentSession);
    const std::int32_t healSlot = (casterIndex >= 0 && casterIndex < 4)
        ? casterIndex
        : static_cast<std::int32_t>(casterCtx->identity.slot_id & 3U);
    WideRangeDelivery delivery{PlayerContextRef(casterCtx), item, casterIndex, {}};
    const auto casterArea = CRefAt<std::int32_t>(caster, kPlayerArea);
    const float rangeSquared = *radius * *radius;
    std::uint32_t received = 0;
    for (const auto& target : recipients) {
        if (!IsSupportRecipient(target, caster)) continue;
        const auto flag = EngineFn<FnWideRangeCheckFlag_t>(g_base, kRvaFnWideRangeCheckFlag)(
            caster, target.player, 0x7EU);
        const auto area = CRefAt<std::int32_t>(target.player, kPlayerArea);
        if (!EngineFn<FnWideRangeCheckArea_t>(g_base, kRvaFnWideRangeCheckArea)(casterArea, area, flag) ||
            SquaredDistance(caster, target.player) > rangeSquared) continue;
        if (!target.IsLive()) continue;
        SimContextScope scope(target.ctx);
        MessageContextScope receiver(target.ctx, casterCtx);
        EngineFn<FnUPlayerUseHealingItem_t>(g_base, kRvaFnUPlayerUseHealingItem)(
            target.player, item, healSlot, *multiplier, nullptr);
        delivery.recipients[target.ctx->identity.slot_id] = target;
        auto* counted = casterCtx->IsHost() ? target.ctx : casterCtx;
        counted->telemetry.wide_range_heals.fetch_add(1, std::memory_order_relaxed);
        ++received;
    }
    {
        std::lock_guard<std::mutex> lock(g_wide_range_mutex);
        if (delivery.caster.Get() == casterCtx) g_wide_range_deliveries[casterCtx->identity.slot_id] = delivery;
    }
    if (received != 0U && casterIndex >= 0) {
        SimContextScope scope(casterCtx);
        SourceContextScope source(casterCtx);
        void* quest = ReadGlobalPtr(g_base, kRvaGlobalSQuest);
        using CreditFn = void(__fastcall*)(void*, std::int32_t);
        const auto credit = EngineFn<CreditFn>(g_base, kRvaHookSQuestIncStatByIdx);
        if (quest) credit(quest, casterIndex);
    }
}

void RunNativeWideRangeDelivery(void* ctrl, LocalPlayerContext* caster, FnVoidPtr_t original) {
    // Propagate offline Wide-Range gradual-heal roll/hit cancel (uPlayer+0x8948 bit 15 rising edge),
    // which PlMaster::postMove (0x14119A55B) otherwise skips when isOnlineSession(0) == 0.
    if (caster && ctrl && CRefAt<std::uint8_t>(ctrl, 0x4FC0U) == 0U) {
        void* casterPl = CRefAt<void*>(ctrl, kOffPlMasterPlayerPtr);
        if (casterPl && IsUnitLive(casterPl) &&
            (CRefAt<std::uint32_t>(casterPl, 0x8948U) & 0x8000U) != 0U &&
            (CRefAt<std::uint32_t>(casterPl, 0x89A8U) & 0x8000U) == 0U) {
            SimContextScope skillScope(caster);
            if (EngineFn<FnUPlayerGetSkillParamI32_t>(g_base, kRvaFnUPlayerGetSkillParamI32)(
                    casterPl, kSkillIdWideRange, 0U, 0U) > 0) {
                RefAt<std::uint8_t>(ctrl, 0x4FC0U) = 1U;
            }
        }
    }

    WideRangeDelivery delivery;
    if (caster && CRefAt<std::uint32_t>(ctrl, kOffPlMasterPendingWideRangeItem) != 0U) {
        std::lock_guard<std::mutex> lock(g_wide_range_mutex);
        delivery = std::exchange(g_wide_range_deliveries[caster->identity.slot_id], {});
    }
    const auto* previous = std::exchange(g_native_wide_range, &delivery);
    SimContextScope scope(caster);
    SourceContextScope source(caster, caster && !CurrentSourceContext());
    original(ctrl);
    g_native_wide_range = previous;
}

std::uint8_t DeliverNativeWideRangeItem(void* player, std::uint32_t item, std::int32_t member,
                                       float multiplier, std::uint8_t* payload) {
    auto* caster = CurrentSimContext();
    auto* recipient = g_players.FindByPlayer(player);
    if (caster && recipient && g_native_wide_range && g_native_wide_range->caster.Get() == caster &&
        g_native_wide_range->item == item && g_native_wide_range->member == member) {
        const auto& delivery = g_native_wide_range->recipients[recipient->identity.slot_id];
        if (delivery.player == player && delivery.IsLive()) return 0U;
    }
    const std::int32_t healSlot = (member >= 0 && member < 4)
        ? member
        : (caster ? static_cast<std::int32_t>(caster->identity.slot_id & 3U) : (member & 3));
    SimContextScope scope(recipient);
    MessageContextScope message(recipient, caster);
    return EngineFn<FnUPlayerUseHealingItem_t>(g_base, kRvaFnUPlayerUseHealingItem)(
        player, item, healSlot, multiplier, payload);
}

void DeliverLocalHornSongs(void* hornWp, const std::int32_t (&songs)[3]) {
    if (!hornWp || !IsUnitLive(hornWp) || g_shutting_down.load(std::memory_order_acquire)) return;
    void* caster = CRefAt<void*>(hornWp, kOffWeaponOwnerPtr);
    auto* casterCtx = g_players.FindByPlayer(caster);
    if (!casterCtx || !casterCtx->IsActive() || !IsUnitLive(caster)) return;

    bool hasBroadcastSong = false;
    for (const std::int32_t songId : songs) {
        if (songId <= 0 || songId == 0x29 || static_cast<std::uint32_t>(songId - 0x33) <= 6U) continue;
        hasBroadcastSong = true;
        break;
    }
    if (!hasBroadcastSong) return;

    std::int32_t maestroLv = 0;
    {
        SimContextScope casterScope(casterCtx);
        maestroLv = EngineFn<FnUPlayerGetSkillParamI32_t>(g_base, kRvaFnUPlayerGetSkillParamI32)(
            caster, 0x44U, 0U, 0U);
    }

    const void* casterParam12600 = CRefAt<const void*>(caster, 0x12600U);
    const std::uint32_t hornParam9FC = CRefAt<std::uint32_t>(hornWp, 0x9FCU);
    const auto recipients = CaptureParticipants();
    const auto* viewedCtx = CurrentViewFocusContext();
    bool anyDelivered = false;

    for (const auto& target : recipients) {
        if (!IsSupportRecipient(target, caster) || !target.IsLive()) continue;
        if (EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUPlayerIsDead)(target.player) != 0U) continue;
        void* skills = CRefAt<void*>(target.player, 0x7D20U);
        if (!skills) continue;
        void* musicCtrl = static_cast<std::uint8_t*>(skills) + 0x28U;

        const std::uint8_t sameAreaReq = EngineFn<FnWideRangeCheckFlag_t>(
            g_base, kRvaFnWideRangeCheckFlag)(caster, target.player, 0x7EU);
        const std::int32_t targetArea = CRefAt<std::int32_t>(target.player, kPlayerArea);
        const void* targetPos = static_cast<const std::uint8_t*>(target.player) + kOffUPlayerPos;
        if (!EngineFn<FnHornCheckInRange_t>(g_base, kRvaFnHornCheckInRange)(
                hornWp, targetPos, targetArea, sameAreaReq)) {
            continue;
        }

        bool recipientGotSong = false;
        SimContextScope recipientScope(target.ctx);
        MessageContextScope message(target.ctx, casterCtx);
        for (const std::int32_t songId : songs) {
            if (songId <= 0 || songId == 0x29 || static_cast<std::uint32_t>(songId - 0x33) <= 6U) continue;
            if (target.ctx == viewedCtx &&
                EngineFn<FnHornCanShowSongToast_t>(g_base, kRvaFnHornCanShowSongToast)(musicCtrl, songId) != 0U) {
                EngineFn<FnHornShowSongToast_t>(g_base, kRvaFnHornShowSongToast)(target.player, songId);
            }
            EngineFn<FnHornApplySong_t>(g_base, kRvaFnHornApplySong)(
                musicCtrl, songId, maestroLv, 1U, casterParam12600, hornParam9FC);
            recipientGotSong = true;
        }
        if (recipientGotSong) {
            anyDelivered = true;
        }
    }

    if (anyDelivered) {
        const auto casterIndex = SessionIndex(caster, kCurrentSession);
        if (casterIndex >= 0) {
            SimContextScope scope(casterCtx);
            SourceContextScope source(casterCtx);
            if (void* quest = ReadGlobalPtr(g_base, kRvaGlobalSQuest)) {
                using CreditFn = void(__fastcall*)(void*, std::int32_t);
                EngineFn<CreditFn>(g_base, kRvaHookSQuestIncStatByIdx)(quest, casterIndex);
            }
        }
    }
}

void CatEntrust(void* ctrl, FnVoidPtr_t original) {
    void* caster = CRefAt<void*>(ctrl, kOffPlMasterPlayerPtr);
    auto* ctx = g_players.FindByPlayer(caster);
    SimContextScope casterScope(ctx, kSimFlagNone, 0.0f, ctx != nullptr);
    const bool online = IsOnline(kCurrentSession);
    const bool forwardOriginal = !ctx || ctx->HasNetworkAuthority();
    const bool nativePlaysVfx = forwardOriginal && online;

    const auto recipients = CaptureParticipants();
    if (ctx && ctx->IsActive() && IsUnitLive(caster) && !g_shutting_down.load(std::memory_order_acquire)) {
        using SkillFn = std::uint8_t(__fastcall*)(void*, std::uint32_t);
        using HealFn = void(__fastcall*)(void*, float, std::uint8_t);
        using SkillNameFn = const char*(__fastcall*)(std::uint32_t);
        using MsgTextFn = const char*(__fastcall*)(std::uint32_t, std::uint32_t);
        using FormatStrFn = char*(__fastcall*)(char*, const char*, const void*);
        using CreditFn = void(__fastcall*)(void*, std::int32_t);

        void* skills = CRefAt<void*>(caster, 0x7D20U);
        const void* params = ReadGlobalPtr(g_base, kRvaGlobalItemHealParam);
        if (skills && params && EngineFn<SkillFn>(g_base, kRvaFnCatEntrustHasSkill)(skills, 0x2DU)) {
            const float radius = CRefAt<float>(params, 0xC2CU);
            const float healAmount = static_cast<float>(CRefAt<std::int16_t>(params, 0xC30U));
            const auto casterIdx = SessionIndex(caster, kCurrentSession);
            for (const auto& target : recipients) {
                if (!IsSupportRecipient(target, caster) || SquaredDistance(caster, target.player) > radius * radius ||
                    !target.IsLive()) {
                    continue;
                }
                {
                    SimContextScope scope(target.ctx);
                    MessageContextScope receiver(target.ctx, ctx);
                    if (!nativePlaysVfx) {
                        if (void* vfxTarget = CRefAt<void*>(target.player, 0x8808U)) {
                            EngineFn<FnVoidPtr_t>(g_base, kRvaFnCatEntrustApply)(vfxTarget);
                        }
                    }
                    if (healAmount > 0.0f) {
                        EngineFn<HealFn>(g_base, kRvaFnUPlayerHealHp)(target.player, healAmount, 0U);
                    }
                    if (void* chat = ReadGlobalPtr(g_base, kRvaGlobalSChat)) {
                        char formatted[0x110]{};
                        const char* skillName = EngineFn<SkillNameFn>(g_base, kRvaFnGetSkillDisplayName)(0x2DU);
                        const char* fmt = EngineFn<MsgTextFn>(g_base, kRvaFnGetUiMessageText)(9U, 0x15BU);
                        if (skillName && fmt) {
                            EngineFn<FormatStrFn>(g_base, kRvaFnFormatUiString256)(formatted, fmt, skillName);
                            EngineFn<FnSChatShowMsg_t>(g_base, kRvaHookSChatShowMessage)(
                                chat, formatted, -1.0f, 0xFFFFFFFFU, 0U);
                        }
                    }
                }
                if (casterIdx >= 0 && casterIdx < 4) {
                    SimContextScope creditScope(ctx);
                    SourceContextScope creditSource(ctx);
                    if (void* quest = ReadGlobalPtr(g_base, kRvaGlobalSQuest)) {
                        EngineFn<CreditFn>(g_base, kRvaHookSQuestIncStatByIdx)(quest, casterIdx);
                    }
                }
            }
        }
    }
    if (forwardOriginal) {
        original(ctrl);
    } else {
        RefAt<std::uint8_t>(ctrl, 0x4C79U) = 0U;
    }
}


void* ResolveQuestExitReceiver(void* nativeReceiver) {
    if (nativeReceiver || g_shutting_down.load(std::memory_order_acquire)) return nativeReceiver;
    for (const auto& target : CaptureParticipants()) {
        if (target.IsLive()) return target.player;
    }
    return nullptr;
}

bool IsDispatchingQuestExit() {
    return g_quest_exit != nullptr;
}

void DispatchQuestExit(void* nativeReceiver, void* message) {
    if (g_shutting_down.load(std::memory_order_acquire)) {
        DispatchPlayerMessage(nativeReceiver, message, g_players.FindByPlayer(nativeReceiver));
        return;
    }
    void* quest = ReadGlobalPtr(g_base, kRvaGlobalSQuest);
    if (!quest || CRefAt<std::uintptr_t>(message, 0U) != g_base + kRvaVftMsgQuestExit47) {
        DispatchPlayerMessage(nativeReceiver, message, g_players.FindByPlayer(nativeReceiver));
        return;
    }
    const auto result = CRefAt<std::uint32_t>(message, 0x10U);
    const auto generalState = CRefAt<std::uint32_t>(quest, kOffSQuestGeneralState);
    const auto phase = CRefAt<std::uint32_t>(quest, kOffSQuestState);
    for (auto* active = g_quest_exit; active; active = active->previous) {
        if (active->quest == quest && active->generalState == generalState &&
            active->phase == phase && active->result == result) return;
    }
    QuestExitDispatch dispatch{g_quest_exit, quest, generalState, phase, result};
    g_quest_exit = &dispatch;

    const auto participants = CaptureParticipants();
    auto* nativeCtx = g_players.FindByPlayer(nativeReceiver);
    if (IsUnitLive(nativeReceiver) && (!nativeCtx || nativeCtx->IsHost())) {
        const auto generation = nativeCtx ? nativeCtx->identity.generation.load(std::memory_order_acquire) : 0U;
        dispatch.Deliver(nativeReceiver, message, nativeCtx, generation);
    }
    for (const auto& target : participants) {
        if (target.IsLive()) dispatch.Deliver(target.player, message, target.ctx, target.generation);
    }

    g_quest_exit = dispatch.previous;
    if (!g_quest_exit) {
        ClearPendingCombatStates();
        if (g_players.AnyNonIdleAlly()) DespawnAllAlliesMainThread("quest_exit");
    }
}

} // namespace mhw_ally
