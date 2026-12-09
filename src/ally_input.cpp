#include "ally_input.h"

#include "ally_lifecycle.h"
#include "ally_state.h"
#include "engine_1523.h"
#include "game_hooks.h"
#include "log.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <deque>
#include <string>
#include <vector>

namespace mhw_ally {
namespace {

constexpr float kPi    = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;

constexpr std::size_t   kMaxRecordedSamples    = 180000U; // ~50 min @ 60 FPS
constexpr std::size_t   kMaxPendingOneShots    = 64U;
constexpr std::uint32_t kMhaVersionV1          = 1U;
constexpr std::uint32_t kMhaVersion            = 2U;
constexpr std::uint32_t kMhaHeaderFlagStartPos = 1U << 0;
constexpr std::uint32_t kMhaHeaderFlagStartCam = 1U << 1;

constexpr std::uint8_t kMhaFlagMash          = 1U << 0;
constexpr std::uint8_t kMhaFlagItemShortcut  = 1U << 1;
constexpr std::uint8_t kMhaFlagCoatingDirect = 1U << 2;
constexpr std::uint8_t kMhaFlagAimOriginRel  = 1U << 3;
constexpr std::uint8_t kMhaFlagMenuExit9F8   = 1U << 4;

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

#pragma pack(pop)
} // namespace

#pragma pack(push, 1)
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

namespace {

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

float SanitizeFloat(float v, float fallback = 0.0f) {
    return std::isfinite(v) ? v : fallback;
}

float WrapAnglePi(float rad) {
    if (!std::isfinite(rad)) {
        return 0.0f;
    }
    return std::remainder(rad, kTwoPi);
}

float LerpAngleShortest(float a, float b, float t) {
    return WrapAnglePi(a + WrapAnglePi(b - a) * t);
}

void LerpStickPolar(float x0, float y0, float x1, float y1, float alpha,
                    float& outX, float& outY) {
    const float m0 = std::hypot(x0, y0);
    const float m1 = std::hypot(x1, y1);
    if (m0 > 0.05f && m1 > 0.05f) {
        const float a0 = std::atan2(y0, x0);
        const float a1 = std::atan2(y1, x1);
        const float dA = WrapAnglePi(a1 - a0);
        if (std::fabs(dA) < 2.6179939f) {
            const float a = a0 + dA * alpha;
            const float m = m0 + (m1 - m0) * alpha;
            outX = std::clamp(std::cos(a) * m, -1.0f, 1.0f);
            outY = std::clamp(std::sin(a) * m, -1.0f, 1.0f);
            return;
        }
    }
    outX = x0 + (x1 - x0) * alpha;
    outY = y0 + (y1 - y0) * alpha;
}

bool ReadHostCameraYawPitch(float& outYaw, float& outPitch) {
    void* sCam = ReadGlobalPtr(g_base, kRvaGlobalSMhCamera);
    if (!sCam) return false;
    void* activeCam = CRefAt<void*>(sCam, 0x58U);
    if (!activeCam) return false;

    const float px = CRefAt<float>(activeCam, 0x150U);
    const float py = CRefAt<float>(activeCam, 0x154U);
    const float pz = CRefAt<float>(activeCam, 0x158U);
    const float tx = CRefAt<float>(activeCam, 0x170U);
    const float ty = CRefAt<float>(activeCam, 0x174U);
    const float tz = CRefAt<float>(activeCam, 0x178U);

    const float dx = tx - px;
    const float dy = ty - py;
    const float dz = tz - pz;
    const float horiz = std::sqrt(dx * dx + dz * dz);
    if (horiz <= 1e-5f && std::fabs(dy) <= 1e-5f) {
        return false;
    }
    // Engine yaw convention (0x142178220): atan2f(x, z) -> 0 = +Z, +pi/2 = +X.
    outYaw   = std::atan2(dx, dz);
    outPitch = std::atan2(dy, std::max(horiz, 1e-6f));
    return true;
}

bool ReadHostNativeCamYawPitch(void* mainPl, float& outYawRad, float& outPitchRad) {
    void* hostCam = mainPl ? CRefAt<void*>(mainPl, kOffUPlayerCamera) : nullptr;
    if (!hostCam || !IsUnitLive(hostCam) || !IsUMhCameraDti(hostCam)) {
        if (void* sCam = ReadGlobalPtr(g_base, kRvaGlobalSMhCamera)) {
            void* cand = CRefAt<void*>(sCam, kOffSMhCameraActive);
            if (cand && IsUnitLive(cand) && IsUMhCameraDti(cand)) {
                hostCam = cand;
            }
        }
    }
    if (hostCam && IsUnitLive(hostCam) && IsUMhCameraDti(hostCam)) {
        const float pitchDeg = CRefAt<float>(hostCam, kOffUMhCamPitchDeg);
        const float yawDeg   = CRefAt<float>(hostCam, kOffUMhCamYawDeg);
        if (std::isfinite(pitchDeg) && std::isfinite(yawDeg)) {
            constexpr float kDegToRad = kPi / 180.0f;
            outYawRad   = WrapAnglePi(yawDeg * kDegToRad);
            outPitchRad = std::clamp(-pitchDeg * kDegToRad, -kPi * 0.5f, kPi * 0.5f);
            return true;
        }
    }
    return ReadHostCameraYawPitch(outYawRad, outPitchRad);
}

bool Utf8ToWide(const char* utf8, std::wstring& out) {
    out.clear();
    if (!utf8 || utf8[0] == '\0') return false;
    const int needed = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, nullptr, 0);
    if (needed <= 1) return false;
    out.resize(static_cast<std::size_t>(needed - 1));
    const int written = MultiByteToWideChar(CP_UTF8, 0, utf8, -1, out.data(), needed);
    return written == needed;
}

void EnsureParentDirectoriesExist(const std::wstring& filePath) {
    for (std::size_t i = 0; i < filePath.size(); ++i) {
        if (filePath[i] == L'\\' || filePath[i] == L'/') {
            if (i == 0U || (i == 2U && filePath[1] == L':')) {
                continue;
            }
            const std::wstring prefix = filePath.substr(0U, i);
            CreateDirectoryW(prefix.c_str(), nullptr);
        }
    }
}

bool ResolveRecordingPathW(const char* nameOrPathUtf8, std::wstring& outPathW) {
    outPathW.clear();
    if (!nameOrPathUtf8 || nameOrPathUtf8[0] == '\0') {
        return false;
    }
    std::wstring inputW;
    if (!Utf8ToWide(nameOrPathUtf8, inputW) || inputW.empty()) {
        return false;
    }

    const bool hasSepOrDrive =
        (inputW.find(L'\\') != std::wstring::npos) ||
        (inputW.find(L'/')  != std::wstring::npos) ||
        (inputW.find(L':')  != std::wstring::npos);

    if (hasSepOrDrive) {
        outPathW = inputW;
        return true;
    }

    // Bare filename: reject traversal components and place under nativePC\plugins\mhw_ally\recordings\.
    if (inputW.find(L"..") != std::wstring::npos) {
        return false;
    }

    std::wstring filename = inputW;
    const bool hasMhaExt =
        (filename.size() >= 4U) &&
        (_wcsicmp(filename.c_str() + (filename.size() - 4U), L".mha") == 0);
    if (!hasMhaExt) {
        filename += L".mha";
    }

    wchar_t modPath[MAX_PATH] = {};
    const DWORD modLen = g_self_mod ? GetModuleFileNameW(g_self_mod, modPath, MAX_PATH) : 0U;
    if (modLen > 0U && modLen < MAX_PATH) {
        std::wstring baseDir(modPath, modLen);
        const std::size_t slash = baseDir.find_last_of(L"\\/");
        if (slash != std::wstring::npos) {
            baseDir.resize(slash + 1U);
            outPathW = baseDir + L"mhw_ally\\recordings\\" + filename;
            return true;
        }
    }

    outPathW = L"nativePC\\plugins\\mhw_ally\\recordings\\" + filename;
    return true;
}

bool WriteAllBytes(HANDLE hFile, const void* data, std::size_t bytes) {
    const auto* ptr = static_cast<const std::uint8_t*>(data);
    std::size_t remaining = bytes;
    while (remaining > 0U) {
        const DWORD chunk = static_cast<DWORD>(std::min<std::size_t>(remaining, 1U << 20));
        DWORD written = 0U;
        if (!WriteFile(hFile, ptr, chunk, &written, nullptr) || written != chunk) {
            return false;
        }
        ptr += written;
        remaining -= written;
    }
    return true;
}

bool ReadAllBytes(HANDLE hFile, void* data, std::size_t bytes) {
    auto* ptr = static_cast<std::uint8_t*>(data);
    std::size_t remaining = bytes;
    while (remaining > 0U) {
        const DWORD chunk = static_cast<DWORD>(std::min<std::size_t>(remaining, 1U << 20));
        DWORD readBytes = 0U;
        if (!ReadFile(hFile, ptr, chunk, &readBytes, nullptr) || readBytes != chunk) {
            return false;
        }
        ptr += readBytes;
        remaining -= readBytes;
    }
    return true;
}

// ---- Global Recorder / Replayer State (SRWLOCK-guarded) ----

struct RecorderRuntime {
    SRWLOCK                   lock = SRWLOCK_INIT;
    std::atomic<std::uint32_t> fast_state{MHW_ALLY_RECORDER_IDLE};

    std::uint32_t             state = MHW_ALLY_RECORDER_IDLE;
    MhaFileHeader             header = {};
    std::vector<MhaSample>    samples;

    // Recording accumulators
    float                     rec_elapsed_sec = 0.0f;
    std::uint32_t             pending_rec_item_id = 0U;
    bool                      pending_rec_item_shortcut = false;
    std::int32_t              pending_rec_gesture_id = -1;
    std::uint8_t              pending_rec_gesture_subflag = 0U;
    std::uint32_t             pending_rec_craft_result_id = 0U;
    std::int32_t              pending_rec_craft_count = 0;
    bool                      rec_prev_menu_4baa = false;
    bool                      has_pending_sample = false;
    MhaSample                 pending_sample = {};

    // Replay timeline & options
    float                     playback_speed = 1.0f;
    bool                      loop_enabled = false;
    bool                      align_start_pos = true;

    void FlushPendingRecordedOneShotsLocked() {
        const bool hasItem    = (pending_rec_item_id != 0U);
        const bool hasGesture = (pending_rec_gesture_id >= 0);
        const bool hasCraft   = (pending_rec_craft_result_id != 0U && pending_rec_craft_count != 0);
        if (!hasItem && !hasGesture && !hasCraft) {
            return;
        }
        if (samples.empty()) {
            pending_rec_item_id          = 0U;
            pending_rec_item_shortcut    = false;
            pending_rec_gesture_id       = -1;
            pending_rec_gesture_subflag  = 0U;
            pending_rec_craft_result_id  = 0U;
            pending_rec_craft_count      = 0;
            return;
        }

        MhaSample* dst = &samples.back();
        const bool conflict =
            (hasItem && dst->req_item_id != 0U) ||
            (hasGesture && dst->req_gesture_id >= 0) ||
            (hasCraft && dst->req_craft_count != 0);
        if (conflict && samples.size() < kMaxRecordedSamples) {
            MhaSample tail = samples.back();
            constexpr float kTailStep = 1.0f / 60.0f;
            rec_elapsed_sec += kTailStep;
            tail.t_sec                    = rec_elapsed_sec;
            tail.dt                       = kTailStep;
            tail.req_item_id              = 0U;
            tail.flags                   &= static_cast<std::uint8_t>(~(kMhaFlagItemShortcut | kMhaFlagMash));
            tail.req_gesture_id           = -1;
            tail.req_gesture_subflag      = 0U;
            tail.req_craft_recipe_id      = -1;
            tail.req_craft_result_item_id = 0U;
            tail.req_craft_count          = 0;
            samples.push_back(tail);
            dst = &samples.back();
        }

        if (hasItem && dst->req_item_id == 0U) {
            dst->req_item_id = pending_rec_item_id;
            if (pending_rec_item_shortcut) {
                dst->flags |= kMhaFlagItemShortcut;
            }
        }
        if (hasGesture && dst->req_gesture_id < 0) {
            dst->req_gesture_id      = pending_rec_gesture_id;
            dst->req_gesture_subflag = pending_rec_gesture_subflag;
        }
        if (hasCraft && dst->req_craft_count == 0) {
            dst->req_craft_result_item_id = pending_rec_craft_result_id;
            dst->req_craft_count          = pending_rec_craft_count;
        }

        pending_rec_item_id          = 0U;
        pending_rec_item_shortcut    = false;
        pending_rec_gesture_id       = -1;
        pending_rec_gesture_subflag  = 0U;
        pending_rec_craft_result_id  = 0U;
        pending_rec_craft_count      = 0;
        header.sample_count          = static_cast<std::uint32_t>(samples.size());
        header.total_duration_sec    = rec_elapsed_sec;
    }

    void CommitPendingSampleLocked(bool overrideCam, float pitchDeg, float yawDeg) {
        if (!has_pending_sample) {
            return;
        }
        if (overrideCam && std::isfinite(pitchDeg) && std::isfinite(yawDeg)) {
            constexpr float kDegToRad = kPi / 180.0f;
            pending_sample.has_virtual_cam   = 1U;
            pending_sample.virtual_cam_yaw   = WrapAnglePi(yawDeg * kDegToRad);
            pending_sample.virtual_cam_pitch = std::clamp(-pitchDeg * kDegToRad, -kPi * 0.5f, kPi * 0.5f);
        }
        if (samples.size() < kMaxRecordedSamples) {
            samples.push_back(pending_sample);
            header.sample_count       = static_cast<std::uint32_t>(samples.size());
            header.total_duration_sec = rec_elapsed_sec;
        }
        has_pending_sample = false;
    }
};

RecorderRuntime g_recorder;

// ---- Built-in Input Providers ----

class StandbyInputProvider final : public IAllyInputProvider {
public:
    const char* Name() const override { return "Standby"; }

    void Sample(const AllyInputContext& ctx, AllyFrameInput& out) override {
        out = AllyFrameInput{};
        out.auto_sheathe_enabled = ctx.ctx->policy.allow_auto_sheathe.load(std::memory_order_relaxed);
    }
};

class BasicMoveInputProvider final : public IAllyInputProvider {
public:
    const char* Name() const override { return "BasicMove"; }

    void Sample(const AllyInputContext& ctx, AllyFrameInput& out) override {
        out = AllyFrameInput{};
        out.auto_sheathe_enabled = ctx.ctx->policy.allow_auto_sheathe.load(std::memory_order_relaxed);
        if (ctx.is_dead || !ctx.ally) return;

        const std::int32_t pat = ctx.ctx->policy.basic_pattern.load(std::memory_order_relaxed);
        const bool sprint      = ctx.ctx->policy.basic_sprint.load(std::memory_order_relaxed);

        if (pat == kBasicFollowWalk && ctx.main_pl) {
            const float dx = CRefAt<float>(ctx.main_pl, kOffUPlayerPos + 0U)
                           - CRefAt<float>(ctx.ally,    kOffUPlayerPos + 0U);
            const float dz = CRefAt<float>(ctx.main_pl, kOffUPlayerPos + 8U)
                           - CRefAt<float>(ctx.ally,    kOffUPlayerPos + 8U);
            const float dist = std::sqrt(dx * dx + dz * dz);
            if (dist > 200.0f) {
                out.lx = dx / dist;
                out.ly = dz / dist;
                if (sprint || dist > 450.0f) {
                    out.vpad_bits |= (1ULL << 5);
                }
            }
        } else if (pat == kBasicOrbit) {
            ctx.ctx->input.orbit_angle += ctx.dt * 1.15f;
            if (ctx.ctx->input.orbit_angle > kTwoPi) ctx.ctx->input.orbit_angle -= kTwoPi;
            out.lx = std::cos(ctx.ctx->input.orbit_angle);
            out.ly = std::sin(ctx.ctx->input.orbit_angle);
            if (sprint) out.vpad_bits |= (1ULL << 5);
        } else if (pat == kBasicManualStick) {
            out.lx = std::clamp(ctx.ctx->policy.manual_lx.load(std::memory_order_relaxed), -1.0f, 1.0f);
            out.ly = std::clamp(ctx.ctx->policy.manual_ly.load(std::memory_order_relaxed), -1.0f, 1.0f);
            if (sprint) out.vpad_bits |= (1ULL << 5);
        }
    }
};

class MirrorInputProvider final : public IAllyInputProvider {
public:
    const char* Name() const override { return "Mirror"; }

    void Sample(const AllyInputContext& ctx, AllyFrameInput& out) override {
        out = AllyFrameInput{};
        out.is_mirror = true;

        void* sUserData = ReadGlobalPtr(g_base, kRvaGlobalSUserData);
        void* save = sUserData
            ? EngineFn<FnSUserDataGetSave_t>(g_base, kRvaFnSUserDataGetSave)(sUserData)
            : nullptr;
        out.auto_sheathe_enabled = (!save || CRefAt<std::uint8_t>(save, 0x1403F0U) != 1U);

        if (ctx.is_dead || !ctx.main_pl) {
            return;
        }

        out.use_host_aim = true;
        out.use_host_dt = !ctx.pulse_active;
        out.sync_pad_buttons_from_host = (ctx.main_ctrl != nullptr && !ctx.pulse_active);

        if (ctx.main_ctrl) {
            out.vpad_bits      = CRefAt<std::uint64_t>(ctx.main_ctrl, kOffPlMasterVPadBits);
            out.lx             = CRefAt<float>(ctx.main_ctrl, kOffPlMasterVPadLStickX);
            out.ly             = CRefAt<float>(ctx.main_ctrl, kOffPlMasterVPadLStickY);
            out.rx             = CRefAt<float>(ctx.main_ctrl, kOffPlMasterVPadRStickX);
            out.ry             = CRefAt<float>(ctx.main_ctrl, kOffPlMasterVPadRStickY);
            out.cam_rel        = CRefAt<std::uint8_t>(ctx.main_ctrl, kOffPlMasterCamRelative);
            out.menu_block_9f1 = CRefAt<std::uint8_t>(ctx.main_ctrl, 0x9F1U);
            out.allow_ctrl_9f2 = CRefAt<std::uint8_t>(ctx.main_ctrl, 0x9F2U);

            if (void* sGui = ReadGlobalPtr(g_base, kRvaGlobalSMhGui)) {
                if ((CRefAt<std::uint8_t>(sGui, 0x146D5U) != 0U ||
                     CRefAt<std::uint8_t>(sGui, 0x146EAU) != 0U) &&
                    CRefAt<std::uint8_t>(sGui, 0x146EBU) == 0U) {
                    out.menu_block_9f1 = 1U;
                }
            }

            if (void* sPad = ReadGlobalPtr(g_base, kRvaGlobalSMhPad)) {
                const std::uint32_t m0 = CRefAt<std::uint32_t>(sPad, 0xE68U);
                const std::uint32_t m1 = CRefAt<std::uint32_t>(sPad, 0xE88U);
                if (((m0 | m1) & 0x43U) == 0U) {
                    out.menu_block_4baa = 0U;
                    if ((ctx.ctrl && CRefAt<std::uint8_t>(ctx.ctrl, 0x4BAAU) != 0U) ||
                        (ctx.main_ctrl && CRefAt<std::uint8_t>(ctx.main_ctrl, 0x9F8U) != 0U)) {
                        out.menu_9f8 = 1U;
                    }
                } else {
                    out.menu_block_4baa = 1U;
                }
            } else if (ctx.ctrl) {
                out.menu_block_4baa = CRefAt<std::uint8_t>(ctx.ctrl, 0x4BAAU);
            }
        }
    }
};

struct XInputGamepad {
    WORD buttons;
    BYTE left_trigger;
    BYTE right_trigger;
    SHORT lx, ly, rx, ry;
};

struct XInputState {
    DWORD packet_number;
    XInputGamepad gamepad;
};

using XInputGetStateFn = DWORD(WINAPI*)(DWORD, XInputState*);
static_assert(sizeof(XInputState) == 16U);

XInputGetStateFn LoadXInputGetState() {
    for (const auto* dll : {L"xinput1_4.dll", L"xinput9_1_0.dll"}) {
        if (HMODULE module = LoadLibraryW(dll)) {
            if (auto proc = GetProcAddress(module, "XInputGetState")) {
                XInputGetStateFn fn;
                static_assert(sizeof(fn) == sizeof(proc));
                std::memcpy(&fn, &proc, sizeof(fn));
                return fn;
            }
            FreeLibrary(module);
        }
    }
    return nullptr;
}

void NormalizeStick(SHORT x, SHORT y, float deadzone, float& outX, float& outY) {
    const float fx = static_cast<float>(x);
    const float fy = static_cast<float>(y);
    const float length = std::sqrt(fx * fx + fy * fy);
    if (length <= deadzone) return;
    const float scale = (std::min(length, 32767.0f) - deadzone) / ((32767.0f - deadzone) * length);
    outX = fx * scale;
    outY = fy * scale;
}

class GamepadInputProvider final : public IAllyInputProvider {
public:
    const char* Name() const override { return "Gamepad"; }

    void Sample(const AllyInputContext& ctx, AllyFrameInput& out) override {
        out = AllyFrameInput{};
        out.cam_rel = 1U;
        if (ctx.is_dead) return;

        static const auto getState = LoadXInputGetState();
        const auto padIndex = static_cast<DWORD>(
            std::clamp(ctx.ctx->input.gamepad_index.load(std::memory_order_relaxed), 0, 3));
        XInputState state{};
        if (!getState || getState(padIndex, &state) != ERROR_SUCCESS) return;

        const auto& pad = state.gamepad;
        constexpr std::uint32_t rawByButton[] = {
            0x0010U, 0x0040U, 0x0080U, 0x0020U, 0x0008U, 0x0001U, 0x0002U, 0x0004U,
            0x0100U, 0x0200U, 0U, 0U, 0x4000U, 0x2000U, 0x8000U, 0x1000U
        };
        std::uint32_t rawBits = 0U;
        for (std::size_t i = 0; i < 16U; ++i) {
            if ((pad.buttons & (1U << i)) != 0U) rawBits |= rawByButton[i];
        }
        if (pad.left_trigger > 30U) rawBits |= 0x0400U;
        if (pad.right_trigger > 30U) rawBits |= 0x0800U;
        const auto stickBits = [](SHORT x, SHORT y, std::uint32_t base) {
            constexpr SHORT threshold = 16384;
            std::uint32_t bits = 0U;
            if (y > threshold) bits |= base;
            if (x > threshold) bits |= base << 1U;
            if (y < -threshold) bits |= base << 2U;
            if (x < -threshold) bits |= base << 3U;
            return bits;
        };
        rawBits |= stickBits(pad.lx, pad.ly, 0x10000U) | stickBits(pad.rx, pad.ry, 0x100000U);
        if (const void* sPad = ReadGlobalPtr(g_base, kRvaGlobalSMhPad)) {
            for (std::size_t i = 0; i < 46U; ++i) {
                const auto bind = CRefAt<std::uint32_t>(sPad, 0xE90U + i * 4U);
                if ((bind & 0xFFFFU) != 0xFFFFU && (rawBits & bind) != 0U) out.vpad_bits |= 1ULL << i;
            }
        }
        NormalizeStick(pad.lx, pad.ly, 7849.0f, out.lx, out.ly);
        NormalizeStick(pad.rx, pad.ry, 8689.0f, out.rx, out.ry);
        out.auto_sheathe_enabled = ctx.ctx->policy.allow_auto_sheathe.load(std::memory_order_relaxed);
    }
};

class RecordedInputProvider final : public IAllyInputProvider {
public:
    const char* Name() const override { return "Replay"; }

    void Sample(const AllyInputContext& ctx, AllyFrameInput& out) override {
        auto& replay = ctx.ctx->input.replay;
        out = AllyFrameInput{};
        out.auto_sheathe_enabled = ctx.ctx->policy.allow_auto_sheathe.load(std::memory_order_relaxed);
        out.use_engine_aim_raycast = true;

        if (ctx.is_dead || !ctx.ally) {
            return;
        }

        ExclusiveLockGuard guard(g_recorder.lock);
        if (!replay.active) {
            return;
        }

        const std::size_t totalN = g_recorder.samples.size();

        if (replay.need_align_start_pos || replay.first_sample) {
            const bool doAlignPos = replay.need_align_start_pos;
            replay.need_align_start_pos = false;
            if (doAlignPos &&
                g_recorder.align_start_pos &&
                (g_recorder.header.flags & kMhaHeaderFlagStartPos) != 0U &&
                IsUnitLive(ctx.ally)) {
                const std::int32_t curArea = GetCurrentAreaId(g_base);
                if (g_recorder.header.recorded_area_id < 0 ||
                    curArea == g_recorder.header.recorded_area_id) {
                    EngineFn<FnSPlayerSetPosRot_t>(g_base, kRvaFnSPlayerSetPosRot)(
                        ctx.ally, g_recorder.header.start_pos, g_recorder.header.start_quat);
                }
            }
            bool hasInitCam = false;
            float initYawRad = 0.0f;
            float initPitchRad = 0.0f;
            if ((g_recorder.header.flags & kMhaHeaderFlagStartCam) != 0U) {
                initYawRad   = g_recorder.header.start_cam_yaw;
                initPitchRad = g_recorder.header.start_cam_pitch;
                hasInitCam   = true;
            } else if (g_recorder.samples[0].has_virtual_cam != 0U) {
                initYawRad   = g_recorder.samples[0].virtual_cam_yaw;
                initPitchRad = g_recorder.samples[0].virtual_cam_pitch;
                hasInitCam   = true;
            }
            if (hasInitCam && ctx.ally && IsUnitLive(ctx.ally)) {
                if (void* allyCam = ctx.ctx->identity.cam.load(std::memory_order_acquire);
                    allyCam && IsUnitLive(allyCam)) {
                    constexpr float kRadToDeg = 180.0f / kPi;
                    SnapAllyCameraImmediate(ctx.ally, allyCam,
                                            -initPitchRad * kRadToDeg,
                                            initYawRad * kRadToDeg);
                }
            }
        }

        auto applyExplicitAimFromSample = [&ctx](const MhaSample& s0, const MhaSample* s1,
                                                 float alpha, AllyFrameInput& dst) {
            dst.has_explicit_aim = (s0.has_explicit_aim != 0U);
            if (!dst.has_explicit_aim) {
                return;
            }
            const bool rel0 = (s0.flags & kMhaFlagAimOriginRel) != 0U;
            const bool useLerp = (s1 != nullptr && s1->has_explicit_aim != 0U);
            if (useLerp) {
                const bool rel1 = (s1->flags & kMhaFlagAimOriginRel) != 0U;
                for (int i = 0; i < 3; ++i) {
                    if (rel0 && rel1) {
                        const float allyCoord = CRefAt<float>(ctx.ally, kOffUPlayerPos + static_cast<std::size_t>(i) * 4U);
                        dst.aim_origin[i] = allyCoord + s0.aim_origin[i] + (s1->aim_origin[i] - s0.aim_origin[i]) * alpha;
                    } else if (rel0) {
                        const float allyCoord = CRefAt<float>(ctx.ally, kOffUPlayerPos + static_cast<std::size_t>(i) * 4U);
                        dst.aim_origin[i] = allyCoord + s0.aim_origin[i];
                    } else if (!rel1) {
                        dst.aim_origin[i] = s0.aim_origin[i] + (s1->aim_origin[i] - s0.aim_origin[i]) * alpha;
                    } else {
                        dst.aim_origin[i] = s0.aim_origin[i];
                    }
                    dst.aim_dir[i] = s0.aim_dir[i] + (s1->aim_dir[i] - s0.aim_dir[i]) * alpha;
                }
                const float len2 = dst.aim_dir[0] * dst.aim_dir[0]
                                 + dst.aim_dir[1] * dst.aim_dir[1]
                                 + dst.aim_dir[2] * dst.aim_dir[2];
                if (len2 > 1e-6f) {
                    const float inv = 1.0f / std::sqrt(len2);
                    dst.aim_dir[0] *= inv;
                    dst.aim_dir[1] *= inv;
                    dst.aim_dir[2] *= inv;
                }
            } else {
                for (int i = 0; i < 3; ++i) {
                    if (rel0) {
                        const float allyCoord = CRefAt<float>(ctx.ally, kOffUPlayerPos + static_cast<std::size_t>(i) * 4U);
                        dst.aim_origin[i] = allyCoord + s0.aim_origin[i];
                    } else {
                        dst.aim_origin[i] = s0.aim_origin[i];
                    }
                    dst.aim_dir[i] = s0.aim_dir[i];
                }
            }
        };

        const float totalDur = std::max(g_recorder.header.total_duration_sec,
                                        g_recorder.samples.back().t_sec);
        const std::uint64_t startBits =
            g_recorder.samples[std::min<std::size_t>(replay.cursor_idx, totalN - 1U)].vpad_bits;
        std::uint64_t skippedRises = 0ULL;
        std::uint64_t skippedFalls = 0ULL;
        bool sawMenuExit9F8 = false;

        if (replay.first_sample) {
            replay.first_sample = false;
            replay.cursor_idx = 0U;
            replay.playback_t = g_recorder.samples[0].t_sec;
            sawMenuExit9F8 = ((g_recorder.samples[0].flags & kMhaFlagMenuExit9F8) != 0U);
            replay.EnqueueOneShotsFromSample(g_recorder.samples[0]);
        } else {
            const float stepDt = std::clamp(ctx.dt, 0.0f, 0.1f) *
                                 std::clamp(SanitizeFloat(g_recorder.playback_speed, 1.0f), 0.05f, 8.0f);
            float curT = replay.playback_t + stepDt;

            if (totalN == 1U || totalDur <= 1e-5f || curT >= totalDur) {
                // Collect any remaining samples up to the end of the tape, preserving sub-frame taps
                // without delaying button releases.
                bool advancedAny = false;
                std::uint64_t prevBits = startBits;
                while (replay.cursor_idx + 1U < totalN) {
                    ++replay.cursor_idx;
                    const MhaSample& s = g_recorder.samples[replay.cursor_idx];
                    skippedRises |= (s.vpad_bits & ~prevBits);
                    skippedFalls |= (prevBits & ~s.vpad_bits);
                    prevBits = s.vpad_bits;
                    sawMenuExit9F8 = sawMenuExit9F8 || ((s.flags & kMhaFlagMenuExit9F8) != 0U);
                    replay.EnqueueOneShotsFromSample(s);
                    advancedAny = true;
                }

                replay.playback_t = totalDur;
                const bool hasPendingFifo = replay.HasPendingOneShots();

                if (g_recorder.loop_enabled) {
                    // Finish draining tail one-shots & settle frames from pass N before resetting
                    // Ally transient state and starting pass N+1 cleanly on the next tick.
                    if (advancedAny || hasPendingFifo) {
                        if (advancedAny) {
                            const MhaSample& last = g_recorder.samples.back();
                            sawMenuExit9F8 = sawMenuExit9F8 || ((last.flags & kMhaFlagMenuExit9F8) != 0U);
                            const std::uint64_t subFrameTaps = sawMenuExit9F8
                                ? 0ULL
                                : ((skippedRises & skippedFalls) & ~startBits & ~last.vpad_bits);
                            out.vpad_bits                = last.vpad_bits | subFrameTaps;
                            out.menu_9f8                 = sawMenuExit9F8 ? 1U : 0U;
                            out.lx                       = last.lx;
                            out.ly                       = last.ly;
                            out.rx                       = last.rx;
                            out.ry                       = last.ry;
                            out.cam_rel                  = last.cam_rel;
                            out.has_virtual_cam          = (last.has_virtual_cam != 0U);
                            out.virtual_cam_yaw          = last.virtual_cam_yaw;
                            out.virtual_cam_pitch        = last.virtual_cam_pitch;
                            out.req_ammo_item_id         = last.req_ammo_item_id;
                            out.req_special_ammo         = last.req_special_ammo;
                            out.req_coating_cursor       = last.req_coating_cursor;
                            out.req_coating_direct_equip = ((last.flags & kMhaFlagCoatingDirect) != 0U);
                            applyExplicitAimFromSample(last, nullptr, 0.0f, out);
                        }
                        if (replay.DrainOneShotsToOutput(out)) {
                            replay.tail_drain_frames = std::max<std::uint32_t>(replay.tail_drain_frames, 6U);
                        }
                        return;
                    }
                    if (replay.tail_drain_frames > 0U) {
                        --replay.tail_drain_frames;
                        return;
                    }
                    // Emit 1 neutral wrap frame and arm transient-state reset BEFORE sample 0 of next loop.
                    replay.ClearQueues();
                    replay.cursor_idx           = 0U;
                    replay.playback_t           = 0.0f;
                    replay.first_sample  = true;
                    replay.need_align_start_pos = g_recorder.align_start_pos;
                    replay.need_reset_transient.store(true, std::memory_order_release);
                    return;
                }

                // Non-looping end-of-tape handling.
                if (!advancedAny && !hasPendingFifo) {
                    if (replay.tail_drain_frames > 0U) {
                        --replay.tail_drain_frames;
                        if (replay.tail_drain_frames == 0U) {
                            replay.active = false;
                        }
                        return;
                    }
                    replay.active = false;
                    return;
                }

                // Emit final sample (on the tick that reached it) & drain one-shots with settle window.
                if (advancedAny) {
                    const MhaSample& last = g_recorder.samples.back();
                    sawMenuExit9F8 = sawMenuExit9F8 || ((last.flags & kMhaFlagMenuExit9F8) != 0U);
                    const std::uint64_t subFrameTaps = sawMenuExit9F8
                        ? 0ULL
                        : ((skippedRises & skippedFalls) & ~startBits & ~last.vpad_bits);
                    out.vpad_bits                = last.vpad_bits | subFrameTaps;
                    out.menu_9f8                 = sawMenuExit9F8 ? 1U : 0U;
                    out.lx                       = last.lx;
                    out.ly                       = last.ly;
                    out.rx                       = last.rx;
                    out.ry                       = last.ry;
                    out.cam_rel                  = last.cam_rel;
                    out.has_virtual_cam          = (last.has_virtual_cam != 0U);
                    out.virtual_cam_yaw          = last.virtual_cam_yaw;
                    out.virtual_cam_pitch        = last.virtual_cam_pitch;
                    out.req_ammo_item_id         = last.req_ammo_item_id;
                    out.req_special_ammo         = last.req_special_ammo;
                    out.req_coating_cursor       = last.req_coating_cursor;
                    out.req_coating_direct_equip = ((last.flags & kMhaFlagCoatingDirect) != 0U);
                    applyExplicitAimFromSample(last, nullptr, 0.0f, out);
                }
                if (replay.DrainOneShotsToOutput(out)) {
                    replay.tail_drain_frames = std::max<std::uint32_t>(replay.tail_drain_frames, 6U);
                }
                if (!replay.HasPendingOneShots() && replay.tail_drain_frames == 0U) {
                    replay.active = false;
                }
                return;
            } else {
                std::uint64_t prevBits = startBits;
                while (replay.cursor_idx + 1U < totalN &&
                       g_recorder.samples[replay.cursor_idx + 1U].t_sec <= curT) {
                    ++replay.cursor_idx;
                    const MhaSample& s = g_recorder.samples[replay.cursor_idx];
                    skippedRises |= (s.vpad_bits & ~prevBits);
                    skippedFalls |= (prevBits & ~s.vpad_bits);
                    prevBits = s.vpad_bits;
                    sawMenuExit9F8 = sawMenuExit9F8 || ((s.flags & kMhaFlagMenuExit9F8) != 0U);
                    replay.EnqueueOneShotsFromSample(s);
                }
                replay.playback_t = curT;
            }
        }

        const std::size_t i0 = std::min<std::size_t>(replay.cursor_idx, totalN - 1U);
        const std::size_t i1 = std::min(i0 + 1U, totalN - 1U);
        const MhaSample& s0 = g_recorder.samples[i0];
        const MhaSample& s1 = g_recorder.samples[i1];

        float alpha = 0.0f;
        const float span = s1.t_sec - s0.t_sec;
        if (i1 > i0 && span > 1e-6f) {
            alpha = std::clamp((replay.playback_t - s0.t_sec) / span, 0.0f, 1.0f);
        }

        sawMenuExit9F8 = sawMenuExit9F8 || ((s0.flags & kMhaFlagMenuExit9F8) != 0U);
        const std::uint64_t subFrameTaps = sawMenuExit9F8
            ? 0ULL
            : ((skippedRises & skippedFalls) & ~startBits & ~s0.vpad_bits);
        out.vpad_bits = s0.vpad_bits | subFrameTaps;
        out.menu_9f8  = sawMenuExit9F8 ? 1U : 0U;
        LerpStickPolar(s0.lx, s0.ly, s1.lx, s1.ly, alpha, out.lx, out.ly);
        LerpStickPolar(s0.rx, s0.ry, s1.rx, s1.ry, alpha, out.rx, out.ry);
        out.cam_rel   = s0.cam_rel;

        out.has_virtual_cam = (s0.has_virtual_cam != 0U);
        if (out.has_virtual_cam) {
            if (s1.has_virtual_cam != 0U) {
                out.virtual_cam_yaw   = LerpAngleShortest(s0.virtual_cam_yaw, s1.virtual_cam_yaw, alpha);
                out.virtual_cam_pitch = s0.virtual_cam_pitch + (s1.virtual_cam_pitch - s0.virtual_cam_pitch) * alpha;
            } else {
                out.virtual_cam_yaw   = s0.virtual_cam_yaw;
                out.virtual_cam_pitch = s0.virtual_cam_pitch;
            }
        }

        applyExplicitAimFromSample(s0, &s1, alpha, out);

        out.req_ammo_item_id         = s0.req_ammo_item_id;
        out.req_special_ammo         = s0.req_special_ammo;
        out.req_coating_cursor       = s0.req_coating_cursor;
        out.req_coating_direct_equip = ((s0.flags & kMhaFlagCoatingDirect) != 0U);

        replay.DrainOneShotsToOutput(out);
    }
};

StandbyInputProvider   g_standby_provider;
BasicMoveInputProvider g_basic_provider;
MirrorInputProvider    g_mirror_provider;
RecordedInputProvider  g_replay_provider;
GamepadInputProvider   g_gamepad_provider;

SRWLOCK                g_provider_lock = SRWLOCK_INIT;
IAllyInputProvider*    g_external_provider = nullptr;
std::atomic<bool>      g_has_external_provider{false};

} // namespace

void PlayerReplayState::ClearQueues() {
    fifo_items.clear();
    fifo_gestures.clear();
    fifo_crafts.clear();
    fifo_mash_count   = 0U;
    tail_drain_frames = 0U;
}

bool PlayerReplayState::HasPendingOneShots() const {
    return !fifo_items.empty() || !fifo_gestures.empty() ||
           !fifo_crafts.empty() || (fifo_mash_count > 0U);
}

void PlayerReplayState::EnqueueOneShotsFromSample(const MhaSample& s) {
    if (s.req_item_id != 0U && fifo_items.size() < kMaxPendingOneShots) {
        fifo_items.push_back(PendingItemReq{
            s.req_item_id,
            (s.flags & kMhaFlagItemShortcut) != 0U
        });
    }
    if (s.req_gesture_id >= 0 && fifo_gestures.size() < kMaxPendingOneShots) {
        fifo_gestures.push_back(PendingGestureReq{
            s.req_gesture_id,
            s.req_gesture_subflag
        });
    }
    if ((s.req_craft_recipe_id >= 0 || s.req_craft_result_item_id != 0U) &&
        s.req_craft_count != 0 &&
        fifo_crafts.size() < kMaxPendingOneShots) {
        fifo_crafts.push_back(PendingCraftReq{
            s.req_craft_recipe_id,
            s.req_craft_result_item_id,
            s.req_craft_count
        });
    }
    if ((s.flags & kMhaFlagMash) != 0U && fifo_mash_count < kMaxPendingOneShots) {
        ++fifo_mash_count;
    }
}

bool PlayerReplayState::DrainOneShotsToOutput(AllyFrameInput& out) {
    bool poppedAny = false;
    if (!fifo_items.empty()) {
        out.req_item_id            = fifo_items.front().item_id;
        out.req_item_from_shortcut = fifo_items.front().from_shortcut;
        fifo_items.pop_front();
        poppedAny = true;
    }
    if (!fifo_gestures.empty()) {
        out.req_gesture_id      = fifo_gestures.front().gesture_id;
        out.req_gesture_subflag = fifo_gestures.front().sub_flag;
        fifo_gestures.pop_front();
        poppedAny = true;
    }
    if (!fifo_crafts.empty()) {
        out.req_craft_recipe_id      = fifo_crafts.front().recipe_id;
        out.req_craft_result_item_id = fifo_crafts.front().result_item_id;
        out.req_craft_count          = fifo_crafts.front().count;
        fifo_crafts.pop_front();
        poppedAny = true;
    }
    if (fifo_mash_count > 0U) {
        out.mash_trigger = true;
        --fifo_mash_count;
        poppedAny = true;
    }
    return poppedAny;
}

void PlayerReplayState::ResetCursor() {
    first_sample = true;
    cursor_idx = 0U;
    playback_t = 0.0f;
    need_align_start_pos = false;
    need_reset_transient.store(false, std::memory_order_release);
    ClearQueues();
}

void SetExternalInputProvider(IAllyInputProvider* provider) {
    ExclusiveLockGuard guard(g_provider_lock);
    g_external_provider = provider;
    g_has_external_provider.store(provider != nullptr, std::memory_order_release);
}

bool HasExternalInputProvider() {
    return g_has_external_provider.load(std::memory_order_acquire);
}

bool IsEffectiveMirrorMode(const LocalPlayerContext& ctx) {
    return !IsSlotUsingLiveHostInput(ctx) &&
           (ctx.identity.slot_id != kPrimaryAllySlotId || !HasExternalInputProvider()) &&
           ctx.policy.mode.load(std::memory_order_relaxed) == kModeMirror;
}

void SampleAllyInput(std::int32_t mode, const AllyInputContext& ctx, AllyFrameInput& out) {
    SharedLockGuard guard(g_provider_lock);
    IAllyInputProvider* provider = ctx.ctx->identity.slot_id == kPrimaryAllySlotId ? g_external_provider : nullptr;
    auto kind = PlayerDriverKind::ExternalC11;
    if (!provider) {
        switch (mode) {
            case kModeMirror:
                provider = &g_mirror_provider;
                kind = PlayerDriverKind::Mirror;
                break;
            case kModeBasicMove:
                provider = &g_basic_provider;
                kind = PlayerDriverKind::BasicMove;
                break;
            case kModeReplay:
                provider = &g_replay_provider;
                kind = PlayerDriverKind::Replay;
                break;
            case kModeGamepad:
                provider = &g_gamepad_provider;
                kind = PlayerDriverKind::HumanGamepad;
                break;
            default:
                provider = &g_standby_provider;
                kind = PlayerDriverKind::Standby;
                break;
        }
    }
    ctx.ctx->input.driver_kind.store(static_cast<std::int32_t>(kind), std::memory_order_relaxed);
    provider->Sample(ctx, out);
}

void MhwAllyFrameInputToInternal(const MhwAllyFrameInput& src, AllyFrameInput& dst) {
    dst = AllyFrameInput{};
    dst.vpad_bits                = src.vpadBits;
    dst.lx                       = std::clamp(SanitizeFloat(src.lx, 0.0f), -1.0f, 1.0f);
    dst.ly                       = std::clamp(SanitizeFloat(src.ly, 0.0f), -1.0f, 1.0f);
    dst.rx                       = std::clamp(SanitizeFloat(src.rx, 0.0f), -1.0f, 1.0f);
    dst.ry                       = std::clamp(SanitizeFloat(src.ry, 0.0f), -1.0f, 1.0f);
    dst.cam_rel                  = src.camRel ? 1U : 0U;
    dst.menu_block_9f1           = src.menuBlock9f1 ? 1U : 0U;
    dst.allow_ctrl_9f2           = src.allowCtrl9f2 ? 1U : 0U;
    dst.menu_block_4baa          = src.menuBlock4baa ? 1U : 0U;
    dst.menu_9f8                 = src.menu9f8 ? 1U : 0U;
    dst.has_virtual_cam          = (src.hasVirtualCam != 0U);
    dst.virtual_cam_yaw          = WrapAnglePi(src.virtualCamYaw);
    dst.virtual_cam_pitch        = std::clamp(SanitizeFloat(src.virtualCamPitch, 0.0f), -kPi * 0.5f, kPi * 0.5f);
    dst.has_explicit_aim         = (src.hasExplicitAim != 0U);
    dst.use_engine_aim_raycast   = (src.useEngineAimRaycast != 0U);
    for (int i = 0; i < 3; ++i) {
        dst.aim_origin[i]  = SanitizeFloat(src.aimOrigin[i], 0.0f);
        dst.aim_dir[i]     = SanitizeFloat(src.aimDir[i], 0.0f);
        dst.reticle_pos[i] = SanitizeFloat(src.reticlePos[i], 0.0f);
    }
    dst.mash_trigger             = (src.mashTrigger != 0U);
    dst.auto_sheathe_enabled     = (src.autoSheatheEnabled != 0U);
    dst.req_item_id              = src.reqItemId;
    dst.req_item_from_shortcut   = (src.reqItemFromShortcut != 0U);
    dst.req_gesture_id           = src.reqGestureId;
    dst.req_ammo_item_id         = src.reqAmmoItemId;
    dst.req_special_ammo         = src.reqSpecialAmmo;
    dst.req_coating_cursor       = src.reqCoatingCursor;
    dst.req_coating_direct_equip = (src.reqCoatingDirectEquip != 0U);
    dst.req_craft_recipe_id      = src.reqCraftRecipeId;
    dst.req_craft_result_item_id = src.reqCraftResultItemId;
    dst.req_craft_count          = src.reqCraftCount;
    dst.interact_policy          = src.interactPolicy;
    dst.interact_target_kind     = src.interactTargetKind;
    dst.interact_allow_mask      = src.interactAllowMask;
}

bool StartInputRecording() {
    ExclusiveLockGuard guard(g_recorder.lock);
    g_recorder.samples.clear();
    std::memset(&g_recorder.header, 0, sizeof(g_recorder.header));
    std::memcpy(g_recorder.header.magic, "MHA1", 4U);
    g_recorder.header.version          = kMhaVersion;
    g_recorder.header.recorded_wp_type = -1;
    g_recorder.header.recorded_area_id = -1;
    g_recorder.rec_elapsed_sec         = 0.0f;
    g_recorder.pending_rec_item_id          = 0U;
    g_recorder.pending_rec_item_shortcut    = false;
    g_recorder.pending_rec_gesture_id       = -1;
    g_recorder.pending_rec_gesture_subflag  = 0U;
    g_recorder.pending_rec_craft_result_id  = 0U;
    g_recorder.pending_rec_craft_count      = 0;
    g_recorder.rec_prev_menu_4baa           = false;
    g_recorder.has_pending_sample           = false;
    g_players.ForEachAlly([](LocalPlayerContext& ctx) {
        ctx.input.replay.active = false;
        ctx.input.replay.ResetCursor();
    });
    g_recorder.state                   = MHW_ALLY_RECORDER_RECORDING;
    g_recorder.fast_state.store(MHW_ALLY_RECORDER_RECORDING, std::memory_order_release);
    Logf("[REC ] Started input recording.");
    return true;
}

void StopInputRecording() {
    std::size_t count = 0U;
    float dur = 0.0f;
    {
        ExclusiveLockGuard guard(g_recorder.lock);
        if (g_recorder.state == MHW_ALLY_RECORDER_RECORDING) {
            g_recorder.CommitPendingSampleLocked(false, 0.0f, 0.0f);
            g_recorder.FlushPendingRecordedOneShotsLocked();
            g_recorder.header.sample_count       = static_cast<std::uint32_t>(g_recorder.samples.size());
            g_recorder.header.total_duration_sec = g_recorder.rec_elapsed_sec;
            g_recorder.state = MHW_ALLY_RECORDER_IDLE;
            g_recorder.fast_state.store(MHW_ALLY_RECORDER_IDLE, std::memory_order_release);
            count = g_recorder.samples.size();
            dur   = g_recorder.rec_elapsed_sec;
        }
    }
    if (count > 0U) {
        Logf("[REC ] Stopped recording (%zu samples, %.2fs).", count, dur);
    }
}

bool StartInputReplayForSlot(LocalPlayerContext& ctx, bool resetCursor) {
    ExclusiveLockGuard guard(g_recorder.lock);
    if (g_recorder.state == MHW_ALLY_RECORDER_RECORDING) {
        g_recorder.CommitPendingSampleLocked(false, 0.0f, 0.0f);
        g_recorder.FlushPendingRecordedOneShotsLocked();
        g_recorder.header.sample_count = static_cast<std::uint32_t>(g_recorder.samples.size());
        g_recorder.header.total_duration_sec = g_recorder.rec_elapsed_sec;
        if (g_recorder.samples.empty()) return false;
        g_recorder.state = MHW_ALLY_RECORDER_IDLE;
        g_recorder.fast_state.store(MHW_ALLY_RECORDER_IDLE, std::memory_order_release);
    }
    if (g_recorder.samples.empty()) return false;

    auto& replay = ctx.input.replay;
    if (resetCursor) {
        replay.ResetCursor();
        replay.need_align_start_pos = g_recorder.align_start_pos;
        replay.need_reset_transient.store(true, std::memory_order_release);
    }
    replay.active = true;
    if (ctx.identity.slot_id != kPrimaryAllySlotId || !HasExternalInputProvider()) {
        ctx.policy.mode.store(kModeReplay, std::memory_order_relaxed);
    }
    Logf("[REC ] Started input replay (slot=%u, reset=%d).", ctx.identity.slot_id, resetCursor ? 1 : 0);
    return true;
}

bool StartInputReplay(bool resetCursor) {
    return StartInputReplayForSlot(g_players.PrimaryAlly(), resetCursor);
}

bool ConsumeReplayStartResetRequest(LocalPlayerContext& ctx) {
    return ctx.input.replay.need_reset_transient.exchange(false, std::memory_order_acq_rel);
}

bool ConsumeReplayStartResetRequest() {
    return ConsumeReplayStartResetRequest(g_players.PrimaryAlly());
}

void StopInputReplayForSlot(LocalPlayerContext& ctx) {
    ExclusiveLockGuard guard(g_recorder.lock);
    auto& replay = ctx.input.replay;
    replay.active = false;
    replay.ClearQueues();
    replay.need_reset_transient.store(false, std::memory_order_release);
    std::int32_t expected = kModeReplay;
    ctx.policy.mode.compare_exchange_strong(expected, kModeStandby, std::memory_order_relaxed);
}

void StopInputReplay() {
    StopInputReplayForSlot(g_players.PrimaryAlly());
}

void SetReplayOptions(float speed, bool loopEnabled, bool alignStartPos) {
    ExclusiveLockGuard guard(g_recorder.lock);
    const float safeSpeed = SanitizeFloat(speed, 1.0f);
    g_recorder.playback_speed  = std::clamp(safeSpeed, 0.05f, 8.0f);
    g_recorder.loop_enabled    = loopEnabled;
    g_recorder.align_start_pos = alignStartPos;
}

void GetInputRecorderStatusForSlot(const LocalPlayerContext& ctx, MhwAllyRecorderStatus& outStatus) {
    std::memset(&outStatus, 0, sizeof(outStatus));
    outStatus.structSize = static_cast<std::uint32_t>(sizeof(outStatus));
    SharedLockGuard guard(g_recorder.lock);
    const auto& replay = ctx.input.replay;
    outStatus.state            = replay.active ? static_cast<std::uint32_t>(MHW_ALLY_RECORDER_REPLAYING) : g_recorder.state;
    outStatus.sampleCount      = static_cast<std::uint32_t>(g_recorder.samples.size());
    outStatus.cursorIndex      = replay.cursor_idx;
    outStatus.elapsedSec       = (g_recorder.state == MHW_ALLY_RECORDER_RECORDING)
                                   ? g_recorder.rec_elapsed_sec
                                   : replay.playback_t;
    outStatus.totalDurationSec = (g_recorder.state == MHW_ALLY_RECORDER_RECORDING)
                                   ? g_recorder.rec_elapsed_sec
                                   : g_recorder.header.total_duration_sec;
    outStatus.playbackSpeed    = g_recorder.playback_speed;
    outStatus.loopEnabled      = g_recorder.loop_enabled ? 1U : 0U;
    outStatus.alignStartPos    = g_recorder.align_start_pos ? 1U : 0U;
    outStatus.recordedWpType   = g_recorder.header.recorded_wp_type;
    outStatus.recordedAreaId   = g_recorder.header.recorded_area_id;
}

void GetInputRecorderStatus(MhwAllyRecorderStatus& outStatus) {
    GetInputRecorderStatusForSlot(g_players.PrimaryAlly(), outStatus);
}

bool SaveInputRecording(const char* pathUtf8) {
    std::wstring dstPathW;
    if (!ResolveRecordingPathW(pathUtf8, dstPathW)) {
        return false;
    }

    MhaFileHeader hdrCopy = {};
    std::vector<MhaSample> samplesCopy;
    {
        SharedLockGuard guard(g_recorder.lock);
        if (g_recorder.samples.empty()) {
            return false;
        }
        hdrCopy = g_recorder.header;
        std::memcpy(hdrCopy.magic, "MHA1", 4U);
        hdrCopy.version            = kMhaVersion;
        hdrCopy.sample_count       = static_cast<std::uint32_t>(g_recorder.samples.size());
        hdrCopy.total_duration_sec = (g_recorder.state == MHW_ALLY_RECORDER_RECORDING)
                                       ? g_recorder.rec_elapsed_sec
                                       : g_recorder.header.total_duration_sec;
        samplesCopy = g_recorder.samples;
    }

    EnsureParentDirectoriesExist(dstPathW);
    const std::wstring tmpPathW = dstPathW + L".tmp";

    HANDLE hFile = CreateFileW(
        tmpPathW.c_str(), GENERIC_WRITE, 0U, nullptr,
        CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) {
        return false;
    }

    const bool ok =
        WriteAllBytes(hFile, &hdrCopy, sizeof(hdrCopy)) &&
        WriteAllBytes(hFile, samplesCopy.data(), samplesCopy.size() * sizeof(MhaSample)) &&
        (FlushFileBuffers(hFile) != FALSE);
    CloseHandle(hFile);

    if (!ok) {
        DeleteFileW(tmpPathW.c_str());
        return false;
    }
    if (!MoveFileExW(tmpPathW.c_str(), dstPathW.c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(tmpPathW.c_str());
        return false;
    }
    Logf("[REC ] Saved recording (%u samples, %.2fs).",
         static_cast<unsigned>(hdrCopy.sample_count), hdrCopy.total_duration_sec);
    return true;
}

bool LoadInputRecording(const char* pathUtf8) {
    std::wstring srcPathW;
    if (!ResolveRecordingPathW(pathUtf8, srcPathW)) {
        return false;
    }

    HANDLE hFile = CreateFileW(
        srcPathW.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr,
        OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (hFile == INVALID_HANDLE_VALUE) {
        return false;
    }

    LARGE_INTEGER fileSize{};
    if (!GetFileSizeEx(hFile, &fileSize) ||
        fileSize.QuadPart < static_cast<LONGLONG>(sizeof(MhaFileHeader))) {
        CloseHandle(hFile);
        return false;
    }

    MhaFileHeader hdr = {};
    if (!ReadAllBytes(hFile, &hdr, sizeof(hdr))) {
        CloseHandle(hFile);
        return false;
    }

    if (std::memcmp(hdr.magic, "MHA1", 4U) != 0 ||
        (hdr.version != kMhaVersionV1 && hdr.version != kMhaVersion) ||
        hdr.sample_count == 0U ||
        hdr.sample_count > kMaxRecordedSamples) {
        CloseHandle(hFile);
        return false;
    }

    const std::uint64_t expectedSize =
        static_cast<std::uint64_t>(sizeof(MhaFileHeader)) +
        static_cast<std::uint64_t>(hdr.sample_count) * static_cast<std::uint64_t>(sizeof(MhaSample));
    if (static_cast<std::uint64_t>(fileSize.QuadPart) != expectedSize) {
        CloseHandle(hFile);
        return false;
    }

    std::vector<MhaSample> loaded(hdr.sample_count);
    const bool readOk = ReadAllBytes(hFile, loaded.data(), loaded.size() * sizeof(MhaSample));
    CloseHandle(hFile);
    if (!readOk) {
        return false;
    }

    // Sanitize all loaded sample floats and header start transform against NaN / ±Inf / corrupted files.
    float prevT = 0.0f;
    for (MhaSample& s : loaded) {
        if (!std::isfinite(s.t_sec) || s.t_sec < prevT) {
            s.t_sec = prevT;
        }
        prevT = s.t_sec;

        s.dt                = std::clamp(SanitizeFloat(s.dt, 0.0f), 0.0f, 0.1f);
        s.lx                = std::clamp(SanitizeFloat(s.lx, 0.0f), -1.0f, 1.0f);
        s.ly                = std::clamp(SanitizeFloat(s.ly, 0.0f), -1.0f, 1.0f);
        s.rx                = std::clamp(SanitizeFloat(s.rx, 0.0f), -1.0f, 1.0f);
        s.ry                = std::clamp(SanitizeFloat(s.ry, 0.0f), -1.0f, 1.0f);
        s.virtual_cam_yaw   = WrapAnglePi(s.virtual_cam_yaw);
        s.virtual_cam_pitch = std::clamp(SanitizeFloat(s.virtual_cam_pitch, 0.0f), -kPi * 0.5f, kPi * 0.5f);
        for (int i = 0; i < 3; ++i) {
            s.aim_origin[i] = SanitizeFloat(s.aim_origin[i], 0.0f);
            s.aim_dir[i]    = SanitizeFloat(s.aim_dir[i], 0.0f);
        }
        if (hdr.version == kMhaVersionV1) {
            s.flags &= static_cast<std::uint8_t>(~kMhaFlagAimOriginRel);
            s.req_gesture_subflag = 0U;
        }
    }
    if (!std::isfinite(hdr.total_duration_sec) || hdr.total_duration_sec < loaded.back().t_sec) {
        hdr.total_duration_sec = loaded.back().t_sec;
    }
    if ((hdr.flags & kMhaHeaderFlagStartPos) != 0U) {
        const bool posFinite =
            std::isfinite(hdr.start_pos[0]) &&
            std::isfinite(hdr.start_pos[1]) &&
            std::isfinite(hdr.start_pos[2]);
        const bool quatFinite =
            std::isfinite(hdr.start_quat[0]) &&
            std::isfinite(hdr.start_quat[1]) &&
            std::isfinite(hdr.start_quat[2]) &&
            std::isfinite(hdr.start_quat[3]);
        const float qLen2 = quatFinite
            ? (hdr.start_quat[0] * hdr.start_quat[0] +
               hdr.start_quat[1] * hdr.start_quat[1] +
               hdr.start_quat[2] * hdr.start_quat[2] +
               hdr.start_quat[3] * hdr.start_quat[3])
            : 0.0f;
        if (!posFinite || !quatFinite || qLen2 <= 1e-6f) {
            hdr.flags &= ~kMhaHeaderFlagStartPos;
            std::memset(hdr.start_pos, 0, sizeof(hdr.start_pos));
            std::memset(hdr.start_quat, 0, sizeof(hdr.start_quat));
        }
    }
    if ((hdr.flags & kMhaHeaderFlagStartCam) != 0U) {
        if (!std::isfinite(hdr.start_cam_yaw) || !std::isfinite(hdr.start_cam_pitch)) {
            hdr.flags &= ~kMhaHeaderFlagStartCam;
            hdr.start_cam_yaw   = 0.0f;
            hdr.start_cam_pitch = 0.0f;
        } else {
            hdr.start_cam_yaw   = WrapAnglePi(hdr.start_cam_yaw);
            hdr.start_cam_pitch = std::clamp(hdr.start_cam_pitch, -kPi * 0.5f, kPi * 0.5f);
        }
    } else {
        hdr.start_cam_yaw   = 0.0f;
        hdr.start_cam_pitch = 0.0f;
    }

    {
        ExclusiveLockGuard guard(g_recorder.lock);
        g_recorder.state = MHW_ALLY_RECORDER_IDLE;
        g_recorder.fast_state.store(MHW_ALLY_RECORDER_IDLE, std::memory_order_release);
        g_recorder.header              = hdr;
        g_recorder.samples             = std::move(loaded);
        g_recorder.rec_elapsed_sec     = hdr.total_duration_sec;
        g_recorder.has_pending_sample  = false;
        g_players.ForEachAlly([](LocalPlayerContext& ctx) {
            ctx.input.replay.active = false;
            ctx.input.replay.ResetCursor();
        });
    }
    Logf("[REC ] Loaded recording (%u samples, %.2fs, wp=%d, area=%d).",
         static_cast<unsigned>(hdr.sample_count), hdr.total_duration_sec,
         hdr.recorded_wp_type, hdr.recorded_area_id);
    return true;
}

bool IsInputRecordingActive() {
    return g_recorder.fast_state.load(std::memory_order_acquire) == MHW_ALLY_RECORDER_RECORDING;
}

void RecordHostPreCamTick(void* mainPl, void* mainCtrl, float dt) {
    if (g_recorder.fast_state.load(std::memory_order_acquire) != MHW_ALLY_RECORDER_RECORDING) {
        return;
    }
    if (!mainPl || !mainCtrl || !IsUnitLive(mainPl)) {
        return;
    }

    const float clampedDt = std::clamp(dt, 0.0f, 0.1f);
    MhaSample sample{};
    sample.dt = clampedDt;

    sample.vpad_bits = CRefAt<std::uint64_t>(mainCtrl, kOffPlMasterVPadBits);
    sample.lx        = CRefAt<float>(mainCtrl, kOffPlMasterVPadLStickX);
    sample.ly        = CRefAt<float>(mainCtrl, kOffPlMasterVPadLStickY);
    sample.rx        = CRefAt<float>(mainCtrl, kOffPlMasterVPadRStickX);
    sample.ry        = CRefAt<float>(mainCtrl, kOffPlMasterVPadRStickY);
    sample.cam_rel   = CRefAt<std::uint8_t>(mainCtrl, kOffPlMasterCamRelative);

    float preYaw = 0.0f;
    float prePitch = 0.0f;
    const bool hasPreCam = ReadHostNativeCamYawPitch(mainPl, preYaw, prePitch);
    if (hasPreCam) {
        sample.has_virtual_cam   = 1U;
        sample.virtual_cam_yaw   = preYaw;
        sample.virtual_cam_pitch = prePitch;
    }

    // Record Host OTS relative ray origin (mainPl+0x13620 - mPos) and resolved aim direction
    // (preferring uPlayer::getAimTargetPos 0x141F62510 - origin over raw 0x7DB0) while aiming (flag 0x23).
    if (((CRefAt<std::uint32_t>(mainPl, kOffUPlayerSpecialFlags1) >> 3) & 1U) != 0U) {
        const float mpx = CRefAt<float>(mainPl, kOffUPlayerPos + 0U);
        const float mpy = CRefAt<float>(mainPl, kOffUPlayerPos + 4U);
        const float mpz = CRefAt<float>(mainPl, kOffUPlayerPos + 8U);

        float ox = mpx;
        float oy = mpy + 140.0f;
        float oz = mpz;

        const float retOx = CRefAt<float>(mainPl, kOffUPlayerReticlePos + 0U);
        const float retOy = CRefAt<float>(mainPl, kOffUPlayerReticlePos + 4U);
        const float retOz = CRefAt<float>(mainPl, kOffUPlayerReticlePos + 8U);
        if (std::isfinite(retOx) && std::isfinite(retOy) && std::isfinite(retOz) &&
            (retOx != 0.0f || retOy != 0.0f || retOz != 0.0f)) {
            const float relX = retOx - mpx;
            const float relY = retOy - mpy;
            const float relZ = retOz - mpz;
            const float relDist2 = relX * relX + relY * relY + relZ * relZ;
            if (relDist2 <= 600.0f * 600.0f) {
                ox = retOx;
                oy = retOy;
                oz = retOz;
                sample.aim_origin[0] = relX;
                sample.aim_origin[1] = relY;
                sample.aim_origin[2] = relZ;
                sample.flags |= kMhaFlagAimOriginRel;
            }
        }

        bool gotAimDir = false;
        const float* targetPos = EngineFn<FnUPlayerGetAimTargetPos_t>(
            g_base, kRvaFnUPlayerGetAimTargetPos)(mainPl);
        if (targetPos &&
            std::isfinite(targetPos[0]) && std::isfinite(targetPos[1]) && std::isfinite(targetPos[2]) &&
            (targetPos[0] != 0.0f || targetPos[1] != 0.0f || targetPos[2] != 0.0f)) {
            const float dtx = targetPos[0] - ox;
            const float dty = targetPos[1] - oy;
            const float dtz = targetPos[2] - oz;
            const float dLen2 = dtx * dtx + dty * dty + dtz * dtz;
            if (dLen2 > 25.0f) {
                const float inv = 1.0f / std::sqrt(dLen2);
                sample.has_explicit_aim = 1U;
                sample.aim_dir[0]       = dtx * inv;
                sample.aim_dir[1]       = dty * inv;
                sample.aim_dir[2]       = dtz * inv;
                gotAimDir = true;
            }
        }
        if (!gotAimDir) {
            const float dx = CRefAt<float>(mainPl, kOffUPlayerAimVec3D + 0U);
            const float dy = CRefAt<float>(mainPl, kOffUPlayerAimVec3D + 4U);
            const float dz = CRefAt<float>(mainPl, kOffUPlayerAimVec3D + 8U);
            const float len2 = dx * dx + dy * dy + dz * dz;
            if (len2 > 1e-6f && std::isfinite(len2)) {
                const float inv = 1.0f / std::sqrt(len2);
                sample.has_explicit_aim = 1U;
                sample.aim_dir[0]       = dx * inv;
                sample.aim_dir[1]       = dy * inv;
                sample.aim_dir[2]       = dz * inv;
            } else {
                sample.flags &= static_cast<std::uint8_t>(~kMhaFlagAimOriginRel);
                sample.aim_origin[0] = 0.0f;
                sample.aim_origin[1] = 0.0f;
                sample.aim_origin[2] = 0.0f;
            }
        }
    }

    sample.req_gesture_id      = -1;
    sample.req_coating_cursor  = -2;
    sample.req_craft_recipe_id = -1;
    sample.req_special_ammo    = -1;

    const std::int32_t wpType = EngineFn<FnUPlayerGetWpType_t>(g_base, kRvaFnUPlayerGetWeaponType)(mainPl);
    void* mainWp = CRefAt<void*>(mainPl, kOffUPlayerCurWeapon);
    if (mainWp && IsUnitLive(mainWp)) {
        if (wpType == 11) {
            const std::uint32_t selItem = CRefAt<std::uint32_t>(mainWp, kOffUWpBowSelectedCoatingItem);
            if (selItem != 0U) {
                sample.req_coating_cursor =
                    EngineFn<FnBowCoatingItemIdToIdx_t>(g_base, kRvaFnBowCoatingItemIdToIdx)(selItem);
            } else if (CRefAt<std::int32_t>(mainWp, kOffUWpBowActiveCoatingIdx) < 0) {
                sample.req_coating_cursor = -1;
            }
        } else if (wpType == 12 || wpType == 13) {
            sample.req_ammo_item_id = CRefAt<std::uint32_t>(mainWp, kOffUWpGunSelAmmoItemId);
            if (wpType == 12) {
                sample.req_special_ammo =
                    (CRefAt<std::uint8_t>(mainWp, kOffUWpGunSpecialLoaded) != 0U) ? 1 : 0;
            }
        }
    }

    ExclusiveLockGuard guard(g_recorder.lock);
    if (g_recorder.state != MHW_ALLY_RECORDER_RECORDING) {
        return;
    }
    if (g_recorder.has_pending_sample) {
        g_recorder.CommitPendingSampleLocked(false, 0.0f, 0.0f);
    }
    if (g_recorder.samples.size() >= kMaxRecordedSamples) {
        g_recorder.header.sample_count       = static_cast<std::uint32_t>(g_recorder.samples.size());
        g_recorder.header.total_duration_sec = g_recorder.rec_elapsed_sec;
        g_recorder.state = MHW_ALLY_RECORDER_IDLE;
        g_recorder.fast_state.store(MHW_ALLY_RECORDER_IDLE, std::memory_order_release);
        Logf("[REC ] Recording reached max capacity (%zu samples); auto-stopped.", kMaxRecordedSamples);
        return;
    }

    if (g_recorder.samples.empty()) {
        g_recorder.header.recorded_wp_type = wpType;
        g_recorder.header.recorded_area_id = GetCurrentAreaId(g_base);
        g_recorder.header.start_pos[0]     = CRefAt<float>(mainPl, kOffUPlayerPos + 0U);
        g_recorder.header.start_pos[1]     = CRefAt<float>(mainPl, kOffUPlayerPos + 4U);
        g_recorder.header.start_pos[2]     = CRefAt<float>(mainPl, kOffUPlayerPos + 8U);
        g_recorder.header.start_quat[0]    = CRefAt<float>(mainPl, kOffUPlayerQuat + 0U);
        g_recorder.header.start_quat[1]    = CRefAt<float>(mainPl, kOffUPlayerQuat + 4U);
        g_recorder.header.start_quat[2]    = CRefAt<float>(mainPl, kOffUPlayerQuat + 8U);
        g_recorder.header.start_quat[3]    = CRefAt<float>(mainPl, kOffUPlayerQuat + 12U);
        g_recorder.header.flags           |= kMhaHeaderFlagStartPos;
        if (hasPreCam) {
            g_recorder.header.start_cam_yaw   = preYaw;
            g_recorder.header.start_cam_pitch = prePitch;
            g_recorder.header.flags          |= kMhaHeaderFlagStartCam;
        }
        g_recorder.rec_elapsed_sec         = 0.0f;
    } else {
        g_recorder.rec_elapsed_sec += clampedDt;
    }

    sample.t_sec = g_recorder.rec_elapsed_sec;

    bool curMenuBlock = (CRefAt<std::uint8_t>(mainCtrl, 0x4BAAU) != 0U);
    if (void* sPad = ReadGlobalPtr(g_base, kRvaGlobalSMhPad)) {
        const std::uint32_t m0 = CRefAt<std::uint32_t>(sPad, 0xE68U);
        const std::uint32_t m1 = CRefAt<std::uint32_t>(sPad, 0xE88U);
        if (((m0 | m1) & 0x43U) != 0U) {
            curMenuBlock = true;
        }
    }
    const bool hostMenu9f8 = (CRefAt<std::uint8_t>(mainCtrl, 0x9F8U) != 0U);
    if (hostMenu9f8 || (g_recorder.rec_prev_menu_4baa && !curMenuBlock)) {
        sample.flags |= kMhaFlagMenuExit9F8;
    }
    g_recorder.rec_prev_menu_4baa = curMenuBlock;

    // Drain any Host one-shot requests latched since the previous tick.
    if (g_recorder.pending_rec_item_id != 0U) {
        sample.req_item_id = g_recorder.pending_rec_item_id;
        if (g_recorder.pending_rec_item_shortcut) {
            sample.flags |= kMhaFlagItemShortcut;
        }
        g_recorder.pending_rec_item_id       = 0U;
        g_recorder.pending_rec_item_shortcut = false;
    }
    if (g_recorder.pending_rec_gesture_id >= 0) {
        sample.req_gesture_id      = g_recorder.pending_rec_gesture_id;
        sample.req_gesture_subflag = g_recorder.pending_rec_gesture_subflag;
        g_recorder.pending_rec_gesture_id      = -1;
        g_recorder.pending_rec_gesture_subflag = 0U;
    }
    if (g_recorder.pending_rec_craft_result_id != 0U && g_recorder.pending_rec_craft_count != 0) {
        sample.req_craft_result_item_id = g_recorder.pending_rec_craft_result_id;
        sample.req_craft_count          = g_recorder.pending_rec_craft_count;
        g_recorder.pending_rec_craft_result_id = 0U;
        g_recorder.pending_rec_craft_count     = 0;
    }

    g_recorder.pending_sample     = sample;
    g_recorder.has_pending_sample = true;
}

void CommitHostPostCamTick(float pitchDeg, float yawDeg) {
    if (g_recorder.fast_state.load(std::memory_order_acquire) != MHW_ALLY_RECORDER_RECORDING) {
        return;
    }
    ExclusiveLockGuard guard(g_recorder.lock);
    if (g_recorder.state == MHW_ALLY_RECORDER_RECORDING && g_recorder.has_pending_sample) {
        g_recorder.CommitPendingSampleLocked(true, pitchDeg, yawDeg);
    }
}

void RecordHostItemRequest(std::uint32_t itemId, bool fromShortcut) {
    if (itemId == 0U ||
        g_recorder.fast_state.load(std::memory_order_acquire) != MHW_ALLY_RECORDER_RECORDING) {
        return;
    }
    ExclusiveLockGuard guard(g_recorder.lock);
    if (g_recorder.state == MHW_ALLY_RECORDER_RECORDING) {
        g_recorder.pending_rec_item_id       = itemId;
        g_recorder.pending_rec_item_shortcut = fromShortcut;
    }
}

void RecordHostGestureRequest(std::uint32_t gestureId, std::uint8_t subFlag) {
    if (g_recorder.fast_state.load(std::memory_order_acquire) != MHW_ALLY_RECORDER_RECORDING) {
        return;
    }
    ExclusiveLockGuard guard(g_recorder.lock);
    if (g_recorder.state == MHW_ALLY_RECORDER_RECORDING) {
        g_recorder.pending_rec_gesture_id      = static_cast<std::int32_t>(gestureId);
        g_recorder.pending_rec_gesture_subflag = subFlag;
    }
}

void RecordHostCraftRequest(std::uint32_t resultItemId, std::int32_t count) {
    if (resultItemId == 0U || count == 0 ||
        g_recorder.fast_state.load(std::memory_order_acquire) != MHW_ALLY_RECORDER_RECORDING) {
        return;
    }
    ExclusiveLockGuard guard(g_recorder.lock);
    if (g_recorder.state == MHW_ALLY_RECORDER_RECORDING) {
        if (g_recorder.pending_rec_craft_result_id == resultItemId && count > 0 &&
            g_recorder.pending_rec_craft_count > 0) {
            g_recorder.pending_rec_craft_count += count;
        } else {
            g_recorder.pending_rec_craft_result_id = resultItemId;
            g_recorder.pending_rec_craft_count     = count;
        }
    }
}

} // namespace mhw_ally
