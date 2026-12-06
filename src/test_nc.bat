@echo off
cd /d "%~dp0"
title Test NC
set "TERM=ms-terminal"
set "TERMINFO=%~dp0terminfo"
test_nc.exe
pause
