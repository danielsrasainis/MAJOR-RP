@echo off
title Portland RP - installer
if not exist "%~dp0files\make.ps1" goto unpack
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0files\make.ps1"
echo.
pause
exit /b
:unpack
echo Vispirms izpako zip failu: labais klikskis uz zip, tad "Extract All".
echo.
pause
