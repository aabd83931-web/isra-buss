@echo off
chcp 65001 >nul
title Israa Bus Server
cd /d "%~dp0"
windows\israa_bus.exe 8080
pause
