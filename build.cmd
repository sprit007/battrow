@echo off
setlocal
cd /d "%~dp0"
set "VSROOT="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" (
    for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%i"
)
if defined VSROOT (
    call "%VSROOT%\VC\Auxiliary\Build\vcvars64.bat" >nul
    if errorlevel 1 exit /b 1
) else (
    where cl.exe >nul 2>nul
    if errorlevel 1 (
        echo MSVC x64 build tools were not found. Open an x64 Native Tools Command Prompt or install the Desktop development with C++ workload.
        exit /b 1
    )
)
if not exist build mkdir build
cl /nologo /std:c++17 /O2 /MT /EHsc /W4 /utf-8 /Fo:build\protocol_tests.obj /Fe:build\protocol_tests.exe src\protocol_tests.cpp
if errorlevel 1 exit /b 1
build\protocol_tests.exe
if errorlevel 1 exit /b 1
rc /nologo /fo build\BattRow.res src\version.rc
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /O2 /MT /EHsc /W4 /utf-8 /DUNICODE /D_UNICODE /Fo:build\main.obj /Fe:build\BattRow.exe src\main.cpp build\BattRow.res /link /SUBSYSTEM:WINDOWS /MACHINE:X64 /MANIFEST:EMBED /MANIFESTINPUT:app.manifest
if errorlevel 1 exit /b 1
echo.
echo Built build\BattRow.exe
