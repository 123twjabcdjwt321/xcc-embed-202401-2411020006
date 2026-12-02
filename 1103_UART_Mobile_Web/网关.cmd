@echo off
chcp 65001 >nul
title STM32 串口网关（串口 → 网页）
set PY=D:\python\python.exe
if not exist "%PY%" set PY=python
"%PY%" "%~dp0网关.py"
echo.
echo 网关已退出。
pause
