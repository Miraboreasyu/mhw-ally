# mhw_ally (v0.4.1 — Independent AI / Replay / Pure-C11 ABI v1)

Offline AI Support Hunter, Input Recorder/Replayer, and Independent Player-Equivalent `uPlayer` runtime for Monster Hunter: World Iceborne 15.23 (Steam Build 421810 / 15539686).

## Architecture Highlights

- **Zero host input latency**: Never hooks `sMhPad`, `sMhKeyboard`, or host `uPlayer[0]`'s `cHumanControllerPlMaster` vtable.
- **Per-instance cloned `cHumanControllerPlMaster` vtable**: Replaces `preMove`, `postMove`, `endFrame`, `onActionStart`, `onActionEnd`, and `dtor` solely on `uPlayer[1]`'s controller instance, feeding `uPlayer[1]`'s private `cVirtualPad (mVPad)` into `cPlayerCommandController::update` with `PlMaster` transition filter `0x141196260` registered on `ctrl + 0xC68`.
- **Context + sink host isolation**: **80** pointer- and return-address-filtered hooks (`180` `kAllyNullHmCtrlRetRvas`, `127` `kAllyDenyIsMainRetRvas`, `17` `kAllyExternalAllowIsMainRetRvas`, `7` `kAllyCtrlSaveRetRvas`) isolate host `sUserData`, `sMhGUI`, `sMhCamera`, `sChat`, `sQuest`, `sTime`, `sMhNetwork`, `sMhPad` input masks, and controller rumble.
- **Hardened lifecycle & teardown**: `ScopedSuspendOtherThreads` RIP-checked code patching, `DetourActiveGuard` drain on uninstall, Loader-Lock-safe `DllMain`, exported `MhwAlly_Shutdown()` (draining external C11 callbacks before hook teardown), and 8-slot `pending_dtors` tracking.

## Feature Summary

### Stage 1 — Combat, Skills, Status & Survival Parity
- Authentic melee hitstop (`0x142035720`) without host rumble, local damage authority in solo online sessions (`0x1402C48B0`), and online shell packet suppression (`0x141CC9870`).
- Armor skill & mantle parity: Frostcraft, Fatalis Legend 4pc (200 HP / 200 Stamina), Elemental Mantles (`0x121881EU`), Assassin's Hood (`0x13`), Boosters, Hunting Horn Echo Bubbles, Safi/Dragonvein heal ticks, Snowman/Mud/Web recovery, and camera-free `specialFlag(0x11B)`.
- Bidirectional Wide-Range / Lifepowder / Dust of Life fan-out (`0x14119F9D0`), mount stamina drain, Bowgun Evade Reload, auto-sheathe, OOB void-fall recovery, and pure-local `ResetAllyStateSafe`.

### Stage 2 — Virtual Pouch, Crafting, 3D Aim Raycast & Ranged Parity
- **Per-ally `AllyVirtualPouch` & Independent Crafting (`rItemMake`)**: Intercepts `getPouchCountInner` (`0x141896EC0`), `modifyItemPouch` (`0x1418951E0`), consumables (`0x141F7BEE0`), pouch-backed Slinger Pods, Bow coatings (`uWp11::move` & `uWp11::lateMove`), and Bowgun ammo (`uWpBowgun::move`) with zero host `sUserData` cost. Supports standalone crafting (`CraftByRecipe` / `CraftByResultItem`) directly against `rItemMake` (`0x145012008`) and optional custom spawn pouch overrides.
- **Real Engine 3D Aim Raycast (`uPlayer + 0x12700`)**: Drives the embedded camera-free `AimRayUpdate` (`0x141320960`) against `sCollision::Instance` (`0x1451C4C50`) and `sMhUnit` list `0x22`, adds enemy/gimmick hurtbox raycast clamping (`UnitGroup 0x22` / `cpObjCollision` including Training Area `em062` wagon), assigns `0x7DF0`/`0x13600` via refcounted `cUnitRef` (`0x142229160`), and keeps `0x7D70..0x7DA0` synced cleanly for Clutch Claw targeting (`0x141F62510`).
- **Non-Mirror Bowgun & Bow Parity**: Pre-move Bowgun ammo index synchronization (`+0x27DC` & `+0x27C8` without clobbering latched `+0x27D0`/`+0x27D4`), special ammo toggle (`0x14214EC40`), and Bow selected coating item ID (`+0x23CC` via `0x141980190`) + optional direct-apply (`+0x23C8`).
- **Independent Combat Aggro (`msg 0x16`)**: Host `msg 0x16` mirroring is restricted strictly to Mirror mode; non-mirror modes evaluate `uEnemy::mCombatManager` (`+0x12298`) per large monster to drive Ally's combat state independently, paired with `0x141BB4B60` online packet suppression.

### Stage 2.5 — Safe Scene Interactions & Explicit Interact Policy
- **Supported (Safe & Host-Isolated)**:
  - Gathering points, slinger stones/pods (with `265 cm` XZ / `200 cm` Y trigger range matching `200 cm + 50 cm` collision spheres, independent `gm+0x8E8` finite-quota respawn for Training Area `st504` & field nodes, ring-buffer snapshot, and private xorshift64* lottery PRNG), monster & severed-tail carving, and field Wingdrakes (`0x141CC6980`).
  - **Camp Transport Wingdrake (`uGm063` / `uGm063_200`)**: Direct read-only `ActBtnMsg3` Slot-2 dispatch with `0x140EF6FB0` per-ally `gm+0xD10` intro-flight isolation and Yokuryu fade/HUD deny gates.
  - **Wedge Beetles (`8D8 = 0x24`)**: Direct Slot-2 dispatch synced with P0.2 aim target `0x7DF0` (or L2 aim-cone fallback).
  - **Farcaster / EZ Farcaster (`0x40` / `0xC8`)**: `0x1417A8040` detour performs local camp lookup (`sCampList` `0x14500DF10`) and dispatches `msg 0x48` to Ally, eliminating Host screen-fade softlocks.
- **Excluded (Unsafe for Host Isolation)**: Ballista / Roaming Ballista (`uGmBattery`), Cannons / Dragonrazer (`uGm066`/`067`), and Big Stage Levers / Dragonator / Arena Gates (`uGmPlLever` / `uGm058` / `uGm064` / `uGm006`).
- **Explicit Interact Policy**: Both persistent config (`interact_allow_mask`) and per-frame `AllyFrameInput` / `MhwAllyFrameInput` (`Default`, `SuppressAll`, `AllowMask`, `PreferKind`).

### Stage 3 (v0.4.1) — Control Profile Isolation, `.mha` v2 Replay, Canteen/Loadout & Pure-C11 ABI v1
- **Sparse 4 KB Shadow Save Control Profile & Gesture/Pose Isolation**: `0x141B8DBB0` (`sUserData::getSave`) + 7-entry `kAllyCtrlSaveRetRvas` allowlist isolate Directional Type 1/2, Dash, Aim Hold/Toggle, Auto-Sheathe, Action-Start Facing, and Slinger options in non-mirror modes without mutating Host's save. Gesture (`0x141932C80`) and Pose (`0x141932FF0`) evaluation hooks bypass Host `sMhPad+0xE68/+0xE88` input masks so Ally emotes/poses execute cleanly even while Host menus or overlay are open.
- **Virtual Camera Basis (`cam_rel == 1`)**: `0x14122EF00` (`CmdCtrlCalcStickDir`) hook computes quantized camera-relative movement directly from `virtualCamYaw` without touching Host `sMhCamera`.
- **`.mha` v2 Input Recorder & FPS-Agnostic Replayer (`kModeReplay = 3`, v1 compatible)**: Records Host inputs, real `sMhCamera` yaw/pitch, OTS camera-ray origin offset (`mainPl+0x13620 - mainPl->mPos`), true world aim target, and latched item/gesture (`subFlag` preserved)/craft requests into `.mha` clips under `nativePC\plugins\mhw_ally\recordings\`. Defaults `alignStartPos = true`, flushes pending tail one-shots on stop, resets Ally's stale gesture/item/button/command/charge latches and interact quotas cleanly at replay start, and replays FPS-agnostically with crisp release-preserving button handling and FIFO one-shot draining.
- **Synchronous Skill Rebuild, Canteen Meal Buffs & Independent Loadout Builder**: Synchronously rebuilds `cpPlSkillController` (`0x1413A0120` + `0x1419A7450` + `0x1412F82B0`) during `UpgradeAllyToPlMaster` before applying meals/Fatalis 4pc so Focus and all armor/decoration skills are live on frame 0; non-stacking `cPlKitchenEffect` (`InheritHost` / `Custom` / `None`, Felyne Moxie `+0x7C6`, live & auto-revive reapply) plus `nPl::cPlayerCreateInfo` (`0x270` B) spawn builder (`CloneHost`, read-only `HostMySet`, or `CustomFields` + custom virtual pouch).
- **Pure-C11 ABI v1 (`include/mhw_ally_api.h`)**: Exported via `MhwAlly_GetApi(1U)` returning `const MhwAllyApiV1*` (zero C++ types, zero `<windows.h>` requirement, `structSize`-versioned PODs, `SRWLOCK`-drained `SetInputCallback`, and SEH-captured thread-safe `MhwAllyObservation` covering Ally + up to 8 nearby Monsters).

## Module Layout (Strictly Acyclic)

```
Layer 6:  src/dllmain.cpp
Layer 5:  src/game_hooks.{h,cpp}  |  src/overlay_ui.{h,cpp}  |  src/ally_api.{h,cpp}
Layer 4:  src/ally_lifecycle.{h,cpp}
Layer 3:  src/ally_sim.{h,cpp}
Layer 2b: src/ally_interact.{h,cpp}  (-> ally_pouch.h, ally_input.h)
Layer 2a: src/ally_pouch.{h,cpp}  |  src/ally_input.{h,cpp}
Layer 1:  src/ally_state.{h,cpp}
Layer 0:  include/mhw_ally_api.h  |  src/engine_1523.h  |  src/caller_tables.h  |  src/hook_engine.{h,cpp}  |  src/log.{h,cpp}
```

See `docs/PLAYER_EQUIVALENCE_PLAN.md` for full verified RVA tables, safety classifications, and architecture details.

## External Plugin Quickstart (`include/mhw_ally_api.h`)

External AI or TAS DLLs include `include/mhw_ally_api.h` (pure C11 or C++17) and acquire the live runtime table via `MhwAlly_TryAcquire()` (or `GetProcAddress(GetModuleHandleW(L"mhw_ally.dll"), "MhwAlly_GetApi")`):

```c
#define MHW_ALLY_STANDALONE_LOADER
#include "mhw_ally_api.h"

static void MHW_ALLY_CALL MyPolicy(
    const MhwAllyObservation* obs,
    MhwAllyFrameInput* outIn,
    void* userData)
{
    (void)userData;
    MhwAlly_InitFrameInput(outIn);
    if (!obs->valid) return;
    /* Inspect obs->self / obs->monsters[0..obs->monsterCount-1] and populate outIn */
}
```

Before unloading an external plugin DLL, call `api->SetInputCallback(NULL, NULL)` — `mhw_ally.dll` drains all in-flight callbacks under an exclusive `SRWLOCK` before returning.

## Build & Verify

Build with native MSVC (`/std:c++17 /W4 /WX`):
```bat
build.bat
```
Build and deploy `mhw_ally.dll` to the game's `nativePC\plugins` directory (close the game first; optionally set `MHW_GAME_DIR`):
```bat
build.bat --deploy
```
Verify all 80 hook prologues, engine call targets, and return-RVA tables (`180` NullHmCtrl, `127` DenyIsMain, `17` ExternalAllowIsMain, `7` CtrlSave) against an unpacked 15.23 `.text` dump (optionally set `MHW_TEXT_BIN`):
```powershell
python tests\verify_prologues.py
```
