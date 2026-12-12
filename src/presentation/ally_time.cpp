#include "mhw_ally/presentation/ally_time.h"

#include "mhw_ally/presentation/ally_presentation.h"
#include "mhw_ally/core/ally_state.h"
#include "mhw_ally/engine/functions.h"
#include "mhw_ally/engine/globals.h"
#include "mhw_ally/engine/hooks/camera_render_rvas.h"
#include "mhw_ally/engine/memory.h"

#include <algorithm>
#include <mutex>
#include <optional>

namespace mhw_ally {
namespace {

constexpr std::size_t kEffectEntryCount = 0x40U;
constexpr std::size_t kEffectRefsPerEntry = 4U;
constexpr std::size_t kEffectCount = kEffectEntryCount * kEffectRefsPerEntry;
constexpr std::size_t kEffectRefStride = 0x18U;
constexpr std::size_t kEffectParameter = 0x580U;
constexpr std::size_t kEffectParent = 0x138U;
constexpr std::size_t kEffectModes = 0x1890U;
constexpr std::size_t kEffectScale = 0x18E4U;
constexpr std::size_t kEffectBlend = 0x18F4U;

struct EffectRef {
    void* unit = nullptr;
    void* parent = nullptr;

    bool operator==(const EffectRef& other) const {
        return unit == other.unit && parent == other.parent;
    }
};

struct EffectValue {
    EffectRef ref;
    float value = 0.0f;
};

struct OwnedEffectValue {
    alignas(void*) std::array<std::uint8_t, kEffectRefStride> handle{};
    void* parent = nullptr;
    float value = 0.0f;

    EffectRef Get() const {
        return {CRefAt<void*>(handle.data(), 0U), parent};
    }

    void Set(EffectRef ref, float parameter) {
        if (Get().unit != ref.unit) {
            auto* manager = EngineFn<FnCUnitRefGetMgr_t>(g_base, kRvaFnCUnitRefGetMgr)();
            EngineFn<FnCUnitRefAssign_t>(g_base, kRvaFnCUnitRefAssign)(manager, ref.unit, handle.data());
        }
        parent = ref.parent;
        value = parameter;
    }
};

struct TimeEffectRequest {
    PlayerContextRef owner;
    bool fading_out = false;
    bool active = false;
    float blend = 1.0f;
    std::array<OwnedEffectValue, kEffectCount> output{};
};

struct StageEffects {
    const void* time = nullptr;
    std::uint32_t stage = 0;
    std::uint32_t variant = 0;

    bool operator==(const StageEffects& other) const {
        return time == other.time && stage == other.stage && variant == other.variant;
    }
};

std::mutex g_time_effect_mutex;
std::array<TimeEffectRequest, kMaxLocalPlayers> g_time_requests;
std::array<EffectValue, kEffectCount> g_time_output;
PlayerContextRef g_presented_owner;
std::optional<std::uint32_t> g_presented_slot;
void* g_last_time_system = nullptr;
StageEffects g_stage_effects;

EffectRef EffectAt(const void* time, std::size_t index) {
    if (CRefAt<std::uint8_t>(time, kEffectModes + index / kEffectRefsPerEntry) != 2U) return {};
    auto* unit = CRefAt<void*>(time, 0x90U + index * kEffectRefStride);
    if (!IsUnitLive(unit)) return {};
    auto* parent = CRefAt<void*>(unit, kEffectParent);
    return IsUnitLive(parent) ? EffectRef{unit, parent} : EffectRef{};
}

void RestoreWorldEffects(void* time) {
    if (g_last_time_system == time && time) {
        for (std::size_t i = 0; i < kEffectCount; ++i) {
            const auto& output = g_time_output[i];
            if (output.ref.unit && EffectAt(time, i) == output.ref) {
                RefAt<float>(output.ref.unit, kEffectParameter) = output.value;
            }
        }
    }
    g_time_output = {};
    g_presented_owner = {};
    g_presented_slot.reset();
    g_last_time_system = time;
}

void AdvanceTimeEffectRequests(void* time) {
    const auto* clock = ReadGlobalPtr(g_base, kRvaGlobalSMhTelemetryClock);
    const float dt = CRefAt<float>(clock, 0xA0U);
    const float scale = CRefAt<float>(time, kEffectScale);
    std::array<EffectRef, kEffectCount> effects;
    for (std::size_t i = 0; i < kEffectCount; ++i) effects[i] = EffectAt(time, i);
    for (auto& request : g_time_requests) {
        if (!request.owner.Get() || !request.active) continue;
        const float value = request.blend + (request.fading_out ? -dt : dt);
        if (!request.fading_out && value >= 1.0f) request.active = false;
        request.blend = std::clamp(value, 0.0f, 1.0f);
        const float scaled = request.blend * scale;
        for (std::size_t i = 0; i < kEffectCount; ++i) {
            if (!effects[i].unit) continue;
            request.output[i].Set(effects[i], scaled);
        }
    }
}

void PresentTimeEffects(void* time, const LocalPlayerContext& view) {
    const auto& request = g_time_requests[view.identity.slot_id];
    if (request.owner.Get() != &view) return;
    g_presented_owner = request.owner;
    g_presented_slot = view.identity.slot_id;
    for (std::size_t i = 0; i < kEffectCount; ++i) {
        const auto& output = request.output[i];
        const auto ref = output.Get();
        if (!ref.unit || !(EffectAt(time, i) == ref)) continue;
        auto& value = RefAt<float>(ref.unit, kEffectParameter);
        g_time_output[i] = {ref, value};
        value = output.value;
    }
}

void ExpireRequest(void* time, const LocalPlayerContext& owner) {
    auto& request = g_time_requests[owner.identity.slot_id];
    if (g_presented_slot == owner.identity.slot_id) RestoreWorldEffects(time);
    for (auto& effect : request.output) effect.Set({}, 0.0f);
    request.owner = {};
    request.fading_out = false;
    request.active = false;
}

void ClearRequests(void* time) {
    RestoreWorldEffects(time);
    for (std::uint32_t slot = 0; slot < kMaxLocalPlayers; ++slot) ExpireRequest(time, g_players.Slot(slot));
    g_stage_effects = {};
}

} // namespace

void* ResolveTimeEffectRequestOperand(std::uintptr_t site, LocalPlayerContext* owner) {
    auto* time = ReadGlobalPtr(g_base, kRvaGlobalSTime);
    if (!ShouldProjectPlayerPresentation(owner)) return time;
    // Native emits the direction and enable writes separately. Commit a start
    // at the enable write so the time tick cannot see half of the request.
    thread_local std::array<std::uint8_t, 0x73U> nativeSink;
    if (site == kRvaHookTimeEffectsStartRequest || site == kRvaHookTimeEffectsEventRequest) {
        return nativeSink.data();
    }
    std::lock_guard<std::mutex> lock(g_time_effect_mutex);
    auto& request = g_time_requests[owner->identity.slot_id];
    if (request.owner.Get() != owner) {
        ExpireRequest(time, *owner);
        request.owner = PlayerContextRef(owner);
        request.blend = CRefAt<float>(time, kEffectBlend);
    }
    request.fading_out = site != kRvaHookTimeEffectsClearRequest;
    if (request.fading_out) request.active = true;
    return nativeSink.data();
}

void UpdateTimeEffectRequests(void* time, FnVoidPtr_t original) {
    HostSimContextScope scope;
    std::lock_guard<std::mutex> lock(g_time_effect_mutex);
    RestoreWorldEffects(time);
    original(time);
    if (!g_players.AnyNonIdleAlly()) return;
    AdvanceTimeEffectRequests(time);
    PresentTimeEffects(time, PresentationView());
}

void CommitTimeEffectPresentation(const LocalPlayerContext& view) {
    std::lock_guard<std::mutex> lock(g_time_effect_mutex);
    auto* time = ReadGlobalPtr(g_base, kRvaGlobalSTime);
    if (!time || (g_last_time_system == time && g_presented_owner.Get() == &view)) return;
    RestoreWorldEffects(time);
    if (g_players.AnyNonIdleAlly()) PresentTimeEffects(time, view);
}

void RebuildTimeEffects(void* time, bool initializesStage) {
    std::lock_guard<std::mutex> lock(g_time_effect_mutex);
    const auto* area = ReadGlobalPtr(g_base, kRvaGlobalSMhArea);
    const StageEffects stage{time, CRefAt<std::uint32_t>(area, 0xD328U),
                             CRefAt<std::uint32_t>(time, 0x8CU)};
    if (auto* owner = CurrentSimContext(); owner && g_players.AnyNonIdleAlly()) {
        ExpireRequest(time, *owner);
        if (!owner->HasWorldAuthority()) return;
        if (ShouldProjectPlayerPresentation(owner) && !initializesStage) return;
        if (initializesStage && stage == g_stage_effects) return;
    }
    RestoreWorldEffects(time);
    for (auto& request : g_time_requests) {
        for (auto& effect : request.output) effect.Set({}, 0.0f);
    }
    g_stage_effects = stage;
    EngineFn<FnVoidPtr_t>(g_base, kRvaFnSTimeRebuildEffects)(time);
}

void ExpireTimeEffectsFor(LocalPlayerContext& owner) {
    std::lock_guard<std::mutex> lock(g_time_effect_mutex);
    ExpireRequest(ReadGlobalPtr(g_base, kRvaGlobalSTime), owner);
}

void KillTimeEffects(void* time, FnVoidPtr_t original) {
    std::lock_guard<std::mutex> lock(g_time_effect_mutex);
    auto* owner = CurrentSimContext();
    if (ShouldProjectPlayerPresentation(owner)) {
        ExpireRequest(time, *owner);
        return;
    }
    if (owner) ExpireRequest(time, *owner);
    RestoreWorldEffects(time);
    original(time);
    if (g_presented_slot) {
        if (const auto* view = g_presented_owner.Get()) PresentTimeEffects(time, *view);
    }
}

void ClearTimeEffectRequests() {
    std::lock_guard<std::mutex> lock(g_time_effect_mutex);
    ClearRequests(ReadGlobalPtr(g_base, kRvaGlobalSTime));
}

} // namespace mhw_ally
