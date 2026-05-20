@echo off
chcp 65001 >nul 2>&1
cd /d "%~dp0"
title MMO Stop Server

powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\stop_dev_stack.ps1"
echo.
pause
