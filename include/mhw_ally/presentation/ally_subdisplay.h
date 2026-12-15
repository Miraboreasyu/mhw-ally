#pragma once

// ============================================================================
//  Independent Secondary Window & Buffer Multi-View (MT Framework SubDisplay)
//  Renders a full 2nd 3D camera view on the same frame into an independent
//  SceneViewContext + hook-immune Zero-SwapChain GPU Readback/GDI window.
// ============================================================================

#include "mhw_ally/engine/functions.h"

#include <cstdint>

namespace mhw_ally {

struct LocalPlayerContext;

enum class SubDisplayMode : std::uint8_t {
    kOff = 0,
    kWindowed = 1,
    kMonitor2Borderless = 2,
};

struct SubDisplayDiagnostics {
    SubDisplayMode requested_mode = SubDisplayMode::kOff;
    bool window_open = false;
    bool swapchain_ready = false;
    bool view_active = false;
    bool is_dx12 = false;
    bool is_hdr = false;
    bool dedicated_view_ctx = true;
    bool always_on_top = true;
    bool skip_filters = false;
    bool monitor2_fallback_windowed = false;
    std::uint32_t monitor_count = 1U;
    std::uint32_t primary_slot = 0U;
    std::uint32_t secondary_slot = 0U;
    std::uintptr_t secondary_cam = 0U;
    std::uint32_t win_client_w = 1280U;
    std::uint32_t win_client_h = 720U;
    std::uint32_t target_w = 0U;
    std::uint32_t target_h = 0U;
    std::uint32_t internal_w = 0U;
    std::uint32_t internal_h = 0U;
    float dyn_res_scale = 1.0f;
    std::uint32_t dxgi_format = 0U;
    std::uint32_t resolved_frames = 0U;
    std::uint32_t presented_frames = 0U;
};

void SetSubDisplayMode(SubDisplayMode mode) noexcept;
SubDisplayMode GetSubDisplayMode() noexcept;
bool IsSubDisplayEnabled() noexcept;

void SetSubDisplayTargetSlot(std::uint32_t slotId) noexcept;
std::uint32_t GetSubDisplayTargetSlot() noexcept;

void SetSubDisplayAlwaysOnTop(bool topmost) noexcept;
bool GetSubDisplayAlwaysOnTop() noexcept;

void SetSubDisplayDedicatedViewCtx(bool dedicated) noexcept;
bool GetSubDisplayDedicatedViewCtx() noexcept;

void SetSubDisplaySkipFilters(bool skip) noexcept;
bool GetSubDisplaySkipFilters() noexcept;

void RequestSubDisplayWindowSize(std::uint32_t width, std::uint32_t height) noexcept;
void RefreshSubDisplayMonitors() noexcept;

SubDisplayDiagnostics GetSubDisplayDiagnostics() noexcept;

bool SyncSubDisplayViewport(void* sMhCam, const LocalPlayerContext* primaryView,
                            FnSCameraSetActiveCamRaw_t setActiveCamRaw, void* hostCam);
void FinalizeSubDisplayViewportMatrices(void* sMhCam, bool newlyActivated) noexcept;
void ResetSubDisplayViewport(void* sMhCam, FnSCameraSetActiveCamRaw_t setActiveCamRaw,
                             void* dyingCam = nullptr);

bool QuerySubDisplayDrawFilterPolicy(const LocalPlayerContext** outOwner,
                                     bool* outSkipAllFilters) noexcept;

void OnSubDisplayResolve(void* sMhRender, void* drawCtx, std::uint32_t displayIdx,
                         FnSMhRenderResolveDisplay_t origResolve,
                         FnSCameraDraw_t origCameraDraw);
void OnSubDisplayPresent(void* renderDevice, std::uint8_t presentFlags);

void ShutdownSubDisplay() noexcept;

} // namespace mhw_ally
