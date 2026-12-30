@echo off
setlocal enabledelayedexpansion
title r6_kit — internal build
color 0A

cd /d "%~dp0"
if not exist bin mkdir bin

echo ================================
echo   r6_kit v1.2 internal  build
echo ================================
echo.

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
  echo [!] install VS 2022 Build Tools:
  echo     https://aka.ms/vs/17/release/vs_BuildTools.exe
  echo     with "Desktop development with C++".
  pause & exit /b 1
)
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS ( echo [!] MSVC x64 toolset missing. & pause & exit /b 1 )
echo [+] VS: !VS!

call "!VS!\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 ( echo [!] vcvars64 failed. & pause & exit /b 1 )

REM --- build the DLL --------------------------------------------------------
echo [+] building r6_kit.dll ...
cl /nologo /LD /O2 /EHa /std:c++17 /MT /DUNICODE /D_UNICODE ^
   dll\dllmain.cpp dll\main.cpp dll\mem.cpp dll\ui.cpp dll\offsets.cpp ^
   /Fe:bin\r6_kit.dll /Fo:bin\\ ^
   /link user32.lib gdi32.lib d2d1.lib dwrite.lib comctl32.lib
if errorlevel 1 ( echo [!] DLL build failed. & pause & exit /b 1 )

REM --- build the loader exe (embeds DLL as resource) ------------------------
echo [+] compiling loader resource ...
rc /nologo /fo bin\loader.res loader\loader.rc
if errorlevel 1 ( echo [!] rc failed. & pause & exit /b 1 )

echo [+] compiling r6_kit.exe loader ...
cl /nologo /O2 /EHsc /std:c++17 /MT /DUNICODE /D_UNICODE ^
   loader\loader.cpp ^
   /Fe:bin\r6_kit.exe /Fo:bin\\ ^
   /link user32.lib shell32.lib bin\loader.res /SUBSYSTEM:WINDOWS
if errorlevel 1 ( echo [!] loader build failed. & pause & exit /b 1 )

del /q bin\*.obj bin\*.res bin\*.lib bin\*.exp 2>nul

echo.
echo ================================
echo   build complete
echo   ship: bin\r6_kit.exe
echo         bin\offsets.ini
echo ================================
echo.
pause
