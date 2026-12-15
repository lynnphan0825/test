@echo off
REM Configure (only when needed) and build the aoi_app target only.
REM Log file: out\logs\app_build.log
REM
REM Usage: build_app_only.bat [Release|Debug]   (default: Release)

setlocal EnableDelayedExpansion

set "AOI_ROOT=%~dp0"
if "%AOI_ROOT:~-1%"=="\" set "AOI_ROOT=%AOI_ROOT:~0,-1%"
set "CONFIG=%~1"
if "%CONFIG%"=="" set "CONFIG=Release"
set "BUILD_DIR=%AOI_ROOT%\out\build\x64-%CONFIG%"
set "LOG_DIR=%AOI_ROOT%\out\logs"
if not exist "%LOG_DIR%" mkdir "%LOG_DIR%"
set "LOG=%LOG_DIR%\app_build.log"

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
    exit /b 1
)
set "VCVARS=!VS_DIR!\VC\Auxiliary\Build\vcvars64.bat"
set "CMAKE=!VS_DIR!\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
set "NINJA=!VS_DIR!\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe"
if not exist "!CMAKE!" for /f "delims=" %%i in ('where cmake 2^>nul') do if "!CMAKE!"=="" set "CMAKE=%%i"
if not exist "!NINJA!" for /f "delims=" %%i in ('where ninja 2^>nul') do if "!NINJA!"=="" set "NINJA=%%i"
if not exist "!CMAKE!" (
    echo [ERROR] cmake.exe not found.
    exit /b 1
)

REM Qt 6 kit - needed for the first configure only.
set "QT_DIR="
if not "!CMAKE_PREFIX_PATH!"=="" (
    if exist "!CMAKE_PREFIX_PATH!\bin\windeployqt.exe" set "QT_DIR=!CMAKE_PREFIX_PATH!"
)
if "!QT_DIR!"=="" (
    for /f "delims=" %%d in ('dir /b /ad /o-n "C:\Qt\6.*" 2^>nul') do (
        if "!QT_DIR!"=="" if exist "C:\Qt\%%d\msvc2022_64\bin\windeployqt.exe" set "QT_DIR=C:\Qt\%%d\msvc2022_64"
    )
)

call "!VCVARS!" > nul 2>&1
if errorlevel 1 (
    echo [ERROR] vcvars64.bat failed.
    exit /b 1
)

echo === BUILD APP %DATE% %TIME% === > "%LOG%"
echo Config: %CONFIG% >> "%LOG%"
echo Out:    !BUILD_DIR! >> "%LOG%"

if not exist "!BUILD_DIR!\CMakeCache.txt" (
    echo === First-time configure >> "%LOG%"
    if "!QT_DIR!"=="" (
        echo [ERROR] Qt 6 msvc2022_64 kit not found; set CMAKE_PREFIX_PATH first.
        exit /b 1
    )
    "!CMAKE!" -S "!AOI_ROOT!" -B "!BUILD_DIR!" -G "Ninja" ^
        -DCMAKE_MAKE_PROGRAM="!NINJA!" ^
        -DCMAKE_PREFIX_PATH="!QT_DIR!" ^
        -DCMAKE_BUILD_TYPE=%CONFIG% >> "%LOG%" 2>&1
    if errorlevel 1 (
        echo RECONFIGURE_FAILED - see "%LOG%"
        exit /b 1
    )
)

REM aoi_app pulls in aoi_core/aoi_services/aoi_hal plus the aoi_assets sync target.
"!NINJA!" -C "!BUILD_DIR!" aoi_app >> "%LOG%" 2>&1
set "RC=!ERRORLEVEL!"
echo === EXIT: !RC! %DATE% %TIME% === >> "%LOG%"
if not "!RC!"=="0" (
    echo [ERROR] Build failed - see "%LOG%"
    exit /b !RC!
)
echo === Done: !BUILD_DIR!\app\aoi_app.exe
endlocal
exit /b 0
