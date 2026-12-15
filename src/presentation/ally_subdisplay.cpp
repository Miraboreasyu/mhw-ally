#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <d3d11.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>

#include "mhw_ally/presentation/ally_subdisplay.h"

#include "mhw_ally/core/ally_state.h"
#include "mhw_ally/core/log.h"
#include "mhw_ally/engine/functions.h"
#include "mhw_ally/engine/globals.h"
#include "mhw_ally/engine/memory.h"
#include "mhw_ally/engine/offsets.h"
#include "mhw_ally/hooks/game_hooks.h"
#include "mhw_ally/presentation/ally_presentation.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cstring>
#include <deque>
#include <emmintrin.h>
#include <mutex>
#include <smmintrin.h>
#include <tmmintrin.h>
#include <vector>

namespace mhw_ally {
namespace {

using Microsoft::WRL::ComPtr;

constexpr wchar_t kSubDisplayClassName[]  = L"MhwAllySubDisplayWndClass";
constexpr wchar_t kSubDisplayWindowTitle[] = L"MHW Ally - SubDisplay (2P View)";

constexpr UINT kWmAppSyncLayout = WM_APP + 0x41U;
constexpr UINT kWmAppShutdown   = WM_APP + 0x42U;

constexpr std::uint32_t kMinSubWidth      = 320U;
constexpr std::uint32_t kMinSubHeight     = 180U;
constexpr std::uint32_t kMaxSubWidth      = 7680U;
constexpr std::uint32_t kMaxSubHeight     = 4320U;
constexpr std::uint32_t kDefaultSubWidth  = 1280U;
constexpr std::uint32_t kDefaultSubHeight = 720U;

constexpr std::size_t   kCopyCmdRingSize     = 3U;
constexpr std::size_t   kResolvedTexRingSize = 3U;
constexpr std::uint64_t kRetireFrameDelay    = 6ULL;
constexpr ULONGLONG     kResizeDebounceMs    = 120ULL;

constexpr std::size_t kVp3Offset     = kAllySecondaryViewportIdx * kSizeSCameraViewport;
constexpr std::size_t kOffVpCurrMat  = 0xF0U;
constexpr std::size_t kOffVpPrevMat  = 0x170U;
constexpr std::size_t kSizeVpMatPair = 0x80U;

struct SceneViewCtxDesc {
    std::uint32_t width;
    std::uint32_t height;
    float         param_a;
    float         param_b;
    std::uint32_t flags;
    std::uint32_t clear_rgba;
    std::uint8_t  extra_flag;
    std::uint8_t  pad[3];
};
static_assert(sizeof(SceneViewCtxDesc) == 0x1CU);

struct MonitorRectInfo {
    RECT rc{};
    bool is_primary = false;
};

struct RetiredSubResources {
    std::uint64_t               retire_present_seq    = 0ULL;
    ComPtr<ID3D12Fence>         main_fence;
    std::uint64_t               retire_main_fence_val = 0ULL;
    ComPtr<ID3D12Fence>         copy_fence;
    std::uint64_t               retire_copy_fence_val = 0ULL;
    void*                       mt_render_target      = nullptr;
    void*                       mt_view_ctx           = nullptr;
    std::array<ComPtr<ID3D12Resource>, kResolvedTexRingSize> dx12_tex{};
    ComPtr<ID3D12DescriptorHeap>   dx12_rtv_heap;
    ComPtr<ID3D11Texture2D>        dx11_tex;
    ComPtr<ID3D11RenderTargetView> dx11_rtv;
};

// User configuration atomics
std::atomic<std::uint8_t>  g_req_mode{static_cast<std::uint8_t>(SubDisplayMode::kOff)};
std::atomic<std::uint32_t> g_req_target_slot{0U};
std::atomic<bool>          g_req_always_on_top{true};
std::atomic<bool>          g_req_dedicated_view_ctx{true};
std::atomic<bool>          g_req_skip_filters{false};
std::atomic<std::uint32_t> g_req_windowed_w{kDefaultSubWidth};
std::atomic<std::uint32_t> g_req_windowed_h{kDefaultSubHeight};
std::atomic<std::uint32_t> g_layout_epoch{1U};

// Window thread & live window metrics
std::mutex                 g_win_thread_mutex;
HANDLE                     g_win_thread = nullptr;
DWORD                      g_win_tid = 0U;
HANDLE                     g_win_ready_event = nullptr;
HANDLE                     g_gdi_frame_event = nullptr;
std::atomic<HWND>          g_hwnd{nullptr};
std::atomic<bool>          g_win_visible{false};
std::atomic<bool>          g_win_stop{false};
std::atomic<std::uint32_t> g_client_w{kDefaultSubWidth};
std::atomic<std::uint32_t> g_client_h{kDefaultSubHeight};
std::atomic<std::uint32_t> g_committed_w{kDefaultSubWidth};
std::atomic<std::uint32_t> g_committed_h{kDefaultSubHeight};
std::atomic<std::uint32_t> g_monitor_count{1U};
std::atomic<bool>          g_monitor2_fallback{false};

struct GdiSharedFrame {
    std::mutex                mtx;
    std::vector<std::uint8_t> ready_pixels;
    std::uint32_t             width     = 0U;
    std::uint32_t             height    = 0U;
    std::uint32_t             row_bytes = 0U;
    DXGI_FORMAT               format    = DXGI_FORMAT_UNKNOWN;
    std::uint64_t             frame_seq = 0ULL;
};

GdiSharedFrame g_gdi_shared;

struct WndGdiSurface {
    HDC            mem_dc    = nullptr;
    HBITMAP        dib_bmp   = nullptr;
    HGDIOBJ        old_bmp   = nullptr;
    std::uint32_t* dib_bits  = nullptr;
    std::uint32_t  width     = 0U;
    std::uint32_t  height    = 0U;
    bool           has_frame = false;
};

// Window-thread-only state
bool           g_wnd_in_sizemove = false;
bool           g_wnd_size_dirty  = false;
ULONGLONG      g_wnd_last_size_tick = 0ULL;
std::uint32_t  g_wnd_applied_epoch = 0U;
SubDisplayMode g_wnd_applied_mode = SubDisplayMode::kOff;
WndGdiSurface  g_wnd_gdi{};
std::uint64_t  g_wnd_last_painted_seq = 0ULL;

// Viewport synchronization state (shared between Camera, Render-record, and UI threads)
SRWLOCK          g_vp_lock = SRWLOCK_INIT;
bool             g_vp_applied = false;
PlayerContextRef g_vp_primary_owner;
PlayerContextRef g_vp_secondary_owner;
void*            g_vp_last_cam = nullptr;
std::uint32_t    g_vp_pri_slot = 0U;
std::uint32_t    g_vp_sec_slot = 0U;
std::uintptr_t   g_vp_sec_cam_addr = 0U;

// GPU target & Zero-SwapChain Readback state (guarded by g_gpu_mutex)
std::mutex g_gpu_mutex;

struct ActiveTargetState {
    bool          is_dx12    = false;
    bool          is_hdr     = false;
    DXGI_FORMAT   format     = DXGI_FORMAT_UNKNOWN;
    std::uint32_t target_w   = 0U;
    std::uint32_t target_h   = 0U;
    std::uint32_t internal_w = 0U;
    std::uint32_t internal_h = 0U;
    float         dyn_scale  = 1.0f;

    void*                        mt_render_target = nullptr;
    void*                        mt_dx12_surface  = nullptr;
    void*                        mt_view_ctx      = nullptr;
    std::array<ComPtr<ID3D12Resource>, kResolvedTexRingSize> dx12_resolved_tex{};
    std::array<std::uint64_t, kResolvedTexRingSize>          dx12_tex_copy_fences{};
    std::size_t                  dx12_active_slot = 0U;
    ComPtr<ID3D12DescriptorHeap> dx12_rtv_heap;
    ComPtr<ID3D12Fence>          dx12_main_fence;
    std::uint64_t                dx12_last_main_fence_val = 0ULL;

    ComPtr<ID3D11Texture2D>        dx11_resolved_tex;
    ComPtr<ID3D11RenderTargetView> dx11_resolved_rtv;
    SceneViewCtxDesc               view_desc{};
    const void*                    last_main_view_ctx       = nullptr;
    std::int32_t                   stage_sub648_mode        = -1;
    std::int32_t                   stage_vol_mode           = -1;
    std::uint64_t                  resolved_seq             = 0ULL;
    std::uint64_t                  burst_resolved_seq       = 0ULL;
    std::uint64_t                  last_resolve_present_seq = 0ULL;
};

struct PresentReadbackState {
    bool          is_dx12              = false;
    bool          gdi_presenter_active = false;
    bool          gdi_logged_active    = false;
    std::uint64_t last_copied_seq      = 0ULL;

    // DX12 DMA readback pipeline on a dedicated COPY queue (D3D12_COMMAND_LIST_TYPE_COPY = 3):
    // - Never creates any secondary IDXGISwapChain (100% immune to Steam Overlay + BetterINQ hook cycle).
    // - Ignored by BetterINQ::HkExecuteCommandLists (+0x54AD2 filters Type == DIRECT only).
    // - Ignored by SharpPluginLoader's Signal hook (winmm+0x4A29B filters pQueue == m_pMainCommandQueue).
    ID3D12Device*              dx12_dev_raw = nullptr;
    ComPtr<ID3D12CommandQueue> dx12_copy_queue;
    std::array<ComPtr<ID3D12CommandAllocator>, kCopyCmdRingSize>    dx12_allocs;
    std::array<ComPtr<ID3D12GraphicsCommandList>, kCopyCmdRingSize> dx12_lists;
    std::array<std::uint64_t, kCopyCmdRingSize>                     dx12_slot_fences{};
    std::array<std::uint64_t, kCopyCmdRingSize>                     dx12_slot_seq{};
    std::uint64_t           dx12_copy_seq    = 0ULL;
    ComPtr<ID3D12Fence>     dx12_fence;
    HANDLE                  dx12_fence_event = nullptr;
    std::uint64_t           dx12_next_fence  = 0ULL;

    std::array<ComPtr<ID3D12Resource>, kCopyCmdRingSize> dx12_readback_bufs;
    std::array<bool, kCopyCmdRingSize>                   dx12_readback_ready{};
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT                   dx12_readback_footprint{};
    UINT64                  dx12_readback_row_bytes   = 0ULL;
    UINT64                  dx12_readback_total_bytes = 0ULL;
    std::uint32_t           dx12_readback_w           = 0U;
    std::uint32_t           dx12_readback_h           = 0U;
    DXGI_FORMAT             dx12_readback_fmt         = DXGI_FORMAT_UNKNOWN;

    // DX11 staging readback pipeline (non-blocking DO_NOT_WAIT harvest)
    ComPtr<ID3D11Device>        dx11_dev;
    ComPtr<ID3D11DeviceContext> dx11_ctx;
    std::array<ComPtr<ID3D11Texture2D>, kCopyCmdRingSize> dx11_staging;
    std::array<bool, kCopyCmdRingSize>                    dx11_staging_ready{};
    std::array<std::uint64_t, kCopyCmdRingSize>           dx11_slot_seq{};
    std::uint64_t           dx11_copy_seq    = 0ULL;
    std::uint32_t           dx11_staging_w   = 0U;
    std::uint32_t           dx11_staging_h   = 0U;
    DXGI_FORMAT             dx11_staging_fmt = DXGI_FORMAT_UNKNOWN;

    std::vector<std::uint8_t> readback_scratch;
};

ActiveTargetState               g_target;
PresentReadbackState            g_swap;
std::deque<RetiredSubResources> g_retired;
std::atomic<std::uint64_t>      g_present_seq{0ULL};
std::atomic<std::uint32_t>      g_resolved_frames{0U};
std::atomic<std::uint32_t>      g_presented_frames{0U};
thread_local bool               g_in_sub_resolve = false;

std::uint32_t ClampWidth(std::uint32_t w) noexcept {
    return std::clamp(w, kMinSubWidth, kMaxSubWidth);
}

std::uint32_t ClampHeight(std::uint32_t h) noexcept {
    return std::clamp(h, kMinSubHeight, kMaxSubHeight);
}

void ReleaseMtRenderObject(void* obj) noexcept {
    if (!obj) return;
    auto* vft = CRefAt<void**>(obj, 0U);
    if (!vft) return;
    using FnRelease_t = void(__fastcall*)(void*);
    auto fn = reinterpret_cast<FnRelease_t>(vft[kOffMtRenderObjVftRelease / sizeof(void*)]);
    if (fn) fn(obj);
}

void WaitFenceValueOnCpu(ID3D12Fence* fence, std::uint64_t targetVal, DWORD timeoutMs) noexcept {
    if (!fence || targetVal == 0ULL || fence->GetCompletedValue() >= targetVal) {
        return;
    }
    HANDLE evt = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!evt) return;
    if (SUCCEEDED(fence->SetEventOnCompletion(targetVal, evt))) {
        WaitForSingleObject(evt, timeoutMs);
    }
    CloseHandle(evt);
}

BOOL CALLBACK EnumMonitorsCallback(HMONITOR hMon, HDC /*hdc*/, LPRECT /*rc*/, LPARAM userData) {
    auto* out = reinterpret_cast<std::vector<MonitorRectInfo>*>(userData);
    MONITORINFO mi{};
    mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(hMon, &mi)) {
        MonitorRectInfo info{};
        info.rc = mi.rcMonitor;
        info.is_primary = (mi.dwFlags & MONITORINFOF_PRIMARY) != 0U;
        out->push_back(info);
    }
    return TRUE;
}

std::vector<MonitorRectInfo> QueryMonitors() {
    std::vector<MonitorRectInfo> list;
    list.reserve(4U);
    EnumDisplayMonitors(nullptr, nullptr, &EnumMonitorsCallback, reinterpret_cast<LPARAM>(&list));
    g_monitor_count.store(list.empty() ? 1U : static_cast<std::uint32_t>(list.size()),
                          std::memory_order_release);
    return list;
}

void ApplyWindowPlacementOnWndThread(HWND hwnd) {
    if (!hwnd) return;
    const SubDisplayMode reqMode = GetSubDisplayMode();
    if (reqMode == SubDisplayMode::kOff) {
        if (g_win_visible.load(std::memory_order_relaxed)) {
            ShowWindow(hwnd, SW_HIDE);
            g_win_visible.store(false, std::memory_order_release);
        }
        g_monitor2_fallback.store(false, std::memory_order_release);
        g_wnd_applied_mode = SubDisplayMode::kOff;
        return;
    }

    const auto monitors = QueryMonitors();
    const bool topmost = GetSubDisplayAlwaysOnTop();

    const MonitorRectInfo* secondaryMon = nullptr;
    const MonitorRectInfo* primaryMon   = nullptr;
    for (const auto& m : monitors) {
        if (m.is_primary && !primaryMon) primaryMon = &m;
        if (!m.is_primary && !secondaryMon) secondaryMon = &m;
    }
    if (!primaryMon && !monitors.empty()) {
        primaryMon = &monitors[0];
    }

    const bool useBorderlessMon2 = (reqMode == SubDisplayMode::kMonitor2Borderless && secondaryMon != nullptr);
    g_monitor2_fallback.store(reqMode == SubDisplayMode::kMonitor2Borderless && !secondaryMon,
                              std::memory_order_release);

    if (useBorderlessMon2) {
        const RECT rc = secondaryMon->rc;
        const int monW = std::max<int>(static_cast<int>(kMinSubWidth), rc.right - rc.left);
        const int monH = std::max<int>(static_cast<int>(kMinSubHeight), rc.bottom - rc.top);

        SetWindowLongPtrW(hwnd, GWL_STYLE, static_cast<LONG_PTR>(WS_POPUP));
        SetWindowLongPtrW(hwnd, GWL_EXSTYLE,
                          static_cast<LONG_PTR>(WS_EX_APPWINDOW | (topmost ? WS_EX_TOPMOST : 0)));
        SetWindowPos(hwnd, topmost ? HWND_TOPMOST : HWND_NOTOPMOST,
                     rc.left, rc.top, monW, monH,
                     SWP_FRAMECHANGED | SWP_NOACTIVATE);
        ShowWindow(hwnd, SW_SHOWNOACTIVATE);
        g_win_visible.store(true, std::memory_order_release);

        g_client_w.store(ClampWidth(static_cast<std::uint32_t>(monW)), std::memory_order_release);
        g_client_h.store(ClampHeight(static_cast<std::uint32_t>(monH)), std::memory_order_release);
        g_committed_w.store(ClampWidth(static_cast<std::uint32_t>(monW)), std::memory_order_release);
        g_committed_h.store(ClampHeight(static_cast<std::uint32_t>(monH)), std::memory_order_release);
        g_wnd_size_dirty = false;
        g_wnd_applied_mode = SubDisplayMode::kMonitor2Borderless;
        return;
    }

    // Windowed mode (single-monitor friendly, resizable, movable, topmost by default)
    const DWORD style   = WS_OVERLAPPEDWINDOW;
    const DWORD exStyle = WS_EX_APPWINDOW | (topmost ? WS_EX_TOPMOST : 0U);
    const std::uint32_t wantW = ClampWidth(g_req_windowed_w.load(std::memory_order_acquire));
    const std::uint32_t wantH = ClampHeight(g_req_windowed_h.load(std::memory_order_acquire));

    RECT winRc{0, 0, static_cast<LONG>(wantW), static_cast<LONG>(wantH)};
    AdjustWindowRectEx(&winRc, style, FALSE, exStyle);
    const int outerW = winRc.right - winRc.left;
    const int outerH = winRc.bottom - winRc.top;

    int posX = 48;
    int posY = 48;
    if (g_wnd_applied_mode == SubDisplayMode::kWindowed && IsWindowVisible(hwnd)) {
        RECT curWin{};
        if (GetWindowRect(hwnd, &curWin)) {
            posX = curWin.left;
            posY = curWin.top;
        }
    } else if (primaryMon) {
        const int monW = primaryMon->rc.right - primaryMon->rc.left;
        const int monH = primaryMon->rc.bottom - primaryMon->rc.top;
        posX = primaryMon->rc.left + std::max<int>(24, monW - outerW - 36);
        posY = primaryMon->rc.top  + std::max<int>(24, monH - outerH - 72);
    }

    SetWindowLongPtrW(hwnd, GWL_STYLE, static_cast<LONG_PTR>(style));
    SetWindowLongPtrW(hwnd, GWL_EXSTYLE, static_cast<LONG_PTR>(exStyle));
    SetWindowPos(hwnd, topmost ? HWND_TOPMOST : HWND_NOTOPMOST,
                 posX, posY, outerW, outerH,
                 SWP_FRAMECHANGED | SWP_NOACTIVATE);
    ShowWindow(hwnd, SW_SHOWNOACTIVATE);
    g_win_visible.store(true, std::memory_order_release);

    RECT clientRc{};
    if (GetClientRect(hwnd, &clientRc)) {
        const auto cw = ClampWidth(static_cast<std::uint32_t>(std::max<LONG>(1, clientRc.right - clientRc.left)));
        const auto ch = ClampHeight(static_cast<std::uint32_t>(std::max<LONG>(1, clientRc.bottom - clientRc.top)));
        g_client_w.store(cw, std::memory_order_release);
        g_client_h.store(ch, std::memory_order_release);
        g_committed_w.store(cw, std::memory_order_release);
        g_committed_h.store(ch, std::memory_order_release);
    }
    g_wnd_size_dirty = false;
    g_wnd_applied_mode = SubDisplayMode::kWindowed;
}

void DestroyWndGdiSurfaceOnWndThread() noexcept {
    if (g_wnd_gdi.mem_dc) {
        if (g_wnd_gdi.old_bmp) {
            SelectObject(g_wnd_gdi.mem_dc, g_wnd_gdi.old_bmp);
            g_wnd_gdi.old_bmp = nullptr;
        }
        DeleteDC(g_wnd_gdi.mem_dc);
        g_wnd_gdi.mem_dc = nullptr;
    }
    if (g_wnd_gdi.dib_bmp) {
        DeleteObject(g_wnd_gdi.dib_bmp);
        g_wnd_gdi.dib_bmp = nullptr;
    }
    g_wnd_gdi.dib_bits  = nullptr;
    g_wnd_gdi.width     = 0U;
    g_wnd_gdi.height    = 0U;
    g_wnd_gdi.has_frame = false;
}

bool EnsureWndGdiSurfaceOnWndThread(HWND hwnd, std::uint32_t w, std::uint32_t h) noexcept {
    if (!hwnd || w == 0U || h == 0U) return false;
    if (g_wnd_gdi.mem_dc && g_wnd_gdi.dib_bmp && g_wnd_gdi.dib_bits &&
        g_wnd_gdi.width == w && g_wnd_gdi.height == h) {
        return true;
    }
    DestroyWndGdiSurfaceOnWndThread();

    HDC wndDc = GetDC(hwnd);
    if (!wndDc) return false;

    HDC memDc = CreateCompatibleDC(wndDc);
    if (!memDc) {
        ReleaseDC(hwnd, wndDc);
        return false;
    }

    BITMAPINFO bmi{};
    bmi.bmiHeader.biSize        = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth       = static_cast<LONG>(w);
    bmi.bmiHeader.biHeight      = -static_cast<LONG>(h); // top-down DIB
    bmi.bmiHeader.biPlanes      = 1;
    bmi.bmiHeader.biBitCount    = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* bits = nullptr;
    HBITMAP dib = CreateDIBSection(wndDc, &bmi, DIB_RGB_COLORS, &bits, nullptr, 0U);
    ReleaseDC(hwnd, wndDc);
    if (!dib || !bits) {
        DeleteDC(memDc);
        if (dib) DeleteObject(dib);
        return false;
    }

    g_wnd_gdi.old_bmp   = SelectObject(memDc, dib);
    g_wnd_gdi.mem_dc    = memDc;
    g_wnd_gdi.dib_bmp   = dib;
    g_wnd_gdi.dib_bits  = static_cast<std::uint32_t*>(bits);
    g_wnd_gdi.width     = w;
    g_wnd_gdi.height    = h;
    g_wnd_gdi.has_frame = false;
    return true;
}

std::uint32_t HalfToUnorm8(std::uint16_t h) noexcept {
    const std::uint32_t sign = (static_cast<std::uint32_t>(h) >> 15U) & 1U;
    if (sign != 0U) return 0U;
    const std::uint32_t exp  = (static_cast<std::uint32_t>(h) >> 10U) & 0x1FU;
    const std::uint32_t mant = static_cast<std::uint32_t>(h) & 0x3FFU;
    if (exp == 0U) return 0U;
    if (exp >= 15U) return 255U; // >= 1.0f clamps to 255
    const std::uint32_t fullMant = 0x400U | mant;
    const std::uint32_t shift    = 25U - exp;
    const std::uint32_t scaled   = (fullMant * 255U + (1U << (shift - 1U))) >> shift;
    return scaled > 255U ? 255U : scaled;
}

const std::uint8_t* GetHalfToUnorm8Lut() noexcept {
    static std::once_flag s_once;
    static std::uint8_t   s_lut[65536]{};
    std::call_once(s_once, []() noexcept {
        for (std::uint32_t i = 0U; i < 65536U; ++i) {
            s_lut[i] = static_cast<std::uint8_t>(HalfToUnorm8(static_cast<std::uint16_t>(i)));
        }
    });
    return s_lut;
}

void ConvertReadbackToBgraDib(const std::uint8_t* src, std::uint32_t srcRowBytes,
                              std::uint32_t* dst, std::uint32_t w, std::uint32_t h,
                              DXGI_FORMAT fmt) noexcept {
    if (!src || !dst || w == 0U || h == 0U) return;

    if (fmt == DXGI_FORMAT_R8G8B8A8_UNORM || fmt == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB) {
        const __m128i shuf  = _mm_setr_epi8(2, 1, 0, 3, 6, 5, 4, 7, 10, 9, 8, 11, 14, 13, 12, 15);
        const __m128i alpha = _mm_set1_epi32(static_cast<int>(0xFF000000U));
        for (std::uint32_t y = 0U; y < h; ++y) {
            const auto* rowIn = reinterpret_cast<const std::uint32_t*>(src + static_cast<std::size_t>(y) * srcRowBytes);
            std::uint32_t* rowOut = dst + static_cast<std::size_t>(y) * w;
            std::uint32_t x = 0U;
            for (; x + 4U <= w; x += 4U) {
                const __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(rowIn + x));
                const __m128i s = _mm_or_si128(_mm_shuffle_epi8(v, shuf), alpha);
                _mm_storeu_si128(reinterpret_cast<__m128i*>(rowOut + x), s);
            }
            for (; x < w; ++x) {
                const std::uint32_t px = rowIn[x];
                rowOut[x] = 0xFF000000U |
                            ((px & 0x000000FFU) << 16U) |
                            (px & 0x0000FF00U) |
                            ((px & 0x00FF0000U) >> 16U);
            }
        }
        return;
    }

    if (fmt == DXGI_FORMAT_B8G8R8A8_UNORM || fmt == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB) {
        const __m128i alpha = _mm_set1_epi32(static_cast<int>(0xFF000000U));
        for (std::uint32_t y = 0U; y < h; ++y) {
            const auto* rowIn = reinterpret_cast<const std::uint32_t*>(src + static_cast<std::size_t>(y) * srcRowBytes);
            std::uint32_t* rowOut = dst + static_cast<std::size_t>(y) * w;
            std::uint32_t x = 0U;
            for (; x + 4U <= w; x += 4U) {
                const __m128i v = _mm_loadu_si128(reinterpret_cast<const __m128i*>(rowIn + x));
                _mm_storeu_si128(reinterpret_cast<__m128i*>(rowOut + x), _mm_or_si128(v, alpha));
            }
            for (; x < w; ++x) {
                rowOut[x] = rowIn[x] | 0xFF000000U;
            }
        }
        return;
    }

    if (fmt == DXGI_FORMAT_R10G10B10A2_UNORM) {
        const __m128i maskFF = _mm_set1_epi32(0xFF);
        const __m128i alpha  = _mm_set1_epi32(static_cast<int>(0xFF000000U));
        for (std::uint32_t y = 0U; y < h; ++y) {
            const auto* rowIn = reinterpret_cast<const std::uint32_t*>(src + static_cast<std::size_t>(y) * srcRowBytes);
            std::uint32_t* rowOut = dst + static_cast<std::size_t>(y) * w;
            std::uint32_t x = 0U;
            for (; x + 4U <= w; x += 4U) {
                const __m128i px = _mm_loadu_si128(reinterpret_cast<const __m128i*>(rowIn + x));
                const __m128i r  = _mm_slli_epi32(_mm_and_si128(_mm_srli_epi32(px, 2),  maskFF), 16);
                const __m128i g  = _mm_slli_epi32(_mm_and_si128(_mm_srli_epi32(px, 12), maskFF), 8);
                const __m128i b  = _mm_and_si128(_mm_srli_epi32(px, 22), maskFF);
                _mm_storeu_si128(reinterpret_cast<__m128i*>(rowOut + x),
                                 _mm_or_si128(_mm_or_si128(r, g), _mm_or_si128(b, alpha)));
            }
            for (; x < w; ++x) {
                const std::uint32_t px = rowIn[x];
                rowOut[x] = 0xFF000000U |
                            (((px >> 2U) & 0xFFU) << 16U) |
                            (((px >> 12U) & 0xFFU) << 8U) |
                            ((px >> 22U) & 0xFFU);
            }
        }
        return;
    }

    if (fmt == DXGI_FORMAT_R16G16B16A16_FLOAT) {
        const std::uint8_t* lut = GetHalfToUnorm8Lut();
        for (std::uint32_t y = 0U; y < h; ++y) {
            const auto* rowIn = reinterpret_cast<const std::uint16_t*>(src + static_cast<std::size_t>(y) * srcRowBytes);
            std::uint32_t* rowOut = dst + static_cast<std::size_t>(y) * w;
            for (std::uint32_t x = 0U; x < w; ++x) {
                const std::uint32_t r8 = lut[rowIn[x * 4U + 0U]];
                const std::uint32_t g8 = lut[rowIn[x * 4U + 1U]];
                const std::uint32_t b8 = lut[rowIn[x * 4U + 2U]];
                rowOut[x] = 0xFF000000U | (r8 << 16U) | (g8 << 8U) | b8;
            }
        }
    }
}

void BlitWndGdiSurfaceToDc(HWND hwnd, HDC dstDc) noexcept {
    if (!hwnd || !dstDc || !g_wnd_gdi.mem_dc || !g_wnd_gdi.has_frame ||
        g_wnd_gdi.width == 0U || g_wnd_gdi.height == 0U) {
        return;
    }
    RECT rc{};
    if (!GetClientRect(hwnd, &rc)) return;
    const int cw = std::max<int>(1, rc.right - rc.left);
    const int ch = std::max<int>(1, rc.bottom - rc.top);
    if (cw == static_cast<int>(g_wnd_gdi.width) && ch == static_cast<int>(g_wnd_gdi.height)) {
        BitBlt(dstDc, 0, 0, cw, ch, g_wnd_gdi.mem_dc, 0, 0, SRCCOPY);
    } else {
        SetStretchBltMode(dstDc, COLORONCOLOR);
        StretchBlt(dstDc, 0, 0, cw, ch,
                   g_wnd_gdi.mem_dc, 0, 0,
                   static_cast<int>(g_wnd_gdi.width),
                   static_cast<int>(g_wnd_gdi.height),
                   SRCCOPY);
    }
}

void PumpPendingGdiFrameOnWndThread(HWND hwnd, std::vector<std::uint8_t>& localBuf) {
    if (!hwnd || !g_win_visible.load(std::memory_order_acquire)) return;

    std::uint32_t w = 0U;
    std::uint32_t h = 0U;
    std::uint32_t rowBytes = 0U;
    DXGI_FORMAT fmt = DXGI_FORMAT_UNKNOWN;
    std::uint64_t seq = 0ULL;

    {
        std::lock_guard<std::mutex> lock(g_gdi_shared.mtx);
        if (g_gdi_shared.frame_seq == g_wnd_last_painted_seq ||
            g_gdi_shared.ready_pixels.empty() ||
            g_gdi_shared.width == 0U || g_gdi_shared.height == 0U) {
            return;
        }
        std::swap(localBuf, g_gdi_shared.ready_pixels);
        w        = g_gdi_shared.width;
        h        = g_gdi_shared.height;
        rowBytes = g_gdi_shared.row_bytes;
        fmt      = g_gdi_shared.format;
        seq      = g_gdi_shared.frame_seq;
    }

    if (!EnsureWndGdiSurfaceOnWndThread(hwnd, w, h)) {
        return;
    }
    ConvertReadbackToBgraDib(localBuf.data(), rowBytes, g_wnd_gdi.dib_bits, w, h, fmt);
    g_wnd_gdi.has_frame    = true;
    g_wnd_last_painted_seq = seq;

    if (HDC wndDc = GetDC(hwnd)) {
        BlitWndGdiSurfaceToDc(hwnd, wndDc);
        ReleaseDC(hwnd, wndDc);
        g_presented_frames.fetch_add(1U, std::memory_order_relaxed);
    }
}

LRESULT CALLBACK SubDisplayWndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_ERASEBKGND:
        if (g_wnd_gdi.has_frame) {
            return 1;
        }
        break;

    case WM_PAINT:
        if (g_wnd_gdi.has_frame && g_wnd_gdi.mem_dc) {
            PAINTSTRUCT ps{};
            HDC hdc = BeginPaint(hwnd, &ps);
            BlitWndGdiSurfaceToDc(hwnd, hdc);
            EndPaint(hwnd, &ps);
            return 0;
        }
        break;

    case WM_CLOSE:
        SetSubDisplayMode(SubDisplayMode::kOff);
        ShowWindow(hwnd, SW_HIDE);
        g_win_visible.store(false, std::memory_order_release);
        return 0;

    case WM_ENTERSIZEMOVE:
        g_wnd_in_sizemove = true;
        return 0;

    case WM_EXITSIZEMOVE:
        g_wnd_in_sizemove = false;
        if (g_wnd_size_dirty) {
            g_committed_w.store(g_client_w.load(std::memory_order_acquire), std::memory_order_release);
            g_committed_h.store(g_client_h.load(std::memory_order_acquire), std::memory_order_release);
            g_wnd_size_dirty = false;
        }
        return 0;

    case WM_GETMINMAXINFO: {
        auto* mmi = reinterpret_cast<MINMAXINFO*>(lParam);
        if (mmi) {
            mmi->ptMinTrackSize.x = static_cast<LONG>(kMinSubWidth);
            mmi->ptMinTrackSize.y = static_cast<LONG>(kMinSubHeight);
        }
        return 0;
    }

    case WM_SIZE:
        if (wParam != SIZE_MINIMIZED) {
            const std::uint32_t rawW = static_cast<std::uint32_t>(LOWORD(lParam));
            const std::uint32_t rawH = static_cast<std::uint32_t>(HIWORD(lParam));
            if (rawW >= 64U && rawH >= 64U) {
                const auto cw = ClampWidth(rawW);
                const auto ch = ClampHeight(rawH);
                g_client_w.store(cw, std::memory_order_release);
                g_client_h.store(ch, std::memory_order_release);
                if (g_wnd_applied_mode == SubDisplayMode::kWindowed) {
                    g_req_windowed_w.store(cw, std::memory_order_release);
                    g_req_windowed_h.store(ch, std::memory_order_release);
                }
                if (g_wnd_in_sizemove) {
                    g_wnd_size_dirty = true;
                    g_wnd_last_size_tick = GetTickCount64();
                } else {
                    g_committed_w.store(cw, std::memory_order_release);
                    g_committed_h.store(ch, std::memory_order_release);
                    g_wnd_size_dirty = false;
                }
            }
        }
        return 0;

    case WM_DISPLAYCHANGE:
        QueryMonitors();
        if (GetSubDisplayMode() != SubDisplayMode::kOff) {
            ApplyWindowPlacementOnWndThread(hwnd);
        }
        return 0;

    case kWmAppSyncLayout: {
        const std::uint32_t epoch = g_layout_epoch.load(std::memory_order_acquire);
        if (epoch != g_wnd_applied_epoch) {
            g_wnd_applied_epoch = epoch;
            ApplyWindowPlacementOnWndThread(hwnd);
        }
        return 0;
    }

    case kWmAppShutdown:
        DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        g_hwnd.store(nullptr, std::memory_order_release);
        g_win_visible.store(false, std::memory_order_release);
        PostQuitMessage(0);
        return 0;

    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

DWORD WINAPI SubDisplayWindowThreadProc(LPVOID /*param*/) {
    QueryMonitors();

    WNDCLASSEXW wc{};
    wc.cbSize        = sizeof(wc);
    wc.style         = 0U;
    wc.lpfnWndProc   = &SubDisplayWndProc;
    wc.hInstance     = g_self_mod;
    wc.hCursor       = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = static_cast<HBRUSH>(GetStockObject(BLACK_BRUSH));
    wc.lpszClassName = kSubDisplayClassName;
    RegisterClassExW(&wc);

    HWND hwnd = CreateWindowExW(
        WS_EX_APPWINDOW | WS_EX_TOPMOST,
        kSubDisplayClassName,
        kSubDisplayWindowTitle,
        WS_OVERLAPPEDWINDOW,
        48, 48,
        static_cast<int>(kDefaultSubWidth),
        static_cast<int>(kDefaultSubHeight),
        nullptr, nullptr, g_self_mod, nullptr);

    g_hwnd.store(hwnd, std::memory_order_release);
    if (g_win_ready_event) {
        SetEvent(g_win_ready_event);
    }
    if (!hwnd) {
        Logf("[SUBD] CreateWindowExW failed (err=%lu).", static_cast<unsigned long>(GetLastError()));
        return 0;
    }

    g_wnd_applied_epoch = g_layout_epoch.load(std::memory_order_acquire);
    ApplyWindowPlacementOnWndThread(hwnd);

    std::vector<std::uint8_t> localGdiPixels;
    HANDLE frameEvt = g_gdi_frame_event;

    while (!g_win_stop.load(std::memory_order_acquire)) {
        MSG msg{};
        // Always drain Win32 messages unconditionally first so 90+ FPS frame events never starve
        // window move, resize, layout-epoch, or close messages.
        while (PeekMessageW(&msg, nullptr, 0U, 0U, PM_REMOVE)) {
            if (msg.message == WM_QUIT) {
                DestroyWndGdiSurfaceOnWndThread();
                UnregisterClassW(kSubDisplayClassName, g_self_mod);
                return 0;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        if (g_win_stop.load(std::memory_order_acquire)) {
            break;
        }
        const std::uint32_t epoch = g_layout_epoch.load(std::memory_order_acquire);
        if (epoch != g_wnd_applied_epoch) {
            g_wnd_applied_epoch = epoch;
            ApplyWindowPlacementOnWndThread(hwnd);
        }
        if (g_wnd_size_dirty && !g_wnd_in_sizemove &&
            (GetTickCount64() - g_wnd_last_size_tick >= kResizeDebounceMs)) {
            g_committed_w.store(g_client_w.load(std::memory_order_acquire), std::memory_order_release);
            g_committed_h.store(g_client_h.load(std::memory_order_acquire), std::memory_order_release);
            g_wnd_size_dirty = false;
        }
        PumpPendingGdiFrameOnWndThread(hwnd, localGdiPixels);

        bool hasNewerFrame = false;
        {
            std::lock_guard<std::mutex> lock(g_gdi_shared.mtx);
            hasNewerFrame = (g_gdi_shared.frame_seq != g_wnd_last_painted_seq);
        }
        if (!hasNewerFrame && !PeekMessageW(&msg, nullptr, 0U, 0U, PM_NOREMOVE)) {
            const DWORD handleCount = (frameEvt != nullptr) ? 1U : 0U;
            MsgWaitForMultipleObjects(
                handleCount, (frameEvt != nullptr) ? &frameEvt : nullptr, FALSE, 50U, QS_ALLINPUT);
        }
    }

    DestroyWndGdiSurfaceOnWndThread();
    if (IsWindow(hwnd)) {
        DestroyWindow(hwnd);
    }
    MSG drain{};
    while (PeekMessageW(&drain, nullptr, 0U, 0U, PM_REMOVE)) {
        TranslateMessage(&drain);
        DispatchMessageW(&drain);
    }
    UnregisterClassW(kSubDisplayClassName, g_self_mod);
    return 0;
}

void EnsureWindowThreadStarted() noexcept {
    if (g_shutting_down.load(std::memory_order_acquire) ||
        g_retiring_for_unload.load(std::memory_order_acquire)) {
        return;
    }
    std::lock_guard<std::mutex> lock(g_win_thread_mutex);
    if (g_win_thread != nullptr) {
        if (HWND hwnd = g_hwnd.load(std::memory_order_acquire)) {
            PostMessageW(hwnd, kWmAppSyncLayout, 0, 0);
        }
        return;
    }
    g_win_stop.store(false, std::memory_order_release);
    if (!g_win_ready_event) {
        g_win_ready_event = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    } else {
        ResetEvent(g_win_ready_event);
    }
    if (!g_gdi_frame_event) {
        g_gdi_frame_event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    }
    DWORD tid = 0U;
    HANDLE hThread = CreateThread(nullptr, 0U, &SubDisplayWindowThreadProc, nullptr, 0U, &tid);
    if (hThread) {
        g_win_thread = hThread;
        g_win_tid = tid;
        if (g_win_ready_event) {
            WaitForSingleObject(g_win_ready_event, 1000U);
        }
    }
}

void NotifyWindowLayoutChanged() noexcept {
    g_layout_epoch.fetch_add(1U, std::memory_order_acq_rel);
    if (HWND hwnd = g_hwnd.load(std::memory_order_acquire)) {
        PostMessageW(hwnd, kWmAppSyncLayout, 0, 0);
    }
}

const LocalPlayerContext* ChooseSubDisplayOwner(const LocalPlayerContext* primaryView) noexcept {
    if (!primaryView) return nullptr;
    const std::uint32_t targetSlot = g_req_target_slot.load(std::memory_order_relaxed);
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

void* ResolveOwnerCamera(const LocalPlayerContext& owner, void* hostCam) {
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

void RetireActiveTargetsLocked(bool isShuttingDown = false) {
    bool hasDx12Tex = false;
    for (const auto& t : g_target.dx12_resolved_tex) {
        if (t) {
            hasDx12Tex = true;
            break;
        }
    }
    if (!g_target.mt_render_target && !g_target.mt_view_ctx &&
        !hasDx12Tex && !g_target.dx11_resolved_tex && !g_target.dx11_resolved_rtv) {
        g_target.resolved_seq             = 0ULL;
        g_target.burst_resolved_seq       = 0ULL;
        g_target.last_resolve_present_seq = 0ULL;
        g_swap.last_copied_seq            = 0ULL;
        return;
    }
    RetiredSubResources item{};
    item.retire_present_seq = g_present_seq.load(std::memory_order_acquire);
    item.main_fence         = g_target.dx12_main_fence;
    // MHW runs 1-frame deferred multi-threaded DX12 command translation ([sMhRender + 0x93] != 0):
    // add +2 fence margin during live gameplay so both the active worker thread (Frame N-1) and any
    // newly recorded packets (Frame N) complete on the GPU before ReleaseMtRenderObject runs.
    item.retire_main_fence_val = (g_target.dx12_last_main_fence_val != 0ULL)
        ? (g_target.dx12_last_main_fence_val + (isShuttingDown ? 0ULL : 2ULL))
        : 0ULL;
    item.copy_fence            = g_swap.dx12_fence;
    item.retire_copy_fence_val = g_swap.dx12_next_fence;
    item.mt_render_target      = g_target.mt_render_target;
    item.mt_view_ctx           = g_target.mt_view_ctx;
    item.dx12_tex              = std::move(g_target.dx12_resolved_tex);
    item.dx12_rtv_heap         = std::move(g_target.dx12_rtv_heap);
    item.dx11_tex              = std::move(g_target.dx11_resolved_tex);
    item.dx11_rtv              = std::move(g_target.dx11_resolved_rtv);
    g_retired.push_back(std::move(item));

    g_target.mt_render_target         = nullptr;
    g_target.mt_dx12_surface          = nullptr;
    g_target.mt_view_ctx              = nullptr;
    g_target.dx12_tex_copy_fences.fill(0ULL);
    g_target.dx12_active_slot         = 0U;
    g_target.target_w                 = 0U;
    g_target.target_h                 = 0U;
    g_target.internal_w               = 0U;
    g_target.internal_h               = 0U;
    g_target.format                   = DXGI_FORMAT_UNKNOWN;
    g_target.view_desc                = {};
    g_target.last_main_view_ctx       = nullptr;
    g_target.stage_sub648_mode        = -1;
    g_target.stage_vol_mode           = -1;
    g_target.resolved_seq             = 0ULL;
    g_target.burst_resolved_seq       = 0ULL;
    g_target.last_resolve_present_seq = 0ULL;
    g_swap.last_copied_seq            = 0ULL;
}

void DrainRetiredResourcesLocked(bool forceAll) {
    const std::uint64_t curPresent = g_present_seq.load(std::memory_order_acquire);

    while (!g_retired.empty()) {
        auto& front = g_retired.front();
        if (!forceAll) {
            if (curPresent < front.retire_present_seq + kRetireFrameDelay) break;
            if (front.main_fence && front.retire_main_fence_val != 0ULL &&
                front.main_fence->GetCompletedValue() < front.retire_main_fence_val) {
                break;
            }
            if (front.copy_fence && front.retire_copy_fence_val != 0ULL &&
                front.copy_fence->GetCompletedValue() < front.retire_copy_fence_val) {
                break;
            }
        } else {
            if (front.main_fence && front.retire_main_fence_val != 0ULL) {
                WaitFenceValueOnCpu(front.main_fence.Get(), front.retire_main_fence_val, 1000U);
            }
            if (front.copy_fence && front.retire_copy_fence_val != 0ULL) {
                WaitFenceValueOnCpu(front.copy_fence.Get(), front.retire_copy_fence_val, 1000U);
            }
        }
        ReleaseMtRenderObject(front.mt_render_target);
        ReleaseMtRenderObject(front.mt_view_ctx);
        front.mt_render_target = nullptr;
        front.mt_view_ctx      = nullptr;
        g_retired.pop_front();
    }
}

SceneViewCtxDesc BuildSceneViewCtxDesc(const void* sMhRender, std::uint32_t internalW,
                                       std::uint32_t internalH) noexcept {
    SceneViewCtxDesc desc{};
    desc.width   = internalW;
    desc.height  = internalH;
    desc.param_a = CRefAt<float>(sMhRender, kOffSMhRenderViewCtxFloatA);
    desc.param_b = CRefAt<float>(sMhRender, kOffSMhRenderViewCtxFloatB);
    // Keep Bit 31 (0x80000000U) CLEAR (| 1U): sMhRender::createRenderTargetWithOwner (0x142297226)
    // reuses mainViewCtx's resident transient pool textures in [sMhRender + 0x3F628] under
    // CRITICAL_SECTION [sMhRender + 0x1F5D0], sharing cTextureD3D12* (+0x60) and its single
    // [cTextureD3D12 + 0x70] DX12 barrier state tracker cleanly across sequential VP[0]->VP[3] passes
    // without firing mid-frame CreateCommittedResource/CreatePlacedResource calls during worker replay.
    desc.flags      = CRefAt<std::uint32_t>(sMhRender, kOffSMhRenderViewCtxFlags) | 1U;
    desc.clear_rgba = 0xFF404040U;

    const std::uint8_t flagA6 = CRefAt<std::uint8_t>(sMhRender, kOffSMhRenderCfgFlagA6);
    const std::uint8_t flagB4 = CRefAt<std::uint8_t>(sMhRender, kOffSMhRenderCfgFlagB4);
    const std::uint8_t flagBC = CRefAt<std::uint8_t>(sMhRender, kOffSMhRenderCfgFlagBC);
    const std::uint8_t extraBit = (flagA6 != 0U && (flagB4 & 2U) != 0U) ? 1U : 0U;
    desc.extra_flag = static_cast<std::uint8_t>(flagBC | extraBit);
    return desc;
}

std::int32_t QueryViewCtxSub648Mode(const void* viewCtx) noexcept {
    if (!viewCtx) return -1;
    const void* sub648 = CRefAt<const void*>(viewCtx, kOffSceneViewCtxSubObj648);
    return sub648 ? CRefAt<std::int32_t>(sub648, kOffSubObj648TileMode) : -1;
}

std::int32_t QueryViewCtxVolMode(const void* viewCtx) noexcept {
    return viewCtx ? CRefAt<std::int32_t>(viewCtx, kOffSceneViewCtxVolMode) : -1;
}

void* AllocateDedicatedSceneViewCtx(const SceneViewCtxDesc& desc) {
    if (desc.width < 64U || desc.height < 64U) return nullptr;

    void* mem = EngineFn<FnSceneViewCtxAlloc_t>(g_base, kRvaFnSceneViewCtxAlloc)(kSizeSceneViewContext, 0x10U);
    if (!mem) return nullptr;
    std::memset(mem, 0, kSizeSceneViewContext);
    // cSceneViewContext::ctor (0x14255BA70) initializes +0x668 and sub-objects +0x638/+0x630/+0x640
    // against current stage state; never call 0x14255D770 mid-frame here (it synchronously calls
    // ID3D12Resource::Release on T_0 while DX12 worker threads are active inside amdxc64.dll).
    return EngineFn<FnSceneViewCtxCtor_t>(g_base, kRvaFnSceneViewCtxCtor)(mem, &desc);
}

DXGI_FORMAT QueryMainSwapChainFormat(const void* renderDevice, bool isDx12) noexcept {
    if (!renderDevice) return DXGI_FORMAT_R8G8B8A8_UNORM;
    if (isDx12) {
        auto* mainSc = CRefAt<IDXGISwapChain1*>(renderDevice, kOffRenderDeviceDx12SwapChain0);
        if (!mainSc) return DXGI_FORMAT_R8G8B8A8_UNORM;
        DXGI_SWAP_CHAIN_DESC1 desc{};
        if (SUCCEEDED(mainSc->GetDesc1(&desc)) && desc.Format != DXGI_FORMAT_UNKNOWN) {
            return desc.Format;
        }
    } else {
        auto* mainSc = CRefAt<IDXGISwapChain*>(renderDevice, kOffRenderDeviceDx11SwapChain0);
        if (!mainSc) return DXGI_FORMAT_R8G8B8A8_UNORM;
        DXGI_SWAP_CHAIN_DESC desc{};
        if (SUCCEEDED(mainSc->GetDesc(&desc)) && desc.BufferDesc.Format != DXGI_FORMAT_UNKNOWN) {
            return desc.BufferDesc.Format;
        }
    }
    return DXGI_FORMAT_R8G8B8A8_UNORM;
}

bool EnsureTargetResourcesLocked(const void* sMhRender, const void* mainViewCtx,
                                 const void* renderDevice, bool isDx12,
                                 std::uint32_t wantW, std::uint32_t wantH,
                                 std::uint32_t internalW, std::uint32_t internalH,
                                 bool wantDedicatedViewCtx, bool isHdr) {
    if (isDx12 && renderDevice) {
        g_target.dx12_main_fence = CRefAt<ID3D12Fence*>(renderDevice, kOffRenderDeviceD3d12Fence);
        g_target.dx12_last_main_fence_val =
            CRefAt<std::uint64_t>(renderDevice, kOffRenderDeviceD3d12LastSignaledFence);
    }

    const DXGI_FORMAT fmt           = QueryMainSwapChainFormat(renderDevice, isDx12);
    const SceneViewCtxDesc curDesc  = BuildSceneViewCtxDesc(sMhRender, internalW, internalH);
    const std::int32_t mainSub648   = QueryViewCtxSub648Mode(mainViewCtx);
    const std::int32_t mainVolMode  = QueryViewCtxVolMode(mainViewCtx);

    const bool needRebuildTarget =
        !g_target.mt_render_target ||
        g_target.is_dx12 != isDx12 ||
        g_target.format != fmt ||
        g_target.target_w != wantW ||
        g_target.target_h != wantH;

    const bool hasDedicated = (g_target.mt_view_ctx != nullptr);
    const bool descMismatch =
        g_target.internal_w != internalW ||
        g_target.internal_h != internalH ||
        g_target.view_desc.param_a != curDesc.param_a ||
        g_target.view_desc.param_b != curDesc.param_b ||
        g_target.view_desc.extra_flag != curDesc.extra_flag ||
        ((g_target.view_desc.flags ^ curDesc.flags) & 0xFEFE7F9FU) != 0U;
    const bool stageMismatch =
        g_target.last_main_view_ctx != mainViewCtx ||
        g_target.stage_sub648_mode != mainSub648 ||
        g_target.stage_vol_mode != mainVolMode;
    const bool needRebuildViewCtx =
        (wantDedicatedViewCtx != hasDedicated) ||
        (wantDedicatedViewCtx && (descMismatch || stageMismatch));

    if (!needRebuildTarget && !needRebuildViewCtx) {
        g_target.is_hdr = isHdr;
        return true;
    }

    // Retire old target / viewCtx bundle safely (deferred 6-frame + dual-fence drain)
    void* keptViewCtx = nullptr;
    if (!needRebuildViewCtx && g_target.mt_view_ctx) {
        keptViewCtx = g_target.mt_view_ctx;
        g_target.mt_view_ctx = nullptr;
    }
    RetireActiveTargetsLocked(false);
    g_target.mt_view_ctx = keptViewCtx;

    if (wantDedicatedViewCtx && !g_target.mt_view_ctx) {
        g_target.mt_view_ctx = AllocateDedicatedSceneViewCtx(curDesc);
        if (!g_target.mt_view_ctx) {
            Logf("[SUBD] Failed to allocate dedicated cSceneViewContext (%ux%u).", internalW, internalH);
            return false;
        }
    }

    if (isDx12) {
        auto* d3d12Dev = CRefAt<ID3D12Device*>(renderDevice, kOffRenderDeviceD3d12Device);
        if (!d3d12Dev) return false;

        D3D12_DESCRIPTOR_HEAP_DESC heapDesc{};
        heapDesc.Type           = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
        heapDesc.NumDescriptors = static_cast<UINT>(kResolvedTexRingSize);
        heapDesc.Flags          = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
        ComPtr<ID3D12DescriptorHeap> rtvHeap;
        if (FAILED(d3d12Dev->CreateDescriptorHeap(&heapDesc, IID_PPV_ARGS(&rtvHeap)))) {
            return false;
        }

        D3D12_HEAP_PROPERTIES heapProps{};
        heapProps.Type = D3D12_HEAP_TYPE_DEFAULT;

        D3D12_RESOURCE_DESC texDesc{};
        texDesc.Dimension        = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        texDesc.Width            = wantW;
        texDesc.Height           = wantH;
        texDesc.DepthOrArraySize = 1U;
        texDesc.MipLevels        = 1U;
        texDesc.Format           = fmt;
        texDesc.SampleDesc.Count = 1U;
        texDesc.Layout           = D3D12_TEXTURE_LAYOUT_UNKNOWN;
        texDesc.Flags            = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;

        D3D12_CLEAR_VALUE clearVal{};
        clearVal.Format = fmt;

        const D3D12_CPU_DESCRIPTOR_HANDLE rtvBase = rtvHeap->GetCPUDescriptorHandleForHeapStart();
        const SIZE_T rtvStride = static_cast<SIZE_T>(
            d3d12Dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV));

        std::array<ComPtr<ID3D12Resource>, kResolvedTexRingSize> texRing{};
        std::uint64_t rtvs[kResolvedTexRingSize]{};
        void* resources[kResolvedTexRingSize]{};

        for (std::size_t i = 0; i < kResolvedTexRingSize; ++i) {
            if (FAILED(d3d12Dev->CreateCommittedResource(
                    &heapProps, D3D12_HEAP_FLAG_NONE, &texDesc,
                    D3D12_RESOURCE_STATE_COMMON, &clearVal, IID_PPV_ARGS(&texRing[i])))) {
                Logf("[SUBD] CreateCommittedResource[%zu] failed (%ux%u fmt=%u).",
                     i, wantW, wantH, static_cast<unsigned>(fmt));
                return false;
            }
            D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle{};
            rtvHandle.ptr = rtvBase.ptr + i * rtvStride;
            d3d12Dev->CreateRenderTargetView(texRing[i].Get(), nullptr, rtvHandle);
            rtvs[i]      = rtvHandle.ptr;
            resources[i] = texRing[i].Get();
        }

        void* surfMem = EngineFn<FnSurfaceAlloc_t>(g_base, kRvaFnSurfaceAlloc)(kSizeDx12SwapChainSurface);
        if (!surfMem) return false;
        std::memset(surfMem, 0, kSizeDx12SwapChainSurface);

        void* surface = EngineFn<FnDx12SwapSurfaceCtor_t>(g_base, kRvaFnDx12SwapSurfaceCtor)(
            surfMem, rtvs, resources, 0U);
        if (!surface) return false;
        // cDx12SwapChainSurface::ctor initializes +0x2C to 0xFFFFFFFF (normally updated per-frame
        // only on mDisplayTargets[0] by 0x1423A7FA0). Initialize to slot 0 and rotate 0->1->2 on
        // each Present so MHW's main queue and our DMA copy queue never contend on the same buffer.
        RefAt<std::uint32_t>(surface, kOffDx12SwapSurfaceCurBackBufIdx) = 0U;

        void* rtMem = EngineFn<FnRenderTargetAlloc_t>(g_base, kRvaFnRenderTargetAlloc)(kSizeCRenderTarget, 0x10U);
        if (!rtMem) {
            EngineFn<FnSurfaceRelease_t>(g_base, kRvaFnSurfaceRelease)(surface);
            return false;
        }
        std::memset(rtMem, 0, kSizeCRenderTarget);
        const std::uint32_t sizeWH[2] = {wantW, wantH};
        void* rt = EngineFn<FnRenderTargetCtor_t>(g_base, kRvaFnRenderTargetCtor)(rtMem, surface, sizeWH);
        EngineFn<FnSurfaceRelease_t>(g_base, kRvaFnSurfaceRelease)(surface);
        if (!rt) return false;

        g_target.dx12_resolved_tex = std::move(texRing);
        g_target.dx12_tex_copy_fences.fill(0ULL);
        g_target.dx12_active_slot  = 0U;
        g_target.dx12_rtv_heap     = std::move(rtvHeap);
        g_target.mt_dx12_surface   = surface;
        g_target.mt_render_target  = rt;
    } else {
        auto* mainSc = CRefAt<IDXGISwapChain*>(renderDevice, kOffRenderDeviceDx11SwapChain0);
        if (!mainSc) return false;
        ComPtr<ID3D11Device> d3d11Dev;
        if (FAILED(mainSc->GetDevice(IID_PPV_ARGS(&d3d11Dev))) || !d3d11Dev) return false;

        D3D11_TEXTURE2D_DESC texDesc{};
        texDesc.Width            = wantW;
        texDesc.Height           = wantH;
        texDesc.MipLevels        = 1U;
        texDesc.ArraySize        = 1U;
        texDesc.Format           = fmt;
        texDesc.SampleDesc.Count = 1U;
        texDesc.Usage            = D3D11_USAGE_DEFAULT;
        texDesc.BindFlags        = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;

        ComPtr<ID3D11Texture2D> tex11;
        if (FAILED(d3d11Dev->CreateTexture2D(&texDesc, nullptr, &tex11)) || !tex11) {
            return false;
        }

        // cDx11SwapChainSurface::ctor (0x1425527B0) stores rdx at [surface + 0x10] and binds it
        // directly to ID3D11DeviceContext::OMSetRenderTargets (0x14259B208), so rdx MUST be an
        // ID3D11RenderTargetView* (matching [renderDevice + 0x1490] at 0x1423ACAF6).
        ComPtr<ID3D11RenderTargetView> rtv11;
        if (FAILED(d3d11Dev->CreateRenderTargetView(tex11.Get(), nullptr, &rtv11)) || !rtv11) {
            return false;
        }

        void* surfMem = EngineFn<FnSurfaceAlloc_t>(g_base, kRvaFnSurfaceAlloc)(kSizeDx11SwapChainSurface);
        if (!surfMem) return false;
        std::memset(surfMem, 0, kSizeDx11SwapChainSurface);
        void* surface = EngineFn<FnDx11SwapSurfaceCtor_t>(g_base, kRvaFnDx11SwapSurfaceCtor)(surfMem, rtv11.Get());
        if (!surface) return false;

        void* rtMem = EngineFn<FnRenderTargetAlloc_t>(g_base, kRvaFnRenderTargetAlloc)(kSizeCRenderTarget, 0x10U);
        if (!rtMem) {
            EngineFn<FnSurfaceRelease_t>(g_base, kRvaFnSurfaceRelease)(surface);
            return false;
        }
        std::memset(rtMem, 0, kSizeCRenderTarget);
        const std::uint32_t sizeWH[2] = {wantW, wantH};
        void* rt = EngineFn<FnRenderTargetCtor_t>(g_base, kRvaFnRenderTargetCtor)(rtMem, surface, sizeWH);
        EngineFn<FnSurfaceRelease_t>(g_base, kRvaFnSurfaceRelease)(surface);
        if (!rt) return false;

        g_target.dx11_resolved_tex = std::move(tex11);
        g_target.dx11_resolved_rtv = std::move(rtv11);
        g_target.mt_render_target  = rt;
    }

    g_target.is_dx12                  = isDx12;
    g_target.is_hdr                   = isHdr;
    g_target.format                   = fmt;
    g_target.target_w                 = wantW;
    g_target.target_h                 = wantH;
    g_target.internal_w               = internalW;
    g_target.internal_h               = internalH;
    g_target.view_desc                = curDesc;
    g_target.last_main_view_ctx       = mainViewCtx;
    g_target.stage_sub648_mode        = mainSub648;
    g_target.stage_vol_mode           = mainVolMode;
    g_target.resolved_seq             = 0ULL;
    g_target.burst_resolved_seq       = 0ULL;
    g_target.last_resolve_present_seq = 0ULL;
    g_swap.last_copied_seq            = 0ULL;
    Logf("[SUBD] Ready (%s %s->SDR target=%ux%u internal=%ux%u fmt=%u dedicatedCtx=%d tileMode=%d).",
         isDx12 ? "DX12" : "DX11", isHdr ? "HDR" : "SDR",
         wantW, wantH, internalW, internalH, static_cast<unsigned>(fmt),
         wantDedicatedViewCtx ? 1 : 0, static_cast<int>(mainSub648));
    return true;
}

std::uint32_t BytesPerPixelForFormat(DXGI_FORMAT fmt) noexcept {
    switch (fmt) {
    case DXGI_FORMAT_R16G16B16A16_FLOAT:
        return 8U;
    case DXGI_FORMAT_R8G8B8A8_UNORM:
    case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB:
    case DXGI_FORMAT_B8G8R8A8_UNORM:
    case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
    case DXGI_FORMAT_R10G10B10A2_UNORM:
        return 4U;
    default:
        return 0U;
    }
}

void CopyMappedRowFast(std::uint8_t* dst, const std::uint8_t* src, std::size_t count) noexcept {
    std::size_t i = 0U;
    const std::uintptr_t srcAddr = reinterpret_cast<std::uintptr_t>(src);
    if ((srcAddr & 0xFU) != 0U) {
        const std::size_t prefix = std::min<std::size_t>(count, 16U - (srcAddr & 0xFU));
        for (; i < prefix; ++i) {
            dst[i] = src[i];
        }
    }
    // Non-temporal streaming loads (MOVNTDQA) avoid USWC uncachable read stalls on mapped
    // D3D11_USAGE_STAGING / D3D12_HEAP_TYPE_READBACK memory (<0.25 ms at 1080p).
    for (; i + 64U <= count; i += 64U) {
        auto* p0 = const_cast<__m128i*>(reinterpret_cast<const __m128i*>(src + i + 0U));
        auto* p1 = const_cast<__m128i*>(reinterpret_cast<const __m128i*>(src + i + 16U));
        auto* p2 = const_cast<__m128i*>(reinterpret_cast<const __m128i*>(src + i + 32U));
        auto* p3 = const_cast<__m128i*>(reinterpret_cast<const __m128i*>(src + i + 48U));
        const __m128i v0 = _mm_stream_load_si128(p0);
        const __m128i v1 = _mm_stream_load_si128(p1);
        const __m128i v2 = _mm_stream_load_si128(p2);
        const __m128i v3 = _mm_stream_load_si128(p3);
        _mm_storeu_si128(reinterpret_cast<__m128i*>(dst + i + 0U), v0);
        _mm_storeu_si128(reinterpret_cast<__m128i*>(dst + i + 16U), v1);
        _mm_storeu_si128(reinterpret_cast<__m128i*>(dst + i + 32U), v2);
        _mm_storeu_si128(reinterpret_cast<__m128i*>(dst + i + 48U), v3);
    }
    for (; i + 16U <= count; i += 16U) {
        auto* p = const_cast<__m128i*>(reinterpret_cast<const __m128i*>(src + i));
        const __m128i v = _mm_stream_load_si128(p);
        _mm_storeu_si128(reinterpret_cast<__m128i*>(dst + i), v);
    }
    for (; i < count; ++i) {
        dst[i] = src[i];
    }
}

void PublishHarvestedGdiFrame(const void* mappedPtr, std::uint32_t mappedRowPitch,
                              std::uint32_t w, std::uint32_t h, DXGI_FORMAT fmt) {
    const std::uint32_t bpp = BytesPerPixelForFormat(fmt);
    if (!mappedPtr || bpp == 0U || w == 0U || h == 0U) return;
    const std::uint32_t tightRowBytes = w * bpp;
    if (mappedRowPitch < tightRowBytes) return;

    const std::size_t totalTight = static_cast<std::size_t>(tightRowBytes) * h;
    g_swap.readback_scratch.resize(totalTight);

    const auto* srcBytes   = static_cast<const std::uint8_t*>(mappedPtr);
    std::uint8_t* dstBytes = g_swap.readback_scratch.data();
    if (mappedRowPitch == tightRowBytes) {
        CopyMappedRowFast(dstBytes, srcBytes, totalTight);
    } else {
        for (std::uint32_t y = 0U; y < h; ++y) {
            CopyMappedRowFast(dstBytes + static_cast<std::size_t>(y) * tightRowBytes,
                              srcBytes + static_cast<std::size_t>(y) * mappedRowPitch,
                              tightRowBytes);
        }
    }

    {
        std::lock_guard<std::mutex> lock(g_gdi_shared.mtx);
        std::swap(g_gdi_shared.ready_pixels, g_swap.readback_scratch);
        g_gdi_shared.width     = w;
        g_gdi_shared.height    = h;
        g_gdi_shared.row_bytes = tightRowBytes;
        g_gdi_shared.format    = fmt;
        ++g_gdi_shared.frame_seq;
    }
    if (g_gdi_frame_event) {
        SetEvent(g_gdi_frame_event);
    }
}

void WaitDx12CopyIdle() noexcept {
    if (!g_swap.dx12_fence || !g_swap.dx12_copy_queue || !g_swap.dx12_fence_event) return;
    const std::uint64_t val = ++g_swap.dx12_next_fence;
    if (SUCCEEDED(g_swap.dx12_copy_queue->Signal(g_swap.dx12_fence.Get(), val))) {
        if (g_swap.dx12_fence->GetCompletedValue() < val) {
            ResetEvent(g_swap.dx12_fence_event);
            if (SUCCEEDED(g_swap.dx12_fence->SetEventOnCompletion(val, g_swap.dx12_fence_event))) {
                WaitForSingleObject(g_swap.dx12_fence_event, 500U);
            }
        }
    }
}

void ReleaseReadbackObjects() noexcept {
    WaitDx12CopyIdle();
    for (auto& rb : g_swap.dx12_readback_bufs) rb.Reset();
    g_swap.dx12_readback_ready.fill(false);
    g_swap.dx12_readback_w   = 0U;
    g_swap.dx12_readback_h   = 0U;
    g_swap.dx12_readback_fmt = DXGI_FORMAT_UNKNOWN;

    for (auto& cl : g_swap.dx12_lists) cl.Reset();
    for (auto& ca : g_swap.dx12_allocs) ca.Reset();
    g_swap.dx12_slot_fences.fill(0ULL);
    g_swap.dx12_slot_seq.fill(0ULL);
    g_swap.dx12_copy_seq = 0ULL;
    g_swap.dx12_fence.Reset();
    if (g_swap.dx12_fence_event) {
        CloseHandle(g_swap.dx12_fence_event);
        g_swap.dx12_fence_event = nullptr;
    }
    g_swap.dx12_copy_queue.Reset();
    g_swap.dx12_dev_raw = nullptr;

    for (auto& st : g_swap.dx11_staging) st.Reset();
    g_swap.dx11_staging_ready.fill(false);
    g_swap.dx11_slot_seq.fill(0ULL);
    g_swap.dx11_copy_seq    = 0ULL;
    g_swap.dx11_staging_w   = 0U;
    g_swap.dx11_staging_h   = 0U;
    g_swap.dx11_staging_fmt = DXGI_FORMAT_UNKNOWN;
    g_swap.dx11_ctx.Reset();
    g_swap.dx11_dev.Reset();

    g_swap.gdi_presenter_active = false;
    g_swap.gdi_logged_active    = false;
}

bool EnsureDx12CopyQueueAndCmdRingLocked(ID3D12Device* d3d12Dev) {
    if (!d3d12Dev) return false;
    if (g_swap.dx12_dev_raw != d3d12Dev || !g_swap.dx12_copy_queue || !g_swap.dx12_fence) {
        ReleaseReadbackObjects();

        D3D12_COMMAND_QUEUE_DESC qDesc{};
        qDesc.Type     = D3D12_COMMAND_LIST_TYPE_COPY;
        qDesc.Priority = D3D12_COMMAND_QUEUE_PRIORITY_NORMAL;
        qDesc.Flags    = D3D12_COMMAND_QUEUE_FLAG_NONE;
        qDesc.NodeMask = 0U;
        ComPtr<ID3D12CommandQueue> copyQueue;
        if (FAILED(d3d12Dev->CreateCommandQueue(&qDesc, IID_PPV_ARGS(&copyQueue))) || !copyQueue) {
            Logf("[SUBD] CreateCommandQueue (TYPE_COPY) for SubDisplay failed.");
            return false;
        }

        ComPtr<ID3D12Fence> fence;
        if (FAILED(d3d12Dev->CreateFence(0ULL, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence)))) {
            return false;
        }
        HANDLE fenceEvt = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (!fenceEvt) return false;

        std::array<ComPtr<ID3D12CommandAllocator>, kCopyCmdRingSize> allocs;
        std::array<ComPtr<ID3D12GraphicsCommandList>, kCopyCmdRingSize> lists;
        for (std::size_t i = 0; i < kCopyCmdRingSize; ++i) {
            if (FAILED(d3d12Dev->CreateCommandAllocator(
                    D3D12_COMMAND_LIST_TYPE_COPY, IID_PPV_ARGS(&allocs[i])))) {
                CloseHandle(fenceEvt);
                return false;
            }
            if (FAILED(d3d12Dev->CreateCommandList(
                    0U, D3D12_COMMAND_LIST_TYPE_COPY, allocs[i].Get(), nullptr, IID_PPV_ARGS(&lists[i])))) {
                CloseHandle(fenceEvt);
                return false;
            }
            lists[i]->Close();
        }

        g_swap.is_dx12          = true;
        g_swap.dx12_dev_raw     = d3d12Dev;
        g_swap.dx12_copy_queue  = std::move(copyQueue);
        g_swap.dx12_allocs      = std::move(allocs);
        g_swap.dx12_lists       = std::move(lists);
        g_swap.dx12_fence       = std::move(fence);
        g_swap.dx12_fence_event = fenceEvt;
        g_swap.dx12_next_fence  = 0ULL;
        g_swap.dx12_copy_seq    = 0ULL;
        g_swap.dx12_slot_fences.fill(0ULL);
        g_swap.dx12_slot_seq.fill(0ULL);
    }
    return true;
}

bool EnsureDx12ReadbackBuffersLocked(ID3D12Device* d3d12Dev, std::uint32_t srcW, std::uint32_t srcH,
                                     DXGI_FORMAT fmt) {
    if (!EnsureDx12CopyQueueAndCmdRingLocked(d3d12Dev)) return false;
    if (BytesPerPixelForFormat(fmt) == 0U || srcW < 64U || srcH < 64U) return false;

    if (g_swap.dx12_readback_bufs[0] &&
        g_swap.dx12_readback_w == srcW &&
        g_swap.dx12_readback_h == srcH &&
        g_swap.dx12_readback_fmt == fmt) {
        return true;
    }

    WaitDx12CopyIdle();
    for (auto& rb : g_swap.dx12_readback_bufs) rb.Reset();
    g_swap.dx12_readback_ready.fill(false);
    g_swap.dx12_slot_seq.fill(0ULL);

    D3D12_RESOURCE_DESC texDesc{};
    texDesc.Dimension        = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    texDesc.Width            = srcW;
    texDesc.Height           = srcH;
    texDesc.DepthOrArraySize = 1U;
    texDesc.MipLevels        = 1U;
    texDesc.Format           = fmt;
    texDesc.SampleDesc.Count = 1U;
    texDesc.Layout           = D3D12_TEXTURE_LAYOUT_UNKNOWN;

    UINT numRows = 0U;
    d3d12Dev->GetCopyableFootprints(
        &texDesc, 0U, 1U, 0ULL,
        &g_swap.dx12_readback_footprint,
        &numRows,
        &g_swap.dx12_readback_row_bytes,
        &g_swap.dx12_readback_total_bytes);
    if (g_swap.dx12_readback_total_bytes == 0ULL) return false;

    D3D12_HEAP_PROPERTIES heapProps{};
    heapProps.Type = D3D12_HEAP_TYPE_READBACK;

    D3D12_RESOURCE_DESC bufDesc{};
    bufDesc.Dimension        = D3D12_RESOURCE_DIMENSION_BUFFER;
    bufDesc.Width            = g_swap.dx12_readback_total_bytes;
    bufDesc.Height           = 1U;
    bufDesc.DepthOrArraySize = 1U;
    bufDesc.MipLevels        = 1U;
    bufDesc.Format           = DXGI_FORMAT_UNKNOWN;
    bufDesc.SampleDesc.Count = 1U;
    bufDesc.Layout           = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    bufDesc.Flags            = D3D12_RESOURCE_FLAG_NONE;

    for (std::size_t i = 0; i < kCopyCmdRingSize; ++i) {
        if (FAILED(d3d12Dev->CreateCommittedResource(
                &heapProps, D3D12_HEAP_FLAG_NONE, &bufDesc,
                D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
                IID_PPV_ARGS(&g_swap.dx12_readback_bufs[i])))) {
            for (auto& rb : g_swap.dx12_readback_bufs) rb.Reset();
            return false;
        }
    }

    g_swap.dx12_readback_w   = srcW;
    g_swap.dx12_readback_h   = srcH;
    g_swap.dx12_readback_fmt = fmt;
    return true;
}

bool EnsureDx11StagingLocked(const void* renderDevice, std::uint32_t srcW, std::uint32_t srcH,
                             DXGI_FORMAT fmt) {
    if (BytesPerPixelForFormat(fmt) == 0U || srcW < 64U || srcH < 64U) return false;
    auto* mainSc = CRefAt<IDXGISwapChain*>(renderDevice, kOffRenderDeviceDx11SwapChain0);
    if (!mainSc) return false;

    ComPtr<ID3D11Device> dev;
    if (FAILED(mainSc->GetDevice(IID_PPV_ARGS(&dev))) || !dev) return false;

    if (g_swap.is_dx12 || g_swap.dx11_dev.Get() != dev.Get()) {
        ReleaseReadbackObjects();
        ComPtr<ID3D11DeviceContext> ctx;
        dev->GetImmediateContext(&ctx);
        if (!ctx) return false;
        g_swap.is_dx12  = false;
        g_swap.dx11_dev = std::move(dev);
        g_swap.dx11_ctx = std::move(ctx);
    }

    if (g_swap.dx11_staging[0] &&
        g_swap.dx11_staging_w == srcW &&
        g_swap.dx11_staging_h == srcH &&
        g_swap.dx11_staging_fmt == fmt) {
        return true;
    }

    for (auto& st : g_swap.dx11_staging) st.Reset();
    g_swap.dx11_staging_ready.fill(false);
    g_swap.dx11_slot_seq.fill(0ULL);
    g_swap.dx11_copy_seq = 0ULL;

    D3D11_TEXTURE2D_DESC desc{};
    desc.Width            = srcW;
    desc.Height           = srcH;
    desc.MipLevels        = 1U;
    desc.ArraySize        = 1U;
    desc.Format           = fmt;
    desc.SampleDesc.Count = 1U;
    desc.Usage            = D3D11_USAGE_STAGING;
    desc.BindFlags        = 0U;
    desc.CPUAccessFlags   = D3D11_CPU_ACCESS_READ;

    for (std::size_t i = 0; i < kCopyCmdRingSize; ++i) {
        if (FAILED(g_swap.dx11_dev->CreateTexture2D(&desc, nullptr, &g_swap.dx11_staging[i])) ||
            !g_swap.dx11_staging[i]) {
            for (auto& st : g_swap.dx11_staging) st.Reset();
            return false;
        }
    }

    g_swap.dx11_staging_w   = srcW;
    g_swap.dx11_staging_h   = srcH;
    g_swap.dx11_staging_fmt = fmt;
    return true;
}

} // namespace

void SetSubDisplayMode(SubDisplayMode mode) noexcept {
    if (mode != SubDisplayMode::kOff) {
        SetLegacyViewportMode(LegacyViewportMode::kOff);
        g_req_mode.store(static_cast<std::uint8_t>(mode), std::memory_order_release);
        EnsureWindowThreadStarted();
        NotifyWindowLayoutChanged();
    } else {
        g_req_mode.store(static_cast<std::uint8_t>(SubDisplayMode::kOff), std::memory_order_release);
        NotifyWindowLayoutChanged();
    }
}

SubDisplayMode GetSubDisplayMode() noexcept {
    const auto raw = g_req_mode.load(std::memory_order_acquire);
    return raw <= static_cast<std::uint8_t>(SubDisplayMode::kMonitor2Borderless)
               ? static_cast<SubDisplayMode>(raw)
               : SubDisplayMode::kOff;
}

bool IsSubDisplayEnabled() noexcept {
    return GetSubDisplayMode() != SubDisplayMode::kOff;
}

void SetSubDisplayTargetSlot(std::uint32_t slotId) noexcept {
    g_req_target_slot.store(slotId < kMaxLocalPlayers ? slotId : 0U, std::memory_order_release);
}

std::uint32_t GetSubDisplayTargetSlot() noexcept {
    return g_req_target_slot.load(std::memory_order_acquire);
}

void SetSubDisplayAlwaysOnTop(bool topmost) noexcept {
    g_req_always_on_top.store(topmost, std::memory_order_release);
    NotifyWindowLayoutChanged();
}

bool GetSubDisplayAlwaysOnTop() noexcept {
    return g_req_always_on_top.load(std::memory_order_acquire);
}

void SetSubDisplayDedicatedViewCtx(bool dedicated) noexcept {
    g_req_dedicated_view_ctx.store(dedicated, std::memory_order_release);
}

bool GetSubDisplayDedicatedViewCtx() noexcept {
    return g_req_dedicated_view_ctx.load(std::memory_order_acquire);
}

void SetSubDisplaySkipFilters(bool skip) noexcept {
    g_req_skip_filters.store(skip, std::memory_order_release);
}

bool GetSubDisplaySkipFilters() noexcept {
    return g_req_skip_filters.load(std::memory_order_acquire);
}

void RequestSubDisplayWindowSize(std::uint32_t width, std::uint32_t height) noexcept {
    g_req_windowed_w.store(ClampWidth(width), std::memory_order_release);
    g_req_windowed_h.store(ClampHeight(height), std::memory_order_release);
    if (GetSubDisplayMode() == SubDisplayMode::kWindowed) {
        NotifyWindowLayoutChanged();
    }
}

void RefreshSubDisplayMonitors() noexcept {
    QueryMonitors();
    if (IsSubDisplayEnabled()) {
        NotifyWindowLayoutChanged();
    }
}

SubDisplayDiagnostics GetSubDisplayDiagnostics() noexcept {
    SubDisplayDiagnostics out{};
    out.requested_mode             = GetSubDisplayMode();
    out.window_open                = g_hwnd.load(std::memory_order_acquire) != nullptr &&
                                     g_win_visible.load(std::memory_order_acquire);
    out.dedicated_view_ctx         = GetSubDisplayDedicatedViewCtx();
    out.always_on_top              = GetSubDisplayAlwaysOnTop();
    out.skip_filters               = GetSubDisplaySkipFilters();
    out.monitor2_fallback_windowed = g_monitor2_fallback.load(std::memory_order_acquire);
    out.monitor_count              = g_monitor_count.load(std::memory_order_acquire);
    out.win_client_w               = g_client_w.load(std::memory_order_acquire);
    out.win_client_h               = g_client_h.load(std::memory_order_acquire);
    out.resolved_frames            = g_resolved_frames.load(std::memory_order_relaxed);
    out.presented_frames           = g_presented_frames.load(std::memory_order_relaxed);

    AcquireSRWLockShared(&g_vp_lock);
    out.view_active    = g_vp_applied;
    out.primary_slot   = g_vp_pri_slot;
    out.secondary_slot = g_vp_sec_slot;
    out.secondary_cam  = g_vp_sec_cam_addr;
    ReleaseSRWLockShared(&g_vp_lock);

    {
        std::lock_guard<std::mutex> lock(g_gpu_mutex);
        out.swapchain_ready = g_swap.gdi_presenter_active;
        out.is_dx12         = g_target.is_dx12;
        out.is_hdr          = g_target.is_hdr;
        out.target_w        = g_target.target_w;
        out.target_h        = g_target.target_h;
        out.internal_w      = g_target.internal_w;
        out.internal_h      = g_target.internal_h;
        out.dyn_res_scale   = g_target.dyn_scale;
        out.dxgi_format     = static_cast<std::uint32_t>(g_target.format);
    }
    return out;
}

void ResetSubDisplayViewport(void* sMhCam, FnSCameraSetActiveCamRaw_t setActiveCamRaw, void* dyingCam) {
    AcquireSRWLockExclusive(&g_vp_lock);
    const bool matchesDying = dyingCam && sMhCam &&
                              CRefAt<void*>(sMhCam, kOffSMhCameraActive + kVp3Offset) == dyingCam;
    if (!g_vp_applied && !matchesDying) {
        ReleaseSRWLockExclusive(&g_vp_lock);
        return;
    }

    if (sMhCam) {
        RefAt<std::uint8_t>(sMhCam, kOffSMhCameraVp0ActiveFlag + kVp3Offset) = 0U;
        RefAt<std::uint8_t>(sMhCam, kOffSCameraVpLayoutMode + kVp3Offset)    = 0U;
        RefAt<std::uint8_t>(sMhCam, kOffSCameraVpPassIdx + kVp3Offset)       = 0U;
        RefAt<std::int32_t>(sMhCam, kOffSCameraSubAspectLeft)   = CRefAt<std::int32_t>(sMhCam, kOffSCameraScreenLeft) * 2;
        RefAt<std::int32_t>(sMhCam, kOffSCameraSubAspectTop)    = CRefAt<std::int32_t>(sMhCam, kOffSCameraScreenTop) * 2;
        RefAt<std::int32_t>(sMhCam, kOffSCameraSubAspectRight)  = CRefAt<std::int32_t>(sMhCam, kOffSCameraScreenRight) * 2;
        RefAt<std::int32_t>(sMhCam, kOffSCameraSubAspectBottom) = CRefAt<std::int32_t>(sMhCam, kOffSCameraScreenBottom) * 2;
        if (setActiveCamRaw) {
            setActiveCamRaw(sMhCam, static_cast<std::int32_t>(kAllySecondaryViewportIdx), nullptr);
        } else {
            RefAt<void*>(sMhCam, kOffSMhCameraActive + kVp3Offset) = nullptr;
        }
        if (g_base) {
            if (auto* refs = EngineFn<FnCUnitRefGetMgr_t>(g_base, kRvaFnCUnitRefGetMgr)()) {
                EngineFn<FnCUnitRefAssign_t>(g_base, kRvaFnCUnitRefAssign)(
                    refs, nullptr,
                    static_cast<std::uint8_t*>(sMhCam) + kOffSMhCameraVpUnitRefs +
                        kAllySecondaryViewportIdx * kSizeCUnitRef);
            }
        }
    }

    const bool wasApplied = g_vp_applied;
    g_vp_applied         = false;
    g_vp_primary_owner   = {};
    g_vp_secondary_owner = {};
    g_vp_last_cam        = nullptr;
    g_vp_sec_cam_addr    = 0U;
    ReleaseSRWLockExclusive(&g_vp_lock);

    if (wasApplied) {
        // Retire stage-bound SceneViewContext & render targets immediately when Ally despawns or
        // aStage::Finalize / aLobby::Finalize deactivates VP[3], even if the SubDisplay window stays open.
        std::lock_guard<std::mutex> gpuLock(g_gpu_mutex);
        RetireActiveTargetsLocked(false);
    }
}

bool SyncSubDisplayViewport(void* sMhCam, const LocalPlayerContext* primaryView,
                            FnSCameraSetActiveCamRaw_t setActiveCamRaw, void* hostCam) {
    if (!sMhCam) return false;
    if (!IsSubDisplayEnabled() || !primaryView ||
        !g_hooks_ok.load(std::memory_order_acquire) ||
        g_shutting_down.load(std::memory_order_acquire) ||
        g_hwnd.load(std::memory_order_acquire) == nullptr) {
        ResetSubDisplayViewport(sMhCam, setActiveCamRaw);
        return false;
    }

    if (CRefAt<void*>(sMhCam, kOffSCameraVpRenderTarget + kVp3Offset) != nullptr) {
        ResetSubDisplayViewport(sMhCam, setActiveCamRaw);
        return false;
    }

    const auto* secondaryOwner = ChooseSubDisplayOwner(primaryView);
    if (!secondaryOwner) {
        ResetSubDisplayViewport(sMhCam, setActiveCamRaw);
        return false;
    }

    void* priCam = CRefAt<void*>(sMhCam, kOffSMhCameraActive);
    void* secCam = ResolveOwnerCamera(*secondaryOwner, hostCam);
    if (!secCam || secCam == priCam) {
        ResetSubDisplayViewport(sMhCam, setActiveCamRaw);
        return false;
    }

    const std::int32_t subW = static_cast<std::int32_t>(ClampWidth(g_client_w.load(std::memory_order_acquire)));
    const std::int32_t subH = static_cast<std::int32_t>(ClampHeight(g_client_h.load(std::memory_order_acquire)));

    // Keep VP[0] untouched on full primary canvas (Pass 0).
    RefAt<std::uint8_t>(sMhCam, kOffSCameraVpLayoutMode) = 0U;

    // In mLayoutMode == 0x0A (Video-Wall Sub-Frustum Mode), sCamera::move (0x14228EF30..0x14228F053)
    // sets secCam->mAspect = virtW / virtH from [sCamera + 0xD60..0xD6C] AND post-multiplies mProjMat
    // by M_sub with sx = virtW / vpW, sy = virtH / vpH from cViewport[3].mRegion (+0x78..+0x84), while
    // cViewport::applyToDrawContext (0x14228F3E1) still rasterizes across the full activeViewCtx canvas.
    // Setting BOTH mVirtualRect and cViewport[3].mRegion to {0, 0, subW, subH} makes M_sub == Identity
    // (invariant native Hor+ FOV across all window sizes and zero stretching at any aspect ratio).
    RefAt<std::int32_t>(sMhCam, kOffSCameraSubAspectLeft)               = 0;
    RefAt<std::int32_t>(sMhCam, kOffSCameraSubAspectTop)                = 0;
    RefAt<std::int32_t>(sMhCam, kOffSCameraSubAspectRight)              = subW;
    RefAt<std::int32_t>(sMhCam, kOffSCameraSubAspectBottom)             = subH;

    RefAt<std::int32_t>(sMhCam, kOffSCameraVpRectLeft   + kVp3Offset)   = 0;
    RefAt<std::int32_t>(sMhCam, kOffSCameraVpRectTop    + kVp3Offset)   = 0;
    RefAt<std::int32_t>(sMhCam, kOffSCameraVpRectRight  + kVp3Offset)   = subW;
    RefAt<std::int32_t>(sMhCam, kOffSCameraVpRectBottom + kVp3Offset)   = subH;

    if (CRefAt<void*>(sMhCam, kOffSMhCameraActive + kVp3Offset) != secCam) {
        if (setActiveCamRaw) {
            setActiveCamRaw(sMhCam, static_cast<std::int32_t>(kAllySecondaryViewportIdx), secCam);
        } else {
            RefAt<void*>(sMhCam, kOffSMhCameraActive + kVp3Offset) = secCam;
        }
    }
    RefAt<std::uint8_t>(sMhCam, kOffSCameraVpClipFlag + kVp3Offset)      = CRefAt<std::uint8_t>(sMhCam, kOffSCameraVpClipFlag);
    RefAt<std::uint8_t>(sMhCam, kOffSCameraVpLayoutMode + kVp3Offset)    = kVpLayoutModeSubDisplayAspect;
    RefAt<std::uint8_t>(sMhCam, kOffSCameraVpPassIdx + kVp3Offset)       = 1U;
    RefAt<std::uint8_t>(sMhCam, kOffSMhCameraVp0ActiveFlag + kVp3Offset) = 1U;

    AcquireSRWLockExclusive(&g_vp_lock);
    const bool newlyActivated = !g_vp_applied || (g_vp_last_cam != secCam);
    g_vp_applied         = true;
    g_vp_primary_owner   = PlayerContextRef(const_cast<LocalPlayerContext*>(primaryView));
    g_vp_secondary_owner = PlayerContextRef(const_cast<LocalPlayerContext*>(secondaryOwner));
    g_vp_last_cam        = secCam;
    g_vp_pri_slot        = primaryView->identity.slot_id;
    g_vp_sec_slot        = secondaryOwner->identity.slot_id;
    g_vp_sec_cam_addr    = reinterpret_cast<std::uintptr_t>(secCam);
    ReleaseSRWLockExclusive(&g_vp_lock);
    return newlyActivated;
}

void FinalizeSubDisplayViewportMatrices(void* sMhCam, bool newlyActivated) noexcept {
    if (!sMhCam || !newlyActivated) return;
    AcquireSRWLockShared(&g_vp_lock);
    const bool applied = g_vp_applied;
    ReleaseSRWLockShared(&g_vp_lock);
    if (applied) {
        std::memcpy(static_cast<std::uint8_t*>(sMhCam) + kOffVpPrevMat + kVp3Offset,
                    static_cast<const std::uint8_t*>(sMhCam) + kOffVpCurrMat + kVp3Offset,
                    kSizeVpMatPair);
    }
}

bool QuerySubDisplayDrawFilterPolicy(const LocalPlayerContext** outOwner,
                                     bool* outSkipAllFilters) noexcept {
    if (outOwner) *outOwner = nullptr;
    if (outSkipAllFilters) *outSkipAllFilters = false;

    AcquireSRWLockShared(&g_vp_lock);
    const bool applied = g_vp_applied;
    const LocalPlayerContext* secOwner = g_vp_secondary_owner.Get();
    ReleaseSRWLockShared(&g_vp_lock);

    if (!applied) return false;
    if (GetSubDisplaySkipFilters()) {
        if (outSkipAllFilters) *outSkipAllFilters = true;
        return true;
    }
    if (outOwner) *outOwner = secOwner;
    return true;
}

void OnSubDisplayResolve(void* sMhRender, void* drawCtx, std::uint32_t displayIdx,
                         FnSMhRenderResolveDisplay_t origResolve,
                         FnSCameraDraw_t origCameraDraw) {
    if (!origResolve) return;
    origResolve(sMhRender, drawCtx, displayIdx);

    if (displayIdx != 0U || g_in_sub_resolve || !sMhRender || !drawCtx || !origCameraDraw) {
        return;
    }
    if (!IsSubDisplayEnabled() ||
        !g_hooks_ok.load(std::memory_order_acquire) ||
        g_shutting_down.load(std::memory_order_acquire)) {
        return;
    }

    void* sCam = ReadGlobalPtr(g_base, kRvaGlobalSMhCamera);
    if (!sCam) return;
    if (CRefAt<std::uint8_t>(sCam, kOffSMhCameraVp0ActiveFlag + kVp3Offset) == 0U ||
        CRefAt<std::uint8_t>(sCam, kOffSCameraVpPassIdx + kVp3Offset) != 1U) {
        return;
    }

    AcquireSRWLockShared(&g_vp_lock);
    const bool vpApplied = g_vp_applied;
    const LocalPlayerContext* priOwner = g_vp_primary_owner.Get();
    const LocalPlayerContext* secOwner = g_vp_secondary_owner.Get();
    ReleaseSRWLockShared(&g_vp_lock);
    if (!vpApplied) return;

    void* renderDevice = CRefAt<void*>(sMhRender, kOffSMhRenderDevice);
    void* mainViewCtx  = CRefAt<void*>(sMhRender, kOffSMhRenderMainViewCtx);
    if (!renderDevice || !mainViewCtx) return;

    const std::uint32_t internalW = CRefAt<std::uint32_t>(sMhRender, kOffSMhRenderInternalW);
    const std::uint32_t internalH = CRefAt<std::uint32_t>(sMhRender, kOffSMhRenderInternalH);
    if (internalW < 64U || internalH < 64U) return;

    const std::uint32_t subW = ClampWidth(g_committed_w.load(std::memory_order_acquire));
    const std::uint32_t subH = ClampHeight(g_committed_h.load(std::memory_order_acquire));
    const bool isDx12 = EngineFn<FnRenderBackendPred_t>(g_base, kRvaFnIsDx12)() != 0U;
    const bool isHdr  = CRefAt<std::uint8_t>(sMhRender, kOffSMhRenderIsHdrOutput) != 0U;
    const bool wantDedicated = GetSubDisplayDedicatedViewCtx();

    void* subDisplayTarget = nullptr;
    void* dedicatedViewCtx = nullptr;
    float mainScale = CRefAt<float>(mainViewCtx, kOffSceneViewCtxScale);
    if (!(mainScale >= 0.25f && mainScale <= 2.0f)) {
        mainScale = 1.0f;
    }

    {
        std::lock_guard<std::mutex> lock(g_gpu_mutex);
        if (!EnsureTargetResourcesLocked(sMhRender, mainViewCtx, renderDevice, isDx12, subW, subH,
                                         internalW, internalH, wantDedicated, isHdr)) {
            return;
        }
        g_target.dyn_scale = mainScale;
        subDisplayTarget   = g_target.mt_render_target;
        dedicatedViewCtx   = g_target.mt_view_ctx;
    }

    void* activeViewCtx = (wantDedicated && dedicatedViewCtx) ? dedicatedViewCtx : mainViewCtx;
    if (activeViewCtx == dedicatedViewCtx) {
        EngineFn<FnSceneViewCtxSetScale_t>(g_base, kRvaFnSceneViewCtxSetScale)(dedicatedViewCtx, mainScale);
    }

    // Save primary sMhRender, cDrawContext, and global render camera eye-position state.
    void* const origViewCtx        = CRefAt<void*>(sMhRender, kOffSMhRenderMainViewCtx);
    void* const origDisplayTarget1 = CRefAt<void*>(sMhRender, kOffSMhRenderDisplayTargets + sizeof(void*));
    const std::uint32_t origOutW   = CRefAt<std::uint32_t>(sMhRender, kOffSMhRenderOutputW);
    const std::uint32_t origOutH   = CRefAt<std::uint32_t>(sMhRender, kOffSMhRenderOutputH);
    const std::int32_t origRect0   = CRefAt<std::int32_t>(sMhRender, kOffSMhRenderPresentRectLeft + 0U);
    const std::int32_t origRect1   = CRefAt<std::int32_t>(sMhRender, kOffSMhRenderPresentRectLeft + 4U);
    const std::int32_t origRect2   = CRefAt<std::int32_t>(sMhRender, kOffSMhRenderPresentRectLeft + 8U);
    const std::int32_t origRect3   = CRefAt<std::int32_t>(sMhRender, kOffSMhRenderPresentRectLeft + 12U);
    const std::uint8_t origIsHdr      = CRefAt<std::uint8_t>(sMhRender, kOffSMhRenderIsHdrOutput);
    const std::uint8_t origAsyncComp  = CRefAt<std::uint8_t>(sMhRender, kOffSMhRenderAsyncComputeActive);
    const std::uint8_t origAsyncSplit = CRefAt<std::uint8_t>(sMhRender, kOffSMhRenderDx12AsyncSplitActive);

    const std::uint32_t origDraw154 = CRefAt<std::uint32_t>(drawCtx, kOffDrawCtxState154);
    const std::uint32_t origDraw158 = CRefAt<std::uint32_t>(drawCtx, kOffDrawCtxViewportBits);
    const std::uint8_t  origDraw198 = CRefAt<std::uint8_t>(drawCtx, kOffDrawCtxClipMask);
    float origGlobalCamPos[4]{};
    std::memcpy(origGlobalCamPos,
                reinterpret_cast<const void*>(g_base + kRvaGlobalRenderCameraEyePos),
                sizeof(origGlobalCamPos));

    const bool switchPlayerState = secOwner && priOwner && secOwner != priOwner;
    if (switchPlayerState) {
        CommitPlayerRenderState(*secOwner);
        CommitPlayerDof(*secOwner);
    }

    g_in_sub_resolve = true;
    RefAt<void*>(sMhRender, kOffSMhRenderMainViewCtx)        = activeViewCtx;
    // Must force isHdrOutput = 0 BEFORE origCameraDraw so uToneMapFilter::updateCB (0x1424D1D12)
    // and bHdrOutput (0x142289179) roll off highlights to the SDR [0..1] white point before
    // System_CopyToBackBuffer outputs standard gamma-encoded sRGB [0..1].
    RefAt<std::uint8_t>(sMhRender, kOffSMhRenderIsHdrOutput) = 0U;
    // CRITICAL DX12 MULTI-WORKER FIX: cRenderDevice allocates only ONE global singleton pair of
    // post-split continuation command lists (mCmdLists[8] at +0x158, mCmdLists[9] at +0x160) and
    // sMhRender stores only ONE scalar pair of split worker indices (+0x7AF6C, +0x7AF70).
    // Forcing +0xA2 and +0xA4 to 0 during Pass 1 keeps Pass 0 running full native DX12 Async Compute
    // while preventing Pass 1's GPU particle/compute passes (0x14268E770 -> 0x1423C3370) from emitting
    // a second Opcode 0x16 (subType = 2, 3) split that would collide two workers onto mCmdLists[8..9].
    RefAt<std::uint8_t>(sMhRender, kOffSMhRenderAsyncComputeActive)   = 0U;
    RefAt<std::uint8_t>(sMhRender, kOffSMhRenderDx12AsyncSplitActive) = 0U;

    // Exact replica of MT Framework native SubDisplay pass (0x14229A501..0x14229A572):
    EngineFn<FnDrawCtxBeginSubScope_t>(g_base, kRvaFnDrawCtxBeginSubScope)(drawCtx, 1U, "SubDisplay");
    origCameraDraw(sCam, drawCtx, activeViewCtx, 1U);
    EngineFn<FnDrawCtxEndSubScope_t>(g_base, kRvaFnDrawCtxEndSubScope)(drawCtx);

    RefAt<void*>(sMhRender, kOffSMhRenderDisplayTargets + sizeof(void*)) = subDisplayTarget;
    RefAt<std::uint32_t>(sMhRender, kOffSMhRenderOutputW)                = subW;
    RefAt<std::uint32_t>(sMhRender, kOffSMhRenderOutputH)                = subH;
    RefAt<std::int32_t>(sMhRender, kOffSMhRenderPresentRectLeft + 0U)    = 0;
    RefAt<std::int32_t>(sMhRender, kOffSMhRenderPresentRectLeft + 4U)    = 0;
    RefAt<std::int32_t>(sMhRender, kOffSMhRenderPresentRectLeft + 8U)    = static_cast<std::int32_t>(subW);
    RefAt<std::int32_t>(sMhRender, kOffSMhRenderPresentRectLeft + 12U)   = static_cast<std::int32_t>(subH);

    origResolve(sMhRender, drawCtx, 1U);

    if (activeViewCtx == dedicatedViewCtx &&
        CRefAt<std::uint8_t>(dedicatedViewCtx, kOffSceneViewCtxScaleChanged) != 0U) {
        RefAt<std::uint8_t>(dedicatedViewCtx, kOffSceneViewCtxScaleChanged) = 0U;
    }

    // Restore global camera eye pos, cDrawContext viewport state, and sMhRender state immediately.
    std::memcpy(reinterpret_cast<void*>(g_base + kRvaGlobalRenderCameraEyePos),
                origGlobalCamPos,
                sizeof(origGlobalCamPos));
    RefAt<std::uint32_t>(drawCtx, kOffDrawCtxState154)                    = origDraw154;
    RefAt<std::uint32_t>(drawCtx, kOffDrawCtxViewportBits)                = origDraw158;
    RefAt<std::uint8_t>(drawCtx, kOffDrawCtxClipMask)                     = origDraw198;

    RefAt<std::uint8_t>(sMhRender, kOffSMhRenderDx12AsyncSplitActive)      = origAsyncSplit;
    RefAt<std::uint8_t>(sMhRender, kOffSMhRenderAsyncComputeActive)        = origAsyncComp;
    RefAt<std::uint8_t>(sMhRender, kOffSMhRenderIsHdrOutput)               = origIsHdr;
    RefAt<void*>(sMhRender, kOffSMhRenderDisplayTargets + sizeof(void*))  = origDisplayTarget1;
    RefAt<void*>(sMhRender, kOffSMhRenderMainViewCtx)                     = origViewCtx;
    RefAt<std::uint32_t>(sMhRender, kOffSMhRenderOutputW)                 = origOutW;
    RefAt<std::uint32_t>(sMhRender, kOffSMhRenderOutputH)                 = origOutH;
    RefAt<std::int32_t>(sMhRender, kOffSMhRenderPresentRectLeft + 0U)     = origRect0;
    RefAt<std::int32_t>(sMhRender, kOffSMhRenderPresentRectLeft + 4U)     = origRect1;
    RefAt<std::int32_t>(sMhRender, kOffSMhRenderPresentRectLeft + 8U)     = origRect2;
    RefAt<std::int32_t>(sMhRender, kOffSMhRenderPresentRectLeft + 12U)    = origRect3;
    g_in_sub_resolve = false;

    if (switchPlayerState) {
        CommitPlayerRenderState(*priOwner);
        CommitPlayerDof(*priOwner);
    }

    {
        std::lock_guard<std::mutex> lock(g_gpu_mutex);
        const std::uint64_t curPres = g_present_seq.load(std::memory_order_acquire);
        if (g_target.burst_resolved_seq == 0ULL || curPres > g_target.last_resolve_present_seq + 1ULL) {
            g_target.burst_resolved_seq = 1ULL;
        } else {
            ++g_target.burst_resolved_seq;
        }
        g_target.last_resolve_present_seq = curPres;
        ++g_target.resolved_seq;
    }
    g_resolved_frames.fetch_add(1U, std::memory_order_relaxed);
}

void OnSubDisplayPresent(void* renderDevice, std::uint8_t presentFlags) {
    // Skip DXGI_PRESENT_TEST / device-reset calls (flags != 0).
    if ((presentFlags & 1U) != 0U || !renderDevice) {
        return;
    }

    g_present_seq.fetch_add(1ULL, std::memory_order_acq_rel);

    std::lock_guard<std::mutex> lock(g_gpu_mutex);
    if (g_target.is_dx12) {
        g_target.dx12_main_fence = CRefAt<ID3D12Fence*>(renderDevice, kOffRenderDeviceD3d12Fence);
        g_target.dx12_last_main_fence_val =
            CRefAt<std::uint64_t>(renderDevice, kOffRenderDeviceD3d12LastSignaledFence);
    }
    DrainRetiredResourcesLocked(false);

    if (!IsSubDisplayEnabled() ||
        g_shutting_down.load(std::memory_order_acquire) ||
        !g_hooks_ok.load(std::memory_order_acquire)) {
        if (g_target.mt_render_target || g_target.mt_view_ctx) {
            RetireActiveTargetsLocked(false);
        }
        if (g_swap.gdi_presenter_active) {
            ReleaseReadbackObjects();
        }
        return;
    }

    HWND hwnd = g_hwnd.load(std::memory_order_acquire);
    if (!hwnd || !g_win_visible.load(std::memory_order_acquire)) {
        return;
    }

    if (g_target.burst_resolved_seq < 2ULL || g_target.resolved_seq == g_swap.last_copied_seq ||
        g_target.target_w == 0U || g_target.target_h == 0U || g_target.format == DXGI_FORMAT_UNKNOWN) {
        return;
    }

    const bool          isDx12 = g_target.is_dx12;
    const DXGI_FORMAT   fmt    = g_target.format;
    const std::uint32_t srcW   = g_target.target_w;
    const std::uint32_t srcH   = g_target.target_h;

    if (isDx12) {
        auto* d3d12Dev = CRefAt<ID3D12Device*>(renderDevice, kOffRenderDeviceD3d12Device);
        const std::size_t srcSlot = g_target.dx12_active_slot % kResolvedTexRingSize;
        ComPtr<ID3D12Resource> srcTex = g_target.dx12_resolved_tex[srcSlot];
        if (!d3d12Dev || !srcTex || !EnsureDx12ReadbackBuffersLocked(d3d12Dev, srcW, srcH, fmt)) {
            return;
        }

        g_swap.gdi_presenter_active = true;
        if (!g_swap.gdi_logged_active) {
            g_swap.gdi_logged_active = true;
            Logf("[SUBD] Zero-SwapChain DMA Readback Presenter active (DX12 TYPE_COPY %ux%u fmt=%u).",
                 srcW, srcH, static_cast<unsigned>(fmt));
        }

        const std::uint64_t completed = g_swap.dx12_fence->GetCompletedValue();

        // 1. Non-blocking harvest of the NEWEST completed DMA readback slot (1-frame latency).
        std::size_t   bestHarvestSlot = kCopyCmdRingSize;
        std::uint64_t bestHarvestSeq  = 0ULL;
        for (std::size_t s = 0; s < kCopyCmdRingSize; ++s) {
            if (g_swap.dx12_readback_ready[s] &&
                completed >= g_swap.dx12_slot_fences[s] &&
                g_swap.dx12_slot_seq[s] > bestHarvestSeq) {
                bestHarvestSeq  = g_swap.dx12_slot_seq[s];
                bestHarvestSlot = s;
            }
        }
        if (bestHarvestSlot < kCopyCmdRingSize) {
            D3D12_RANGE readRange{0U, static_cast<SIZE_T>(g_swap.dx12_readback_total_bytes)};
            void* mapped = nullptr;
            if (SUCCEEDED(g_swap.dx12_readback_bufs[bestHarvestSlot]->Map(0U, &readRange, &mapped)) && mapped) {
                PublishHarvestedGdiFrame(
                    mapped,
                    g_swap.dx12_readback_footprint.Footprint.RowPitch,
                    g_swap.dx12_readback_w,
                    g_swap.dx12_readback_h,
                    g_swap.dx12_readback_fmt);
                D3D12_RANGE emptyWrite{0U, 0U};
                g_swap.dx12_readback_bufs[bestHarvestSlot]->Unmap(0U, &emptyWrite);
            }
            for (std::size_t s = 0; s < kCopyCmdRingSize; ++s) {
                if (g_swap.dx12_readback_ready[s] && g_swap.dx12_slot_seq[s] <= bestHarvestSeq) {
                    g_swap.dx12_readback_ready[s] = false;
                }
            }
        }

        // 2. Select oldest completed DMA slot to enqueue the current frame's CopyTextureRegion.
        std::size_t   writeSlot = kCopyCmdRingSize;
        std::uint64_t oldestSeq = ~std::uint64_t{0};
        for (std::size_t s = 0; s < kCopyCmdRingSize; ++s) {
            if (completed >= g_swap.dx12_slot_fences[s] && g_swap.dx12_slot_seq[s] < oldestSeq) {
                oldestSeq = g_swap.dx12_slot_seq[s];
                writeSlot = s;
            }
        }
        if (writeSlot < kCopyCmdRingSize) {
            auto* alloc = g_swap.dx12_allocs[writeSlot].Get();
            auto* list  = g_swap.dx12_lists[writeSlot].Get();
            if (SUCCEEDED(alloc->Reset()) && SUCCEEDED(list->Reset(alloc, nullptr))) {
                // sMhRender::resolveDisplay (0x14259C1A7) already transitioned srcTex back to
                // D3D12_RESOURCE_STATE_COMMON (0) on MHW's main DIRECT queue before FlushAndSignal.
                // On a D3D12_COMMAND_LIST_TYPE_COPY list, COMMON resources implicitly promote to
                // COPY_SOURCE and automatically decay back to COMMON on completion (zero barriers).
                D3D12_TEXTURE_COPY_LOCATION dstLoc{};
                dstLoc.pResource       = g_swap.dx12_readback_bufs[writeSlot].Get();
                dstLoc.Type            = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
                dstLoc.PlacedFootprint = g_swap.dx12_readback_footprint;

                D3D12_TEXTURE_COPY_LOCATION srcLoc{};
                srcLoc.pResource        = srcTex.Get();
                srcLoc.Type             = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
                srcLoc.SubresourceIndex = 0U;

                list->CopyTextureRegion(&dstLoc, 0U, 0U, 0U, &srcLoc, nullptr);

                if (SUCCEEDED(list->Close())) {
                    auto* mainFence = CRefAt<ID3D12Fence*>(renderDevice, kOffRenderDeviceD3d12Fence);
                    const std::uint64_t mainFenceVal =
                        CRefAt<std::uint64_t>(renderDevice, kOffRenderDeviceD3d12LastSignaledFence);
                    if (mainFence && mainFenceVal != 0ULL) {
                        g_swap.dx12_copy_queue->Wait(mainFence, mainFenceVal);
                    }

                    ID3D12CommandList* cmdLists[1] = {list};
                    g_swap.dx12_copy_queue->ExecuteCommandLists(1U, cmdLists);

                    const std::uint64_t sigVal = ++g_swap.dx12_next_fence;
                    g_swap.dx12_copy_queue->Signal(g_swap.dx12_fence.Get(), sigVal);
                    g_swap.dx12_slot_fences[writeSlot]    = sigVal;
                    g_swap.dx12_slot_seq[writeSlot]       = ++g_swap.dx12_copy_seq;
                    g_swap.dx12_readback_ready[writeSlot] = true;
                    g_target.dx12_tex_copy_fences[srcSlot] = sigVal;

                    // Always advance 0 -> 1 -> 2 -> 0 so mainQueue's next frame never writes to srcSlot
                    // while dx12_copy_queue reads it. prevNextFence was signaled 2 frames ago (~0.15 ms DMA),
                    // so GetCompletedValue() >= prevNextFence is immediate in steady state without touching mainQueue.
                    const std::size_t nextSrcSlot = (srcSlot + 1U) % kResolvedTexRingSize;
                    const std::uint64_t prevNextFence = g_target.dx12_tex_copy_fences[nextSrcSlot];
                    if (prevNextFence != 0ULL && g_swap.dx12_fence->GetCompletedValue() < prevNextFence) {
                        WaitFenceValueOnCpu(g_swap.dx12_fence.Get(), prevNextFence, 10U);
                    }
                    g_target.dx12_active_slot = nextSrcSlot;
                    if (g_target.mt_dx12_surface) {
                        RefAt<std::uint32_t>(g_target.mt_dx12_surface, kOffDx12SwapSurfaceCurBackBufIdx) =
                            static_cast<std::uint32_t>(nextSrcSlot);
                    }
                }
            }
        }
    } else {
        ComPtr<ID3D11Texture2D> srcTex11 = g_target.dx11_resolved_tex;
        if (!srcTex11 || !EnsureDx11StagingLocked(renderDevice, srcW, srcH, fmt) || !g_swap.dx11_ctx) {
            return;
        }

        g_swap.gdi_presenter_active = true;
        if (!g_swap.gdi_logged_active) {
            g_swap.gdi_logged_active = true;
            Logf("[SUBD] Zero-SwapChain Staging Presenter active (DX11 %ux%u fmt=%u).",
                 srcW, srcH, static_cast<unsigned>(fmt));
        }

        // 1. Non-blocking harvest of the NEWEST completed staging slot (descending seq order).
        std::array<std::size_t, kCopyCmdRingSize> order{0U, 1U, 2U};
        std::sort(order.begin(), order.end(), [](std::size_t a, std::size_t b) noexcept {
            return g_swap.dx11_slot_seq[a] > g_swap.dx11_slot_seq[b];
        });
        for (std::size_t idx = 0; idx < kCopyCmdRingSize; ++idx) {
            const std::size_t s = order[idx];
            if (!g_swap.dx11_staging_ready[s]) continue;

            D3D11_MAPPED_SUBRESOURCE mapped{};
            const HRESULT mapHr = g_swap.dx11_ctx->Map(
                g_swap.dx11_staging[s].Get(), 0U, D3D11_MAP_READ, D3D11_MAP_FLAG_DO_NOT_WAIT, &mapped);
            if (mapHr == DXGI_ERROR_WAS_STILL_DRAWING) {
                continue;
            }
            if (SUCCEEDED(mapHr) && mapped.pData) {
                PublishHarvestedGdiFrame(
                    mapped.pData,
                    mapped.RowPitch,
                    g_swap.dx11_staging_w,
                    g_swap.dx11_staging_h,
                    g_swap.dx11_staging_fmt);
                g_swap.dx11_ctx->Unmap(g_swap.dx11_staging[s].Get(), 0U);
            }
            const std::uint64_t harvestedSeq = g_swap.dx11_slot_seq[s];
            for (std::size_t k = 0; k < kCopyCmdRingSize; ++k) {
                if (g_swap.dx11_staging_ready[k] && g_swap.dx11_slot_seq[k] <= harvestedSeq) {
                    g_swap.dx11_staging_ready[k] = false;
                }
            }
            break;
        }

        // 2. Always enqueue current frame's CopyResource into a free slot (never stalled or dropped
        //    just because a newer slot returned DXGI_ERROR_WAS_STILL_DRAWING).
        std::size_t   writeSlot = kCopyCmdRingSize;
        std::uint64_t oldestSeq = ~std::uint64_t{0};
        for (std::size_t s = 0; s < kCopyCmdRingSize; ++s) {
            if (!g_swap.dx11_staging_ready[s] && g_swap.dx11_slot_seq[s] < oldestSeq) {
                oldestSeq = g_swap.dx11_slot_seq[s];
                writeSlot = s;
            }
        }
        if (writeSlot < kCopyCmdRingSize) {
            g_swap.dx11_ctx->CopyResource(g_swap.dx11_staging[writeSlot].Get(), srcTex11.Get());
            g_swap.dx11_slot_seq[writeSlot]      = ++g_swap.dx11_copy_seq;
            g_swap.dx11_staging_ready[writeSlot] = true;
        }
    }

    g_swap.last_copied_seq = g_target.resolved_seq;
}

void ShutdownSubDisplay() noexcept {
    g_req_mode.store(static_cast<std::uint8_t>(SubDisplayMode::kOff), std::memory_order_release);
    g_win_stop.store(true, std::memory_order_release);

    {
        std::lock_guard<std::mutex> lock(g_gpu_mutex);
        RetireActiveTargetsLocked(true);
        DrainRetiredResourcesLocked(true);
        ReleaseReadbackObjects();
    }

    HANDLE hThread = nullptr;
    DWORD  wndTid  = 0U;
    {
        std::lock_guard<std::mutex> lock(g_win_thread_mutex);
        hThread = g_win_thread;
        wndTid  = g_win_tid;
        g_win_thread = nullptr;
        g_win_tid    = 0U;
    }

    if (HWND hwnd = g_hwnd.load(std::memory_order_acquire)) {
        // Break any Win32 modal titlebar-drag / resize loop before posting shutdown.
        SendNotifyMessageW(hwnd, WM_CANCELMODE, 0, 0);
        PostMessageW(hwnd, kWmAppShutdown, 0, 0);
    }
    if (g_gdi_frame_event) {
        SetEvent(g_gdi_frame_event);
    }

    bool threadExited = true;
    if (hThread) {
        if (wndTid != GetCurrentThreadId()) {
            threadExited = (WaitForSingleObject(hThread, 3000U) == WAIT_OBJECT_0);
        }
        CloseHandle(hThread);
    }

    if (threadExited) {
        std::lock_guard<std::mutex> lock(g_win_thread_mutex);
        if (g_win_ready_event) {
            CloseHandle(g_win_ready_event);
            g_win_ready_event = nullptr;
        }
        if (g_gdi_frame_event) {
            CloseHandle(g_gdi_frame_event);
            g_gdi_frame_event = nullptr;
        }
    }
}

} // namespace mhw_ally
