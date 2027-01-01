@echo off
rem Builds the New Nintendo 3DS version on Windows. Double-click it.
rem Needs devkitPro with "3DS Development": https://devkitpro.org/wiki/Getting_Started
setlocal
cd /d "%~dp0"

set "MSYS_BASH="
for %%B in ("%DEVKITPRO_MSYS%\usr\bin\bash.exe" "C:\devkitPro\msys2\usr\bin\bash.exe" "C:\msys64\usr\bin\bash.exe") do (
  if not defined MSYS_BASH if exist "%%~B" set "MSYS_BASH=%%~B"
)
if not defined MSYS_BASH (
  echo devkitPro was not found.
  echo Install it from https://github.com/devkitPro/installer/releases
  echo and tick "3DS Development". Then run this again.
  echo If it is not in C:\devkitPro, set DEVKITPRO_MSYS to its msys2 folder.
  goto failed
)

rem makerom makes the installable .cia. Without it you still get the .3dsx.
if not exist "tools\makerom.exe" if /i not "%~1"=="/3dsx" (
  echo The .cia needs one more free tool, makerom, from
  echo https://github.com/3DSGuy/Project_CTR
  if /i "%~1"=="/y" (set "GET=y") else set /p "GET=Download it into the tools folder now? [y/n] "
)
if /i "%GET%"=="y" (
  if not exist tools mkdir tools
  curl -fL -o tools\makerom.zip https://github.com/3DSGuy/Project_CTR/releases/download/makerom-v0.18.4/makerom-v0.18.4-win_x86_64.zip && tar -xf tools\makerom.zip -C tools
  if not exist "tools\makerom.exe" echo Could not get makerom. Going on without it.
)
if exist "tools\makerom.exe" set "MAKEROM=tools/makerom.exe"

set "MSYSTEM=MSYS"
set "CHERE_INVOKING=1"
"%MSYS_BASH%" -lc "bash platform/n3ds/build.sh"
if errorlevel 1 goto failed

echo.
echo Done. Your files are in the build-n3ds folder:
if exist build-n3ds\pm2x.cia echo   pm2x.cia    install it with FBI
echo   pm2x.3dsx   for the Homebrew Launcher
echo The game's own files go to 3ds/pm2x/game on the SD card.
if "%~1"=="" pause
exit /b 0

:failed
echo.
echo It did not work. The messages above say why.
if "%~1"=="" pause
exit /b 1
