#include "mhw_ally/presentation/overlay_ui.h"
#include "mhw_ally/presentation/overlay_ui_internal.h"

#include "mhw_ally/core/ally_state.h"
#include "mhw_ally/core/log.h"
#include "mhw_ally/engine/globals.h"
#include "mhw_ally/engine/offsets.h"
#include "mhw_ally/gameplay/ally_input.h"
#include "mhw_overlay_api.h"

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>

namespace mhw_ally {
namespace {

SRWLOCK              g_ovl_lock = SRWLOCK_INIT;
const MhwOverlayApi* g_ovl_api  = nullptr;
MhwOverlayTabHandle  g_ovl_tab  = MHW_OVERLAY_INVALID_HANDLE;
std::atomic<bool>    g_ovl_acquired{false};

// Render-thread-local UI scratch state (only accessed on DX rendering thread inside OnDrawAllyTab).
std::uint32_t g_ui_selected_slot = kPrimaryAllySlotId;
char  g_ui_rec_name[128] = "clip01";
char  g_ui_rec_msg[128]  = "";
float g_ui_replay_speed  = 1.0f;
bool  g_ui_replay_loop   = false;
bool  g_ui_replay_align  = true;

std::wstring GetUiModuleDirW(HMODULE mod) {
    wchar_t buf[MAX_PATH] = {};
    const DWORD n = GetModuleFileNameW(mod, buf, MAX_PATH);
    if (n == 0U || n >= MAX_PATH) {
        return L".";
    }
    std::wstring s(buf, n);
    const std::size_t pos = s.find_last_of(L"\\/");
    return (pos == std::wstring::npos) ? L"." : s.substr(0, pos);
}

std::string UiWideToUtf8(const std::wstring& ws) {
    if (ws.empty()) {
        return {};
    }
    const int needed = WideCharToMultiByte(
        CP_UTF8, 0, ws.data(), static_cast<int>(ws.size()), nullptr, 0, nullptr, nullptr);
    if (needed <= 0) {
        return {};
    }
    std::string out(static_cast<std::size_t>(needed), '\0');
    WideCharToMultiByte(
        CP_UTF8, 0, ws.data(), static_cast<int>(ws.size()), &out[0], needed, nullptr, nullptr);
    return out;
}

std::string ResolveUiRecordingPathUtf8(const char* nameOrPath, bool createDirs) {
    if (!nameOrPath || nameOrPath[0] == '\0') {
        return {};
    }
    std::string raw(nameOrPath);
    const bool hasSep = (raw.find('\\') != std::string::npos) ||
                        (raw.find('/') != std::string::npos) ||
                        (raw.find(':') != std::string::npos);
    if (hasSep) {
        return raw;
    }
    if (raw.find("..") != std::string::npos) {
        return {};
    }
    if (raw.size() < 4U || _stricmp(raw.c_str() + (raw.size() - 4U), ".mha") != 0) {
        raw += ".mha";
    }
    const std::wstring modDir = GetUiModuleDirW(g_self_mod);
    const std::wstring allyDir = modDir + L"\\mhw_ally";
    const std::wstring recDir = allyDir + L"\\recordings";
    if (createDirs) {
        CreateDirectoryW(allyDir.c_str(), nullptr);
        CreateDirectoryW(recDir.c_str(), nullptr);
    }
    const std::string dirUtf8 = UiWideToUtf8(recDir);
    return dirUtf8.empty() ? std::string{} : (dirUtf8 + "\\" + raw);
}

// SEH-guarded area ID read for the DX render thread (avoids races during area transitions/teardown).
std::int32_t SafeReadAreaIdForUi(std::uintptr_t base) noexcept {
    if (base == 0U) return -1;
    __try {
        void* const area = *reinterpret_cast<void* volatile const*>(base + kRvaGlobalSMhArea);
        const auto addr = reinterpret_cast<std::uintptr_t>(area);
        if (addr < 0x10000ULL || addr >= 0x0000800000000000ULL) {
            return -1;
        }
        return *reinterpret_cast<const volatile std::int32_t*>(addr + kOffSMhAreaAreaId);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return -1;
    }
}

void MHW_OVERLAY_CALL OnDrawAllyTab(const MhwOverlayTabCtx* ctx, void* /*userData*/) {
    if (!ctx || !ctx->api || !ctx->api->ui) return;
    if (g_shutting_down.load(std::memory_order_acquire)) return;
    const MhwOverlayUiApi* ui = ctx->api->ui;
    const float uiScale = (ctx->display.uiScale > 0.5f) ? ctx->display.uiScale : 1.0f;

    const bool hooksOk = g_hooks_ok.load(std::memory_order_acquire);
    constexpr MhwOvlVec2 buttonSize{0.0f, 0.0f};
    constexpr const char* slots[] = {"Slot 1", "Slot 2", "Slot 3"};
    for (std::uint32_t slot = kPrimaryAllySlotId; slot < kMaxLocalPlayers; ++slot) {
        ui->BeginDisabled(slot == g_ui_selected_slot);
        if (ui->Button(slots[slot - kPrimaryAllySlotId], buttonSize)) g_ui_selected_slot = slot;
        ui->EndDisabled();
        ui->SameLine(0.0f, 6.0f * uiScale);
    }
    ui->BeginDisabled(!hooksOk);
    if (ui->Button("Spawn All", buttonSize) && !g_retiring_for_unload.load(std::memory_order_acquire)) {
        g_players.ForEachAlly([](LocalPlayerContext& slot) {
            if (!slot.IsNonIdle()) slot.identity.req_spawn.store(true, std::memory_order_release);
        });
    }
    ui->SameLine(0.0f, 6.0f * uiScale);
    if (ui->Button("Despawn All", buttonSize)) {
        g_players.ForEachAlly([](LocalPlayerContext& slot) {
            slot.identity.req_spawn.store(false, std::memory_order_release);
            slot.identity.req_despawn.store(true, std::memory_order_release);
        });
    }
    ui->EndDisabled();

    auto& ally = g_players.Slot(g_ui_selected_slot);
    const auto controlSlot = g_focus.GetControlFocusContext()->identity.slot_id;
    const auto viewSlot = g_focus.GetViewFocusContext()->identity.slot_id;
    const auto focusPill = [&](const char* label) {
        ui->StatusPill(label, MHW_OVL_COL32(24, 64, 96, 220), MHW_OVL_COL32(88, 184, 248, 255),
                       MHW_OVL_COL32(210, 238, 255, 255));
        ui->SameLine(0.0f, 6.0f * uiScale);
    };
    char focusLabel[40];
    if (controlSlot == kHostSlotId && viewSlot == kHostSlotId) focusPill("FOCUS: HOST");
    if (controlSlot != kHostSlotId) {
        std::snprintf(focusLabel, sizeof(focusLabel), "CONTROL: SLOT %u", controlSlot);
        focusPill(focusLabel);
    }
    if (viewSlot != kHostSlotId) {
        std::snprintf(focusLabel, sizeof(focusLabel), "VIEW: SLOT %u", viewSlot);
        focusPill(focusLabel);
    }
    ui->BeginDisabled(!ally.IsActive());
    std::snprintf(focusLabel, sizeof(focusLabel), "Takeover Slot %u", g_ui_selected_slot);
    if (ui->Button(focusLabel, buttonSize)) g_focus.SetFocusSlot(g_ui_selected_slot);
    ui->SameLine(0.0f, 6.0f * uiScale);
    std::snprintf(focusLabel, sizeof(focusLabel), "Spectate Slot %u", g_ui_selected_slot);
    if (ui->Button(focusLabel, buttonSize)) g_focus.SetViewFocusSlot(g_ui_selected_slot);
    ui->EndDisabled();
    ui->SameLine(0.0f, 6.0f * uiScale);
    if (ui->Button("Return to Host", buttonSize)) g_focus.ResetToHost();

    const std::int32_t state = ally.identity.state.load(std::memory_order_acquire);
    const bool hasExtApi = HasExternalInputProviderForSlot(g_ui_selected_slot);

    MhwAllyObservation obs{};
    const bool hasObs = ally.obs.CopyLatestObservation(obs);
    const std::int32_t areaId = (hasObs && obs.areaId >= 0) ? obs.areaId
                                                            : (hooksOk ? SafeReadAreaIdForUi(g_base) : -1);

    if (!hooksOk) {
        ui->StatusPill("HOOK ERROR",
                       MHW_OVL_COL32(88, 28, 32, 220),
                       MHW_OVL_COL32(220, 82, 88, 255),
                       MHW_OVL_COL32(252, 210, 212, 255));
    } else if (state == kStateActive) {
        ui->StatusPill("ALLY ACTIVE",
                       MHW_OVL_COL32(26, 76, 48, 220),
                       MHW_OVL_COL32(86, 216, 134, 255),
                       MHW_OVL_COL32(198, 250, 216, 255));
    } else if (state == kStateLoadingTickets || state == kStateWaitingInit) {
        ui->StatusPill("SPAWNING...",
                       MHW_OVL_COL32(84, 66, 24, 220),
                       MHW_OVL_COL32(236, 186, 68, 255),
                       MHW_OVL_COL32(252, 228, 152, 255));
    } else {
        ui->StatusPill("IDLE",
                       MHW_OVL_COL32(48, 52, 62, 220),
                       MHW_OVL_COL32(130, 140, 158, 255),
                       MHW_OVL_COL32(215, 222, 232, 255));
    }

    if (hasExtApi) {
        ui->SameLine(0.0f, 6.0f * uiScale);
        ui->StatusPill("EXT C11 API",
                       MHW_OVL_COL32(24, 64, 96, 220),
                       MHW_OVL_COL32(88, 184, 248, 255),
                       MHW_OVL_COL32(210, 238, 255, 255));
    }

    ui->SameLine(0.0f, 8.0f * uiScale);
    char hdr[112];
    std::snprintf(hdr, sizeof(hdr), "Area: st%d  |  v0.8.0 (Multi-Context[4] / Focus / Native HUD)", areaId);
    ui->Text(hdr);

    // ---- Lifecycle ----
    MhwAllyLoadoutSpec loadoutSpec{};
    ally.inventory.GetLoadoutSpec(loadoutSpec);
    const char* spawnLabel = "Spawn Ally (Clone Gear)###spawn";
    if (state != kStateIdle) {
        spawnLabel = "Respawn Ally###spawn";
    } else if (loadoutSpec.loadoutMode == MHW_ALLY_LOADOUT_MODE_HOST_MYSET) {
        spawnLabel = "Spawn Ally (Host MySet)###spawn";
    } else if (loadoutSpec.loadoutMode == MHW_ALLY_LOADOUT_MODE_CUSTOM_FIELDS) {
        spawnLabel = "Spawn Ally (Custom Spec)###spawn";
    }

    ui->SeparatorText("Lifecycle");
    ui->BeginDisabled(!hooksOk || areaId <= 0);
    if (ui->Button(spawnLabel, MhwOvlVec2{0.0f, 0.0f}) &&
        !g_retiring_for_unload.load(std::memory_order_acquire)) {
        ally.identity.req_spawn.store(true, std::memory_order_release);
    }
    ui->EndDisabled();

    ui->SameLine(0.0f, 8.0f * uiScale);
    ui->BeginDisabled(state == kStateIdle);
    if (ui->Button("Despawn Ally###despawn", MhwOvlVec2{0.0f, 0.0f})) {
        ally.identity.req_despawn.store(true, std::memory_order_release);
    }
    ui->SameLine(0.0f, 8.0f * uiScale);
    if (ui->Button("Teleport to Me###tp", MhwOvlVec2{0.0f, 0.0f})) {
        ally.identity.req_teleport.store(true, std::memory_order_release);
    }
    ui->EndDisabled();

    // ---- Control Mode ----
    ui->SeparatorText("Control Mode");
    std::int32_t mode = ally.policy.mode.load(std::memory_order_relaxed);
    if (mode < kModeStandby || mode > kModeGamepad) {
        mode = kModeMirror;
    }
    static const char* const kModes[] = {
        "Standby",
        "Basic Move",
        "Mirror Host",
        "Recorded Replay",
        "Direct Gamepad (2P+)"
    };
    ui->SetNextItemWidth(260.0f * uiScale);
    if (ui->Combo("Mode###ctrl_mode", &mode, kModes, 5)) {
        ally.policy.mode.store(mode, std::memory_order_relaxed);
    }
    if (hasExtApi) {
        ui->SameLine(0.0f, 8.0f * uiScale);
        ui->TextColored(MHW_OVL_COL32(120, 210, 255, 255), "(Overridden by External C11 Provider)");
    }

    if (mode == kModeGamepad) {
        auto padIndex = ally.input.gamepad_index.load(std::memory_order_relaxed);
        if (ui->SliderInt("Pad Index (0..3)", &padIndex, 0, 3, "%d")) {
            ally.input.gamepad_index.store(padIndex, std::memory_order_relaxed);
        }
    }

    if (mode == kModeMirror) {
        bool copyPos = ally.policy.mirror_copy_pos.load(std::memory_order_relaxed);
        bool copyRot = ally.policy.mirror_copy_rot.load(std::memory_order_relaxed);
        bool syncSlg = ally.policy.mirror_sync_slinger.load(std::memory_order_relaxed);
        bool syncEmo = ally.policy.mirror_sync_emotes.load(std::memory_order_relaxed);
        bool syncItm = ally.policy.mirror_sync_items.load(std::memory_order_relaxed);
        float offX = ally.policy.mirror_offset_x.load(std::memory_order_relaxed);
        float offZ = ally.policy.mirror_offset_z.load(std::memory_order_relaxed);

        if (ui->Checkbox("Direct Copy Position (Glue to Host)", &copyPos)) {
            ally.policy.mirror_copy_pos.store(copyPos, std::memory_order_relaxed);
        }
        ui->SameLine(0.0f, 12.0f * uiScale);
        if (ui->Checkbox("Copy Rotation", &copyRot)) {
            ally.policy.mirror_copy_rot.store(copyRot, std::memory_order_relaxed);
        }
        if (ui->Checkbox("Sync Slinger Ammo", &syncSlg)) {
            ally.policy.mirror_sync_slinger.store(syncSlg, std::memory_order_relaxed);
        }
        ui->SameLine(0.0f, 12.0f * uiScale);
        if (ui->Checkbox("Sync Emotes / Pose Sets", &syncEmo)) {
            ally.policy.mirror_sync_emotes.store(syncEmo, std::memory_order_relaxed);
        }
        if (ui->Checkbox("Sync Items / Whetstone / Mantles (Zero Host Pouch Cost)", &syncItm)) {
            ally.policy.mirror_sync_items.store(syncItm, std::memory_order_relaxed);
        }

        ui->SetNextItemWidth(160.0f * uiScale);
        if (ui->SliderFloat("Pos Offset X (cm)", &offX, -300.0f, 300.0f, "%.0f")) {
            ally.policy.mirror_offset_x.store(offX, std::memory_order_relaxed);
        }
        ui->SameLine(0.0f, 8.0f * uiScale);
        if (ui->SmallButton("0###zero_off")) {
            ally.policy.mirror_offset_x.store(0.0f, std::memory_order_relaxed);
            ally.policy.mirror_offset_z.store(0.0f, std::memory_order_relaxed);
        }
        ui->SameLine(0.0f, 6.0f * uiScale);
        if (ui->SmallButton("+1.5m###side_off")) {
            ally.policy.mirror_offset_x.store(150.0f, std::memory_order_relaxed);
            ally.policy.mirror_offset_z.store(0.0f, std::memory_order_relaxed);
        }

        ui->SetNextItemWidth(160.0f * uiScale);
        if (ui->SliderFloat("Pos Offset Z (cm)", &offZ, -300.0f, 300.0f, "%.0f")) {
            ally.policy.mirror_offset_z.store(offZ, std::memory_order_relaxed);
        }
    } else if (mode == kModeBasicMove) {
        std::int32_t pat = ally.policy.basic_pattern.load(std::memory_order_relaxed);
        static const char* const kPatterns[3] = {
            "Walk Toward Host (World XZ)",
            "Circle / Orbit (World XZ)",
            "Manual Stick Sliders (World XZ)"
        };
        ui->SetNextItemWidth(240.0f * uiScale);
        if (ui->Combo("Movement Pattern", &pat, kPatterns, 3)) {
            ally.policy.basic_pattern.store(pat, std::memory_order_relaxed);
        }

        bool sprint = ally.policy.basic_sprint.load(std::memory_order_relaxed);
        if (ui->Checkbox("Hold Sprint (R1 / mVPad bit 5)", &sprint)) {
            ally.policy.basic_sprint.store(sprint, std::memory_order_relaxed);
        }

        if (pat == kBasicManualStick) {
            float mlx = ally.policy.manual_lx.load(std::memory_order_relaxed);
            float mly = ally.policy.manual_ly.load(std::memory_order_relaxed);
            ui->SetNextItemWidth(160.0f * uiScale);
            if (ui->SliderFloat("World Stick X", &mlx, -1.0f, 1.0f, "%.2f")) {
                ally.policy.manual_lx.store(mlx, std::memory_order_relaxed);
            }
            ui->SetNextItemWidth(160.0f * uiScale);
            if (ui->SliderFloat("World Stick Z", &mly, -1.0f, 1.0f, "%.2f")) {
                ally.policy.manual_ly.store(mly, std::memory_order_relaxed);
            }
        }
    }

    // ---- Quick Action Pulses ----
    ui->SeparatorText("Quick Input Tests (mVPad Pulse)");
    ui->BeginDisabled(state != kStateActive);
    auto pulseBtn = [&](const char* label, std::int32_t bit, std::int32_t frames) {
        if (ui->Button(label, MhwOvlVec2{0.0f, 0.0f})) {
            ally.identity.req_pulse_frames.store(frames, std::memory_order_relaxed);
            ally.identity.req_pulse_bit.store(bit, std::memory_order_release);
        }
    };
    pulseBtn("Roll (bit4)###p_roll", 4, 8);
    ui->SameLine(0.0f, 6.0f * uiScale);
    pulseBtn("Atk Y (bit6)###p_y", 6, 10);
    ui->SameLine(0.0f, 6.0f * uiScale);
    pulseBtn("Charge Y 1.5s###p_cy", 6, 90);
    ui->SameLine(0.0f, 6.0f * uiScale);
    pulseBtn("Atk B (bit7)###p_b", 7, 10);
    ui->SameLine(0.0f, 6.0f * uiScale);
    pulseBtn("Guard RT (bit8)###p_rt", 8, 45);
    ui->EndDisabled();

    // ---- Input Recorder & Replayer (.mha) ----
    MhwAllyRecorderStatus rec{};
    GetInputRecorderStatusForSlot(ally, rec);
    g_ui_replay_speed = (rec.playbackSpeed > 0.01f) ? rec.playbackSpeed : 1.0f;
    g_ui_replay_loop  = (rec.loopEnabled != 0U);
    g_ui_replay_align = (rec.alignStartPos != 0U);
    const std::uint32_t recHdrFlags =
        (mode == kModeReplay || rec.state != MHW_ALLY_RECORDER_IDLE)
            ? kMhwOvlTreeNodeDefaultOpen
            : kMhwOvlTreeNodeNone;
    if (ui->CollapsingHeader("Input Recorder & Replayer (.mha)###sec_rec", recHdrFlags)) {
        const char* recStateStr = "Idle";
        if (rec.state == MHW_ALLY_RECORDER_RECORDING) recStateStr = "RECORDING";
        else if (rec.state == MHW_ALLY_RECORDER_REPLAYING) recStateStr = "REPLAYING";

        char recBuf[160];
        std::snprintf(recBuf, sizeof(recBuf),
                      "State: %s  |  Samples: %u  |  Cursor: %u  |  %.2f / %.2f s  (Wp=%s, st%d)",
                      recStateStr,
                      static_cast<unsigned>(rec.sampleCount),
                      static_cast<unsigned>(rec.cursorIndex),
                      rec.elapsedSec,
                      rec.totalDurationSec,
                      WeaponTypeName(rec.recordedWpType),
                      rec.recordedAreaId);
        ui->Text(recBuf);

        const bool isRecording = (rec.state == MHW_ALLY_RECORDER_RECORDING);
        const bool isReplaying = (rec.state == MHW_ALLY_RECORDER_REPLAYING);

        if (!isRecording) {
            if (ui->Button("Record Focus###rec_start", MhwOvlVec2{0.0f, 0.0f})) {
                if (StartInputRecording()) {
                    std::snprintf(g_ui_rec_msg, sizeof(g_ui_rec_msg), "Recording started.");
                }
            }
        } else {
            if (ui->Button("Stop Record###rec_stop", MhwOvlVec2{0.0f, 0.0f})) {
                StopInputRecording();
                std::snprintf(g_ui_rec_msg, sizeof(g_ui_rec_msg), "Recording stopped.");
            }
        }

        ui->SameLine(0.0f, 8.0f * uiScale);
        if (!isReplaying) {
            ui->BeginDisabled(isRecording || rec.sampleCount == 0U);
            if (ui->Button("Start Replay###rep_start", MhwOvlVec2{0.0f, 0.0f})) {
                SetReplayOptionsForSlot(ally, g_ui_replay_speed, g_ui_replay_loop, g_ui_replay_align);
                if (StartInputReplayForSlot(ally, true)) {
                    std::snprintf(g_ui_rec_msg, sizeof(g_ui_rec_msg), "Replay started.");
                }
            }
            ui->EndDisabled();
        } else {
            if (ui->Button("Stop Replay###rep_stop", MhwOvlVec2{0.0f, 0.0f})) {
                StopInputReplayForSlot(ally);
                std::snprintf(g_ui_rec_msg, sizeof(g_ui_rec_msg), "Replay stopped.");
            }
        }

        bool replayOptsChanged = false;
        if (ui->Checkbox("Loop Replay###rep_loop", &g_ui_replay_loop)) {
            replayOptsChanged = true;
        }
        ui->SameLine(0.0f, 12.0f * uiScale);
        if (ui->Checkbox("Align Start Pos###rep_align", &g_ui_replay_align)) {
            replayOptsChanged = true;
        }

        ui->SetNextItemWidth(160.0f * uiScale);
        if (ui->SliderFloat("Playback Speed###rep_spd", &g_ui_replay_speed, 0.25f, 2.0f, "%.2fx")) {
            replayOptsChanged = true;
        }
        ui->SameLine(0.0f, 6.0f * uiScale);
        if (ui->SmallButton("1.0x###rep_spd_1x")) {
            g_ui_replay_speed = 1.0f;
            replayOptsChanged = true;
        }
        if (replayOptsChanged) {
            SetReplayOptionsForSlot(ally, g_ui_replay_speed, g_ui_replay_loop, g_ui_replay_align);
        }

        ui->SetNextItemWidth(180.0f * uiScale);
        ui->InputText("Clip###rec_file", g_ui_rec_name, sizeof(g_ui_rec_name), "clip01", kMhwOvlInputTextNone);
        ui->SameLine(0.0f, 6.0f * uiScale);
        ui->BeginDisabled(isRecording || rec.sampleCount == 0U);
        if (ui->SmallButton("Save .mha###rec_save")) {
            const std::string path = ResolveUiRecordingPathUtf8(g_ui_rec_name, true);
            const bool ok = !path.empty() && SaveInputRecording(path.c_str());
            std::snprintf(g_ui_rec_msg, sizeof(g_ui_rec_msg), ok ? "Saved %s" : "Save failed: %s", g_ui_rec_name);
        }
        ui->EndDisabled();
        ui->SameLine(0.0f, 6.0f * uiScale);
        ui->BeginDisabled(isRecording);
        if (ui->SmallButton("Load .mha###rec_load")) {
            const std::string path = ResolveUiRecordingPathUtf8(g_ui_rec_name, false);
            const bool ok = !path.empty() && LoadInputRecording(path.c_str());
            std::snprintf(g_ui_rec_msg, sizeof(g_ui_rec_msg), ok ? "Loaded %s" : "Load failed: %s", g_ui_rec_name);
        }
        ui->EndDisabled();

        if (g_ui_rec_msg[0] != '\0') {
            ui->TextDisabled(g_ui_rec_msg);
        }
    }

    DrawSubDisplayPanel(ui, uiScale);
    DrawLegacyViewportLabPanel(ui, uiScale);
    DrawControlProfilePanel(ui, uiScale, ally);
    DrawMealAndLoadoutPanel(ui, uiScale, ally, state, loadoutSpec);
    DrawCombatAndInteractPanel(ui, uiScale, ally, state);
    DrawLiveTelemetryPanel(ui, uiScale, ally, obs, hasObs);
}

} // namespace

bool TryRegisterOverlayTab() {
    if (g_ovl_acquired.load(std::memory_order_acquire)) {
        return true;
    }
    if (g_shutting_down.load(std::memory_order_acquire)) {
        return false;
    }
    HMODULE mod = GetModuleHandleW(MHW_OVERLAY_DLL_NAME_W);
    if (!mod) return false;
    const MhwOverlayApi* api = MhwOverlay_TryAcquire();
    if (!api || !api->layers || !api->layers->RegisterTab) return false;

    AcquireSRWLockExclusive(&g_ovl_lock);
    if (g_ovl_acquired.load(std::memory_order_relaxed)) {
        ReleaseSRWLockExclusive(&g_ovl_lock);
        return true;
    }
    if (g_shutting_down.load(std::memory_order_acquire)) {
        ReleaseSRWLockExclusive(&g_ovl_lock);
        return false;
    }

    MhwOverlayTabDesc desc{};
    desc.structSize = sizeof(desc);
    desc.id         = "mhw_ally";
    desc.ownerMod   = "mhw_ally";
    desc.label      = "Ally";
    desc.sortOrder  = 46;
    desc.onDrawTab  = &OnDrawAllyTab;
    desc.userData   = nullptr;

    const MhwOverlayTabHandle h = api->layers->RegisterTab(&desc);
    if (h != MHW_OVERLAY_INVALID_HANDLE) {
        if (g_shutting_down.load(std::memory_order_acquire)) {
            if (api->layers->UnregisterTab) {
                api->layers->UnregisterTab(h);
            }
            ReleaseSRWLockExclusive(&g_ovl_lock);
            return false;
        }
        g_ovl_api = api;
        g_ovl_tab = h;
        g_ovl_acquired.store(true, std::memory_order_release);
        ReleaseSRWLockExclusive(&g_ovl_lock);
        Logf("[OVL ] Registered 'Ally' tab in mhw_overlay.dll (handle=%llu).",
             static_cast<unsigned long long>(h));
        return true;
    }
    ReleaseSRWLockExclusive(&g_ovl_lock);
    return false;
}

void UnregisterOverlayTab() {
    AcquireSRWLockExclusive(&g_ovl_lock);
    const MhwOverlayApi* api = nullptr;
    MhwOverlayTabHandle  tab = MHW_OVERLAY_INVALID_HANDLE;
    if (g_ovl_acquired.exchange(false, std::memory_order_acq_rel)) {
        api = g_ovl_api;
        tab = g_ovl_tab;
        g_ovl_api = nullptr;
        g_ovl_tab = MHW_OVERLAY_INVALID_HANDLE;
    }
    if (api && api->layers && api->layers->UnregisterTab && tab != MHW_OVERLAY_INVALID_HANDLE) {
        api->layers->UnregisterTab(tab);
    }
    ReleaseSRWLockExclusive(&g_ovl_lock);
}

} // namespace mhw_ally
