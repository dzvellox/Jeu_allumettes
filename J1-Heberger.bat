@echo off
cd /d "%~dp0"
powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0lan.ps1" -Joueur 1
if errorlevel 1 pause
