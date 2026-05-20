@echo off
cd /d "%~dp0"
start "MMO Stop" cmd /k "%~dp0_launch_stop.cmd"
