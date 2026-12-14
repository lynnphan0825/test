@echo off
setlocal

set "AOI_ROOT=%~dp0"
if "%AOI_ROOT:~-1%"=="\" set "AOI_ROOT=%AOI_ROOT:~0,-1%"
set "BUILD_DIR=%AOI_ROOT%\build"
set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
set "WINDEPLOYQT=C:\Qt\6.8.3\msvc2022_64\bin\windeployqt.exe"

if not "%MVS_ROOT%"=="" (
    set "MVS_PATH=%MVS_ROOT%"
) else if exist "D:\Users\LYNN_PHAN\Desktop\AOI\MVS" (
    set "MVS_PATH=D:\Users\LYNN_PHAN\Desktop\AOI\MVS"
) else if exist "C:\Program Files (x86)\MVS" (
    set "MVS_PATH=C:\Program Files (x86)\MVS"
) else if exist "C:\Program Files\MVS" (
    set "MVS_PATH=C:\Program Files\MVS"
) else (
    echo [ERROR] Hikrobot MVS SDK not found.
    exit /b 1
)

call "%VCVARS%" >nul
if errorlevel 1 (
    echo [ERROR] vcvars64.bat failed.
    exit /b 1
)

echo === Configuring with MVS SDK at %MVS_PATH% ===
cmake -S "%AOI_ROOT%" -B "%BUILD_DIR%" -G "Visual Studio 17 2022" -A x64 ^
    -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64" ^
    -DCMAKE_BUILD_TYPE=Release ^
    -DAOI_BUILD_TESTS=ON -DAOI_BUILD_APP=ON ^
    -DAOI_WITH_HIKROBOT=ON ^
    -DAOI_MVS_ROOT="%MVS_PATH%"
if errorlevel 1 exit /b 1

echo === Building Release ===
cmake --build "%BUILD_DIR%" --config Release --parallel
if errorlevel 1 exit /b 1

echo === Deploying Qt runtime ===
"%WINDEPLOYQT%" --release --no-translations --no-system-d3d-compiler --no-opengl-sw ^
    "%BUILD_DIR%\app\Release\aoi_app.exe"

echo === Done ===
endlocal
