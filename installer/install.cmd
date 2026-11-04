@echo off
setlocal EnableExtensions EnableDelayedExpansion
rem ============================================================================================================
rem  FTL: Rewind installer (Windows). Plain batch, no PowerShell. Run it from the unpacked zip.
rem
rem  Installs FTL: Rewind into its own folder, FTLRewind in your FTL folder:
rem    - copies the game's own files there (your FTL folder is only read, never changed),
rem    - runs that copy as it is if FTL: Rewind has a build for it (FTL 1.6.9, and Steam's 1.6.14 and 1.6.22: rewind\
rem      and rewind\<version>\ in the package), or else downgrades it to FTL 1.6.9 (a patch from the Hyperspace team's
rem      FTL-Version-Rollback, applied with the package's own bps-patch.exe),
rem    - installs FTL: Rewind: FTLRewind.dll and its loader (dbghelp.dll). The game data stays FTL's own.
rem  Hyperspace or Multiverse in your FTL folder, and your saves, stay as they are. FTL: Rewind keeps its profiles
rem  and demos in Documents\My Games\FTL-Rewind; it offers to import your progress on its first start.
rem
rem  Updating: run the installer of a newer version. It finds the installation (through its desktop shortcut, or in
rem  FTL's FTLRewind folder) and updates it in place, on the FTL it runs. Replacing a newer version with an older one
rem  needs /force.
rem
rem  Options:  /ftl "<FTL folder>"   /target "<install folder>"
rem            /noshortcut   /force   /yes (no questions or pauses, for scripts: a desktop shortcut, no Start menu)
rem ============================================================================================================

rem Some systems have a broken PATH; the Windows tools used here live in these folders.
set "PATH=%SystemRoot%\System32;%SystemRoot%;%SystemRoot%\System32\Wbem;%PATH%"
rem UTF-8, so paths with non-English letters are handled correctly.
chcp 65001 >nul
title FTL: Rewind installer

set "PKG=%~dp0"
set "PKG=!PKG:~0,-1!"
set "VERSION=dev"
if exist "!PKG!\VERSION" set /p VERSION=<"!PKG!\VERSION"
rem The build (the repository's commit): development builds share a version.
set "BUILD="
if exist "!PKG!\BUILD" set /p BUILD=<"!PKG!\BUILD"
set "BUILDNOTE="
if defined BUILD set "BUILDNOTE= (build !BUILD!)"

rem FTL 1.6.9 as produced by the community downgraders (with and without debug information).
set "EXE_169_A=32f1459c22d5f268d323c5cc6ede0a8a704bc13b3a20d0c08b6da097a29c2daf"
set "EXE_169_B=76df0aeddada8be9cabefd917964c9603c1bb5d4c08943362a463050996a746a"
rem FTL builds FTL: Rewind also runs as they are (Steam's), with the FTLRewind.dll in rewind\<version>\.
set "EXE_1614=216ab7ec04af5c9c5d09c9c449d409a4cf0501e6c09c8cf252f650d5674d634c"
set "EXE_1622=b5ffd757f939352308416614f2da033d8589a10771e17ac46109cd5f2c83e385"
rem Unmodded ftl.dat files we have tested (others still work; they only get a note): 1.6.9 to 1.6.14's, and 1.6.22's
rem (the same game data, with text fixes: credits and translations).
set "VANILLA_DATA=d7c4744f91f96303c0342b30c2dcb63843050e0f489426200c683d02fb8abc7d 5a4c570d5d21c2cdb5919c8ffb0b067aac188d2ebe330a07f1ff824e267061cc"
rem FTLGame.exe SHA-1 -> downgrade patch, as listed in FTL-Version-Rollback's rollback.bat.
set PATCHES="e32fcd46ac655e43befae8e5515d4bf7ce5c3c6a=Steam-1.6.12.bps" "66562b0cc44e843f6245e25fec33cc56ffe41736=Steam-1.6.13.bps" "c58e5283b2c1996fa36158265423f8c94f3a8954=Steam-1.6.14.bps" "aadfbb3d2597ed5b1b2bd01d19569334842210da=Steam-1.6.22.bps" "609ef1bd507097e2b41bd57b9e81e7f2061aadc2=GOG-1.6.12.bps" "73fd4bf0da14a3f43fe575015f69b896865dd49f=GOG-1.6.13.bps" "0db27c60ae7986cbeb19ffda3eee6470daf984db=GOG-1.6.13b.bps" "7b8c4d0657e16edc98b9978bd9a9f851a613573a=Epic-1.6.12.bps" "16c2d7936e9bb5c40672ad7593b5285860b2a5db=EA-1.6.12.bps" "b4eae8d8690c8bc7b80def6e8224fb17d34a5083=Humble-1.6.12.bps"
set "ROLLBACK_URL=https://raw.githubusercontent.com/FTL-Hyperspace/FTL-Version-Rollback/main/patch"

:parse_args
if "%~1"=="" goto :args_done
if /i "%~1"=="/yes" (set "AUTO=1" & shift & goto :parse_args)
if /i "%~1"=="/noshortcut" (set "NOSHORTCUT=1" & shift & goto :parse_args)
if /i "%~1"=="/force" (set "FORCE=1" & shift & goto :parse_args)
if /i "%~1"=="/ftl" (set "FTL=%~2" & shift & shift & goto :parse_args)
if /i "%~1"=="/target" (set "TARGET=%~2" & shift & shift & goto :parse_args)
echo Unknown option: %~1
goto :fail
:args_done

rem Double-clicking install.cmd inside the zip makes Explorer extract only this one file.
if not exist "!PKG!\rewind\FTLRewind.dll" goto :run_from_zip
if not exist "!PKG!\rewind\bps-patch.exe" goto :run_from_zip

echo.
echo  FTL: Rewind !VERSION! installer!BUILDNOTE!
echo  ===============================
echo.

rem ------------------------------------------------------------ where to install, or which installation to update ---
if defined FTL (
    call :normalize_ftl || goto :fail
    if not defined TARGET set "TARGET=!FTL!\FTLRewind"
)
rem An existing installation, wherever it is: the desktop shortcut leads to it.
if not defined TARGET call :find_shortcut_install
if not defined TARGET (
    call :find_ftl || goto :fail
    set "TARGET=!FTL!\FTLRewind"
)
set "TARGET=!TARGET:"=!"
for %%D in ("!TARGET!") do set "TARGET=%%~fD"
if "!TARGET:~-1!"=="\" set "TARGET=!TARGET:~0,-1!"

set "UPDATE="
set "REPAIR="
set "OLDVERSION="
set "OLDFTL="
set "OLDLNK="
set "OLDMENU="
if exist "!TARGET!\ftl-rewind-install.txt" (
    set "UPDATE=1"
    for /f "usebackq tokens=1,* delims==" %%A in ("!TARGET!\ftl-rewind-install.txt") do (
        if /i "%%A"=="version" set "OLDVERSION=%%B"
        if /i "%%A"=="ftl" set "OLDFTL=%%B"
        if /i "%%A"=="shortcut" set "OLDLNK=%%B"
        if /i "%%A"=="startmenu" set "OLDMENU=%%B"
    )
)

rem The game files come from your FTL: needed for a new installation, or to repair a damaged one.
set "NEEDGAME="
if not exist "!TARGET!\FTLGame.exe" set "NEEDGAME=1"
if not exist "!TARGET!\ftl.dat" set "NEEDGAME=1"
if defined NEEDGAME if not defined FTL (
    if defined OLDFTL if exist "!OLDFTL!\FTLGame.exe" (
        set "FTL=!OLDFTL!"
        call :normalize_ftl || goto :fail
    )
    if not defined FTL call :find_ftl || goto :fail
)
if defined FTL if /i "!TARGET!"=="!FTL!" (
    echo ERROR: FTL: Rewind must go into its own folder, not into the FTL folder itself.
    goto :fail
)

if not defined UPDATE (
    echo  Your FTL:    !FTL!
    echo               ^(only read - nothing in it is changed^)
    call :describe_ftl
    echo  Installing:  !TARGET!
    echo  Profiles and demos: Documents\My Games\FTL-Rewind
    goto :plan_done
)
if not defined OLDVERSION set "OLDVERSION=unknown"
call :version_code "!OLDVERSION!" OLDCODE
call :version_code "!VERSION!" NEWCODE
if !OLDCODE! GTR !NEWCODE! (
    if not defined FORCE (
        echo  FTL: Rewind !OLDVERSION! is installed in:
        echo    !TARGET!
        echo  That is newer than this package ^(!VERSION!^), so nothing was changed.
        echo  To install !VERSION! anyway, run:  install.cmd /force
        goto :fail
    )
    echo  Replacing FTL: Rewind !OLDVERSION! with the older version !VERSION! ^(/force^).
) else if "!OLDVERSION!"=="!VERSION!" (
    rem Same version: a different FTLRewind.dll means a newer development build.
    call :rewind_for "!TARGET!\FTLGame.exe" NEWDIR
    if not defined NEWDIR set "NEWDIR=!PKG!\rewind"
    call :hash "!NEWDIR!\FTLRewind.dll" SHA256 NEWDLL
    set "OLDDLL="
    if exist "!TARGET!\FTLRewind.dll" call :hash "!TARGET!\FTLRewind.dll" SHA256 OLDDLL
    if /i "!OLDDLL!"=="!NEWDLL!" (
        set "REPAIR=1"
        echo  FTL: Rewind !VERSION! is already installed - installing it again ^(repair^).
    ) else (
        echo  Updating FTL: Rewind !VERSION! to a new build.
    )
) else (
    echo  Updating FTL: Rewind !OLDVERSION! to !VERSION!.
)
echo  Folder:      !TARGET!
echo               Your profiles, demos and settings are kept ^(Documents\My Games\FTL-Rewind^).
:plan_done
echo.
if not defined AUTO (
    choice /c YN /n /m "  Install now? [Y/N] "
    if errorlevel 2 goto :cancelled
    echo.
)

rem --------------------------------------------------------------------------------- the install folder ---
if not exist "!TARGET!" mkdir "!TARGET!" 2>nul
(echo ok> "!TARGET!\.write-test") 2>nul
if not exist "!TARGET!\.write-test" (
    echo ERROR: Windows does not allow writing to "!TARGET!".
    echo   Right-click install.cmd and choose "Run as administrator",
    echo   or install somewhere else:  install.cmd /target "D:\Games\FTL Rewind"
    goto :fail
)
del "!TARGET!\.write-test" 2>nul
if not defined UPDATE (
    dir /b /a "!TARGET!" 2>nul | findstr /v /i /x "install.cmd README.md INSTALL.md LICENSE COPYRIGHT.md VERSION BUILD SOURCE.txt rewind" >nul
    if not errorlevel 1 (
        echo ERROR: "!TARGET!" already contains other files and is not an FTL: Rewind installation.
        echo   Empty it, or choose another folder with /target.
        goto :fail
    )
)
rem The files of a running game can't be replaced.
set "TRIES=0"
:check_running
call :is_locked "!TARGET!\FTLGame.exe" || goto :not_running
echo  FTL: Rewind is running. Close the game first.
set /a "TRIES+=1"
if defined AUTO goto :fail
if !TRIES! GTR 20 goto :fail
set /p "_ENTER=Close it, then press Enter to continue."
goto :check_running
:not_running
set "WORK=%TEMP%\ftl-rewind-install-%RANDOM%%RANDOM%"
mkdir "%WORK%" 2>nul

rem ------------------------------------------------------------------------------------ game files (read-only) ---
if not defined NEEDGAME (
    echo  [1/3] Game files are already there
    goto :game_files_done
)
echo  [1/3] Copying the game files
copy /y "!FTL!\FTLGame.exe" "!TARGET!\FTLGame.exe" >nul || goto :copy_failed
rem A mod manager (ftlman) keeps an untouched copy of the game data when it patches mods in; prefer that.
set "DATA=!FTL!\ftl.dat"
if exist "!FTL!\ftl.dat.vanilla" set "DATA=!FTL!\ftl.dat.vanilla"
copy /y "!DATA!" "!TARGET!\ftl.dat" >nul || goto :copy_failed
rem A stale backup would be taken as the base game data.
if exist "!TARGET!\ftl.dat.vanilla" del "!TARGET!\ftl.dat.vanilla"
for %%F in ("!FTL!\*.dll") do (
    if /i not "%%~nxF"=="Hyperspace.dll" if /i not "%%~nxF"=="xinput1_4.dll" if /i not "%%~nxF"=="dbghelp.dll" if /i not "%%~nxF"=="lua-5.3.dll" if /i not "%%~nxF"=="FTLRewind.dll" (
        copy /y "%%~fF" "!TARGET!\" >nul
    )
)
if exist "!FTL!\licenses" xcopy "!FTL!\licenses" "!TARGET!\licenses\" /e /i /y /q >nul
call :hash "!TARGET!\ftl.dat" SHA256 DATAHASH
set "KNOWNDATA="
for %%H in (!VANILLA_DATA!) do if /i "%%H"=="!DATAHASH!" set "KNOWNDATA=1"
if not defined KNOWNDATA (
    echo        Note: your ftl.dat is not a version we have tested. If FTL was modded with Slipstream
    echo        before, use "Verify integrity of game files" in Steam and run this installer again.
)
:game_files_done

rem ---------------------------------------------------------------------------------- FTL as it is, or downgraded ---
rem (FTL: Rewind's build for this FTL, when the package has one: then the copy runs as it is.)
call :rewind_for "!TARGET!\FTLGame.exe" REWINDDIR
if defined REWINDDIR goto :ftl_as_it_is
call :hash "!TARGET!\FTLGame.exe" SHA1 EXESHA1
set "PATCH="
for %%P in (%PATCHES%) do (
    for /f "tokens=1,2 delims==" %%A in ("%%~P") do if /i "%%A"=="!EXESHA1!" set "PATCH=%%B"
)
if not defined PATCH (
    echo ERROR: This FTL version is not known to the downgrader ^(FTLGame.exe SHA-1 !EXESHA1!^).
    echo   Downgrade "!TARGET!\FTLGame.exe" with FTL-Version-Rollback ^(see INSTALL.md^), then run this again.
    goto :fail
)
echo  [2/3] Downgrading the copy to FTL 1.6.9 ^(!PATCH!^)
curl -fsSL --retry 2 -o "%WORK%\!PATCH!" "%ROLLBACK_URL%/!PATCH!" || goto :download_failed
rem (The game as it came, kept: a later FTL: Rewind may run it as it is.)
if not exist "!TARGET!\FTLGame_orig.exe" copy /y "!TARGET!\FTLGame.exe" "!TARGET!\FTLGame_orig.exe" >nul
rem (bps-patch.exe replaces the file only once the patch has fitted, checksums and all.)
"!PKG!\rewind\bps-patch.exe" "!TARGET!\FTLGame.exe" "%WORK%\!PATCH!" >nul 2>"%WORK%\bps.log"
if errorlevel 1 (
    type "%WORK%\bps.log"
    echo ERROR: The downgrade patch could not be applied. Your FTL folder was not changed.
    goto :fail
)
call :rewind_for "!TARGET!\FTLGame.exe" REWINDDIR
if not defined REWINDDIR (
    echo        Note: the patched FTLGame.exe is not a 1.6.9 build we have tested.
    set "REWINDDIR=!PKG!\rewind"
    set "FTLVERSION=1.6.9"
)
goto :downgrade_done
:ftl_as_it_is
if "!FTLVERSION!"=="1.6.9" (echo  [2/3] The copy is already FTL 1.6.9 - no downgrade needed) else (echo  [2/3] The copy is FTL !FTLVERSION! - FTL: Rewind runs it as it is)
:downgrade_done

rem ------------------------------------------------------------------------------------------ FTL: Rewind ---
echo  [3/3] Installing FTL: Rewind
copy /y "!REWINDDIR!\FTLRewind.dll" "!TARGET!\" >nul || goto :copy_failed
rem FTL: Rewind's loader: dbghelp.dll loads FTLRewind.dll with the game, before FTL's own start-up code (its memory is
rem then all in Rewind's arena).
copy /y "!PKG!\rewind\dbghelp.dll" "!TARGET!\" >nul || goto :copy_failed
rem What FTL: Rewind reads as it starts, for its keyframes (instant seeking): without it, it runs without them.
rem (It is the build's own: a map of FTL's memory for that FTL.)
if exist "!TARGET!\rewind_memory.txt" del "!TARGET!\rewind_memory.txt"
if exist "!REWINDDIR!\rewind_memory.txt" copy /y "!REWINDDIR!\rewind_memory.txt" "!TARGET!\" >nul
for %%F in (README.md INSTALL.md LICENSE COPYRIGHT.md SOURCE.txt) do if exist "!PKG!\%%F" copy /y "!PKG!\%%F" "!TARGET!\" >nul

rem ---------------------------------------------------------------------------------- shortcuts + marker ---
rem A new installation asks for a desktop shortcut and a Start menu entry. An update refreshes the ones it made before,
rem if they still exist; a shortcut you deleted stays deleted.
set "LNK="
set "MENULNK="
if defined UPDATE (
    if defined OLDLNK if exist "!OLDLNK!" call :make_shortcut "!OLDLNK!" LNK
    if defined OLDMENU if exist "!OLDMENU!" call :make_shortcut "!OLDMENU!" MENULNK
    goto :shortcut_done
)
if defined NOSHORTCUT goto :shortcut_done
set "WANTDESK=1"
set "WANTMENU="
if not defined AUTO (
    echo.
    choice /c YN /n /m "  Add a desktop shortcut? [Y/N] "
    if errorlevel 2 set "WANTDESK="
    choice /c YN /n /m "  Add a Start menu entry? [Y/N] "
    if not errorlevel 2 set "WANTMENU=1"
)
if defined WANTDESK call :make_shortcut "DESKTOP" LNK
if defined WANTMENU call :make_shortcut "STARTMENU" MENULNK
:shortcut_done

if not defined FTL set "FTL=!OLDFTL!"
> "!TARGET!\ftl-rewind-install.txt" (
    echo version=!VERSION!
    echo build=!BUILD!
    echo ftl=!FTL!
    echo ftlversion=!FTLVERSION!
    echo installed=%DATE% %TIME%
    echo shortcut=!LNK!
    echo startmenu=!MENULNK!
)
rd /s /q "%WORK%" 2>nul

echo.
if defined REPAIR (
    echo  Done. FTL: Rewind !VERSION! is repaired in:
) else if defined UPDATE (
    echo  Done. FTL: Rewind is updated to !VERSION! in:
) else (
    echo  Done. FTL: Rewind !VERSION! is installed in:
)
echo    !TARGET!
if defined LNK (echo  Start it with the "FTL Rewind" shortcut on your desktop.) else if defined MENULNK (echo  Start it from the Start menu: "FTL Rewind".) else (echo  Start it with FTLGame.exe in that folder.)
echo  Your normal FTL is unchanged and keeps its own saves. On its first start, FTL: Rewind offers to import them.
echo  To uninstall: delete that folder and the shortcuts. Your profiles and demos stay in
echo  Documents\My Games\FTL-Rewind until you delete it.
if defined AUTO exit /b 0
echo.
set /p "_ENTER=Press Enter to close this window."
exit /b 0

:cancelled
echo.
echo  Nothing was installed.
if defined AUTO exit /b 1
set /p "_ENTER=Press Enter to close this window."
exit /b 1

rem ======================================================================================= run from the zip ===
:run_from_zip
rem Explorer extracted just this file to %TEMP%\Temp<N>_<zip name>\...; find the zip and unpack all of it.
set "ZIPNAME="
set "REST=!PKG!"
:zip_segment
for /f "tokens=1,* delims=\" %%A in ("!REST!") do (
    set "SEGMENT=%%A"
    set "REST=%%B"
    if /i "!SEGMENT:~-4!"==".zip" for /f "tokens=1,* delims=_" %%X in ("!SEGMENT!") do set "ZIPNAME=%%Y"
)
if defined REST goto :zip_segment
if not defined ZIPNAME goto :zip_not_found

set "DOWNLOADS="
for /f "tokens=2,*" %%A in ('reg query "HKCU\Software\Microsoft\Windows\CurrentVersion\Explorer\User Shell Folders" /v "{374DE290-123F-4565-9164-39C4925E467B}" 2^>nul ^| findstr /i "REG_"') do call set "DOWNLOADS=%%B"
set "ZIPPATH="
for %%D in ("!DOWNLOADS!" "%USERPROFILE%\Downloads" "%USERPROFILE%\Desktop" "%USERPROFILE%\OneDrive\Desktop" "%USERPROFILE%\Documents") do (
    if not defined ZIPPATH if not "%%~D"=="" if exist "%%~D\!ZIPNAME!" set "ZIPPATH=%%~D\!ZIPNAME!"
)
if not defined ZIPPATH goto :zip_not_found
set "UNPACK=%TEMP%\ftl-rewind-setup-%RANDOM%%RANDOM%"
mkdir "!UNPACK!" 2>nul
echo.
echo  Unpacking !ZIPPATH! ...
tar -xf "!ZIPPATH!" -C "!UNPACK!" 2>nul
if not exist "!UNPACK!\FTLRewind\install.cmd" goto :zip_not_found
call "!UNPACK!\FTLRewind\install.cmd" %*
set "RESULT=!ERRORLEVEL!"
rd /s /q "!UNPACK!" 2>nul
exit /b !RESULT!

:zip_not_found
echo  install.cmd was started without the rest of the package.
echo  Please extract the zip first ^(right-click it, "Extract All..."^), then run install.cmd from there.
goto :fail

rem ============================================================================================ subroutines ===

:hash  file algorithm outvar  -- hex digest in lower case (second line of certutil's output on every locale)
set "%~3="
for /f "skip=1 delims=" %%H in ('certutil -hashfile "%~1" %~2 2^>nul') do if not defined %~3 set "%~3=%%H"
if defined %~3 set "%~3=!%~3: =!"
exit /b 0

:version_code  version outvar  -- "1.2.3" -> 10020031; a pre-release ("1.2.3-dev") sorts just before it
set "_VC=%~1"
set "_M=0" & set "_N=0" & set "_P=0"
for /f "tokens=1-3 delims=.-+ " %%A in ("!_VC!") do (set "_M=%%A" & set "_N=%%B" & set "_P=%%C")
for %%X in (_M _N _P) do (
    if not defined %%X set "%%X=0"
    for /f "delims=0123456789" %%Y in ("!%%X!") do set "%%X=0"
)
set "_R=1"
if not "!_VC:-=!"=="!_VC!" set "_R=0"
set /a "%~2=((_M*1000+_N)*1000+_P)*10+_R"
exit /b 0

:rewind_for  exe outvar  -- the package's folder with FTL: Rewind for this FTLGame.exe (empty: none, downgrade it);
rem also sets FTLVERSION
set "%~2="
set "FTLVERSION="
if not exist "%~1" exit /b 0
call :hash "%~1" SHA256 _RH
if /i "!_RH!"=="!EXE_169_A!" set "FTLVERSION=1.6.9"
if /i "!_RH!"=="!EXE_169_B!" set "FTLVERSION=1.6.9"
if /i "!_RH!"=="!EXE_1614!" set "FTLVERSION=1.6.14"
if /i "!_RH!"=="!EXE_1622!" set "FTLVERSION=1.6.22"
if "!FTLVERSION!"=="1.6.9" (set "%~2=!PKG!\rewind" & exit /b 0)
if defined FTLVERSION if exist "!PKG!\rewind\!FTLVERSION!\FTLRewind.dll" (set "%~2=!PKG!\rewind\!FTLVERSION!" & exit /b 0)
set "FTLVERSION="
exit /b 0

:describe_ftl  -- what the found FTL is: its version, and whether it is modded (said, and left as it is)
call :hash "!FTL!\FTLGame.exe" SHA256 _FH
call :rewind_for "!FTL!\FTLGame.exe" _FD
if /i "!_FH!"=="!EXE_169_A!" (echo               FTL 1.6.9 ^(downgraded^)) else if /i "!_FH!"=="!EXE_169_B!" (echo               FTL 1.6.9 ^(downgraded^)) else if defined _FD (echo               FTL !FTLVERSION! ^(FTL: Rewind runs it as it is^)) else (
    call :hash "!FTL!\FTLGame.exe" SHA1 _FS
    set "_FV="
    for %%P in (%PATCHES%) do for /f "tokens=1,2 delims==" %%A in ("%%~P") do if /i "%%A"=="!_FS!" set "_FV=%%~nB"
    if defined _FV (echo               !_FV! ^(the copy is downgraded to 1.6.9^)) else (echo               an FTL version we don't know ^(SHA-1 !_FS!^))
)
if exist "!FTL!\Hyperspace.dll" echo               Hyperspace is installed there ^(maybe Multiverse^): it stays as it is, beside FTL: Rewind.
if exist "!FTL!\ftl.dat.vanilla" echo               Its game data is modded ^(ftlman^): FTL: Rewind starts from the untouched copy ftlman keeps.
exit /b 0

:make_shortcut  where outvar  -- DESKTOP, STARTMENU, or the path of an existing shortcut to refresh
set "VBS=%WORK%\shortcut-%RANDOM%.vbs"
> "!VBS!" echo Set shell = CreateObject("WScript.Shell")
if /i "%~1"=="DESKTOP" (
    >>"!VBS!" echo Set link = shell.CreateShortcut(shell.SpecialFolders("Desktop"^) ^& "\FTL Rewind.lnk"^)
) else if /i "%~1"=="STARTMENU" (
    >>"!VBS!" echo Set link = shell.CreateShortcut(shell.SpecialFolders("Programs"^) ^& "\FTL Rewind.lnk"^)
) else (
    >>"!VBS!" echo Set link = shell.CreateShortcut("%~1"^)
)
>>"!VBS!" echo link.TargetPath = "!TARGET!\FTLGame.exe"
>>"!VBS!" echo link.WorkingDirectory = "!TARGET!"
>>"!VBS!" echo link.Description = "FTL: Rewind"
>>"!VBS!" echo link.Save
>>"!VBS!" echo WScript.Echo link.FullName
set "%~2="
for /f "delims=" %%L in ('cscript //nologo "!VBS!" 2^>nul') do set "%~2=%%L"
del "!VBS!" 2>nul
exit /b 0

:is_locked  file  -- succeeds when the file exists and another program holds it open (a running game)
if not exist "%~1" exit /b 1
rem A read-only file can't be opened for writing either; that is not a running game.
for %%F in ("%~1") do set "_ATTR=%%~aF"
if /i "!_ATTR:~1,1!"=="r" exit /b 1
rem Opening it for appending (and writing nothing) fails while the game runs.
(>>"%~1" (call )) 2>nul && exit /b 1
exit /b 0

:find_shortcut_install  -- sets TARGET when the "FTL Rewind" desktop shortcut leads to an installation
set "VBS=%TEMP%\ftl-rewind-find-%RANDOM%%RANDOM%.vbs"
> "!VBS!" echo Set shell = CreateObject("WScript.Shell")
>>"!VBS!" echo lnk = shell.SpecialFolders("Desktop"^) ^& "\FTL Rewind.lnk"
>>"!VBS!" echo If CreateObject("Scripting.FileSystemObject"^).FileExists(lnk^) Then WScript.Echo shell.CreateShortcut(lnk^).TargetPath
set "LNKEXE="
for /f "delims=" %%L in ('cscript //nologo "!VBS!" 2^>nul') do set "LNKEXE=%%L"
del "!VBS!" 2>nul
if not defined LNKEXE exit /b 0
for %%F in ("!LNKEXE!") do set "LNKDIR=%%~dpF"
if exist "!LNKDIR!ftl-rewind-install.txt" set "TARGET=!LNKDIR!"
exit /b 0

:find_ftl  -- sets FTL: the folder around the package, an installed Steam/GOG/Epic copy, or asks
rem The package may sit inside the FTL folder (FTL\FTLRewind\install.cmd) or right next to FTLGame.exe.
if exist "!PKG!\..\FTLGame.exe" for %%D in ("!PKG!\..") do set "FTL=%%~fD"
if not defined FTL if exist "!PKG!\FTLGame.exe" set "FTL=!PKG!"
if not defined FTL call :find_installed_ftl
if not defined FTL (
    if defined AUTO (
        echo ERROR: FTL was not found. Pass its folder with /ftl "C:\...\FTL Faster Than Light".
        exit /b 1
    )
    echo  FTL was not found automatically.
    set /p "FTL=Paste your FTL folder (the one with FTLGame.exe) and press Enter: "
)
goto :normalize_ftl

:normalize_ftl  -- cleans up FTL (quotes, trailing backslash, FTLGame.exe given instead of its folder)
if defined FTL set "FTL=!FTL:"=!"
if not defined FTL (
    echo ERROR: No FTL folder was given.
    exit /b 1
)
if exist "!FTL!" if not exist "!FTL!\*" for %%D in ("!FTL!") do set "FTL=%%~dpD"
for %%D in ("!FTL!") do set "FTL=%%~fD"
if "!FTL:~-1!"=="\" set "FTL=!FTL:~0,-1!"
if not exist "!FTL!\FTLGame.exe" (
    echo ERROR: There is no FTLGame.exe in "!FTL!".
    exit /b 1
)
exit /b 0

:find_installed_ftl
rem Steam records itself per user (HKCU) and machine-wide (HKLM); either may be missing.
for /f "tokens=2,*" %%A in ('reg query "HKCU\Software\Valve\Steam" /v SteamPath 2^>nul ^| findstr /i "REG_SZ"') do call :check_steam_root "%%B"
for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\WOW6432Node\Valve\Steam" /v InstallPath 2^>nul ^| findstr /i "REG_SZ"') do call :check_steam_root "%%B"
for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\Valve\Steam" /v InstallPath 2^>nul ^| findstr /i "REG_SZ"') do call :check_steam_root "%%B"
call :check_steam_root "%ProgramFiles(x86)%\Steam"
rem GOG: every installed game has a "path" value.
for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\WOW6432Node\GOG.com\Games" /s /v path 2^>nul ^| findstr /i "REG_SZ"') do call :check_ftl_dir "%%B"
rem Epic Games: one manifest per installed game, with an "InstallLocation".
for %%M in ("%ProgramData%\Epic\EpicGamesLauncher\Data\Manifests\*.item") do (
    for /f "usebackq tokens=1,* delims=:" %%A in (`findstr /i /c:"InstallLocation" "%%~fM"`) do (
        set "EPIC=%%B"
        call :check_epic_location
    )
)
exit /b 0

:check_steam_root  steam-folder
if defined FTL exit /b 0
set "STEAMROOT=%~1"
set "STEAMROOT=!STEAMROOT:/=\!"
call :check_ftl_dir "!STEAMROOT!\steamapps\common\FTL Faster Than Light"
if not exist "!STEAMROOT!\steamapps\libraryfolders.vdf" exit /b 0
for /f "usebackq tokens=1,*" %%A in (`findstr /i /c:"path" "!STEAMROOT!\steamapps\libraryfolders.vdf"`) do (
    if /i "%%~A"=="path" (
        set "LIBRARY=%%~B"
        set "LIBRARY=!LIBRARY:\\=\!"
        call :check_ftl_dir "!LIBRARY!\steamapps\common\FTL Faster Than Light"
    )
)
exit /b 0

:check_epic_location
if defined FTL exit /b 0
set "EPIC=!EPIC:"=!"
set "EPIC=!EPIC:,=!"
for /f "tokens=* delims= " %%X in ("!EPIC!") do set "EPIC=%%X"
set "EPIC=!EPIC:\\=\!"
call :check_ftl_dir "!EPIC!"
exit /b 0

:check_ftl_dir  folder
if defined FTL exit /b 0
if exist "%~1\FTLGame.exe" set "FTL=%~1"
exit /b 0

:copy_failed
echo ERROR: Copying files failed. Is FTL: Rewind still running? Close it and try again.
goto :fail

:download_failed
echo ERROR: A download failed. Check your internet connection and try again.
goto :fail

:fail
if defined WORK rd /s /q "%WORK%" 2>nul
echo.
echo  Installation stopped. Your FTL folder was not changed.
if defined AUTO exit /b 1
echo.
set /p "_ENTER=Press Enter to close this window."
exit /b 1
