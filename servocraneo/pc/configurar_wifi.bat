@echo off
rem Servo-craneo: le carga tu red WiFi a la placa, por el cable USB. Se hace una sola vez.
rem La red tiene que ser de 2,4 GHz (el ESP32 no ve las de 5 GHz).
call "%~dp0iniciar_monitor.bat" --configurar-wifi
