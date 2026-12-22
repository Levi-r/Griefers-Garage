@echo off
rem Builds the custom model from your own copy of the game. See build-model.ps1 for what it does.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0build-model.ps1" %*
pause
