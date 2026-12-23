@echo off
rem Opens the launcher: the game's files, the settings, online play. The game shows it by itself the first time only.
start "" /d "%~dp0." "%~dp0LEGORacers2.exe" /setup %*
