@echo off
rem Builds FTL: Rewind from source (see README.md): build\FTLRewind.dll and its loader.
powershell -NoProfile -ExecutionPolicy Bypass -File "%~dp0tools\build.ps1" %*
exit /b %ERRORLEVEL%
