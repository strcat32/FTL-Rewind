@echo off
rem FTL: Rewind installer for the Epic Games Store's FTL (1.6.12). Finds FTL where the Epic Games Launcher put it (or
rem asks), and sets FTL: Rewind up in FTLRewind in your FTL folder. Run it again to update.
rem     Usage: install_epic.cmd ["<FTL folder>"]
call "%~dp0install-common.cmd" epic %1
