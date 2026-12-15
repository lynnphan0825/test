@echo off
REM Build helper for AoiSystem.
REM
REM Uses the Ninja generator (single-config) so the binary lands at
REM   out\build\x64-<Config>\app\aoi_app.exe
REM which is the SAME directory Visual Studio's CMakeSettings.json uses, so a
REM VS build / F5 picks up the same artifacts.
REM
REM Usage: build.bat [Release|Debug]        (default: Release)
REM
REM Optional backends (auto-detected when the SDK is installed):
REM   AOI_MOCK_MODE=1  - mock backends, needs no vendor SDK
REM   MVS_ROOT         - Hikrobot MVS SDK root (HikCamera)
REM   ADLINK_ROOT      - ADLINK APS SDK root (motion)
REM
REM Nothing machine-specific is hardcoded: the source root is the folder this
REM script lives in, Visual Studio is found via vswhere (any edition), Qt 6 kit
REM is the newest C:\Qt\6.*\msvc2022_64 (or CMAKE_PREFIX_PATH when set).

setlocal EnableDelayedExpansion

REM ---- Source root = folder containing this script ----
set "AOI_ROOT=%~dp0"
if "%AOI_ROOT:~-1%"=="\" set "AOI_ROOT=%AOI_ROOT:~0,-1%"

set "CONFIG=%~1"
if "%CONFIG%"=="" set "CONFIG=Release"

set "BUILD_DIR=%AOI_ROOT%\out\build\x64-%CONFIG%"
set "LOG_DIR=%AOI_ROOT%\out\logs"
if not exist "%LOG_DIR%" mkdir "%LOG_DIR%"

REM ---- Locate Visual Studio (any edition / version) ----
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VS_DIR="
if exist "%VSWHERE%" (
    for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -prerelease -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS_DIR=%%i"
    if "!VS_DIR!"=="" (
        for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -prerelease -property installationPath`) do set "VS_DIR=%%i"
    )
)
if "!VS_DIR!"=="" (
    echo [ERROR] Visual Studio with the C++ toolset was not found.
    echo         Install "Desktop development with C++" or set up vcvars64.bat manually.
    exit /b 1
)
echo === Visual Studio: !VS_DIR!

set "VCVARS=!VS_DIR!\VC\Auxiliary\Build\vcvars64.bat"
set "CMAKE=!VS_DIR!\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
set "NINJA=!VS_DIR!\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe"
if not exist "!CMAKE!" set "CMAKE="
if not exist "!NINJA!" set "NINJA="
if "!CMAKE!"=="" (
    for /f "delims=" %%i in ('where cmake 2^>nul') do if "!CMAKE!"=="" set "CMAKE=%%i"
)
if "!NINJA!"=="" (
    for /f "delims=" %%i in ('where ninja 2^>nul') do if "!NINJA!"=="" set "NINJA=%%i"
)
if "!CMAKE!"=="" (
    echo [ERROR] cmake.exe not found. Add Visual Studio's CMake tools to the install.
    exit /b 1
)
if "!NINJA!"=="" (
    echo [ERROR] ninja.exe not found. Add Visual Studio's CMake tools to the install.
    exit /b 1
)
if not exist "!VCVARS!" (
    echo [ERROR] vcvars64.bat not found at !VCVARS!
    echo         Install the MSVC x64 build tools.
    exit /b 1
)

REM ---- Locate Qt 6 (msvc2022_64 kit) ----
set "QT_DIR="
if not "!CMAKE_PREFIX_PATH!"=="" (
    if exist "!CMAKE_PREFIX_PATH!\bin\windeployqt.exe" set "QT_DIR=!CMAKE_PREFIX_PATH!"
)
if "!QT_DIR!"=="" (
    for /f "delims=" %%d in ('dir /b /ad /o-n "C:\Qt\6.*" 2^>nul') do (
        if "!QT_DIR!"=="" if exist "C:\Qt\%%d\msvc2022_64\bin\windeployqt.exe" set "QT_DIR=C:\Qt\%%d\msvc2022_64"
    )
)
if "!QT_DIR!"=="" (
    echo [ERROR] Qt 6 msvc2022_64 kit not found under C:\Qt\6.*
    echo         Set it explicitly, e.g.:
    echo             set "CMAKE_PREFIX_PATH=D:\Qt\6.8.3\msvc2022_64"
    exit /b 1
)
set "WINDEPLOYQT=!QT_DIR!\bin\windeployqt.exe"
echo === Qt: !QT_DIR!

REM ---- AOI_MOCK_MODE - use mock backends (laptop-safe build, no SDK) ----
set "AOI_MOCK_FLAGS="
if /I "!AOI_MOCK_MODE!"=="1" (
    set "AOI_MOCK_FLAGS=-DAOI_MOCK_MODE=ON"
    echo === MOCK MODE ENABLED (no SDK needed) ===
)

REM ---- HikCamera (Hikrobot MVS SDK) - enabled when MVS_ROOT is set/installed ----
set "AOI_WITH_HIKROBOT_FLAGS="
if not "!MVS_ROOT!"=="" (
    if exist "!MVS_ROOT!\Development\Includes\MvCameraControl.h" (
        set "AOI_WITH_HIKROBOT_FLAGS=-DAOI_WITH_HIKROBOT=ON -DAOI_MVS_ROOT=!MVS_ROOT!"
        echo === HikCamera ENABLED with MVS SDK at !MVS_ROOT! ===
    ) else (
        echo [WARN] MVS_ROOT set but Development\Includes\MvCameraControl.h not found
        echo [WARN] HikCamera DISABLED
    )
)
if "!AOI_WITH_HIKROBOT_FLAGS!"=="" (
    for %%m in ("C:\Program Files (x86)\MVS" "C:\Program Files\MVS") do (
        if "!AOI_WITH_HIKROBOT_FLAGS!"=="" if exist "%%~m\Development\Includes\MvCameraControl.h" (
            set "MVS_ROOT=%%~m"
            set "AOI_WITH_HIKROBOT_FLAGS=-DAOI_WITH_HIKROBOT=ON -DAOI_MVS_ROOT=%%~m"
            echo === HikCamera AUTO-DETECTED at %%~m ===
        )
    )
)

REM ---- ADLINK motion (APS SDK) - enabled when ADLINK_ROOT is set ----
set "AOI_WITH_ADLINK_FLAGS="
if not "!ADLINK_ROOT!"=="" (
    if exist "!ADLINK_ROOT!\ADLINK\APS Library\Include\APS168.h" (
        set "AOI_WITH_ADLINK_FLAGS=-DAOI_WITH_ADLINK=ON -DAOI_ADLINK_ROOT=!ADLINK_ROOT!"
        echo === ADLINK ENABLED with SDK at !ADLINK_ROOT! ===
    ) else (
        echo [WARN] ADLINK_ROOT set but APS168.h not found
        echo [WARN] ADLINK DISABLED
    )
)

call "!VCVARS!" > nul
if errorlevel 1 (
    echo [ERROR] vcvars64.bat failed
    exit /b 1
)

REM ---- Reconfigure when backend options changed since the last configure ----
set "NEEDS_CLEAN=0"
if exist "!BUILD_DIR!\CMakeCache.txt" (
    if not "!AOI_WITH_HIKROBOT_FLAGS!"=="" (
        findstr /C:"AOI_WITH_HIKROBOT:BOOL=ON" "!BUILD_DIR!\CMakeCache.txt" >nul || set "NEEDS_CLEAN=1"
    ) else (
        findstr /C:"AOI_WITH_HIKROBOT:BOOL=ON" "!BUILD_DIR!\CMakeCache.txt" >nul && set "NEEDS_CLEAN=1"
    )
    if not "!AOI_WITH_ADLINK_FLAGS!"=="" (
        findstr /C:"AOI_WITH_ADLINK:BOOL=ON" "!BUILD_DIR!\CMakeCache.txt" >nul || set "NEEDS_CLEAN=1"
    ) else (
        findstr /C:"AOI_WITH_ADLINK:BOOL=ON" "!BUILD_DIR!\CMakeCache.txt" >nul && set "NEEDS_CLEAN=1"
    )
    if not "!AOI_MOCK_FLAGS!"=="" (
        findstr /C:"AOI_MOCK_MODE:BOOL=ON" "!BUILD_DIR!\CMakeCache.txt" >nul || set "NEEDS_CLEAN=1"
    ) else (
        findstr /C:"AOI_MOCK_MODE:BOOL=ON" "!BUILD_DIR!\CMakeCache.txt" >nul && set "NEEDS_CLEAN=1"
    )
)
if "!NEEDS_CLEAN!"=="1" (
    echo === Reconfiguring for backend change ===
    rmdir /S /Q "!BUILD_DIR!"
)

if not exist "!BUILD_DIR!\CMakeCache.txt" (
    echo === First-time configure: !BUILD_DIR! ===
    "!CMAKE!" -S "!AOI_ROOT!" -B "!BUILD_DIR!" -G "Ninja" ^
        -DCMAKE_MAKE_PROGRAM="!NINJA!" ^
        -DCMAKE_PREFIX_PATH="!QT_DIR!" ^
        -DCMAKE_BUILD_TYPE=!CONFIG! ^
        -DAOI_BUILD_TESTS=ON -DAOI_BUILD_APP=ON ^
        !AOI_MOCK_FLAGS! ^
        !AOI_WITH_HIKROBOT_FLAGS! ^
        !AOI_WITH_ADLINK_FLAGS!
    if errorlevel 1 (
        echo [ERROR] CMake configure failed
        exit /b 1
    )
) else (
    echo === Cache exists, building incrementally ===
)

echo === Building %CONFIG% ===
REM NINJA_JOBS overrides parallelism if MSVC runs out of heap (fatal error C1060).
if "%NINJA_JOBS%"=="" set "NINJA_JOBS=2"
"!NINJA!" -C "!BUILD_DIR!" -j %NINJA_JOBS%
if errorlevel 1 (
    echo [ERROR] Build failed
    exit /b 1
)

if not exist "!BUILD_DIR!\app\aoi_app.exe" (
    echo [ERROR] aoi_app.exe missing after build
    exit /b 1
)

echo === Deploying Qt DLLs ===
set "QT_DEPLOY_CFG=--release"
if /I "%CONFIG%"=="Debug" set "QT_DEPLOY_CFG=--debug"
"!WINDEPLOYQT!" !QT_DEPLOY_CFG! --no-translations --no-system-d3d-compiler --no-opengl-sw ^
    "!BUILD_DIR!\app\aoi_app.exe"
if errorlevel 1 (
    echo [WARN] windeployqt had warnings
)

echo === Done ===
echo Binary: !BUILD_DIR!\app\aoi_app.exe
if not "!MVS_ROOT!"=="" echo HikCamera: ENABLED (!MVS_ROOT!)
if not "!ADLINK_ROOT!"=="" echo ADLINK: ENABLED (!ADLINK_ROOT!)
if not "!AOI_MOCK_FLAGS!"=="" echo MOCK: ENABLED
endlocal
exit /b 0
