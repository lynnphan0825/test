@echo off
REM Build the unit-test executables (no app build, no Qt deploy).
REM Log file: out\logs\tests_build.log
REM
REM Usage: build_tests.bat [Release|Debug]     (default: Release)

setlocal EnableDelayedExpansion

set "AOI_ROOT=%~dp0"
if "%AOI_ROOT:~-1%"=="\" set "AOI_ROOT=%AOI_ROOT:~0,-1%"
set "CONFIG=%~1"
if "%CONFIG%"=="" set "CONFIG=Release"
set "BUILD_DIR=%AOI_ROOT%\out\build\x64-%CONFIG%"
set "LOG_DIR=%AOI_ROOT%\out\logs"
if not exist "%LOG_DIR%" mkdir "%LOG_DIR%"
set "BUILD_LOG=%LOG_DIR%\tests_build.log"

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

call "!VCVARS!" > nul 2>&1
if errorlevel 1 (
    echo [ERROR] vcvars64.bat failed.
    exit /b 1
)

echo === BUILD TESTS %DATE% %TIME% === > "%BUILD_LOG%"
echo Config: %CONFIG% >> "%BUILD_LOG%"
echo Out:    !BUILD_DIR! >> "%BUILD_LOG%"

if not exist "!BUILD_DIR!\CMakeCache.txt" (
    echo === First-time configure >> "%BUILD_LOG%"
    "!CMAKE!" -S "!AOI_ROOT!" -B "!BUILD_DIR!" -G "Ninja" ^
        -DCMAKE_MAKE_PROGRAM="!NINJA!" ^
        -DCMAKE_BUILD_TYPE=%CONFIG% ^
        -DAOI_BUILD_TESTS=ON -DAOI_BUILD_APP=ON >> "%BUILD_LOG%" 2>&1
    if errorlevel 1 (
        echo [ERROR] CMake configure failed - see "%BUILD_LOG%"
        exit /b 1
    )
)

"!CMAKE!" --build "!BUILD_DIR!" --config %CONFIG% --parallel --target aoi_tests test_productdata test_oeecounter test_applogger test_inspectionrunner test_recipe test_textrules test_toast verify_hikcamera verify_hikcamera_integration test_inkrules test_templatematcher test_cyclestats >> "%BUILD_LOG%" 2>&1
set "RC=!ERRORLEVEL!"
echo === EXIT: !RC! %DATE% %TIME% === >> "%BUILD_LOG%"
if not "!RC!"=="0" (
    echo [ERROR] Build failed - see "%BUILD_LOG%"
    exit /b !RC!
)
echo === Done: test binaries in !BUILD_DIR!\tests
endlocal
exit /b 0
