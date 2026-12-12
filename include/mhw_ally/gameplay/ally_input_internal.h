#pragma once

// ============================================================================
//  Internal Declarations Shared Across Ally Input Translation Units
// ============================================================================

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <cmath>
#include <cstdint>

namespace mhw_ally {

struct AllyFrameInput;
struct AllyInputContext;

constexpr float kInputPi    = 3.14159265358979323846f;
constexpr float kInputTwoPi = 6.28318530717958647692f;

inline float SanitizeFloat(float v, float fallback = 0.0f) {
    return std::isfinite(v) ? v : fallback;
}

inline float WrapAnglePi(float rad) {
    if (!std::isfinite(rad)) {
        return 0.0f;
    }
    return std::remainder(rad, kInputTwoPi);
}

class ExclusiveLockGuard {
public:
    explicit ExclusiveLockGuard(SRWLOCK& lock) : lock_(lock) { AcquireSRWLockExclusive(&lock_); }
    ~ExclusiveLockGuard() { ReleaseSRWLockExclusive(&lock_); }
    ExclusiveLockGuard(const ExclusiveLockGuard&) = delete;
    ExclusiveLockGuard& operator=(const ExclusiveLockGuard&) = delete;

private:
    SRWLOCK& lock_;
};

class SharedLockGuard {
public:
    explicit SharedLockGuard(SRWLOCK& lock) : lock_(lock) { AcquireSRWLockShared(&lock_); }
    ~SharedLockGuard() { ReleaseSRWLockShared(&lock_); }
    SharedLockGuard(const SharedLockGuard&) = delete;
    SharedLockGuard& operator=(const SharedLockGuard&) = delete;

private:
    SRWLOCK& lock_;
};

#pragma pack(push, 1)
struct MhaFileHeader {
    char          magic[4];           // "MHA1"
    std::uint32_t version;            // 1 or 2
    std::uint32_t flags;              // bit 0 = start_pos/quat valid, bit 1 = start_cam_yaw/pitch valid
    std::uint32_t sample_count;
    float         total_duration_sec;
    std::int32_t  recorded_wp_type;
    std::int32_t  recorded_area_id;
    float         start_pos[3];
    float         start_quat[4];
    float         start_cam_yaw;      // radians (0 = +Z, +pi/2 = +X)
    float         start_cam_pitch;    // radians (positive = UP)
};
static_assert(sizeof(MhaFileHeader) == 64U, "MhaFileHeader must be 64 bytes");

struct MhaSample {
    float         t_sec;
    float         dt;
    std::uint64_t vpad_bits;
    float         lx;
    float         ly;
    float         rx;
    float         ry;
    std::uint8_t  cam_rel;
    std::uint8_t  has_virtual_cam;
    std::uint8_t  has_explicit_aim;
    std::uint8_t  flags;
    float         virtual_cam_yaw;
    float         virtual_cam_pitch;
    float         aim_origin[3];
    float         aim_dir[3];
    std::uint32_t req_item_id;
    std::uint32_t req_ammo_item_id;
    std::uint32_t req_craft_result_item_id;
    std::int32_t  req_gesture_id;
    std::int32_t  req_coating_cursor;
    std::int32_t  req_craft_recipe_id;
    std::int32_t  req_craft_count;
    std::int8_t   req_special_ammo;
    std::uint8_t  req_gesture_subflag;
    std::uint8_t  pad[2];
};
static_assert(sizeof(MhaSample) == 100U, "MhaSample must be 100 bytes");
#pragma pack(pop)

// Replay sampling helper implemented in ally_input_recorder.cpp and invoked by RecordedInputProvider.
void SampleRecordedInput(const AllyInputContext& ctx, AllyFrameInput& out);

} // namespace mhw_ally
