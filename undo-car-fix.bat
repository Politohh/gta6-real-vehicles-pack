@echo off
setlocal
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\fix-cars.ps1" -Undo %*
echo.
pause
