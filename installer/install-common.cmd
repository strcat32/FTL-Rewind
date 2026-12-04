@echo off
rem FTL: Rewind's installer for Windows, shared by install_steam.cmd, install_gog.cmd and install_epic.cmd: run one of
rem those. Sets FTL: Rewind up in a folder of its own, FTLRewind in your FTL folder, from a copy of the game. Your FTL
rem folder, your saves and any Hyperspace setup stay as they are. Run it again to update.
rem     Usage: install-common.cmd steam^|gog^|epic ["<FTL folder>"]
rem
rem (Delayed expansion stays off, and every path is used as "%VAR%", in quotes and with its own quotes taken out: a
rem folder's name may hold ! & ^ %% ( ) and spaces. Windows' own tools are called by their full paths.)
setlocal DisableDelayedExpansion
set "HERE=%~dp0"
set "SYS=%SystemRoot%\System32"
set "PS=%SystemRoot%\System32\WindowsPowerShell\v1.0\powershell.exe"
cd /d "%HERE%"
if errorlevel 1 goto :nohere
if not exist "%HERE%dbghelp.dll" goto :nohere

rem The store: which FTL to look for, and the DLLs its FTLGame.exe loads beside the sound's.
set "STORE=%~1"
call :set_store
if not defined STORE_NAME (
    echo Run install_steam.cmd, install_gog.cmd or install_epic.cmd, whichever store your FTL is from. Nothing was installed.
    goto :end
)

rem 1. Find FTL: the folder given, else where the store keeps it. Otherwise ask for it.
set "FTL=%~2"
if defined FTL set "FTL=%FTL:"=%"
if defined FTL goto :found
if /i "%STORE%"=="gog" call :find_gog
if /i "%STORE%"=="epic" call :find_epic
if /i "%STORE%"=="steam" call :find_steam
if not exist "%FTL%\FTLGame.exe" set /p "FTL=Where is %STORE_NAME%'s FTL installed (the folder with FTLGame.exe)? "
if defined FTL set "FTL=%FTL:"=%"
:found
if not defined FTL goto :noftl
if not exist "%FTL%\FTLGame.exe" goto :noftl
if not exist "%FTL%\ftl.dat" goto :nodata

rem 2. Which FTL this is, by FTLGame.exe's SHA-256: FTL: Rewind runs Steam's 1.6.9, 1.6.14 and 1.6.22, GOG's 1.6.13
rem    and Epic's 1.6.12, and no other. Another store's FTL is installed as that store's (its DLLs). And whether
rem    ftl.dat is one FTL ships: any other (a mod's) is taken too, with a word about it.
echo Checking FTL's files in "%FTL%"...
set "FOUND=%TEMP%\ftl-rewind-install-%RANDOM%.txt"
"%PS%" -NoProfile -Command "$h = { param($p) (Get-FileHash -Algorithm SHA256 -LiteralPath (Join-Path $env:FTL $p)).Hash.ToLower() }; $s = switch (& $h 'FTLGame.exe') { '32f1459c22d5f268d323c5cc6ede0a8a704bc13b3a20d0c08b6da097a29c2daf' { 'steam' } '76df0aeddada8be9cabefd917964c9603c1bb5d4c08943362a463050996a746a' { 'steam' } '216ab7ec04af5c9c5d09c9c449d409a4cf0501e6c09c8cf252f650d5674d634c' { 'steam' } 'b5ffd757f939352308416614f2da033d8589a10771e17ac46109cd5f2c83e385' { 'steam' } 'b0dda149c1417905c52b4e87009ce58c9232a7fdcf49389777b95e189b3fb788' { 'gog' } '6a7187a03fed3ae9d0197f117c329a8e9e974bdd41f84359ca3020308321cc28' { 'epic' } default { 'unknown' } }; $d = if (@('d7c4744f91f96303c0342b30c2dcb63843050e0f489426200c683d02fb8abc7d', '5a4c570d5d21c2cdb5919c8ffb0b067aac188d2ebe330a07f1ff824e267061cc', '2f2d7107ced7498af188016fc2944e29572d9065119482803e094fc80b306b1d', 'd4ae090884d567a7fd148760211b9da85c24a7fe983a9e2ad93b687613fc7830') -contains (& $h 'ftl.dat')) { 'known' } else { 'other' }; $s + ' ' + $d" > "%FOUND%" 2>nul
set "EXE_STORE="
set "DATA_KIND="
if exist "%FOUND%" for /f "usebackq tokens=1,2" %%A in ("%FOUND%") do (
    set "EXE_STORE=%%A"
    set "DATA_KIND=%%B"
)
if exist "%FOUND%" del "%FOUND%" >nul 2>&1
if not defined EXE_STORE goto :nocheck
if /i "%EXE_STORE%"=="unknown" goto :unknownexe
if /i "%EXE_STORE%"=="%STORE%" goto :where
set "STORE=%EXE_STORE%"
call :set_store
echo This is %STORE_NAME%'s FTL: FTL: Rewind is installed for it as such.

rem 3. Where FTL: Rewind goes: FTLRewind in the FTL folder; if that can't be written (a folder only an administrator
rem    may change), FTLRewind in your own application data.
:where
set "TARGET=%FTL%\FTLRewind"
if not exist "%TARGET%" mkdir "%TARGET%" >nul 2>&1
copy /y nul "%TARGET%\install.check" >nul 2>&1 || goto :ownfolder
del "%TARGET%\install.check" >nul 2>&1
goto :install
:ownfolder
set "TARGET=%LOCALAPPDATA%\FTLRewind"
echo FTL's folder can't be written without an administrator: FTL: Rewind goes into your own folder instead.
if not exist "%TARGET%" mkdir "%TARGET%"

:install
echo Installing FTL: Rewind from %STORE_NAME%'s FTL in "%FTL%" into "%TARGET%"

rem 4. The game's data: ftl.dat as FTL plays it, FTL's own or modded (0.69 on). A mod's images, sound and translations
rem    are used; modded rules (data/'s files) play their own demos. The game checks it has all of FTL's files.
set "DATA=%FTL%\ftl.dat"
if not exist "%DATA%" goto :nodata
if /i not "%DATA_KIND%"=="other" goto :copy
echo.
if exist "%FTL%\ftl.dat.vanilla" (
    echo A mod manager has patched FTL's ftl.dat: FTL: Rewind takes it as FTL plays it, the mod's images and sounds too.
) else (
    echo Note: this ftl.dat is not one FTL ships: a mod's, or a damaged file. FTL: Rewind takes it as it is.
)
echo If it lacks some of FTL's own files, the game says so at its main menu. If the mod changes the game's rules,
echo its demos play only where the same rules are, and don't count in the rankings. If you didn't mod FTL, have
echo %STORE_NAME% check FTL's files and run this installer again.
echo.

rem 5. The game: its program, its DLLs (the sound's and the store's: FTL: Rewind keeps the store from starting) and
rem    that data.
:copy
for %%F in (FTLGame.exe bass.dll bassmix.dll %STORE_DLLS%) do (
    if exist "%FTL%\%%F" copy /y "%FTL%\%%F" "%TARGET%\" >nul || goto :failed
)
copy /y "%DATA%" "%TARGET%\ftl.dat" >nul || goto :failed
rem    FTL's settings (the screen, the sound, your controls: settings.ini, which FTL keeps in its own folder): yours
rem    come along on the first install, so the game plays with your key bindings; an update keeps FTL: Rewind's own.
if exist "%FTL%\settings.ini" if not exist "%TARGET%\settings.ini" copy "%FTL%\settings.ini" "%TARGET%\" >nul

rem 6. FTL: Rewind: dbghelp.dll, which the game loads from its own folder, and the documents. From this installer's
rem    own folder, by its full path: never a dbghelp.dll from wherever the installer was started.
copy /y "%HERE%dbghelp.dll" "%TARGET%\" >nul || goto :failed
for %%F in (README.md INSTALL.md CHANGELOG.md LICENSE LICENSE-AGPL-3.0 COPYRIGHT.md) do if exist "%HERE%%%F" copy /y "%HERE%%%F" "%TARGET%\" >nul
if not exist "%HERE%docs\usage.md" goto :shortcut
if not exist "%TARGET%\docs" mkdir "%TARGET%\docs"
copy /y "%HERE%docs\usage.md" "%TARGET%\docs\" >nul

rem 7. A desktop shortcut, "FTL Rewind" (in SHORTCUT_DIR instead, when that is set).
:shortcut
"%PS%" -NoProfile -Command "$d = $env:SHORTCUT_DIR; if (-not $d) { $d = [Environment]::GetFolderPath('Desktop') }; $s = (New-Object -ComObject WScript.Shell).CreateShortcut($d + '\FTL Rewind.lnk'); $s.TargetPath = $env:TARGET + '\FTLGame.exe'; $s.WorkingDirectory = $env:TARGET; $s.Save()" >nul 2>&1

echo.
echo Done. FTL: Rewind is installed in:
echo   "%TARGET%"
echo Start it with the "FTL Rewind" shortcut on your desktop. Your profiles and demos go to
echo Documents\My Games\FTL-Rewind. To uninstall, delete the FTLRewind folder above and the shortcut; your
echo profiles and demos stay in Documents\My Games\FTL-Rewind until you delete that folder too.
goto :end

rem STORE's name and the DLLs its FTLGame.exe loads beside the sound's (none for an unknown STORE).
:set_store
set "STORE_NAME="
set "STORE_DLLS="
if /i "%STORE%"=="steam" (
    set "STORE_NAME=Steam"
    set "STORE_DLLS=steam_api.dll steam_wrapper.dll"
)
if /i "%STORE%"=="gog" (
    set "STORE_NAME=GOG"
    set "STORE_DLLS=Galaxy.dll galaxy_wrapper.dll"
)
rem (Epic's FTL has no store layer: no DLLs of its own.)
if /i "%STORE%"=="epic" set "STORE_NAME=the Epic Games Store"
goto :eof

rem Steam's FTL: in Steam's own library, or in one of the libraries Steam lists.
:find_steam
set "STEAM="
for /f "tokens=2*" %%A in ('^""%SYS%\reg.exe" query "HKCU\Software\Valve\Steam" /v SteamPath 2^>nul^"') do set "STEAM=%%B"
if defined STEAM set "STEAM=%STEAM:"=%"
if not defined STEAM goto :eof
set "FTL=%STEAM%\steamapps\common\FTL Faster Than Light"
if exist "%FTL%\FTLGame.exe" goto :eof
if not exist "%STEAM%\steamapps\libraryfolders.vdf" goto :eof
rem (The file is read here, line by line: its "path" lines name the libraries, with \\ for each \.)
for /f "usebackq tokens=1,*" %%K in ("%STEAM%\steamapps\libraryfolders.vdf") do if /i "%%~K"=="path" (
    set "LIB=%%~L"
    call :library
)
goto :eof

rem A library Steam lists (LIB, as the file writes it): FTL's folder, if FTL is in it.
:library
if not defined LIB goto :eof
set "LIB=%LIB:"=%"
if not defined LIB goto :eof
set "LIB=%LIB:\\=\%"
if exist "%LIB%\steamapps\common\FTL Faster Than Light\FTLGame.exe" set "FTL=%LIB%\steamapps\common\FTL Faster Than Light"
goto :eof

rem GOG's FTL (FTL: Advanced Edition, GOG's game 1207659102): where GOG Galaxy or GOG's own installer registered it,
rem else the folders they install to by default.
:find_gog
set "FTL="
for %%R in ("HKLM\SOFTWARE\WOW6432Node\GOG.com\Games\1207659102" "HKLM\SOFTWARE\GOG.com\Games\1207659102") do (
    if not defined FTL for /f "tokens=2*" %%A in ('^""%SYS%\reg.exe" query %%R /v path 2^>nul^"') do set "FTL=%%B"
)
if defined FTL set "FTL=%FTL:"=%"
if defined FTL if exist "%FTL%\FTLGame.exe" goto :eof
for %%D in ("%ProgramFiles(x86)%\GOG Galaxy\Games\FTL Advanced Edition" "%ProgramFiles%\GOG Galaxy\Games\FTL Advanced Edition" "%SystemDrive%\GOG Games\FTL Advanced Edition") do (
    if exist "%%~D\FTLGame.exe" set "FTL=%%~D"
)
goto :eof

rem The Epic Games Store's FTL (its app "Blowfish", "Faster Than Light"): where the launcher's manifests say it is,
rem else the launcher's default folder.
:find_epic
set "FTL="
rem (PowerShell reads the manifests, JSON, and writes the folder to a file of the installer's own: through "for /f",
rem cmd would parse its line again.)
set "FOUND=%TEMP%\ftl-rewind-install-%RANDOM%.txt"
"%PS%" -NoProfile -Command "$d = Join-Path $env:ProgramData 'Epic\EpicGamesLauncher\Data\Manifests'; foreach ($f in (Get-ChildItem -LiteralPath $d -Filter *.item -ErrorAction SilentlyContinue)) { try { $j = ConvertFrom-Json (Get-Content -LiteralPath $f.FullName -Raw); if ($j.AppName -eq 'Blowfish' -or $j.DisplayName -eq 'Faster Than Light') { $j.InstallLocation; break } } catch {} }" > "%FOUND%" 2>nul
if exist "%FOUND%" set /p FTL=<"%FOUND%"
if exist "%FOUND%" del "%FOUND%" >nul 2>&1
if defined FTL set "FTL=%FTL:"=%"
if defined FTL if exist "%FTL%\FTLGame.exe" goto :eof
if exist "%ProgramFiles%\Epic Games\FasterThanLight\FTLGame.exe" set "FTL=%ProgramFiles%\Epic Games\FasterThanLight"
goto :eof

:nohere
echo The installer can't find its own files (dbghelp.dll beside it, in "%HERE%").
echo Unpack the whole archive into a folder on this PC first, then run the installer there. Nothing was installed.
goto :end

:noftl
echo No FTLGame.exe in "%FTL%". Nothing was installed.
goto :end

:unknownexe
echo This FTLGame.exe is not one FTL: Rewind can run. It runs Steam's FTL 1.6.9, 1.6.14 and 1.6.22, GOG's 1.6.13
echo and Epic's 1.6.12, as the store installs them. Have %STORE_NAME% check FTL's files (a patched or replaced
echo FTLGame.exe doesn't do), then run this installer again. Nothing was installed.
goto :end

:nocheck
echo FTL's files couldn't be checked (Windows PowerShell didn't run). Nothing was installed.
goto :end

:nodata
echo No ftl.dat, FTL's game data, in "%FTL%". Have %STORE_NAME% check or repair FTL's files (Steam: FTL's
echo Properties, Installed Files, Verify integrity; GOG Galaxy: FTL's settings, Manage installation, Verify / Repair;
echo the Epic Games Launcher: FTL's "..." menu, Manage, Verify),
echo then run this installer again. Nothing was installed.
goto :end

:failed
echo.
echo Copying failed. If FTL: Rewind is running, close it and run the installer again.
:end
echo.
pause
