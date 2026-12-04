@echo off
rem FTL: Rewind installer for GOG's FTL (FTL: Advanced Edition, 1.6.13). Finds FTL where GOG Galaxy or GOG's installer
rem put it (or asks), and sets FTL: Rewind up in FTLRewind in your FTL folder. Run it again to update.
rem     Usage: install_gog.cmd ["<FTL folder>"]
call "%~dp0install-common.cmd" gog %1
