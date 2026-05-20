@echo off
REM Forward to ASCII launcher (more reliable when double-clicked).
cd /d "%~dp0"
start "" "%~dp0START_SERVER.bat"
