@echo off
REM ============================================================
REM  RoboPitch - Windows build + install
REM  Needs: Visual Studio 2022 with "Desktop development with C++".
REM  CMake is taken from Visual Studio if it is not on PATH.
REM  JUCE is reused from ..\MathParameter\JUCE (or fetched with Git).
REM
REM  Updating an existing install? Close FL Studio first - it locks
REM  the .vst3 while the plugin is loaded.
REM ============================================================
setlocal enabledelayedexpansion
cd /d "%~dp0"

echo.
echo === RoboPitch Windows build ===
echo.

set "CMAKE=cmake"
where cmake >nul 2>nul
if errorlevel 1 (
    set "VSCMAKE=%ProgramFiles%\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
    if exist "!VSCMAKE!" (
        set "CMAKE=!VSCMAKE!"
    ) else (
        echo [ERROR] CMake not found. Install it from https://cmake.org/download/
        pause
        exit /b 1
    )
)

"%CMAKE%" -B build -G "Visual Studio 17 2022" -A x64 -DRP_BUILD_TOOLS=ON
if errorlevel 1 ( echo [ERROR] Configure failed. & pause & exit /b 1 )

"%CMAKE%" --build build --config Release --target RoboPitch_VST3 RoboPitch_Standalone RoboPitchTest HostCheck --parallel
if errorlevel 1 ( echo [ERROR] Build failed. & pause & exit /b 1 )

echo.
echo Running tests...
build\RoboPitchTest_artefacts\Release\RoboPitchTest.exe snapshots
if errorlevel 1 ( echo [ERROR] Tests failed - not installing. & pause & exit /b 1 )

set "SRC=build\RoboPitch_artefacts\Release\VST3\Yellow Belly RoboPitch.vst3"
build\HostCheck_artefacts\Release\HostCheck.exe "%SRC%"
if errorlevel 1 ( echo [ERROR] Host check failed - not installing. & pause & exit /b 1 )

set "DEST=%CommonProgramFiles%\VST3"
xcopy /E /I /Y "%SRC%" "%DEST%\Yellow Belly RoboPitch.vst3\" >nul 2>nul
if errorlevel 1 (
    echo.
    echo [ERROR] Could not write %DEST%\Yellow Belly RoboPitch.vst3
    echo   If FL Studio is open with RoboPitch loaded, close it and run this again.
    pause
    exit /b 1
)

echo.
echo Installed to:  %DEST%\Yellow Belly RoboPitch.vst3
echo In FL Studio:  Options ^> Manage plugins ^> Find plugins, then search for Yellow Belly.
echo.
pause
