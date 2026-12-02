@echo off
chcp 65001 >nul
title 时间同步（电脑 → 开发板）
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0时间同步.ps1"
echo.
pause
