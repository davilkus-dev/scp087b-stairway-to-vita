# Agent instructions — Vita game project

- Target PS Vita (ARMv7-A) using the installed VitaSDK, WSL2 Ubuntu, CMake/Ninja, C++17. Do not download another SDK or replace its global packages without asking.
- Existing entry point is an adapted VitaSDK Hello World. Replace it with the game code as needed. Keep source files explicit in CMakeLists.txt, and resources under assets/ (packaged as app0:/assets/).
- Build with `./build.sh`; keep the unstripped ELF for crash analysis. Do not pretend a cross-build succeeded unless the command exits successfully. Use `unzip -l build/vita/game.vpk` to verify the package.
- Deploy with `./deploy.sh` only when the user has closed the game and enabled VitaShell USB mode. Do not auto-deploy just because a build completes unless the user requests deployment. Never bypass the title ownership check or write outside the game's app folder / designated transaction and VPK locations. Never delete system partitions or other apps.
- Keep Title ID and GAME_OWNER stable for updates. New projects must get their own ID and owner UUID. Update packaging metadata with a VPK installation, not raw cached metadata changes.
- Default is safe user-mode homebrew. Do not use kernel modules, unsafe permissions, clock forcing or system modifications without a concrete need and explicit agreement. Do not store persistent user data in app0; deploy treats it as disposable.
- Rendering is not yet selected; the user is exploring native GXM and VitaGL. For an eventual SCP port, prefer baked lighting, persistent mesh buffers, visibility/portal culling and inexpensive forward rendering. Avoid heavyweight SSAO by default. Be precise about measured versus estimated performance.
- Run `python3 -m unittest discover -s tests -v` after changing deployment logic. Read README.md for the recovery procedure and known limitations.
