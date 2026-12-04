@echo off
rem TurVJ clip converter - drag-and-drop front end (pure ASCII on purpose).
rem Drop files and/or folders on this file, or run: turvj-convert.bat [options] path1 path2 ...
rem With no arguments the PowerShell script asks for a folder.
chcp 65001 >nul
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0turvj-convert.ps1" %*
set "TURVJ_RC=%ERRORLEVEL%"
echo.
pause
exit /b %TURVJ_RC%
