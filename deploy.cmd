@echo off
setlocal DisableDelayedExpansion
set "vita_action=deploy"
"%~dp0tools\wsl.cmd" %*
