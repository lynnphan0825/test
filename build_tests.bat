@echo off
cd /d "C:\Users\LYNN_PHAN\Desktop\opencode_project\AoiSystem"
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" > nul 2>&1
set CMAKE_PREFIX_PATH=C:\Qt\6.8.3\msvc2022_64
set BUILD_LOG=C:\Users\LYNN_PHAN\AppData\Local\Temp\opencode\verify_build.log

echo === BUILD TESTS %DATE% %TIME% === > "%BUILD_LOG%"
"C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" --build "out\build\x64-Release" --config Release --parallel --target test_productdata verify_hikcamera >> "%BUILD_LOG%" 2>&1
echo === EXIT: %ERRORLEVEL% %DATE% %TIME% === >> "%BUILD_LOG%"
exit /b %ERRORLEVEL%
