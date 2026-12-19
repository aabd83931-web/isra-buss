@echo off
chcp 65001 >nul
cd /d "%~dp0"
if not exist windows mkdir windows
set CORE=backend\src\cli\ConsoleMenu.cpp backend\src\core\Logger.cpp backend\src\core\RateLimiter.cpp backend\src\core\Scheduler.cpp backend\src\core\TimeUtils.cpp backend\src\models\Area.cpp backend\src\models\Bus.cpp backend\src\models\Trip.cpp backend\src\models\User.cpp backend\src\server\ApiServer.cpp backend\src\services\AuthService.cpp backend\src\services\DispatchAdvisor.cpp backend\src\services\ReportService.cpp backend\src\services\TransportService.cpp backend\src\storage\Database.cpp
set FLAGS=-std=c++17 -O2 -Ibackend\include -D_WIN32_WINNT=0x0A00
echo Building Israa Bus with MinGW-w64 ...
g++ %FLAGS% %CORE% backend\src\main.cpp -o windows\israa_bus.exe -static -lws2_32
if errorlevel 1 (echo BUILD FAILED & pause & exit /b 1)
echo Build OK: windows\israa_bus.exe
pause
