@echo off
setlocal
chcp 65001 >nul
"%~dp0runtime\python.exe" -B "%~dp0server.py" --app %*
if errorlevel 1 (
  echo 启动失败。请完整解压补丁包后重试，并保留上方错误信息。
  pause
  exit /b 1
)
