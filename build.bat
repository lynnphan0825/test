@echo off
REM Build helper for AoiSystem MVP
REM Usage: build.bat [Release|Debug]   (default: Release)

setlocal

set "CONFIG=%~1"
if "%CONFIG%"=="" set "CONFIG=Release"

set "AOI_ROOT=C:\Users\LYNN_PHAN\Desktop\opencode_project\AoiSystem"
set "BUILD_DIR=%AOI_ROOT%\out\build\x64-%CONFIG%"
set "QT_DIR=C:\Qt\6.8.3\msvc2022_64"
set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
set "CMAKE=C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
set "WINDEPLOYQT=%QT_DIR%\bin\windeployqt.exe"

call "%VCVARS%" >nul
if errorlevel 1 (
    echo [ERROR] vcvars64.bat failed
    exit /b 1
)

if not exist "%BUILD_DIR%\CMakeCache.txt" (
    echo === First-time configure: %BUILD_DIR% ===
    "%CMAKE%" -S "%AOI_ROOT%" -B "%BUILD_DIR%" -G "Visual Studio 17 2022" -A x64 ^
        -DCMAKE_PREFIX_PATH="%QT_DIR%" ^
        -DCMAKE_BUILD_TYPE=%CONFIG% ^
        -DAOI_BUILD_TESTS=ON -DAOI_BUILD_APP=ON
    if errorlevel 1 (
        echo [ERROR] CMake configure failed
        exit /b 1
    )
)

echo === Building %CONFIG% ===
"%CMAKE%" --build "%BUILD_DIR%" --config %CONFIG% --parallel
if errorlevel 1 (
    echo [ERROR] Build failed
    exit /b 1
)

echo === Deploying Qt DLLs ===
"%WINDEPLOYQT%" --release --no-translations --no-system-d3d-compiler --no-opengl-sw ^
    "%BUILD_DIR%\app\%CONFIG%\aoi_app.exe"
if errorlevel 1 (
    echo [WARN] windeployqt had warnings
)

echo === Done ===
echo Binary: %BUILD_DIR%\app\%CONFIG%\aoi_app.exe
endlocal
