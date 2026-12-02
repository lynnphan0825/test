@echo off
cd /d "C:\Users\LYNN_PHAN\Desktop\opencode_project\AoiSystem"
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" > nul 2>&1
set CMAKE_PREFIX_PATH=C:\Qt\6.8.3\msvc2022_64
set LOG=C:\Users\LYNN_PHAN\AppData\Local\Temp\opencode\reconf.log

echo === RECONFIGURE %DATE% %TIME% === > "%LOG%"
"C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" -S "." -B "out\build\x64-Release" >> "%LOG%" 2>&1
if errorlevel 1 (echo CMAKE_RECONFIGURE_FAILED & exit /b 1)

echo === BUILD VERIFY_HIKCAMERA === >> "%LOG%"
cd out\build\x64-Release
"C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe" test_productdata test_oeecounter test_applogger test_inspectionrunner verify_hikcamera verify_hikcamera_integration >> "%LOG%" 2>&1
echo === EXIT: %ERRORLEVEL% === >> "%LOG%"
exit /b %ERRORLEVEL%
