@echo off
rem Puts the game on an Android phone and opens it there. Plug the phone in, then double-click this.
rem It only builds the app again when something in the game has changed since the last time.
setlocal
title Just Football on your phone
set "UAT=C:\Program Files\Epic Games\UE_5.9\Engine\Build\BatchFiles\RunUAT.bat"
set "ADB=%LOCALAPPDATA%\Android\Sdk\platform-tools\adb.exe"
set "NDKROOT=%LOCALAPPDATA%\Android\Sdk\ndk\28.2.13676358"
set "JAVA_HOME=C:\Program Files\Android\Android Studio\jbr"
set "APK=%~dp0Binaries\Android\FootballGame-arm64.apk"
rem Google Play signs its own copy of the game, and Android never lets another build replace it.
rem So this one is an app of its own, called JF-Test, and the two sit side by side. The name cannot have a space in it.
set "GAME=com.justfootball.game.test"
set "ANDROID=-ini:Engine:[/Script/AndroidRuntimeSettings.AndroidRuntimeSettings]"

if not exist "%ADB%" (
    echo Android's phone tools were not found at "%ADB%"
    goto failed
)

"%ADB%" -d get-state >nul 2>&1
if errorlevel 1 (
    echo No phone found. Check that:
    echo   - one phone is plugged in with a USB cable, and unlocked
    echo   - USB debugging is on, in the phone's Developer options
    echo   - you have tapped Allow if the phone is asking about this computer
    goto failed
)

rem 1 if the app is missing, or older than anything that goes into it.
set "JF_ROOT=%~dp0"
powershell -NoProfile -Command "$apk = Get-Item -LiteralPath $env:APK -ErrorAction SilentlyContinue; if (-not $apk) { exit 1 }; $parts = 'Source','Content','Config','Build\Android','FootballGame.uproject' | ForEach-Object { Join-Path $env:JF_ROOT $_ }; $new = Get-ChildItem -LiteralPath $parts -Recurse -File -ErrorAction SilentlyContinue | Where-Object { $_.LastWriteTime -gt $apk.LastWriteTime } | Select-Object -First 1; if ($new) { exit 1 }; exit 0"
if not errorlevel 1 goto install

if not exist "%UAT%" (
    echo Unreal Engine 5.9 was not found at "%UAT%"
    goto failed
)
echo The game has changed, so the app has to be built again. This can take a while.
echo.
call "%UAT%" BuildCookRun "-project=%~dp0FootballGame.uproject" -platform=Android -cookflavor=ASTC -clientconfig=Development -build -cook -stage -pak -package -unattended -WaitForUATMutex "%ANDROID%:PackageName=%GAME%" "%ANDROID%:ApplicationDisplayName=JF-Test" "%ANDROID%:bEnableBundle=False"
if errorlevel 1 (
    echo.
    echo The app could not be built. The reason is in the lines above.
    goto failed
)

:install
echo.
echo Putting the game on your phone. Say yes if it asks.
"%ADB%" -d install -r "%APK%"
if errorlevel 1 (
    echo.
    echo The phone did not take the app. The reason is in the line above.
    goto failed
)
"%ADB%" -d shell am start -n %GAME%/com.epicgames.unreal.SplashActivity
if errorlevel 1 (
    echo It is installed, but did not open. Open JF-Test on the phone.
    goto failed
)
echo.
echo Have fun! It is called JF-Test on the phone. You can unplug the phone now.
timeout /t 5 >nul
exit /b 0

:failed
echo.
pause
exit /b 1
