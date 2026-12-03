@echo off
rem Extracts the planet colour maps (or what Extract-GameFiles.ps1 -Filter names) from Starfield's archives.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0Extract-GameFiles.ps1" %*
pause
