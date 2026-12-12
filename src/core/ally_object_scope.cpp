#include "mhw_ally/core/ally_object_scope.h"

#include "mhw_ally/core/ally_state.h"
#include "mhw_ally/hooks/game_hooks.h"
#include "mhw_ally/engine/functions.h"
#include "mhw_ally/engine/globals.h"
#include "mhw_ally/engine/memory.h"
#include "mhw_ally/engine/offsets.h"

#include <limits>
#include <utility>

namespace mhw_ally {
namespace {

constexpr std::size_t kClosureShell = 0x18U;
// The native clone copies callback and shell pointers and four flag bytes.
// The intervening dword is padding in both serial closures.
constexpr std::size_t kClosureSource = 0x14U;
constexpr std::uintptr_t kArrowClosure = 0x20E5D50U;
constexpr std::uintptr_t kSlingerClosure = 0x20FE7F0U;

struct ClosureSource {
    PlayerContextRef owner;
    std::uint32_t token = 0;
};

std::mutex g_closure_source_lock;
std::array<ClosureSource, kMaxLocalPlayers> g_closure_sources;
std::uint32_t g_last_closure_token = 0;

struct DeferredSource {
    PlayerContextRef owner;
    bool captured;
};

thread_local DeferredSource g_deferred_source{};
thread_local const void* g_scheduling_shell = nullptr;
thread_local void* g_hit_receiver = nullptr;

std::uint32_t MessageId(void* message) {
    using GetId = std::uint32_t(__fastcall*)(void*);
    return message ? reinterpret_cast<GetId>(CRefAt<void**>(message, 0U)[1])(message) : 0U;
}

std::uint32_t CaptureClosureSource(LocalPlayerContext* owner) {
    if (!owner) return 0;
    std::lock_guard<std::mutex> lock(g_closure_source_lock);
    auto& entry = g_closure_sources[owner->identity.slot_id];
    if (entry.owner.Get() != owner) {
        if (g_last_closure_token == std::numeric_limits<std::uint32_t>::max()) return 0;
        entry = {PlayerContextRef(owner), ++g_last_closure_token};
    }
    return entry.token;
}

PlayerContextRef ResolveClosureSource(std::uint32_t token) {
    if (!token) return {};
    std::lock_guard<std::mutex> lock(g_closure_source_lock);
    for (const auto& entry : g_closure_sources) {
        if (entry.token == token) return entry.owner;
    }
    return {};
}

} // namespace

LocalPlayerContext* FindLiveLocalActor(const void* player) noexcept {
    auto* owner = g_players.FindByPlayer(player);
    const PlayerContextRef generation(owner);
    if (!owner || (!owner->ResidesInNativeSingletons() && !owner->IsActive()) || !IsUnitLive(player) ||
        (CRefAt<std::uint8_t>(player, kOffUnitTagBit) & 1U) == 0U) return nullptr;
    return generation.Get();
}

LocalPlayerContext* FindObjectActor(const void* object) noexcept {
    if (!IsUnitLive(object)) return nullptr;
    auto* owner = g_players.FindOwnerContext(object);
    if (!owner) return nullptr;
    const auto* player = owner->IsHost()
        ? GetHostMainPlayer(ReadGlobalPtr(g_base, kRvaGlobalSPlayer))
        : owner->identity.player.load(std::memory_order_acquire);
    return FindLiveLocalActor(player);
}

LocalPlayerContext* FindWeaponInitActor(const void* weapon) noexcept {
    auto* player = CRefAt<void*>(weapon, 0x998U);
    if (!player) player = CRefAt<void*>(weapon, kOffWeaponOwnerPtr);
    if (auto* owner = FindInitializingActor(player)) return owner;
    return FindObjectActor(weapon);
}

LocalPlayerContext* FindInitializingActor(const void* player) noexcept {
    if (auto* actor = FindLiveLocalActor(player)) return actor;
    auto* owner = g_players.FindAllyByPlayer(player);
    const PlayerContextRef generation(owner);
    if (!owner || owner->identity.state.load(std::memory_order_acquire) != kStateWaitingInit ||
        !IsUnitLive(player) || (CRefAt<std::uint8_t>(player, kOffUnitTagBit) & 1U) == 0U) return nullptr;
    return generation.Get();
}

LocalPlayerContext* FindShellOwner(const void* shell) noexcept {
    return IsUnitLive(shell) ? FindObjectActor(CRefAt<void*>(shell, kOffUShellOwnerPlayer)) : nullptr;
}

LocalPlayerContext* FindShellSource(const void* shell) noexcept {
    if (!IsUnitLive(shell)) return nullptr;
    const auto* collision = CRefAt<void*>(shell, kOffUShellObjColl);
    if (collision) {
        if (auto* source = FindObjectActor(CRefAt<void*>(collision, kOffShellObjCollSource))) return source;
    }
    return FindShellOwner(shell);
}

LocalPlayerContext* FindHitSource(void* hit) noexcept {
    return hit ? FindObjectActor(EngineFn<FnSPlayerGetMainPlayer_t>(g_base, kRvaFnHitInfoSource)(hit)) : nullptr;
}

LocalPlayerContext* FindCollisionRecipient(void* message) noexcept {
    if (MessageId(message) != 0x35U) return nullptr;
    const auto* hit = CRefAt<void*>(message, 0x10U);
    return hit ? FindLiveLocalActor(CRefAt<void*>(hit, 0x20U)) : nullptr;
}

ObjectContextScope::ObjectContextScope(LocalPlayerContext* actor, LocalPlayerContext* source) noexcept
    : executor_(actor), source_(source), damage_source_(source) {}

ShellScheduleScope::ShellScheduleScope(const void* shell) noexcept
    : previous_(std::exchange(g_scheduling_shell, shell)) {}

ShellScheduleScope::~ShellScheduleScope() {
    g_scheduling_shell = previous_;
}

void RunObjectTick(void* object, FnVoidPtr_t original, ObjectBoundary boundary) {
    const bool shell = boundary == ObjectBoundary::Shell || boundary == ObjectBoundary::ShellSchedule;
    auto* owner = boundary == ObjectBoundary::WeaponInit ? FindWeaponInitActor(object)
        : shell ? FindShellOwner(object) : FindObjectActor(object);
    auto* source = shell ? FindShellSource(object) : owner;
    ObjectContextScope scope(owner ? owner : source, source);
    ShellScheduleScope scheduling(boundary == ObjectBoundary::ShellSchedule ? object : g_scheduling_shell);
    original(object);
}

void RunObjectMessage(void* object, void* message, FnUnitOnMessage_t original) {
    auto* owner = FindObjectActor(object);
    MessageContextScope recipient(FindCollisionRecipient(message), owner);
    ObjectContextScope context(owner, owner);
    original(object, message);
}

void RunCollisionMessage(void* object, void* message, FnUnitOnMessage_t original, ObjectBoundary boundary) {
    const bool shell = boundary == ObjectBoundary::ShellSource || boundary == ObjectBoundary::ShellRecipient ||
                       boundary == ObjectBoundary::ShellHit;
    auto* owner = shell ? FindShellOwner(object) : nullptr;
    auto* source = shell ? FindShellSource(object) : nullptr;
    auto* recipient = FindCollisionRecipient(message);
    if (boundary == ObjectBoundary::ShellHit && MessageId(message) == 0x08U) {
        source = FindHitSource(CRefAt<void*>(message, 0x18U));
    }
    if (boundary == ObjectBoundary::GimmickRecipient && MessageId(message) == 0x35U) {
        const auto* hit = CRefAt<void*>(message, 0x10U);
        if (hit && CRefAt<std::uint32_t>(hit, 0x58U) - 4U <= 4U) {
            if (auto* actor = FindLiveLocalActor(CRefAt<void*>(hit, 0x08U))) recipient = actor;
        }
    }
    auto* executor = boundary == ObjectBoundary::ShellSource ? (owner ? owner : source)
        : boundary == ObjectBoundary::ShellHit ? source : (recipient ? recipient : source);
    MessageContextScope delivery(recipient, source);
    ObjectContextScope scope(executor, source);
    original(object, message);
}

std::uint64_t RunActorHitEffect(void* enemy, void* hit, FnActorHitEffect original) {
    auto* source = FindHitSource(hit);
    ObjectContextScope scope(source, source);
    const auto previous = std::exchange(g_hit_receiver, enemy);
    const auto result = original(enemy, hit);
    g_hit_receiver = previous;
    return result;
}

bool IsWorldHitSource(const void* player) {
    auto* source = CurrentSourceContext();
    if (!source || source != FindLiveLocalActor(player)) return false;
    if (source->HasWorldAuthority()) return true;
    return EngineFn<FnUEnemyWasCreatedByMe_t>(g_base, kRvaFnUEnemyWasCreatedByMe)(g_hit_receiver);
}

void SendActorHitReaction(void* enemy, std::uint32_t record) {
    auto* source = CurrentSourceContext();
    if (source && !source->HasNetworkAuthority()) return;
    using Send = void(__fastcall*)(void*, std::uint32_t);
    EngineFn<Send>(g_base, kRvaFnSendMonsterHitReaction)(enemy, record);
}

void* CloneShellClosure(const void* from, void* to, FnCloneShellClosure original) {
    auto* result = original(from, to);
    const auto* shell = CRefAt<void*>(from, kClosureShell);
    const auto target = CRefAt<std::uintptr_t>(from, 0x08U) - g_base;
    if (target == kArrowClosure || target == kSlingerClosure) {
        const auto token = shell == g_scheduling_shell
            ? CaptureClosureSource(FindShellOwner(shell)) : CRefAt<std::uint32_t>(from, kClosureSource);
        RefAt<std::uint32_t>(result, kClosureSource) = token;
    }
    return result;
}

void InvokeShellClosure(void* closure, void* arg2, void* arg3, void* arg4, void* arg5,
                        FnInvokeShellClosure original) {
    const auto target = CRefAt<std::uintptr_t>(closure, 0x08U) - g_base;
    if (target != kArrowClosure && target != kSlingerClosure) {
        original(closure, arg2, arg3, arg4, arg5);
        return;
    }
    const auto* shell = CRefAt<void*>(closure, kClosureShell);
    const auto token = CRefAt<std::uint32_t>(closure, kClosureSource);
    auto captured = ResolveClosureSource(token);
    if (captured.Get() != FindShellOwner(shell)) captured = {};
    struct Restore {
        DeferredSource previous;
        ~Restore() { g_deferred_source = previous; }
    } restore{std::exchange(g_deferred_source, {captured, token != 0U})};
    auto* source = captured.Get();
    ObjectContextScope scope(source, source);
    original(closure, arg2, arg3, arg4, arg5);
}

bool IsDeferredShellSource(const void* player) noexcept {
    if (g_deferred_source.captured) {
        const auto* source = g_deferred_source.owner.Get();
        return source && source == FindLiveLocalActor(player);
    }
    return IsHostMainPlayer(ReadGlobalPtr(g_base, kRvaGlobalSPlayer), player);
}

void DeliverFloatShellGrant(void* effects, std::int32_t effect, std::int32_t strength, std::uint8_t apply,
                            void* sourceData, std::uint32_t weaponType) {
    auto* recipient = CurrentRecipientContext();
    SimContextScope executor(recipient, kSimFlagNone, 0.0f, recipient != nullptr);
    using Grant = void(__fastcall*)(void*, std::int32_t, std::int32_t, std::uint8_t, void*, std::uint32_t);
    EngineFn<Grant>(g_base, kRvaFnFloatShellGrantEffect)(effects, effect, strength, apply, sourceData, weaponType);
}

} // namespace mhw_ally
