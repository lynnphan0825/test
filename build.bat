@echo off
REM Build helper for AoiSystem MVP. Uses Ninja generator (single-config,
REM matches CMakeSettings.json intent and puts aoi_app.exe directly at
REM out/build/<config>/app/aoi_app.exe so Visual Studio F5 works).
REM
REM Usage: build.bat [Release|Debug]   (default: Release)
REM
REM Optional: enable HikCamera (Hikrobot MVS SDK) by setting MVS_ROOT:
REM   set MVS_ROOT=D:\Users\LYNN_PHAN\Desktop\AOI\MVS
REM   build.bat

setlocal

set "CONFIG=%~1"
if "%CONFIG%"=="" set "CONFIG=Release"

set "AOI_ROOT=C:\Users\LYNN_PHAN\Desktop\opencode_project\AoiSystem"
set "BUILD_DIR=%AOI_ROOT%\out\build\x64-%CONFIG%"
set "QT_DIR=C:\Qt\6.8.3\msvc2022_64"
set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
set "CMAKE=C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
set "NINJA=C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe"
set "WINDEPLOYQT=%QT_DIR%\bin\windeployqt.exe"

REM AOI_MOCK_MODE - use mock backends (laptop-safe build, no SDK)
set "AOI_MOCK_FLAGS="
if not "%AOI_MOCK_MODE%"=="" (
    if /I "%AOI_MOCK_MODE%"=="1" (
        set "AOI_MOCK_FLAGS=-DAOI_MOCK_MODE=ON"
        echo === MOCK MODE ENABLED (no SDK needed) ===
    )
)

REM HikCamera (Hikrobot MVS SDK) - optional, enabled when MVS_ROOT is set
set "AOI_WITH_HIKROBOT_FLAGS="
if not "%MVS_ROOT%"=="" (
    if exist "%MVS_ROOT%\Development\Includes\MvCameraControl.h" (
        set "AOI_WITH_HIKROBOT_FLAGS=-DAOI_WITH_HIKROBOT=ON -DAOI_MVS_ROOT=%MVS_ROOT%"
        echo === HikCamera ENABLED with MVS SDK at %MVS_ROOT% ===
    ) else (
        echo [WARN] MVS_ROOT set but Development\Includes\MvCameraControl.h not found
        echo [WARN] HikCamera DISABLED
    )
)

REM Auto-detect MVS SDK at laptop default copy if MVS_ROOT was not set or invalid.
REM Lets `build.bat` produce a HikCamera-capable binary on the dev laptop
REM without requiring the user to set MVS_ROOT manually each time.
if "%AOI_WITH_HIKROBOT_FLAGS%"=="" (
    if exist "D:\Users\LYNN_PHAN\Desktop\AOI\MVS\Development\Includes\MvCameraControl.h" (
        set "MVS_ROOT=D:\Users\LYNN_PHAN\Desktop\AOI\MVS"
        set "AOI_WITH_HIKROBOT_FLAGS=-DAOI_WITH_HIKROBOT=ON -DAOI_MVS_ROOT=%MVS_ROOT%"
        echo === HikCamera AUTO-DETECTED at %MVS_ROOT% ===
    )
)

REM ADLINK motion (APS SDK) - optional, enabled when ADLINK_ROOT is set
set "AOI_WITH_ADLINK_FLAGS="
if not "%ADLINK_ROOT%"=="" (
    if exist "%ADLINK_ROOT%\ADLINK\APS Library\Include\APS168.h" (
        set "AOI_WITH_ADLINK_FLAGS=-DAOI_WITH_ADLINK=ON -DAOI_ADLINK_ROOT=%ADLINK_ROOT%"
        echo === ADLINK ENABLED with SDK at %ADLINK_ROOT% ===
    ) else (
        echo [WARN] ADLINK_ROOT set but APS168.h not found
        echo [WARN] ADLINK DISABLED
    )
)

call "%VCVARS%" > nul
if errorlevel 1 (
    echo [ERROR] vcvars64.bat failed
    exit /b 1
)

REM If HikCamera or ADLINK flags changed since last configure, clean and reconfigure.
set "NEEDS_CLEAN=0"
if not "%AOI_WITH_HIKROBOT_FLAGS%"=="" (
    if exist "%BUILD_DIR%\CMakeCache.txt" (
        findstr /C:"AOI_WITH_HIKROBOT:BOOL=ON" "%BUILD_DIR%\CMakeCache.txt" >nul
        if errorlevel 1 set "NEEDS_CLEAN=1"
    )
) else (
    if exist "%BUILD_DIR%\CMakeCache.txt" (
        findstr /C:"AOI_WITH_HIKROBOT:BOOL=ON" "%BUILD_DIR%\CMakeCache.txt" >nul
        if not errorlevel 1 set "NEEDS_CLEAN=1"
    )
)
if not "%AOI_WITH_ADLINK_FLAGS%"=="" (
    if exist "%BUILD_DIR%\CMakeCache.txt" (
        findstr /C:"AOI_WITH_ADLINK:BOOL=ON" "%BUILD_DIR%\CMakeCache.txt" >nul
        if errorlevel 1 set "NEEDS_CLEAN=1"
    )
) else (
    if exist "%BUILD_DIR%\CMakeCache.txt" (
        findstr /C:"AOI_WITH_ADLINK:BOOL=ON" "%BUILD_DIR%\CMakeCache.txt" >nul
        if not errorlevel 1 set "NEEDS_CLEAN=1"
    )
)
REM Also detect MOCK_MODE changes
if not "%AOI_MOCK_FLAGS%"=="" (
    if exist "%BUILD_DIR%\CMakeCache.txt" (
        findstr /C:"AOI_MOCK_MODE:BOOL=ON" "%BUILD_DIR%\CMakeCache.txt" >nul
        if errorlevel 1 set "NEEDS_CLEAN=1"
    )
) else (
    if exist "%BUILD_DIR%\CMakeCache.txt" (
        findstr /C:"AOI_MOCK_MODE:BOOL=ON" "%BUILD_DIR%\CMakeCache.txt" >nul
        if not errorlevel 1 set "NEEDS_CLEAN=1"
    )
)
if "%NEEDS_CLEAN%"=="1" (
    echo === Reconfiguring for backend change ===
    rmdir /S /Q "%BUILD_DIR%"
)

if not exist "%BUILD_DIR%\CMakeCache.txt" (
    echo === First-time configure: %BUILD_DIR% ===
    "%CMAKE%" -S "%AOI_ROOT%" -B "%BUILD_DIR%" -G "Ninja" ^
        -DCMAKE_PREFIX_PATH="%QT_DIR%" ^
        -DCMAKE_BUILD_TYPE=%CONFIG% ^
        -DAOI_BUILD_TESTS=ON -DAOI_BUILD_APP=ON ^
        %AOI_MOCK_FLAGS% ^
        %AOI_WITH_HIKROBOT_FLAGS% ^
        %AOI_WITH_ADLINK_FLAGS%
    if errorlevel 1 (
        echo [ERROR] CMake configure failed
        exit /b 1
    )
) else (
    echo === Cache exists, building incrementally ===
)

echo === Building %CONFIG% ===
REM Use NINJA_JOBS env var to override default parallelism if MSVC runs
REM out of heap (fatal error C1060). Default to 2 jobs for stability.
if "%NINJA_JOBS%"=="" set "NINJA_JOBS=2"
"%NINJA%" -C "%BUILD_DIR%" -j %NINJA_JOBS%
if errorlevel 1 (
    echo [ERROR] Build failed
    exit /b 1
)

if not exist "%BUILD_DIR%\app\aoi_app.exe" (
    echo [ERROR] aoi_app.exe missing after build
    exit /b 1
)

echo === Deploying Qt DLLs ===
"%WINDEPLOYQT%" --release --no-translations --no-system-d3d-compiler --no-opengl-sw ^
    "%BUILD_DIR%\app\aoi_app.exe"
if errorlevel 1 (
    echo [WARN] windeployqt had warnings
)

echo === Done ===
echo Binary: %BUILD_DIR%\app\aoi_app.exe
if not "%MVS_ROOT%"=="" echo HikCamera: ENABLED
if not "%ADLINK_ROOT%"=="" echo ADLINK: ENABLED
if not "%AOI_MOCK_FLAGS%"=="" echo MOCK: ENABLED
endlocal
