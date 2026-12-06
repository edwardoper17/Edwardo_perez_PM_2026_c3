@echo off
setlocal
set "PATH=C:\msys64\mingw64\bin;%PATH%"
cd /d "%~dp0"
gcc -std=c11 -O2 -Wall -Wextra -o prestamos.exe main.c model.c storage.c json.c tui.c -static -lm
if %errorlevel%==0 (
    echo OK: prestamos.exe generado
) else (
    echo Fallo la compilacion
)
pause
