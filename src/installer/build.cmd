@echo off
setlocal
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build-msi.ps1" %*
endlocal
