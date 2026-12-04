@echo off
rem Servo-craneo: manda las estadisticas de la PC a la placa, en esta ventana.
rem Doble clic y listo: por cable si la placa esta enchufada a la PC, si no por WiFi.
rem Para que corra sin ventana y arranque con Windows: arrancar_con_windows.bat
title Servo-craneo - enlace con la PC
cd /d "%~dp0"

set "PY="
where py >nul 2>nul && set "PY=py -3"
if not defined PY (
  where python >nul 2>nul && set "PY=python"
)
if not defined PY (
  echo No encuentro Python. Instalalo de python.org y marca "Add python.exe to PATH".
  pause
  exit /b 1
)

%PY% -c "import psutil, serial" >nul 2>nul
if errorlevel 1 (
  echo Instalando lo que necesita el script ^(psutil y pyserial^), solo la primera vez...
  %PY% -m pip install --disable-pip-version-check psutil pyserial
  if errorlevel 1 (
    echo No se pudo instalar. Revisa la conexion a internet y volve a probar.
    pause
    exit /b 1
  )
)

if "%~1"=="" (
  echo.
  echo Si el Monitor serie del Arduino IDE esta abierto, cerralo: el puerto lo usa un solo programa a la vez.
  echo.
)
%PY% enviar_datos.py %*
echo.
pause
