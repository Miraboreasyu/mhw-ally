# `mhw_ally` Architecture & Player-Equivalence Reference (MHW:I 15.23, v0.8.3+)

## 1. Core Goal & Architectural Invariants

`mhw_ally.dll` provides a symmetric multi-local-player runtime for **Monster Hunter: World Iceborne 15.23** (Steam Build `421810` / `15539686`, `ImageBase = 0x140000000`). Up to 3 additional `uPlayer` + `cHumanControllerPlMaster` entities (`Slots 1..3`) run alongside Host (`Slot 0`) on the engine's native simulation, camera, audio, HUD, and interaction pipelines, driven by:
- Live 1P Takeover (`LiveHostInput`),
- Direct XInput Gamepads (`kModeGamepad`, 2P+ via dynamic `xinput1_4.dll` / `xinput9_1_0.dll`),
- Live Host Mirroring (`kModeMirror`),
- Scripted Basic Movement (`kModeBasicMove`),
- Per-slot FPS-agnostic `.mha` v2 Replay (`kModeReplay`), or
- External AI / TAS plugins via the Pure-C11 ABI v1 (`include/mhw_ally_api.h`, Build 5).

Non-negotiable invariants:
1. **Zero Host singleton corruption**: Non-host slots never write to Host's persistent `sUserData` save/pouch/loadouts, `sQuest` counters, `sChat` broadcasts, or `sMhNetwork` online packets (all outgoing packets in non-authority contexts are isolated at `sMhNetwork::dispatchPacket` `0x1B0DF00U` and per-path guards).
2. **Symmetric player equivalence**: Weapons, skills, hitstop, shells/closures, mantles, camera, Wwise 3D audio, DoF/screen filters, fades, time effects, HUD, fishing, and `sActBtn` world interactions execute through native engine code under explicit execution/object scopes rather than ad-hoc C++ reimplementations.
3. **Clean teardown & static verifiability**: Every hook prologue/call-site, engine call target, and data RVA is verified offline against unpacked 15.23 `.text` + `mhw.db` via `tests/verify_prologues.py`; all C++17 TUs compile with `/W4 /WX` and `include/mhw_ally_api.h` compiles cleanly under pure C11 (`/TC /std:c11 /W4 /WX`).

---

## 2. Core Data Model & Execution Scopes (`core/`)

### 2.1 `LocalPlayerContext[4]` & State Banks (`include/mhw_ally/core/player_banks.h`, `player_context.h`)
`LocalPlayerRegistry g_players` manages 4 fixed slots (`kHostSlotId = 0`, `Slots 1..3` = Allies), each owning:
- **`PlayerIdentityState`**: `slot_id`, `is_host`, `synthetic_steam_id` (`kAllyFakeSteamId + slot - 1`), `member_idx`, lifecycle state (`Idle` / `LoadingTickets` / `WaitingInit` / `Active`), `generation`, engine handles (`player`, `ctrl`, `cam`, `dummy_parent`, `orig_vft`), `pending_dtors[8]`, and cross-thread action requests.
- **`PlayerCapabilities`**: Capability flags (`persistent_save_write`, `uses_isolated_save`, `network_authority`, `world_authority`, `world_service_interact`, `resident_in_native_singletons`, `runtime_ticket_spawned`) separating authority decisions from raw slot index checks.
- **`PlayerInputState` & `InputBank`**: Driver kind (`HostNative`, `Standby`, `BasicMove`, `Mirror`, `Replay`, `HumanGamepad`, `ExternalC11`, `LiveHostInput`), XInput `gamepad_index`, per-slot `PlayerReplayState` (independent playback cursor, speed, loop, and FIFO one-shot queues), and full isolated input snapshot bank (`pad`, `keyboard`, `mouse`, `gui` slices).
- **`PlayerTransientBank` & `QuestStatBank`**: Per-player controller latches/sequences/timers/mount stamina and isolated `0x17088..0x17138` quest stat records.
- **`PlayerInventoryState`**: Per-slot `WorkingSave` (`SRWLOCK`-synchronized isolated save image), `AllyVirtualPouch`, `MhwAllyControlProfile`, and `MhwAllyLoadoutSpec`.
- **`PlayerCameraState` & `PlayerCamColClone`**: Off-screen `uMhCamera` virtual yaw/pitch/aim state plus 4-node deep-cloned camera occlusion collision geometry (`cCollNode`/`rCollGeom`/`cCollGeom`) preventing background allies from triggering occlusion dithering on the viewed camera.
- **`PlayerInteractState`**: Per-slot `LocalPickData` loot/carve table (`NativePickData` `0xF0` B) and salted loot PRNG state.
- **`PlayerPolicyState`, `PlayerHudSnapshot`, `PlayerObservationState`, `PlayerTelemetry`**: Mode/combat/interaction policy flags, per-slot HUD cursors, `SRWLOCK` double-buffered `MhwAllyObservation`, and atomic diagnostics.

### 2.2 `FocusState`, `SimContext` Stack & `ObjectScope`
- **`FocusState g_focus`**: Decouples `view_focus_slot` (camera, 3D audio, HUD, post-filters, fade, damage numbers) from `control_focus_slot` (1P hardware input, radial/item requests, rumble). Automatically falls back to Host on despawn, cutscenes (`demoState >= 2`), quest exit (`msg 0x47` / `IsQuestExiting`), or shutdown.
- **Thread-Local Context Scopes**: `SimContextScope`, `SourceContextScope`, `MessageContextScope`, `HudFocusScope`, `HostSimContextScope`, `VirtualCamSimScope`, `STimeSuppressScope`, and `ShellDamageSourceScope` maintain generation-checked `PlayerContextRef` frames across nested engine calls.
- **Object Ownership Boundaries (`ally_object_scope.{h,cpp}`)**: Resolves live/initializing actor ownership for weapons, shells (`uShell` + `cpObjCollision`), deferred arrow/slinger serial closures (via tokenized closure padding slots), and hit/collision recipients (`ObjectBoundary::Object`, `WeaponInit`, `Shell`, `ShellSchedule`, `WorldRecipient`, `GimmickRecipient`, `ShellRecipient`, `ShellSource`, `ShellHit`).

---

## 3. Hook Engine & 7-Domain Hook Architecture (`hooks/`)

### 3.1 x64 Patch Primitives (`core/hook_engine.{h,cpp}`)
`HookArena` allocates near-executable relays/trampolines within `±2 GB` of `MonsterHunterWorld.exe`. `WriteExecMem` suspends peer threads with RIP boundary checking and flushes instruction caches. Eight patch primitives are supported (currently **708 hooks** total):

| Patch Primitive | Count | Usage |
| :--- | :---: | :--- |
| `InstallTrampolineHook` | 347 | Function-entry detours with Capstone-verified prologue relocation (chains external `7B FF 24 25` and `12B mov-rax-jmp-rax` hooks) |
| `InstallRelativeCallHook` | 221 | Exact `E8 rel32` call-site redirection (eliminates legacy coarse return-address tables) |
| `InstallPointerLoadHook` | 62 | RIP-relative pointer loads (`RAX`/`RCX`/`RDX`) redirected to per-player operands |
| `InstallDirectReplaceHook` | 52 | Compact leaf getters/gates without trampoline overhead |
| `InstallInstructionCallHook` | 18 | Audited position-independent instruction replacement via MASM x64 operand thunks (`ally_presentation_x64.asm`) |
| `InstallVirtualCallHook` | 5 | `call [r8+0xA0]` virtual dispatch redirection retaining native ABI |
| `InstallByteCompareHook` | 2 | `cmp byte ptr [rax+disp32], 0` flag-preserving hooks (e.g. death fade & `gm063` intro state) |
| `InstallDrawDispatchHook` | 1 | `mov rcx, r8 / jmp [rax+0x60]` tail draw dispatch filter for MoveLine `0x16` / Pass `0x10` units |

### 3.2 Domain Hook Groups (`src/hooks/game_hooks.cpp` + `hooks_*.cpp`)

| Domain File | Hook Count | Primary Responsibilities |
| :--- | :---: | :--- |
| `hooks_player.cpp` | 54 | `sPlayer` tick/registration/`isMainPlayer`/`getMainPlayer`, `uPlayer` move/lateMove/onMessage/reset/consumeItem, `PlMaster` lifecycle & action routing |
| `hooks_weapons_combat.cpp` | 116 | All melee & ranged weapons (`uWp00..13`), `uHumanClaw`, kinsect, shells & serial closures, hitstop, hit effects, Health Augment, mantles/boosters, quest stats |
| `hooks_input.cpp` | 58 | `sMhPad` / `sMhKb` / `sMhMouse` virtualization, `InputBank` isolation, `PlMaster::readPadIntoVPad`, `CmdCtrl::update`, `CmdCtrlCalcStickDir`, Gesture/Pose eval, `WorkingSave` reads |
| `hooks_hud_ui.cpp` | 90 | `uMhGUI::move`/`moveAfter`, `sMhGUI` item bar / radial / ammo / popups / notifications / transitions, `sChat`, `sActBtnHud`, `uGUIHudStatusSideBar`, world pop icons |
| `hooks_camera_audio.cpp` | 78 | `sMhCamera::move`, `uMhCamera::move`, `cPlCameraController`, camera blend/return/interp/shake, `PlayerCamColClone`, Wwise listener/BGM/spatial zones, `worldToScreen` |
| `hooks_render_fade.cpp` | 92 | `sCamera::draw`, `sMhRender::resolveDisplay`, `cRenderDevice::Present`, MoveLine `0x16` filter draw (`uNewDOFFilter`, `uRadialBlurFilter`, `uDepthColorFilter`), `cFade` / `uImagePlaneFilter`, `sTime` effects, actor scene/DoF/LED presentation |
| `hooks_interact_world.cpp` | 220 | Native `sActBtn` / `PassiveObject` / `msg 0x2E`, gathering & carving loot tables, `uGm063` camp wingdrake, `uAnimal036` wedge beetle, Farcaster (`0x17A8040`), ballista aim, life-ride, fishing, `uAiEm` combat/alert state, Wide-Range/Horn/QuestExit delivery |

---

## 4. Gameplay Subsystems (`gameplay/`)

- **Lifecycle & Loadouts (`ally_lifecycle.cpp`, `ally_loadout.cpp`)**: Ticket submission (`sPlayer::submitTickets`), `uMhCamera` creation on MoveLine `0x10`, `PlSlave` 4-callback cleanup and upgrade to shared cloned `PlMaster` vtable, synchronous `cpPlSkillController` rebuild, non-stacking `cPlKitchenEffect` meal buffs (with Felyne Moxie `+0x7C6` and auto-reapply on revive) followed by Fatalis 4pc (`200/200`), and `CloneHost` / `HostMySet` / `CustomFields` loadout synthesis.
- **Simulation, Raycast & Observation (`ally_sim.cpp`, `ally_raycast.cpp`, `ally_observation.cpp`)**: Native `PlMaster` preMove/postMove/reset/command update orchestration, camera-free aim raycast fallback (`uPlayer + 0x12700` + `UnitGroup 0x22` `cpObjCollision` hurtbox intersection), and SEH-protected `MhwAllyObservation` capture (Ally + up to 8 nearest large monsters).
- **Virtual Pouch & Crafting (`ally_pouch.cpp`)**: `SRWLOCK`-protected per-slot pouch with vanilla stack limits (`0x18974D0`), infinite item handling (`0x1897FE0`), custom spawn pouch overrides, and `rItemMake` (`0x5012008`) standalone crafting.
- **Input & `.mha` v2 Recorder (`ally_input_bank.cpp`, `ally_input_providers.cpp`, `ally_input_recorder.cpp`)**: Per-slot `InputBank` switching, `BasicMove`/`Mirror`/`Replay`/`Gamepad` (dynamic XInput with raw button & analog `LT`/`RT` trigger pass-through)/`External` providers, zero-skew pre-cam/post-cam `.mha` v2 capture on MoveLine 10 authoritative timing, polar stick interpolation (`LerpStickPolar`), and per-slot independent playback cursors.
- **Scene Interaction, Fishing & World Delivery (`ally_interact_registry.cpp`, `ally_interact_world.cpp`, `ally_fishing.cpp`, `world_delivery.cpp`)**: Native `sActBtn` candidate borrowing with per-slot loot/carve quotas and salted PRNG, wedge beetle / wingdrake / farcaster / ballista / stage-gimmick isolation, independent fishing state, per-player `uAiEm` combat/alert routing, native Wide-Range & Hunting Horn song fan-out, and quest-exit dispatch.

---

## 5. Presentation & Multi-View Subsystems (`presentation/`)

### 5.1 Per-Slot Presentation, HUD, Fade & Time
- **`ally_presentation.{h,cpp}` + `ally_presentation_x64.asm`**: Isolates per-player active camera, blend/interpolation/return, camera shakes, DoF buffers, event camera render outputs, controller LEDs, actor scene projection, sound equip state, and filter unit ownership.
- **`ally_hud.{h,cpp}`**: Classifies 20+ `HudUnitKind` vtables, executes `HudFocusScope` during `uMhGUI::move`/`moveAfter`, performs `O(1)` in-place `cUnitRef` & component rebinding for cached HUD units (`Gauge`, `ExGauge`, `ItemWindow`, `BowLockOn`, `BowgunLockOn`, `RodLockOn`, `StatusSideBar`), sanitizes `uGUIHudNameHead` entries (`SanitizeHudNameHeadEntries`) to clear Host name/icon bleed on Ally units, and restores all tracked HUDs to Host before despawn or unload.
- **`ally_fade.{h,cpp}` & `ally_time.{h,cpp}`**: Per-player death/warp fade tracking (`cFade` / `uImagePlaneFilter`) and per-player `sTime` effect request isolation.

### 5.2 Multi-View Rendering (`VP[3]`): SubDisplay & Legacy Viewport Lab
- **Independent SubDisplay Window (`ally_subdisplay.{h,cpp}`)**:
  - Hooks `sMhRender::resolveDisplay` (`0x22979F0`) and `cRenderDevice::Present` (`0x23AA290`).
  - Replicates MT Framework's native `SubDisplay` pass (`displayIdx = 1` / `VP[3]`): optionally binds a dedicated `SceneViewContext` (preventing TAA history ghosting between VP[0] and VP[3]), forces `isHdrOutput = 0` prior to `sCamera::draw` so `uToneMapFilter` outputs SDR `[0..1]`, and temporarily clears `sMhRender` DX12 Async Compute split flags (`+0xA2`, `+0xA4`) during Pass 1 so Pass 0 preserves full native DX12 Async Compute while Pass 1 avoids colliding on singleton `mCmdLists[8..9]`.
  - **Zero-SwapChain GPU Readback / GDI Presenter**: Dedicated Win32 window thread renders harvested frames via GDI DIB without creating a second DXGI SwapChain (DX12 uses a 3-slot resolved-texture ring + `D3D12_COMMAND_LIST_TYPE_COPY` queue + 3-slot readback ring; DX11 uses a 3-slot `D3D11_USAGE_STAGING` ring with `D3D11_MAP_FLAG_DO_NOT_WAIT`). Supports Windowed (free resize, presets, Always-on-Top) and Monitor 2 Borderless Fullscreen (with automatic single-monitor fallback).
- **Same-Buffer Viewport Lab (`ally_presentation.cpp`)**: Uses `sCamera::cViewport[8]` (`VP[0] + VP[3]`) for PiP Bottom-Right / Top-Right and Native Split Left/Right or Top/Bottom. `DrawPlayerFilterUnit` skips `uMhGUI::draw` / `cGUI::draw` on `VP[3]` because native Pass `0x10` 2D HUD coordinates are baked exclusively for `VP[0]`.

### 5.3 Overlay UI (`overlay_ui.cpp`, `overlay_ui_panels.cpp`)
Registers a tabbed control panel into `mhw_overlay.dll` exposing multi-slot Spawn/Despawn (`Slots 1..3`, Spawn/Despawn All), Focus switching (Takeover / Spectate / Return to Host), SubDisplay & Legacy Viewport Lab controls + live diagnostics, Control Profile (shadow save), Loadout/Meal builder, `.mha` Recorder/Replayer, and per-slot telemetry.

---

## 6. Pure-C11 ABI v1 (`include/mhw_ally_api.h`, Build 5)

- Single export `MhwAlly_GetApi(1U)` returning `const MhwAllyApiV1*` (`MHW_ALLY_MAGIC = 0x594C4C41U`, `MHW_ALLY_API_VERSION = 1U`, `MHW_ALLY_RUNTIME_BUILD = 5U`).
- 9 explicitly packed (`#pragma pack(push, 8)`) zero-implicit-padding POD structs with `structSize` versioning (`MhwAllyFrameInput`, `MhwAllyControlProfile`, `MhwAllyMealSpec`, `MhwAllyPouchItem`, `MhwAllyLoadoutSpec`, `MhwAllySelfObs`, `MhwAllyMonsterObs`, `MhwAllyObservation`, `MhwAllyRecorderStatus`).
- 30 original Build 4 functions (targeting primary Slot 1) plus 23 append-only Build 5 multi-slot functions (`GetSlotLifecycleState` .. `GetSlotRecorderStatus`) supporting `Slots 1..3` (and `0..3` for observation/pouch queries).
- Acyclic lock ordering (`g_c11_reg_lock -> g_ext_provider_lock -> g_c11_cb_lock`) guarantees deadlock-free callback drain prior to external plugin unload.

---

## 7. Build & Static Verification Checklist

1. **Static Binary & Call-Edge Verification** (`tests/verify_prologues.py`):
   ```powershell
   python tests\verify_prologues.py
   ```
   Verifies all **708/708** hooks (Capstone instruction boundaries, exact prologue/site bytes, pairing across all 7 domain hook files and `RemoveAllHooksInternal()`), **322/322** engine call targets, **148/148** non-code RVAs, Pass 10 RIP-relative data RVAs, native call-edge/decision windows, and optional `mhw.db` function-start / DTI cross-checks.
2. **SDK Header Dual-Standard Compile Check**:
   `cl /TC /std:c11 /W4 /WX /Zs include\mhw_ally_api.h` and `cl /TP /std:c++17 /W4 /WX /Zs include\mhw_ally_api.h`.
3. **Native MSVC Build & Deploy**:
   ```bat
   build.bat --deploy
   ```
   Assembles `src\presentation\ally_presentation_x64.asm` via `ml64.exe` and compiles all 35 C++17 translation units with `/O2 /GL /GR- /MT /EHsc /W4 /WX` (linking `kernel32.lib`, `user32.lib`, `gdi32.lib`, `dxgi.lib`, `d3d12.lib`, `d3d11.lib`) into `build\mhw_ally.dll`.
