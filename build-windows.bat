@echo off
setlocal
REM Double-click this file to build BarrWave on Windows.
REM Needs: Visual Studio 2022 or 2026 (Community or Build Tools) with
REM "Desktop development with C++", and Git.

cd /d "%~dp0"

REM --- Find Visual Studio and the CMake that comes with it -------------------
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VSPATH="
set "VSVER="
if not exist "%VSWHERE%" goto novs
set "PATH=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer;%PATH%"

for /f "usebackq delims=" %%i in (`vswhere.exe -latest -products * -version "[17.0,19.0)" -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSPATH=%%i"
for /f "usebackq tokens=1 delims=." %%i in (`vswhere.exe -latest -products * -version "[17.0,19.0)" -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationVersion`) do set "VSVER=%%i"
if not defined VSPATH goto novs

set "GENERATOR=Visual Studio 17 2022"
if "%VSVER%"=="18" set "GENERATOR=Visual Studio 18 2026"

set "CMAKE_EXE=%VSPATH%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
if not exist "%CMAKE_EXE%" set "CMAKE_EXE=cmake"

echo Using %GENERATOR%

REM --- Build -----------------------------------------------------------------
"%CMAKE_EXE%" -B build -G "%GENERATOR%" -A x64 %*
if errorlevel 1 goto failed

"%CMAKE_EXE%" --build build --config Release --target BarrWave_VST3 BarrWave_Standalone --parallel
if errorlevel 1 goto failed

echo.
echo ============================================================
echo  Done! Your plugin is here:
echo  %~dp0build\BarrWave_artefacts\Release\VST3\BarrWave.vst3
echo.
echo  Copy the whole BarrWave.vst3 folder to:
echo  C:\Program Files\Common Files\VST3
echo ============================================================
pause
exit /b 0

:novs
echo Visual Studio with C++ was not found. Install Visual Studio 2022 or 2026
echo and tick "Desktop development with C++" in the installer.
pause
exit /b 1

:failed
echo.
echo The build failed. Scroll up to see the first error message.
pause
exit /b 1
