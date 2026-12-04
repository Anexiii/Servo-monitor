@echo off
rem Servo-craneo: instala lo necesario para leer la temperatura de la CPU en Windows.
title Servo-craneo - temperatura de la CPU
echo Voy a instalar dos cosas con winget (el instalador de Windows):
echo   - PawnIO: el driver que deja leer los sensores. Windows te va a pedir permiso: deci Si.
echo   - LibreHardwareMonitor: el programa que lee las temperaturas.
echo Si winget pregunta si aceptas los terminos, escribi Y y Enter.
echo.
winget install --id namazso.PawnIO -e --source winget
winget install --id LibreHardwareMonitor.LibreHardwareMonitor -e --source winget
echo.

set "LHM="
if exist "%LOCALAPPDATA%\Microsoft\WinGet\Links\LibreHardwareMonitor.exe" set "LHM=%LOCALAPPDATA%\Microsoft\WinGet\Links\LibreHardwareMonitor.exe"
if not defined LHM for /r "%LOCALAPPDATA%\Microsoft\WinGet\Packages" %%f in (LibreHardwareMonitor.exe) do if exist "%%f" set "LHM=%%f"
if not defined LHM (
  echo No encuentro LibreHardwareMonitor instalado. Mira los mensajes de arriba.
  pause
  exit /b 1
)

echo Abro LibreHardwareMonitor como administrador. Windows te va a pedir permiso: deci Si.
powershell -NoProfile -Command "Start-Process -FilePath '%LHM%' -Verb RunAs"
echo.
echo En LibreHardwareMonitor, en el menu Options, activa:
echo   - Start Minimized
echo   - Minimize To Tray
echo   - Run On Windows Startup
echo   - Remote Web Server ^> Run
echo Asi arranca solo con Windows y el script toma la temperatura de ahi.
echo Si Windows pregunta por el firewall, alcanza con "Redes privadas".
echo.
pause
