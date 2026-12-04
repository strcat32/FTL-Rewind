@echo off
rem FTL: Rewind installer for Steam's FTL (1.6.14 or 1.6.22, or 1.6.9 as Hyperspace's downgrade leaves it). Finds FTL
rem in your Steam libraries (or asks), and sets FTL: Rewind up in FTLRewind in your FTL folder. Run it again to update.
rem     Usage: install_steam.cmd ["<FTL folder>"]
call "%~dp0install-common.cmd" steam %1
