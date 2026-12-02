@echo off
REM Rebuild AoiSystem on the production PC with Hikrobot MVS SDK enabled.
REM
REM Pre-requisites:
REM   1. Install Hikrobot MVS SDK to default path (C:\Program Files (x86)\MVS\)
REM      or anywhere else; pass the path via MVS_ROOT env var.
REM   2. Install Visual Studio 2022 Community (any edition with C++ workload).
REM   3. Install Qt 6.8.3 (or matching version) to C:\Qt\6.8.3\msvc2022_64\.
REM
REM Run from a Developer Command Prompt for VS 2022:
REM   cd <this-folder>
REM   build_production.bat
REM
REM After build, run windeployqt to gather Qt DLLs, then launch the exe.

setlocal

set "AOI_ROOT=%~dp0"
set "BUILD_DIR=%AOI_ROOT%build"
set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
set "CMAKE=C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
set "WINDEPLOYQT=C:\Qt\6.8.3\msvc2022_64\bin\windeployqt.exe"

if not "%MVS_ROOT%"=="" (
    set "MVS_PATH=%MVS_ROOT%"
) else if exist "C:\Program Files (x86)\MVS" (
    set "MVS_PATH=C:\Program Files (x86)\MVS"
) else if exist "C:\Program Files\MVS" (
    set "MVS_PATH=C:\Program Files\MVS"
) else (
    echo [ERROR] Hikrobot MVS SDK not found. Install MVS first, or set MVS_ROOT.
    echo         Default install path is C:\Program Files ^(x86^)\MVS\
    exit /b 1
)

call "%VCVARS%" >nul
if errorlevel 1 (
    echo [ERROR] vcvars64.bat failed - install Visual Studio 2022 first.
    exit /b 1
)

if not exist "%Qt_DIR%\lib\cmake\Qt6\Qt6Config.cmake" (
    if exist "C:\Qt\6.8.3\msvc2022_64\lib\cmake\Qt6\Qt6Config.cmake" (
        set "Qt6_DIR=C:\Qt\6.8.3\msvc2022_64\lib\cmake\Qt6"
    ) else (
        echo [ERROR] Qt 6.8.3 not found at C:\Qt\6.8.3\msvc2022_64\
        exit /b 1
    )
)

echo === Configuring with MVS SDK at %MVS_PATH% ===
"%CMAKE%" -S "%AOI_ROOT%" -B "%BUILD_DIR%" -G "Visual Studio 17 2022" -A x64 ^
    -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64" ^
    -DCMAKE_BUILD_TYPE=Release ^
    -DAOI_BUILD_TESTS=ON -DAOI_BUILD_APP=ON ^
    -DAOI_WITH_HIKROBOT=ON ^
    -DAOI_MVS_ROOT="%MVS_PATH%"
if errorlevel 1 exit /b 1

echo === Building Release ===
"%CMAKE%" --build "%BUILD_DIR%" --config Release --parallel
if errorlevel 1 exit /b 1

echo === Deploying Qt runtime ===
"%WINDEPLOYQT%" --release --no-translations --no-system-d3d-compiler --no-opengl-sw ^
    "%BUILD_DIR%\app\Release\aoi_app.exe"

echo.
echo === Done ===
echo Binary: %BUILD_DIR%\app\Release\aoi_app.exe
echo.
echo Launch:
echo   cd /d %BUILD_DIR%\app\Release
echo   aoi_app.exe
echo.
echo Verify HikCamera is active:
echo   1. Toggle Dev/Prod on the toolbar.
echo   2. In Prod mode, open Settings, set Connection = gigE.
echo   3. Click Apply. FrameThread restarts with HikCamera.
echo   4. Logs in DiagnosticsPage should show MV_CC_Initialize success.
endlocal
