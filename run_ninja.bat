@echo off
cd /d "C:\Users\LYNN_PHAN\Desktop\opencode_project\AoiSystem"
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" > nul 2>&1
set CMAKE_PREFIX_PATH=C:\Qt\6.8.3\msvc2022_64
set BUILD_LOG=C:\Users\LYNN_PHAN\AppData\Local\Temp\opencode\ninja_run.log
set NINJA="C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe"

echo === BUILD VERIFY_HIKCAMERA %DATE% %TIME% === > "%BUILD_LOG%"
cd /d "out\build\x64-Release"
%NINJA% verify_hikcamera >> "%BUILD_LOG%" 2>&1
echo === EXIT: %ERRORLEVEL% %DATE% %TIME% === >> "%BUILD_LOG%"
exit /b %ERRORLEVEL%
