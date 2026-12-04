@echo off
rem Servo-craneo: deja el monitoreo corriendo en segundo plano, SIN ventana, y hace que arranque solo con Windows.
rem Va por cable si la placa esta enchufada a la PC; si no, por WiFi.
rem Lo que va pasando queda anotado en servocraneo.log (en esta carpeta).
call "%~dp0iniciar_monitor.bat" --instalar-inicio
