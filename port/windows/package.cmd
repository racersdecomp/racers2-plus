@echo off
rem Opens the launcher: the game's files, the settings, online play, updates. The game shows it by itself the first time only.
start "" /d "%~dp0." "%~dp0LEGO Racers 2 Plus.exe" /setup %*
