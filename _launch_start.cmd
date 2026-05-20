@echo off
chcp 65001 >nul 2>&1
cd /d "%~dp0"
title MMO Local Server

echo.
echo  Starting mmo_server :5000 + ws_gateway :5001 ...
echo.

where powershell >nul 2>&1
if errorlevel 1 (
    echo [ERROR] PowerShell not found.
    goto :done
)

powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\start_dev_stack.ps1"
set ERR=%ERRORLEVEL%

echo.
if "%ERR%"=="0" (
    echo Opening browser ...
    timeout /t 1 /nobreak >nul
    start "" "http://127.0.0.1:5001/"
    echo.
    echo Done. Services run in background. Use STOP_SERVER.bat to stop.
) else (
    echo [FAILED] See run_logs\ folder. Try scripts\build_windows.bat first.
)

:done
echo.
pause
