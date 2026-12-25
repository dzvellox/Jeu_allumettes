@echo off
cd /d "%~dp0"
wsl.exe -d Ubuntu -- sh -c "if ! pkg-config --exists xft; then sudo apt-get install -y pkg-config libxft-dev || exit 1; fi; make && exec ./main.out"
if errorlevel 1 pause
