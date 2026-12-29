@echo off
rem Portland RP: puts a new client build (downloaded from GitHub) into the game folder.
rem The game folder with the map and cars (game\, map\) is never touched. Old client files are backed up first.
setlocal EnableExtensions
title Portland RP update

set "TARGET=D:\Games\Portland RP"
set "URL=https://github.com/danielsrasainis/MAJOR-RP/releases/download/client-latest/PortlandRP-win32.zip"
set "TEMPDIR="

if not exist "%TARGET%\MTA\core.dll" (
    echo Mape "%TARGET%" nav atrasta vai taja nav klienta.
    goto :fail
)

tasklist /fi "imagename eq gta_sa.exe" | find /i "gta_sa.exe" >nul
if not errorlevel 1 (
    echo Spele vel ir atverta. Aizver to un palaid velreiz.
    goto :fail
)

set "TEMPDIR=%TEMP%\PortlandRP_update_%RANDOM%%RANDOM%"
set "ZIP=%TEMPDIR%.zip"
mkdir "%TEMPDIR%" || goto :fail
echo Lejupieladeju jaunako klientu (ap 200 MB) ...
powershell -NoProfile -Command "try { [Net.ServicePointManager]::SecurityProtocol = 'Tls12'; (New-Object Net.WebClient).DownloadFile($env:URL, $env:ZIP) } catch { Write-Host $_; exit 1 }"
if errorlevel 1 goto :cleanfail
echo Atpakoju ...
powershell -NoProfile -Command "try { Add-Type -AssemblyName System.IO.Compression.FileSystem; [IO.Compression.ZipFile]::ExtractToDirectory($env:ZIP, $env:TEMPDIR) } catch { Write-Host $_; exit 1 }"
if errorlevel 1 goto :cleanfail
del "%ZIP%"
if not exist "%TEMPDIR%\MTA\core.dll" (
    echo Lejupieladetais zip ir bojats.
    goto :cleanfail
)

set "BACKUP=%TARGET%\_backup_pirms_update"
if exist "%BACKUP%\MTA\core.dll" (
    echo Rezerves kopija jau ir, to neparakstu: "%BACKUP%"
) else (
    echo Taisu rezerves kopiju ...
    robocopy "%TARGET%\MTA" "%BACKUP%\MTA" /E /XD cef logs dumps /R:1 /W:1 /NFL /NDL /NJH /NJS /NP >nul
    if errorlevel 8 goto :cleanfail
    robocopy "%TARGET%\mods" "%BACKUP%\mods" /E /XD resources resource-cache priv /R:1 /W:1 /NFL /NDL /NJH /NJS /NP >nul
    if errorlevel 8 goto :cleanfail
    robocopy "%TARGET%" "%BACKUP%" *.exe *.dll /R:1 /W:1 /NFL /NDL /NJH /NJS /NP >nul
    if errorlevel 8 goto :cleanfail
)

echo Kopeju jauno klientu ...
robocopy "%TEMPDIR%" "%TARGET%" /E /XD "%TEMPDIR%\server" "%TEMPDIR%\tests" "%TEMPDIR%\game" "%TEMPDIR%\map" /XF netc_d.dll /R:2 /W:1 /NFL /NDL /NJH /NJS /NP
if errorlevel 8 (
    echo Dalu failu neizdevas nokopet.
    goto :cleanfail
)
rmdir /s /q "%TEMPDIR%"

echo.
echo GATAVS. Karte un masinas nav aiztiktas.
echo Vecais klients: "%BACKUP%"
pause
exit /b 0

:cleanfail
if defined ZIP if exist "%ZIP%" del "%ZIP%"
if defined TEMPDIR if exist "%TEMPDIR%" rmdir /s /q "%TEMPDIR%"
:fail
echo.
echo NEIZDEVAS. Nekas talak netika darits.
pause
exit /b 1
