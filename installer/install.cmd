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
    if not exist "!FTL!\FTLGame.exe" for /f "tokens=1,*" %%K in ('findstr /c:"\"path\"" "%%B\steamapps\libraryfolders.vdf" 2^>nul') do (
        set "LIB=%%~L"
        if exist "!LIB:\\=\!\steamapps\common\FTL Faster Than Light\FTLGame.exe" set "FTL=!LIB:\\=\!\steamapps\common\FTL Faster Than Light"
    )
)
if not exist "!FTL!\FTLGame.exe" set /p "FTL=Where is FTL installed (the folder with FTLGame.exe)? "
set "FTL=!FTL:"=!"
if not exist "!FTL!\FTLGame.exe" (echo No FTLGame.exe in "!FTL!". Nothing was installed. & goto :end)
set "TARGET=!FTL!\FTLRewind"
echo Installing FTL: Rewind from "!FTL!" into "!TARGET!"

rem 2. The game's data: vanilla FTL's (the untouched copy a mod manager keeps, if there is one). A mod manager's patched
rem    ftl.dat plays by other rules than vanilla's, so it isn't taken: its SHA-256 must be FTL 1.6's own.
set "DATA=!FTL!\ftl.dat"
if exist "!FTL!\ftl.dat.vanilla" set "DATA=!FTL!\ftl.dat.vanilla"
set "HASH="
for /f %%H in ('powershell -NoProfile -Command "(Get-FileHash -Algorithm SHA256 -LiteralPath $env:DATA).Hash"') do set "HASH=%%H"
set "VANILLA="
if /i "!HASH!"=="D7C4744F91F96303C0342B30C2DCB63843050E0F489426200C683D02FB8ABC7D" set "VANILLA=1"
if /i "!HASH!"=="5A4C570D5D21C2CDB5919C8FFB0B067AAC188D2EBE330A07F1FF824E267061CC" set "VANILLA=1"
if not defined VANILLA (
    echo FTL's data, "!DATA!", isn't vanilla FTL's: a mod manager ^(Slipstream, for one^) has patched it.
    echo FTL: Rewind plays vanilla FTL. Restore FTL's own files ^(in Steam: FTL's Properties, Installed Files,
    echo Verify integrity of game files^), run this installer again, then apply your mods again if you want them.
    echo Nothing was installed.
    goto :end
)

rem 3. The game: its program, its DLLs and that data.
if not exist "!TARGET!" mkdir "!TARGET!"
for %%F in (FTLGame.exe bass.dll bassmix.dll steam_api.dll steam_wrapper.dll) do (
    if exist "!FTL!\%%F" copy /y "!FTL!\%%F" "!TARGET!\" >nul || goto :failed
)
copy /y "!DATA!" "!TARGET!\ftl.dat" >nul || goto :failed

rem 4. FTL: Rewind: dbghelp.dll, which the game loads from its own folder, and the documents.
copy /y "dbghelp.dll" "!TARGET!\" >nul || goto :failed
for %%F in (README.md INSTALL.md CHANGELOG.md LICENSE COPYRIGHT.md) do if exist "%%F" copy /y "%%F" "!TARGET!\" >nul
if exist "docs\usage.md" (
    if not exist "!TARGET!\docs" mkdir "!TARGET!\docs"
    copy /y "docs\usage.md" "!TARGET!\docs\" >nul
)

rem 5. A desktop shortcut, "FTL Rewind" (in SHORTCUT_DIR instead, when that is set).
powershell -NoProfile -Command "$d = $env:SHORTCUT_DIR; if (-not $d) { $d = [Environment]::GetFolderPath('Desktop') }; $s = (New-Object -ComObject WScript.Shell).CreateShortcut($d + '\FTL Rewind.lnk'); $s.TargetPath = $env:TARGET + '\FTLGame.exe'; $s.WorkingDirectory = $env:TARGET; $s.Save()" >nul 2>&1

echo.
echo Done. FTL: Rewind is installed in:
echo   !TARGET!
echo Start it with the "FTL Rewind" shortcut on your desktop. Your profiles and demos go to
echo Documents\My Games\FTL-Rewind. To uninstall, delete the FTLRewind folder above and the shortcut; your
echo profiles and demos stay in Documents\My Games\FTL-Rewind until you delete that folder too.
goto :end

:failed
echo.
echo Copying failed. If FTL: Rewind is running, close it and run the installer again.
:end
echo.
pause
