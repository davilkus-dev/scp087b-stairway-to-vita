@echo off
setlocal DisableDelayedExpansion
set "vita_action=build"
"%~dp0tools\wsl.cmd" %*
