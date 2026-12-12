#include "mhw_ally/gameplay/ally_interact.h"
#include "mhw_ally/gameplay/ally_interact_internal.h"

#include "mhw_ally/core/ally_state.h"
#include "mhw_ally/core/log.h"
#include "mhw_ally/engine/functions.h"
#include "mhw_ally/engine/globals.h"
#include "mhw_ally/engine/hooks/hud_ui_rvas.h"
#include "mhw_ally/engine/memory.h"
#include "mhw_ally/engine/offsets.h"
#include "mhw_ally/hooks/game_hooks.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <mutex>
#include <unordered_map>

namespace mhw_ally {
namespace {

struct CriticalSectionGuard {
    LPCRITICAL_SECTION cs = nullptr;
    explicit CriticalSectionGuard(LPCRITICAL_SECTION c) : cs(c) {
        if (cs) {
            EnterCriticalSection(cs);
        }
    }
    ~CriticalSectionGuard() {
        if (cs) {
            LeaveCriticalSection(cs);
        }
    }
    CriticalSectionGuard(const CriticalSectionGuard&) = delete;
    CriticalSectionGuard& operator=(const CriticalSectionGuard&) = delete;
};

bool IsWingdrakeMonsterId(std::int32_t emId) {
    // Matches cPopEm::checkMsg5 (0x140EF4E40): Mernos(0x2D), Noios(0x2F), Raphinos(0x31), Barnos(0x35), Cortos(0x55)
    const std::uint32_t shifted = static_cast<std::uint32_t>(emId - 0x2D);
    return shifted < 0x29U && ((0x10000000115ULL >> shifted) & 1ULL) != 0ULL;
}

struct CandidateType {
    AllyInteractKind kind = kInteractNone;
    std::uint32_t mask = MHW_ALLY_INTERACT_MASK_ALL;
};

CandidateType ClassifyCandidate(const LocalPlayerContext& actor, const void* actorPlayer,
                                const void* owner, std::uint32_t priority, std::uint32_t slot) {
    if (IsUnitUGm000(owner)) {
        return {kInteractGather, IsUGm000SlingerNode(owner) ? MHW_ALLY_INTERACT_MASK_SLINGER
                                                           : MHW_ALLY_INTERACT_MASK_GATHER};
    }
    if (IsUnitWedgeBeetle(owner)) return {kInteractWedgeBeetle, MHW_ALLY_INTERACT_MASK_WEDGE_BEETLE};
    if (IsCampWingdrake(owner)) return {kInteractCampWingdrake, MHW_ALLY_INTERACT_MASK_CAMP_WINGDRAKE};
    if (IsStageGimmick(owner)) return {kInteractStageGimmick, kInteractMaskStageGimmick};
    if (IsUnitEnemy(owner)) {
        if (slot == 5U && priority == 0x0BU &&
            IsWingdrakeMonsterId(EngineFn<FnMonsterGetId_t>(g_base, kRvaFnMonsterGetId)(const_cast<void*>(owner)))) {
            return {kInteractWingdrake, MHW_ALLY_INTERACT_MASK_WINGDRAKE};
        }
        if (slot == 2U && (priority == 3U || priority == 7U || priority == 8U)) {
            return {kInteractCarve, MHW_ALLY_INTERACT_MASK_CARVE};
        }
    }
    if (IsUnitUEmDetachParts(owner) && slot == 2U) return {kInteractCarve, MHW_ALLY_INTERACT_MASK_CARVE};
    if (owner && owner == actorPlayer) return {kInteractNone, MHW_ALLY_INTERACT_MASK_ALL};
    return {kInteractNone, actor.CanInteractWorldServices() ? MHW_ALLY_INTERACT_MASK_ALL : 0U};
}

class ActBtnEntries {
public:
    explicit ActBtnEntries(void* actBtn)
        : entries_(static_cast<std::uint8_t*>(actBtn) + kOffSActBtnEntries),
          count_(std::min<std::uint64_t>(CRefAt<std::uint64_t>(actBtn, kOffSActBtnCount), kMaxSActBtnEntries)) {}

    std::uint8_t* operator[](std::uint64_t i) const { return entries_ + i * kStrideSActBtnEntry; }
    std::uint64_t Count() const { return count_; }

    std::uint8_t* Find(std::uint32_t entryId) const {
        for (std::uint64_t i = 0; i < count_; ++i) {
            auto* entry = (*this)[i];
            if (CRefAt<std::uint32_t>(entry, 0x8CU) == entryId) return entry;
        }
        return nullptr;
    }

private:
    std::uint8_t* entries_;
    std::uint64_t count_;
};

LPCRITICAL_SECTION ActBtnCriticalSection(void* actBtn) {
    return reinterpret_cast<LPCRITICAL_SECTION>(static_cast<std::uint8_t*>(actBtn) + kOffSActBtnCS);
}

struct ButtonCandidate {
    std::uint32_t id;
    AllyInteractKind kind;
    float position[3];
};

struct ButtonCursor {
    std::uint64_t previous_count = 0;
    std::array<std::uint32_t, kMaxSActBtnCandidates> previous_ids{};
    std::uint32_t selected = 0;
    std::int32_t cycle = 0;
    float debounce = -1.0f;
};

struct SlotButtons {
    PlayerContextRef owner;
    std::uint64_t epoch = 0;
    std::array<ButtonCandidate, kMaxSActBtnCandidates> pending{};
    std::size_t count = 0;
    ButtonCursor cursor;
    std::unordered_map<std::uint32_t, std::uint16_t> passive_state;
};

std::mutex g_button_mutex;
thread_local bool g_moving_action_buttons = false;
SlotButtons g_buttons[kMaxLocalPlayers];
void* g_button_registry = nullptr;
std::uint64_t g_button_epoch = 1;
PlayerContextRef g_displayed_button_owner;

void ResetButtonRegistry(void* registry) {
    g_button_registry = registry;
    ++g_button_epoch;
    g_displayed_button_owner = {};
    for (auto& bank : g_buttons) bank = {};
    ClearAllWorldInteractCaches();
}

SlotButtons& ButtonsFor(LocalPlayerContext& player, void* registry) {
    if (g_button_registry != registry) ResetButtonRegistry(registry);
    auto& bank = g_buttons[player.identity.slot_id];
    if (bank.owner.Get() != &player) {
        bank = {};
        bank.owner = PlayerContextRef(&player);
        bank.epoch = ++g_button_epoch;
    }
    return bank;
}

std::uint8_t* EntryAt(void* image, std::size_t index) {
    return static_cast<std::uint8_t*>(image) + kOffSActBtnEntries + index * kStrideSActBtnEntry;
}

void AssignButtonEntry(void* destination, const void* source) {
    using Assign = void*(__fastcall*)(void*, const void*);
    EngineFn<Assign>(g_base, kRvaFnActBtnAssignEntry)(destination, source);
}

// Native move uses an isolated ActBtn image. Its entries own native unit
// references and copies of the selection callbacks while the registry can compact.
class ButtonMoveImage {
public:
    ButtonMoveImage() {
        InitializeCriticalSection(&RefAt<CRITICAL_SECTION>(Data(), kOffSActBtnCS));
        RefAt<std::uint8_t>(Data(), 0x30U) = 1;
    }
    ~ButtonMoveImage() {
        Clear();
        DeleteCriticalSection(&RefAt<CRITICAL_SECTION>(Data(), kOffSActBtnCS));
    }
    ButtonMoveImage(const ButtonMoveImage&) = delete;
    ButtonMoveImage& operator=(const ButtonMoveImage&) = delete;

    void* Data() { return image_.data(); }

    void Add(const void* entry, const ButtonCandidate& candidate, FnSActBtnPushCand_t push) {
        auto& count = RefAt<std::uint64_t>(Data(), kOffSActBtnCount);
        auto* copy = EntryAt(Data(), count);
        AssignButtonEntry(copy, entry);
        ++count;
        alignas(16) std::uint8_t passive[0x80U]{};
        RefAt<std::uint32_t>(passive, 0x70U) = candidate.id;
        push(Data(), passive, candidate.position);
        kinds_[count - 1U] = candidate.kind;
    }

    void RestoreCursor(const ButtonCursor& cursor) {
        RefAt<std::uint64_t>(Data(), kOffSActBtnPrevCount) = cursor.previous_count;
        std::memcpy(static_cast<std::uint8_t*>(Data()) + 0x3ABC0U,
                    cursor.previous_ids.data(), sizeof(cursor.previous_ids));
        RefAt<std::int32_t>(Data(), 0x3AC34U) = cursor.cycle;
        RefAt<float>(Data(), 0x3AC38U) = cursor.debounce;
        // Native selection compares entry pointers within this image.
        RefAt<void*>(Data(), kOffSActBtnPrevSelected) = ActBtnEntries(Data()).Find(cursor.selected);
    }

    ButtonCursor Cursor() {
        ButtonCursor result;
        result.previous_count = CRefAt<std::uint64_t>(Data(), kOffSActBtnPrevCount);
        std::memcpy(result.previous_ids.data(), static_cast<std::uint8_t*>(Data()) + 0x3ABC0U,
                    sizeof(result.previous_ids));
        result.cycle = CRefAt<std::int32_t>(Data(), 0x3AC34U);
        result.debounce = CRefAt<float>(Data(), 0x3AC38U);
        if (const auto* entry = CRefAt<void*>(Data(), kOffSActBtnPrevSelected)) {
            result.selected = CRefAt<std::uint32_t>(entry, 0x8CU);
        }
        return result;
    }

    AllyInteractKind SelectedKind() {
        const auto* entry = CRefAt<std::uint8_t*>(Data(), kOffSActBtnPrevSelected);
        return entry ? kinds_[(entry - EntryAt(Data(), 0)) / kStrideSActBtnEntry] : kInteractNone;
    }

    void Clear() {
        const std::uint8_t empty[kStrideSActBtnEntry]{};
        auto& count = RefAt<std::uint64_t>(Data(), kOffSActBtnCount);
        while (count != 0U) AssignButtonEntry(EntryAt(Data(), --count), empty);
        RefAt<std::uint64_t>(Data(), kOffSActBtnCandidateCount) = 0;
        RefAt<std::uint64_t>(Data(), 0x3AAF0U) = 0;
    }

private:
    alignas(16) std::array<std::uint8_t, kOffSActBtnHud + sizeof(void*)> image_{};
    std::array<AllyInteractKind, kMaxSActBtnCandidates> kinds_{};
};

void MoveSlotButtons(void* registry, LocalPlayerContext& player, ButtonMoveImage& image,
                     FnVoidPtr_t move, FnSActBtnPushCand_t push) {
    SimContextScope actor(&player);
    const auto policy = ResolveInteractPolicy(player, player.input.last_frame_input);
    std::uint64_t epoch;
    bool refreshHud = false;
    {
        CriticalSectionGuard entriesLock(ActBtnCriticalSection(registry));
        std::lock_guard<std::mutex> lock(g_button_mutex);
        auto& bank = ButtonsFor(player, registry);
        epoch = bank.epoch;
        if (IsCurrentContextViewFocus() && g_displayed_button_owner.Get() != &player) {
            g_displayed_button_owner = PlayerContextRef(&player);
            refreshHud = true;
        }
        const ActBtnEntries entries(registry);
        const auto end = bank.pending.begin() + bank.count;
        const auto preferred = [&policy, &entries](const ButtonCandidate& candidate) {
            return candidate.kind == policy.preferKind && entries.Find(candidate.id);
        };
        const bool prefer = policy.preferKind != kInteractNone &&
                            std::any_of(bank.pending.begin(), end, preferred);
        for (auto it = bank.pending.begin(); it != end; ++it) {
            if (prefer && it->kind != policy.preferKind) continue;
            auto* entry = entries.Find(it->id);
            if (entry && IsUnitLive(CRefAt<void*>(entry, 0x40U))) image.Add(entry, *it, push);
        }
        bank.count = 0;
        RefAt<void*>(image.Data(), kOffSActBtnHud) = CRefAt<void*>(registry, kOffSActBtnHud);
        image.RestoreCursor(bank.cursor);
    }

    if (refreshHud) {
        if (auto* hud = CRefAt<void*>(image.Data(), kOffSActBtnHud)) {
            EngineFn<FnVoidPtr_t>(g_base, kRvaHookSActBtnHudReset)(hud);
        }
    }
    move(image.Data());
    auto cursor = image.Cursor();
    auto kind = image.SelectedKind();
    image.Clear();

    CriticalSectionGuard entriesLock(ActBtnCriticalSection(registry));
    if (cursor.selected != 0U && !ActBtnEntries(registry).Find(cursor.selected)) {
        cursor = {};
        kind = kInteractNone;
    }
    std::lock_guard<std::mutex> lock(g_button_mutex);
    auto& bank = g_buttons[player.identity.slot_id];
    if (bank.epoch == epoch && bank.owner.Get() == &player) {
        bank.cursor = cursor;
        player.telemetry.last_interact_kind.store(kind, std::memory_order_relaxed);
    }
}

bool CanEvaluatePassive(LocalPlayerContext& player, const void* actorPlayer,
                        void* registry, const void* passive, std::uint32_t id) {
    if (player.ResidesInNativeSingletons()) return true;
    const auto policy = ResolveInteractPolicy(player, player.input.last_frame_input);
    if (policy.mask == 0U) return false;
    const auto* owner = CRefAt<void*>(passive, 8U);
    if (!IsUnitLive(owner)) return false;
    std::uint32_t priority = 0U;
    std::uint32_t slot = 0U;
    {
        CriticalSectionGuard entriesLock(ActBtnCriticalSection(registry));
        const auto* entry = ActBtnEntries(registry).Find(id);
        if (!entry || CRefAt<void*>(entry, 0x40U) != owner) return false;
        priority = CRefAt<std::uint32_t>(entry, 0x80U);
        slot = CRefAt<std::uint32_t>(entry, 0x88U);
    }
    return policy.Allows(ClassifyCandidate(player, actorPlayer, owner, priority, slot).mask);
}

} // namespace

bool IsUnitWedgeBeetle(const void* unit) {
    return IsUnitByDti(unit, kRvaDtiUAnimal036);
}

bool IsUnitUGm000(const void* unit) {
    return IsUnitByDti(unit, kRvaDtiUGm000);
}

bool IsUnitUGm063(const void* unit) {
    if (!unit || !g_base) return false;
    const void* vft = CRefAt<const void*>(unit, 0U);
    if (vft == reinterpret_cast<const void*>(g_base + kRvaVftUGm063) ||
        vft == reinterpret_cast<const void*>(g_base + kRvaVftUGm063_200)) {
        return true;
    }
    return IsUnitByDti(unit, kRvaDtiUGm063);
}

bool IsUnitGimmick(const void* unit) {
    return IsUnitByDti(unit, kRvaDtiUGimmick);
}

bool IsCampWingdrake(const void* unit) {
    return IsUnitUGm063(unit) && CRefAt<std::uint32_t>(unit, kOffUGimmickSpecialType) == 0xA8U;
}

bool IsWorldServiceGimmick(const void* unit) {
    constexpr std::uintptr_t kServiceDtis[] = {
        kRvaDtiUGm001_900, kRvaDtiUGm001_901,
        kRvaDtiUGm004, kRvaDtiUGm005, kRvaDtiUGm006, kRvaDtiUGm007,
        kRvaDtiUGm013, kRvaDtiUGm013Null, kRvaDtiUGm013_009,
        kRvaDtiUGm013_200, kRvaDtiUGm013_202, kRvaDtiUGm013_204,
        kRvaDtiUGm030,
        kRvaDtiUGm900, kRvaDtiUGm901, kRvaDtiUGm902, kRvaDtiUGm903,
        kRvaDtiUGm903_200, kRvaDtiUGm903_201,
        kRvaDtiUGm904, kRvaDtiUGm905, kRvaDtiUGm906, kRvaDtiUGm907, kRvaDtiUGm908,
        kRvaDtiUGmFurniture,
    };
    for (const auto dti : kServiceDtis) {
        if (IsUnitByDti(unit, dti)) return true;
    }
    const auto subtype = CRefAt<std::uint32_t>(unit, 0x8C8U);
    if (subtype == 0x1F7U || subtype == 0x1FBU || subtype == 0x1FFU) return true;
    const auto actionType = CRefAt<std::uint32_t>(unit, 0x910U);
    return actionType == 0x05U || actionType == 0x13U || actionType == 0x14U;
}

bool IsStageGimmick(const void* unit) {
    if (!IsUnitGimmick(unit) || IsUnitUGm000(unit) || IsCampWingdrake(unit) ||
        IsWorldServiceGimmick(unit)) {
        return false;
    }
    return true;
}

bool IsUnitUEmDetachParts(const void* unit) {
    if (!unit || !g_base) return false;
    if (CRefAt<const void*>(unit, 0U) == reinterpret_cast<const void*>(g_base + kRvaVftUEmDetachParts)) {
        return true;
    }
    return IsUnitByDti(unit, kRvaDtiUEmDetachParts);
}

bool IsUnitEnemy(const void* unit) {
    return unit && ((CRefAt<std::uint8_t>(unit, kOffUnitTagBit) >> 1) & 1U) != 0U;
}

bool IsUGm000SlingerNode(const void* gm) {
    // Verified from uGm000 init (0x141CF1390) & uGm000::onMessage (0x141CF31C0):
    // gm+0x281 (field511_0x268.field_0x19) == 1 exclusively marks slinger stone/pod nodes
    // (+0xDC0 = slinger ammo ID 0..0x1D, +0xDD8 = count).
    return CRefAt<std::uint8_t>(gm, 0x281U) == 1U && CRefAt<std::uint32_t>(gm, 0xDC0U) < 0x1EU;
}

LocalPlayerContext* FindInteractionSender(const void* msg, std::uint32_t msgId) {
    if (msgId == 0x2EU) {
        const void* hitInfo = CRefAt<void*>(msg, 0x10U);
        if (!hitInfo) return nullptr;
        const void* overlap = CRefAt<void*>(hitInfo, 0x20U);
        if (auto* ctx = g_players.FindActiveAllyByPlayer(overlap); ctx && IsUnitLive(overlap)) return ctx;
        auto* ctx = g_players.FindAllyByCam(overlap);
        return ctx && IsUnitLive(overlap) ? ctx : nullptr;
    }
    if (msgId == 0x0DU || msgId == 0x0EU || msgId == 0x0FU || msgId == 0x46U) {
        const auto* player = CRefAt<void*>(msg, 8U);
        return IsUnitLive(player) ? g_players.FindActiveAllyByPlayer(player) : nullptr;
    }
    return nullptr;
}

InteractPolicy ResolveInteractPolicy(LocalPlayerContext& ctx, const AllyFrameInput& input) {
    if (input.is_mirror) {
        const void* pad = ReadGlobalPtr(g_base, kRvaGlobalSMhPad);
        if (pad && ((CRefAt<std::uint32_t>(pad, 0xE68U) | CRefAt<std::uint32_t>(pad, 0xE88U)) & 2U) != 0U) {
            return {0U};
        }
    }

    const auto globalMask = ctx.policy.interact_allow_mask.load(std::memory_order_relaxed);
    switch (input.interact_policy) {
    case MHW_ALLY_INTERACT_POLICY_SUPPRESS_ALL:
        return {0U};
    case MHW_ALLY_INTERACT_POLICY_ALLOW_MASK:
        return {input.interact_allow_mask};
    case MHW_ALLY_INTERACT_POLICY_PREFER_KIND:
        return {input.interact_allow_mask != 0U ? input.interact_allow_mask : globalMask,
                input.interact_target_kind};
    default:
        return {ctx.policy.enable_scene_interact.load(std::memory_order_relaxed)
                    ? globalMask & input.interact_allow_mask : 0U};
    }
}

void ResetAllyInteractState(LocalPlayerContext& ctx) {
    ResetAllyInteractQuotas(ctx);
    {
        std::lock_guard<std::mutex> lock(g_button_mutex);
        g_buttons[ctx.identity.slot_id] = {};
    }
    ClearWorldInteractSlot(ctx.identity.slot_id);
    ctx.interact.prev_wedge_beetle = false;
    ctx.interact.prev_wingdrake = false;
}

void UnregisterInteraction(void* registry, void* passive, FnSActBtnUnregister_t original) {
    CriticalSectionGuard entriesLock(ActBtnCriticalSection(registry));
    auto* owner = CRefAt<void*>(passive, 8U);
    const auto id = CRefAt<std::uint32_t>(passive, 0x70U);
    {
        std::lock_guard<std::mutex> lock(g_button_mutex);
        for (auto& bank : g_buttons) {
            auto* end = bank.pending.data() + bank.count;
            auto* tail = std::remove_if(bank.pending.data(), end,
                                        [id](const ButtonCandidate& candidate) { return candidate.id == id; });
            bank.count = static_cast<std::size_t>(tail - bank.pending.data());
            if (bank.cursor.selected == id) bank.cursor = {};
            bank.passive_state.erase(id);
        }
    }
    EraseWorldInteractOwner(owner);
    original(registry, passive);
    if (!IsUnitLive(owner)) return;
    const auto* unit = static_cast<const std::uint8_t*>(owner);
    const void* pick = nullptr;
    if (IsUnitUGm000(unit)) pick = unit + kOffUGm000PopPickData;
    else if (IsUnitEnemy(unit)) pick = unit + kOffUEnemyHagitori + 0xA20U;
    else if (IsUnitUEmDetachParts(unit)) pick = unit + kOffUEmDetachHagitori + 0xA20U;
    if (!pick) return;
    InitializeScenePick(pick);
    g_players.ForEachAlly([&](LocalPlayerContext& ctx) {
        std::lock_guard<std::mutex> lock(ctx.interact.loot_mutex);
        ctx.interact.loot.erase(pick);
    });
}

void RegisterActorPassives(void* controller, FnVoidPtr_t original) {
    void* registry = ReadGlobalPtr(g_base, kRvaGlobalSActBtn);
    auto* player = CRefAt<void*>(controller, 8U);
    auto* owner = IsUnitLive(player) ? g_players.FindByPlayer(player) : nullptr;
    SimContextScope scope(owner, kSimFlagNone, 0.0f, owner != nullptr);
    CriticalSectionGuard lock(registry ? ActBtnCriticalSection(registry) : nullptr);
    original(controller);
}

void* ReadNpcServiceUnlockSave(void* userData) {
    // The NPC's service unlock is shared world state. The surrounding message
    // handler still runs with the interacting player's flags and controller.
    HostSimContextScope host;
    return EngineFn<FnSUserDataGetSave_t>(g_base, kRvaFnSUserDataGetSave)(userData);
}

void ResetInteractionRegistry(void* registry, FnVoidPtr_t original) {
    CriticalSectionGuard entriesLock(ActBtnCriticalSection(registry));
    {
        std::lock_guard<std::mutex> lock(g_button_mutex);
        ResetButtonRegistry(registry);
    }
    original(registry);
}

std::uint32_t RegisterInteraction(void* registry, std::uint32_t priority, std::uint32_t slot,
                                  void* owner, RegisterInteractionFn original) {
    CriticalSectionGuard entriesLock(ActBtnCriticalSection(registry));
    return original(registry, priority, slot, owner);
}

void ObserveInteractionActions(LocalPlayerContext& ctx, void* ally) {
    if (!ally || !IsUnitLive(ally) || CRefAt<char>(ally, kOffUPlayerIsHubMode) != 0 ||
        EngineFn<FnUPlayerU8_t>(g_base, kRvaFnUPlayerIsDead)(ally) != 0U) {
        return;
    }

    // Track Wingdrake hitch & Wedge Beetle grapple rising-edge telemetry regardless of policy.
    void* lifeRideEm = CRefAt<void*>(ally, kOffUPlayerLifeRideEm);
    const bool ridingWingdrake = IsUnitLive(lifeRideEm);
    if (ridingWingdrake && !ctx.interact.prev_wingdrake) {
        ctx.telemetry.scene_wingdrake_rides.fetch_add(1, std::memory_order_relaxed);
        Logf("[INTERACT] Ally hitched onto Wingdrake (%p)!", lifeRideEm);
    }
    ctx.interact.prev_wingdrake = ridingWingdrake;

    const std::uint32_t curTarzanMode = CRefAt<std::uint32_t>(ally, 0xE5C0U);
    void* curTarzanGm = CRefAt<void*>(ally, 0xE4F0U);
    const bool swingingBeetle = (curTarzanMode == 1U) && IsUnitLive(curTarzanGm);
    if (swingingBeetle && !ctx.interact.prev_wedge_beetle) {
        ctx.telemetry.scene_wedge_beetles.fetch_add(1, std::memory_order_relaxed);
        Logf("[INTERACT] Ally grappled Wedge Beetle (%p)!", curTarzanGm);
    }
    ctx.interact.prev_wedge_beetle = swingingBeetle;
}

void QueueInteraction(void* registry, void* passive, const float* position) {
    auto* scoped = CurrentSimContext();
    auto& actor = scoped ? *scoped : g_players.Host();
    const auto policy = ResolveInteractPolicy(actor, actor.input.last_frame_input);
    if (policy.mask == 0U) return;

    const auto id = CRefAt<std::uint32_t>(passive, 0x70U);
    auto* owner = CRefAt<void*>(passive, 8U);
    if (id == 0U || !IsUnitLive(owner)) return;

    CriticalSectionGuard entriesLock(ActBtnCriticalSection(registry));
    const auto* entry = ActBtnEntries(registry).Find(id);
    if (!entry || CRefAt<void*>(entry, 0x40U) != owner) return;

    const void* actorPlayer = actor.IsHost()
        ? GetHostMainPlayer(ReadGlobalPtr(g_base, kRvaGlobalSPlayer))
        : actor.identity.player.load(std::memory_order_acquire);
    const auto type = ClassifyCandidate(
        actor, actorPlayer, owner, CRefAt<std::uint32_t>(entry, 0x80U), CRefAt<std::uint32_t>(entry, 0x88U));
    if (!policy.Allows(type.mask)) return;
    std::lock_guard<std::mutex> lock(g_button_mutex);
    auto& bank = ButtonsFor(actor, registry);
    if (bank.count == bank.pending.size()) return;
    if (std::any_of(bank.pending.begin(), bank.pending.begin() + bank.count,
                    [id](const ButtonCandidate& candidate) { return candidate.id == id; })) return;
    bank.pending[bank.count++] = {id, type.kind, {position[0], position[1], position[2]}};
}

void MoveInteractionSlots(void* registry, FnVoidPtr_t move, FnSActBtnPushCand_t push) {
    // Serialize successive ticks without preventing callbacks from queuing more entries.
    SimContextScope tick(&g_players.Host());
    if (g_moving_action_buttons) return;
    struct Moving {
        Moving() { g_moving_action_buttons = true; }
        ~Moving() { g_moving_action_buttons = false; }
    } moving;
    // Keep the large native layout outside the engine's job stacks.
    const auto image = std::make_unique<ButtonMoveImage>();
    MoveSlotButtons(registry, g_players.Host(), *image, move, push);
    g_players.ForEachActiveAlly([&](LocalPlayerContext& actor) {
        MoveSlotButtons(registry, actor, *image, move, push);
    });
}

void CheckInteractionPassive(void* passive, FnVoidPtr_t original) {
    auto* registry = ReadGlobalPtr(g_base, kRvaGlobalSActBtn);
    const auto id = CRefAt<std::uint32_t>(passive, 0x70U);
    const auto check = [&](LocalPlayerContext& player) {
        auto* actor = player.identity.player.load(std::memory_order_acquire);
        if (player.IsHost()) {
            actor = GetHostMainPlayer(ReadGlobalPtr(g_base, kRvaGlobalSPlayer));
        }
        if (!IsUnitLive(actor)) return;
        if (!CanEvaluatePassive(player, actor, registry, passive, id)) {
            if (!player.ResidesInNativeSingletons()) {
                std::lock_guard<std::mutex> lock(g_button_mutex);
                auto& bank = g_buttons[player.identity.slot_id];
                if (bank.owner.Get() == &player) bank.passive_state.erase(id);
            }
            return;
        }
        SimContextScope scope(&player);
        if (player.ResidesInNativeSingletons()) {
            original(passive);
            return;
        }
        alignas(16) std::uint8_t localPassive[0x80U];
        std::memcpy(localPassive, passive, sizeof(localPassive));
        std::uint64_t epoch;
        {
            std::lock_guard<std::mutex> lock(g_button_mutex);
            auto& bank = ButtonsFor(player, registry);
            epoch = bank.epoch;
            const auto it = bank.passive_state.find(id);
            RefAt<std::uint16_t>(localPassive, 0x7AU) = it == bank.passive_state.end() ? 0U : it->second;
        }
        original(localPassive);
        CriticalSectionGuard entriesLock(ActBtnCriticalSection(registry));
        std::lock_guard<std::mutex> lock(g_button_mutex);
        auto& bank = g_buttons[player.identity.slot_id];
        if (bank.epoch == epoch && bank.owner.Get() == &player && ActBtnEntries(registry).Find(id)) {
            bank.passive_state[id] = CRefAt<std::uint16_t>(localPassive, 0x7AU);
        }
    };

    if (!registry || id == 0U) {
        original(passive);
    } else if (auto* actor = CurrentSimContext()) {
        check(*actor);
    } else {
        check(g_players.Host());
        g_players.ForEachActiveAlly(check);
    }
}

void RunActorInteraction(void* action, FnVoidPtr_t original) {
    const auto* player = CRefAt<void*>(action, 0x28U);
    auto* actor = IsUnitLive(player) ? g_players.FindByPlayer(player) : nullptr;
    SimContextScope scope(actor, kSimFlagNone, 0.0f, actor != nullptr);
    original(action);
}

void CancelInteraction(void* buttonMessage, FnVoidPtr_t original) {
    auto* player = CRefAt<void*>(buttonMessage, kOffCBtnMsgPlayerPtr);
    auto* owner = IsUnitLive(player) ? g_players.FindByPlayer(player) : nullptr;
    SimContextScope scope(owner);
    SourceContextScope source(owner);
    original(buttonMessage);
}

} // namespace mhw_ally
