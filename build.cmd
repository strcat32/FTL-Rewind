@echo off
rem Builds FTL: Rewind from source (see README.md): build\dbghelp.dll (-Platform linux: build\linux\FTLRewind.so).
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\build.ps1" %*
exit /b %ERRORLEVEL%
