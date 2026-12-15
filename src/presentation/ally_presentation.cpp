#include "mhw_ally/presentation/ally_presentation.h"
#include "mhw_ally/presentation/ally_subdisplay.h"
#include "mhw_ally/core/ally_object_scope.h"

#include "mhw_ally/core/ally_state.h"
#include "mhw_ally/presentation/ally_fade.h"
#include "mhw_ally/presentation/ally_hud.h"
#include "mhw_ally/gameplay/ally_interact.h"
#include "mhw_ally/presentation/ally_time.h"
#include "mhw_ally/hooks/game_hooks.h"
#include "mhw_ally/core/hook_engine.h"
#include "mhw_ally/engine/functions.h"
#include "mhw_ally/engine/globals.h"
#include "mhw_ally/engine/hooks/camera_render_rvas.h"
#include "mhw_ally/engine/hooks/hud_ui_rvas.h"
#include "mhw_ally/engine/hooks/interact_world_rvas.h"
#include "mhw_ally/engine/hooks/player_combat_rvas.h"
#include "mhw_ally/engine/memory.h"
#include "mhw_ally/engine/offsets.h"

#include <algorithm>
#include <atomic>
#include <cstring>
#include <optional>
#include <utility>

namespace mhw_ally {
namespace {

using DofPlanes = std::array<float, 4>;
constexpr DofPlanes kDefaultDof{0.01f, 1.0f, 1.0f, 1.0f};

struct DofOutput {
    std::array<std::uint8_t, kOffSMhRenderPassThroughNear> padding;
    DofPlanes planes;
};
static_assert(offsetof(DofOutput, planes) == kOffSMhRenderPassThroughNear);

struct DofSample {
    PlayerContextRef owner;
    DofPlanes planes;
};

struct DofUpdate {
    DofOutput* output;
    bool written = false;
};

thread_local DofOutput g_dof_output;
thread_local DofUpdate* g_dof_update = nullptr;
std::mutex g_dof_mutex;
std::array<DofSample, kMaxLocalPlayers> g_dof_samples;
bool g_dof_projected_active = false;

constexpr std::size_t kRenderEventPosition = 0x5610U;
constexpr std::size_t kRenderEventPositionBlocked = 0x5625U;
constexpr std::size_t kRenderEventOrigin = 0x5650U;
constexpr std::size_t kRenderEventOriginBlocked = 0x57CDU;

struct EventPositionSample {
    PlayerContextRef owner;
    std::array<float, 4> position{};
    std::array<float, 3> origin{};
    std::uint32_t frame = 0U;
    bool wrote_position = false;
    bool wrote_origin = false;
};

struct EventRenderOutput {
    bool used = false;
};

alignas(16) thread_local std::array<std::uint8_t, kRenderEventOriginBlocked + 1U> g_event_output;
thread_local EventRenderOutput* g_event_update = nullptr;
std::mutex g_event_position_mutex;
std::array<EventPositionSample, kMaxLocalPlayers> g_event_positions;
SRWLOCK g_presentation_view_lock = SRWLOCK_INIT;
PlayerContextRef g_presentation_view;

constexpr std::size_t kCameraEventDirty = 0x594U;
constexpr std::size_t kCameraEventRenderMode = 0x5704U;
constexpr std::size_t kCameraEventTransition = 0x990U;

struct RenderRange {
    std::size_t offset;
    std::size_t size;
};

enum RenderOutput : std::size_t {
    Origin, Position, CameraEventMode, InitLight, PlayerLight, PlayerLightScale,
    FadeReset, InitSound, SceneWeaponMode, SceneWeaponHold, OutputCount
};
constexpr std::array<RenderRange, OutputCount> kRenderRanges{{
    {kRenderEventOrigin, 12U}, {kRenderEventPosition, 16U}, {kCameraEventRenderMode, 4U},
    {0xEBE9U, 1U}, {0xE570U, 0x40U}, {0xE548U, 8U}, {0xEC48U, 4U}, {0x430U, 4U},
    {0xEB9CU, 0xEBE7U - 0xEB9CU}, {0xEBEAU, 1U},
}};

struct CameraRequest {
    std::uint32_t mode;
    float blend;
    float duration;
    bool pending;
};

struct PlayerPresentation {
    PlayerContextRef owner;
    alignas(16) std::array<std::uint8_t, 0xEC50U> render{};
    alignas(8) std::array<std::uint8_t, kCameraEventDirty + 4U> camera_event{};
    alignas(8) std::array<std::uint8_t, kCameraEventTransition + 8U> transition{};
    alignas(16) std::array<std::uint8_t, 0x1DD0U> camera{};
    alignas(8) std::array<std::uint8_t, 0x18> active_ref{};
    std::array<bool, OutputCount> valid{};
    CameraRequest request{};
    std::optional<float> fade_request;
    std::optional<float> restore_request;
};

std::recursive_mutex g_actor_presentation_mutex;
std::array<PlayerPresentation, kMaxLocalPlayers> g_actor_presentation;
struct RenderRestore {
    const void* system = nullptr;
    std::array<std::uint8_t, 0xEC50U> fields{};
    std::array<bool, OutputCount> saved{};
};
RenderRestore g_render_restore;
thread_local LocalPlayerContext* g_presentation_owner = nullptr;
thread_local bool g_world_camera = false;
thread_local PlayerContextRef g_scene_actor;

constexpr std::size_t kCameraShakeManager = 0xD80U;

struct PlayerShakes {
    alignas(16) std::array<std::uint8_t, 0xC40U> native{};
    PlayerContextRef owner;
    bool constructed = false;
    std::array<std::uint8_t, 15> padding{};
};

std::recursive_mutex g_shake_mutex;
std::array<PlayerShakes, kMaxLocalPlayers> g_player_shakes;

void RetireShakes(PlayerShakes& bank) {
    if (!bank.constructed) return;
    using FnDestroy = void*(__fastcall*)(void*, std::uint32_t);
    EngineFn<FnDestroy>(g_base, kRvaFnCameraShakeDestroy)(bank.native.data(), 0U);
    bank = {};
}

PlayerShakes& ShakesFor(LocalPlayerContext& owner) {
    auto& bank = g_player_shakes[owner.identity.slot_id];
    if (bank.owner.Get() == &owner) return bank;
    RetireShakes(bank);
    EngineFn<void*(__fastcall*)(void*)>(g_base, kRvaFnCameraShakeConstruct)(bank.native.data());
    bank.owner = PlayerContextRef(&owner);
    bank.constructed = true;
    return bank;
}

void* NativeShakeManager() {
    auto* camera = static_cast<std::uint8_t*>(ReadGlobalPtr(g_base, kRvaGlobalSMhCamera));
    return camera ? camera + kCameraShakeManager : nullptr;
}

void AssignActiveCamera(PlayerPresentation& bank, void* camera) {
    if (camera == CRefAt<void*>(bank.active_ref.data(), 0U)) return;
    auto* references = EngineFn<FnCUnitRefGetMgr_t>(g_base, kRvaFnCUnitRefGetMgr)();
    EngineFn<FnCUnitRefAssign_t>(g_base, kRvaFnCUnitRefAssign)(references, camera, bank.active_ref.data());
}

void RetireCamera(PlayerPresentation& bank) {
    auto* interpolation = CRefAt<void*>(bank.camera.data(), kOffSMhCameraInterpCam);
    auto* active = CRefAt<void*>(bank.active_ref.data(), 0U);
    auto* system = ReadGlobalPtr(g_base, kRvaGlobalSMhCamera);
    if (system && active && CRefAt<void*>(system, kOffSMhCameraActive) == active) {
        auto* host = g_players.Host().identity.player.load(std::memory_order_acquire);
        RefAt<void*>(system, kOffSMhCameraActive) = IsUnitLive(host) ? CRefAt<void*>(host, kOffUPlayerCamera) : nullptr;
    }
    AssignActiveCamera(bank, nullptr);
    if (!interpolation) return;
    auto* refs = EngineFn<FnCUnitRefGetMgr_t>(g_base, kRvaFnCUnitRefGetMgr)();
    EngineFn<FnCUnitRefAssign_t>(g_base, kRvaFnCUnitRefAssign)(
        refs, nullptr, bank.camera.data() + kOffSMhCameraInterpCam);
    auto* units = ReadGlobalPtr(g_base, kRvaGlobalSMhUnit);
    if (units && IsUnitLive(interpolation)) {
        EngineFn<FnSMhUnitKill_t>(g_base, kRvaFnSMhUnitKill)(units, interpolation);
    }
}

PlayerPresentation& PresentationFor(LocalPlayerContext& owner) {
    auto& bank = g_actor_presentation[owner.identity.slot_id];
    if (bank.owner.Get() != &owner) {
        RetireCamera(bank);
        bank = {};
        bank.owner = PlayerContextRef(&owner);
    }
    return bank;
}

void* OwnedCameraSystem(LocalPlayerContext& owner, bool createInterpolation) {
    auto& bank = PresentationFor(owner);
    auto* projection = bank.camera.data();
    auto* active = CRefAt<void*>(bank.active_ref.data(), 0U);
    if (!IsUnitLive(active)) {
        auto* player = owner.identity.player.load(std::memory_order_acquire);
        active = IsUnitLive(player) ? CRefAt<void*>(player, kOffUPlayerCamera) : nullptr;
    }
    RefAt<void*>(projection, kOffSMhCameraActive) = active;
    if (createInterpolation && !IsUnitLive(CRefAt<void*>(projection, kOffSMhCameraInterpCam))) {
        auto* units = ReadGlobalPtr(g_base, kRvaGlobalSMhUnit);
        if (units) {
            auto* interpolation = EngineFn<FnSMhUnitNewUnit_t>(g_base, kRvaFnSMhUnitNewUnit)(
                units, reinterpret_cast<const void*>(g_base + kRvaDtiUInterpolationCamera));
            if (interpolation) {
                EngineFn<FnSMhUnitAddBottom_t>(g_base, kRvaFnSMhUnitAddBottom)(units, 0x19, interpolation, 0x2000000U, 0U);
                auto* refs = EngineFn<FnCUnitRefGetMgr_t>(g_base, kRvaFnCUnitRefGetMgr)();
                EngineFn<FnCUnitRefAssign_t>(g_base, kRvaFnCUnitRefAssign)(
                    refs, interpolation, projection + kOffSMhCameraInterpCam);
                RefAt<std::uint32_t>(interpolation, 0x14U) |= 8U;
                RefAt<float>(interpolation, 0x268U) = 1.0f;
            }
        }
    }
    return projection;
}

template<class Fn>
void WithOwnedCamera(void* system, bool worldCamera, Fn invoke) {
    auto* owner = CurrentSimContext();
    if (worldCamera || !ShouldProjectPlayerPresentation(owner) ||
        system != ReadGlobalPtr(g_base, kRvaGlobalSMhCamera)) {
        invoke(system);
        return;
    }
    PlayerPresentationScope presentation(owner);
    auto* projection = OwnedCameraSystem(*owner, true);
    // Native transition code writes the projected active pointer. Retain the result through cUnitRef.
    invoke(projection);
    AssignActiveCamera(PresentationFor(*owner), CRefAt<void*>(projection, kOffSMhCameraActive));
}

void* ProjectRender(LocalPlayerContext* owner, RenderOutput output) {
    auto* render = ReadGlobalPtr(g_base, kRvaGlobalSMhRender);
    if (output == InitSound) {
        return owner && !owner->ResidesInNativeSingletons() ? PresentationFor(*owner).render.data()
                                                            : ReadGlobalPtr(g_base, kRvaGlobalSMhSound);
    }
    if (!owner || !render) return render;
    auto& bank = PresentationFor(*owner);
    const auto range = kRenderRanges[output];
    const auto* native = static_cast<const std::uint8_t*>(render);
    if (!bank.valid[output]) {
        std::memcpy(bank.render.data() + range.offset, native + range.offset, range.size);
    }
    bank.render[kRenderEventOriginBlocked] = native[kRenderEventOriginBlocked];
    bank.render[kRenderEventPositionBlocked] = native[kRenderEventPositionBlocked];
    RefAt<float>(bank.render.data(), 0x6B30U) = CRefAt<float>(render, 0x6B30U);
    bank.valid[output] = true;
    return bank.render.data();
}

struct LedRequest {
    PlayerContextRef owner;
    std::uint32_t id;
    std::uint32_t argument;
    std::uint32_t source;
    std::uint32_t frame;
    bool has_argument;
    bool world;
};

std::mutex g_led_mutex;
std::deque<LedRequest> g_led_requests;
void* g_led_device = nullptr;

std::uint32_t RenderFrame() {
    const auto* clock = ReadGlobalPtr(g_base, kRvaGlobalSMhTelemetryClock);
    return clock ? CRefAt<std::uint32_t>(clock, 0x50U) : 0U;
}

void RecordDof(LocalPlayerContext& owner, PlayerContextRef generation, const DofPlanes& planes) {
    std::lock_guard<std::mutex> lock(g_dof_mutex);
    if (generation.Get() == &owner) g_dof_samples[owner.identity.slot_id] = {generation, planes};
}

void WriteLedRequest(void* device, const LedRequest& request) {
    if (request.id >= CRefAt<std::uint32_t>(device, 0x48U)) return;
    auto* entry = CRefAt<std::uint8_t*>(device, 0x40U) + request.id * std::size_t{0x20U};
    const auto mask = request.has_argument ? 2U : 1U;
    if ((CRefAt<std::uint8_t>(entry, 2U) & mask) == 0U) return;

    const auto sequence = ++RefAt<std::uint16_t>(device, 0x58U);
    RefAt<std::uint32_t>(entry, 4U) = request.argument;
    RefAt<std::uint32_t>(entry, 8U) = request.source;
    auto& stamp = RefAt<std::uint64_t>(entry, 0x10U);
    stamp = (stamp & 0xFFFF000000000000ULL) | (std::uint64_t{request.frame} << 16U) | sequence;
    RefAt<std::uint8_t>(entry, 0x18U) = 1U;
}

} // namespace

bool ShouldProjectPlayerPresentation(const LocalPlayerContext* owner) {
    if (!owner || !g_players.AnyNonIdleAlly() || !g_hooks_ok.load(std::memory_order_acquire)) {
        return false;
    }
    if (!owner->ResidesInNativeSingletons()) {
        return true;
    }
    return !ShouldForceHostFocus() && g_focus.IsViewingAlly();
}

PlayerPresentationScope::PlayerPresentationScope(LocalPlayerContext* owner, bool worldCamera)
    : previous_(g_presentation_owner), previous_world_camera_(g_world_camera),
      locked_(!worldCamera && ShouldProjectPlayerPresentation(owner)) {
    if (locked_) g_actor_presentation_mutex.lock();
    g_presentation_owner = locked_ ? owner : nullptr;
    g_world_camera = worldCamera;
}

PlayerPresentationScope::~PlayerPresentationScope() {
    g_presentation_owner = previous_;
    g_world_camera = previous_world_camera_;
    if (locked_) g_actor_presentation_mutex.unlock();
}

bool IsPersonalCameraEvent() {
    return g_presentation_owner && g_presentation_owner == CurrentSimContext() && !g_world_camera;
}

void ClearPlayerCameraShakes(void* system, FnVoidPtr_t original) {
    auto* owner = CurrentSimContext();
    if (g_world_camera || !ShouldProjectPlayerPresentation(owner) ||
        system != ReadGlobalPtr(g_base, kRvaGlobalSMhCamera)) {
        original(system);
        return;
    }
    std::lock_guard<std::recursive_mutex> lock(g_shake_mutex);
    auto& bank = g_player_shakes[owner->identity.slot_id];
    if (bank.owner.Get() == owner) {
        EngineFn<FnVoidPtr_t>(g_base, kRvaFnCameraShakeClear)(bank.native.data());
    }
}

std::uint32_t AddPlayerCameraShake(void* manager, const void* param, const float* position,
                                  FnAddCameraShake_t original) {
    auto* owner = CurrentSimContext();
    if (g_world_camera || !ShouldProjectPlayerPresentation(owner) || manager != NativeShakeManager()) {
        return original(manager, param, position);
    }
    std::lock_guard<std::recursive_mutex> lock(g_shake_mutex);
    return original(ShakesFor(*owner).native.data(), param, position);
}

void StopPlayerCameraShake(void* manager, std::int32_t index, FnCCamShakeMgrStop_t original) {
    auto* owner = CurrentSimContext();
    if (g_world_camera || !ShouldProjectPlayerPresentation(owner) || manager != NativeShakeManager()) {
        original(manager, index);
        return;
    }
    std::lock_guard<std::recursive_mutex> lock(g_shake_mutex);
    auto& bank = g_player_shakes[owner->identity.slot_id];
    if (bank.owner.Get() == owner && static_cast<std::uint32_t>(index) < 8U) {
        original(bank.native.data(), index);
    }
}

void UpdatePlayerCameraShakes(void* manager, FnVoidPtr_t original) {
    original(manager);
    if (manager != NativeShakeManager()) return;
    std::lock_guard<std::recursive_mutex> lock(g_shake_mutex);
    for (auto& bank : g_player_shakes) {
        if (auto* owner = bank.owner.Get()) {
            SimContextScope scope(owner);
            original(bank.native.data());
        } else {
            RetireShakes(bank);
        }
    }
}

void* GetPresentedCameraShake(void* manager) {
    const auto select = EngineFn<void*(__fastcall*)(void*)>(g_base, kRvaFnCameraShakeSelect);
    if (auto* shake = select(manager)) return shake;
    if (manager != NativeShakeManager()) return nullptr;
    auto& view = PresentationView();
    auto& bank = g_player_shakes[view.identity.slot_id];
    return bank.owner.Get() == &view ? select(bank.native.data()) : nullptr;
}

void MoveCameraWithPlayerShakes(void* system, FnVoidPtr_t original) {
    PlayerBankScope input;
    input.Enter(&g_players.Host(), CurrentControlFocusContext());
    std::lock_guard<std::recursive_mutex> lock(g_shake_mutex);
    original(system);
}

void* FindOwnedCompanion(void* system, LocalPlayerContext& owner) {
    using FnFind = void*(__fastcall*)(void*, std::int32_t);
    const auto find = EngineFn<FnFind>(g_base, kRvaFnFindCompanion);
    if (owner.IsHost()) {
        const auto* area = ReadGlobalPtr(g_base, kRvaGlobalSMhArea);
        const auto offset = CRefAt<std::uint8_t>(area, 0xD2EAU) == 1U ? 0x248U : 0x24CU;
        return find(system, CRefAt<std::int32_t>(system, offset));
    }
    auto* player = owner.identity.player.load(std::memory_order_acquire);
    if (!IsUnitLive(player)) return nullptr;
    const auto member = EngineFn<FnUPlayerGetIndexInSession_t>(g_base, kRvaFnUPlayerGetIndexInSession)(player, 0x80U);
    if (member < 0 || member == CRefAt<std::int32_t>(system, 0x248U) ||
        member == CRefAt<std::int32_t>(system, 0x24CU)) return nullptr;
    using FnGetPlayer = void*(__fastcall*)(void*, std::int32_t, std::uint32_t);
    auto* players = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
    if (EngineFn<FnGetPlayer>(g_base, kRvaFnSPlayerGetLocalPlayerAt)(players, member, 0x80U) != player) return nullptr;
    return find(system, member);
}

std::uint8_t ReadActorCompanionFlag(void* system) {
    auto* owner = CurrentProjectedContext();
    if (!owner) return EngineFn<FnUPlayerU8_t>(g_base, kRvaFnActorCompanionFlag)(system);
    const auto* companion = FindOwnedCompanion(system, *owner);
    return IsUnitLive(companion) && (CRefAt<std::uint32_t>(companion, 0xA924U) & 0x20000000U) != 0U;
}

void* ResolvePopupCompanion(void* system, std::int32_t nativeMember) {
    if (auto* owner = CurrentProjectedContext()) {
        return FindOwnedCompanion(system, *owner);
    }
    using FnFind = void*(__fastcall*)(void*, std::int32_t);
    return EngineFn<FnFind>(g_base, kRvaFnFindCompanion)(system, nativeMember);
}

void SetCameraEventCompanionFlags(void* system, bool otherParticipants) {
    if (!IsPersonalCameraEvent()) {
        const auto target = otherParticipants ? kRvaFnCameraEventOtherCompanions : kRvaFnCameraEventCompanion;
        EngineFn<FnVoidPtr_t>(g_base, target)(system);
    } else if (!otherParticipants) {
        if (auto* companion = FindOwnedCompanion(system, *g_presentation_owner)) {
            RefAt<std::uint32_t>(companion, 0xA920U) |= 0x1000U;
            RefAt<std::uint32_t>(companion, 0xA92CU) |= 0x1000U;
        }
    }
}

bool RecordPlayerActiveCamera(void* system, std::int32_t viewport, void* camera) {
    if (viewport != 0 || !IsPersonalCameraEvent() ||
        system != ReadGlobalPtr(g_base, kRvaGlobalSMhCamera)) return false;
    AssignActiveCamera(PresentationFor(*g_presentation_owner), IsUnitLive(camera) ? camera : nullptr);
    return true;
}

void BlendPlayerCamera(void* system, void* camera, const void* parameters, FnSMhCameraBlendToCam_t original,
                       bool worldCamera) {
    WithOwnedCamera(system, worldCamera, [&](void* projected) { original(projected, camera, parameters); });
}

void ReturnPlayerCamera(void* system, const void* parameters, FnSMhCameraReturnToMain_t original,
                        bool worldCamera) {
    WithOwnedCamera(system, worldCamera, [&](void* projected) { original(projected, parameters); });
}

void ReturnPlayerCameraInstant(void* system, FnVoidPtr_t original, bool worldCamera) {
    WithOwnedCamera(system, worldCamera, original);
}

void MovePlayerInterpolation(void* camera, FnVoidPtr_t original) {
    PlayerBankScope input;
    input.Enter(&g_players.Host(), CurrentControlFocusContext());
    std::lock_guard<std::recursive_mutex> lock(g_actor_presentation_mutex);
    for (auto& bank : g_actor_presentation) {
        if (CRefAt<void*>(bank.camera.data(), kOffSMhCameraInterpCam) != camera) continue;
        auto* owner = bank.owner.Get();
        if (!owner) return;
        SimContextScope scope(owner);
        PlayerPresentationScope presentation(owner);
        auto* projection = OwnedCameraSystem(*owner, false);
        original(camera);
        AssignActiveCamera(bank, CRefAt<void*>(projection, kOffSMhCameraActive));
        return;
    }
    original(camera);
}

void RequestPlayerCamera(void* system, std::uint32_t mode, float blend, float duration, FnPlayerCameraRequest_t original) {
    auto* owner = CurrentSimContext();
    if (g_world_camera || !ShouldProjectPlayerPresentation(owner)) {
        original(system, mode, blend, duration);
        return;
    }
    std::lock_guard<std::recursive_mutex> lock(g_actor_presentation_mutex);
    PresentationFor(*owner).request = {mode, blend, duration, true};
}

void RequestPlayerCameraFade(void* system, float duration, bool restore, FnCameraFadeRequest_t original) {
    auto* owner = CurrentSimContext();
    if (g_world_camera || !ShouldProjectPlayerPresentation(owner)) {
        original(system, duration);
        return;
    }
    std::lock_guard<std::recursive_mutex> lock(g_actor_presentation_mutex);
    auto& bank = PresentationFor(*owner);
    (restore ? bank.restore_request : bank.fade_request) = duration;
}

void CommitPlayerCameraRequests(void* system, const LocalPlayerContext& view, FnPlayerCameraRequest_t original,
                                FnCameraFadeRequest_t fade, FnCameraFadeRequest_t restore) {
    std::lock_guard<std::recursive_mutex> lock(g_actor_presentation_mutex);
    auto& bank = g_actor_presentation[view.identity.slot_id];
    if (bank.owner.Get() != &view) return;
    if (const auto duration = std::exchange(bank.fade_request, std::nullopt)) fade(system, *duration);
    if (const auto duration = std::exchange(bank.restore_request, std::nullopt)) restore(system, *duration);
    if (const auto request = std::exchange(bank.request, {}); request.pending) {
        original(system, request.mode, request.blend, request.duration);
    }
}

void* GetPlayerActiveCamera(const LocalPlayerContext& owner) {
    std::lock_guard<std::recursive_mutex> lock(g_actor_presentation_mutex);
    auto& bank = g_actor_presentation[owner.identity.slot_id];
    if (!ShouldProjectPlayerPresentation(&owner)) {
        if (bank.owner.Get() == &owner &&
            (CRefAt<void*>(bank.active_ref.data(), 0U) != nullptr ||
             CRefAt<void*>(bank.camera.data(), kOffSMhCameraInterpCam) != nullptr)) {
            RetireCamera(bank);
            bank.request = {};
            bank.fade_request.reset();
            bank.restore_request.reset();
        }
        return nullptr;
    }
    if (bank.owner.Get() != &owner) return nullptr;
    auto* camera = CRefAt<void*>(bank.active_ref.data(), 0U);
    return IsUnitLive(camera) ? camera : nullptr;
}

void* QueryPlayerActiveCamera(void* cameraSystem, FnSPlayerGetMainPlayer_t original) {
    auto* owner = CurrentSimContext();
    if (g_world_camera || !ShouldProjectPlayerPresentation(owner) ||
        cameraSystem != ReadGlobalPtr(g_base, kRvaGlobalSMhCamera)) return original(cameraSystem);
    if (auto* camera = GetPlayerActiveCamera(*owner)) return camera;
    auto* player = owner->identity.player.load(std::memory_order_acquire);
    auto* camera = IsUnitLive(player) ? CRefAt<void*>(player, kOffUPlayerCamera) : nullptr;
    return IsUnitLive(camera) ? camera : original(cameraSystem);
}

bool IsOtherPlayerCamera(const void* camera, const LocalPlayerContext& owner) {
    if (!camera) return false;
    std::lock_guard<std::recursive_mutex> lock(g_actor_presentation_mutex);
    for (const auto& bank : g_actor_presentation) {
        const auto* slot = bank.owner.Get();
        if (slot && slot != &owner &&
            (camera == CRefAt<void*>(bank.active_ref.data(), 0U) ||
             camera == CRefAt<void*>(bank.camera.data(), kOffSMhCameraInterpCam))) return true;
    }
    return false;
}

void RetirePlayerPresentation(LocalPlayerContext& owner) {
    std::lock_guard<std::recursive_mutex> lock(g_actor_presentation_mutex);
    std::lock_guard<std::recursive_mutex> shakes(g_shake_mutex);
    RetireShakes(g_player_shakes[owner.identity.slot_id]);
    auto& bank = g_actor_presentation[owner.identity.slot_id];
    RetireCamera(bank);
    bank = {};
}

void PreparePlayerRenderFade(void* render, float amount) {
    if (g_presentation_owner) render = ProjectRender(g_presentation_owner, FadeReset);
    RefAt<std::uint8_t>(render, 0xEC35U) = 0U;
    RefAt<std::uint8_t>(render, 0xB502U) = 0U;
    RefAt<std::uint8_t>(render, 0x44DU) = 0U;
    RefAt<std::uint8_t>(render, 0x44FU) = 0U;
    RefAt<float>(render, 0xEC48U) = amount;
}

void* QueryViewController(void* nativePlayer) {
    auto& view = PresentationView();
    auto* viewed = view.identity.player.load(std::memory_order_acquire);
    if (IsUnitLive(viewed)) {
        if (auto* ctrl = ResolveLocalPlMaster(view, viewed)) return ctrl;
        if (!view.IsHost()) return nullptr;
    }
    auto* players = ReadGlobalPtr(g_base, kRvaGlobalSPlayer);
    if (!IsHostMainPlayer(players, nativePlayer)) nativePlayer = GetHostMainPlayer(players);
    return IsUnitLive(nativePlayer) ? CRefAt<void*>(nativePlayer, kOffUPlayerHmCtrl) : nullptr;
}

void SetActorSceneMode(void* scene, std::int32_t mode) {
    std::lock_guard<std::recursive_mutex> lock(g_actor_presentation_mutex);
    auto* actor = CurrentSimContext();
    if (actor && g_players.AnyNonIdleAlly() && scene == ReadGlobalPtr(g_base, kRvaGlobalSMhRender)) {
        scene = ProjectRender(actor, SceneWeaponMode);
    }
    auto& requested = RefAt<std::int32_t>(scene, 0xEBDCU);
    const auto* priority = reinterpret_cast<const std::uint32_t*>(g_base + kRvaDataSceneModePriority);
    if (requested != mode && priority[mode] > priority[requested]) requested = mode;
}

void UpdateActorSceneModes(void* scene, FnVoidPtr_t original) {
    std::lock_guard<std::recursive_mutex> lock(g_actor_presentation_mutex);
    const auto worldMode = CRefAt<std::int32_t>(scene, 0xEBDCU);
    original(scene);
    if (scene != ReadGlobalPtr(g_base, kRvaGlobalSMhRender)) return;
    const auto* priority = reinterpret_cast<const std::uint32_t*>(g_base + kRvaDataSceneModePriority);
    for (auto& bank : g_actor_presentation) {
        if (!bank.owner.Get() || !bank.valid[SceneWeaponMode]) continue;
        auto& requested = RefAt<std::int32_t>(bank.render.data(), 0xEBDCU);
        if (priority[worldMode] > priority[requested]) requested = worldMode;
        original(bank.render.data());
        requested = 6;
    }
}

void CopyActorScene(void* scene, void* object, std::uint8_t nativeView, FnSceneCopy original) {
    auto* actor = g_scene_actor.Get();
    if (!actor) actor = FindObjectActor(object);
    if (!actor || !g_players.AnyNonIdleAlly() || scene != ReadGlobalPtr(g_base, kRvaGlobalSMhRender)) {
        original(scene, object, nativeView);
        return;
    }
    SimContextScope scope(actor, kSimFlagNone, 0.0f, CurrentSimContext() != actor);
    std::lock_guard<std::recursive_mutex> lock(g_actor_presentation_mutex);
    auto* projection = ProjectRender(actor, SceneWeaponMode);
    const bool viewed = actor == CurrentViewFocusContext();
    RefAt<std::uint8_t>(projection, 0xEBE7U) = viewed ? CRefAt<std::uint8_t>(scene, 0xEBE7U) : 0U;
    original(projection, object, static_cast<std::uint8_t>(viewed));
}

void CopyActorSceneFields(void* scene, void* object, FnUnitOnMessage_t original) {
    std::lock_guard<std::recursive_mutex> lock(g_actor_presentation_mutex);
    auto* actor = g_scene_actor.Get();
    if (!actor) actor = FindObjectActor(object);
    if (actor && g_players.AnyNonIdleAlly() && scene == ReadGlobalPtr(g_base, kRvaGlobalSMhRender)) {
        scene = ProjectRender(actor, SceneWeaponMode);
    }
    original(scene, object);
}

void RunActorScene(void* object, void* player, FnVoidPtr_t original) {
    const auto previous = std::exchange(g_scene_actor, PlayerContextRef(FindLiveLocalActor(player)));
    original(object);
    g_scene_actor = previous;
}

static void WritePlayerRenderState(const LocalPlayerContext& view) {
    auto* render = static_cast<std::uint8_t*>(ReadGlobalPtr(g_base, kRvaGlobalSMhRender));
    if (!render) return;
    std::lock_guard<std::recursive_mutex> lock(g_actor_presentation_mutex);
    if (g_render_restore.system != render) {
        g_render_restore.saved.fill(false);
        g_render_restore.system = render;
    }
    auto& bank = g_actor_presentation[view.identity.slot_id];
    const bool hasProjection = bank.owner.Get() == &view;
    auto& restore = g_render_restore.fields;
    constexpr std::size_t fadeFlags[] = {0xEC35U, 0xB502U, 0x44DU, 0x44FU};
    for (std::size_t i = 0; i < kRenderRanges.size(); ++i) {
        if (i == SceneWeaponMode) continue;
        auto& saved = g_render_restore.saved[i];
        if ((i == Origin && render[kRenderEventOriginBlocked]) ||
            (i == Position && render[kRenderEventPositionBlocked])) {
            if (view.ResidesInNativeSingletons()) saved = false;
            continue;
        }
        const auto [offset, size] = kRenderRanges[i];
        if (view.ResidesInNativeSingletons() && saved) {
            std::memcpy(render + offset, restore.data() + offset, size);
            if (i == FadeReset) {
                for (auto flag : fadeFlags) render[flag] = restore[flag];
            }
            saved = false;
        }
        if (!hasProjection || !bank.valid[i]) continue;
        if (!view.ResidesInNativeSingletons() && !saved) {
            std::memcpy(restore.data() + offset, render + offset, size);
            if (i == FadeReset) {
                for (auto flag : fadeFlags) restore[flag] = render[flag];
            }
            saved = true;
        }
        std::memcpy(render + offset, bank.render.data() + offset, size);
        if (i == FadeReset) {
            for (auto flag : fadeFlags) render[flag] = bank.render[flag];
        }
        if (i <= CameraEventMode || i == FadeReset) bank.valid[i] = false;
        if (i == SceneWeaponHold) bank.valid[i] = false;
    }
}

void CommitPlayerRenderState(const LocalPlayerContext& view) {
    if (g_players.AnyNonIdleAlly()) WritePlayerRenderState(view);
}

extern "C" void* __fastcall ResolveActorProjection(std::uintptr_t resume) {
    DetourActiveGuard guard;
    auto* owner = g_presentation_owner == CurrentSimContext() ? g_presentation_owner : nullptr;
    const auto site = resume - g_base - 5U;
    switch (site) {
    case kRvaHookViewedBallistaAmmoFirst:
    case kRvaHookViewedBallistaAmmoSecond:
        return ResolveBallistaAmmoOperand(true);
    case kRvaHookCampSelectionOperand:
        return ResolveCampSelectionOperand();
    case kRvaHookBallistaActionAmmo:
    case kRvaHookBallistaReadyAmmo:
    case kRvaHookBallistaShotAmmo:
        return ResolveBallistaAmmoOperand(false);
    case kRvaHookActorSoundPublish:
    case kRvaHookQuestSoundOverride:
        if (IsCurrentContextViewFocus()) return ReadGlobalPtr(g_base, kRvaGlobalSMhSound);
        {
            alignas(16) static thread_local std::uint8_t sound[0x434U]{};
            return sound;
        }
    case kRvaHookActInstancingPublish:
        if (IsCurrentContextViewFocus()) return ReadGlobalPtr(g_base, kRvaGlobalSInstancing);
        {
            alignas(16) static thread_local std::uint8_t instancing[0x342U]{};
            return instancing;
        }
    case kRvaHookInterpolationCameraMatrix: {
        auto* system = ReadGlobalPtr(g_base, kRvaGlobalSMhCamera);
        if (!owner || g_world_camera) return system;
        auto* projection = PresentationFor(*owner).camera.data();
        std::memcpy(projection + 0x1D70U, static_cast<const std::uint8_t*>(system) + 0x1D70U, 0x40U);
        return projection;
    }
    case kRvaHookInterpolationInstantOutput:
    case kRvaHookInterpolationDirectOutput:
    case kRvaHookInterpolationStartOutput:
    case kRvaHookInterpolationStopOutput:
    case kRvaHookInterpolationActiveCheck:
    case kRvaHookEventActiveCameraOutput:
        return owner && !g_world_camera ? PresentationFor(*owner).camera.data()
                                        : ReadGlobalPtr(g_base, kRvaGlobalSMhCamera);
    case kRvaHookTimeEffectsClearRequest:
    case kRvaHookTimeEffectsStartRequest:
    case kRvaHookTimeEffectsStartLatch:
    case kRvaHookTimeEffectsEventRequest:
    case kRvaHookTimeEffectsEventLatch:
        return ResolveTimeEffectRequestOperand(site, CurrentSimContext());
    case kRvaHookFadeArrival:
    case kRvaHookFadeTravelStart:
    case kRvaHookFadeTravelRestart:
    case kRvaHookFadeTravelWait:
    case kRvaHookFadeFarcasterStart:
    case kRvaHookFadeFarcasterState:
    case kRvaHookHudSelectWindowCleanupFade:
    case kRvaHookHudSelectWindowStartFade:
    case kRvaHookHudSelectWindowEndFade:
        return PlayerFadeSystem(CurrentSimContext());
    case kRvaHookFadeEventPhaseFirst:
    case kRvaHookFadeEventPhaseSecond:
    case kRvaHookFadeEventPhaseThird:
    case kRvaHookFadeEventPhaseFourth:
    case kRvaHookFadeEventEnable:
    case kRvaHookFadeEventDisable:
    case kRvaHookFadeEventStart:
    case kRvaHookFadePreMove:
        return PlayerFadeSystem(g_world_camera ? nullptr : owner);
    case kRvaHookPlayerInitSoundOutput: return ProjectRender(owner, InitSound);
    case kRvaHookPreMoveRenderOrigin: return ProjectRender(owner, Origin);
    case kRvaHookPreMoveRenderPosition: return ProjectRender(owner, Position);
    case kRvaHookPlayerInitLightOutput: return ProjectRender(owner, InitLight);
    case kRvaHookPlayerLightOutput: return ProjectRender(owner, PlayerLight);
    case kRvaHookPlayerLightScaleOutput: return ProjectRender(owner, PlayerLightScale);
    case kRvaHookActorCleanupSceneFlag: return ProjectRender(owner, SceneWeaponHold);
    case kRvaHookCameraEventRenderOutput: return ProjectRender(g_world_camera ? nullptr : owner, CameraEventMode);
    case kRvaHookCameraEventDirtyStart:
    case kRvaHookCameraEventDirtyEnd:
    case kRvaHookInterpolationDirty:
        return owner && !g_world_camera ? PresentationFor(*owner).camera_event.data()
                                        : ReadGlobalPtr(g_base, kRvaGlobalCameraEventState);
    case kRvaHookCameraEventTransition:
        return owner && !g_world_camera ? PresentationFor(*owner).transition.data()
                                        : ReadGlobalPtr(g_base, kRvaGlobalWaitingAreaTransition);
    default:
        auto* system = ReadGlobalPtr(g_base, kRvaGlobalSMhCamera);
        if (!owner || g_world_camera) return system;
        auto& bank = PresentationFor(*owner);
        auto* camera = CRefAt<void*>(bank.active_ref.data(), 0U);
        const auto* player = owner->identity.player.load(std::memory_order_acquire);
        if (!IsUnitLive(camera) && IsUnitLive(player)) camera = CRefAt<void*>(player, kOffUPlayerCamera);
        if (!IsUnitLive(camera)) return system;
        RefAt<void*>(bank.camera.data(), kOffSMhCameraActive) = camera;
        return bank.camera.data();
    }
}

void RecordLedRequest(void* device, std::uint32_t id, std::uint32_t argument, bool hasArgument) {
    if (!device) return;
    const auto* owner = CurrentSimContext();
    const bool localDevice = device == ReadGlobalPtr(g_base, kRvaGlobalSLed);
    const LedRequest request{PlayerContextRef(CurrentSimContext()), id, argument,
                             hasArgument ? 0U : CRefAt<std::uint32_t>(device, 0x54U),
                             RenderFrame(), hasArgument, !owner};
    if (!localDevice) {
        WriteLedRequest(device, request);
        return;
    }
    std::lock_guard<std::mutex> lock(g_led_mutex);
    if (g_led_device != device) {
        g_led_requests.clear();
        g_led_device = device;
    }
    if (g_players.AnyActiveAlly()) {
        g_led_requests.push_back(request);
    } else {
        WriteLedRequest(device, request);
    }
}

void SubmitLedRequests(void* device, FnVoidPtr_t original) {
    if (device == ReadGlobalPtr(g_base, kRvaGlobalSLed)) {
        std::lock_guard<std::mutex> lock(g_led_mutex);
        const PlayerContextRef control(g_focus.GetControlFocusContext());
        if (g_led_device == device) {
            for (const auto& request : g_led_requests) {
                if (request.world || (control.Get() && request.owner.Get() == control.Get())) {
                    WriteLedRequest(device, request);
                }
            }
        }
        g_led_requests.clear();
        g_led_device = device;
    }
    original(device);
}

void UpdatePlayerDof(void* cameraController, LocalPlayerContext* owner, FnVoidPtr_t original) {
    SimContextScope scope(owner);
    auto* previous = std::exchange(g_dof_update, nullptr);
    if (!owner || !owner->IsActive() || !ShouldProjectPlayerPresentation(owner)) {
        original(cameraController);
        g_dof_update = previous;
        return;
    }

    const PlayerContextRef generation(owner);
    DofUpdate update{&g_dof_output};
    auto* previousOutput = previous ? previous->output : nullptr;
    DofPlanes previousPlanes{};
    if (previousOutput) previousPlanes = previousOutput->planes;
    g_dof_update = &update;
    original(cameraController);
    if (update.written) RecordDof(*owner, generation, update.output->planes);
    if (previousOutput) previousOutput->planes = previousPlanes;
    g_dof_update = previous;
}

extern "C" void* __fastcall ResolvePlayerDofOutput() {
    DetourActiveGuard guard;
    if (g_dof_update) {
        g_dof_update->written = true;
        return g_dof_update->output;
    }
    return ReadGlobalPtr(g_base, kRvaGlobalSMhRender);
}

extern "C" void* __fastcall ResolvePlayerDofResetOutput(std::uint32_t firstStore) {
    DetourActiveGuard guard;
    if (auto* owner = CurrentSimContext(); owner && owner->IsActive() &&
        ShouldProjectPlayerPresentation(owner)) {
        if (firstStore) RecordDof(*owner, PlayerContextRef(owner), kDefaultDof);
        return &g_dof_output;
    }
    if (firstStore) {
        std::lock_guard<std::mutex> lock(g_dof_mutex);
        g_dof_samples[g_players.Host().identity.slot_id] = {};
    }
    return ReadGlobalPtr(g_base, kRvaGlobalSMhRender);
}

static void WritePlayerDof(const LocalPlayerContext& view) {
    auto* render = ReadGlobalPtr(g_base, kRvaGlobalSMhRender);
    if (!render) return;
    std::lock_guard<std::mutex> lock(g_dof_mutex);
    if (!ShouldProjectPlayerPresentation(&view)) {
        if (!g_dof_projected_active) return;
        g_dof_projected_active = false;
        const auto& sample = g_dof_samples[view.identity.slot_id];
        RefAt<DofPlanes>(render, kOffSMhRenderPassThroughNear) =
            sample.owner.Get() == &view ? sample.planes : kDefaultDof;
        return;
    }
    g_dof_projected_active = true;
    const auto& sample = g_dof_samples[view.identity.slot_id];
    RefAt<DofPlanes>(render, kOffSMhRenderPassThroughNear) = sample.owner.Get() == &view ? sample.planes : kDefaultDof;
}

void CommitPlayerDof(const LocalPlayerContext& view) {
    if (g_players.AnyActiveAlly()) WritePlayerDof(view);
}

void RunNativeControllerEventMove(void* ctrl, LocalPlayerContext* owner, FnVoidPtr_t original) {
    SimContextScope scope(owner);
    const PlayerContextRef generation(owner);
    if (owner && owner->IsRuntimeTicketSpawned()) {
        const auto* player = owner->identity.player.load(std::memory_order_acquire);
        if (generation.Get() != owner || ResolveLocalPlMaster(*owner, player) != ctrl) return;
        ClearMoveSimContext();
    }

    auto* render = ReadGlobalPtr(g_base, kRvaGlobalSMhRender);
    EventRenderOutput event;
    auto* previous = std::exchange(g_event_update, nullptr);
    auto& position = RefAt<std::array<float, 4>>(g_event_output.data(), kRenderEventPosition);
    auto& origin = RefAt<std::array<float, 3>>(g_event_output.data(), kRenderEventOrigin);
    auto& positionBlocked = g_event_output[kRenderEventPositionBlocked];
    auto& originBlocked = g_event_output[kRenderEventOriginBlocked];
    const auto savedPosition = position;
    const auto savedOrigin = origin;
    const auto savedPositionBlocked = positionBlocked;
    const auto savedOriginBlocked = originBlocked;
    if (owner && owner->IsActive() && render && ShouldProjectPlayerPresentation(owner)) {
        // Only the native event point reads and writes this projection.
        g_event_update = &event;
        positionBlocked = CRefAt<std::uint8_t>(render, kRenderEventPositionBlocked);
        originBlocked = CRefAt<std::uint8_t>(render, kRenderEventOriginBlocked);
    }
    original(ctrl);
    if (event.used && generation.Get() == owner) {
        std::lock_guard<std::mutex> lock(g_event_position_mutex);
        auto& sample = g_event_positions[owner->identity.slot_id];
        const auto frame = RenderFrame();
        if (sample.owner.Get() != owner || sample.frame != frame) {
            sample = {};
            sample.owner = generation;
            sample.frame = frame;
        }
        if (positionBlocked == 0U) {
            sample.position = position;
            sample.wrote_position = true;
        }
        if (originBlocked == 0U) {
            sample.origin = origin;
            sample.wrote_origin = true;
        }
    }
    g_event_update = previous;
    if (previous) {
        position = savedPosition;
        origin = savedOrigin;
        positionBlocked = savedPositionBlocked;
        originBlocked = savedOriginBlocked;
    }
}

extern "C" void* __fastcall ResolvePlayerEventRenderOutput() {
    DetourActiveGuard guard;
    if (g_event_update) {
        g_event_update->used = true;
        return g_event_output.data();
    }
    return ReadGlobalPtr(g_base, kRvaGlobalSMhRender);
}

void CommitPlayerEventPosition(const LocalPlayerContext& view) {
    if (!g_players.AnyActiveAlly()) return;
    auto* render = ReadGlobalPtr(g_base, kRvaGlobalSMhRender);
    if (!render) return;
    std::lock_guard<std::mutex> lock(g_event_position_mutex);
    auto& sample = g_event_positions[view.identity.slot_id];
    if (sample.owner.Get() != &view || RenderFrame() - sample.frame > 1U) return;
    if (sample.wrote_position) RefAt<decltype(sample.position)>(render, kRenderEventPosition) = sample.position;
    if (sample.wrote_origin) RefAt<decltype(sample.origin)>(render, kRenderEventOrigin) = sample.origin;
    sample.wrote_position = false;
    sample.wrote_origin = false;
}

namespace {
struct PlayerSoundValue {
    PlayerContextRef owner;
    std::uint32_t value;
};
std::mutex g_sound_mutex;
std::array<PlayerSoundValue, kMaxLocalPlayers> g_player_sound{};
} // namespace

extern "C" void __fastcall StoreActorSound(void* sound, std::uint32_t value) {
    DetourActiveGuard guard;
    if (auto* actor = CurrentSimContext()) {
        std::lock_guard<std::mutex> lock(g_sound_mutex);
        g_player_sound[actor->identity.slot_id] = {PlayerContextRef(actor), value};
        if (!IsCurrentContextViewFocus()) return;
    }
    RefAt<std::uint32_t>(sound, 0x430U) = value;
}

void RecordSoundEquip(LocalPlayerContext& actor, const void* player) {
    std::lock_guard<std::mutex> lock(g_sound_mutex);
    g_player_sound[actor.identity.slot_id] = {
        PlayerContextRef(&actor), CRefAt<std::uint32_t>(player, 0x1371CU) != 0U ? 1U : 0U
    };
}

void PublishPlayerSound(LocalPlayerContext& view) {
    auto* sound = ReadGlobalPtr(g_base, kRvaGlobalSMhSound);
    auto* player = view.identity.player.load(std::memory_order_acquire);
    if (!sound || !IsUnitLive(player)) return;
    SimContextScope scope(&view);
    std::uint32_t value = CRefAt<std::uint32_t>(player, 0x1371CU) != 0U ? 1U : 0U;
    {
        std::lock_guard<std::mutex> lock(g_sound_mutex);
        const auto& stored = g_player_sound[view.identity.slot_id];
        if (stored.owner.Get() == &view) value = stored.value;
    }
    auto* quest = ReadGlobalPtr(g_base, kRvaGlobalSQuest);
    if (quest && EngineFn<FnUPlayerU8_t>(g_base, kRvaFnSoundQuestActive)(quest) &&
        EngineFn<std::uint32_t(__fastcall*)(void*)>(g_base, kRvaFnSoundQuestId)(quest) == 0xC6DEU) {
        auto* user = ReadGlobalPtr(g_base, kRvaGlobalSUserData);
        auto* save = user ? EngineFn<void*(__fastcall*)(void*)>(g_base, kRvaFnSUserDataGetSave)(user) : nullptr;
        if (save && CRefAt<std::uint32_t>(save, 0x16CU) == 1U) value = 1U;
    }
    RefAt<std::uint32_t>(sound, 0x430U) = value;
}

void PublishPresentationView(LocalPlayerContext& view) {
    static PlayerContextRef sound_view;
    if (sound_view.Get() != &view) {
        PublishPlayerSound(view);
        sound_view = PlayerContextRef(&view);
    }
    AcquireSRWLockExclusive(&g_presentation_view_lock);
    g_presentation_view = PlayerContextRef(&view);
    ReleaseSRWLockExclusive(&g_presentation_view_lock);
}

void RestoreHostPresentation() {
    auto& host = g_players.Host();
    SnapViewportToHostCamera();
    WritePlayerRenderState(host);
    WritePlayerDof(host);
    CommitPlayerEventPosition(host);
    PublishPresentationView(host);
    CommitTimeEffectPresentation(host);
    RebindAllTrackedHudToHost();
    SyncAudioFocusPlayer();
}

LocalPlayerContext& PresentationView() {
    AcquireSRWLockShared(&g_presentation_view_lock);
    auto* view = g_presentation_view.Get();
    ReleaseSRWLockShared(&g_presentation_view_lock);
    return view ? *view : g_players.Host();
}

bool IsHiddenPlayerFilter(const void* unit, const LocalPlayerContext& view) {
    if (!unit) return false;
    const auto owns = [unit](const LocalPlayerContext& owner) {
        const auto* ctrl = owner.identity.ctrl.load(std::memory_order_acquire);
        if (!ctrl) return false;
        if (CRefAt<void*>(ctrl, 0x4700U) == unit) return true;
        for (const auto offset : kPlFilterUnitOffsets) {
            if (CRefAt<void*>(ctrl, kOffPlMasterFilterCtrl + offset) == unit) return true;
        }
        return false;
    };
    const auto& host = g_players.Host();
    if (owns(host)) return &host != &view;
    bool hidden = false;
    g_players.ForEachAlly([&](const LocalPlayerContext& owner) {
        if (&owner != &view && owns(owner)) hidden = true;
    });
    return hidden;
}

void RetirePlayerFilterUnits(void* ctrl) {
    auto* render = ReadGlobalPtr(g_base, kRvaGlobalSMhRender);
    if (!render || !ctrl) return;
    const auto remove = EngineFn<FnSMhRenderFilter_t>(g_base, kRvaFnSMhRenderRemoveFilter);
    for (const auto offset : kPlFilterUnitOffsets) {
        auto* unit = CRefAt<void*>(ctrl, kOffPlMasterFilterCtrl + offset);
        if (IsUnitLive(unit)) remove(render, unit);
    }
}

namespace {

constexpr std::size_t kVp3Offset       = kAllySecondaryViewportIdx * kSizeSCameraViewport;
constexpr std::size_t kOffVpCurrMat    = 0xF0U;
constexpr std::size_t kOffVpPrevMat    = 0x170U;
constexpr std::size_t kSizeVpMatPair   = 0x80U;

std::atomic<std::uint8_t>  g_legacy_vp_mode{static_cast<std::uint8_t>(LegacyViewportMode::kOff)};
std::atomic<std::uint32_t> g_legacy_vp_target_slot{0U}; // 0 = auto active non-primary player
std::atomic<bool>          g_legacy_vp_skip_filters{true};
std::atomic<float>         g_legacy_vp_pip_scale{0.36f};
std::atomic<std::uint32_t> g_legacy_vp_observed_passes{0U};
std::atomic<std::uint32_t> g_legacy_vp3_draw_frames{0U};

SRWLOCK                   g_legacy_vp_lock = SRWLOCK_INIT;
bool                      g_legacy_vp_applied = false;
PlayerContextRef          g_legacy_vp_secondary_owner;
void*                     g_legacy_vp_last_cam = nullptr;
LegacyViewportDiagnostics g_legacy_vp_diag{};

const LocalPlayerContext* ChooseSecondaryViewportOwner(const LocalPlayerContext* primaryView) noexcept {
    if (!primaryView) return nullptr;
    const std::uint32_t targetSlot = g_legacy_vp_target_slot.load(std::memory_order_relaxed);
    if (targetSlot >= kPrimaryAllySlotId && targetSlot < kMaxLocalPlayers) {
        const auto& preferred = g_players.Slot(targetSlot);
        if (preferred.IsActive() && &preferred != primaryView) {
            return &preferred;
        }
    }
    for (std::uint32_t slot = kPrimaryAllySlotId; slot < kMaxLocalPlayers; ++slot) {
        const auto& candidate = g_players.Slot(slot);
        if (candidate.IsActive() && &candidate != primaryView) {
            return &candidate;
        }
    }
    if (!primaryView->IsHost() && g_players.Host().IsActive()) {
        return &g_players.Host();
    }
    return nullptr;
}

void* ResolveSecondaryViewportCamera(const LocalPlayerContext& owner, void* hostCam) {
    if (void* personal = GetPlayerActiveCamera(owner); IsUnitLive(personal)) {
        return personal;
    }
    if (owner.IsHost()) {
        return IsUnitLive(hostCam) ? hostCam : nullptr;
    }
    if (!owner.IsActive()) return nullptr;
    void* allyCam = owner.identity.cam.load(std::memory_order_acquire);
    return (IsUnitLive(allyCam) && IsUMhCameraDti(allyCam)) ? allyCam : nullptr;
}

void SnapshotViewportRectsLocked(const void* sMhCam) noexcept {
    if (!sMhCam) return;
    g_legacy_vp_diag.screen_rect[0] = CRefAt<std::int32_t>(sMhCam, kOffSCameraScreenLeft);
    g_legacy_vp_diag.screen_rect[1] = CRefAt<std::int32_t>(sMhCam, kOffSCameraScreenTop);
    g_legacy_vp_diag.screen_rect[2] = CRefAt<std::int32_t>(sMhCam, kOffSCameraScreenRight);
    g_legacy_vp_diag.screen_rect[3] = CRefAt<std::int32_t>(sMhCam, kOffSCameraScreenBottom);

    g_legacy_vp_diag.vp0_rect[0] = CRefAt<std::int32_t>(sMhCam, kOffSCameraVpRectLeft);
    g_legacy_vp_diag.vp0_rect[1] = CRefAt<std::int32_t>(sMhCam, kOffSCameraVpRectTop);
    g_legacy_vp_diag.vp0_rect[2] = CRefAt<std::int32_t>(sMhCam, kOffSCameraVpRectRight);
    g_legacy_vp_diag.vp0_rect[3] = CRefAt<std::int32_t>(sMhCam, kOffSCameraVpRectBottom);

    g_legacy_vp_diag.vp3_rect[0] = CRefAt<std::int32_t>(sMhCam, kOffSCameraVpRectLeft + kVp3Offset);
    g_legacy_vp_diag.vp3_rect[1] = CRefAt<std::int32_t>(sMhCam, kOffSCameraVpRectTop + kVp3Offset);
    g_legacy_vp_diag.vp3_rect[2] = CRefAt<std::int32_t>(sMhCam, kOffSCameraVpRectRight + kVp3Offset);
    g_legacy_vp_diag.vp3_rect[3] = CRefAt<std::int32_t>(sMhCam, kOffSCameraVpRectBottom + kVp3Offset);

    g_legacy_vp_diag.vp0_pass = CRefAt<std::uint8_t>(sMhCam, kOffSCameraVpPassIdx);
    g_legacy_vp_diag.vp3_pass = CRefAt<std::uint8_t>(sMhCam, kOffSCameraVpPassIdx + kVp3Offset);
}

} // namespace

void SetLegacyViewportMode(LegacyViewportMode mode) noexcept {
    if (mode != LegacyViewportMode::kOff) {
        SetSubDisplayMode(SubDisplayMode::kOff);
    }
    g_legacy_vp_mode.store(static_cast<std::uint8_t>(mode), std::memory_order_release);
}

LegacyViewportMode GetLegacyViewportMode() noexcept {
    const auto raw = g_legacy_vp_mode.load(std::memory_order_acquire);
    return raw <= static_cast<std::uint8_t>(LegacyViewportMode::kSplitTopBottom)
               ? static_cast<LegacyViewportMode>(raw)
               : LegacyViewportMode::kOff;
}

void SetLegacyViewportTargetSlot(std::uint32_t slotId) noexcept {
    g_legacy_vp_target_slot.store(slotId < kMaxLocalPlayers ? slotId : 0U, std::memory_order_release);
}

std::uint32_t GetLegacyViewportTargetSlot() noexcept {
    return g_legacy_vp_target_slot.load(std::memory_order_acquire);
}

void SetLegacyViewportSkipFilters(bool skip) noexcept {
    g_legacy_vp_skip_filters.store(skip, std::memory_order_release);
}

bool GetLegacyViewportSkipFilters() noexcept {
    return g_legacy_vp_skip_filters.load(std::memory_order_acquire);
}

void SetLegacyViewportPipScale(float scale) noexcept {
    g_legacy_vp_pip_scale.store(std::clamp(scale, 0.20f, 0.55f), std::memory_order_release);
}

float GetLegacyViewportPipScale() noexcept {
    return g_legacy_vp_pip_scale.load(std::memory_order_acquire);
}

LegacyViewportDiagnostics GetLegacyViewportDiagnostics() noexcept {
    AcquireSRWLockShared(&g_legacy_vp_lock);
    LegacyViewportDiagnostics out = g_legacy_vp_diag;
    ReleaseSRWLockShared(&g_legacy_vp_lock);
    out.requested_mode = GetLegacyViewportMode();
    out.skip_filters = GetLegacyViewportSkipFilters();
    out.observed_pass_mask = g_legacy_vp_observed_passes.load(std::memory_order_relaxed);
    out.vp3_draw_frames = g_legacy_vp3_draw_frames.load(std::memory_order_relaxed);
    return out;
}

void ResetLegacySecondaryViewport(void* sMhCam, FnSCameraSetActiveCamRaw_t setActiveCamRaw, void* dyingCam) {
    if (IsSubDisplayEnabled() && !g_legacy_vp_applied) {
        return;
    }
    AcquireSRWLockExclusive(&g_legacy_vp_lock);
    const bool matchesDying = dyingCam && sMhCam &&
                              CRefAt<void*>(sMhCam, kOffSMhCameraActive + kVp3Offset) == dyingCam;
    if (!g_legacy_vp_applied && !matchesDying) {
        if (sMhCam && !dyingCam) {
            g_legacy_vp_diag.applied = false;
            g_legacy_vp_diag.secondary_cam = 0U;
            SnapshotViewportRectsLocked(sMhCam);
        }
        ReleaseSRWLockExclusive(&g_legacy_vp_lock);
        return;
    }

    if (sMhCam) {
        RefAt<std::uint8_t>(sMhCam, kOffSCameraVpLayoutMode) = 0U;
        RefAt<std::uint8_t>(sMhCam, kOffSMhCameraVp0ActiveFlag + kVp3Offset) = 0U;
        RefAt<std::uint8_t>(sMhCam, kOffSCameraVpLayoutMode + kVp3Offset) = 0U;
        if (setActiveCamRaw) {
            setActiveCamRaw(sMhCam, static_cast<std::int32_t>(kAllySecondaryViewportIdx), nullptr);
        } else {
            RefAt<void*>(sMhCam, kOffSMhCameraActive + kVp3Offset) = nullptr;
        }
        if (g_base) {
            auto* refs = EngineFn<FnCUnitRefGetMgr_t>(g_base, kRvaFnCUnitRefGetMgr)();
            if (refs) {
                EngineFn<FnCUnitRefAssign_t>(g_base, kRvaFnCUnitRefAssign)(
                    refs, nullptr,
                    static_cast<std::uint8_t*>(sMhCam) + kOffSMhCameraVpUnitRefs +
                        kAllySecondaryViewportIdx * kSizeCUnitRef);
            }
        }
        SnapshotViewportRectsLocked(sMhCam);
    }

    g_legacy_vp_applied = false;
    g_legacy_vp_secondary_owner = {};
    g_legacy_vp_last_cam = nullptr;
    g_legacy_vp_diag.applied = false;
    g_legacy_vp_diag.secondary_cam = 0U;
    ReleaseSRWLockExclusive(&g_legacy_vp_lock);
}

bool SyncLegacySecondaryViewport(void* sMhCam, const LocalPlayerContext* primaryView,
                                 FnSCameraSetActiveCamRaw_t setActiveCamRaw, void* hostCam) {
    if (!sMhCam) return false;
    const LegacyViewportMode mode = GetLegacyViewportMode();
    if (mode == LegacyViewportMode::kOff || !primaryView ||
        !g_hooks_ok.load(std::memory_order_acquire) ||
        g_shutting_down.load(std::memory_order_acquire)) {
        ResetLegacySecondaryViewport(sMhCam, setActiveCamRaw);
        return false;
    }

    // Do not hijack slot 3 if an offscreen render target is ever bound to it.
    if (CRefAt<void*>(sMhCam, kOffSCameraVpRenderTarget + kVp3Offset) != nullptr) {
        ResetLegacySecondaryViewport(sMhCam, setActiveCamRaw);
        return false;
    }

    const auto* secondaryOwner = ChooseSecondaryViewportOwner(primaryView);
    if (!secondaryOwner) {
        ResetLegacySecondaryViewport(sMhCam, setActiveCamRaw);
        return false;
    }

    void* priCam = CRefAt<void*>(sMhCam, kOffSMhCameraActive);
    void* secCam = ResolveSecondaryViewportCamera(*secondaryOwner, hostCam);
    if (!secCam || secCam == priCam) {
        ResetLegacySecondaryViewport(sMhCam, setActiveCamRaw);
        return false;
    }

    std::int32_t scrL = CRefAt<std::int32_t>(sMhCam, kOffSCameraScreenLeft);
    std::int32_t scrT = CRefAt<std::int32_t>(sMhCam, kOffSCameraScreenTop);
    std::int32_t scrR = CRefAt<std::int32_t>(sMhCam, kOffSCameraScreenRight);
    std::int32_t scrB = CRefAt<std::int32_t>(sMhCam, kOffSCameraScreenBottom);
    if (scrR - scrL < 64 || scrB - scrT < 64) {
        scrL = CRefAt<std::int32_t>(sMhCam, kOffSCameraVpRectLeft);
        scrT = CRefAt<std::int32_t>(sMhCam, kOffSCameraVpRectTop);
        scrR = CRefAt<std::int32_t>(sMhCam, kOffSCameraVpRectRight);
        scrB = CRefAt<std::int32_t>(sMhCam, kOffSCameraVpRectBottom);
    }
    if (scrR - scrL < 64 || scrB - scrT < 64) {
        scrL = 0;
        scrT = 0;
        scrR = 1920;
        scrB = 1080;
    }

    std::uint8_t vp0Layout = 0U;
    std::uint8_t vp3Layout = 1U;
    if (mode == LegacyViewportMode::kSplitLeftRight) {
        vp0Layout = 4U; // MT Framework native Left-Half preset
        vp3Layout = 5U; // MT Framework native Right-Half preset
    } else if (mode == LegacyViewportMode::kSplitTopBottom) {
        vp0Layout = 2U; // MT Framework native Top-Half preset
        vp3Layout = 3U; // MT Framework native Bottom-Half preset
    } else {
        vp0Layout = 0U; // Full screen primary
        vp3Layout = 1U; // Custom pixel rect PiP
        const float scale = GetLegacyViewportPipScale();
        const std::int32_t totalW = scrR - scrL;
        const std::int32_t totalH = scrB - scrT;
        const std::int32_t pipW = std::max<std::int32_t>(160, static_cast<std::int32_t>(totalW * scale));
        const std::int32_t pipH = std::max<std::int32_t>(90, static_cast<std::int32_t>(totalH * scale));
        const std::int32_t marginX = std::max<std::int32_t>(16, totalW / 80);
        const std::int32_t marginY = std::max<std::int32_t>(16, totalH / 45);

        const std::int32_t rectR = scrR - marginX;
        const std::int32_t rectL = std::max<std::int32_t>(scrL, rectR - pipW);
        std::int32_t rectT = scrT + marginY;
        std::int32_t rectB = std::min<std::int32_t>(scrB, rectT + pipH);
        if (mode == LegacyViewportMode::kPipBottomRight) {
            rectB = scrB - marginY;
            rectT = std::max<std::int32_t>(scrT, rectB - pipH);
        }
        RefAt<std::int32_t>(sMhCam, kOffSCameraVpRectLeft + kVp3Offset)   = rectL;
        RefAt<std::int32_t>(sMhCam, kOffSCameraVpRectTop + kVp3Offset)    = rectT;
        RefAt<std::int32_t>(sMhCam, kOffSCameraVpRectRight + kVp3Offset)  = rectR;
        RefAt<std::int32_t>(sMhCam, kOffSCameraVpRectBottom + kVp3Offset) = rectB;
    }

    RefAt<std::uint8_t>(sMhCam, kOffSCameraVpLayoutMode) = vp0Layout;
    if (CRefAt<void*>(sMhCam, kOffSMhCameraActive + kVp3Offset) != secCam) {
        if (setActiveCamRaw) {
            setActiveCamRaw(sMhCam, static_cast<std::int32_t>(kAllySecondaryViewportIdx), secCam);
        } else {
            RefAt<void*>(sMhCam, kOffSMhCameraActive + kVp3Offset) = secCam;
        }
    }
    RefAt<std::uint8_t>(sMhCam, kOffSCameraVpClipFlag + kVp3Offset)     = CRefAt<std::uint8_t>(sMhCam, kOffSCameraVpClipFlag);
    RefAt<std::uint8_t>(sMhCam, kOffSCameraVpLayoutMode + kVp3Offset)   = vp3Layout;
    RefAt<std::uint8_t>(sMhCam, kOffSCameraVpPassIdx + kVp3Offset)      = CRefAt<std::uint8_t>(sMhCam, kOffSCameraVpPassIdx);
    RefAt<std::uint8_t>(sMhCam, kOffSMhCameraVp0ActiveFlag + kVp3Offset) = 1U;

    AcquireSRWLockExclusive(&g_legacy_vp_lock);
    const bool newlyActivated = !g_legacy_vp_applied || (g_legacy_vp_last_cam != secCam);
    g_legacy_vp_applied = true;
    g_legacy_vp_secondary_owner = PlayerContextRef(const_cast<LocalPlayerContext*>(secondaryOwner));
    g_legacy_vp_last_cam = secCam;
    g_legacy_vp_diag.applied = true;
    g_legacy_vp_diag.primary_slot = primaryView->identity.slot_id;
    g_legacy_vp_diag.secondary_slot = secondaryOwner->identity.slot_id;
    g_legacy_vp_diag.primary_cam = reinterpret_cast<std::uintptr_t>(priCam);
    g_legacy_vp_diag.secondary_cam = reinterpret_cast<std::uintptr_t>(secCam);
    ReleaseSRWLockExclusive(&g_legacy_vp_lock);
    return newlyActivated;
}

void FinalizeLegacySecondaryViewportMatrices(void* sMhCam, bool newlyActivated) noexcept {
    if (!sMhCam) return;
    AcquireSRWLockExclusive(&g_legacy_vp_lock);
    if (g_legacy_vp_applied) {
        if (newlyActivated) {
            std::memcpy(static_cast<std::uint8_t*>(sMhCam) + kOffVpPrevMat + kVp3Offset,
                        static_cast<const std::uint8_t*>(sMhCam) + kOffVpCurrMat + kVp3Offset,
                        kSizeVpMatPair);
        }
        SnapshotViewportRectsLocked(sMhCam);
    }
    ReleaseSRWLockExclusive(&g_legacy_vp_lock);
}

void ObserveLegacyViewportDraw(const void* sCam, const void* /*drawCtx*/, std::uint32_t passIdx) noexcept {
    if (!sCam || sCam != ReadGlobalPtr(g_base, kRvaGlobalSMhCamera)) return;
    if (passIdx < 32U) {
        g_legacy_vp_observed_passes.fetch_or(1U << passIdx, std::memory_order_relaxed);
    }
    if (CRefAt<std::uint8_t>(sCam, kOffSMhCameraVp0ActiveFlag + kVp3Offset) != 0U &&
        CRefAt<std::uint8_t>(sCam, kOffSCameraVpPassIdx + kVp3Offset) == passIdx) {
        g_legacy_vp3_draw_frames.fetch_add(1U, std::memory_order_relaxed);
    }
}

const LocalPlayerContext* ResolveDrawContextPlayerView(const void* drawCtx,
                                                       const LocalPlayerContext* defaultView,
                                                       bool* outSkipAllFilters) noexcept {
    if (outSkipAllFilters) *outSkipAllFilters = false;
    if (!drawCtx) return defaultView;
    const std::uint32_t vpIdx = (CRefAt<std::uint32_t>(drawCtx, kOffDrawCtxViewportBits) >> 16U) & 0xFU;
    if (vpIdx != kAllySecondaryViewportIdx) return defaultView;

    const LocalPlayerContext* subOwner = nullptr;
    if (QuerySubDisplayDrawFilterPolicy(&subOwner, outSkipAllFilters)) {
        if (outSkipAllFilters && *outSkipAllFilters) {
            return nullptr;
        }
        return subOwner ? subOwner : defaultView;
    }

    AcquireSRWLockShared(&g_legacy_vp_lock);
    const bool applied = g_legacy_vp_applied;
    const LocalPlayerContext* secOwner = g_legacy_vp_secondary_owner.Get();
    ReleaseSRWLockShared(&g_legacy_vp_lock);

    if (!applied) return defaultView;
    if (GetLegacyViewportSkipFilters()) {
        if (outSkipAllFilters) *outSkipAllFilters = true;
        return nullptr;
    }
    return secOwner ? secOwner : defaultView;
}

} // namespace mhw_ally
