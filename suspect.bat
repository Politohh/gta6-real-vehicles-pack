@echo off
setlocal
powershell -NoProfile -File "%~dp0scripts\suspect.ps1"
set "result=%errorlevel%"
echo.
pause
exit /b %result%
