@echo off
REM 若编辑器场景仍报 WebGL2，可用此脚本启动（禁用 GPU 合成，部分环境可消除报错）
set CREATOR=C:\ProgramData\cocos\editors\Creator\3.8.8\CocosCreator.exe
set PROJECT=%~dp0..
start "" "%CREATOR%" --project "%PROJECT%" --disable-gpu-compositing
