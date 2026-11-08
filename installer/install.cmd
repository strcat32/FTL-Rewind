@echo off
rem FTL: Rewind installer for Windows. Sets FTL: Rewind up in a folder of its own, FTLRewind in your FTL folder, from a
rem copy of Steam's FTL (1.6.14 or 1.6.22, or 1.6.9 as Hyperspace's downgrade makes it). Your FTL folder, your saves
rem and any Hyperspace setup stay as they are. Run it again to update.     Usage: install.cmd ["<FTL folder>"]
setlocal EnableDelayedExpansion
cd /d "%~dp0"

rem 1. Find FTL: the folder given, Steam's own library, or each library Steam lists. Otherwise ask for it.
set "FTL=%~1"
if not defined FTL for /f "tokens=2*" %%A in ('reg query "HKCU\Software\Valve\Steam" /v SteamPath 2^>nul') do (
    set "FTL=%%B\steamapps\common\FTL Faster Than Light"
    if not exist "!FTL!\FTLGame.exe" for /f "tokens=1,2" %%K in ('findstr /c:"\"path\"" "%%B\steamapps\libraryfolders.vdf" 2^>nul') do (
        set "LIB=%%~L"
        if exist "!LIB:\\=\!\steamapps\common\FTL Faster Than Light\FTLGame.exe" set "FTL=!LIB:\\=\!\steamapps\common\FTL Faster Than Light"
    )
)
if not exist "!FTL!\FTLGame.exe" set /p "FTL=Where is FTL installed (the folder with FTLGame.exe)? "
set "FTL=!FTL:"=!"
if not exist "!FTL!\FTLGame.exe" (echo No FTLGame.exe in "!FTL!". Nothing was installed. & goto :end)
set "TARGET=!FTL!\FTLRewind"
echo Installing FTL: Rewind from "!FTL!" into "!TARGET!"

rem 2. The game: its program and its DLLs, and its data (the untouched copy a mod manager keeps, if there is one).
if not exist "!TARGET!" mkdir "!TARGET!"
for %%F in (FTLGame.exe bass.dll bassmix.dll steam_api.dll steam_wrapper.dll) do (
    if exist "!FTL!\%%F" copy /y "!FTL!\%%F" "!TARGET!\" >nul || goto :failed
)
set "DATA=!FTL!\ftl.dat"
if exist "!FTL!\ftl.dat.vanilla" set "DATA=!FTL!\ftl.dat.vanilla"
copy /y "!DATA!" "!TARGET!\ftl.dat" >nul || goto :failed

rem 3. FTL: Rewind: dbghelp.dll, which the game loads from its own folder, and the documents.
copy /y "dbghelp.dll" "!TARGET!\" >nul || goto :failed
for %%F in (README.md INSTALL.md LICENSE COPYRIGHT.md) do if exist "%%F" copy /y "%%F" "!TARGET!\" >nul

rem 4. A desktop shortcut, "FTL Rewind" (in SHORTCUT_DIR instead, when that is set).
powershell -NoProfile -Command "$d = $env:SHORTCUT_DIR; if (-not $d) { $d = [Environment]::GetFolderPath('Desktop') }; $s = (New-Object -ComObject WScript.Shell).CreateShortcut($d + '\FTL Rewind.lnk'); $s.TargetPath = $env:TARGET + '\FTLGame.exe'; $s.WorkingDirectory = $env:TARGET; $s.Save()" >nul 2>&1

echo.
echo Done. FTL: Rewind is installed in:
echo   !TARGET!
echo Start it with the "FTL Rewind" shortcut on your desktop. Your profiles and demos go to
echo Documents\My Games\FTL-Rewind. To uninstall, delete that folder and the shortcut.
goto :end

:failed
echo.
echo Copying failed. If FTL: Rewind is running, close it and run the installer again.
:end
echo.
pause
