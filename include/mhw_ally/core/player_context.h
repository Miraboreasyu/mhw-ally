#pragma once

// ============================================================================
//  Local player context, focus state & registry API
// ============================================================================

#include "mhw_ally/core/player_banks.h"

namespace mhw_ally {

struct LocalPlayerContext {
    PlayerIdentityState identity;
    PlayerCapabilities caps;
    PlayerInputState input;
    PlayerTransientBank transient;
    QuestStatBank quest_stats;
    PlayerInventoryState inventory;
    PlayerCameraState camera;
    PlayerCamColClone cam_col;
    PlayerInteractState interact;
    PlayerPolicyState policy;
    PlayerHudSnapshot hud;
    PlayerObservationState obs;
    PlayerTelemetry telemetry;

    bool IsHost() const noexcept { return identity.is_host; }
    bool CanWritePersistentSave() const noexcept { return caps.persistent_save_write; }
    bool UsesIsolatedSave() const noexcept { return caps.uses_isolated_save; }
    bool HasNetworkAuthority() const noexcept { return caps.network_authority; }
    bool HasWorldAuthority() const noexcept { return caps.world_authority; }
    bool CanInteractWorldServices() const noexcept { return caps.world_service_interact; }
    bool ResidesInNativeSingletons() const noexcept { return caps.resident_in_native_singletons; }
    bool IsRuntimeTicketSpawned() const noexcept { return caps.runtime_ticket_spawned; }
    bool UsesNativeHardwareDriver() const noexcept {
        return input.driver_kind.load(std::memory_order_relaxed) == static_cast<std::int32_t>(PlayerDriverKind::HostNative);
    }
    bool IsActive() const noexcept { return identity.state.load(std::memory_order_acquire) == kStateActive; }
    bool IsNonIdle() const noexcept { return identity.state.load(std::memory_order_acquire) != kStateIdle; }
    void ResetTransientState();
    void ResetTelemetry();
    std::int32_t CraftByRecipe(std::uint32_t recipeIdx, std::int32_t count);
    std::int32_t CraftByResultItem(std::uint32_t resultItemId, std::int32_t count);
};

class LocalPlayerRegistry {
public:
    LocalPlayerRegistry();
    LocalPlayerContext& Host() noexcept { return contexts_[kHostSlotId]; }
    LocalPlayerContext& PrimaryAlly() noexcept { return contexts_[kPrimaryAllySlotId]; }
    LocalPlayerContext& Slot(std::uint32_t idx) noexcept { return contexts_[idx]; }

    void SyncHostHandles(void* mainPl, void* mainCtrl, void* mainCam);
    LocalPlayerContext* FindByPlayer(const void* handle) noexcept;
    LocalPlayerContext* FindByCtrl(const void* handle) noexcept;
    LocalPlayerContext* FindByCam(const void* handle) noexcept;
    LocalPlayerContext* FindOwnerContext(const void* unit) noexcept;
    LocalPlayerContext* FindByOwnedUnit(const void* unit) noexcept;
    LocalPlayerContext* FindAllyByPlayer(const void* handle) noexcept;
    LocalPlayerContext* FindActiveAllyByPlayer(const void* handle) noexcept;
    LocalPlayerContext* FindAllyByCtrl(const void* handle) noexcept;
    LocalPlayerContext* FindAllyByCam(const void* handle) noexcept;
    LocalPlayerContext* FindAllyByObjColl(const void* objColl) noexcept;
    LocalPlayerContext* FindActiveAllyByCam(const void* handle) noexcept;
    LocalPlayerContext* FindAllyByWeapon(const void* handle) noexcept;
    LocalPlayerContext* FindAllyByOwnedUnit(const void* handle) noexcept;

    bool IsSyntheticSteamId(std::uint64_t id) const noexcept;
    PendingDtorPair* BeginPendingDtor(void* ctrl) noexcept;
    bool AnyActiveAlly() const noexcept;
    bool AnyNonIdleAlly() const noexcept;
    bool AllocateAllyWorkingSaves();
    void ReleaseAllWorkingSaves();

    template<class Fn>
    void ForEachAlly(Fn&& fn) {
        for (std::size_t i = kPrimaryAllySlotId; i < kMaxLocalPlayers; ++i) {
            fn(contexts_[i]);
        }
    }

    template<class Fn>
    void ForEachActiveAlly(Fn&& fn) {
        ForEachAlly([&](LocalPlayerContext& ctx) {
            if (ctx.IsActive()) fn(ctx);
        });
    }

private:
    LocalPlayerContext contexts_[kMaxLocalPlayers];
};

struct FocusState {
    std::atomic<std::uint32_t> view_focus_slot{kHostSlotId};
    std::atomic<std::uint32_t> control_focus_slot{kHostSlotId};

    std::uint32_t GetViewFocusSlot() const noexcept { return view_focus_slot.load(std::memory_order_acquire); }
    std::uint32_t GetControlFocusSlot() const noexcept { return control_focus_slot.load(std::memory_order_acquire); }
    void SetViewFocusSlot(std::uint32_t slot) noexcept;
    void SetControlFocusSlot(std::uint32_t slot) noexcept;
    void SetFocusSlot(std::uint32_t slot) noexcept {
        SetViewFocusSlot(slot);
        SetControlFocusSlot(slot);
    }
    bool IsViewingAlly() const noexcept;
    bool IsControllingAlly() const noexcept;
    bool ClearIfSlot(std::uint32_t slotId) noexcept;
    void ResetToHost() noexcept;
    LocalPlayerContext* GetViewFocusContext() const noexcept;
    LocalPlayerContext* GetControlFocusContext() const noexcept;
};

bool IsSlotUsingLiveHostInput(const LocalPlayerContext& ctx) noexcept;
LocalPlayerContext* CurrentSimContext() noexcept;
LocalPlayerContext* CurrentSimSlot() noexcept;
void* ResolveLocalPlMaster(LocalPlayerContext& owner, const void* player) noexcept;
inline LocalPlayerContext* CurrentProjectedContext() noexcept {
    auto* ctx = CurrentSimContext();
    return ctx && !ctx->ResidesInNativeSingletons() ? ctx : nullptr;
}
inline LocalPlayerContext* CurrentIsolatedSaveContext() noexcept {
    auto* ctx = CurrentSimContext();
    return ctx && ctx->UsesIsolatedSave() ? ctx : nullptr;
}
inline bool CurrentContextHasWorldAuthority() noexcept {
    const auto* ctx = CurrentSimContext();
    return !ctx || ctx->HasWorldAuthority();
}
inline bool CurrentContextCanWritePersistentSave() noexcept {
    const auto* ctx = CurrentSimContext();
    return !ctx || ctx->CanWritePersistentSave();
}
LocalPlayerContext* CurrentRecipientContext() noexcept;
LocalPlayerContext* CurrentSourceContext() noexcept;
LocalPlayerContext* CurrentViewFocusContext() noexcept;
LocalPlayerContext* CurrentControlFocusContext() noexcept;

bool IsInHudFocusScope() noexcept;
LocalPlayerContext* CurrentHudFocusContext() noexcept;
bool IsCurrentContextViewFocus() noexcept;
bool IsCurrentContextControlFocus() noexcept;

class PlayerContextRef {
public:
    PlayerContextRef() noexcept = default;
    explicit PlayerContextRef(LocalPlayerContext* ctx) noexcept;
    LocalPlayerContext* Get() const noexcept;
    LocalPlayerContext* Slot() const noexcept { return ctx_; }

private:
    LocalPlayerContext* ctx_ = nullptr;
    std::uint64_t generation_ = 0;
};

class SimContextScope {
public:
    explicit SimContextScope(LocalPlayerContext* ctx, std::uint32_t flags = kSimFlagNone,
                             float virtualCamYaw = 0.0f, bool enabled = true) noexcept;
    ~SimContextScope();
    SimContextScope(const SimContextScope&) = delete;
    SimContextScope& operator=(const SimContextScope&) = delete;

private:
    friend LocalPlayerContext* CurrentSimContext() noexcept;
    friend LocalPlayerContext* CurrentSimSlot() noexcept;
    friend LocalPlayerContext* CurrentHudFocusContext() noexcept;
    friend bool IsInHudFocusScope() noexcept;
    friend bool GetCurrentVirtualCamYaw(float& outYawRad) noexcept;

    SimContextScope* previous_;
    PlayerContextRef executor_;
    std::uint32_t flags_;
    float virtual_cam_yaw_;
    bool enabled_;
    PlayerBankScope banks_;
};

class SourceContextScope {
public:
    explicit SourceContextScope(LocalPlayerContext* source, bool enabled = true) noexcept;
    ~SourceContextScope();
    SourceContextScope(const SourceContextScope&) = delete;
    SourceContextScope& operator=(const SourceContextScope&) = delete;

private:
    PlayerContextRef previous_;
    bool enabled_;
};

class MessageContextScope {
public:
    explicit MessageContextScope(LocalPlayerContext* recipient, LocalPlayerContext* source = nullptr) noexcept;
    ~MessageContextScope();
    MessageContextScope(const MessageContextScope&) = delete;
    MessageContextScope& operator=(const MessageContextScope&) = delete;

private:
    PlayerContextRef previous_recipient_;
    SourceContextScope source_scope_;
};

class HudFocusScope {
public:
    explicit HudFocusScope(LocalPlayerContext* ctx) noexcept : scope_(ctx, kSimFlagHudFocus, 0.0f, ctx != nullptr) {}
    HudFocusScope(const HudFocusScope&) = delete;
    HudFocusScope& operator=(const HudFocusScope&) = delete;

private:
    SimContextScope scope_;
};

class HostSimContextScope {
public:
    HostSimContextScope() noexcept;
    HostSimContextScope(const HostSimContextScope&) = delete;
    HostSimContextScope& operator=(const HostSimContextScope&) = delete;

private:
    SimContextScope scope_;
};

class VirtualCamSimScope {
public:
    VirtualCamSimScope(bool active, float yawRad) noexcept;

private:
    SimContextScope scope_;
};

class STimeSuppressScope {
public:
    STimeSuppressScope() noexcept;
    ~STimeSuppressScope();
    STimeSuppressScope(const STimeSuppressScope&) = delete;
    STimeSuppressScope& operator=(const STimeSuppressScope&) = delete;
};

void SetMoveSimContext(LocalPlayerContext* ctx) noexcept;
void ClearMoveSimContext() noexcept;
LocalPlayerContext* CurrentMoveSimContext() noexcept;
bool IsSuppressingSTimeKill() noexcept;
bool GetCurrentVirtualCamYaw(float& outYawRad) noexcept;
LocalPlayerContext* GetShellDamageSourceContext() noexcept;

class ShellDamageSourceScope {
public:
    explicit ShellDamageSourceScope(LocalPlayerContext* ctx) noexcept;
    ~ShellDamageSourceScope();
    ShellDamageSourceScope(const ShellDamageSourceScope&) = delete;
    ShellDamageSourceScope& operator=(const ShellDamageSourceScope&) = delete;

private:
    PlayerContextRef previous_;
    SourceContextScope source_scope_;
};

extern LocalPlayerRegistry g_players;
extern FocusState g_focus;

} // namespace mhw_ally
