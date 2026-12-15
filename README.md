# mhw_ally (v0.8.3+ — Multi-Local-Player Equivalence, Multi-View & Pure-C11 ABI v1)

Offline Multi-Local-Player Runtime, Autonomous Support Hunter Engine, Input Recorder/Replayer, and Dual-View SubDisplay for **Monster Hunter: World Iceborne 15.23** (Steam Build `421810` / `15539686`).

`mhw_ally.dll` spawns and drives up to **3 additional player-equivalent `uPlayer` + `cHumanControllerPlMaster` entities** (`Slots 1..3`, alongside Host `Slot 0`) with full combat, weapon, skill, pouch, crafting, camera, audio, HUD, and world-interaction parity — controllable via Live 1P Takeover, Independent XInput Gamepads (2P+), Live Host Mirroring, FPS-agnostic `.mha` v2 Replay, or external AI/TAS plugins via the Pure-C11 ABI v1.

## Architecture Highlights

- **4-Slot Symmetric Context Model (`LocalPlayerContext[4]`)**: Encapsulates every local hunter (`Slot 0` = Host, `Slots 1..3` = Allies) into cohesive state banks (`PlayerIdentityState`, `PlayerCapabilities`, `PlayerInputState` + `InputBank`, `PlayerTransientBank`, `QuestStatBank`, `PlayerInventoryState` + `WorkingSave` + `AllyVirtualPouch`, `PlayerCameraState` + `PlayerCamColClone`, `PlayerInteractState`, `PlayerPolicyState`, `PlayerHudSnapshot`, `PlayerObservationState`, `PlayerTelemetry`).
- **Unified `SimContext` / `ObjectScope` Execution Stack**: Thread-local `SimContextScope`, `SourceContextScope`, `MessageContextScope`, `HudFocusScope`, `ObjectContextScope`, and `ShellScheduleScope` track actor ownership across `uPlayer`, weapons, shells/projectiles, deferred closures, and world collisions without mutating Host singletons.
- **Exact Site-Level Hook Architecture (708 Verified Hooks)**: Organized into 7 domain installers (`player`, `weapons_combat`, `input`, `hud_ui`, `camera_audio`, `render_fade`, `interact_world`) using 8 x64 patch primitives (`Trampoline` 347, `RelativeCall` 221, `PointerLoad` 62, `DirectReplace` 52, `InstructionCall` 18, `VirtualCall` 5, `ByteCompare` 2, `DrawDispatch` 1) plus MASM x64 operand thunks (`ally_presentation_x64.asm`), replacing coarse return-address tables with exact call-site and operand redirection.
- **Hardened Lifecycle & Teardown**: `ScopedSuspendOtherThreads` RIP-checked code patching, external hook chaining (`7B FF 24 25` & `12B mov-rax-jmp-rax`), `DetourActiveGuard` drain on uninstall, Loader-Lock-safe `DllMain`, exported `MhwAlly_Shutdown()`, synchronized multi-slot despawn on quest exit (`msg 0x47` / `IsQuestExiting`), and 8-slot `pending_dtors` tracking.

## Feature Summary

### 1. Multi-Local-Player Simulation & Driver Modes (`Slots 1..3`)
- **Shared Cloned `PlMaster` Vtable**: Per-instance upgrade from `PlSlave` to `cHumanControllerPlMaster` with native transition filter registration (`0x141196260`) and clean lifecycle handshakes.
- **Driver Modes**:
  - `Standby` (`0`), `BasicMove` (`1`), `Mirror` (`2`), `Replay` (`3`, per-slot independent `.mha` v2 timelines), `Direct Gamepad (2P+)` (`4`, dynamically loads `xinput1_4.dll` / `xinput9_1_0.dll` with zero extra `.lib` links and full raw-button + analog `LT`/`RT` trigger pass-through), `LiveHostInput` (1P Takeover), and `ExternalC11` (per-slot callback).
- **Focus & Presentation Switching (`FocusState`)**: Independent `view_focus_slot` and `control_focus_slot` supporting 1P Takeover, Spectate, and instant Return to Host across native `uMhCamera`, 3D Wwise audio listener/BGM/spatial zones, camera shake, DoF/radial-blur/depth-color filters, per-player fade/time effects, and in-place cached native HUD rebinding (`uGUIHudGauge`, `uGUIHudExGauge`, `uGUIHudItemWindow`, bow/bowgun/glaive lock-on, slinger, status sidebar, plus `uGUIHudNameHead` host-name/icon bleed sanitization).

### 2. Multi-View Rendering: SubDisplay & Same-Buffer Viewport Lab
- **Independent SubDisplay Window (`ally_subdisplay`)**: Renders a full second 3D camera view on the same frame via MT Framework's native SubDisplay pass (`VP[3]`, `displayIdx = 1`) with an optional dedicated `SceneViewContext` (eliminating TAA ghosting between primary and secondary cameras), SDR tone-map isolation, and DX12 Pass-1 async-compute split guard (preventing `mCmdLists[8..9]` worker collision).
  - Presents via a **Zero-SwapChain GPU Readback / GDI Presenter** on a dedicated window thread (3-slot `D3D12_COMMAND_LIST_TYPE_COPY` ring on DX12; 3-slot `D3D11_USAGE_STAGING` ring on DX11) so it never creates a second DXGI SwapChain that conflicts with overlays.
  - Supports **Windowed** (free resize + presets + Always-on-Top) and **Monitor 2 Borderless Fullscreen** (with automatic single-monitor fallback).
- **Experimental Same-Buffer Viewport Lab (`sCamera::cViewport[8]`)**: Supports PiP Bottom-Right / Top-Right and Native Split Left/Right or Top/Bottom on `VP[0] + VP[3]`, automatically skipping `VP[0]`-baked Pass `0x10` 2D HUD composites on `VP[3]`.

### 3. Combat, Weapons, Inventory, Crafting & Loadouts
- **Full Native Combat & Weapon Parity**: Native melee hitstop (`0x142035720`), local damage authority in solo online sessions, shell/projectile/closure ownership tracking, Health Regen Augment, Frostcraft, Fatalis Legend 4pc (`200/200`), Elemental Mantles, Assassin's Hood, Boosters, Hunting Horn songs & Echo Bubbles, Bow/Bowgun ammo/coatings/special ammo/HBG scope zoom & recoil, Insect Glaive kinsect & Clutch Claw (`uHumanClaw`), and bidirectional native Wide-Range / Lifepowder delivery (`world_delivery`).
- **Per-Slot `WorkingSave`, `AllyVirtualPouch` & Independent Crafting (`rItemMake`)**: Isolated working save and virtual pouch per slot with zero Host `sUserData` consumption; standalone `CraftByRecipe` / `CraftByResultItem` matching vanilla `0x141898220` rules.
- **Loadouts & Canteen Meals (`ally_loadout`)**: Synchronous `cpPlSkillController` rebuild, non-stacking `cPlKitchenEffect` (`InheritHost` / `Custom` / `None`, Felyne Moxie `+0x7C6`, auto-reapply on revive), and `nPl::cPlayerCreateInfo` spawn builder (`CloneHost`, read-only `HostMySet`, or `CustomFields` + custom virtual pouch).

### 4. Native World Interactions, Fishing & Input Recording
- **Native `sActBtn` & World Delivery**: Borrows engine `msg 0x2E` -> `PassiveObject::check` -> `sActBtn::move` -> `uPlayer::onActBtnMessage` with per-slot loot/carve quotas, private loot PRNG, gathering/slinger nodes, monster/tail carving, field & camp Wingdrakes (`uGm063`), Wedge Beetles (`uAnimal036`), Farcaster camp warp, stage gimmicks/ballista aim isolation, and independent fishing (`ally_fishing`).
- **`.mha` v2 Input Recorder & FPS-Agnostic Replayer**: Zero-skew pre-camera/post-camera capture, MoveLine 10 authoritative timing, polar stick interpolation, per-slot independent playback cursors, and clean transient reset on start/loop.

### 5. Pure-C11 ABI v1 (`include/mhw_ally_api.h`, Build 5)
- Zero C++ or `<windows.h>` requirement (`MHW_ALLY_STANDALONE_LOADER` optional), append-only `structSize` versioning, `SRWLOCK`-drained callbacks, and SEH-captured thread-safe `MhwAllyObservation` (self + up to 8 nearby monsters).
- Build 5 appends 23 symmetric multi-slot functions (`*Slot*` for Slots `1..3`, plus `0..3` for observation & pouch queries) while remaining 100% binary compatible with Build 4 single-ally clients.

## Directory Layout

```text
include/
  mhw_ally_api.h                       # Public Pure-C11 ABI v1 (Build 5)
  mhw_overlay_api.h                    # Shared mhw_overlay C11 ABI
  mhw_ally/
    core/                              # player_banks, player_context, ally_object_scope,
                                       # ally_state, ally_api, hook_engine, log
    engine/                            # globals, offsets, functions, memory
      hooks/                           # 5 domain RVA headers (player_combat, input,
                                       # hud_ui, camera_render, interact_world)
    gameplay/                          # ally_lifecycle, ally_loadout, ally_sim (+ _internal),
                                       # ally_pouch, ally_input (+ _internal), ally_interact (+ _internal),
                                       # ally_fishing, world_delivery
    hooks/                             # game_hooks, hook_groups
    presentation/                      # ally_presentation, ally_subdisplay, ally_hud,
                                       # ally_fade, ally_time, overlay_ui (+ _internal)
src/
  core/                                # dllmain, hook_engine, player_context, ally_object_scope,
                                       # ally_api, ally_state, log
  gameplay/                            # ally_lifecycle, ally_loadout, ally_sim, ally_raycast,
                                       # ally_observation, ally_pouch, ally_input_{bank,providers,recorder},
                                       # ally_interact_{registry,world}, ally_fishing, world_delivery
  hooks/                               # game_hooks + 7 domain hook files (hooks_*.cpp)
  presentation/                        # ally_presentation (+ _x64.asm), ally_subdisplay,
                                       # ally_hud, ally_fade, ally_time, overlay_ui (+ _panels)
tests/
  verify_prologues.py                  # Capstone + 15.23 .text / mhw.db static verifier
docs/
  PLAYER_EQUIVALENCE_PLAN.md           # Technical architecture & subsystem reference
```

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

For multi-slot plugins (Build 5+), check `api->runtimeBuild >= 5U` (or `api->structSize >= sizeof(MhwAllyApiV1)`) and use `api->SetSlotInputCallback(slotId, MyPolicy, ctx)` for `slotId` in `1..3`. Before unloading an external plugin DLL, clear callbacks with `SetSlotInputCallback(slotId, NULL, NULL)` (or `SetInputCallback(NULL, NULL)`) — `mhw_ally.dll` drains all in-flight callbacks under an exclusive `SRWLOCK` before returning.

## Build & Verify

Build with native MSVC x64 (`ml64.exe` + `cl.exe /std:c++17 /O2 /GL /GR- /MT /EHsc /W4 /WX`, linking `kernel32`, `user32`, `gdi32`, `dxgi`, `d3d12`, `d3d11`):
```bat
build.bat
```

Build and deploy `mhw_ally.dll` to the game's `nativePC\plugins` directory (close the game first; optionally set `MHW_GAME_DIR`):
```bat
build.bat --deploy
```

Verify all **708** hook prologues/sites, **322** engine call targets, **148** non-code RVAs, and native call-edge invariants against an unpacked 15.23 `.text` dump (optionally set `MHW_TEXT_BIN`):
```powershell
python tests\verify_prologues.py
```
