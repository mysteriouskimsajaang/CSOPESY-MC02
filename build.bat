@echo off
cd /d "%~dp0"
set SRC=src\main.cpp src\scheduler.cpp src\memory.cpp
rem Old MinGW (win32 threads) has no pthread library; newer MinGW-w64 may need -pthread.
g++ -std=c++17 -O2 -Wall -Wextra -static %SRC% -o csopesy.exe 2>nul
if errorlevel 1 (
    g++ -std=c++17 -O2 -Wall -Wextra -pthread -static %SRC% -o csopesy.exe
    if errorlevel 1 exit /b 1
)
echo Built csopesy.exe
