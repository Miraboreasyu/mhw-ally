#include "mhw_ally/presentation/overlay_ui_internal.h"

#include "mhw_ally/core/ally_state.h"
#include "mhw_ally/gameplay/ally_interact.h"
#include "mhw_ally/presentation/ally_presentation.h"
#include "mhw_ally/presentation/ally_subdisplay.h"
#include "mhw_overlay_api.h"

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <cstdint>
#include <cstdio>

namespace mhw_ally {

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
        case kInteractStageGimmick:                 return "Stage Gimmick";
        default:                                    return "None";
    }
}

void DrawSubDisplayPanel(const MhwOverlayUiApi* ui, float uiScale) {
    if (!ui->CollapsingHeader("Independent SubDisplay Window (2P Second View / Dual-Pass)###sec_subdisplay",
                              kMhwOvlTreeNodeDefaultOpen)) {
        return;
    }

    const SubDisplayDiagnostics diag = GetSubDisplayDiagnostics();
    int modeIdx = static_cast<int>(diag.requested_mode);
    static const char* const kSubModes[3] = {
        "Off (Primary Game Window Only)",
        "Windowed (1-Monitor Floating / Free Resize)",
        "Monitor 2 Borderless Fullscreen"
    };
    ui->SetNextItemWidth(320.0f * uiScale);
    if (ui->Combo("Display Mode###subd_mode", &modeIdx, kSubModes, 3)) {
        SetSubDisplayMode(static_cast<SubDisplayMode>(modeIdx));
    }

    ui->SameLine(0.0f, 8.0f * uiScale);
    if (diag.view_active && diag.swapchain_ready) {
        ui->StatusPill("SUBDISPLAY LIVE",
                       MHW_OVL_COL32(26, 76, 48, 220),
                       MHW_OVL_COL32(86, 216, 134, 255),
                       MHW_OVL_COL32(198, 250, 216, 255));
    } else if (diag.requested_mode != SubDisplayMode::kOff) {
        ui->StatusPill("WAITING ALLY CAM",
                       MHW_OVL_COL32(84, 66, 24, 220),
                       MHW_OVL_COL32(236, 186, 68, 255),
                       MHW_OVL_COL32(252, 228, 152, 255));
    } else {
        ui->StatusPill("OFF",
                       MHW_OVL_COL32(48, 52, 62, 220),
                       MHW_OVL_COL32(130, 140, 158, 255),
                       MHW_OVL_COL32(215, 222, 232, 255));
    }

    int targetSlot = static_cast<int>(GetSubDisplayTargetSlot());
    static const char* const kTargetSlots[4] = {
        "Auto (First Active Non-Primary)",
        "Slot 1",
        "Slot 2",
        "Slot 3"
    };
    ui->SetNextItemWidth(240.0f * uiScale);
    if (ui->Combo("SubDisplay Camera###subd_slot", &targetSlot, kTargetSlots, 4)) {
        SetSubDisplayTargetSlot(static_cast<std::uint32_t>(targetSlot));
    }

    const bool canResizeWindow = (diag.requested_mode != SubDisplayMode::kMonitor2Borderless) ||
                                 diag.monitor2_fallback_windowed;
    ui->BeginDisabled(!canResizeWindow);
    if (ui->SmallButton("960x540###subd_540")) {
        RequestSubDisplayWindowSize(960U, 540U);
    }
    ui->SameLine(0.0f, 6.0f * uiScale);
    if (ui->SmallButton("1280x720###subd_720")) {
        RequestSubDisplayWindowSize(1280U, 720U);
    }
    ui->SameLine(0.0f, 6.0f * uiScale);
    if (ui->SmallButton("1600x900###subd_900")) {
        RequestSubDisplayWindowSize(1600U, 900U);
    }
    ui->SameLine(0.0f, 6.0f * uiScale);
    if (ui->SmallButton("1920x1080###subd_1080")) {
        RequestSubDisplayWindowSize(1920U, 1080U);
    }
    ui->EndDisabled();
    ui->SameLine(0.0f, 10.0f * uiScale);
    if (ui->SmallButton("Detect Monitors###subd_mon")) {
        RefreshSubDisplayMonitors();
    }

    bool topmost = diag.always_on_top;
    if (ui->Checkbox("Always on Top (1-Monitor Overlay)###subd_top", &topmost)) {
        SetSubDisplayAlwaysOnTop(topmost);
    }
    ui->SameLine(0.0f, 12.0f * uiScale);
    bool dedicatedCtx = diag.dedicated_view_ctx;
    if (ui->Checkbox("Dedicated ViewCtx (No TAA Ghosting)###subd_vctx", &dedicatedCtx)) {
        SetSubDisplayDedicatedViewCtx(dedicatedCtx);
    }

    bool skipFilters = diag.skip_filters;
    if (ui->Checkbox("Skip Post-Filters on SubDisplay (DoF / RadialBlur / Fade)###subd_skipf", &skipFilters)) {
        SetSubDisplaySkipFilters(skipFilters);
    }

    if (diag.monitor2_fallback_windowed) {
        ui->TextColored(MHW_OVL_COL32(252, 204, 102, 255),
                        "Only 1 monitor detected: auto-fallback to Topmost Windowed so primary screen is not blocked.");
    }

    char infoBuf[220];
    std::snprintf(infoBuf, sizeof(infoBuf),
                  "Monitors=%u  |  Client=%ux%u  Target=%ux%u  Internal=%ux%u (DynScale=%.2f)  |  %s %s (fmt=%u)",
                  diag.monitor_count,
                  diag.win_client_w, diag.win_client_h,
                  diag.target_w, diag.target_h,
                  diag.internal_w, diag.internal_h,
                  diag.dyn_res_scale,
                  diag.is_dx12 ? "DX12" : "DX11",
                  diag.is_hdr ? "HDR" : "SDR",
                  diag.dxgi_format);
    ui->TextDisabled(infoBuf);

    std::snprintf(infoBuf, sizeof(infoBuf),
                  "Primary=Slot %u  SubView=Slot %u (cam=0x%llX)  |  Resolved=%u  Presented=%u",
                  diag.primary_slot,
                  diag.secondary_slot,
                  static_cast<unsigned long long>(diag.secondary_cam),
                  diag.resolved_frames,
                  diag.presented_frames);
    ui->Text(infoBuf);
}

void DrawLegacyViewportLabPanel(const MhwOverlayUiApi* ui, float uiScale) {
    if (!ui->CollapsingHeader("Experimental Same-Buffer Viewport Lab (sCamera::cViewport[8])###sec_legacy_vp",
                              kMhwOvlTreeNodeNone)) {
        return;
    }

    const LegacyViewportDiagnostics diag = GetLegacyViewportDiagnostics();
    int modeIdx = static_cast<int>(diag.requested_mode);
    static const char* const kVpModes[5] = {
        "Off (Single Viewport[0])",
        "PiP Bottom-Right (VP[0]=Full + VP[3]=Custom)",
        "PiP Top-Right (VP[0]=Full + VP[3]=Custom)",
        "Native Split Left / Right (VP[0]=Mode4 + VP[3]=Mode5)",
        "Native Split Top / Bottom (VP[0]=Mode2 + VP[3]=Mode3)"
    };
    ui->SetNextItemWidth(340.0f * uiScale);
    if (ui->Combo("Viewport Layout###lvp_mode", &modeIdx, kVpModes, 5)) {
        SetLegacyViewportMode(static_cast<LegacyViewportMode>(modeIdx));
    }

    ui->SameLine(0.0f, 8.0f * uiScale);
    if (diag.applied) {
        ui->StatusPill("VP[3] LIVE",
                       MHW_OVL_COL32(26, 76, 48, 220),
                       MHW_OVL_COL32(86, 216, 134, 255),
                       MHW_OVL_COL32(198, 250, 216, 255));
    } else if (diag.requested_mode != LegacyViewportMode::kOff) {
        ui->StatusPill("WAITING ALLY CAM",
                       MHW_OVL_COL32(84, 66, 24, 220),
                       MHW_OVL_COL32(236, 186, 68, 255),
                       MHW_OVL_COL32(252, 228, 152, 255));
    } else {
        ui->StatusPill("OFF",
                       MHW_OVL_COL32(48, 52, 62, 220),
                       MHW_OVL_COL32(130, 140, 158, 255),
                       MHW_OVL_COL32(215, 222, 232, 255));
    }

    int targetSlot = static_cast<int>(GetLegacyViewportTargetSlot());
    static const char* const kTargetSlots[4] = {
        "Auto (First Active Non-Primary)",
        "Slot 1",
        "Slot 2",
        "Slot 3"
    };
    ui->SetNextItemWidth(240.0f * uiScale);
    if (ui->Combo("VP[3] Camera Owner###lvp_slot", &targetSlot, kTargetSlots, 4)) {
        SetLegacyViewportTargetSlot(static_cast<std::uint32_t>(targetSlot));
    }

    const bool isPip = (diag.requested_mode == LegacyViewportMode::kPipBottomRight ||
                        diag.requested_mode == LegacyViewportMode::kPipTopRight);
    if (isPip) {
        float pipScale = GetLegacyViewportPipScale();
        ui->SetNextItemWidth(180.0f * uiScale);
        if (ui->SliderFloat("PiP Size Ratio###lvp_scale", &pipScale, 0.20f, 0.55f, "%.2f")) {
            SetLegacyViewportPipScale(pipScale);
        }
    }

    bool skipFilters = diag.skip_filters;
    if (ui->Checkbox("Skip Post-Filters on VP[3] (DoF / RadialBlur / Fade)###lvp_skipf", &skipFilters)) {
        SetLegacyViewportSkipFilters(skipFilters);
    }

    char infoBuf[192];
    std::snprintf(infoBuf, sizeof(infoBuf),
                  "Canvas=[%d,%d..%d,%d]  sCamera::draw PassMask=0x%X  VP[3] Draws=%u",
                  diag.screen_rect[0], diag.screen_rect[1], diag.screen_rect[2], diag.screen_rect[3],
                  diag.observed_pass_mask, diag.vp3_draw_frames);
    ui->TextDisabled(infoBuf);

    if (diag.applied) {
        std::snprintf(infoBuf, sizeof(infoBuf),
                      "VP[0] Slot %u (cam=0x%llX) Rect=[%d,%d..%d,%d] Pass=%u",
                      diag.primary_slot,
                      static_cast<unsigned long long>(diag.primary_cam),
                      diag.vp0_rect[0], diag.vp0_rect[1], diag.vp0_rect[2], diag.vp0_rect[3],
                      static_cast<unsigned>(diag.vp0_pass));
        ui->Text(infoBuf);

        std::snprintf(infoBuf, sizeof(infoBuf),
                      "VP[3] Slot %u (cam=0x%llX) Rect=[%d,%d..%d,%d] Pass=%u",
                      diag.secondary_slot,
                      static_cast<unsigned long long>(diag.secondary_cam),
                      diag.vp3_rect[0], diag.vp3_rect[1], diag.vp3_rect[2], diag.vp3_rect[3],
                      static_cast<unsigned>(diag.vp3_pass));
        ui->Text(infoBuf);
    }
}

void DrawControlProfilePanel(const MhwOverlayUiApi* ui, float uiScale, LocalPlayerContext& ally) {
    // ---- Independent Control Profile (Shadow Save) ----
    if (!ui->CollapsingHeader("Independent Control Profile (Shadow Save)###sec_ctrl", kMhwOvlTreeNodeNone)) {
        return;
    }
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

void DrawMealAndLoadoutPanel(const MhwOverlayUiApi* ui, float uiScale, LocalPlayerContext& ally,
                             std::int32_t state, MhwAllyLoadoutSpec& loadoutSpec) {
    // ---- Canteen Meal & Independent Loadout ----
    if (!ui->CollapsingHeader("Canteen Meal & Loadout###sec_loadout", kMhwOvlTreeNodeNone)) {
        return;
    }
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
    if (ui->Checkbox("Re-apply Meal on Revive###meal_rev", &reapplyRev)) {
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

void DrawCombatAndInteractPanel(const MhwOverlayUiApi* ui, float uiScale, LocalPlayerContext& ally,
                                std::int32_t state) {
    // ---- Combat Gates & Interaction Policy ----
    ui->SeparatorText("Combat Gates & Interaction Policy");
    bool hs  = ally.policy.enable_hitstop.load(std::memory_order_relaxed);
    bool dmg = g_engine_cfg.enable_online_dmg_auth.load(std::memory_order_relaxed);
    bool hb  = ally.policy.enable_hurtbox.load(std::memory_order_relaxed);
    bool hp  = ally.policy.keep_hp_full.load(std::memory_order_relaxed);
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

    bool vpouch = ally.policy.use_virtual_pouch.load(std::memory_order_relaxed);
    if (ui->Checkbox("Consume Ally Pouch Items (Uncheck = Infinite Use)", &vpouch)) {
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

    bool aimRay = ally.policy.enable_engine_aim_raycast.load(std::memory_order_relaxed);
    if (ui->Checkbox("Real Engine 3D Aim Raycast (sCollision)", &aimRay)) {
        ally.policy.enable_engine_aim_raycast.store(aimRay, std::memory_order_relaxed);
    }
    bool farcaster = ally.policy.enable_farcaster_warp.load(std::memory_order_relaxed);
    if (ui->Checkbox("Allow Ally Local Farcaster Camp Warp", &farcaster)) {
        ally.policy.enable_farcaster_warp.store(farcaster, std::memory_order_relaxed);
    }

    bool sceneInt = ally.policy.enable_scene_interact.load(std::memory_order_relaxed);
    if (ui->Checkbox("Enable Scene Interaction", &sceneInt)) {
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
        maskChanged |= ui->CheckboxFlags("Stage Gimmicks / Siege###im_gm", &mask, kInteractMaskStageGimmick);
        ui->Unindent(18.0f * uiScale);
        if (maskChanged) {
            ally.policy.interact_allow_mask.store(mask, std::memory_order_relaxed);
        }
    }
}

void DrawLiveTelemetryPanel(const MhwOverlayUiApi* ui, float uiScale, LocalPlayerContext& ally,
                            const MhwAllyObservation& obs, bool hasObs) {
    // ---- Expanded Live Telemetry (Observation Snapshot + Atomics) ----
    ui->SeparatorText("Live Telemetry");
    const std::uint32_t tblFlags = kMhwOvlTableRowBg | kMhwOvlTableSizingStretchProp | kMhwOvlTableNoHostExtendX;
    if (!ui->BeginTable("ally_telem", 2, tblFlags, MhwOvlVec2{0.0f, 0.0f})) {
        return;
    }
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
    std::snprintf(buf, sizeof(buf), "Tgts=%u  Combat msgs=%llu  Ray=%llu  |  HS=%llu  DmgAuth=%llu",
                  static_cast<unsigned>(hasObs ? obs.self.combatTargetCount : 0U),
                  static_cast<unsigned long long>(ally.telemetry.combat_states_received.load(std::memory_order_relaxed)),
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
    ui->TableNextColumn(); ui->TextDisabled("mVPad");
    std::snprintf(buf, sizeof(buf), "Bits=0x%012llX  L=(%.2f, %.2f)  Mash=%llu",
                  static_cast<unsigned long long>(ally.telemetry.last_vpad_bits.load(std::memory_order_relaxed)),
                  ally.telemetry.last_vpad_lx.load(std::memory_order_relaxed),
                  ally.telemetry.last_vpad_ly.load(std::memory_order_relaxed),
                  static_cast<unsigned long long>(ally.telemetry.mash_pulses.load(std::memory_order_relaxed)));
    ui->TableNextColumn(); ui->Text(buf);

    ui->EndTable();
}

} // namespace mhw_ally
