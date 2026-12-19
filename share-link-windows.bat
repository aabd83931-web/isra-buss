@echo off
chcp 65001 >nul
title Israa Bus - Public link
cd /d "%~dp0"
if not exist windows\cloudflared.exe (
  echo Downloading cloudflared ^(one time only^) ...
  curl -L -o windows\cloudflared.exe https://github.com/cloudflare/cloudflared/releases/latest/download/cloudflared-windows-amd64.exe
  if errorlevel 1 (echo Download failed. Check your internet. & pause & exit /b 1)
)
start "Israa Bus Server" windows\israa_bus.exe 8080
timeout /t 3 >nul
echo.
echo ==================================================================
echo   Copy the link that ends with  .trycloudflare.com  and share it.
echo   Keep this window and the server window OPEN.
echo ==================================================================
echo.
windows\cloudflared.exe tunnel --no-autoupdate --url http://localhost:8080
pause
