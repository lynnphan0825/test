@echo off
REM Force a CMake reconfigure, then rebuild every test target.
REM Log file: out\logs\reconf.log
REM
REM Usage: reconf_and_build.bat [Release|Debug]   (default: Release)

setlocal EnableDelayedExpansion

set "AOI_ROOT=%~dp0"
if "%AOI_ROOT:~-1%"=="\" set "AOI_ROOT=%AOI_ROOT:~0,-1%"
set "CONFIG=%~1"
if "%CONFIG%"=="" set "CONFIG=Release"
set "BUILD_DIR=%AOI_ROOT%\out\build\x64-%CONFIG%"
set "LOG_DIR=%AOI_ROOT%\out\logs"
if not exist "%LOG_DIR%" mkdir "%LOG_DIR%"
set "LOG=%LOG_DIR%\reconf.log"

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

REM Qt 6 kit (only needed when the tree has to be configured from scratch).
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

echo === RECONFIGURE %DATE% %TIME% === > "%LOG%"
set "QT_ARG="
if not "!QT_DIR!"=="" set "QT_ARG=-DCMAKE_PREFIX_PATH=!QT_DIR!"
"!CMAKE!" -S "!AOI_ROOT!" -B "!BUILD_DIR!" -G "Ninja" ^
    -DCMAKE_MAKE_PROGRAM="!NINJA!" !QT_ARG! -DCMAKE_BUILD_TYPE=%CONFIG% >> "%LOG%" 2>&1
if errorlevel 1 (
    echo CMAKE_RECONFIGURE_FAILED - see "%LOG%"
    exit /b 1
)

echo === BUILD TESTS === >> "%LOG%"
"!NINJA!" -C "!BUILD_DIR!" ^
    test_productdata test_oeecounter test_applogger test_inspectionrunner ^
    verify_hikcamera verify_hikcamera_integration >> "%LOG%" 2>&1
set "RC=!ERRORLEVEL!"
echo === EXIT: !RC! === >> "%LOG%"
if not "!RC!"=="0" (
    echo [ERROR] Build failed - see "%LOG%"
    exit /b !RC!
)
echo === Done ===
endlocal
exit /b 0
