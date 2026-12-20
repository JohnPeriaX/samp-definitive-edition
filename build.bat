@echo off
rem Builds build\client\version.dll with the newest Visual Studio that has the C++ x64 tools.
setlocal
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto no_vs
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS goto no_vs
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1

rem CMake and Ninja come with Visual Studio; others on the PATH work too.
set "CMAKE=%VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
set "NINJA=%VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja\ninja.exe"
if not exist "%CMAKE%" set "CMAKE=cmake"
if not exist "%NINJA%" set "NINJA=ninja"

"%CMAKE%" -S "%~dp0." -B "%~dp0build\client" -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo "-DCMAKE_MAKE_PROGRAM=%NINJA%" || exit /b 1
"%CMAKE%" --build "%~dp0build\client" || exit /b 1
echo Built: %~dp0build\client\version.dll
exit /b 0

:no_vs
echo Visual Studio 2022 or newer with "Desktop development with C++" (x64 tools) is needed.
exit /b 1
