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

ml64.exe /nologo /c /WX /Fo"build\ally_presentation_x64.obj" "src\ally_presentation_x64.asm"
if errorlevel 1 exit /b 1

echo [BUILD] Compiling mhw_ally.dll ...
cl.exe /nologo /std:c++17 /O2 /GL /GR- /MT /EHsc /W4 /WX /utf-8 /DUNICODE /D_UNICODE /I"include" /I"src" ^
    "src\dllmain.cpp" ^
    "src\log.cpp" ^
    "src\hook_engine.cpp" ^
    "src\ally_state.cpp" ^
    "src\player_context.cpp" ^
    "src\ally_pouch.cpp" ^
    "src\ally_input.cpp" ^
    "src\ally_interact.cpp" ^
    "src\ally_fishing.cpp" ^
    "src\ally_hud.cpp" ^
    "src\ally_fade.cpp" ^
    "src\ally_object_scope.cpp" ^
    "src\ally_presentation.cpp" ^
    "src\ally_time.cpp" ^
    "build\ally_presentation_x64.obj" ^
    "src\ally_sim.cpp" ^
    "src\ally_lifecycle.cpp" ^
    "src\ally_loadout.cpp" ^
    "src\game_hooks.cpp" ^
    "src\world_delivery.cpp" ^
    "src\overlay_ui.cpp" ^
    "src\ally_api.cpp" ^
    /Fe:"build\mhw_ally.dll" ^
    /Fo:build\ ^
    /LD ^
    /link /INCREMENTAL:NO /OPT:REF /OPT:ICF kernel32.lib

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
