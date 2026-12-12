#include "mhw_ally/gameplay/ally_interact.h"
#include "mhw_ally/gameplay/ally_interact_internal.h"

#include "mhw_ally/core/ally_state.h"
#include "mhw_ally/core/hook_engine.h"
#include "mhw_ally/engine/functions.h"
#include "mhw_ally/engine/globals.h"
#include "mhw_ally/engine/hooks/interact_world_rvas.h"
#include "mhw_ally/engine/memory.h"
#include "mhw_ally/engine/offsets.h"
#include "mhw_ally/hooks/game_hooks.h"

#include <array>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <mutex>
#include <unordered_map>
#include <utility>

namespace mhw_ally {
namespace {

struct WedgeScore {
    PlayerContextRef owner;
    std::uint32_t entry_id;
    std::int32_t score;
};
std::mutex g_wedge_mutex;
std::unordered_map<void*, std::array<WedgeScore, kMaxLocalPlayers>> g_wedge_scores;
std::atomic<void*> g_pending_gimmick_broadcast{nullptr};
std::recursive_mutex g_life_ride_mutex;

struct BatteryOperators {
    const void* battery;
    std::array<PlayerContextRef, 4> seats;
};
thread_local const BatteryOperators* g_battery_operators = nullptr;

struct CampSelection {
    PlayerContextRef owner;
    alignas(4) std::array<std::uint8_t, 0x1C0U> operand{};
};
CampSelection g_camp_selection[kMaxLocalPlayers];

thread_local void* g_intro_transport = nullptr;

struct TransportIntro {
    PlayerContextRef owner;
    std::uint32_t entry_id;
    std::uint8_t used;
};
std::unordered_map<void*, std::array<TransportIntro, kMaxLocalPlayers>> g_transport_intro;
std::mutex g_transport_intro_mutex;

std::uint32_t GetUnitMsgId(const void* msg) {
    if (!msg) return 0xFFFFFFFFU;
    void** vft = CRefAt<void**>(msg, 0U);
    if (!vft || !vft[1]) return 0xFFFFFFFFU;
    using FnGetMsgId_t = std::uint32_t(__fastcall*)(const void*);
    return reinterpret_cast<FnGetMsgId_t>(vft[1])(msg);
}

bool IsBackgroundHover(const void* msg) {
    return g_players.FindByPlayer(CRefAt<void*>(msg, 8U)) != CurrentViewFocusContext();
}

struct PickSeed {
    NativePickData data;
    std::uint64_t generation;
};

std::mutex g_pick_seed_mutex;
std::unordered_map<const void*, PickSeed> g_pick_seeds;
std::uint64_t g_pick_generation = 0;
thread_local LocalPlayerContext* g_loot_roller = nullptr;
thread_local const void* g_carve_commit_unit = nullptr;

PickSeed ReadPickSeed(const void* native) {
    std::lock_guard<std::mutex> lock(g_pick_seed_mutex);
    if (const auto it = g_pick_seeds.find(native); it != g_pick_seeds.end()) return it->second;
    PickSeed seed{{}, ++g_pick_generation};
    std::memcpy(seed.data.data.data(), native, seed.data.data.size());
    return g_pick_seeds.emplace(native, seed).first->second;
}

std::shared_ptr<LocalPickData> PickFor(LocalPlayerContext& actor, const void* native, const PickSeed& seed) {
    std::lock_guard<std::mutex> lock(actor.interact.loot_mutex);
    auto& state = actor.interact.loot[native];
    if (!state || state->generation != seed.generation) {
        state = std::make_shared<LocalPickData>();
        state->pick = seed.data;
        state->generation = seed.generation;
    }
    return state;
}

bool HasPick(const void* pick) {
    return CRefAt<std::uint8_t>(pick, 0xE0U) != 0U || CRefAt<std::int32_t>(pick, 0xDCU) > 0;
}

class ActorLootRoll {
public:
    explicit ActorLootRoll(LocalPlayerContext& actor) : previous_(std::exchange(g_loot_roller, &actor)) {}
    ~ActorLootRoll() { g_loot_roller = previous_; }

private:
    LocalPlayerContext* previous_;
};

struct GatherRequest {
    void* gimmick;
    LocalPickData& state;
};
thread_local GatherRequest* g_gather_request = nullptr;

constexpr std::uint32_t kActorGatherBits = (1U << 3) | (1U << 4) | (1U << 8) | (1U << 9);

void* ResolvePickupData(void* native) {
    if (g_gather_request &&
        static_cast<std::uint8_t*>(g_gather_request->gimmick) + kOffUGm000PopPickData == native) {
        return g_gather_request->state.pick.data.data();
    }
    return native;
}

bool IsUGm000SpecialNonPouch(const void* gm) {
    const std::int32_t pickItem = CRefAt<std::int32_t>(gm, kOffUGm000PickItem);
    return (static_cast<std::uint32_t>(pickItem - 0x290) < 3U)
        || pickItem == 0x702
        || pickItem == 0xCC
        || pickItem == 0x6F5
        || CRefAt<std::uint32_t>(gm, kOffUGimmickSpecialType) == 0x84U;
}

} // namespace

void ClearAllWorldInteractCaches() {
    {
        std::lock_guard<std::mutex> introLock(g_transport_intro_mutex);
        g_transport_intro.clear();
    }
    std::lock_guard<std::mutex> wedgeLock(g_wedge_mutex);
    g_wedge_scores.clear();
}

void ClearWorldInteractSlot(std::uint32_t slotId) {
    std::lock_guard<std::mutex> lock(g_wedge_mutex);
    for (auto& pair : g_wedge_scores) pair.second[slotId] = {};
}

void EraseWorldInteractOwner(void* owner) {
    {
        std::lock_guard<std::mutex> lock(g_transport_intro_mutex);
        g_transport_intro.erase(owner);
    }
    std::lock_guard<std::mutex> lock(g_wedge_mutex);
    g_wedge_scores.erase(owner);
}

void ResetAllyInteractQuotas(LocalPlayerContext& ctx) {
    std::lock_guard<std::mutex> lock(ctx.interact.loot_mutex);
    ctx.interact.loot.clear();
}

void RunCarveMessage(void* unit, void* message, FnUnitOnMessage_t original) {
    const auto id = GetUnitMsgId(message);
    auto* actor = FindInteractionSender(message, id);
    SimContextScope scope(actor ? actor : &g_players.Host());
    SourceContextScope source(actor, actor != nullptr);
    struct CommitScope {
        const void* previous;
        ~CommitScope() { g_carve_commit_unit = previous; }
    } commit{std::exchange(g_carve_commit_unit, id == 0x0EU ? unit : nullptr)};
    if (id == 0x0EU && IsUnitLive(unit) && g_players.AnyActiveAlly()) {
        const std::size_t holder = IsUnitEnemy(unit) ? kOffUEnemyHagitori : kOffUEmDetachHagitori;
        ReadPickSeed(static_cast<const std::uint8_t*>(unit) + holder + 0xA20U);
    }
    original(unit, message);
}

void InitializeScenePick(const void* pick) {
    std::lock_guard<std::mutex> lock(g_pick_seed_mutex);
    g_pick_seeds.erase(pick);
}

void PopulateScenePick(void* pick, void* lottery, FnUnitOnMessage_t original) {
    original(pick, lottery);
    std::lock_guard<std::mutex> lock(g_pick_seed_mutex);
    auto& state = g_pick_seeds[pick];
    state.generation = ++g_pick_generation;
    std::memcpy(state.data.data.data(), pick, state.data.data.size());
}

std::uint32_t RollSceneLoot(void* nativeSeed) {
    using Roll = std::uint32_t(__fastcall*)(void*);
    const auto original = EngineFn<Roll>(g_base, kRvaFnPopPickRandom);
    static std::mutex seedMutex;
    std::lock_guard<std::mutex> lock(seedMutex);
    if (!g_loot_roller || CurrentSimContext() != g_loot_roller || g_loot_roller->HasWorldAuthority()) {
        return original(nativeSeed);
    }
    auto& state = g_loot_roller->interact;
    const auto generation = g_loot_roller->identity.generation.load(std::memory_order_acquire);
    if (state.loot_seed_generation != generation) {
        std::memcpy(state.loot_seed.data(), nativeSeed, sizeof(state.loot_seed));
        state.loot_seed_generation = generation;
    }
    return original(state.loot_seed.data());
}

void RunGatherMessage(void* gimmick, void* message, FnUnitOnMessage_t original) {
    const auto id = GetUnitMsgId(message);
    auto* actor = FindInteractionSender(message, id);
    if (!actor) {
        HostSimContextScope world;
        if (id == 0x0EU && g_players.AnyActiveAlly() && !IsUGm000SpecialNonPouch(gimmick) &&
            !IsUGm000SlingerNode(gimmick)) {
            const auto* pick = static_cast<const std::uint8_t*>(gimmick) + kOffUGm000PopPickData;
            ReadPickSeed(pick);
        }
        original(gimmick, message);
        return;
    }
    SimContextScope scope(actor);
    SourceContextScope source(actor);
    const bool slinger = IsUGm000SlingerNode(gimmick);
    if (id == 0x2EU && !ResolveInteractPolicy(*actor, actor->input.last_frame_input).Allows(
            slinger ? MHW_ALLY_INTERACT_MASK_SLINGER : MHW_ALLY_INTERACT_MASK_GATHER)) return;

    const auto* native = static_cast<std::uint8_t*>(gimmick) + kOffUGm000PopPickData;
    const auto seed = ReadPickSeed(native);
    if (slinger || IsUGm000SpecialNonPouch(gimmick) || !HasPick(seed.data.data.data()) ||
        CRefAt<std::uint8_t>(gimmick, 0x282U) == 0x3BU ||
        (CRefAt<std::uint32_t>(gimmick, kOffUGm000FlagsE14) & 0x400U) != 0U) {
        const auto readAmmo = [actor]() {
            const auto* player = actor->identity.player.load(std::memory_order_acquire);
            if (!IsUnitLive(player)) return std::uint64_t{0};
            const auto* holder = static_cast<const std::uint8_t*>(player) + kOffUPlayerSlingerHolder;
            const auto type = CRefAt<std::uint32_t>(holder, kOffSlingerHolderType);
            const auto count = type < 0x1EU ? CRefAt<std::uint32_t>(holder, 0x10U + type * 0x18U) : 0U;
            return (std::uint64_t{type} << 32U) | count;
        };
        const auto before = slinger && id == 0x0EU ? readAmmo() : 0U;
        original(gimmick, message);
        if (id == 0x0EU && slinger && readAmmo() != before) {
            actor->interact.has_picked_slinger = true;
            actor->telemetry.scene_pickups.fetch_add(1, std::memory_order_relaxed);
        }
        return;
    }

    auto state = PickFor(*actor, native, seed);
    if ((id == 0x0DU || id == 0x0EU || id == 0x0FU || id == 0x2EU) &&
        !HasPick(state->pick.data.data())) return;
    GatherRequest request{gimmick, *state};
    struct RestoreRequest {
        GatherRequest* previous;
        ~RestoreRequest() { g_gather_request = previous; }
    } restore{g_gather_request};
    g_gather_request = &request;
    ActorLootRoll roller(*actor);
    original(gimmick, message);
}

void RunWedgeMessage(void* beetle, void* message, FnUnitOnMessage_t original) {
    const auto id = GetUnitMsgId(message);
    auto* actor = CurrentSimContext();
    if (id == 0x2EU) {
        const auto* hit = CRefAt<void*>(message, 0x10U);
        const auto* unit = hit ? CRefAt<void*>(hit, 0x20U) : nullptr;
        if (IsUnitLive(unit)) {
            actor = g_players.FindByPlayer(unit);
            if (!actor) actor = g_players.FindByCam(unit);
        }
    }
    if (!actor) actor = &g_players.Host();
    SimContextScope scope(actor);
    SourceContextScope source(actor);
    if (id == 0U) {
        const auto entry = CRefAt<std::uint32_t>(beetle, kOffUGimmickPassiveObj + 0x70U);
        std::lock_guard<std::mutex> lock(g_wedge_mutex);
        auto it = g_wedge_scores.find(beetle);
        if (it != g_wedge_scores.end()) {
            const auto& score = it->second[actor->identity.slot_id];
            if (score.owner.Get() == actor && score.entry_id == entry) {
                RefAt<std::int32_t>(message, 0x30U) = 100 - score.score;
                return;
            }
        }
    }
    if (id == 0U && !actor->ResidesInNativeSingletons()) {
        const auto* player = actor->identity.player.load(std::memory_order_acquire);
        if (IsUnitLive(player)) {
            RefAt<std::int32_t>(message, 0x30U) = 100 - EvaluateWedgeScore(beetle);
            return;
        }
    }
    original(beetle, message);
}

std::int32_t EvaluateWedgeScore(void* beetle) {
    using Evaluate = std::int32_t(__fastcall*)(void*);
    const auto score = EngineFn<Evaluate>(g_base, kRvaFnUAnimal036Score)(beetle);
    if (auto* actor = CurrentSimContext()) {
        const auto entry = CRefAt<std::uint32_t>(beetle, kOffUGimmickPassiveObj + 0x70U);
        std::lock_guard<std::mutex> lock(g_wedge_mutex);
        g_wedge_scores[beetle][actor->identity.slot_id] = {PlayerContextRef(actor), entry, score};
    }
    return score;
}

void UpdateWedgeCollider(void* beetle, FnVoidPtr_t original) {
    if (!g_players.AnyActiveAlly()) {
        original(beetle);
        return;
    }
    SimContextScope scope(&g_players.Host());
    const auto aiming = [](const void* player) {
        return IsUnitLive(player) && (CRefAt<std::uint32_t>(player, kOffUPlayerSpecialFlags1) & 8U) != 0U;
    };
    bool enabled = aiming(GetHostMainPlayer(ReadGlobalPtr(g_base, kRvaGlobalSPlayer)));
    g_players.ForEachActiveAlly([&](const LocalPlayerContext& actor) {
        enabled |= aiming(actor.identity.player.load(std::memory_order_acquire));
    });
    auto& latch = RefAt<std::uint8_t>(beetle, 0x1B74U);
    if (enabled == (latch != 0U)) return;

    const auto node = CRefAt<std::int32_t>(beetle, 0x944U);
    auto* collider = CRefAt<void*>(beetle, 0x868U);
    if (IsUnitLive(CRefAt<void*>(beetle, 0x850U)) && collider && node != -1) {
        using CreateNode = void(__fastcall*)(void*, std::uint32_t, std::int32_t, std::uint8_t, std::uint8_t);
        EngineFn<CreateNode>(g_base, kRvaFnCollCreateNodeFromIdx)(collider, 0U, node, enabled ? 1U : 0U, 0U);
    }
    latch = enabled ? 1U : 0U;
}

std::uint8_t RequestGimmickBroadcast(void* players, void* player) {
    auto* actor = IsUnitLive(player) ? g_players.FindByPlayer(player) : nullptr;
    if (!actor || !actor->IsActive()) return IsHostMainPlayer(players, player) ? 1U : 0U;
    if (void* gimmicks = ReadGlobalPtr(g_base, kRvaGlobalSGimmick)) {
        g_pending_gimmick_broadcast.store(gimmicks, std::memory_order_release);
    }
    // The native action still sets the actor flags and clears receiver+68.
    return 0U;
}

void DeliverGimmickBroadcasts(void* gimmicks, FnVoidPtr_t original) {
    if (g_pending_gimmick_broadcast.exchange(nullptr, std::memory_order_acq_rel) == gimmicks) {
        RefAt<std::uint8_t>(gimmicks, 0x2B6U) = 1U;
    }
    HostSimContextScope world;
    original(gimmicks);
}

void ClearInteractionStage() {
    g_pending_gimmick_broadcast.store(nullptr, std::memory_order_release);
    std::lock_guard<std::mutex> lock(g_pick_seed_mutex);
    g_pick_seeds.clear();
}

bool HandleAllyGimmickOnMessage(void* gm, void* msg, LocalPlayerContext*& sender, std::uint32_t& msgId) {
    if (!gm || !msg) return false;
    msgId = GetUnitMsgId(msg);
    sender = FindInteractionSender(msg, msgId);
    if (msgId == 0x0DU || msgId == 0x46U) return IsBackgroundHover(msg);
    if (!sender) return false;
    auto& ctx = *sender;

    if (IsUnitUGm000(gm) || IsCampWingdrake(gm) || IsUnitWedgeBeetle(gm)) return false;
    return !IsStageGimmick(gm) || !ResolveInteractPolicy(ctx, ctx.input.last_frame_input).Allows(kInteractMaskStageGimmick);
}

const void* PeekActorPick(void* native) {
    using Peek = const void*(__fastcall*)(const void*);
    return EngineFn<Peek>(g_base, kRvaFnPopPickPeek)(ResolvePickupData(native));
}

void* DequeueScenePick(void* native, void* output) {
    using Dequeue = void*(__fastcall*)(void*, void*);
    void* pick = ResolvePickupData(native);
    auto* item = EngineFn<Dequeue>(g_base, kRvaFnPopPickDequeue)(pick, output);
    if (g_loot_roller && g_loot_roller == CurrentSimContext() && !g_loot_roller->HasWorldAuthority() &&
        EngineFn<std::uint8_t(__fastcall*)(const void*)>(g_base, kRvaFnPopPickHasItem)(item)) {
        auto& count = g_gather_request ? g_loot_roller->telemetry.scene_pickups
                                       : g_loot_roller->telemetry.scene_carves;
        count.fetch_add(1, std::memory_order_relaxed);
    }
    return item;
}

std::uint8_t CanActorCarve(void* holder, std::uint32_t variant, FnEmPopHolderCanCarve_t original) {
    auto* actor = CurrentSimContext();
    if (!actor || actor->HasWorldAuthority()) return original(holder, variant);
    const auto* native = static_cast<const std::uint8_t*>(holder) + 0xA20U;
    const auto state = PickFor(*actor, native, ReadPickSeed(native));
    alignas(16) std::uint8_t holderView[0xB48U]{};
    std::memcpy(holderView + 0xA20U, state->pick.data.data(), state->pick.data.size());
    RefAt<void*>(holderView, 0xB28U) = CRefAt<void*>(holder, 0xB28U);
    RefAt<void*>(holderView, 0xB40U) = CRefAt<void*>(holder, 0xB40U);
    return original(holderView, variant);
}

void RetireCarveResource(void* enemy, void* unit, FnUnitOnMessage_t original) {
    if (g_carve_commit_unit == unit && IsUnitLive(unit) && g_players.AnyActiveAlly()) {
        const std::size_t holder = IsUnitEnemy(unit) ? kOffUEnemyHagitori : kOffUEmDetachHagitori;
        const auto* native = static_cast<const std::uint8_t*>(unit) + holder + 0xA20U;
        const auto seed = ReadPickSeed(native);
        if (HasPick(seed.data.data.data())) {
            if (HasPick(native)) return;
            bool available = false;
            g_players.ForEachActiveAlly([&](LocalPlayerContext& actor) {
                const auto state = PickFor(actor, native, seed);
                available |= HasPick(state->pick.data.data());
            });
            if (available) return;
        }
    }
    original(enemy, unit);
}

void CommitActorCarve(void* holder) {
    const auto nativeCommit = EngineFn<FnVoidPtr_t>(g_base, kRvaFnNativeCarveCommit);
    auto* actor = CurrentSimContext();
    if (!actor || actor->HasWorldAuthority()) {
        nativeCommit(holder);
        return;
    }

    const auto* native = static_cast<std::uint8_t*>(holder) + 0xA20U;
    auto state = PickFor(*actor, native, ReadPickSeed(native));
    if (!HasPick(state->pick.data.data())) return;

    // The commit reads the source and detached-part references, materializes
    // the result text, and mutates the embedded loot ring.
    alignas(16) std::uint8_t holderView[0xBD1U]{};
    std::memcpy(holderView + 0xA20U, state->pick.data.data(), state->pick.data.size());
    std::memcpy(holderView + 0xB28U, static_cast<std::uint8_t*>(holder) + 0xB28U, 0xA9U);
    ActorLootRoll roller(*actor);
    nativeCommit(holderView);
    std::memcpy(state->pick.data.data(), holderView + 0xA20U, state->pick.data.size());
}

void DisableGatherResource(void* gimmick, std::uintptr_t target) {
    // Ordinary gathering nodes remain registered until each live participant
    // has consumed its bank. One-shot and slinger drops use the world path.
    if (g_players.AnyActiveAlly() && !IsUGm000SpecialNonPouch(gimmick) &&
        !IsUGm000SlingerNode(gimmick) && CRefAt<std::uint8_t>(gimmick, 0x282U) != 0x3BU) {
        const auto* native = static_cast<std::uint8_t*>(gimmick) + kOffUGm000PopPickData;
        const auto seed = ReadPickSeed(native);
        if (HasPick(seed.data.data.data())) {
            if (HasPick(native)) return;
            bool available = false;
            g_players.ForEachActiveAlly([&](LocalPlayerContext& actor) {
                const auto state = PickFor(actor, native, seed);
                available |= HasPick(state->pick.data.data());
            });
            if (available) return;
        }
    }
    HostSimContextScope world;
    EngineFn<FnVoidPtr_t>(g_base, target)(gimmick);
}

extern "C" std::uint32_t __fastcall AccessGatherField(void* gimmick, std::uintptr_t resume,
                                                     std::uint32_t input) {
    DetourActiveGuard guard;
    const auto site = resume - g_base - 5U;
    auto* request = g_gather_request && g_gather_request->gimmick == gimmick ? g_gather_request : nullptr;
    auto& worldFlags = RefAt<std::uint32_t>(gimmick, kOffUGm000FlagsE14);
    auto& flags = request ? request->state.flags : worldFlags;
    auto& animation = request ? request->state.animation : RefAt<std::uint32_t>(gimmick, kOffUGm000PickCacheE04);
    switch (site) {
    case kRvaHookGatherCancelRequest:
    case kRvaHookGatherCommitRequest:
        flags &= ~(1U << 4);
        break;
    case kRvaHookGatherSetRequest:
        flags |= 1U << 4;
        break;
    case kRvaHookGatherStartCache:
    case kRvaHookGatherCommitCache:
        animation = input;
        break;
    case kRvaHookGatherCommitItem:
        (request ? request->state.result : RefAt<std::uint32_t>(gimmick, 0xE00U)) = input;
        break;
    case kRvaHookGatherCommitFlagsEarly:
    case kRvaHookGatherCommitFlagsActive:
    case kRvaHookGatherCommitFlagsResult:
        flags = request ? input & kActorGatherBits : input;
        break;
    case kRvaHookGatherCommitFlagsEnd:
        flags &= ~(1U << 9);
        break;
    }
    return request ? (worldFlags & ~kActorGatherBits) | flags : worldFlags;
}

std::uint8_t CanRegisterHouseBed(void* players, void* player) {
    if (IsHostMainPlayer(players, player)) return 1U;
    auto* actor = IsUnitLive(player) ? g_players.FindActiveAllyByPlayer(player) : nullptr;
    if (!actor || !actor->CanInteractWorldServices() ||
        !IsUnitLive(CRefAt<void*>(player, kOffUPlayerBtnMsgSlot2Owner))) return 0U;
    using Resolve = void*(__fastcall*)(void*);
    return IsUnitLive(EngineFn<Resolve>(g_base, kRvaFnResolveActionPlayer)(player)) ? 1U : 0U;
}

void RunBatteryUpdate(void* battery, FnVoidPtr_t original) {
    BatteryOperators operators{battery, {}};
    LocalPlayerContext* selected = nullptr;
    auto* view = CurrentViewFocusContext();
    for (std::size_t index = 0; index < operators.seats.size(); ++index) {
        const auto* occupant = CRefAt<void*>(battery, 0xDB8U + index * 0x18U);
        if (!IsUnitLive(occupant)) continue;
        auto* owner = g_players.FindByPlayer(occupant);
        operators.seats[index] = PlayerContextRef(owner);
        if (!owner) continue;
        if (!selected || owner == view || (selected != view && owner->IsHost())) selected = owner;
    }
    struct RestoreOperators {
        const BatteryOperators* previous;
        ~RestoreOperators() { g_battery_operators = previous; }
    } restore{std::exchange(g_battery_operators, &operators)};
    SimContextScope scope(selected);
    original(battery);
}

extern "C" void __fastcall StoreBatteryAim(void* model, float value, std::uint32_t offset) {
    DetourActiveGuard guard;
    RefAt<float>(model, offset) = value;
    if (!g_battery_operators) return;
    for (const auto& seat : g_battery_operators->seats) {
        const auto* owner = seat.Get();
        if (!owner) continue;
        const auto* player = owner->identity.player.load(std::memory_order_acquire);
        if (!IsUnitLive(player) || CRefAt<const void*>(player, 0xE600U) != g_battery_operators->battery) continue;
        if (void* equipment = CRefAt<void*>(player, 0xEEC0U); equipment && equipment != model) {
            RefAt<float>(equipment, offset) = value;
        }
    }
}

void RunOverlapGimmick(void* gimmick, void* message, FnUnitOnMessage_t original) {
    LocalPlayerContext* owner = nullptr;
    if (GetUnitMsgId(message) == 0x35U) {
        const auto* overlap = CRefAt<void*>(message, 0x10U);
        const auto* player = overlap ? CRefAt<void*>(overlap, 0x20U) : nullptr;
        if (IsUnitLive(player)) owner = g_players.FindByPlayer(player);
        if (owner && !owner->CanInteractWorldServices()) return;
    }
    SimContextScope scope(owner, kSimFlagNone, 0.0f, owner != nullptr);
    SourceContextScope source(owner, owner != nullptr);
    original(gimmick, message);
}

void RunLifeRideRequest(void* enemy, void* player, FnUEnemyLifeRideReq_t original) {
    auto* actor = IsUnitLive(player) ? g_players.FindByPlayer(player) : nullptr;
    SimContextScope scope(actor);
    SourceContextScope source(actor);
    std::lock_guard<std::recursive_mutex> lock(g_life_ride_mutex);
    original(enemy, player);
}

void AssignLifeRideOccupant(void* manager, void* player, FnUEnemyLifeRideReq_t original) {
    std::lock_guard<std::recursive_mutex> lock(g_life_ride_mutex);
    original(manager, player);
}

void UpdateLifeRideOccupancy(void* manager, FnVoidPtr_t original) {
    HostSimContextScope world;
    std::lock_guard<std::recursive_mutex> lock(g_life_ride_mutex);
    original(manager);
}

void* ResolveCampSelectionOperand() {
    auto* camp = ReadGlobalPtr(g_base, kRvaGlobalSCampList);
    auto* owner = CurrentProjectedContext();
    if (!owner || !camp) return camp;
    auto& selection = g_camp_selection[owner->identity.slot_id];
    if (selection.owner.Get() != owner) {
        selection.owner = PlayerContextRef(owner);
        RefAt<std::int32_t>(selection.operand.data(), 0x1BCU) = CRefAt<std::int32_t>(camp, 0x1BCU);
    }
    return selection.operand.data();
}

void RunTimelineInteraction(void* receiver, void* command, FnUnitOnMessage_t original) {
    const auto* player = CRefAt<void*>(receiver, 8U);
    auto* owner = IsUnitLive(player) ? g_players.FindByPlayer(player) : nullptr;
    SimContextScope scope(owner);
    SourceContextScope source(owner);
    original(receiver, command);
}

void CommitActorSiegeArea(void* players, std::int32_t area) {
    if (!CurrentContextHasWorldAuthority()) return;
    using Commit = void(__fastcall*)(void*, std::int32_t);
    EngineFn<Commit>(g_base, kRvaFnSiegeAreaCommit)(players, area);
}

void SendLifeRidePacket(void* network, void* packet, std::uint32_t session) {
    const auto* actor = CurrentSourceContext();
    if (actor && !actor->HasNetworkAuthority()) return;
    using Send = void(__fastcall*)(void*, void*, std::uint32_t);
    EngineFn<Send>(g_base, kRvaFnSendCombatStatePacket)(network, packet, session);
}

void RunYokuryuWarp(void* transition, FnVoidPtr_t original) {
    auto* player = CRefAt<void*>(transition, 0x10U);
    auto* owner = IsUnitLive(player) ? g_players.FindByPlayer(player) : nullptr;
    SimContextScope scope(owner, kSimFlagNone, 0.0f, owner != nullptr);
    struct TransportScope {
        void* previous;
        ~TransportScope() { g_intro_transport = previous; }
    } transport{std::exchange(g_intro_transport, owner ? CRefAt<void*>(player, kOffUPlayerBtnMsgSlot2Owner) : nullptr)};
    original(transition);
    if (owner && IsUnitLive(g_intro_transport) && IsCampWingdrake(g_intro_transport)) {
        owner->telemetry.scene_camp_wingdrakes.fetch_add(1, std::memory_order_relaxed);
    }
}

extern "C" std::uint8_t __fastcall ResolveGm063Intro(void* gimmick, std::uintptr_t resume) {
    DetourActiveGuard guard;
    const auto site = resume - g_base - 5U;
    auto& native = RefAt<std::uint8_t>(gimmick, kOffUGm063IntroUsedFlag);
    std::lock_guard<std::mutex> lock(g_transport_intro_mutex);
    if (site == kRvaHookGm063IntroReset) {
        g_transport_intro.erase(gimmick);
        native = 0U;
        return 0U;
    }

    auto* actor = CurrentSimContext();
    if (!actor || gimmick != g_intro_transport || !IsUnitLive(gimmick) || !IsUnitUGm063(gimmick)) {
        if (site == kRvaHookGm063IntroCommit) native = 1U;
        return native;
    }
    // Keep the native byte as the host's persistent value, including loaded state.
    if (actor->HasWorldAuthority()) {
        if (site == kRvaHookGm063IntroCommit) native = 1U;
        return native;
    }
    const auto id = CRefAt<std::uint32_t>(gimmick, kOffUGimmickPassiveObj + 0x70U);
    auto& cell = g_transport_intro[gimmick][actor->identity.slot_id];
    if (cell.owner.Get() != actor || cell.entry_id != id) {
        cell = {PlayerContextRef(actor), id, 0U};
    }
    if (site == kRvaHookGm063IntroCommit) cell.used = 1U;
    return cell.used;
}

std::uint8_t RunFarcasterAction(void* action, FnModoridamaUpdate_t original) {
    auto* player = CRefAt<void*>(action, 0x28U);
    auto* owner = IsUnitLive(player) ? g_players.FindByPlayer(player) : nullptr;
    SimContextScope scope(owner);
    return original(action);
}

std::uint8_t CanCompleteFarcaster(void* players, void* player) {
    if (const auto* actor = CurrentSimContext(); actor && !actor->HasWorldAuthority() &&
        actor->identity.player.load(std::memory_order_acquire) == player && IsUnitLive(player)) {
        return actor->policy.enable_farcaster_warp.load(std::memory_order_relaxed) ? 1U : 0U;
    }
    return IsHostMainPlayer(players, player) ? 1U : 0U;
}

} // namespace mhw_ally
