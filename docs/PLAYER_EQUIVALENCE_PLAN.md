# `mhw_ally` Player-Equivalence Design & Roadmap (MHW:I 15.23, v0.4.1)

## 1. Core Goal & Architectural Invariants

The objective of `mhw_ally` is to spawn and drive full player-equivalent `uPlayer` + `cHumanControllerPlMaster` entities in Monster Hunter: World Iceborne 15.23 (Steam Build 421810 / 15539686) that execute **any** input stream faithfully — live host mirroring, scripted movement, FPS-agnostic `.mha` recordings, or external autonomous AI / TAS policies via the Pure-C11 ABI v1 — with parity across melee/ranged combat, armor skills, canteen meals, custom loadouts, statuses, mantles, mounting, item/ammo consumption, crafting, scene interactions, and stage transitions.

Non-negotiable invariants:
1. **Zero host (`uPlayer[0]`) input latency**: Never hook `sMhPad` (`0x1451C4558`), `sMhKeyboard` (`0x1451C53B0` / `0x1451C53F0`), or host's `PlMaster` vtable.
2. **Zero host singleton pollution**: Ally actions must never mutate or corrupt host's `sUserData` pouches/options/loadouts, `sMhGUI` HUD/prompts/toasts, `sMhCamera`, `sChat`, `sQuest` counters, `sTime` global effects, `sMhNetwork` online broadcasts, or controller rumble.
3. **Strict acyclic module layering**: High cohesion and low coupling across clean domain boundaries, compiled cleanly under native MSVC `/std:c++17 /W4 /WX` (and pure C11 `/TC /std:c11 /W4 /WX` for `include/mhw_ally_api.h`).

---

## 2. Engine Isolation Architecture (v0.4.1 — 80 Hooks)

### 2.1 Context + Sink Isolation Model (v0.3.2 Base + v0.4.0 Extensions)
- **Context gate (`0x141B42DA0` `sPlayer::isMainPlayer`)**: Runs inside TLS `AllyExecContextScope`; allows local simulation for Ally while blocking **127** `kAllyDenyIsMainRetRvas` (camera, HUD, fade, rumble, tutorials, chat, quest counters) and whitelisting **17** `kAllyExternalAllowIsMainRetRvas` for callbacks executing outside `AllyExecContextScope`.
- **Controller gate (`0x1419A5610` `uPlayer::getHmControllerIfMainPlayer`)**: Blocks **180** `kAllyNullHmCtrlRetRvas` where camera/GUI/global controllers would dereference unattached Ally camera members or mutate Host UI.
- **Global sink guards**: Intercepts `sMhPad` input masks (`0x1B16F80U`) & rumble (`0x1B16EE0U`), `sMhGUI` notifications/popups/toasts, screen blur, `sChat` shouts/messages, `sQuest` stats, save tutorials, online network sends, and `sPlayer::setAreaSlot` whenever executing in Ally context; Gesture (`0x1932C80U`) and Pose (`0x1932FF0U`) evaluation hooks isolate Ally from Host `sMhPad+0xE68/+0xE88` menu/overlay blocks.
- **Hardened lifecycle & teardown**: `ScopedSuspendOtherThreads` RIP-checked code patching, `DetourActiveGuard` drain before arena release, Loader-Lock-safe `DllMain`, exported `MhwAlly_Shutdown()` (draining external C11 callbacks before hook teardown), and 8-slot `pending_dtors`.

### 2.2 Stage 1 & Stage 2 Foundation (v0.2.6 – v0.3.2)
- `PlSlave` 4-callback UAF cleanup (`0x140269E00`), `ctrl+0xC68` transition filter (`0x141196260`), pure-local `ResetAllyStateSafe`, Fatalis Legend 4pc (`0xDEU`) 200/200 stats, camera-free `specialFlag(0x11B)`, Elemental Mantles (`0x121881EU`), Assassin's Hood (`0x13`), bidirectional Wide-Range / Powder fan-out (`0x14119F9D0`), mount stamina, Bowgun Evade Reload, auto-sheathe, and OOB recovery.
- Per-unit `AllyVirtualPouch` hooking `getPouchCountInner` (`0x141896EC0`), `modifyItemPouch` (`0x1418951E0`, vanilla remainder/maxStack/infinite/`outStatus` semantics), consumables (`0x141F7BEE0`), `uWp11::move` (`0x142144210`), `uWp11::lateMove` (`0x142144EC0`), and `uWpBowgun::move` (`0x14214DFA0`).
- Peripheral-isolated `cPlayerCommandController::update` (`0x85` / `0x8E` / `0x91` / R-stick), sustained `mVPad`-driven mash-out/gacha, and pure-local non-mirror `ToggleAim` / `ToggleSprint`.

---

## 3. v0.4.0 Independent AI / Replay / ABI Capabilities (P0 + P1 + P2.1)

### 3.1 P0.1 — Independent Crafting (`rItemMake` + `AllyVirtualPouch`, 0 new hooks)
- Queries `rItemMake` (`kRvaGlobalRItemMake = 0x5012008U`, `kRvaFnItemMakeGetEntry = 0x18973E0U`, `kRvaFnItemMakeGetCount = 0x1897400U`; `cItemMake` `+0x0C` `ing1`, `+0x10` `ing2`, `+0x14` `resultId`, `+0x20` `qtyPerCraft`).
- `AllyVirtualPouch::CraftByRecipe(recipeIdx, count)` and `CraftByResultItem(resultItemId, count)` execute under `lock_` with exact vanilla rules (`0x141898220`): skip deduction on infinite ingredients (`0x1897FE0U`), require `>= 2` when `ing1 == ing2`, clamp output to `ItemGetMaxStack` (`0x18974D0U`, fallback `99`), support `count < 0` = Craft All, and touch zero Host `sUserData` / `sMhGUI` / `sChat`.

### 3.2 P0.2 — Real Engine 3D Aim Raycast & Hurtbox Convergence (`uPlayer + 0x12700`, 0 new hooks)
- Runs `UpdateAllySlingerAimFlags` prior to `SynthesizeAllyAimFromInput` (eliminating 1-frame aim-flag lag) and drives `uPlayer`'s embedded camera-free aim raycaster (`+0x12700`, callback count `0` on Ally) via `kRvaFnAimRaySetPrimary` (`0x1320760U`), `kRvaFnAimRaySetSecondary` (`0x1320780U`), `kRvaFnAimRaySetTargetHint` (`0x13207A0U`), and `kRvaFnAimRayUpdate` (`0x1320960U`, `float dt`) against `sCollision::Instance` (`0x51C4C50U`) and `sMhUnit` list `0x22`.
- Performs enemy/gimmick hurtbox ray intersection against `UnitGroup 0x22` (`kRvaFnSMhUnitGetGroup = 0x221A960U` / `cpObjCollision`, covering large monsters and Training Area `em062` wagon) even when Slinger Aim Assist is off; clamps `0x7D30/0x7D40` to the surface hit, assigns `0x7DF0` and `kOffUPlayerClawTargetUnit` (`0x13600`, `0x13618 = 1`) via refcounted `cUnitRef` (`0x2229230U` / `0x2229160U`), and keeps `0x7D70..0x7DA0` synced cleanly so `kRvaFnUPlayerGetAimTargetPos` (`0x1F62510U`) supplies accurate 3D Clutch Claw targets.

### 3.3 P0.3 — Non-Mirror Bowgun Ammo & Bow Coating Parity (0 new hooks)
- **Bowgun (`uWp12` / `uWp13`)**: Pre-move non-mirror resolution writes both `+0x27DC` (`mSelectedAmmoItemId`) and `+0x27C8` (`mCurrentAmmoIdx`, while `+0x2350 == 0`) without touching latched `+0x27D0`/`+0x27D4`, eliminating 1-frame fire/reload lag. Supports `req_special_ammo` (`-1/0/1`) via `kRvaFnBowgunSetSpecialAmmo` (`0x214EC40U`) + `kRvaFnBowgunHasSpecialAmmo` (`0x214B8F0U`).
- **Bow (`uWp11`)**: Distinguishes active applied coating index (`+0x23C8`, `-1` or `0..5`) from selected cursor coating item ID (`+0x23CC`, resolved via `kRvaFnBowCoatingIdxToItemId` `0x1980190U` and gated by `kRvaFnBowIsCoatingAllowed` `0x21441D0U`), supporting authentic Y/Triangle coating equip animations as well as optional `req_coating_direct_equip`.

### 3.4 P0.4 — Independent Combat Aggro (`msg 0x16`, +1 online-hygiene hook)
- `Detour_UPlayerOnMessage` gates Host `msg 0x16` mirroring strictly on `IsEffectiveMirrorMode()`.
- In non-mirror modes (`g_cfg.enable_independent_aggro`), `SyncAllyIndependentCombatState` scans live large monsters in `sEnemy + 0x38` (`uEnemy::mCombatManager` at `+0x12298`, `mTargetList[0..7]` at `+0x10` stride `0x58`, `mDetectThreshold` at `+0x2D0`, `mInCombat` at `+0x349`), synthesizes 32-byte `msg 0x16` (`vft = 0x3408658U`) for engage (`state = 1`) and disengage (`state = 4`), and dispatches directly into `ally` under `AllyExecContextScope(true)`.
- **Hook `kRvaHookUAiEmSetTargetCombatState` (`0x1BB4B60U`, 15B prologue)** suppresses forged `cPacketEmStateMessage` online broadcasts (`0x141BB4870`) for the local fake Ally.

### 3.5 P0.5 — Safe Scene Interactions, Farcaster & Explicit Interact Policy (+2 hooks)
| Interaction Category | Status | Hooks | Isolation Mechanism |
|---|---|---|---|
| Gathering / Slinger (`uGm000`) | **SAFE** | Existing | `265 cm` XZ / `200 cm` Y pickup cutoff (matching `200 cm + 50 cm` collision spheres), independent `gm+0x8E8` finite-quota respawn (`st504` 1.0s & field nodes), `ResetAllyInteractQuotas()`, `cPopPickData` ring snapshot, private xorshift64* PRNG |
| Monster / Tail Carve (`uEnemy` / `uEmDetachParts`) | **SAFE** | Existing | Per-ally carve quotas + `sActBtn::unregister` ABA eviction |
| Field Wingdrake (`uEnemy`, strict IDs) | **SAFE** | Existing | `uEnemy::lifeRideRequest` (`0x1CC6980U`) local attach without online packet |
| Camp Transport Wingdrake (`uGm063` / `uGm063_200`, `8D8=0xA8`) | **SAFE** | **+1** (`0x0EF6FB0U`) | Direct `ActBtnMsg3` Slot-2 dispatch (`0x179F870U`), per-ally `gm+0xD10` swap in `cYokuryuWarp::onEnter`, +16 Yokuryu deny RVAs (incl. `0x17A692CU` fade bypass) + 2 nullHmCtrl RVAs |
| Wedge Beetle (`uGimmick`, `8D8=0x24`) | **SAFE** | **0** (+1 deny RVA) | Direct `ActBtnMsg3` Slot-2 dispatch synced with P0.2 aim target `0x7DF0` (or L2 aim-cone fallback) + `0x19395F4U` HUD deny |
| Farcaster / EZ Farcaster (`0x40` / `0xC8`) | **SAFE** | **+1** (`0x17A8040U`) | `cActUseItemModoridama::onUpdate` detour bypasses Host screen-fade polling, resolves camp via `sCampList` (`0x500DF10U`) / `0x1D18820U` / `0x1AC0AF0U`, sends local `msg 0x48` (`0x30BBCF8U`) |
| Ballista / Roaming Ballista (`uGmBattery`) | **EXCLUDED** | N/A | Unconditionally overwrites Host reticle, single-slot turret lock, requires cam `0x48` & `sMhGUI` ammo |
| Cannons / Dragonrazer (`uGm066` / `067`) | **EXCLUDED** | N/A | Single-slot occupancy, irreversible shared ammo consumption, broadcasts `cPacketGmBase` |
| Big Stage Levers / Dragonator / Arena Gates (`uGmPlLever` / `uGm058` / `uGm064` / `uGm006`) | **EXCLUDED** | N/A | Requires cam `0x54`, consumes shared quest cooldown/one-shot weapons, broadcasts `cPacketGmBase` |

- **Explicit Interact Policy**: Controlled persistently via `g_cfg.enable_scene_interact` + 6-bit `g_cfg.interact_allow_mask` (`0x3FU` default safe) and per-frame via `AllyFrameInput` / `MhwAllyFrameInput` (`interactPolicy`: `Default`, `SuppressAll`, `AllowMask`, `PreferKind`; `interactTargetKind`; `interactAllowMask`).

### 3.6 P1.1 — Control Profile Save Isolation (+1 hook)
- Allocates sparse shadow `cUserData` (`VirtualAlloc` reserve `0x26CC00`, commit ONLY the 4 KB page at `+0x140000`; freed on teardown).
- **Hook `kRvaHookSUserDataGetSave` (`0x1B8DBB0U`, 14B prologue)** returns the shadow buffer ONLY when `IsInAllyExecContext() && !IsEffectiveMirrorMode() && IsAllyControlProfileOverrideEnabled()` and `callerRva` matches the 7-entry verified allowlist `kAllyCtrlSaveRetRvas` (`0x118E023U`, `0x1230BFCU`, `0x12311ECU`, `0x1231C83U`, `0x1742CB7U`, `0x1788F5AU`, `0x17C1328U`). Direct C++ sites (`ally_sim.cpp`) read `MhwAllyControlProfile` directly.

### 3.7 P1.2 & P1.3 — Virtual Camera Basis, Gesture/Pose Isolation & `.mha` v2 Recorder / Replayer (+3 hooks)
- **Hook `kRvaHookCmdCtrlCalcStickDir` (`0x122EF00U`, 19B prologue)** projects `(lx, ly)` onto `tl_virtual_cam_yaw` when Ally has `cam_rel == 1 && has_virtual_cam`, quantizing via `0x2178220U` / `0x19A0410U` / `0x19A0450U` into `cmdCtrl+0x8F0/0x920/0x924` without reading Host `sMhCamera` while preserving raw stick inputs for Type-2 / dash hysteresis.
- **Hooks `kRvaHookActGestureOnEval` (`0x1932C80U`, 17B prologue) & `kRvaHookActPoseOnEval` (`0x1932FF0U`, 17B prologue)** execute pure-local Ally gesture/pose transition checks without reading Host `sMhPad+0xE68/+0xE88`, preventing Host menus or overlay focus from blocking Ally emotes.
- **`.mha` v2 Recorder & `RecordedInputProvider` (`kModeReplay = 3`, v1 load compatible)**: Captures Host input, real `sMhCamera` (`0x51C4400U`) yaw/pitch, OTS camera-ray origin offset (`mainPl+0x13620 - mainPl->mPos`), true world aim target (`0x1F62510U`), and latched item/gesture (`subFlag` preserved)/craft events (flushing pending tail one-shots on `StopInputRecording`); defaults `alignStartPos = true`, clears Ally's stale gesture/item/button/command/charge latches and interact quotas at replay start (`ConsumeReplayStartResetRequest`), and replays FPS-agnostically (`t += dt * speed`) with shortest-arc yaw/pitch interpolation, crisp release-preserving sub-frame tap handling, FIFO one-shot draining, and clean post-tape one-shot drain.

### 3.8 P1.4 — Observation Snapshot & Stable Pure-C11 ABI v1 (`include/mhw_ally_api.h`, 0 new hooks)
- Main-thread SEH-guarded snapshot capture publishes double-buffered `MhwAllyObservation` (`SRWLOCK`) covering Ally (`hp/maxHp`, `stamina`, transform, action + layer-0 motion `mFrame`/`mFrameMax` via `0x22361B0U`, weapon + sharpness via `0x2117380U`/`0x2117110U`, equipped/active mantles & cooldowns via `0x118F7F0U`, slinger, bowgun mag/reserve/special, bow coating/charge, combat target count) and up to 8 nearest Monsters (`sEnemy+0x38`, `uEnemy+0x7670` `cHealth`, `em+0x1BD08`/`0x1BE44..5C` enraged/remaining, `cEmAction+0x68` downed/staggered/flying/captured, `0x1680200U` mount, `0x1CB9250U` 25-bit condition mask).
- `src/ally_api.{h,cpp}` exports `MhwAlly_GetApi(uint32_t abiVersion)` returning `const MhwAllyApiV1*` with strict acyclic `SRWLOCK` callback draining (`g_c11_reg_lock -> g_ext_provider_lock -> g_c11_cb_lock`).

### 3.9 P2.1 — Synchronous Skill Rebuild, Canteen Meal Buffs & Independent Loadout Builder (0 new hooks)
- **Synchronous `cpPlSkillController` Rebuild**: `UpgradeAllyToPlMaster` constructs the 9-slot `0x2F4`-byte skill equip buffer via `kRvaFnSkillEquipSlotCtor` (`0x13A0120U`), populates it via `kRvaFnUPlayerBuildSkillEquip` (`0x19A7450U`), invokes `kRvaFnPlSkillCtrlRebuild` (`0x12F82B0U`) on `ally + kOffUPlayerSkillCtrl` (`0x126D8U`), and raises `pl+0x1261C|=4; pl+0x12630|=4; pl+0x1262C|=3; pl+0x12640|=3;` **before** `ApplyAllyMealBuffs` / `InitAllyFatalisStats` so Focus, Fatalis 4pc, and all armor/decoration skills take effect on frame 0.
- **Canteen Meal (`cPlKitchenEffect`, `sPlayer::cPlayerInfo + 0x3A0`)**: Resets base max HP/Stamina to `100.0f` before `kRvaFnSPlayerApplyKitchenEffect` (`0x1B45350U`) to prevent additive stacking, preserves `vft` at `+0x3A0`, sets Felyne Moxie (`kOffStatusMgrMoxieActive = 0x7C6U`) directly without touching quest singleton `DAT_14500CE00`, and runs `InitAllyFatalisStats` afterward so Fatalis 4pc promotes cleanly to `200/200`. Supports `InheritHost`, `Custom`, and `None` on spawn, live update, and auto-revive.
- **Independent Loadout Builder (`nPl::cPlayerCreateInfo`, `0x270` B)**: Builds stack-local `cPlayerCreateInfo` from `CloneHost`, read-only Host Equipment Loadout (`HostMySet`, `save + 0x10CBE8` + `save + 0x41068`), or `CustomFields` overlays (weapon, decos, bowgun/kinsect mods, augments, Safi awakenings via `0x0B1BF70U`, armor, layered, mantles) + optional custom virtual pouch (`LoadCustomItems`, up to 64 entries), passing it cleanly to `sPlayer::submitTickets` with zero Host save mutation.

---

## 4. Module Dependency Architecture (v0.4.1 — Strictly Acyclic)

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

---

## 5. Verification Checklist

1. Static binary signature, prologue & caller-table verification (optionally set `MHW_TEXT_BIN`):
   ```powershell
   python tests\verify_prologues.py
   ```
   Verifies all **80** hook prologues (instruction boundaries, zero RIP-relative/branch opcodes, pairing with `game_hooks.cpp`), all engine call targets, **180** `kAllyNullHmCtrlRetRvas`, **127** `kAllyDenyIsMainRetRvas`, **17** `kAllyExternalAllowIsMainRetRvas`, and **7** `kAllyCtrlSaveRetRvas` directly against `text_1523.bin`.
2. Pure-C11 & C++17 SDK header verification (`include/mhw_ally_api.h`) under `/TC /std:c11 /W4 /WX` and `/TP /std:c++17 /W4 /WX`.
3. Clean native MSVC `/std:c++17 /W4 /WX` build & deploy:
   ```bat
   build.bat --deploy
   ```

---

## 6. Future Stage 4 Roadmap
- **Multi-Ally Slot Table (`AllySlot[3]`)**: Generalize single `g_ally` / `g_ally_pouch` into a fixed 3-slot registry keyed by `uPlayer*` and `PlMaster*` for full 4-hunter local offline parties.
- **Built-In Behavior-Tree / Utility Combat AI Plugin**: Separate external DLL built against `include/mhw_ally_api.h` consuming `MhwAllyObservation` for autonomous positioning, combo selection, sharpening, healing, and dodging.
