@echo off
REM Package AoiSystem for deployment to the production PC.
REM Output: out\AoiSystem_v0.1.0_x64.zip with aoi_app.exe, Qt DLLs, plugins,
REM         i18n, theme, fonts, icons, data and a bundled Tesseract-OCR.
REM
REM Usage: deploy.bat [Release|Debug] [app_dir]   (default: Release)
REM        Ninja tree: build that config first, e.g. build.bat Release
REM        Visual Studio tree (build_production.bat): pass the exe folder,
REM        e.g. deploy.bat Release build\app   - it also looks in app\<config>
REM
REM OCR languages bundled with Tesseract (tessdata is ~338 MB in full, ~7 MB for
REM these three). Override before running, e.g. set TESSERACT_LANGS=eng vie chi_sim
if not defined TESSERACT_LANGS set "TESSERACT_LANGS=eng vie chi_sim"

setlocal EnableDelayedExpansion

set "AOI_ROOT=%~dp0"
if "%AOI_ROOT:~-1%"=="\" set "AOI_ROOT=%AOI_ROOT:~0,-1%"
set "CONFIG=%~1"
if "%CONFIG%"=="" set "CONFIG=Release"

set "BUILD_DIR=%AOI_ROOT%\out\build\x64-%CONFIG%"
set "OUT_DIR=%AOI_ROOT%\out\package"
set "OUT_ZIP=%AOI_ROOT%\out\AoiSystem_v0.1.0_x64.zip"

REM Folder that holds aoi_app.exe and its windeployqt output. A Visual Studio
REM multi-config tree puts them in app\<Config>, a Ninja tree in app\.
set "APP_DIR=%~2"
if "%APP_DIR%"=="" set "APP_DIR=%BUILD_DIR%\app"
if not "%APP_DIR:~1,1%"==":" set "APP_DIR=%AOI_ROOT%\%APP_DIR%"
if not exist "%APP_DIR%\aoi_app.exe" if exist "%APP_DIR%\%CONFIG%\aoi_app.exe" set "APP_DIR=%APP_DIR%\%CONFIG%"

if not exist "%APP_DIR%\aoi_app.exe" (
    echo [ERROR] %APP_DIR%\aoi_app.exe not found.
    echo         Run: build.bat %CONFIG%
    echo         or pass the folder that holds the exe: deploy.bat %CONFIG% build\app
    exit /b 1
)

if not exist "%OUT_DIR%" mkdir "%OUT_DIR%"
if exist "%OUT_ZIP%" del "%OUT_ZIP%"

echo === Copying executable + assets ===
copy /Y "%APP_DIR%\aoi_app.exe"       "%OUT_DIR%\" >nul
copy /Y "%APP_DIR%\users.json"        "%OUT_DIR%\" >nul
copy /Y "%APP_DIR%\*.dll"             "%OUT_DIR%\" >nul
if exist "%APP_DIR%\vc_redist.x64.exe" copy /Y "%APP_DIR%\vc_redist.x64.exe" "%OUT_DIR%\" >nul

REM Stale artifacts from older packages: the old single theme.qss (superseded
REM by the theme\ directory loaded by ThemeLoader), and the build-only files
REM aoi_core.lib / aoi_tests.exe that no longer ship.
if exist "%OUT_DIR%\theme.qss" del /F /Q "%OUT_DIR%\theme.qss" >nul 2>&1
if exist "%OUT_DIR%\aoi_core.lib" del /F /Q "%OUT_DIR%\aoi_core.lib" >nul 2>&1
if exist "%OUT_DIR%\aoi_tests.exe" del /F /Q "%OUT_DIR%\aoi_tests.exe" >nul 2>&1

REM camera_settings.json is per-station runtime state written by Settings -> Apply
REM (saved next to aoi_app.exe). Never ship the developer's file in the zip.
if exist "%OUT_DIR%\camera_settings.json" del /F /Q "%OUT_DIR%\camera_settings.json" >nul 2>&1

REM Stylesheet: ThemeLoader reads every *.qss inside theme\ (merged in name
REM order). Recreate the folder so removed/renamed .qss files do not linger.
if exist "%OUT_DIR%\theme" rmdir /S /Q "%OUT_DIR%\theme"
if exist "%APP_DIR%\theme" (
    xcopy /E /I /Y "%APP_DIR%\theme" "%OUT_DIR%\theme\" >nul
    echo [OK] Copied theme\
) else (
    echo [WARN] %APP_DIR%\theme not found - the app will start without a stylesheet
)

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
    if exist "%APP_DIR%\%%D" xcopy /E /I /Y "%APP_DIR%\%%D" "%OUT_DIR%\%%D\" >nul
)

REM i18n (so vi.json / en.json / zh.json ship together with the exe)
if exist "%APP_DIR%\i18n" xcopy /E /I /Y "%APP_DIR%\i18n" "%OUT_DIR%\i18n\" >nul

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
if exist "%APP_DIR%\fonts" (
    if not exist "%OUT_DIR%\fonts" mkdir "%OUT_DIR%\fonts"
    xcopy /E /I /Y "%APP_DIR%\fonts" "%OUT_DIR%\fonts\" >nul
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
    REM Keep only the languages this product reads. The full tessdata set is
    REM ~338 MB across 129 files; eng + vie + chi_sim are ~7 MB together.
    if exist "%OUT_DIR%\Tesseract-OCR\tessdata" (
        set "TESS_KEEP="
        for %%L in (!TESSERACT_LANGS!) do set "TESS_KEEP=!TESS_KEEP! %%L.traineddata"
        for %%F in ("%OUT_DIR%\Tesseract-OCR\tessdata\*.traineddata") do (
            set "TESS_HIT="
            for %%K in (!TESS_KEEP!) do if /I "%%~nxF"=="%%K" set "TESS_HIT=1"
            if "!TESS_HIT!"=="" del /Q "%%~fF"
        )
        for %%L in (!TESSERACT_LANGS!) do (
            if not exist "%OUT_DIR%\Tesseract-OCR\tessdata\%%L.traineddata" (
                echo [WARN] language not available in !TESS_SRC!\tessdata: %%L
            )
        )
        echo [OK] tessdata trimmed to: !TESSERACT_LANGS!
    )
) else (
    echo [WARN] Tesseract not found locally; OCR will be unavailable on PC-prod
    echo        unless Tesseract-OCR is installed there, or set TESSERACT_PATH
)

REM Sample data: products.csv only. The NG captures are 21.5 MB each, so shipping
REM images would almost double the zip; copy your own images into data\samples if
REM you want Dev (file camera) mode on the AOI PC.
if not exist "%OUT_DIR%\data\samples" mkdir "%OUT_DIR%\data\samples"
if exist "%AOI_ROOT%\data\samples\products.csv" copy /Y "%AOI_ROOT%\data\samples\products.csv" "%OUT_DIR%\data\samples\" >nul
for %%E in (bmp png jpg jpeg) do if exist "%OUT_DIR%\data\samples" del /F /Q /S "%OUT_DIR%\data\samples\*.%%E" >nul 2>&1
REM Drop sub-folders left empty by the image cleanup (ok\, ng\ from older packages)
for /D %%D in ("%OUT_DIR%\data\samples\*") do rmdir /S /Q "%%~fD" >nul 2>&1
echo [OK] data\samples: products.csv only ^(sample images excluded^)

REM Recipe configs (parrot_x100.json + logo templates) for InspectionRunner.
REM Recreate the folder so renamed/deleted templates (old logo_template*.png)
REM do not linger from earlier packages.
if exist "%OUT_DIR%\data\recipes" rmdir /S /Q "%OUT_DIR%\data\recipes"
if exist "%AOI_ROOT%\data\recipes" xcopy /E /I /Y "%AOI_ROOT%\data\recipes" "%OUT_DIR%\data\recipes\" >nul

REM App settings (capturingDelayMs between Trigger and frame capture): always ship
REM the default file so the station can tune it without rebuilding.
if exist "%OUT_DIR%\app_settings.json" del /F /Q "%OUT_DIR%\app_settings.json" >nul 2>&1
if exist "%AOI_ROOT%\data\app_settings.json" copy /Y "%AOI_ROOT%\data\app_settings.json" "%OUT_DIR%\data\app_settings.json" >nul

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
    echo   Qt6*.dll                     - Qt runtime
    echo   vc_redist.x64.exe            - VC++ runtime installer ^(fresh PCs^)
    echo   platforms\ imageformats\ ... - Qt plugins
    echo   i18n\                        - translations ^(en/vi/zh^)
    echo   theme\                       - stylesheet ^(6 *.qss files, merged by ThemeLoader^)
    echo   Tesseract-OCR\               - bundled OCR engine ^(optional^)
    echo   data\samples\                - products.csv only (add images for Dev mode)
    echo   data\recipes\                - recipe configs ^(parrot_x100.json + templates^)
    echo   data\app_settings.json       - capturingDelayMs config ^(default 400^)
    echo   start.bat                    - launcher
    echo.
    echo Build mode:
    echo   Without MVS SDK  = FileCamera only ^(default^)
    echo   With MVS SDK     = build_production.bat
    echo.
    echo OCR:
    echo   Uses bundled Tesseract-OCR\tesseract.exe if present, otherwise looks for
    echo   a local install ^(Program Files, %%LOCALAPPDATA%%^) or TESSERACT_EXE.
    echo   Bundled languages: %TESSERACT_LANGS% ^(set TESSERACT_LANGS=... to change^)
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
