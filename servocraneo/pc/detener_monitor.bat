@echo off
rem Servo-craneo: frena el monitoreo que este corriendo (el oculto o el de la ventana).
rem Sigue arrancando con Windows; para sacarlo de ahi: quitar_arranque.bat
call "%~dp0iniciar_monitor.bat" --detener
