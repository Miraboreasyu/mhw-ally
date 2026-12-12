#pragma once

#include "mhw_ally/core/player_context.h"

namespace mhw_ally {

enum class ObjectBoundary {
    Object, WeaponInit, Shell, ShellSchedule, WorldRecipient, GimmickRecipient, ShellRecipient, ShellSource, ShellHit
};

LocalPlayerContext* FindLiveLocalActor(const void* player) noexcept;
LocalPlayerContext* FindObjectActor(const void* object) noexcept;
LocalPlayerContext* FindWeaponInitActor(const void* weapon) noexcept;
LocalPlayerContext* FindInitializingActor(const void* player) noexcept;
LocalPlayerContext* FindShellOwner(const void* shell) noexcept;
LocalPlayerContext* FindShellSource(const void* shell) noexcept;
LocalPlayerContext* FindHitSource(void* hit) noexcept;
LocalPlayerContext* FindCollisionRecipient(void* message) noexcept;

class ObjectContextScope {
public:
    ObjectContextScope(LocalPlayerContext* actor, LocalPlayerContext* source) noexcept;

private:
    SimContextScope executor_;
    SourceContextScope source_;
    ShellDamageSourceScope damage_source_;
};

class ShellScheduleScope {
public:
    explicit ShellScheduleScope(const void* shell) noexcept;
    ~ShellScheduleScope();

private:
    const void* previous_;
};

void RunObjectTick(void* object, FnVoidPtr_t original, ObjectBoundary boundary);
void RunObjectMessage(void* object, void* message, FnUnitOnMessage_t original);
void RunCollisionMessage(void* object, void* message, FnUnitOnMessage_t original, ObjectBoundary boundary);
using FnActorHitEffect = std::uint64_t(__fastcall*)(void*, void*);
std::uint64_t RunActorHitEffect(void* enemy, void* hit, FnActorHitEffect original);
bool IsWorldHitSource(const void* player);
void SendActorHitReaction(void* enemy, std::uint32_t record);

using FnCloneShellClosure = void*(__fastcall*)(const void*, void*);
using FnInvokeShellClosure = void(__fastcall*)(void*, void*, void*, void*, void*);
void* CloneShellClosure(const void* from, void* to, FnCloneShellClosure original);
void InvokeShellClosure(void* closure, void* arg2, void* arg3, void* arg4, void* arg5,
                        FnInvokeShellClosure original);
bool IsDeferredShellSource(const void* player) noexcept;
void DeliverFloatShellGrant(void* effects, std::int32_t effect, std::int32_t strength, std::uint8_t apply,
                            void* sourceData, std::uint32_t weaponType);

} // namespace mhw_ally
