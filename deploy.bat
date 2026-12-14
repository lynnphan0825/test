@echo off
REM Package AoiSystem MVP for deployment to the production PC.
REM Output: AoiSystem_v0.1.0_x64.zip with aoi_app.exe, Qt DLLs, plugins, i18n, theme.

setlocal

set "AOI_ROOT=C:\Users\LYNN_PHAN\Desktop\opencode_project\AoiSystem"
set "BUILD_DIR=%AOI_ROOT%\out\build\x64-Release"
set "OUT_DIR=%AOI_ROOT%\out\package"
set "OUT_ZIP=%AOI_ROOT%\out\AoiSystem_v0.1.0_x64.zip"

if not exist "%OUT_DIR%" mkdir "%OUT_DIR%"
if exist "%OUT_ZIP%" del "%OUT_ZIP%"

echo === Copying executable + assets ===
copy /Y "%BUILD_DIR%\app\aoi_app.exe"     "%OUT_DIR%\" >nul
copy /Y "%BUILD_DIR%\core\aoi_core.lib"   "%OUT_DIR%\" >nul
copy /Y "%BUILD_DIR%\tests\aoi_tests.exe" "%OUT_DIR%\" >nul
copy /Y "%BUILD_DIR%\app\theme.qss"       "%OUT_DIR%\" >nul
copy /Y "%BUILD_DIR%\app\users.json"     "%OUT_DIR%\" >nul
copy /Y "%BUILD_DIR%\app\*.dll"           "%OUT_DIR%\" >nul

REM Hikrobot MVS SDK runtime DLL - DO NOT copy into the package.
REM aoi_app.exe must load MvCameraControl.dll from the system install path
REM (e.g., C:\Program Files (x86)\Common Files\MVS\Runtime\Win64_x64\)
REM so its behavior matches MVS Studio / BasicDemo.exe. Loading from
REM the package folder (priority 1) caused EnumDevices to fail with 0x8000000c.
REM If this DLL ends up in OUT_DIR from a previous deploy, remove it.
if exist "%OUT_DIR%\MvCameraControl.dll" del /F /Q "%OUT_DIR%\MvCameraControl.dll" >nul 2>&1

REM ADLINK APS motion DLL - DO NOT copy into the package.
REM aoi_app.exe must load APS168x64.dll from C:\Windows\System32\ (the version
REM installed by MCPRO2, currently 2026.3.3.1) so it matches the running driver.
REM The SDK in D:\Users\...\ADLINK_sdk\ADLINK\APS Library_x64\ (version
REM 2025.11.19.1) is OUT OF DATE and fails APS_initial with ERR_NoCardFound.
REM If this DLL ends up in OUT_DIR from a previous deploy, remove it.
if exist "%OUT_DIR%\APS168x64.dll" del /F /Q "%OUT_DIR%\APS168x64.dll" >nul 2>&1

REM Qt platform / format / style plugins (sub-folders)
xcopy /E /I /Y "%BUILD_DIR%\app\platforms"      "%OUT_DIR%\platforms\"     >nul
xcopy /E /I /Y "%BUILD_DIR%\app\imageformats"   "%OUT_DIR%\imageformats\"  >nul
xcopy /E /I /Y "%BUILD_DIR%\app\iconengines"   "%OUT_DIR%\iconengines\"  >nul
xcopy /E /I /Y "%BUILD_DIR%\app\styles"         "%OUT_DIR%\styles\"        >nul
xcopy /E /I /Y "%BUILD_DIR%\app\tls"            "%OUT_DIR%\tls\"           >nul
xcopy /E /I /Y "%BUILD_DIR%\app\generic"        "%OUT_DIR%\generic\"       >nul
xcopy /E /I /Y "%BUILD_DIR%\app\networkinformation" "%OUT_DIR%\networkinformation\" >nul

REM i18n (so vi.json / en.json / zh.json ship together with the exe)
xcopy /E /I /Y "%BUILD_DIR%\app\i18n"            "%OUT_DIR%\i18n\"          >nul

REM Branding images (login_bg.jfif, etc.)
if exist "%AOI_ROOT%\images" (
    xcopy /E /I /Y "%AOI_ROOT%\images"          "%OUT_DIR%\images\"         >nul
    echo [OK] Copied branding images
)

REM App icon (parrot_aoi.ico + parrot_aoi.png)
if exist "%AOI_ROOT%\assets\icons" (
    if not exist "%OUT_DIR%\icons" mkdir "%OUT_DIR%\icons"
    xcopy /E /I /Y "%AOI_ROOT%\assets\icons"    "%OUT_DIR%\icons\"          >nul
    echo [OK] Copied app icons
)

REM Custom fonts (Roboto Slab, etc.) - used by login dialog + headings
if exist "%BUILD_DIR%\app\fonts" (
    if not exist "%OUT_DIR%\fonts" mkdir "%OUT_DIR%\fonts"
    xcopy /E /I /Y "%BUILD_DIR%\app\fonts"        "%OUT_DIR%\fonts\"          >nul
    echo [OK] Copied fonts
)

REM Tesseract OCR runtime - bundle into package so PC-prod (no internet)
REM can run OCR without separate Tesseract install.
set "TESS_SRC="
if not "%TESSERACT_PATH%"=="" (
    if exist "%TESSERACT_PATH%\tesseract.exe" set "TESS_SRC=%TESSERACT_PATH%"
)
if "%TESS_SRC%"=="" (
    for %%P in (
        "C:\Users\LYNN_PHAN\AppData\Local\Tesseract-OCR"
        "C:\Tools\Tesseract-OCR"
        "C:\Program Files\Tesseract-OCR"
        "C:\Program Files (x86)\Tesseract-OCR"
    ) do (
        if exist "%%~P\tesseract.exe" (
            set "TESS_SRC=%%~P"
            goto :tess_found
        )
    )
)
:tess_found
if not "%TESS_SRC%"=="" (
    if exist "%OUT_DIR%\Tesseract-OCR" rmdir /S /Q "%OUT_DIR%\Tesseract-OCR"
    xcopy /E /I /Y "%TESS_SRC%\*" "%OUT_DIR%\Tesseract-OCR\" >nul
    echo [OK] Bundled Tesseract from %TESS_SRC%
) else (
    echo [WARN] Tesseract not found locally; OCR will be unavailable on PC-prod
)

REM Sample data so FileCamera has something to play on first launch
if exist "%AOI_ROOT%\data\samples" (
    xcopy /E /I /Y "%AOI_ROOT%\data\samples" "%OUT_DIR%\data\samples\" >nul
)

REM Recipe configs (parrot_x100.json + any logo templates) so InspectionRunner
REM can load ROI definitions at runtime on the production PC.
if exist "%AOI_ROOT%\data\recipes" (
    xcopy /E /I /Y "%AOI_ROOT%\data\recipes" "%OUT_DIR%\data\recipes\" >nul
)

REM Production-deploy guide for the operator at the AOI PC
if exist "%AOI_ROOT%\PRODUCTION_DEPLOY.md" (
    copy /Y "%AOI_ROOT%\PRODUCTION_DEPLOY.md" "%OUT_DIR%\PRODUCTION_DEPLOY.md" >nul
)

REM Log collection script for support
if exist "%AOI_ROOT%\collect_logs.bat" (
    copy /Y "%AOI_ROOT%\collect_logs.bat" "%OUT_DIR%\collect_logs.bat" >nul
)

REM Quick-start batch for production PC
(
    echo @echo off
    echo cd /d %%~dp0
    echo start "" "aoi_app.exe"
) > "%OUT_DIR%\start.bat"

REM README
(
    echo AoiSystem MVP v0.1.0 ^(2026-12-02^)
    echo.
    echo Production-deploy bundle.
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
    echo   i18n\                        - translations (en/vi/zh^)
    echo   theme.qss                    - stylesheet
    echo   data\samples\                - sample BMP images for FileCamera
    echo   data\recipes\                - recipe configs (parrot_x100.json + templates)
    echo   start.bat                    - launcher
    echo.
    echo Build mode:
    echo   Without MVS SDK  = FileCamera only (default^)
    echo   With MVS SDK     = run cmake with -DAOI_WITH_HIKROBOT=ON -DAOI_MVS_ROOT=...
    echo.
    echo To activate real GigE camera:
    echo   1. Install Hikrobot MVS SDK on this PC.
    echo   2. Reconfigure: cmake -B build -DAOI_WITH_HIKROBOT=ON -DAOI_MVS_ROOT=...
    echo   3. Rebuild + redeploy.
) > "%OUT_DIR%\README.txt"

echo === Creating zip ===
powershell -NoProfile -Command "Compress-Archive -Path '%OUT_DIR%\*' -DestinationPath '%OUT_ZIP%' -Force"

echo === Done ===
echo Package: %OUT_ZIP%
echo Contents: %OUT_DIR%
endlocal
