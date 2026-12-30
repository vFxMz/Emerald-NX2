@echo off
rem Doppio clic per installare i prerequisiti di build (vedi setup-prereqs.ps1).
rem Opzioni utili: setup-prereqs.cmd -DryRun   (solo controllo)   |   -Yes (non chiede conferma)
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0setup-prereqs.ps1" %*
echo.
pause
