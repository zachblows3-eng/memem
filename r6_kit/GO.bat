@echo off
setlocal enabledelayedexpansion
title r6_kit — build
color 0A

cd /d "%~dp0"
if not exist bin mkdir bin

echo ================================
echo   r6_kit v1.0  build
echo ================================
echo.

REM --- locate Visual Studio ------------------------------------------------
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
  echo [!] install Visual Studio 2022 Build Tools:
  echo     https://aka.ms/vs/17/release/vs_BuildTools.exe
  echo     check "Desktop development with C++" during install.
  pause & exit /b 1
)

for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS (
  echo [!] MSVC x64 toolset missing. open VS Installer, add "Desktop C++".
  pause & exit /b 1
)
echo [+] VS: !VS!

call "!VS!\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 ( echo [!] vcvars64 failed. & pause & exit /b 1 )

REM --- build ---------------------------------------------------------------
echo [+] compiling resource...
rc /nologo /fo bin\r6_kit.res client\r6_kit.rc >nul
if errorlevel 1 ( echo [!] rc failed. & pause & exit /b 1 )

echo [+] compiling r6_kit.exe...
cl /nologo /O2 /EHsc /std:c++17 /MT /DUNICODE /D_UNICODE ^
   client\app.cpp client\mem.cpp client\ui.cpp client\offsets.cpp ^
   /Fe:bin\r6_kit.exe /Fo:bin\\ ^
   /link user32.lib gdi32.lib d2d1.lib dwrite.lib psapi.lib comctl32.lib ^
   bin\r6_kit.res /SUBSYSTEM:WINDOWS
if errorlevel 1 ( echo [!] build failed. & pause & exit /b 1 )

del /q bin\*.obj bin\*.res 2>nul

echo.
echo ================================
echo   build complete
echo   output: bin\r6_kit.exe
echo   ship this one file to friends.
echo ================================
echo.
pause
