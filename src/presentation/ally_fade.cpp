#include "mhw_ally/presentation/ally_fade.h"

#include "mhw_ally/core/ally_state.h"
#include "mhw_ally/core/hook_engine.h"
#include "mhw_ally/engine/functions.h"
#include "mhw_ally/engine/globals.h"
#include "mhw_ally/engine/memory.h"

namespace mhw_ally {
namespace {

constexpr std::size_t kFadeCompletion = 0x18U;
constexpr std::size_t kFadeChannels[] = {0x38U, 0x1E8U, 0x398U};
constexpr std::uint32_t kFadeModes[] = {2U, 4U, 0U};
constexpr std::size_t kDeathFadeChannel = 0x1E8U;

struct PlayerFade {
    alignas(16) std::array<std::uint8_t, 0x560U> native{};
    PlayerContextRef owner;
    bool constructed = false;
    std::array<std::uint8_t, 15> padding{};
};

struct DeathActionScope {
    explicit DeathActionScope(const void* action) noexcept;
    ~DeathActionScope();
    const void* previous;
};

std::recursive_mutex g_player_fade_mutex;
std::array<PlayerFade, kMaxLocalPlayers> g_player_fades;
thread_local const void* g_death_action = nullptr;

bool IsNativeFadeChannel(const void* fade) {
    const auto* system = static_cast<const std::uint8_t*>(ReadGlobalPtr(g_base, kRvaGlobalSFade));
    if (!system) return false;
    for (const auto offset : kFadeChannels) {
        if (fade == system + offset) return true;
    }
    return false;
}

DeathActionScope::DeathActionScope(const void* action) noexcept : previous(g_death_action) {
    g_death_action = action;
}

DeathActionScope::~DeathActionScope() { g_death_action = previous; }

void Retire(PlayerFade& bank) {
    // A stale generation can still own live native references.
    if (!bank.constructed) return;
    for (const auto offset : kFadeChannels) {
        auto* fade = bank.native.data() + offset;
        EngineFn<FnVoidPtr_t>(g_base, kRvaFnCFadeStop)(fade);
        EngineFn<FnVoidPtr_t>(g_base, kRvaFnCFadeDestroy)(fade);
    }
    bank = {};
}

PlayerFade& FadeFor(LocalPlayerContext& owner) {
    auto& bank = g_player_fades[owner.identity.slot_id];
    if (bank.owner.Get() == &owner) return bank;
    Retire(bank);

    using Construct = void*(__fastcall*)(void*);
    using Configure = void(__fastcall*)(void*, std::uint32_t);
    for (std::size_t i = 0; i < std::size(kFadeChannels); ++i) {
        auto* fade = bank.native.data() + kFadeChannels[i];
        EngineFn<Construct>(g_base, kRvaFnCFadeConstruct)(fade);
        EngineFn<Configure>(g_base, kRvaFnCFadeConfigure)(fade, kFadeModes[i]);
    }
    RefAt<float>(bank.native.data(), 0x548U) = -1.0f;
    bank.owner = PlayerContextRef(&owner);
    bank.constructed = true;
    return bank;
}

} // namespace

std::uint8_t RunDeathAction(void* action, FnUPlayerU8_t original) {
    auto* owner = g_players.FindByPlayer(action ? CRefAt<void*>(action, 0x28U) : nullptr);
    SimContextScope scope(owner);
    DeathActionScope actionScope(action);
    return original(action);
}

void* PlayerFadeSystem(LocalPlayerContext* owner) {
    if (!owner || owner->ResidesInNativeSingletons() || !g_players.AnyNonIdleAlly() ||
        !g_hooks_ok.load(std::memory_order_acquire)) {
        return ReadGlobalPtr(g_base, kRvaGlobalSFade);
    }
    std::lock_guard<std::recursive_mutex> lock(g_player_fade_mutex);
    return FadeFor(*owner).native.data();
}

void StartPlayerBlendFade(void* fade, float duration, float hold, float release,
                          std::uint32_t startEase, std::uint32_t endEase, FnCFadeStart_t original) {
    std::lock_guard<std::recursive_mutex> lock(g_player_fade_mutex);
    if (g_death_action) {
        auto* system = PlayerFadeSystem(CurrentSimContext());
        if (system) fade = static_cast<std::uint8_t*>(system) + kDeathFadeChannel;
    } else if (IsNativeFadeChannel(fade)) {
        if (const auto* actor = CurrentSimContext(); actor && !actor->ResidesInNativeSingletons()) {
            return;
        }
    }
    original(fade, duration, hold, release, startEase, endEase);
}

void StartPlayerLinearFade(void* fade, float duration, std::uint32_t easing, FnLinearFade_t original) {
    std::lock_guard<std::recursive_mutex> lock(g_player_fade_mutex);
    if (IsCurrentContextViewFocus()) original(fade, duration, easing);
}

extern "C" std::uint8_t __fastcall ReadDeathFadeCompletion(const void* fadeSystem) {
    DetourActiveGuard guard;
    if (g_death_action && CurrentSimContext()) fadeSystem = PlayerFadeSystem(CurrentSimContext());
    return CRefAt<std::uint8_t>(fadeSystem, kDeathFadeChannel + kFadeCompletion);
}

void TickPlayerFades(void* nativeFade) {
    const auto* fadeSystem = ReadGlobalPtr(g_base, kRvaGlobalSFade);
    if (!fadeSystem || nativeFade != static_cast<const std::uint8_t*>(fadeSystem) + kDeathFadeChannel) return;
    HostSimContextScope frame;
    std::lock_guard<std::recursive_mutex> lock(g_player_fade_mutex);
    const auto move = EngineFn<FnVoidPtr_t>(g_base, kRvaFnSFadeMove);
    for (auto& bank : g_player_fades) {
        auto* owner = bank.owner.Get();
        if (!owner) {
            Retire(bank);
            continue;
        }
        SimContextScope scope(owner);
        move(bank.native.data());
    }
}

bool ShouldDrawPlayerFade(const void* imagePlane, const LocalPlayerContext* view) {
    std::lock_guard<std::recursive_mutex> lock(g_player_fade_mutex);
    for (const auto& bank : g_player_fades) {
        for (const auto offset : kFadeChannels) {
            if (CRefAt<void*>(bank.native.data(), offset) != imagePlane) continue;
            return bank.owner.Get() == view;
        }
    }
    if (view && !view->ResidesInNativeSingletons()) {
        if (const auto* system = static_cast<const std::uint8_t*>(ReadGlobalPtr(g_base, kRvaGlobalSFade))) {
            for (const auto offset : kFadeChannels) {
                if (CRefAt<void*>(system, offset) == imagePlane) return false;
            }
        }
    }
    return true;
}

void RetirePlayerFade(LocalPlayerContext& owner) {
    SimContextScope scope(&owner);
    std::lock_guard<std::recursive_mutex> lock(g_player_fade_mutex);
    Retire(g_player_fades[owner.identity.slot_id]);
}

} // namespace mhw_ally
