@echo off
rem Opens the game on its own, without the editor. Double-click it.
set "UE=C:\Program Files\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe"
if not exist "%UE%" (
    echo Unreal Engine 5.9 was not found at "%UE%"
    pause
    exit /b 1
)
start "" "%UE%" "%~dp0FootballGame.uproject" -game -windowed -ResX=1600 -ResY=900
