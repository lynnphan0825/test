@echo off
REM Run all AoiSystem unit tests. Used after a build to confirm nothing regressed.
REM
REM Usage: test_all.bat [Release|Debug]   (default: Release)

setlocal EnableDelayedExpansion

set "AOI_ROOT=%~dp0"
if "%AOI_ROOT:~-1%"=="\" set "AOI_ROOT=%AOI_ROOT:~0,-1%"
set "CONFIG=%~1"
if "%CONFIG%"=="" set "CONFIG=Release"
set "BUILD_DIR=%AOI_ROOT%\out\build\x64-%CONFIG%"
set "LOG_DIR=%AOI_ROOT%\out\logs"
if not exist "%LOG_DIR%" mkdir "%LOG_DIR%"
set "LOG=%LOG_DIR%\test_all.log"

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
set "CTEST=!VS_DIR!\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\ctest.exe"
if not exist "!CMAKE!" for /f "delims=" %%i in ('where cmake 2^>nul') do if "!CMAKE!"=="" set "CMAKE=%%i"
if not exist "!CTEST!" for /f "delims=" %%i in ('where ctest 2^>nul') do if "!CTEST!"=="" set "CTEST=%%i"
if not exist "!CMAKE!" (
    echo [ERROR] cmake.exe not found.
    exit /b 1
)
if not exist "!CTEST!" (
    echo [ERROR] ctest.exe not found.
    exit /b 1
)

REM Qt 6 kit: the tests load Qt6Core/Qt6Gui from here.
set "QT_DIR="
if not "!CMAKE_PREFIX_PATH!"=="" (
    if exist "!CMAKE_PREFIX_PATH!\bin\Qt6Core.dll" set "QT_DIR=!CMAKE_PREFIX_PATH!"
    if exist "!CMAKE_PREFIX_PATH!\bin\Qt6Cored.dll" set "QT_DIR=!CMAKE_PREFIX_PATH!"
)
if "!QT_DIR!"=="" (
    for /f "delims=" %%d in ('dir /b /ad /o-n "C:\Qt\6.*" 2^>nul') do (
        if "!QT_DIR!"=="" if exist "C:\Qt\%%d\msvc2022_64\bin\Qt6Core.dll" set "QT_DIR=C:\Qt\%%d\msvc2022_64"
    )
)

if not exist "!BUILD_DIR!\CMakeCache.txt" (
    echo [ERROR] no build tree at "!BUILD_DIR!" - run build.bat %CONFIG% first.
    exit /b 1
)

call "!VCVARS!" > nul 2>&1
if errorlevel 1 (
    echo [ERROR] vcvars64.bat failed.
    exit /b 1
)

echo === Building test executables ===
"!CMAKE!" --build "!BUILD_DIR!" --config %CONFIG% --parallel ^
    --target aoi_tests test_productdata test_oeecounter test_applogger ^
             test_inspectionrunner test_recipe test_textrules test_toast verify_hikcamera verify_hikcamera_integration ^
             test_inkrules test_templatematcher test_cyclestats >> "%LOG%" 2>&1
if errorlevel 1 (
    echo [FAIL] build failed - see "%LOG%"
    exit /b 1
)

REM Tests link Qt, but only app/ gets the windeployqt copy - so put the Qt bin
REM directory on PATH or every Qt test dies with 0xc0000135.
if not "!QT_DIR!"=="" set "PATH=!QT_DIR!\bin;!PATH!"

echo === Running ctest ===
"!CTEST!" --test-dir "!BUILD_DIR!" --output-on-failure -C %CONFIG%
if errorlevel 1 (
    echo [FAIL] one or more tests failed
    exit /b 1
)

echo === Done ===
endlocal
exit /b 0
