@echo off
REM Run all AoiSystem unit tests. Used after a build to confirm nothing regressed.
REM
REM Usage: from project root, run test_all.bat

setlocal

set "AOI_ROOT=%~dp0"
set "BUILD_DIR=%AOI_ROOT%out\build\x64-Release"
set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
set "CMAKE=C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
set "CTEST=C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\ctest.exe"

call "%VCVARS%" >nul

echo === Building test executables ===
"%CMAKE%" --build "%BUILD_DIR%" --config Release --parallel --target aoi_tests test_productdata
if errorlevel 1 (
    echo [FAIL] build failed
    exit /b 1
)

REM Qt DLLs live in app/ but tests/ needs them on PATH to load Qt6Core.
set "PATH=C:\Qt\6.8.3\msvc2022_64\bin;%PATH%"

echo === Running ctest ===
"%CTEST%" --test-dir "%BUILD_DIR%" --output-on-failure -C Release
if errorlevel 1 (
    echo [FAIL] one or more tests failed
    exit /b 1
)

echo === Done ===
endlocal
