@echo off
REM Collect AoiSystem logs and config into a single zip for support.
REM Run from the deployed package directory.

setlocal

set "AOI_DIR=%~dp0"
set "OUT=%AOI_DIR%support_bundle_%DATE:~-4%%DATE:~3,2%%DATE:~0,2%.zip"

echo === Collecting support bundle ===
if not exist "%AOI_DIR%logs" (
    echo [WARN] no logs\ directory found - app may not have been run yet
)

powershell -NoProfile -Command ^
    "Compress-Archive -Path '%AOI_DIR%logs\*', '%AOI_DIR%start.bat', '%AOI_DIR%PRODUCTION_DEPLOY.md' -DestinationPath '%OUT%' -Force -ErrorAction SilentlyContinue"

if exist "%OUT%" (
    echo === Done ===
    echo Bundle: %OUT%
    echo Send this zip to the developer for remote diagnosis.
) else (
    echo [ERROR] failed to create bundle
    exit /b 1
)
endlocal
