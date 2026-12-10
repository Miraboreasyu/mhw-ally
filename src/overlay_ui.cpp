#include "overlay_ui.h"

#include "ally_input.h"
#include "ally_state.h"
#include "engine_1523.h"
#include "game_hooks.h"
#include "log.h"
#include "mhw_overlay_api.h"

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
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

const char* WeaponTypeName(std::int32_t wpType) {
    static const char* const kNames[14] = {
        "GS", "SnS", "DB", "LS", "Ham", "HH", "Lan",
        "GL", "SA", "CB", "IG", "Bow", "HBG", "LBG"
    };
    if (wpType >= 0 && wpType < 14) {
        return kNames[wpType];
    }
    return "None";
}

const char* SharpnessColorName(std::uint32_t lvl) {
    switch (lvl) {
        case MHW_ALLY_SHARPNESS_RED:    return "Red";
        case MHW_ALLY_SHARPNESS_ORANGE: return "Orange";
        case MHW_ALLY_SHARPNESS_YELLOW: return "Yellow";
        case MHW_ALLY_SHARPNESS_GREEN:  return "Green";
        case MHW_ALLY_SHARPNESS_BLUE:   return "Blue";
        case MHW_ALLY_SHARPNESS_WHITE:  return "White";
        case MHW_ALLY_SHARPNESS_PURPLE: return "Purple";
        default:                        return "N/A";
    }
}

const char* InteractKindName(std::int32_t kind) {
    switch (kind) {
        case MHW_ALLY_INTERACT_KIND_GATHER:         return "Gather/Slinger";
        case MHW_ALLY_INTERACT_KIND_WINGDRAKE:      return "Field Wingdrake";
        case MHW_ALLY_INTERACT_KIND_CARVE:          return "Carve";
        case MHW_ALLY_INTERACT_KIND_CAMP_WINGDRAKE: return "Camp Wingdrake";
        case MHW_ALLY_INTERACT_KIND_WEDGE_BEETLE:   return "Wedge Beetle";
        default:                                    return "None";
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
        g_focus.ResetToHost();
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
    const bool hasExtApi = g_ui_selected_slot == kPrimaryAllySlotId && HasExternalInputProvider();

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
        "Standby", "Basic Move", "Mirror Host", "Recorded Replay", "Direct Gamepad (2P+)"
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
            if (ui->Button("Record Host###rec_start", MhwOvlVec2{0.0f, 0.0f})) {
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
                SetReplayOptions(g_ui_replay_speed, g_ui_replay_loop, g_ui_replay_align);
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
            SetReplayOptions(g_ui_replay_speed, g_ui_replay_loop, g_ui_replay_align);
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

    // ---- Independent Control Profile (Shadow Save) ----
    if (ui->CollapsingHeader("Independent Control Profile (Shadow Save)###sec_ctrl", kMhwOvlTreeNodeNone)) {
        MhwAllyControlProfile prof{};
        ally.inventory.GetControlProfile(prof);
        bool profChanged = false;

        bool ovr = (prof.overrideEnabled != 0U);
        if (ui->Checkbox("Isolate Ally Control Settings (Non-Mirror Shadow Save)###prof_ovr", &ovr)) {
            prof.overrideEnabled = ovr ? 1U : 0U;
            profChanged = true;
        }
        ui->SameLine(0.0f, 8.0f * uiScale);
        if (ui->SmallButton("Reset###prof_rst")) {
            MhwAlly_InitControlProfile(&prof);
            profChanged = true;
        }

        ui->BeginDisabled(!ovr);
        static const char* const kDirTypes[2] = { "Type 1 (Camera Relative)", "Type 2 (Character Relative)" };
        std::int32_t dirType = static_cast<std::int32_t>(prof.directionalType);
        ui->SetNextItemWidth(220.0f * uiScale);
        if (ui->Combo("Directional Control###prof_dir", &dirType, kDirTypes, 2)) {
            prof.directionalType = static_cast<std::uint8_t>(dirType);
            profChanged = true;
        }

        static const char* const kDashTypes[3] = { "R1 + L3", "R1 Only", "L3 Only" };
        std::int32_t dashType = static_cast<std::int32_t>(prof.dashControl);
        ui->SetNextItemWidth(220.0f * uiScale);
        if (ui->Combo("Dash Control###prof_dash", &dashType, kDashTypes, 3)) {
            prof.dashControl = static_cast<std::uint8_t>(dashType);
            profChanged = true;
        }

        static const char* const kFacingTypes[2] = { "Character Direction", "Camera Direction" };
        std::int32_t facingType = static_cast<std::int32_t>(prof.actionStartFacing);
        ui->SetNextItemWidth(220.0f * uiScale);
        if (ui->Combo("Action-Start Facing###prof_face", &facingType, kFacingTypes, 2)) {
            prof.actionStartFacing = static_cast<std::uint8_t>(facingType);
            profChanged = true;
        }

        static const char* const kSheatheTypes[2] = { "Auto Sheathe", "Manual Sheathe" };
        std::int32_t shType = static_cast<std::int32_t>(prof.autoSheathe);
        ui->SetNextItemWidth(220.0f * uiScale);
        if (ui->Combo("Sheathe Mode###prof_sh", &shType, kSheatheTypes, 2)) {
            prof.autoSheathe = static_cast<std::uint8_t>(shType);
            profChanged = true;
        }

        bool meleeTog  = (prof.meleeAimToggle != 0U);
        bool rangedTog = (prof.rangedAimToggle != 0U);
        bool slgRet    = (prof.slingerAimReticle != 0U);
        bool slgAssist = (prof.slingerAimAssist == 0U);
        bool r1Short   = (prof.r1Shortcut == 0U);
        bool tgtCam    = (prof.targetCam != 0U);

        if (ui->Checkbox("Melee Aim Toggle###prof_maim", &meleeTog)) {
            prof.meleeAimToggle = meleeTog ? 1U : 0U;
            profChanged = true;
        }
        ui->SameLine(0.0f, 12.0f * uiScale);
        if (ui->Checkbox("Ranged Aim Toggle###prof_raim", &rangedTog)) {
            prof.rangedAimToggle = rangedTog ? 1U : 0U;
            profChanged = true;
        }
        if (ui->Checkbox("Slinger Reticle Mode###prof_sret", &slgRet)) {
            prof.slingerAimReticle = slgRet ? 1U : 0U;
            profChanged = true;
        }
        ui->SameLine(0.0f, 12.0f * uiScale);
        if (ui->Checkbox("Slinger Aim Assist###prof_sasst", &slgAssist)) {
            prof.slingerAimAssist = slgAssist ? 0U : 1U;
            profChanged = true;
        }
        if (ui->Checkbox("R1+Tri/Cir Shortcut###prof_r1", &r1Short)) {
            prof.r1Shortcut = r1Short ? 0U : 1U;
            profChanged = true;
        }
        ui->SameLine(0.0f, 12.0f * uiScale);
        if (ui->Checkbox("Target Camera Flag###prof_tcam", &tgtCam)) {
            prof.targetCam = tgtCam ? 1U : 0U;
            profChanged = true;
        }
        ui->EndDisabled();

        if (profChanged) {
            ally.inventory.SetControlProfile(prof);
        }
    }

    // ---- Canteen Meal & Independent Loadout ----
    if (ui->CollapsingHeader("Canteen Meal & Loadout###sec_loadout", kMhwOvlTreeNodeNone)) {
        bool specChanged = false;

        static const char* const kMealModes[3] = { "Inherit Host Meal", "Custom Meal", "No Meal" };
        std::int32_t mealMode = static_cast<std::int32_t>(loadoutSpec.meal.mealMode);
        ui->SetNextItemWidth(200.0f * uiScale);
        if (ui->Combo("Meal Mode###meal_mode", &mealMode, kMealModes, 3)) {
            loadoutSpec.meal.mealMode = static_cast<std::uint32_t>(mealMode);
            loadoutSpec.flags |= MHW_ALLY_LOADOUT_FLAG_MEAL;
            specChanged = true;
        }
        ui->SameLine(0.0f, 8.0f * uiScale);
        ui->BeginDisabled(state != kStateActive);
        if (ui->SmallButton("Apply Meal Now###apply_meal")) {
            ally.identity.req_apply_meal.store(true, std::memory_order_release);
        }
        ui->EndDisabled();

        bool reapplyRev = (loadoutSpec.meal.reapplyOnRevive != 0U);
        if (ui->Checkbox("Re-apply Meal on Auto-Revive###meal_rev", &reapplyRev)) {
            loadoutSpec.meal.reapplyOnRevive = reapplyRev ? 1U : 0U;
            loadoutSpec.flags |= MHW_ALLY_LOADOUT_FLAG_MEAL;
            specChanged = true;
        }

        if (loadoutSpec.meal.mealMode == MHW_ALLY_MEAL_MODE_CUSTOM) {
            std::int32_t hpLvl   = static_cast<std::int32_t>(loadoutSpec.meal.hpLevel);
            std::int32_t stamLvl = static_cast<std::int32_t>(loadoutSpec.meal.stamLevel);
            std::int32_t atkLvl  = static_cast<std::int32_t>(loadoutSpec.meal.atkLevel);
            std::int32_t defLvl  = static_cast<std::int32_t>(loadoutSpec.meal.defLevel);
            std::int32_t elemLvl = static_cast<std::int32_t>(loadoutSpec.meal.elemResLevel);

            ui->SetNextItemWidth(160.0f * uiScale);
            if (ui->SliderInt("Meal HP Bonus###meal_hp", &hpLvl, 0, 5, "+%d0 HP")) {
                loadoutSpec.meal.hpLevel = static_cast<std::uint8_t>(hpLvl);
                specChanged = true;
            }
            static const char* const kStamOpts[3] = { "+0 Stamina", "+25 Stamina", "+50 Stamina" };
            ui->SetNextItemWidth(160.0f * uiScale);
            if (ui->Combo("Meal Stamina###meal_stam", &stamLvl, kStamOpts, 3)) {
                loadoutSpec.meal.stamLevel = static_cast<std::uint8_t>(stamLvl);
                specChanged = true;
            }
            static const char* const kTierOpts[4] = { "None", "Small (S)", "Medium (M)", "Large (L)" };
            ui->SetNextItemWidth(140.0f * uiScale);
            if (ui->Combo("Attack Up###meal_atk", &atkLvl, kTierOpts, 4)) {
                loadoutSpec.meal.atkLevel = static_cast<std::uint8_t>(atkLvl);
                specChanged = true;
            }
            ui->SameLine(0.0f, 8.0f * uiScale);
            ui->SetNextItemWidth(140.0f * uiScale);
            if (ui->Combo("Defense Up###meal_def", &defLvl, kTierOpts, 4)) {
                loadoutSpec.meal.defLevel = static_cast<std::uint8_t>(defLvl);
                specChanged = true;
            }
            ui->SetNextItemWidth(140.0f * uiScale);
            if (ui->Combo("Elem Res Up###meal_elem", &elemLvl, kTierOpts, 4)) {
                loadoutSpec.meal.elemResLevel = static_cast<std::uint8_t>(elemLvl);
                specChanged = true;
            }

            bool hasMoxie = (loadoutSpec.meal.foodSkills[0] == MHW_ALLY_FOOD_SKILL_FELYNE_MOXIE) ||
                            (loadoutSpec.meal.foodSkills[1] == MHW_ALLY_FOOD_SKILL_FELYNE_MOXIE) ||
                            (loadoutSpec.meal.foodSkills[2] == MHW_ALLY_FOOD_SKILL_FELYNE_MOXIE);
            ui->SameLine(0.0f, 12.0f * uiScale);
            if (ui->Checkbox("Felyne Moxie###meal_moxie", &hasMoxie)) {
                loadoutSpec.meal.foodSkills[0] = hasMoxie ? MHW_ALLY_FOOD_SKILL_FELYNE_MOXIE : MHW_ALLY_FOOD_SKILL_NONE;
                if (!hasMoxie) {
                    if (loadoutSpec.meal.foodSkills[1] == MHW_ALLY_FOOD_SKILL_FELYNE_MOXIE) {
                        loadoutSpec.meal.foodSkills[1] = MHW_ALLY_FOOD_SKILL_NONE;
                    }
                    if (loadoutSpec.meal.foodSkills[2] == MHW_ALLY_FOOD_SKILL_FELYNE_MOXIE) {
                        loadoutSpec.meal.foodSkills[2] = MHW_ALLY_FOOD_SKILL_NONE;
                    }
                }
                specChanged = true;
            }
        }

        ui->Separator();
        static const char* const kLoadoutModes[3] = {
            "Clone Host Gear",
            "Host Equipment Loadout (MySet #)",
            "Custom Fields Overlay"
        };
        std::int32_t lMode = static_cast<std::int32_t>(loadoutSpec.loadoutMode);
        ui->SetNextItemWidth(240.0f * uiScale);
        if (ui->Combo("Spawn Loadout###ld_mode", &lMode, kLoadoutModes, 3)) {
            loadoutSpec.loadoutMode = static_cast<std::uint32_t>(lMode);
            specChanged = true;
        }
        ui->SameLine(0.0f, 8.0f * uiScale);
        if (ui->SmallButton("Reset###ld_rst")) {
            ally.inventory.ClearLoadoutSpec();
            ally.inventory.GetLoadoutSpec(loadoutSpec);
            specChanged = false;
        }

        if (loadoutSpec.loadoutMode == MHW_ALLY_LOADOUT_MODE_HOST_MYSET) {
            std::int32_t idx = loadoutSpec.hostMySetIndex;
            ui->SetNextItemWidth(160.0f * uiScale);
            if (ui->InputInt("Host MySet Index (0-223)###ld_myset", &idx, 1, 8)) {
                idx = std::clamp(idx, 0, 223);
                loadoutSpec.hostMySetIndex = idx;
                specChanged = true;
            }
        } else if (loadoutSpec.loadoutMode == MHW_ALLY_LOADOUT_MODE_CUSTOM_FIELDS) {
            std::uint32_t flg = loadoutSpec.flags;
            if (ui->CheckboxFlags("Override Weapon###ld_fwp", &flg, MHW_ALLY_LOADOUT_FLAG_WEAPON)) {
                loadoutSpec.flags = flg;
                specChanged = true;
            }
            ui->SameLine(0.0f, 10.0f * uiScale);
            if (ui->CheckboxFlags("Override Mantles###ld_fmnt", &flg, MHW_ALLY_LOADOUT_FLAG_MANTLES)) {
                loadoutSpec.flags = flg;
                specChanged = true;
            }

            if ((loadoutSpec.flags & MHW_ALLY_LOADOUT_FLAG_WEAPON) != 0U) {
                static const char* const kWpLabels[14] = {
                    "0: GS", "1: SnS", "2: DB", "3: LS", "4: Hammer", "5: HH", "6: Lance",
                    "7: GL", "8: SA", "9: CB", "10: IG", "11: Bow", "12: HBG", "13: LBG"
                };
                std::int32_t wt = static_cast<std::int32_t>(loadoutSpec.wpType);
                std::int32_t wi = static_cast<std::int32_t>(loadoutSpec.wpId);
                ui->SetNextItemWidth(150.0f * uiScale);
                if (ui->Combo("Weapon Type###ld_wpt", &wt, kWpLabels, 14)) {
                    loadoutSpec.wpType = static_cast<std::uint32_t>(wt);
                    specChanged = true;
                }
                ui->SameLine(0.0f, 8.0f * uiScale);
                ui->SetNextItemWidth(140.0f * uiScale);
                if (ui->InputInt("Weapon ID###ld_wpi", &wi, 1, 10)) {
                    if (wi < 0) wi = 0;
                    loadoutSpec.wpId = static_cast<std::uint32_t>(wi);
                    specChanged = true;
                }
            }

            if ((loadoutSpec.flags & MHW_ALLY_LOADOUT_FLAG_MANTLES) != 0U) {
                std::int32_t m0 = loadoutSpec.mantleIds[0];
                std::int32_t m1 = loadoutSpec.mantleIds[1];
                ui->SetNextItemWidth(140.0f * uiScale);
                if (ui->InputInt("Mantle 0 (-1..19)###ld_m0", &m0, 1, 5)) {
                    loadoutSpec.mantleIds[0] = std::clamp(m0, -1, 19);
                    specChanged = true;
                }
                ui->SameLine(0.0f, 8.0f * uiScale);
                ui->SetNextItemWidth(140.0f * uiScale);
                if (ui->InputInt("Mantle 1 (-1..19)###ld_m1", &m1, 1, 5)) {
                    loadoutSpec.mantleIds[1] = std::clamp(m1, -1, 19);
                    specChanged = true;
                }
            }
            ui->TextDisabled("Full armor/deco/Safi/pouch specs can also be pushed via MhwAllyApiV1.");
        }

        if (specChanged) {
            ally.inventory.SetLoadoutSpec(loadoutSpec);
        }
    }

    // ---- Combat Gates & Interaction Policy ----
    ui->SeparatorText("Combat Gates & Interaction Policy");
    bool hs  = ally.policy.enable_hitstop.load(std::memory_order_relaxed);
    bool dmg = g_engine_cfg.enable_online_dmg_auth.load(std::memory_order_relaxed);
    bool hb  = ally.policy.enable_hurtbox.load(std::memory_order_relaxed);
    bool hp  = ally.policy.keep_hp_full.load(std::memory_order_relaxed);
    bool rev = ally.policy.auto_revive.load(std::memory_order_relaxed);
    if (ui->Checkbox("Enable Authentic Ally Hitstop (0x142035720)", &hs)) {
        ally.policy.enable_hitstop.store(hs, std::memory_order_relaxed);
    }
    if (ui->Checkbox("Allow Local Damage in Online Solo Lobby (0x1402C48B0)", &dmg)) {
        g_engine_cfg.enable_online_dmg_auth.store(dmg, std::memory_order_relaxed);
    }
    if (ui->Checkbox("Enable Ally Hurtbox (Take Hits / Barrel Bombs)", &hb)) {
        ally.policy.enable_hurtbox.store(hb, std::memory_order_relaxed);
    }
    if (ui->Checkbox("Keep Ally HP Full (Prevent Carting)", &hp)) {
        ally.policy.keep_hp_full.store(hp, std::memory_order_relaxed);
    }
    if (ui->Checkbox("Auto-Revive Ally on Faint (3s Delay)", &rev)) {
        ally.policy.auto_revive.store(rev, std::memory_order_relaxed);
    }

    bool vpouch = ally.policy.use_virtual_pouch.load(std::memory_order_relaxed);
    if (ui->Checkbox("Independent Ally Virtual Pouch (Zero Host Cost)", &vpouch)) {
        ally.policy.use_virtual_pouch.store(vpouch, std::memory_order_relaxed);
    }
    ui->SameLine(0.0f, 8.0f * uiScale);
    ui->BeginDisabled(state != kStateActive);
    if (ui->SmallButton("Refill Pouch###refill_pouch")) {
        ally.identity.req_refill_pouch.store(true, std::memory_order_release);
    }
    ui->EndDisabled();

    bool autoSh = ally.policy.allow_auto_sheathe.load(std::memory_order_relaxed);
    if (ui->Checkbox("Allow Auto-Sheathe (Non-Mirror Modes)", &autoSh)) {
        ally.policy.allow_auto_sheathe.store(autoSh, std::memory_order_relaxed);
    }

    bool indAggro = ally.policy.enable_independent_aggro.load(std::memory_order_relaxed);
    if (ui->Checkbox("Independent Combat Aggro (Non-Mirror msg 0x16)", &indAggro)) {
        ally.policy.enable_independent_aggro.store(indAggro, std::memory_order_relaxed);
    }
    bool aimRay = ally.policy.enable_engine_aim_raycast.load(std::memory_order_relaxed);
    if (ui->Checkbox("Real Engine 3D Aim Raycast (sCollision)", &aimRay)) {
        ally.policy.enable_engine_aim_raycast.store(aimRay, std::memory_order_relaxed);
    }
    bool farcaster = ally.policy.enable_farcaster_warp.load(std::memory_order_relaxed);
    if (ui->Checkbox("Allow Ally Local Farcaster Camp Warp", &farcaster)) {
        ally.policy.enable_farcaster_warp.store(farcaster, std::memory_order_relaxed);
    }

    bool sceneInt = ally.policy.enable_scene_interact.load(std::memory_order_relaxed);
    if (ui->Checkbox("Enable Scene Interaction (Safe Whitelist)", &sceneInt)) {
        ally.policy.enable_scene_interact.store(sceneInt, std::memory_order_relaxed);
    }
    if (sceneInt) {
        std::uint32_t mask = ally.policy.interact_allow_mask.load(std::memory_order_relaxed);
        bool maskChanged = false;
        ui->Indent(18.0f * uiScale);
        maskChanged |= ui->CheckboxFlags("Gather###im_g", &mask, MHW_ALLY_INTERACT_MASK_GATHER);
        ui->SameLine(0.0f, 10.0f * uiScale);
        maskChanged |= ui->CheckboxFlags("Slinger###im_s", &mask, MHW_ALLY_INTERACT_MASK_SLINGER);
        ui->SameLine(0.0f, 10.0f * uiScale);
        maskChanged |= ui->CheckboxFlags("Carve###im_c", &mask, MHW_ALLY_INTERACT_MASK_CARVE);

        maskChanged |= ui->CheckboxFlags("Field Wingdrake###im_w", &mask, MHW_ALLY_INTERACT_MASK_WINGDRAKE);
        ui->SameLine(0.0f, 10.0f * uiScale);
        maskChanged |= ui->CheckboxFlags("Camp Wingdrake###im_cw", &mask, MHW_ALLY_INTERACT_MASK_CAMP_WINGDRAKE);
        ui->SameLine(0.0f, 10.0f * uiScale);
        maskChanged |= ui->CheckboxFlags("Wedge Beetle###im_wb", &mask, MHW_ALLY_INTERACT_MASK_WEDGE_BEETLE);
        ui->Unindent(18.0f * uiScale);
        if (maskChanged) {
            ally.policy.interact_allow_mask.store(mask, std::memory_order_relaxed);
        }
    }

    bool traceMisses = g_engine_cfg.trace_mp_misses.load(std::memory_order_relaxed);
    if (ui->Checkbox("Trace Blocked MainPlayer Gates (Log)", &traceMisses)) {
        if (traceMisses) {
            ResetMpMissTracer();
        }
        g_engine_cfg.trace_mp_misses.store(traceMisses, std::memory_order_relaxed);
    }

    // ---- Expanded Live Telemetry (Observation Snapshot + Atomics) ----
    ui->SeparatorText("Live Telemetry");
    const std::uint32_t tblFlags = kMhwOvlTableRowBg | kMhwOvlTableSizingStretchProp | kMhwOvlTableNoHostExtendX;
    if (ui->BeginTable("ally_telem", 2, tblFlags, MhwOvlVec2{0.0f, 0.0f})) {
        ui->TableSetupColumn("K", kMhwOvlTableColWidthFixed, 128.0f * uiScale);
        ui->TableSetupColumn("V", kMhwOvlTableColWidthStretch, 1.0f);

        char buf[192];

        ui->TableNextRow(0.0f);
        ui->TableNextColumn(); ui->TextDisabled("Unit / Ctrl");
        std::snprintf(buf, sizeof(buf), "uPlayer=%p  PlMaster=%p  Seq=%llu",
                      ally.identity.player.load(std::memory_order_relaxed),
                      ally.identity.ctrl.load(std::memory_order_relaxed),
                      static_cast<unsigned long long>(hasObs ? obs.frameSeq : 0ULL));
        ui->TableNextColumn(); ui->Text(buf);

        ui->TableNextRow(0.0f);
        ui->TableNextColumn(); ui->TextDisabled("Position / Stam");
        if (hasObs) {
            std::snprintf(buf, sizeof(buf), "(%.1f, %.1f, %.1f)  |  Stam %.0f / %.0f",
                          obs.self.pos[0], obs.self.pos[1], obs.self.pos[2],
                          obs.self.stamina, obs.self.runtimeMaxStamina);
        } else {
            std::snprintf(buf, sizeof(buf), "(%.1f, %.1f, %.1f)",
                          ally.telemetry.last_pos_x.load(std::memory_order_relaxed),
                          ally.telemetry.last_pos_y.load(std::memory_order_relaxed),
                          ally.telemetry.last_pos_z.load(std::memory_order_relaxed));
        }
        ui->TableNextColumn(); ui->Text(buf);

        ui->TableNextRow(0.0f);
        ui->TableNextColumn(); ui->TextDisabled("HP / Action");
        if (hasObs) {
            std::snprintf(buf, sizeof(buf), "%.0f / %.0f  |  Act=%d:%d (%.1f/%.1f)  |  Trans=%llu",
                          obs.self.hp, obs.self.maxHp,
                          obs.self.actionSet, obs.self.actionId,
                          obs.self.motionFrame, obs.self.motionFrameMax,
                          static_cast<unsigned long long>(ally.telemetry.trans_ticks.load(std::memory_order_relaxed)));
        } else {
            std::snprintf(buf, sizeof(buf), "%.0f / %.0f  |  Act=%d:%d  |  Trans=%llu",
                          ally.telemetry.last_hp.load(std::memory_order_relaxed),
                          ally.telemetry.last_max_hp.load(std::memory_order_relaxed),
                          ally.telemetry.last_action_set.load(std::memory_order_relaxed),
                          ally.telemetry.last_action_id.load(std::memory_order_relaxed),
                          static_cast<unsigned long long>(ally.telemetry.trans_ticks.load(std::memory_order_relaxed)));
        }
        ui->TableNextColumn(); ui->Text(buf);

        ui->TableNextRow(0.0f);
        ui->TableNextColumn(); ui->TextDisabled("Weapon / Gauge");
        if (hasObs) {
            const char* wpName = WeaponTypeName(obs.self.weaponType);
            const char* drawnStr = ((obs.self.flags & MHW_ALLY_SELF_FLAG_WEAPON_DRAWN) != 0U) ? "Drawn" : "Sheathed";
            if ((obs.self.flags & MHW_ALLY_SELF_FLAG_SHARPNESS_VALID) != 0U) {
                std::snprintf(buf, sizeof(buf), "%s (%s)  |  Sharp %d/%d (%s)",
                              wpName, drawnStr,
                              obs.self.sharpnessCur, obs.self.sharpnessMax,
                              SharpnessColorName(obs.self.sharpnessLevel));
            } else if ((obs.self.flags & MHW_ALLY_SELF_FLAG_RANGED_BOWGUN) != 0U) {
                std::snprintf(buf, sizeof(buf), "%s (%s)  |  Ammo=#%u  Mag=%d/%d  Res=%d  Sp=%u(%.0f/%d)",
                              wpName, drawnStr,
                              static_cast<unsigned>(obs.self.bowgunAmmoItemId),
                              obs.self.bowgunMagLoaded, obs.self.bowgunMagCapacity,
                              obs.self.bowgunPouchReserve,
                              static_cast<unsigned>(obs.self.bowgunSpecialActive),
                              obs.self.bowgunSpecialGauge, obs.self.bowgunSpecialStock);
            } else if ((obs.self.flags & MHW_ALLY_SELF_FLAG_RANGED_BOW) != 0U) {
                std::snprintf(buf, sizeof(buf), "Bow (%s)  |  CoatIdx=%d  Sel=#%u  Chg=%d/%d",
                              drawnStr,
                              obs.self.bowActiveCoatingIdx,
                              static_cast<unsigned>(obs.self.bowSelectedCoatingItemId),
                              obs.self.bowChargeLevel, obs.self.bowChargeMax);
            } else {
                std::snprintf(buf, sizeof(buf), "%s (%s)", wpName, drawnStr);
            }
        } else {
            std::snprintf(buf, sizeof(buf), "N/A");
        }
        ui->TableNextColumn(); ui->Text(buf);

        ui->TableNextRow(0.0f);
        ui->TableNextColumn(); ui->TextDisabled("Mantles");
        if (hasObs) {
            std::snprintf(buf, sizeof(buf), "Active=%d (%.1f/%.1fs)  |  Slots=[%d (CD %.0fs), %d (CD %.0fs)]",
                          obs.self.activeMantleId,
                          obs.self.activeMantleTimer,
                          obs.self.activeMantleMaxTimer,
                          obs.self.equippedMantleIds[0], obs.self.mantleCooldown[0],
                          obs.self.equippedMantleIds[1], obs.self.mantleCooldown[1]);
        } else {
            std::snprintf(buf, sizeof(buf), "N/A");
        }
        ui->TableNextColumn(); ui->Text(buf);

        ui->TableNextRow(0.0f);
        ui->TableNextColumn(); ui->TextDisabled("Combat / Sim");
        std::snprintf(buf, sizeof(buf), "Tgts=%u  Aggro=%llu  Ray=%llu  |  HS=%llu  DmgAuth=%llu",
                      static_cast<unsigned>(hasObs ? obs.self.combatTargetCount : 0U),
                      static_cast<unsigned long long>(ally.telemetry.independent_aggro_syncs.load(std::memory_order_relaxed)),
                      static_cast<unsigned long long>(ally.telemetry.aim_raycasts.load(std::memory_order_relaxed)),
                      static_cast<unsigned long long>(ally.telemetry.hitstop_triggers.load(std::memory_order_relaxed)),
                      static_cast<unsigned long long>(ally.telemetry.dmg_auth_allows.load(std::memory_order_relaxed)));
        ui->TableNextColumn(); ui->Text(buf);

        ui->TableNextRow(0.0f);
        ui->TableNextColumn(); ui->TextDisabled("Hits / Sync");
        const std::uint32_t slId  = ally.telemetry.last_slinger_id.load(std::memory_order_relaxed);
        const std::uint32_t slCnt = ally.telemetry.last_slinger_cnt.load(std::memory_order_relaxed);
        if (slId < 0x1EU && slCnt > 0U) {
            std::snprintf(buf, sizeof(buf), "F0=%u Aim=%u Hits=%llu(%d) | Slg=#%u x%u | E=%llu I=%llu Rev=%llu",
                          static_cast<unsigned>(ally.telemetry.last_flags_8938.load(std::memory_order_relaxed) & 1U),
                          static_cast<unsigned>((ally.telemetry.last_flags_893c.load(std::memory_order_relaxed) >> 3) & 1U),
                          static_cast<unsigned long long>(ally.telemetry.dmg_react_count.load(std::memory_order_relaxed)),
                          ally.telemetry.last_dmg_react_id.load(std::memory_order_relaxed),
                          static_cast<unsigned>(slId), static_cast<unsigned>(slCnt),
                          static_cast<unsigned long long>(ally.telemetry.emote_syncs.load(std::memory_order_relaxed)),
                          static_cast<unsigned long long>(ally.telemetry.item_syncs.load(std::memory_order_relaxed)),
                          static_cast<unsigned long long>(ally.telemetry.revive_count.load(std::memory_order_relaxed)));
        } else {
            std::snprintf(buf, sizeof(buf), "F0=%u Aim=%u Hits=%llu(%d) | Slg=Empty | E=%llu I=%llu Rev=%llu",
                          static_cast<unsigned>(ally.telemetry.last_flags_8938.load(std::memory_order_relaxed) & 1U),
                          static_cast<unsigned>((ally.telemetry.last_flags_893c.load(std::memory_order_relaxed) >> 3) & 1U),
                          static_cast<unsigned long long>(ally.telemetry.dmg_react_count.load(std::memory_order_relaxed)),
                          ally.telemetry.last_dmg_react_id.load(std::memory_order_relaxed),
                          static_cast<unsigned long long>(ally.telemetry.emote_syncs.load(std::memory_order_relaxed)),
                          static_cast<unsigned long long>(ally.telemetry.item_syncs.load(std::memory_order_relaxed)),
                          static_cast<unsigned long long>(ally.telemetry.revive_count.load(std::memory_order_relaxed)));
        }
        ui->TableNextColumn(); ui->Text(buf);

        ui->TableNextRow(0.0f);
        ui->TableNextColumn(); ui->TextDisabled("Pouch / v0.4");
        std::snprintf(buf, sizeof(buf), "Slots=%u Used=%llu Crafts=%llu WR=%llu Meals=%llu API=%llu ShSave=%llu",
                      static_cast<unsigned>(ally.inventory.pouch.SlotCount()),
                      static_cast<unsigned long long>(ally.inventory.pouch.ConsumeCount()),
                      static_cast<unsigned long long>(ally.telemetry.craft_syncs.load(std::memory_order_relaxed)),
                      static_cast<unsigned long long>(ally.telemetry.wide_range_heals.load(std::memory_order_relaxed)),
                      static_cast<unsigned long long>(ally.telemetry.meal_applies.load(std::memory_order_relaxed)),
                      static_cast<unsigned long long>(ally.telemetry.api_callbacks.load(std::memory_order_relaxed)),
                      static_cast<unsigned long long>(ally.telemetry.shadow_save_hits.load(std::memory_order_relaxed)));
        ui->TableNextColumn(); ui->Text(buf);

        ui->TableNextRow(0.0f);
        ui->TableNextColumn(); ui->TextDisabled("Interact");
        std::snprintf(buf, sizeof(buf), "%s | Pick=%llu Crv=%llu WD=%llu Camp=%llu Btl=%llu Far=%llu",
                      InteractKindName(ally.telemetry.last_interact_kind.load(std::memory_order_relaxed)),
                      static_cast<unsigned long long>(ally.telemetry.scene_pickups.load(std::memory_order_relaxed)),
                      static_cast<unsigned long long>(ally.telemetry.scene_carves.load(std::memory_order_relaxed)),
                      static_cast<unsigned long long>(ally.telemetry.scene_wingdrake_rides.load(std::memory_order_relaxed)),
                      static_cast<unsigned long long>(ally.telemetry.scene_camp_wingdrakes.load(std::memory_order_relaxed)),
                      static_cast<unsigned long long>(ally.telemetry.scene_wedge_beetles.load(std::memory_order_relaxed)),
                      static_cast<unsigned long long>(ally.telemetry.scene_farcaster_warps.load(std::memory_order_relaxed)));
        ui->TableNextColumn(); ui->Text(buf);

        ui->TableNextRow(0.0f);
        ui->TableNextColumn(); ui->TextDisabled("Nearest Monster");
        if (hasObs && obs.monsterCount > 0U) {
            const MhwAllyMonsterObs& m = obs.monsters[0];
            char tags[64] = "";
            std::size_t tagLen = 0U;
            auto appendTag = [&](const char* t) {
                const int n = std::snprintf(tags + tagLen, sizeof(tags) - tagLen, "%s", t);
                if (n > 0) {
                    const std::size_t un = static_cast<std::size_t>(n);
                    tagLen = (tagLen + un < sizeof(tags)) ? (tagLen + un) : (sizeof(tags) - 1U);
                }
            };
            if ((m.flags & MHW_ALLY_MONSTER_FLAG_DEAD) != 0U)      appendTag("[DEAD]");
            if ((m.flags & MHW_ALLY_MONSTER_FLAG_ENRAGED) != 0U)   appendTag("[ENRAGED]");
            if ((m.flags & MHW_ALLY_MONSTER_FLAG_DOWNED) != 0U)    appendTag("[DOWN]");
            if ((m.flags & MHW_ALLY_MONSTER_FLAG_STAGGERED) != 0U) appendTag("[STAG]");
            if ((m.flags & MHW_ALLY_MONSTER_FLAG_FLYING) != 0U)    appendTag("[FLY]");
            if ((m.flags & MHW_ALLY_MONSTER_FLAG_MOUNTED) != 0U)   appendTag("[MOUNT]");
            std::snprintf(buf, sizeof(buf), "em%03d  HP %.0f/%.0f  %.1fm  %s  (total=%u)",
                          m.monsterId,
                          m.hp, m.maxHp,
                          m.distanceToAlly * 0.01f,
                          tags[0] ? tags : "[NORMAL]",
                          static_cast<unsigned>(obs.monsterCount));
        } else {
            std::snprintf(buf, sizeof(buf), "None nearby");
        }
        ui->TableNextColumn(); ui->Text(buf);

        ui->TableNextRow(0.0f);
        ui->TableNextColumn(); ui->TextDisabled("mVPad / Gates");
        std::snprintf(buf, sizeof(buf), "Bits=0x%012llX  L=(%.2f, %.2f)  Mash=%llu  Misses=%llu",
                      static_cast<unsigned long long>(ally.telemetry.last_vpad_bits.load(std::memory_order_relaxed)),
                      ally.telemetry.last_vpad_lx.load(std::memory_order_relaxed),
                      ally.telemetry.last_vpad_ly.load(std::memory_order_relaxed),
                      static_cast<unsigned long long>(ally.telemetry.mash_pulses.load(std::memory_order_relaxed)),
                      static_cast<unsigned long long>(g_engine_telemetry.mp_trace_hits.load(std::memory_order_relaxed)));
        ui->TableNextColumn(); ui->Text(buf);

        ui->EndTable();
    }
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
