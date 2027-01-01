@echo off
rem Builds the PC version on Windows. Double-click it.
rem Needs MSYS2 in C:\msys64: https://www.msys2.org
setlocal
cd /d "%~dp0"
if not defined MSYS2_ROOT set "MSYS2_ROOT=C:\msys64"
if not exist "%MSYS2_ROOT%\usr\bin\bash.exe" (
  echo MSYS2 was not found. Install it from https://www.msys2.org and run this again.
  echo If it is not in C:\msys64, set MSYS2_ROOT to its folder.
  goto failed
)
set "MSYSTEM=UCRT64"
set "CHERE_INVOKING=1"
"%MSYS2_ROOT%\usr\bin\bash.exe" -lc "bash platform/windows/build.sh"
if errorlevel 1 goto failed
echo.
echo Done: dist-windows\pm2x.exe
echo Put your PC-98 game files and FONT.BMP in dist-windows\game, then start pm2x.exe.
if "%~1"=="" pause
exit /b 0

:failed
echo.
echo It did not work. The messages above say why.
if "%~1"=="" pause
exit /b 1
