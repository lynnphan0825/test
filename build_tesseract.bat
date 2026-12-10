@echo off
REM Rebuild AoiSystem on the production PC with Tesseract OCR enabled.
REM
REM Pre-requisites:
REM   1. Hikrobot MVS SDK installed (set MVS_ROOT or default to C:\Program Files (x86)\MVS).
REM   2. Tesseract installed (set TESSERACT_PATH or default to C:\Tools\Tesseract-OCR).
REM      The Tesseract install must include the eng.traineddata file in
REM      <TESSERACT_PATH>\tessdata\.
REM   3. Visual Studio 2022 Community with C++ workload.
REM   4. Qt 6.8.3 installed to C:\Qt\6.8.3\msvc2022_64\.
REM
REM Run from a Developer Command Prompt for VS 2022:
REM   cd <this-folder>
REM   build_tesseract.bat
REM
REM Output binary: out\build\x64-Release\app\Release\aoi_app.exe

setlocal

set "AOI_ROOT=%~dp0"
set "BUILD_DIR=%AOI_ROOT%out\build\x64-Release"
set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
set "CMAKE=C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
set "WINDEPLOYQT=C:\Qt\6.8.3\msvc2022_64\bin\windeployqt.exe"

REM ---- Locate MVS SDK ----
if not "%MVS_ROOT%"=="" (
    set "MVS_PATH=%MVS_ROOT%"
) else if exist "C:\Program Files (x86)\MVS" (
    set "MVS_PATH=C:\Program Files (x86)\MVS"
) else if exist "C:\Program Files\MVS" (
    set "MVS_PATH=C:\Program Files\MVS"
) else (
    echo [ERROR] Hikrobot MVS SDK not found. Install MVS first, or set MVS_ROOT.
    exit /b 1
)

REM ---- Locate Tesseract ----
if not "%TESSERACT_PATH%"=="" (
    set "TESS_DIR=%TESSERACT_PATH%"
) else if exist "C:\Tools\Tesseract-OCR" (
    set "TESS_DIR=C:\Tools\Tesseract-OCR"
) else if exist "C:\Program Files\Tesseract-OCR" (
    set "TESS_DIR=C:\Program Files\Tesseract-OCR"
) else (
    echo [ERROR] Tesseract not found. Install Tesseract first, or set TESSERACT_PATH.
    echo         Default install path is C:\Tools\Tesseract-OCR
    echo         Tesseract download: https://github.com/UB-Mannheim/tesseract/wiki
    exit /b 1
)

if not exist "%TESS_DIR%\tesseract.exe" (
    echo [ERROR] tesseract.exe not found at %TESS_DIR%\tesseract.exe
    echo         Verify your TESSERACT_PATH points to the Tesseract root.
    exit /b 1
)

if not exist "%TESS_DIR%\tessdata\eng.traineddata" (
    echo [ERROR] eng.traineddata not found at %TESS_DIR%\tessdata\eng.traineddata
    echo         Reinstall Tesseract and ensure the English language data is selected.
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

echo === Configuring with MVS=%MVS_PATH% and Tesseract=%TESS_DIR% ===
"%CMAKE%" -S "%AOI_ROOT%" -B "%BUILD_DIR%" -G "Visual Studio 17 2022" -A x64 ^
    -DCMAKE_PREFIX_PATH="C:/Qt/6.8.3/msvc2022_64" ^
    -DCMAKE_BUILD_TYPE=Release ^
    -DAOI_BUILD_TESTS=ON -DAOI_BUILD_APP=ON ^
    -DAOI_WITH_HIKROBOT=ON ^
    -DAOI_MVS_ROOT="%MVS_PATH%" ^
    -DAOI_WITH_TESSERACT=ON ^
    -DTesseract_PATH="%TESS_DIR%"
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
echo Verify OCR is enabled:
echo   1. Toggle Dev/Prod on the toolbar.
echo   2. Open DiagnosticsPage. Click "Progress" and check log for:
echo      [OCR] using TesseractOcrEngine
echo.
echo If Tesseract DLLs are missing at runtime, ensure
echo %TESS_DIR% is on the system PATH (or copy the DLLs beside aoi_app.exe).
endlocal
