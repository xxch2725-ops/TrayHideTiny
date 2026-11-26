@echo off
rem Called by build.cmd inside its SETLOCAL scope. Always select x64 tools.
if /i "%VSCMD_ARG_TGT_ARCH%"=="x64" (
    where cl.exe >nul 2>nul
    if not errorlevel 1 exit /b 0
)
set "TRAYHIDE_VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%TRAYHIDE_VSWHERE%" (
    echo ERROR: Install Visual Studio C++ Build Tools with the Windows SDK.
    exit /b 1
)
set "TRAYHIDE_VSROOT="
for /f "usebackq delims=" %%I in (`"%TRAYHIDE_VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "TRAYHIDE_VSROOT=%%I"
if not defined TRAYHIDE_VSROOT (
    echo ERROR: No Visual Studio installation with x64 C++ tools was found.
    exit /b 1
)
call "%TRAYHIDE_VSROOT%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1
exit /b 0
