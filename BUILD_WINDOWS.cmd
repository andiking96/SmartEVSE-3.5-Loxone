@echo off
cd /d "%~dp0"
py -3 build_loxone.py
if errorlevel 1 echo Build fehlgeschlagen. Keine neue Firmware freigegeben.
pause
