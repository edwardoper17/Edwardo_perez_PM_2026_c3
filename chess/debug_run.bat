@echo off
cd /d "%~dp0"
title Ajedrez Debug
set "CHESS_DEBUG=1"
set "TERM=ms-terminal"
set "TERMINFO=%~dp0terminfo"
del startup.log >nul 2>&1
chess.exe
echo EXIT=%ERRORLEVEL% >> startup.log
pause
