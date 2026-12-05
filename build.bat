@echo off
setlocal
cd /d "%~dp0"
set "PATH=C:\msys64\mingw64\bin;%PATH%"
gcc -std=c11 -O2 -Wall -Wextra -DNCURSES_STATIC -IC:/msys64/mingw64/include/ncursesw src\main.c -LC:/msys64/mingw64/lib -static -lncursesw -o pong.exe
if errorlevel 1 (
    echo Error de compilacion.
    exit /b 1
)
echo Listo: pong.exe
