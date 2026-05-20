@echo off
cd /d "%~dp0.."
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0stop_dev_stack.ps1"
exit /b %ERRORLEVEL%
