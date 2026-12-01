@echo off
cd /d "%~dp0"
call build.bat
if errorlevel 1 (
    echo Build failed.
    pause
    exit /b 1
)
csopesy.exe
pause
