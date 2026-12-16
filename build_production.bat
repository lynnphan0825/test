@echo off
REM Build the production variant: Hikrobot MVS SDK ON, Visual Studio generator,
REM Release, then deploy the Qt runtime beside the exe.
REM
REM Requires the Hikrobot MVS SDK installed. Point MVS_ROOT at it explicitly if
REM it lives somewhere unusual; otherwise the usual install locations are probed.
REM
REM Usage: build_production.bat [MVS_SDK_ROOT]

setlocal EnableDelayedExpansion

set "AOI_ROOT=%~dp0"
if "%AOI_ROOT:~-1%"=="\" set "AOI_ROOT=%AOI_ROOT:~0,-1%"
set "BUILD_DIR=%AOI_ROOT%\build"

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
if not exist "!CMAKE!" for /f "delims=" %%i in ('where cmake 2^>nul') do if "!CMAKE!"=="" set "CMAKE=%%i"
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
    exit /b 1
)
set "WINDEPLOYQT=!QT_DIR!\bin\windeployqt.exe"

REM ---- Hikrobot MVS SDK ----
set "MVS_PATH="
if not "%~1"=="" if exist "%~1\Development\Includes\MvCameraControl.h" set "MVS_PATH=%~1"
if "!MVS_PATH!"=="" if not "!MVS_ROOT!"=="" if exist "!MVS_ROOT!\Development\Includes\MvCameraControl.h" set "MVS_PATH=!MVS_ROOT!"
if "!MVS_PATH!"=="" (
    for %%P in (
        "C:\Program Files (x86)\MVS"
        "C:\Program Files\MVS"
    ) do (
        if "!MVS_PATH!"=="" if exist "%%~P\Development\Includes\MvCameraControl.h" set "MVS_PATH=%%~P"
    )
)
if "!MVS_PATH!"=="" (
    echo [ERROR] Hikrobot MVS SDK not found.
    echo         Install it, or pass the SDK root: build_production.bat "D:\MVS"
    exit /b 1
)
echo === MVS SDK: !MVS_PATH!

call "!VCVARS!" >nul
if errorlevel 1 (
    echo [ERROR] vcvars64.bat failed.
    exit /b 1
)

echo === Configuring with MVS SDK at !MVS_PATH! ===
"!CMAKE!" -S "!AOI_ROOT!" -B "!BUILD_DIR!" -G "Visual Studio 17 2022" -A x64 ^
    -DCMAKE_PREFIX_PATH="!QT_DIR!" ^
    -DAOI_BUILD_TESTS=ON -DAOI_BUILD_APP=ON ^
    -DAOI_WITH_HIKROBOT=ON ^
    -DAOI_MVS_ROOT="!MVS_PATH!"
if errorlevel 1 exit /b 1

echo === Building Release ===
"!CMAKE!" --build "!BUILD_DIR!" --config Release --parallel
if errorlevel 1 exit /b 1

echo === Deploying Qt runtime ===
"!WINDEPLOYQT!" --release --no-translations --no-system-d3d-compiler --no-opengl-sw ^
    "!BUILD_DIR!\app\Release\aoi_app.exe"
if errorlevel 1 (
    echo [WARN] windeployqt had warnings
)

echo === Done ===
echo Binary: !BUILD_DIR!\app\Release\aoi_app.exe
echo Package with: deploy.bat Release build\app
endlocal
exit /b 0
