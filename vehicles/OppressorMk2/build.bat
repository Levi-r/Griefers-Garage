@echo off
rem Builds OppressorMk2.asi into this folder. Needs Visual Studio with C++.
setlocal
set VSCMD_SKIP_SENDTELEMETRY=1
cd /d "%~dp0"
for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -property installationPath`) do set VS=%%i
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
if not exist obj mkdir obj
cl /nologo /std:c++17 /O2 /MT /EHsc /W4 /LD /D_CRT_SECURE_NO_WARNINGS src\OppressorMk2.cpp /Fo:obj\ /Fe:OppressorMk2.asi user32.lib /link /IMPLIB:obj\OppressorMk2.lib || exit /b 1
