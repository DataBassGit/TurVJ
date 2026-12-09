@echo off
rem TurVJ clip converter with -Crop: black bars baked into the picture are cut away (pure ASCII on purpose).
rem Drop files and/or folders on this file, or run: turvj-convert-crop.bat [options] path1 path2 ...
rem With no arguments the PowerShell script asks for a folder.
chcp 65001 >nul
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0turvj-convert.ps1" -Crop %*
set "TURVJ_RC=%ERRORLEVEL%"
echo.
pause
exit /b %TURVJ_RC%
