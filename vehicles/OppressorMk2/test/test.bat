@echo off
setlocal
set VSCMD_SKIP_SENDTELEMETRY=1
cd /d "%~dp0"
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath`) do set VS=%%i
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>nul || exit /b 1
if not exist ..\obj mkdir ..\obj
cl /nologo /std:c++17 /O2 /MT /EHsc /LD sim.cpp /Fo:..\obj\ /Fe:..\obj\ViceHook.dll /link /IMPLIB:..\obj\sim.lib || exit /b 1
cl /nologo /std:c++17 /MT host.cpp /Fo:..\obj\ /Fe:..\obj\host.exe || exit /b 1
