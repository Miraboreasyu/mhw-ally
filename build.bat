@echo off
setlocal enabledelayedexpansion

cd /d "%~dp0"

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
    echo [ERROR] vswhere.exe not found.
    exit /b 1
)

for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do (
    set "VSDIR=%%i"
)
if not defined VSDIR (
    echo [ERROR] Visual Studio C++ x64 build tools not found.
    exit /b 1
)

call "%VSDIR%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 (
    echo [ERROR] Failed to initialize vcvars64.
    exit /b 1
)

if not exist "build" mkdir "build"

ml64.exe /nologo /c /WX /Fo"build\ally_presentation_x64.obj" "src\presentation\ally_presentation_x64.asm"
if errorlevel 1 exit /b 1

echo [BUILD] Compiling mhw_ally.dll ...
cl.exe /nologo /std:c++17 /O2 /GL /GR- /MT /EHsc /W4 /WX /utf-8 /DUNICODE /D_UNICODE /I"include" /I"third_party\mhw_hook\include" ^
    "src\core\dllmain.cpp" ^
    "src\core\log.cpp" ^
    "src\core\hook_engine.cpp" ^
    "third_party\mhw_hook\src\memory.cpp" ^
    "third_party\mhw_hook\src\detour.cpp" ^
    "src\core\ally_state.cpp" ^
    "src\core\player_context.cpp" ^
    "src\core\ally_api.cpp" ^
    "src\core\ally_object_scope.cpp" ^
    "src\gameplay\ally_pouch.cpp" ^
    "src\gameplay\ally_input_bank.cpp" ^
    "src\gameplay\ally_input_providers.cpp" ^
    "src\gameplay\ally_input_recorder.cpp" ^
    "src\gameplay\ally_interact_registry.cpp" ^
    "src\gameplay\ally_interact_world.cpp" ^
    "src\gameplay\ally_fishing.cpp" ^
    "src\gameplay\ally_sim.cpp" ^
    "src\gameplay\ally_raycast.cpp" ^
    "src\gameplay\ally_observation.cpp" ^
    "src\gameplay\ally_lifecycle.cpp" ^
    "src\gameplay\ally_loadout.cpp" ^
    "src\gameplay\world_delivery.cpp" ^
    "src\presentation\ally_hud.cpp" ^
    "src\presentation\ally_fade.cpp" ^
    "src\presentation\ally_presentation.cpp" ^
    "src\presentation\ally_subdisplay.cpp" ^
    "src\presentation\ally_time.cpp" ^
    "src\presentation\overlay_ui.cpp" ^
    "src\presentation\overlay_ui_panels.cpp" ^
    "build\ally_presentation_x64.obj" ^
    "src\hooks\game_hooks.cpp" ^
    "src\hooks\hooks_player.cpp" ^
    "src\hooks\hooks_weapons_combat.cpp" ^
    "src\hooks\hooks_input.cpp" ^
    "src\hooks\hooks_hud_ui.cpp" ^
    "src\hooks\hooks_camera_audio.cpp" ^
    "src\hooks\hooks_render_fade.cpp" ^
    "src\hooks\hooks_interact_world.cpp" ^
    /Fe:"build\mhw_ally.dll" ^
    /Fo:build\ ^
    /LD ^
    /link /INCREMENTAL:NO /OPT:REF /OPT:ICF kernel32.lib user32.lib gdi32.lib dxgi.lib d3d12.lib d3d11.lib

if errorlevel 1 (
    echo [ERROR] Build failed!
    exit /b 1
)

echo [OK] Built build\mhw_ally.dll

if /i "%~1"=="--deploy" (
    tasklist /FI "IMAGENAME eq MonsterHunterWorld.exe" 2>NUL | find /I /N "MonsterHunterWorld.exe" >NUL
    if !errorlevel! equ 0 (
        echo [ERROR] MonsterHunterWorld.exe is currently running. Close the game before deploying.
        exit /b 1
    )
    set "GAME_PLUGINS=%MHW_GAME_DIR%\nativePC\plugins"
    if not defined MHW_GAME_DIR (
        set "GAME_PLUGINS=%ProgramFiles(x86)%\Steam\steamapps\common\Monster Hunter World\nativePC\plugins"
    )
    if exist "!GAME_PLUGINS!" (
        copy /y "build\mhw_ally.dll" "!GAME_PLUGINS!\mhw_ally.dll" >nul
        echo [DEPLOY] Deployed mhw_ally.dll to "!GAME_PLUGINS!"
    ) else (
        echo [WARN] Game plugin directory not found: "!GAME_PLUGINS!"
    )
)

endlocal
exit /b 0
