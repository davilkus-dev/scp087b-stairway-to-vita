# Davilkus Games — PS Vita native starter

A small, standalone VitaSDK C/C++17 project for a native Vita game. No engine, no VitaGL splash, no kernel plugin, no Windows compiler and no network loader required. Intended for Windows 11 + WSL2 Ubuntu + VitaSDK 2026.08 (GCC 15.2), with an SD2Vita exposed as ux0 via VitaShell USB.

## First run

Extract into your Linux home directory, not a Windows drive. From WSL:

```bash
mkdir -p ~/dev/vita/projects
# Adjust the ZIP path if you saved it elsewhere.
unzip /mnt/c/Users/YOUR_WINDOWS_USER/Downloads/vita-game-template.zip -d ~/dev/vita/projects
cd ~/dev/vita/projects/vita-game-template
chmod +x build.sh deploy.sh
git init
./build.sh
```

The default `VITASDK` is `$HOME/vitasdk`; an exported `VITASDK` overrides it. Requires CMake >=3.21 for presets, Ninja, Python >=3.9, unzip, and the existing VitaSDK. Keep the project and SDK paths free of whitespace because the upstream VPK macro constructs command-line flags as strings. No additional libraries are required. First build output: `build/vita/game.vpk`; debug ELF: `build/vita/game.elf`; SELF: `build/vita/eboot.bin`. The sample displays Hello, C++ world! and exits normally after three seconds. Debug framebuffer helper is a compact independent implementation rather than the full upstream ANSI console.

## Identity and artwork

Edit `cmake/Game.cmake` before first install. Default app name is Davilkus Game Template, Title ID `DAVG90001` (a proposed private test ID, not globally registered), version `01.00`. For each new game choose another Title ID, and generate a new `GAME_OWNER` with `python3 -c 'import uuid; print(uuid.uuid4())'`. Do not change either identity for normal updates. A matching ID alone is not proof of ownership; the deployer also checks `dg_owner.txt`.

All artwork is already generated as opaque indexed PNG with 128-color palettes, each <420 KiB:

| File | Dimensions |
|---|---|
| sce_sys/icon0.png | 128 x 128 |
| sce_sys/pic0.png | 960 x 544 |
| sce_sys/livearea/contents/bg.png | 840 x 500 |
| sce_sys/livearea/contents/startup.png | 280 x 158 |

`template.xml` uses the simple a1 layout from the SDK sample. `pic0.png` supplies OS startup artwork; exact handover depends on the OS. Regenerate placeholders optionally with `python3 tools/make_art.py` (Pillow required only for regeneration). Replace these PNGs with your own later. PNG files, source and config are all checked into the template, so normal builds require no downloads.

## One-command build and deploy

1. Close the game fully on the Vita, open VitaShell, set USB device to SD2Vita and SELECT button to USB, then press SELECT. Leave the USB dialog open. Never deploy while the target game is running.
2. From WSL in this repo, run:

```bash
./deploy.sh
```

The script builds with CMake/Ninja, verifies ZIP integrity, detects your Windows drive via PowerShell, checks that `app/VITASHELL/eboot.bin` and `data/` exist, and mounts the removable drive through WSL drvfs if necessary (sudo may prompt). It will not guess between multiple drives. If needed, use `./deploy.sh --drive E:` or `./deploy.sh --root /mnt/e` if already mounted. It does not configure your VPN or use FTP.

**First deployment:** copies the verified VPK into `ux0:data/DAVG90001.vpk`. Safely eject in Windows, exit VitaShell USB mode, and install the VPK with X in VitaShell. Installation and launching are manual because ordinary USB mass storage cannot invoke the Vita package manager.

**Subsequent deployments:** if the installed identity matches and metadata has not changed, the script extracts the whole new VPK and stages a verified copy on the Vita. It preserves installer-generated `sce_sys/package/`, `sce_sys/keystone`, and `sce_sys/clearsign` if present, renames the old app into a transaction directory, moves the staged app into place, then removes the old directory. This removes stale application files (not just eboot.bin). The script never modifies other application directories, `ux0:user/`, saves outside the app directory, system partitions or plugins. The application directory is disposable; never store user saves or mutable logs/assets there. Keep saves in a separately managed writable data or save mount allowed by the app permissions.

**Metadata updates:** when any packaged `sce_sys` file changes, the deployer stages the new VPK instead, to let VitaShell update registration and cached LiveArea art. Use `./deploy.sh --install` to explicitly request the same behavior (e.g. when changing SELF permissions). Reinstall over the existing bubble; uninstalling first is unnecessary. For a strict clean update after metadata changes, run normal deployment again after the install. Use a separate development ID for release testing if needed.

**Safety:** direct payload replacement is a development workflow, not an official installer update; USB disconnection or power loss can still interrupt a FAT filesystem operation. The script needs enough extra space to stage the complete new payload. Never eject while it is working. It checks ownership, rejects archive traversal and checks file hashes before swapping. It attempts rollback on swap failure. If Windows can't find VitaShell's directory, use VitaShell USB mode with SD2Vita selected, not the built-in memory card. If there is an unrelated application using the same ID, change the Title ID rather than bypassing the marker check.

If interrupted, inspect `ux0:data/DAVG90001-deploy/`. `previous/` is the old app, `new/` is the staged app. If `ux0:app/DAVG90001/` is missing, restore `previous/` to that exact app path using VitaShell or Windows after checking its marker and eboot.bin. If both the app and previous exist, check which is intact before deleting anything. A transaction directory is deliberately a blocker until you resolve it. Never delete `previous/` blindly. If rollback is uncertain, reinstall the known-good VPK. The script does not automatically eject or launch the game; safely eject in Windows after it exits.

## Build modes and commands

```bash
./build.sh                         # RelWithDebInfo, -O2 / debug symbols (SDK/CMake defaults)
./deploy.sh                        # build + deploy, automatic Windows drive discovery
./deploy.sh --drive E:             # explicit Windows drive
./deploy.sh --install              # stage full VPK for manual installation
VITA_PRESET=vita-release ./build.sh # Release
VITA_PRESET=vita-release ./deploy.sh
python3 -m unittest discover -s tests -v
unzip -l build/vita/game.vpk
```

Open repo in VS Code via WSL (`code .` if available). Tasks: **Vita: Build** (Ctrl+Shift+B) and **Vita: Build and deploy USB** (Tasks: Run Task). The latter is a one-action build/deploy task. The compile database lives in `build/vita/compile_commands.json`. Keep unstripped ELF for crash symbolication with `arm-vita-eabi-addr2line`.

## Extending the project

`src/main.cpp` is the entry point. Add new C/C++ files to the target in CMakeLists.txt. Public/private project headers can live in `include/`. Files under `assets/` are automatically packed with their relative paths, accessible at `app0:/assets/...`. Avoid spaces/semicolons/equals in asset paths. CMake defaults to safe homebrew and does not force clocks or disable ASLR. `GAME_UNSAFE` is available for a genuine requirement, but do not turn it on casually. The project intentionally does not link a renderer yet: add SceGxm, VitaGL or another backend deliberately. Link additional libraries through target_link_libraries. Do not globally replace SDK libraries as part of a normal game build.

## Handoff / validation

The official VitaSDK Hello World source, toolchain macros and display API were checked against upstream. Eight simulated deployment tests pass, and the included image files, shell script syntax and JSON/XML were checked. No physical Vita or ARM VitaSDK compiler is available in the artifact-generation environment, so this ZIP does not include a precompiled VPK and the first real cross-build and hardware deployment remain to be verified. The deployment tests use a temporary Linux filesystem, not real Windows USB/drvfs; rename and attribute behavior on FAT/exFAT must be tested once on your machine.

References: https://github.com/vitasdk/samples/tree/master/hello_cpp_world (CC0 1.0 code), https://github.com/vitasdk/vita-toolchain/blob/master/cmake_toolchain/vita.cmake, https://github.com/vitasdk/vita-headers/blob/master/include/psp2/display.h. The Hello World entry point is adapted from the CC0 sample. Placeholder graphics and additional template/deployment code were created for this project; no third-party artwork or SDK binaries bundled.
