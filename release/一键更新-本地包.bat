@echo off
setlocal
set "PS_EXE=%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe"
if not exist "%PS_EXE%" set "PS_EXE=powershell"
if not exist "%~dp0scripts\update_local.ps1" goto :missing
"%PS_EXE%" -NoProfile -Sta -ExecutionPolicy Bypass -File "%~dp0scripts\update_local.ps1" %*
set "RC=%ERRORLEVEL%"
echo.
pause
exit /b %RC%

:missing
echo [错误] 缺少 scripts\update_local.ps1，请先把压缩包完整解压到文件夹中。
pause
exit /b 1
