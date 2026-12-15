@echo off
REM Rebuild one target with ninja in an existing build tree (no reconfigure).
REM Log file: out\logs\ninja_run.log
REM
REM Usage: run_ninja.bat [target] [Release|Debug]
REM        target defaults to verify_hikcamera, config to Release
REM        A bare config name is accepted too: run_ninja.bat Debug

setlocal EnableDelayedExpansion

set "AOI_ROOT=%~dp0"
if "%AOI_ROOT:~-1%"=="\" set "AOI_ROOT=%AOI_ROOT:~0,-1%"

set "TARGET=%~1"
set "CONFIG=%~2"
if /I "!TARGET!"=="Release" set "CONFIG=Release"
if /I "!TARGET!"=="Debug" set "CONFIG=Debug"
if /I "!TARGET!"=="Release" set "TARGET="
if /I "!TARGET!"=="Debug" set "TARGET="
if "%TARGET%"=="" set "TARGET=verify_hikcamera"
if "%CONFIG%"=="" set "CONFIG=Release"
set "BUILD_DIR=%AOI_ROOT%\out\build\x64-%CONFIG%"
set "LOG_DIR=%AOI_ROOT%\out\logs"
if not exist "%LOG_DIR%" mkdir "%LOG_DIR%"
set "BUILD_LOG=%LOG_DIR%\ninja_run.log"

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
set "NINJA=!VS_DIR!\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe"
if not exist "!NINJA!" for /f "delims=" %%i in ('where ninja 2^>nul') do if "!NINJA!"=="" set "NINJA=%%i"
if not exist "!NINJA!" (
    echo [ERROR] ninja.exe not found.
    exit /b 1
)
if not exist "!BUILD_DIR!\CMakeCache.txt" (
    echo [ERROR] no build tree at "!BUILD_DIR!" - run build.bat %CONFIG% first.
    exit /b 1
)

call "!VCVARS!" > nul 2>&1

echo === BUILD %TARGET% %DATE% %TIME% === > "%BUILD_LOG%"
echo Out: !BUILD_DIR! >> "%BUILD_LOG%"
"!NINJA!" -C "!BUILD_DIR!" %TARGET% >> "%BUILD_LOG%" 2>&1
set "RC=!ERRORLEVEL!"
echo === EXIT: !RC! %DATE% %TIME% === >> "%BUILD_LOG%"
if not "!RC!"=="0" (
    echo [ERROR] Build failed - see "%BUILD_LOG%"
    exit /b !RC!
)
echo === Done: %TARGET%
endlocal
exit /b 0
