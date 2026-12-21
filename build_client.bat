@echo off
setlocal
cd /d "%~dp0"

if not exist build mkdir build

rem Build a statically linked 64-bit console client with MinGW-w64 g++.
g++ -std=c++17 -O2 -Wall -Wextra -pedantic ^
    -finput-charset=UTF-8 -fexec-charset=UTF-8 ^
    -static -Ithird_party ^
    Client\main.cpp Client\Client.cpp Client\ChatManager.cpp ^
    -o build\ChatRoomClient.exe -lws2_32

if errorlevel 1 (
    echo.
    echo Build failed. Make sure MinGW-w64 g++ is in PATH.
    exit /b 1
)

echo.
echo Build succeeded: build\ChatRoomClient.exe
endlocal
