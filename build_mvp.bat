@echo off
REM Quick MVP build: configure if needed, then build the aoi_app target only.
REM Log file: out\logs\mvp_build.log
REM
REM Usage: build_mvp.bat [Release|Debug]   (default: Release)
REM
REM Source root, Visual Studio and the Qt 6 kit are auto-detected, so this
REM works on any machine that has VS (any edition) + Qt 6 msvc2022_64.

setlocal EnableDelayedExpansion

set "AOI_ROOT=%~dp0"
if "%AOI_ROOT:~-1%"=="\" set "AOI_ROOT=%AOI_ROOT:~0,-1%"

set "CONFIG=%~1"
if "%CONFIG%"=="" set "CONFIG=Release"
set "BUILD_DIR=%AOI_ROOT%\out\build\x64-%CONFIG%"
set "LOG_DIR=%AOI_ROOT%\out\logs"
if not exist "%LOG_DIR%" mkdir "%LOG_DIR%"
set "BUILD_LOG=%LOG_DIR%\mvp_build.log"

REM ---- Visual Studio (any edition) ----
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

REM ---- Qt 6 kit ----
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
    echo         Set CMAKE_PREFIX_PATH to your Qt kit first.
    exit /b 1
)

call "!VCVARS!" > nul 2>&1
if errorlevel 1 (
    echo [ERROR] vcvars64.bat failed.
    exit /b 1
)

echo === START MVP BUILD %DATE% %TIME% === > "%BUILD_LOG%"
echo Config: %CONFIG% >> "%BUILD_LOG%"
echo Qt:     !QT_DIR! >> "%BUILD_LOG%"
echo Out:    !BUILD_DIR! >> "%BUILD_LOG%"

REM Configure on first run (or when the cache is missing) so the script never
REM depends on a pre-existing build tree.
if not exist "!BUILD_DIR!\CMakeCache.txt" (
    echo === First-time configure >> "%BUILD_LOG%"
    "!CMAKE!" -S "!AOI_ROOT!" -B "!BUILD_DIR!" -G "Ninja" ^
        -DCMAKE_MAKE_PROGRAM="!NINJA!" ^
        -DCMAKE_PREFIX_PATH="!QT_DIR!" ^
        -DCMAKE_BUILD_TYPE=%CONFIG% ^
        -DAOI_BUILD_APP=ON -DAOI_BUILD_TESTS=ON >> "%BUILD_LOG%" 2>&1
    if errorlevel 1 (
        echo [ERROR] CMake configure failed - see "%BUILD_LOG%"
        exit /b 1
    )
)

"!CMAKE!" --build "!BUILD_DIR!" --parallel --target aoi_app >> "%BUILD_LOG%" 2>&1
set "RC=!ERRORLEVEL!"
echo === EXIT: !RC! %DATE% %TIME% === >> "%BUILD_LOG%"

if not "!RC!"=="0" (
    echo [ERROR] Build failed - see "%BUILD_LOG%"
    exit /b !RC!
)
echo === Done: !BUILD_DIR!\app\aoi_app.exe
exit /b 0
