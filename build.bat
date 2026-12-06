@echo off
rem build.bat - build my_script_cpp
rem   build.bat
rem   build.bat installer   (needs Inno Setup 6 / ISCC.exe)
cd /d "%~dp0"
if exist "%~dp0toolchain.local.bat" call "%~dp0toolchain.local.bat"
where g++ >nul 2>&1
if errorlevel 1 (
    echo g++ not found. Add MinGW64\bin to PATH, or copy toolchain.local.bat.example to toolchain.local.bat.
    exit /b 1
)

if "%1"=="installer" goto do_installer

mingw32-make -f Makefile %*
exit /b %errorlevel%

:do_installer
mingw32-make -f Makefile all
if errorlevel 1 exit /b 1
call installer\build_installer.bat
exit /b %errorlevel%
