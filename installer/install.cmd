@echo off
rem FTL: Rewind's installer for Windows. Finds your FTL (Steam's, GOG's, the Epic Games Store's; or asks where it is)
rem and sets FTL: Rewind up in a folder of its own, FTLRewind in your FTL folder, from a copy of the game. Your FTL
rem folder, your saves and any Hyperspace setup stay as they are. Run it again to update.
rem     Usage: install.cmd ["<FTL folder>"]
rem
rem Plain batch with Windows' own tools (reg, certutil, findstr, copy): no PowerShell, nothing of the system changed.
rem A folder's name may hold ! & ^ ( ) and spaces: a path is kept with delayed expansion off, used in quotes only, and
rem written out with it on (!var!, which takes a value as it is). The work files go to a folder of their own in TEMP.
rem For the installer's tests:
rem   REWIND_INSTALL_SEARCH  folders (separated by ;) looked at in place of the stores' own places
rem   SHORTCUT_DIR           where the shortcut goes, in place of the desktop
setlocal EnableExtensions DisableDelayedExpansion
set "HERE=%~dp0"
set "GIVEN=%~1"
set "WORK=%TEMP%\FTLRewind-install-%RANDOM%%RANDOM%"
mkdir "%WORK%" >nul 2>&1
call :main
set "CODE=%ERRORLEVEL%"
rd /s /q "%WORK%" >nul 2>&1
echo.
pause
exit /b %CODE%

:main
if not exist "%HERE%dbghelp.dll" goto :nofiles
if not exist "%HERE%builds.txt" goto :nofiles
if exist "%WORK%\" goto :files
echo The installer can't make a folder for its work in TEMP. Nothing was installed.
exit /b 1
:nofiles
set MSG=The installer can't find its own files (dbghelp.dll and builds.txt beside it, in "%HERE%").
call :say
echo Unpack the whole archive into a folder on this PC first, then run the installer there. Nothing was installed.
exit /b 1
:files
set "RUNS=It runs Steam's FTL 1.6.9, 1.6.14 and 1.6.22, GOG's 1.6.13 and Epic's 1.6.12, as the store installs them."

rem 1. Which FTL: the folder given; else every FTL the stores have, to choose from, or the folder typed.
if not defined GIVEN goto :search
set "LOOKIN=%GIVEN%"
call :look
if defined LFOUND goto :chosen
set MSG=No FTLGame.exe in "%GIVEN%". Nothing was installed.
goto :stop

:search
echo Looking for FTL...
type nul > "%WORK%\places.txt"
if defined REWIND_INSTALL_SEARCH goto :searchgiven
call :findsteam
call :findgog
call :findepic
goto :searched
:searchgiven
for %%p in ("%REWIND_INSTALL_SEARCH:;=" "%") do (set "CAND=%%~p" & call :addline places.txt)
:searched
set "USABLE=0"
type nul > "%WORK%\found.txt"
type nul > "%WORK%\seen.txt"
for /f "usebackq eol=| delims=" %%p in ("%WORK%\places.txt") do (set "LOOKIN=%%p" & call :place)
if %USABLE%==1 goto :one
if %USABLE% GTR 1 goto :several
echo No FTL was found where Steam, GOG and the Epic Games Store keep it.
goto :another

:one
set "ITEMNO=1"
call :item
set MSG=Found FTL, %LBUILD%:
call :say
set MSG=  "%LFOLDER%"
call :say
call :ask "Install FTL: Rewind for it?  [Enter] yes   [C] another folder   [N] no : "
if /i "%ANSWER%"=="c" goto :another
if not defined ANSWER goto :chosen
if /i "%ANSWER%"=="y" goto :chosen
if /i "%ANSWER%"=="yes" goto :chosen
echo Nothing was installed.
exit /b 1

:several
set MSG=Found FTL in %USABLE% places:
call :say
for /f "usebackq eol=| tokens=1-4 delims=|" %%a in ("%WORK%\found.txt") do (set "LN=%%a" & set "LF=%%b" & set "LB=%%d" & call :listline)
echo   [C] another folder
rem (An answer that is none of these asks again; no answer three times in a row, as when no one is there to type: none.)
set "EMPTY=0"
:pick
if %EMPTY% GEQ 3 goto :nonechosen
call :ask "Which one is FTL: Rewind for? (run the installer again for another) : "
set /a EMPTY+=1
if not defined ANSWER goto :pick
set "EMPTY=0"
if /i "%ANSWER%"=="c" goto :another
set "ITEMNO=%ANSWER%"
call :item
if defined LFOUND goto :chosen
goto :pick
:nonechosen
echo.
echo None was chosen. Nothing was installed.
exit /b 1

:another
call :ask "Where is FTL installed (the folder with FTLGame.exe)? "
set "LOOKIN=%ANSWER%"
call :look
if defined LFOUND goto :chosen
set MSG=No FTLGame.exe in "%ANSWER%". Nothing was installed.
goto :stop

rem 2. Its files. FTLGame.exe must be a program FTL: Rewind runs (by its SHA-256); ftl.dat may be any: one FTL doesn't
rem    ship (a mod's) is taken as it is, with a word about it.
:chosen
set "SOURCE=%LFOLDER%"
set "NAME=%LBUILD%"
set "STORE=%LSTORE%"
if defined STORE goto :known
set MSG=The FTLGame.exe in "%SOURCE%" is not one FTL: Rewind can run.
call :say
echo %RUNS%
echo Have the store check FTL's files (a patched or replaced FTLGame.exe doesn't do), then run this installer again.
echo Nothing was installed.
exit /b 1
:known
set "OSTORE=%STORE%"
call :storename
set "SNAME=%ONAME%"
call :storeinfo
if exist "%SOURCE%\ftl.dat" goto :hasdata
set MSG=No ftl.dat, FTL's game data, in "%SOURCE%". Have the store check FTL's files, then run this
call :say
set MSG=installer again. %SCHECK%
call :say
echo Nothing was installed.
exit /b 1
:hasdata
set MSG=Checking FTL's files in "%SOURCE%"...
call :say
set "DATA=%SOURCE%\ftl.dat"
set "SHAFILE=%DATA%"
call :sha
call :isdata
set "MODDED=1"
if defined SHIPPED set "MODDED="
rem (FTL: Hyperspace's data, by its file's name among the package's names.)
set "HYPER="
if not defined MODDED goto :nohyper
findstr /m /l /c:"data/hyperspace.xml" "%DATA%" >nul 2>&1 && set "HYPER=1"
if not defined HYPER goto :nohyper
set "KEPT=%SOURCE%\ftl.dat.vanilla"
if not exist "%KEPT%" goto :nohyper
set "SHAFILE=%KEPT%"
call :sha
call :isdata
if not defined SHIPPED goto :nohyper
set "DATA=%KEPT%"
set "MODDED="
:nohyper

rem 3. Where FTL: Rewind goes: FTLRewind in the FTL folder; if that can't be written (a folder only an administrator
rem    may change), FTLRewind in your own application data (with the store's name, where another store's FTL has
rem    that folder already).
set "TARGET=%SOURCE%\FTLRewind"
set "WDIR=%TARGET%"
call :writable
if defined WOK goto :targetok
echo FTL's folder can't be written without an administrator: FTL: Rewind goes into your own folder instead.
set "TARGET=%LOCALAPPDATA%\FTLRewind"
set "LOOKIN=%TARGET%"
call :look
if not defined LSTORE goto :local
if "%LSTORE%"=="%STORE%" goto :local
set "TARGET=%TARGET%-%SNAME%"
:local
set "WDIR=%TARGET%"
call :writable
if defined WOK goto :targetok
set MSG="%TARGET%" can't be written either. Nothing was installed.
goto :stop
:targetok
set MSG=Installing FTL: Rewind for %NAME% into "%TARGET%"
call :say

rem 4. The game's data: ftl.dat as FTL plays it, FTL's own or modded. A mod's images, sound and translations are used;
rem    modded rules (data/'s files) play their own demos. The game checks it has all of FTL's files.
if not defined HYPER goto :nothyper
echo.
echo This FTL's ftl.dat holds the data of FTL: Hyperspace. Mods made for Hyperspace don't play in FTL: Rewind.
if defined MODDED goto :hypermodded
echo FTL's own game data, which your mod manager kept beside it (ftl.dat.vanilla), is taken instead: FTL: Rewind
echo plays FTL as it is. Your modded FTL stays as it is.
goto :hyperdone
:hypermodded
echo It is taken as it is, and the game may fail or play wrong with it. For FTL as it is: take the mods out with
set MSG=your mod manager, or have the store check FTL's files, and run this installer again. %SCHECK%
call :say
:hyperdone
echo.
goto :copy
:nothyper
if not defined MODDED goto :copy
echo.
if exist "%SOURCE%\ftl.dat.vanilla" goto :managed
echo Note: this ftl.dat is not one FTL ships: a mod's, or a damaged file. FTL: Rewind takes it as it is.
goto :modnote
:managed
echo A mod manager has patched FTL's ftl.dat: FTL: Rewind takes it as FTL plays it, the mod's images and sounds too.
:modnote
echo If it lacks some of FTL's own files, the game says so at its main menu. If the mod changes the game's rules,
echo its demos play only where the same rules are, and don't count in the rankings. If you didn't mod FTL, have
set MSG=the store check FTL's files and run this installer again. %SCHECK%
call :say
echo.

rem 5. The copy: the game's program, its DLLs (the sound's and the store's) and that data; FTL: Rewind's dbghelp.dll,
rem    which the game loads from its own folder (from this installer's folder, by its full path: never a dbghelp.dll
rem    from wherever the installer was started); the documents.
:copy
set "BAD="
for %%f in (FTLGame.exe bass.dll bassmix.dll %SDLLS%) do if exist "%SOURCE%\%%f" (set "FROM=%SOURCE%\%%f" & set "TO=%TARGET%\%%f" & call :copyover)
set "FROM=%DATA%"
set "TO=%TARGET%\ftl.dat"
call :copyover
rem FTL's settings (the screen, the sound, your controls: settings.ini, which FTL keeps in its own folder): yours
rem come along on the first install, so the game plays with your key bindings; an update keeps FTL: Rewind's own.
if not exist "%SOURCE%\settings.ini" goto :nosettings
if exist "%TARGET%\settings.ini" goto :nosettings
set "FROM=%SOURCE%\settings.ini"
set "TO=%TARGET%\settings.ini"
call :copyover
:nosettings
set "FROM=%HERE%dbghelp.dll"
set "TO=%TARGET%\dbghelp.dll"
call :copyover
rem (Not in FTL's folder: which FTL it is a copy of, for the game to see when a store changes that one.)
if "%TARGET%"=="%SOURCE%\FTLRewind" goto :infolder
setlocal EnableDelayedExpansion
>"!TARGET!\installed_from.txt" echo(!SOURCE!
endlocal
:infolder
for %%f in (README.md INSTALL.md CHANGELOG.md LICENSE LICENSE-AGPL-3.0 COPYRIGHT.md) do if exist "%HERE%%%f" (set "FROM=%HERE%%%f" & set "TO=%TARGET%\%%f" & call :copyover)
rem (The guide: docs\usage.md lists its pages.)
if not exist "%HERE%docs\" goto :nodocs
mkdir "%TARGET%\docs" >nul 2>&1
for %%p in ("%HERE%docs\*.md") do (set "FROM=%%~p" & set "TO=%TARGET%\docs\%%~nxp" & call :copyover)
:nodocs
if not defined BAD goto :shortcut
echo.
set MSG=Copying failed: "%BAD%"
call :say
echo If FTL: Rewind is running, close it and run the installer again.
exit /b 1

rem 6. A desktop shortcut. One FTL: Rewind on this PC: "FTL Rewind". A second one, for another FTL: each is named by
rem    its store, "FTL Rewind (Steam)", and the first one's plain shortcut gets its store's name too. An update keeps
rem    the shortcut it finds.
:shortcut
set "PROGRAM=%TARGET%\FTLGame.exe"
set "DESKTOP=%SHORTCUT_DIR%"
if not defined DESKTOP call :desktop
set "SHORTCUT="
set "OTHERS=0"
type nul > "%WORK%\others.txt"
if not exist "%DESKTOP%\" goto :done
set "P=%PROGRAM%"
call :u16
set "PROGHEX=%U16%"
for %%l in ("%DESKTOP%\FTL Rewind*.lnk") do (set "LNK=%%~l" & call :existing)
if defined SHORTCUT goto :makelink
if %OTHERS%==0 set "SHORTCUT=%DESKTOP%\FTL Rewind.lnk"
if defined SHORTCUT goto :makelink
for /f "usebackq eol=| tokens=1,2 delims=|" %%a in ("%WORK%\others.txt") do (set "OLNK=%%a" & set "OPROG=%%b" & call :renameplain)
set "SHORTCUT=%DESKTOP%\FTL Rewind (%SNAME%).lnk"
rem (The same store's FTL twice, in two folders: by its version too.)
set "VNAME=%NAME: (beta)=%"
if exist "%SHORTCUT%" set "SHORTCUT=%DESKTOP%\FTL Rewind (%VNAME%).lnk"
:makelink
set "LNKFILE=%SHORTCUT%"
set "LNKTARGET=%PROGRAM%"
set "LNKDIR=%TARGET%"
call :writelnk
if not defined LNKOK set "SHORTCUT="

:done
echo.
echo Done. FTL: Rewind is installed in:
set MSG=  "%TARGET%"
call :say
if not defined SHORTCUT goto :noshortcutmsg
for %%n in ("%SHORTCUT%") do set "SHOWN=%%~nn"
set MSG=Start it with the "%SHOWN%" shortcut on your desktop. Your profiles and demos go to
call :say
goto :uninstall
:noshortcutmsg
echo No desktop shortcut could be made: start FTLGame.exe in that folder. Your profiles and demos go to
:uninstall
echo Documents\My Games\FTL-Rewind. To uninstall, delete the FTLRewind folder above and the shortcut; your
echo profiles and demos stay in Documents\My Games\FTL-Rewind until you delete that folder too.
rem (The folder, shown; not when a script started the installer: timeout refuses input that isn't the keyboard.)
timeout /t 0 >nul 2>&1 || exit /b 0
explorer "%TARGET%"
exit /b 0

:stop
call :say
exit /b 1

rem ---- The pieces ----

rem A line said: MSG, as it is.
:say
setlocal EnableDelayedExpansion
echo(!MSG!
endlocal
exit /b

rem A line added to a work file (%1): CAND, as it is.
:addline
setlocal EnableDelayedExpansion
>>"!WORK!\%~1" echo(!CAND!
endlocal
exit /b

rem A line the player types: ANSWER, without quotes or spaces around it (none when nothing more comes).
:ask
set "ANSWER="
set /p "ANSWER=%~1"
if not defined ANSWER exit /b
set "ANSWER=%ANSWER:"=%"
:asklead
if not defined ANSWER exit /b
if not "%ANSWER:~0,1%"==" " goto :asktrail
set "ANSWER=%ANSWER:~1%"
goto :asklead
:asktrail
if not defined ANSWER exit /b
if not "%ANSWER:~-1%"==" " exit /b
set "ANSWER=%ANSWER:~0,-1%"
goto :asktrail

rem What a folder (LOOKIN) holds: LFOUND with an FTLGame.exe in it; LFOLDER, its full path; LBUILD and LSTORE, which
rem FTL its program is (none for one FTL: Rewind doesn't run).
:look
set "LFOUND="
set "LFOLDER="
set "LBUILD="
set "LSTORE="
if not defined LOOKIN exit /b
set "LOOKIN=%LOOKIN:"=%"
if not defined LOOKIN exit /b
for %%a in ("%LOOKIN%") do set "LFOLDER=%%~fa"
if not defined LFOLDER exit /b
if "%LFOLDER:~-1%"=="\" set "LFOLDER=%LFOLDER:~0,-1%"
if not exist "%LFOLDER%\FTLGame.exe" exit /b
set "LFOUND=1"
set "SHAFILE=%LFOLDER%\FTLGame.exe"
call :sha
call :build
exit /b

rem The found FTL number ITEMNO: as :look leaves it.
:item
set "LFOUND="
for /f "usebackq eol=| tokens=1-4 delims=|" %%a in ("%WORK%\found.txt") do if "%%a"=="%ITEMNO%" (set "LFOUND=1" & set "LFOLDER=%%b" & set "LSTORE=%%c" & set "LBUILD=%%d")
exit /b

rem A place a store may keep FTL (LOOKIN): one FTL found, once.
:place
call :look
if not defined LFOUND exit /b
set "DUP="
for /f "usebackq eol=| delims=" %%s in ("%WORK%\seen.txt") do if /i "%%s"=="%LFOLDER%" set "DUP=1"
if defined DUP exit /b
set "CAND=%LFOLDER%"
call :addline seen.txt
if defined LBUILD goto :placeok
set MSG=(Not a program FTL: Rewind runs: FTLGame.exe in "%LFOLDER%".)
call :say
exit /b
:placeok
set /a USABLE+=1
set "CAND=%USABLE%|%LFOLDER%|%LSTORE%|%LBUILD%"
call :addline found.txt
exit /b

:listline
set "PAD=%LB%                    "
set MSG=  [%LN%] %PAD:~0,20% "%LF%"
call :say
exit /b

rem SHA: the SHA-256 of SHAFILE (lower case), by certutil.
:sha
set "SHA="
for /f "skip=1 delims=" %%h in ('certutil -hashfile "%SHAFILE%" SHA256 2^>nul') do if not defined SHA set "SHA=%%h"
if defined SHA set "SHA=%SHA: =%"
exit /b

rem The program of that SHA in builds.txt (the table this installer shares with Linux's): LBUILD, LSTORE.
:build
set "LBUILD="
set "LSTORE="
if not defined SHA exit /b
for /f "usebackq eol=# tokens=1,2,3*" %%a in ("%HERE%builds.txt") do if /i "%%a"=="%SHA%" if "%%b"=="windows" (set "LSTORE=%%c" & set "LBUILD=%%d")
exit /b

rem SHIPPED: that SHA is game data FTL ships.
:isdata
set "SHIPPED="
if not defined SHA exit /b
for /f "usebackq eol=# tokens=1,2" %%a in ("%HERE%builds.txt") do if /i "%%a"=="%SHA%" if "%%b"=="data" set "SHIPPED=1"
exit /b

rem A store's name (OSTORE: steam, gog, epic): ONAME.
:storename
set "ONAME=%OSTORE%"
if "%OSTORE%"=="steam" set "ONAME=Steam"
if "%OSTORE%"=="gog" set "ONAME=GOG"
if "%OSTORE%"=="epic" set "ONAME=Epic"
exit /b

rem The store's DLLs its FTLGame.exe loads beside the sound's (FTL: Rewind keeps the store from starting), and how the
rem store checks FTL's files: SDLLS, SCHECK.
:storeinfo
set "SDLLS="
set "SCHECK="
if not "%STORE%"=="steam" goto :storegog
set "SDLLS=steam_api.dll steam_wrapper.dll"
set "SCHECK=In Steam: FTL's Properties, Installed Files, Verify integrity of game files."
exit /b
:storegog
if not "%STORE%"=="gog" goto :storeepic
set "SDLLS=Galaxy.dll galaxy_wrapper.dll"
set "SCHECK=In GOG Galaxy: FTL's settings, Manage installation, Verify / Repair."
exit /b
:storeepic
set SCHECK=In the Epic Games Launcher: FTL's "..." menu, Manage, Verify.
exit /b

rem WOK: the folder WDIR is there (made if need be) and can be written. (In brackets: a file that can't be made is
rem cmd's own error, said before the command's 2>nul would hold.)
:writable
set "WOK="
if not exist "%WDIR%\" mkdir "%WDIR%" >nul 2>&1
(type nul > "%WDIR%\install.check") 2>nul || exit /b
del "%WDIR%\install.check" >nul 2>&1
set "WOK=1"
exit /b

rem FROM copied over TO (one only read is written too); BAD: the first that failed.
:copyover
if exist "%TO%" attrib -r -h -s "%TO%" >nul 2>&1
copy /y /b "%FROM%" "%TO%" >nul 2>&1
if errorlevel 1 if not defined BAD set "BAD=%TO%"
exit /b

rem Where the stores keep FTL, into places.txt. (Folders only: :look says what is in one.)
rem Steam: its own folder, and each library Steam lists (libraryfolders.vdf's "path" lines, with \\ for each \).
:findsteam
set "RKEY=HKCU\Software\Valve\Steam"
set "RVAL=SteamPath"
call :steamkey
set "RKEY=HKLM\SOFTWARE\WOW6432Node\Valve\Steam"
set "RVAL=InstallPath"
call :steamkey
set "RKEY=HKLM\SOFTWARE\Valve\Steam"
call :steamkey
exit /b
:steamkey
set "STEAM="
for /f "tokens=2,*" %%a in ('reg query "%RKEY%" /v %RVAL% 2^>nul ^| findstr /i /c:"%RVAL%"') do set "STEAM=%%b"
if not defined STEAM exit /b
set "STEAM=%STEAM:/=\%"
if "%STEAM:~-1%"=="\" set "STEAM=%STEAM:~0,-1%"
set "CAND=%STEAM%\steamapps\common\FTL Faster Than Light"
call :addline places.txt
if not exist "%STEAM%\steamapps\libraryfolders.vdf" exit /b
for /f "usebackq delims=" %%l in (`findstr /c:"\"path\"" "%STEAM%\steamapps\libraryfolders.vdf"`) do (set "LINE=%%l" & set "KEY=path" & call :quoted)
exit /b
rem (A line "<key>" "<value>" of Steam's or Epic's lists: the value, its \\ as \, and the folder FTL has in it.)
:quoted
set "LINE=%LINE:"=|%"
set "LIB="
for /f "tokens=2,4 delims=|" %%a in ("%LINE%") do if /i "%%a"=="%KEY%" set "LIB=%%b"
if not defined LIB exit /b
set "LIB=%LIB:\\=\%"
if "%LIB:~-1%"=="\" set "LIB=%LIB:~0,-1%"
if /i "%KEY%"=="path" set "LIB=%LIB%\steamapps\common\FTL Faster Than Light"
set "CAND=%LIB%"
call :addline places.txt
exit /b

rem GOG: FTL: Advanced Edition, GOG's game 1207659102: where GOG Galaxy or GOG's own installer registered it, and the
rem folders they install to by default.
:findgog
set "RKEY=HKLM\SOFTWARE\WOW6432Node\GOG.com\Games\1207659102"
call :gogkey
set "RKEY=HKLM\SOFTWARE\GOG.com\Games\1207659102"
call :gogkey
if not defined ProgramFiles(x86) goto :gogfiles
set "CAND=%ProgramFiles(x86)%\GOG Galaxy\Games\FTL Advanced Edition"
call :addline places.txt
:gogfiles
if not defined ProgramFiles goto :gogdrive
set "CAND=%ProgramFiles%\GOG Galaxy\Games\FTL Advanced Edition"
call :addline places.txt
:gogdrive
if not defined SystemDrive exit /b
set "CAND=%SystemDrive%\GOG Games\FTL Advanced Edition"
call :addline places.txt
exit /b
:gogkey
set "CAND="
for /f "tokens=2,*" %%a in ('reg query "%RKEY%" /v path 2^>nul ^| findstr /i /r /c:"^ *path "') do set "CAND=%%b"
if defined CAND call :addline places.txt
exit /b

rem Epic: the launcher's manifests (its app "Blowfish", "Faster Than Light"), and the launcher's default folder.
:findepic
if not defined ProgramData goto :epicfiles
set "MANIFESTS=%ProgramData%\Epic\EpicGamesLauncher\Data\Manifests"
if not exist "%MANIFESTS%\" goto :epicfiles
for %%f in ("%MANIFESTS%\*.item") do (set "ITEM=%%~f" & call :epicitem)
:epicfiles
if not defined ProgramFiles exit /b
set "CAND=%ProgramFiles%\Epic Games\FasterThanLight"
call :addline places.txt
exit /b
:epicitem
findstr /l /c:"\"Blowfish\"" /c:"\"Faster Than Light\"" "%ITEM%" >nul 2>&1 || exit /b
for /f "usebackq delims=" %%l in (`findstr /c:"\"InstallLocation\"" "%ITEM%"`) do (set "LINE=%%l" & set "KEY=InstallLocation" & call :quoted)
exit /b

rem The desktop's folder (OneDrive's, where it keeps it): DESKTOP.
:desktop
for /f "tokens=2,*" %%a in ('reg query "HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\Shell Folders" /v Desktop 2^>nul ^| findstr /i /c:"Desktop"') do set "DESKTOP=%%b"
if not defined DESKTOP set "DESKTOP=%USERPROFILE%\Desktop"
exit /b

rem A shortcut on the desktop already (LNK): ours (SHORTCUT, the first one), or another FTL: Rewind's (others.txt).
:existing
call :lnktarget
if defined LTHEX if "%LTHEX%"=="%PROGHEX%" goto :existingours
if not defined LT exit /b
if /i "%LT%"=="%PROGRAM%" goto :existingours
if not exist "%LT%" exit /b
set /a OTHERS+=1
set "CAND=%LNK%|%LT%"
call :addline others.txt
exit /b
:existingours
if not defined SHORTCUT set "SHORTCUT=%LNK%"
exit /b

rem Another's plain "FTL Rewind" (OLNK, its program OPROG) gets its store's name.
:renameplain
for %%n in ("%OLNK%") do if /i not "%%~nxn"=="FTL Rewind.lnk" exit /b
set "SHAFILE=%OPROG%"
call :sha
call :build
if not defined LSTORE exit /b
set "OSTORE=%LSTORE%"
call :storename
set "NAMED=%DESKTOP%\FTL Rewind (%ONAME%).lnk"
if exist "%NAMED%" exit /b
move "%OLNK%" "%NAMED%" >nul 2>&1 || exit /b
set MSG=Your shortcut "FTL Rewind" is named "FTL Rewind (%ONAME%)" now: FTL: Rewind is installed for two FTLs.
call :say
exit /b

rem ---- Shortcuts (.lnk, Microsoft's [MS-SHLLINK]), written and read as hex by certutil ----

rem P as UTF-16 (U16) and in the console's code page (A8), each as hex, without the line's end. (cmd /u writes UTF-16;
rem the child takes P from the environment with its own delayed expansion, so nothing in it is read as a command.)
:u16
set "U16="
cmd /d /v:on /u /c "echo(!P!>"!WORK!\u16.bin""
certutil -f -encodehex "%WORK%\u16.bin" "%WORK%\u16.hex" 12 >nul 2>&1
for /f "usebackq delims=" %%h in ("%WORK%\u16.hex") do set "U16=%%h"
if defined U16 set "U16=%U16:~0,-8%"
exit /b
:a8
set "A8="
cmd /d /v:on /c "echo(!P!>"!WORK!\a8.bin""
certutil -f -encodehex "%WORK%\a8.bin" "%WORK%\a8.hex" 12 >nul 2>&1
for /f "usebackq delims=" %%h in ("%WORK%\a8.hex") do set "A8=%%h"
if defined A8 set "A8=%A8:~0,-4%"
exit /b

rem LNKFILE: a shortcut to LNKTARGET (a path on a drive, X:\...), started in LNKDIR; LNKOK when it is written. Its
rem parts: the header (flags: an item list, a working folder, Unicode), the item list as Windows' simple ones are
rem (This PC; the drive; each folder and then the file by its name in UTF-16), the working folder, the end.
:writelnk
set "LNKOK="
set "P=%LNKDIR%"
call :u16
set "DU=%U16%"
if not defined DU exit /b
set "REST=%LNKTARGET%"
if not "%REST:~1,2%"==":\" exit /b
set "P=%REST:~0,3%"
call :a8
rem (This PC, by its class id; the drive: 0x2F and its name in a field of 22 bytes.)
set "ITEMS=14001f50e04fd020ea3a6910a2d808002b30309d19002f%A8%00000000000000000000000000000000000000"
set "REST=%REST:~3%"
:lnkpart
if not defined REST goto :lnkparts
set "PART="
set "MORE="
for /f "tokens=1* eol=| delims=\" %%a in ("%REST%") do (set "PART=%%a" & set "MORE=%%b")
set "REST=%MORE%"
if not defined PART goto :lnkpart
set "P=%PART%"
call :u16
if not defined U16 exit /b
rem (A folder: 0x35, a file: 0x36, each with its name in UTF-16; no size or date; attributes: directory, archive.)
set "KIND=350000000000000000001000"
if not defined REST set "KIND=360000000000000000002000"
setlocal EnableDelayedExpansion
set "S=!U16!" & call :hexlen & set /a "n=LEN/2+16"
call :le4 !n!
endlocal & set "ITEMS=%ITEMS%%LE:~0,4%%KIND%%U16%0000"
goto :lnkpart
:lnkparts
set "HDR=4c0000000114020000000000c0000000000000469100000020000000000000000000000000000000000000000000000000000000000000000000000001000000000000000000000000000000"
setlocal EnableDelayedExpansion
set "S=!ITEMS!" & call :hexlen & set /a "n=LEN/2+2"
call :le4 !n! & set "IDL=!LE:~0,4!!ITEMS!0000"
set "S=!DU!" & call :hexlen & set /a "ndu=LEN/4"
call :le4 !ndu! & set "SD=!LE:~0,4!!DU!"
>"!WORK!\lnk.hex" echo(!HDR!!IDL!!SD!00000000
certutil -f -decodehex "!WORK!\lnk.hex" "!LNKFILE!" >nul 2>&1
if errorlevel 1 (endlocal & exit /b)
endlocal
set "LNKOK=1"
exit /b

rem LE: a number as 4 bytes' hex, least significant first. LEN: the length of S.
:le4
cmd /c exit /b %1
set "LE=%=ExitCode%"
set "LE=%LE:~6,2%%LE:~4,2%%LE:~2,2%%LE:~0,2%"
exit /b
:hexlen
setlocal EnableDelayedExpansion
set "s=!S!#"
set "len=0"
for %%n in (4096 2048 1024 512 256 128 64 32 16 8 4 2 1) do if not "!s:~%%n,1!"=="" (set /a "len+=%%n" & set "s=!s:~%%n!")
endlocal & set "LEN=%len%"
exit /b

rem The program a shortcut (LNK) starts: LTHEX, its path in UTF-16 as hex (LTANSI: in the code page), and LT, that
rem path as text; none when it can't be read. From its LinkInfo (Windows' own shortcuts, as the 0.69 installer made
rem them), else from an item list as :writelnk makes it.
:lnktarget
set "LT="
set "LTHEX="
set "LTANSI="
certutil -f -encodehex "%LNK%" "%WORK%\l.hex" 12 >nul 2>&1 || exit /b
setlocal EnableDelayedExpansion
set "H="
for /f "usebackq delims=" %%h in ("!WORK!\l.hex") do if not defined H set "H=%%h"
set "U="
set "A="
call :hexat 20 4 & set /a "flags=V"
set /a "at=76, idl=flags & 1, info=flags & 2"
if !idl!==1 (call :hexat 76 2 & set /a "at=78+V")
if !info!==0 goto :lnkitems
set /a "o=at+4" & call :hexat !o! 4 & set /a "hsize=V"
if !hsize! LSS 36 goto :lnkansi
set /a "o=at+28" & call :hexat !o! 4 & set /a "i=(at+V)*2"
call :hexstr 4
goto :lnkdone
:lnkansi
set /a "o=at+16" & call :hexat !o! 4 & set /a "i=(at+V)*2"
call :hexstr 2
set "A=!U!"
set "U="
goto :lnkdone
:lnkitems
set "U="
if !idl!==0 goto :lnkdone
set "R="
set "SEP="
set /a "at=78"
:lnkitem
call :hexat !at! 2 & set /a "n=V"
if !n!==0 goto :lnkitemsdone
set /a "o=at+2" & call :hexat !o! 1
set /a "kind=V, k=V & 0x70, w=V & 4"
rem (This PC: passed; the drive: its name's bytes as UTF-16; a folder or file with a UTF-16 name: that name.)
if !kind!==31 goto :lnknext
if !k!==32 goto :lnkdrive
if not !k!==48 goto :lnkdone
if !w!==0 goto :lnkdone
set /a "i=(at+14)*2" & call :hexstr 4
if not defined U goto :lnkdone
set "R=!R!!SEP!!U!"
set "SEP=5c00"
goto :lnknext
:lnkdrive
set /a "i=(at+3)*2" & call :hexstr 2
:lnkdrivechar
if not defined U goto :lnknext
set "R=!R!!U:~0,2!00"
set "U=!U:~2!"
goto :lnkdrivechar
:lnknext
set "U="
set /a "at+=n"
if !at! LSS 2000 goto :lnkitem
goto :lnkdone
:lnkitemsdone
set "U=!R!"
:lnkdone
endlocal & set "LTHEX=%U%" & set "LTANSI=%A%"
if defined LTHEX goto :lnktext
if not defined LTANSI exit /b
>"%WORK%\lt.hex" echo %LTANSI%0d0a
goto :lnkdecode
:lnktext
>"%WORK%\lt.hex" echo fffe%LTHEX%
:lnkdecode
certutil -f -decodehex "%WORK%\lt.hex" "%WORK%\lt.txt" >nul 2>&1 || exit /b
for /f "usebackq delims=" %%t in (`type "%WORK%\lt.txt"`) do set "LT=%%t"
exit /b
rem V: the number of %2 bytes (1, 2 or 4) at byte %1 of H, least significant first.
:hexat
set /a "x=%1*2"
set "b=!H:~%x%,8!"
set "V=0"
if "%2"=="1" set /a "V=0x!b:~0,2!"
if "%2"=="2" set /a "V=0x!b:~2,2!!b:~0,2!"
if "%2"=="4" set /a "V=0x!b:~6,2!!b:~4,2!!b:~2,2!!b:~0,2!"
exit /b
rem U: the string at hex position i of H up to its end (a zero of %1 hex digits: 4 for UTF-16, 2 for a byte).
:hexstr
set "U="
:hexchar
set "c=!H:~%i%,%1!"
if "!c!"=="" (set "U=" & exit /b)
if "!c!"=="0000" exit /b
if "!c!"=="00" exit /b
set "U=!U!!c!"
set /a "i+=%1"
if !i! LSS 8000 goto :hexchar
set "U="
exit /b
