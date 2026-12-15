@echo off
REM Package AoiSystem for deployment to the production PC.
REM Output: out\AoiSystem_v0.1.0_x64.zip with aoi_app.exe, Qt DLLs, plugins,
REM         i18n, theme, fonts, icons, data and a bundled Tesseract-OCR.
REM
REM Usage: deploy.bat [Release|Debug]   (default: Release)
REM        Build that config first, e.g. build.bat Release

setlocal EnableDelayedExpansion

set "AOI_ROOT=%~dp0"
if "%AOI_ROOT:~-1%"=="\" set "AOI_ROOT=%AOI_ROOT:~0,-1%"
set "CONFIG=%~1"
if "%CONFIG%"=="" set "CONFIG=Release"

set "BUILD_DIR=%AOI_ROOT%\out\build\x64-%CONFIG%"
set "OUT_DIR=%AOI_ROOT%\out\package"
set "OUT_ZIP=%AOI_ROOT%\out\AoiSystem_v0.1.0_x64.zip"

if not exist "%BUILD_DIR%\app\aoi_app.exe" (
    echo [ERROR] %BUILD_DIR%\app\aoi_app.exe not found.
    echo         Run: build.bat %CONFIG%
    exit /b 1
)

if not exist "%OUT_DIR%" mkdir "%OUT_DIR%"
if exist "%OUT_ZIP%" del "%OUT_ZIP%"

echo === Copying executable + assets ===
copy /Y "%BUILD_DIR%\app\aoi_app.exe"       "%OUT_DIR%\" >nul
copy /Y "%BUILD_DIR%\app\theme.qss"         "%OUT_DIR%\" >nul
copy /Y "%BUILD_DIR%\app\users.json"        "%OUT_DIR%\" >nul
copy /Y "%BUILD_DIR%\app\*.dll"             "%OUT_DIR%\" >nul
copy /Y "%BUILD_DIR%\core\aoi_core.lib"     "%OUT_DIR%\" >nul 2>&1
copy /Y "%BUILD_DIR%\tests\aoi_tests.exe"   "%OUT_DIR%\" >nul 2>&1

REM Hikrobot MVS SDK runtime DLL - DO NOT copy into the package.
REM aoi_app.exe must load MvCameraControl.dll from the system install path
REM (e.g., C:\Program Files (x86)\Common Files\MVS\Runtime\Win64_x64\)
REM so its behavior matches MVS Studio / BasicDemo.exe. Loading from
REM the package folder (priority 1) caused EnumDevices to fail with 0x8000000c.
REM If this DLL ends up in OUT_DIR from a previous deploy, remove it.
if exist "%OUT_DIR%\MvCameraControl.dll" del /F /Q "%OUT_DIR%\MvCameraControl.dll" >nul 2>&1

REM ADLINK APS motion DLL - DO NOT copy into the package.
REM aoi_app.exe must load APS168x64.dll from C:\Windows\System32\ (the version
REM installed by MCPRO2) so it matches the running driver.
REM If this DLL ends up in OUT_DIR from a previous deploy, remove it.
if exist "%OUT_DIR%\APS168x64.dll" del /F /Q "%OUT_DIR%\APS168x64.dll" >nul 2>&1

REM Qt platform / format / style plugins (sub-folders)
for %%D in (platforms imageformats iconengines styles tls generic networkinformation) do (
    if exist "%BUILD_DIR%\app\%%D" xcopy /E /I /Y "%BUILD_DIR%\app\%%D" "%OUT_DIR%\%%D\" >nul
)

REM i18n (so vi.json / en.json / zh.json ship together with the exe)
if exist "%BUILD_DIR%\app\i18n" xcopy /E /I /Y "%BUILD_DIR%\app\i18n" "%OUT_DIR%\i18n\" >nul

REM Branding images (login_bg.jfif, etc.)
if exist "%AOI_ROOT%\images" (
    xcopy /E /I /Y "%AOI_ROOT%\images" "%OUT_DIR%\images\" >nul
    echo [OK] Copied branding images
)

REM App icon (parrot_aoi.ico + parrot_aoi.png)
if exist "%AOI_ROOT%\assets\icons" (
    if not exist "%OUT_DIR%\icons" mkdir "%OUT_DIR%\icons"
    xcopy /E /I /Y "%AOI_ROOT%\assets\icons" "%OUT_DIR%\icons\" >nul
    echo [OK] Copied app icons
)

REM Custom fonts (Roboto Slab, etc.) - used by login dialog + headings
if exist "%BUILD_DIR%\app\fonts" (
    if not exist "%OUT_DIR%\fonts" mkdir "%OUT_DIR%\fonts"
    xcopy /E /I /Y "%BUILD_DIR%\app\fonts" "%OUT_DIR%\fonts\" >nul
    echo [OK] Copied fonts
)

REM Tesseract OCR runtime - bundle it so a PC-prod without internet still has OCR.
REM Detection mirrors the app: explicit env/TESSERACT_PATH only, no hardcoded user path.
set "TESS_SRC="
if not "!TESSERACT_PATH!"=="" (
    if exist "!TESSERACT_PATH!\tesseract.exe" set "TESS_SRC=!TESSERACT_PATH!"
)
if "!TESS_SRC!"=="" if not "!TESSERACT_EXE!"=="" (
    for %%F in ("!TESSERACT_EXE!") do if exist "%%~F" set "TESS_SRC=%%~dpF"
)
if "!TESS_SRC!"=="" (
    for %%P in (
        "%LOCALAPPDATA%\Programs\Tesseract-OCR"
        "%LOCALAPPDATA%\Tesseract-OCR"
        "%ProgramFiles%\Tesseract-OCR"
        "%ProgramFiles(x86)%\Tesseract-OCR"
        "C:\Tools\Tesseract-OCR"
    ) do (
        if "!TESS_SRC!"=="" if exist "%%~P\tesseract.exe" set "TESS_SRC=%%~P"
    )
)
if not "!TESS_SRC!"=="" (
    if "!TESS_SRC:~-1!"=="\" set "TESS_SRC=!TESS_SRC:~0,-1!"
    if exist "%OUT_DIR%\Tesseract-OCR" rmdir /S /Q "%OUT_DIR%\Tesseract-OCR"
    xcopy /E /I /Y "!TESS_SRC!" "%OUT_DIR%\Tesseract-OCR\" >nul
    echo [OK] Bundled Tesseract from !TESS_SRC!
) else (
    echo [WARN] Tesseract not found locally; OCR will be unavailable on PC-prod
    echo        unless Tesseract-OCR is installed there, or set TESSERACT_PATH
)

REM Sample data so FileCamera has something to play on first launch
if exist "%AOI_ROOT%\data\samples" xcopy /E /I /Y "%AOI_ROOT%\data\samples" "%OUT_DIR%\data\samples\" >nul

REM Recipe configs (parrot_x100.json + logo templates) for InspectionRunner
if exist "%AOI_ROOT%\data\recipes" xcopy /E /I /Y "%AOI_ROOT%\data\recipes" "%OUT_DIR%\data\recipes\" >nul

REM Production-deploy guide for the operator at the AOI PC
if exist "%AOI_ROOT%\PRODUCTION_DEPLOY.md" copy /Y "%AOI_ROOT%\PRODUCTION_DEPLOY.md" "%OUT_DIR%\PRODUCTION_DEPLOY.md" >nul

REM Log collection script for support
if exist "%AOI_ROOT%\collect_logs.bat" copy /Y "%AOI_ROOT%\collect_logs.bat" "%OUT_DIR%\collect_logs.bat" >nul

REM Quick-start batch for production PC
(
    echo @echo off
    echo cd /d %%~dp0
    echo start "" "aoi_app.exe"
) > "%OUT_DIR%\start.bat"

REM README
(
    echo AoiSystem MVP v0.1.0
    echo.
    echo Production-deploy bundle ^(config: %CONFIG%^).
    echo.
    echo Run:
    echo   start.bat                     - launch app
    echo.
    echo Folder structure:
    echo   aoi_app.exe                  - main binary
    echo   aoi_core.lib                 - core static lib
    echo   aoi_tests.exe                - test runner
    echo   Qt6*.dll                     - Qt runtime
    echo   platforms\ imageformats\ ... - Qt plugins
    echo   i18n\                        - translations ^(en/vi/zh^)
    echo   theme.qss                    - stylesheet
    echo   Tesseract-OCR\               - bundled OCR engine ^(optional^)
    echo   data\samples\                - sample images for FileCamera
    echo   data\recipes\                - recipe configs ^(parrot_x100.json + templates^)
    echo   start.bat                    - launcher
    echo.
    echo Build mode:
    echo   Without MVS SDK  = FileCamera only ^(default^)
    echo   With MVS SDK     = build_production.bat
    echo.
    echo OCR:
    echo   Uses bundled Tesseract-OCR\tesseract.exe if present, otherwise looks for
    echo   a local install ^(Program Files, %%LOCALAPPDATA%%^) or TESSERACT_EXE.
) > "%OUT_DIR%\README.txt"

echo === Creating zip ===
powershell -NoProfile -Command "Compress-Archive -Path '%OUT_DIR%\*' -DestinationPath '%OUT_ZIP%' -Force"
if errorlevel 1 (
    echo [ERROR] zip creation failed
    exit /b 1
)

echo === Done ===
echo Package: %OUT_ZIP%
echo Contents: %OUT_DIR%
endlocal
exit /b 0
