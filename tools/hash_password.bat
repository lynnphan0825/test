@echo off
REM Compute SHA-256 hex hash of a password (lowercase hex, 64 chars).
REM Usage: hash_password.bat <password>
REM Output:  <hash>
if "%~1"=="" (
    echo Usage: hash_password.bat ^<password^>
    exit /b 1
)
powershell -NoProfile -Command "$pw = '%~1'; $bytes = [System.Text.Encoding]::UTF8.GetBytes($pw); $h = [System.Security.Cryptography.SHA256]::Create().ComputeHash($bytes); -join ($h ^| ForEach-Object { $_.ToString('x2') })"
