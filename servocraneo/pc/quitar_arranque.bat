@echo off
rem Servo-craneo: frena el monitoreo y hace que ya no arranque solo con Windows.
rem Para volver a ponerlo: arrancar_con_windows.bat
call "%~dp0iniciar_monitor.bat" --quitar-inicio
