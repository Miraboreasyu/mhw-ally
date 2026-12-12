#include "mhw_ally/gameplay/ally_fishing.h"

#include "mhw_ally/hooks/game_hooks.h"
#include "mhw_ally/core/ally_state.h"
#include "mhw_ally/core/player_context.h"
#include "mhw_ally/engine/functions.h"
#include "mhw_ally/engine/globals.h"
#include "mhw_ally/engine/memory.h"
#include "mhw_ally/engine/offsets.h"

#include <array>
#include <mutex>

namespace mhw_ally {
namespace {

constexpr std::size_t kLure = 0xDC8U;
constexpr std::size_t kCastScalar = 0x1050U;
constexpr std::size_t kLineState = 0x1054U;
constexpr std::size_t kHooked = 0x1055U;
constexpr std::size_t kVibrate = 0x1056U;

struct FishingBank {
    PlayerContextRef owner;
    std::uint32_t scalar = 0;
    std::uint8_t state = 2;
    std::uint8_t hooked = 0;
    std::uint8_t vibration = 0;
};

struct Angler {
    PlayerContextRef owner;
    void* controller = nullptr;
    void* lure = nullptr;
};

std::recursive_mutex g_fishing_mutex;
FishingBank g_fishing_banks[kMaxLocalPlayers];
Angler g_angler;

FishingBank& FishingFor(LocalPlayerContext& owner) {
    auto& bank = g_fishing_banks[owner.identity.slot_id];
    if (bank.owner.Get() != &owner) {
        bank = {};
        bank.owner = PlayerContextRef(&owner);
    }
    return bank;
}

LocalPlayerContext* FindAngler() {
    auto* owner = g_angler.owner.Get();
    if (!owner) return nullptr;
    const auto* player = owner->identity.player.load(std::memory_order_acquire);
    if (!IsUnitLive(player) || ResolveLocalPlMaster(*owner, player) != g_angler.controller) return nullptr;
    if (g_angler.lure &&
        (CRefAt<void*>(g_angler.controller, kLure) != g_angler.lure || !IsUnitLive(g_angler.lure))) return nullptr;
    return owner;
}

LocalPlayerContext* FishingOwner() {
    std::lock_guard<std::recursive_mutex> lock(g_fishing_mutex);
    return FindAngler();
}

void LoadFishingControl(void* fishing, const FishingBank& bank) {
    RefAt<std::uint32_t>(fishing, kCastScalar) = bank.scalar;
    RefAt<std::uint8_t>(fishing, kLineState) = bank.state;
    RefAt<std::uint8_t>(fishing, kHooked) = bank.hooked;
    RefAt<std::uint8_t>(fishing, kVibrate) = bank.vibration;
}

void SaveFishingControl(const void* fishing, FishingBank& bank) {
    bank.scalar = CRefAt<std::uint32_t>(fishing, kCastScalar);
    bank.state = CRefAt<std::uint8_t>(fishing, kLineState);
    bank.hooked = CRefAt<std::uint8_t>(fishing, kHooked);
    bank.vibration = CRefAt<std::uint8_t>(fishing, kVibrate);
}

LocalPlayerContext* FishingControllerOwner(void* controller) {
    if (auto* owner = g_players.FindByCtrl(controller)) return owner;
    const auto* player = CRefAt<void*>(controller, kOffPlMasterPlayerPtr);
    return IsUnitLive(player) ? g_players.FindByPlayer(player) : nullptr;
}

} // namespace

void CastFishingLine(void* controller, FnVoidPtr_t original) {
    auto* owner = FishingControllerOwner(controller);
    auto* fishing = ReadGlobalPtr(g_base, kRvaGlobalSFishing);
    if (!owner || !fishing) {
        original(controller);
        return;
    }
    SimContextScope actor(owner);
    std::lock_guard<std::recursive_mutex> lock(g_fishing_mutex);
    auto* current = FindAngler();
    if (current && current != owner) return;
    auto& bank = FishingFor(*owner);
    if (!current) {
        g_angler = {PlayerContextRef(owner), controller, nullptr};
        LoadFishingControl(fishing, bank);
    }
    original(controller);
    SaveFishingControl(fishing, bank);
    auto* lure = CRefAt<void*>(controller, kLure);
    if (IsUnitLive(lure)) g_angler.lure = lure;
    else g_angler = {};
}

void ReleaseFishingLine(void* controller, FnVoidPtr_t original) {
    auto* owner = FishingControllerOwner(controller);
    SimContextScope actor(owner, kSimFlagNone, 0.0f, owner != nullptr);
    std::lock_guard<std::recursive_mutex> lock(g_fishing_mutex);
    original(controller);
    if (g_angler.controller == controller) {
        g_angler = {};
        if (owner) FishingFor(*owner) = {};
    }
}

void PrepareFishingCast(void* controller) {
    auto* fishing = ReadGlobalPtr(g_base, kRvaGlobalSFishing);
    auto* owner = FishingControllerOwner(controller);
    std::lock_guard<std::recursive_mutex> lock(g_fishing_mutex);
    if (owner) {
        auto& bank = FishingFor(*owner);
        bank.scalar = CRefAt<std::uint32_t>(controller, 0x4938U);
        bank.state = 0U;
        if (fishing && FindAngler() == owner) LoadFishingControl(fishing, bank);
    } else if (fishing && !FindAngler()) {
        RefAt<std::uint32_t>(fishing, kCastScalar) = CRefAt<std::uint32_t>(controller, 0x4938U);
        RefAt<std::uint8_t>(fishing, kLineState) = 0U;
    }
}

void SetFishingHooked(void* fishing) {
    auto* owner = CurrentSimContext();
    std::lock_guard<std::recursive_mutex> lock(g_fishing_mutex);
    if (!owner) owner = &g_players.Host();
    FishingFor(*owner).hooked = 1U;
    if (auto* angler = FindAngler(); !angler || angler == owner) {
        RefAt<std::uint8_t>(fishing, kHooked) = 1U;
    }
}

void* ResolveFishingPlayer(void* players) {
    auto* owner = CurrentSimContext();
    if (!owner) owner = FishingOwner();
    if (owner) {
        auto* player = owner->identity.player.load(std::memory_order_acquire);
        if (IsUnitLive(player)) return player;
    }
    return GetHostMainPlayer(players);
}

std::uint8_t UpdateFishingFish(void* fish, FnUPlayerU8_t original) {
    const PlayerContextRef owner(FishingOwner());
    SimContextScope actor(owner.Get(), kSimFlagNone, 0.0f, owner.Get() != nullptr);
    std::lock_guard<std::recursive_mutex> lock(g_fishing_mutex);
    return original(fish);
}

void RunFishingPulse(void* fishing, std::uint8_t vibration, void(__fastcall* original)(void*, std::uint8_t)) {
    auto* owner = FishingOwner();
    SimContextScope actor(owner, kSimFlagNone, 0.0f, owner != nullptr);
    original(fishing, vibration);
}

void ApplyFishingProfile(void* fishing, const void* profile, void(__fastcall* original)(void*, const void*)) {
    auto* owner = FishingOwner();
    SimContextScope actor(owner, kSimFlagNone, 0.0f, owner != nullptr);
    original(fishing, profile);
}

void ResetFishingStage() {
    std::lock_guard<std::recursive_mutex> lock(g_fishing_mutex);
    g_angler = {};
    for (auto& bank : g_fishing_banks) bank = {};
}

} // namespace mhw_ally
