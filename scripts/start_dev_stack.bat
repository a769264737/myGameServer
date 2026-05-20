@echo off
cd /d "%~dp0.."
powershell -NoProfile -ExecutionPolicy Bypass -File ".\scripts\start_dev_stack.ps1"
if errorlevel 1 pause
else echo. & echo 服务已启动，请保持本窗口或最小化的 mmo_server 窗口不要关闭。 & pause
