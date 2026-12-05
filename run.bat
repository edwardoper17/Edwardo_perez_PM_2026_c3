@echo off
setlocal
set "TERM=ms-terminal"
set "TERMINFO=%~dp0terminfo"
"%~dp0pong.exe"
