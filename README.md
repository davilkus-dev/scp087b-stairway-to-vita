# SCP-087-B Extended Edition — PS Vita port

Native PS Vita (VitaSDK, C++17) port of **SCP-087-B Extended Edition v4.1**, a Blitz3D horror
game about descending an endless stairwell. The goal is the original game, faithfully: same
generation, events, sounds and endings, adapted to the Vita's screen and controls.

**Current stage:** **M6 step 6.6 (D-154, proposed; built, not yet run on the Vita, the last step of M6)** adds the real boot: the system's boot image (`sce_sys/pic0.png`, now the original's logo) and the game's first frame show the same picture; prerequisite checks with a system dialog on failure; splash 1 is the Davilkus Games intro **video** (hardware-decoded through `sceAvPlayer`, its sound through the engine's mixer), splash 2 a credits card; the boot loads only the menu set, so the main menu comes right after the splashes; the game's own resources load at the first Play behind the loading screen and stay resident; both splashes can be skipped with the enter button; switching the language in the main menu now also switches the game's Russian or English pictures and voices at the next Play; the first run shows the control hints for 5 s ([map](docs/ARCHITECTURE.md#the-boot-sequence-m6-step-66-d-154-proposed)). The boot timings are logged as `BOOT:` lines in `boot.log` for the owner's test. Earlier: M4 is done (collisions and picks, animation and GPU skinning, engine audio, all passed on the Vita); M5 is done: the whole solo game (generation, player, enemies, every floor event, both endings, the intro) runs and passed on the Vita; M6 (menus, settings, saves) is under way: wave 1 passed on the Vita: **step 6.1** adds the app flow and the menu toolkit, so the game now starts in a placeholder main menu (Play, a disabled Multiplayer, and Settings, Credits and Manual stubs; D-pad, left stick, the enter button, optional touch) and Play goes through the loading screen and the intro into the run; the pause screen's quit, the death screen's quit and the end of the credits return to the menu ([docs/ARCHITECTURE.md](docs/ARCHITECTURE.md#app-flow-and-the-menu-toolkit-m6-step-61-d-150-accepted)). **Step 6.4** (D-151, proposed, not yet run on the Vita) replaces the stubs: the real main menu, a section selector with unreached sections shown as "???", a scrolling credits and licences screen and a manual screen. **Step 6.3 (D-153, proposed)** puts every developer tool behind one hidden **debug menu**: nothing shows and nothing extra is logged until four buttons
are held together (**L + D-pad Down + Triangle + Square**), which turns debug mode on and opens the menu; **Select + Start** held together turns it off again
(the buttons are one constant each in `src/debug/debug_combo.h`; the state is never saved, a new launch starts hidden). The menu holds the overlays (HUD lines, frame and tick stats,
pick and audio counters, input values, CDRAM / RAM), noclip, floor jumps, restart / seed / section, the enemy spawner, event and set-piece forcing, the endings, the intro, and the
test views below; the Select chords and the always-on debug text of M5 are gone ([map](docs/ARCHITECTURE.md#the-debug-menu-m6-step-63-d-153-accepted)).
M3 (engine rendering) is done and passed on the Vita; the game VPK contains the M3 renderer test scene
(62 stacked floors with culling and floor signs, the D-108 profile switch and a fly-through on Up), the **render TEST scene** of the debug menu's *Test views* page. It loads every English texture, mesh and font from `app0:assets/*.pak` into GPU memory, then shows
floor 0 and floor 1 of the stairwell, a row of render-state test objects and `endingScene`, drawn from the Blitz
scene graph with the baked shaders (MSAA 4x, linear fog, ambient light, brush and blend rules). Left stick moves,
right stick looks, L/R go down/up, and the face buttons and D-pad cycle fog, ambient, zoom and range presets
(`src/debug/render_test.h` lists them; the *View* choice of the menu selects the sign view of step 3.6, D-138, WALK, the animation view of step 4.2, D-140, the 2D page and the sound page). Statistics (while debug mode is on) and every preset change go to `ux0:data/DAVG00087/boot.log`. The
fixed 60 Hz simulation, pause and resume and the clock profiles are unchanged.

PS Vita port by **Davilkus Games**.

## Quick start

Host: Windows 11 + WSL2 Ubuntu, VitaSDK installed in WSL (default `~/vitasdk`), SD2Vita card
and VitaShell on the console. Target toolchain: VitaSDK 2026.08 (GCC 15.2).

```bash
sudo apt install cmake ninja-build unzip python3 python3-pil ffmpeg   # CMake >= 3.21; Pillow + ffmpeg: asset pipeline
cd ~/dev/vita/projects/scp087b-stairway-to-vita  # keep the repo inside WSL, path without spaces
./build.sh                                         # converts assets (first run: about 25 s), then -> build/vita/game.vpk
./deploy.sh                                        # Vita in VitaShell USB mode, game closed
```

| Command | Result |
|---|---|
| `./build.sh` | RelWithDebInfo build → `build/vita/` (`game.vpk`, `eboot.bin`, unstripped `game.elf`). The game target first runs the asset pipeline into `build/vita/assets/` (cached: `[OK] assets up to date` when nothing changed). The probe targets do not |
| `./build.sh --release` / `--debug` | `build/vita-release/` / `build/vita-debug/` |
| `./build.sh --clean` | Delete the preset's build folder first (the converted assets are rebuilt too) |
| `tools/ci/check.sh` | Every check in one go (reference checksums, tool tests, asset inventory, clean build, no project warnings); GitHub Actions runs it on each pull request and push to `main` and keeps the VPK as artifact `game-vpk` (D-147). `bash tools/ci/cloud_setup.sh` prepares a cloud session (pinned VitaSDK) |
| `./deploy.sh [--release] [--no-build] [--drive E:] [--install]` | Build and copy to the Vita — read [docs/DEPLOYMENT.md](docs/DEPLOYMENT.md) first |
| `python3 -m unittest discover -s tests -v` | Tool tests (deployer, asset inventory, asset pipeline and its cache, converters, the pack reader's rules; about 120 s) |
| `python3 tools/check_strings.py` | Checks `assets/strings/en.txt` against `ru.txt` (same keys, same placeholders, every character baked in its font); the build runs it before compiling |
| `python3 tools/asset_inventory.py` | Which original assets the code uses, misses or never uses |
| `python3 tools/assets build [--out DIR] [--jobs N]` | Asset pipeline: packs + manifest into `build/assets` (default; `build.sh` uses `build/<preset>/assets`), JPG/PNG converted to DXT, short sounds to PCM, models to `mesh` entries, fonts baked. Needs Pillow and `ffmpeg`. Skips the work when the input hashes and tool versions match the manifest |
| `python3 tools/assets sounds [--out DIR]` | Table of every sound entry of the built `manifest.json` |
| `python3 tests/psnr_report.py` | DXT quality (PSNR) of every converted texture |
| `python3 tests/audio_report.py` | SNR of every PCM entry against ffmpeg's own conversion |
| `python3 tests/mesh_report.py` | Re-reads a finished build: every `mesh` entry through the independent reader, texture links, one row per mesh |
| `python3 tools/make_art.py` | Regenerate placeholder LiveArea art (needs Pillow) |
| `unzip -l build/vita/game.vpk` | Inspect the package |
| `arm-vita-eabi-addr2line -f -C -e build/vita/game.elf 0x…` | Symbolise a crash address |

In Windows Explorer, double-click `build.cmd` to build the game or `deploy.cmd` to build
and upload it. Both run the scripts above inside WSL. In PowerShell, use
`.\deploy.cmd --target graphics_probe --drive E:` to select a developer app.
See [USB deployment](docs/DEPLOYMENT.md) for first install and upgrades of older probes.
`./build.sh` configures the probe targets alongside the game and builds only the selected VPK.
Running `cmake --build --preset vita` on that configured tree builds all enabled targets.

The game packages the hardware-tested triangle program from `tools/shader_baker/baked/probe.bin`
as `assets/shaders/boot-triangle.bin`. See the [bake record](tools/shader_baker/baked/README.md)
for the vitaGL pin and re-bake requirements.
The owner confirmed the stationary cyan triangle on a Vita Slim with the compiler unavailable.
Read renderer diagnostics in `ux0:data/DAVG00087/boot.log` and platform diagnostics in
`ux0:data/DAVG00087/platform.log` (`E:\data\DAVG00087\` when the card is on Windows).
The platform log records clock readbacks, lifecycle events and tick counts.

The clock profile is the **Mode** setting of the save data (settings and progress are stored through the
system save data API, so they show in Settings > Saved Data Management; `options.ini` is retired, D-148).
Switch between Performance and Battery saver with the **Mode** row of Settings (M6 step 6.5; applied at once and saved: the next launch starts with it,
`platform.log`: `launch ... profile=`); the debug menu's *D-108 profile* choice edits the same value.
Save diagnostics are in `ux0:data/DAVG00087/save.log`.

VS Code (Remote - WSL): `Ctrl+Shift+B` builds; other tasks under *Tasks: Run Task*.
To test in the Vita3K emulator, install `build/vita/game.vpk` there (see [docs/DEPLOYMENT.md](docs/DEPLOYMENT.md#vita3k-emulator)).

## Repository map

```
.
├── src/                    Vita platform services, fixed tick, asset packs, GPU resources, Blitz scene graph and renderer, the game (game/), the app flow and placeholder screens (app/), the menu toolkit (engine/ui/), debug test scene
├── assets/                 Game resources packed as app0:/assets/...
├── sce_sys/                LiveArea: icon0, pic0 (boot image), bg, startup, EN/RU logos, template.xml (credits)
├── cmake/Game.cmake        Package identity: Title ID, version, owner UUID, EN/RU titles
├── CMakeLists.txt          Target, sources (explicit list), VPK packaging
├── CMakePresets.json       vita / vita-release / vita-debug → build/<preset>/
├── build.sh, deploy.sh     Build and USB deployment (Windows launchers: build.cmd, deploy.cmd)
├── tools/
│   ├── deploy.py           Transactional USB deployer with ownership checks
│   ├── asset_inventory.py  Cross-checks original source vs. shipped media
│   ├── assets/             Offline asset pipeline (packs, manifest, converters)
│   ├── make_art.py         Placeholder LiveArea art generator (bubble, LiveArea, EN/RU logos)
│   ├── make_manual.py      Renders the e-manual pages from tools/manual/en.txt, ru.txt
│   └── shader_baker/       Dev-only tool that precompiles the game's shaders (see its README.md)
├── tests/                  Host-side unit tests for tools/
├── docs/                   Design, porting and process documentation (below)
└── reference/              READ-ONLY: original game, engine source, web port, Vita libraries
```

## Documentation

| Document | Read it when |
|---|---|
| [AGENTS.md](AGENTS.md) | You are an AI agent (or a new contributor): rules and workflow |
| [docs/STACK.md](docs/STACK.md) | Which libraries and formats we use, and how |
| [docs/SOURCE_MAP.md](docs/SOURCE_MAP.md) | Finding anything in the original `game.bb` / `server.bb` |
| [docs/PORTING_GUIDE.md](docs/PORTING_GUIDE.md) | Translating Blitz3D code to C++ without changing behaviour |
| [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md) | Proposed code layout and Vita constraints |
| [docs/DECISIONS.md](docs/DECISIONS.md) | What is decided, proposed, and still open |
| [docs/ASSETS.md](docs/ASSETS.md) | Original media inventory, quirks, pipeline requirements |
| [docs/DEPLOYMENT.md](docs/DEPLOYMENT.md) | USB deployment, safety, recovery |
| [docs/TODO.md](docs/TODO.md) | Agreed future work: brightness setup, boot timings to measure, post-port improvements |
| [docs/IMPLEMENTATION_PLAN.md](docs/IMPLEMENTATION_PLAN.md) | Full port plan: threading, rendering, shaders, culling, formats, menus, localisation, save data |
| [reference/README.md](reference/README.md) | What each reference snapshot is and how much to trust it |
| [reference/PROVENANCE.md](reference/PROVENANCE.md) | Upstream URLs, commits, removed parts |

## Modules and libraries

| Area | Choice | Status |
|---|---|---|
| Toolchain | VitaSDK, `arm-vita-eabi` GCC | Decided |
| Language | C++17 (C11 for C sources) | Decided |
| Build | CMake ≥ 3.21 presets + Ninja, via `build.sh` | Decided |
| Packaging | `vita_create_self` / `vita_create_vpk`, safe (non-UNSAFE) homebrew | Decided |
| Deployment | VitaShell USB + `tools/deploy.py` | Decided |
| Renderer | vitaGL (pinned project build) | Decided (D-101) |
| Audio | SoLoud (VitaSDK package, native Vita backend) | Decided (D-102) |
| System services | Direct Vita APIs, no SDL | Decided (D-109) |
| Text / fonts | Bitmap fonts baked offline from TTF | Decided (D-103) |
| Asset formats | DXT1/DXT5 textures, own mesh format, original Ogg audio | Decided (D-107) |
| Testing | Vita3K day to day, console for acceptance; no PC build | Decided (D-110, D-111) |

One library per area, no fallbacks (D-015).

## Identity and artwork

All identity values live in `cmake/Game.cmake`:

| Item | Value |
|---|---|
| Title ID | `DAVG00087` (self-assigned; never change for updates, same for the owner UUID) |
| Version | `00.01` |
| Title / under the bubble | SCP-087-B Extended Edition / SCP-087-B |
| Russian title / under the bubble | SCP-087-B Расширенное издание / SCP-087-B |

The LiveArea screen (`sce_sys/livearea/contents/template.xml`, `a5` style) shows the logo,
credits, a link to the SCP-087 article with the licence line, and cycling screenshots under the
Start gate, in English or Russian depending on the console language. Images are placeholders generated by `tools/make_art.py` (opaque 8-bit
palette PNG: icon0 128×128, bg 840×500, startup 280×158, logo_en/ru_1..2
480×68 each, screenshot_0..2 280×158 placeholders); replace them with real art before release. `sce_sys/pic0.png` (the system boot image, 960×544) is not a placeholder: it is the original's `scplogo.png` made by `tools/make_boot_image.py` (D-154).
The app also ships an e-manual (`sce_sys/manual/`, English + Russian, from
`tools/make_manual.py`), an update history (`sce_sys/changeinfo/`) and the system
health-warning flag. Details: D-112.

## Credits and licensing

This port is licensed under **[Creative Commons Attribution-ShareAlike 4.0 International](LICENSE)**
(CC BY-SA 4.0), (c) Davilkus Games. It covers what was written for this project. Third-party
material keeps its own licence: see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md) and the full
texts in [licenses/](licenses/).

- *SCP-087-B* (2012) by Regalis (Joonas Rikkonen); *Extended Edition* by JackFastGame; Russian
  localisation credits in `reference/original/scp087b-ee-v4.1-ru-overlay/INFO_RU.txt`.
- PS Vita port by Davilkus Games.
- Based on SCP-087 from the SCP Wiki (CC BY-SA 3.0): https://scp-wiki.wikidot.com/scp-087
- Libraries and fonts: Blitz3D (zlib/libpng, parts ported), vitaGL and vitaShaRK (LGPL-3.0),
  SoLoud (zlib/libpng) with stb_vorbis (public domain), Liberation Mono (SIL OFL 1.1), vita-headers
  and libvita2d (MIT), VitaSDK samples (CC0). Details and licence texts are in the notices file.
- The original game (Regalis) and the Extended Edition (JackFastGame) are released under Creative
  Commons, so this port is too (CC BY-SA 4.0). The exact variants and the authors' statements are
  not recorded yet: see the licensing chain in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
- Music: Kevin MacLeod (incompetech.com), CC BY 3.0, credited in the e-manual. The origin of the
  other textures, models and sounds is not recorded in the game files.
- **Attribution.** If you reuse this work, credit "Davilkus Games" as the author, link here and to
  the licence, and state any changes (this is what CC BY-SA 4.0 asks for).
- The original Windows executable and its `fmod.dll` are not part of this repository.
- `reference/` snapshots keep their own licences. This repository does not relicense them.
