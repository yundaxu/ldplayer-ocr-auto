@echo off
rem build_installer.bat - compile installer with Inno Setup 6 (ISCC.exe)
rem Output: installer\*_Setup_v1.0.exe (defined in setup.iss)
setlocal EnableDelayedExpansion
cd /d "%~dp0"

if not exist "..\build\my_script.exe" (
    echo [ERROR] build\my_script.exe not found. Run build.bat first.
    exit /b 1
)

rem ---- locate ISCC.exe ----
set "ISCC="
if defined ISCC_PATH set "ISCC=%ISCC_PATH%"
if not defined ISCC (
    if exist "..\tools\inno\app\ISCC.exe" set "ISCC=..\tools\inno\app\ISCC.exe"
)
if not defined ISCC (
    set "L="
    for /f "tokens=*" %%a in ('reg query "HKLM\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\Inno Setup 6_is1" /v InstallLocation 2^>nul ^| findstr /i "InstallLocation"') do set "L=%%a"
    if defined L (
        set "DIR=!L:*REG_SZ=!"
        for /f "tokens=*" %%a in ("!DIR!") do set "DIR=%%a"
        if "!DIR:~-1!"=="\" set "DIR=!DIR:~0,-1!"
        if exist "!DIR!\ISCC.exe" set "ISCC=!DIR!\ISCC.exe"
    )
)
if not defined ISCC (
    for %%p in ("C:\Program Files (x86)\Inno Setup 6" "C:\Program Files\Inno Setup 6" "D:\Program Files (x86)\Inno Setup 6" "D:\Program Files\Inno Setup 6") do (
        if exist "%%~p\ISCC.exe" set "ISCC=%%~p\ISCC.exe"
    )
)
if not defined ISCC (
    echo [ERROR] ISCC.exe not found. Install Inno Setup 6 or set ISCC_PATH.
    exit /b 1
)
echo ISCC: %ISCC%

"%ISCC%" setup.iss
exit /b %errorlevel%
