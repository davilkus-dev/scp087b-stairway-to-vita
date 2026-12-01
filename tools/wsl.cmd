@echo off
setlocal DisableDelayedExpansion
for %%I in ("%~dp0..") do set "repo=%%~fI"
set "distro="
for /f "tokens=1,2,* delims=\" %%A in ("%repo%") do (
    if /i "%%A"=="wsl$" set "distro=%%B"
    if /i "%%A"=="wsl.localhost" set "distro=%%B"
    set "linuxPath=/%%C"
)
if defined distro goto runInDistro
wsl.exe --cd "%repo%" --exec bash "./%vita_action%.sh" %*
exit /b %errorlevel%

:runInDistro
wsl.exe --distribution "%distro%" --cd "%linuxPath:\=/%" --exec bash "./%vita_action%.sh" %*
exit /b %errorlevel%
