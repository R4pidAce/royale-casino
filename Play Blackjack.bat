@echo off
rem Double-click to play. Builds the game first if it hasn't been built yet.
cd /d "%~dp0"
if not exist "build\Blackjack.exe" (
    powershell -NoProfile -ExecutionPolicy Bypass -File "scripts\build.ps1"
    if errorlevel 1 (
        echo.
        echo Build failed. See the messages above.
        pause
        exit /b 1
    )
)
start "" "build\Blackjack.exe"
