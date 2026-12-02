# Reference provenance

Where every snapshot under `reference/` came from, what was removed, and what was changed.
Snapshots were assembled on 2026-12-01 from archives supplied by the project owner.
Nested `.git` directories, `.gitignore`/`.gitattributes` files and build outputs were removed
from every snapshot so they cannot interfere with this repository.

## original/ — the game being ported

| Folder | Source archive | Notes |
|---|---|---|
| `scp087b-ee-v4.1/` | `SCP-087-B_Extended_Edition_v4_1.zip` | English v4.1 distribution. Changes: `Source code/` renamed to `source/`; `SCP 087-B_v4.1.exe` and `fmod.dll` removed (licensing: FMOD is proprietary and the port does not need the Windows build). `game.bb` dated 2019-06-28, `server.bb` 2019-06-23. |
| `scp087b-ee-v4.1-ru-overlay/` | `SCP-087-B_Extended_Edition_v4_1_Rus.zip` | Only the 35 files whose bytes differ from the English build (intro/launcher/sign textures and voiced audio), plus the Russian info file renamed from `Инфо.txt` to `INFO_RU.txt`. The four `.bb` files are byte-identical to the English ones. Russian build = English tree with this overlay copied on top. |
| `scp087b-2012/` | `SCP-087-B.zip` | Pre-EE 2012 original by Regalis (Joonas Rikkonen): `source/` and `options.ini` only. Historical context; **not** the port target. |

`original/SHA256SUMS` covers every file in `original/`. Check with
`(cd reference/original && sha256sum -c --quiet SHA256SUMS)`.

Known quirks inside the original, kept as-is (see `docs/ASSETS.md`):
`.bb` files are CRLF, Windows-1252; `GFX/Pretext.TTF` is loaded as `GFX\pretext.ttf`;
`GFX\Courier.ttf`, `SFX\Monsters\act_radio6.ogg` and `SFX\Events\transision.ogg` are loaded but
not shipped; five music files and `GFX/new scene.dxs` contain spaces.

## web-port/ — the owner's TypeScript/WebGL port

| | |
|---|---|
| Upstream | https://github.com/DavilkusGames/scp087-web |
| Commit | `366ac2ca6d7a3ead867f01c32b958aacc5e22f05` (2026-11-15, "Added menu music & bug fixes & widescreen support") |
| Kept | `src/`, `docs/`, `reference/` (incl. the same four `.bb` files), `tests/` (incl. `tests/reference/*.cpp` oracles), `tools/` conversion scripts, `reports/`, `config/`, `public/assets/manifest.json`, project files |
| Removed | `.git/` (233 MB), `SCP087_Yandex.zip` (build artifact), `tools/source/` (menu-music MP3 and a duplicate zip), converted media in `public/assets/{img,mdl,sfx,tex,fonts}`, `public/vendor/`, `public/fonts/`, and four generated fixtures over 1 MB: `tests/fixtures/block{5,6,7,8}-reference.json` (output of the matching `tests/reference/block*_reference.cpp` oracle) |

## blitz3d/ — engine/runtime of the original

| | |
|---|---|
| Upstream | https://github.com/blitz-research/blitz3d (zlib/libpng license, `LICENSE.TXT`) |
| Commit | `6beb288cb5962393684a59a4a44ac11524894939` (2020-12-12) |
| Kept | All source (`bbruntime/`, `blitz3d/`, `gxruntime/`, `compiler/`, ...), `_release/help/` (command reference HTML, incl. `scancodes.htm`), `_release/cfg`, `_release/userlibs`, `versions.txt` |
| Removed | `_release/samples`, `_release/Games`, `_release/Media`, `_release/tutorials` (~56 MB of sample games/media) |

## vita/ — PS Vita SDK libraries and samples

| Folder | Upstream | Commit (date) | Local state |
|---|---|---|---|
| `samples/` | https://github.com/vitasdk/samples | `fe8fbef570f3280586c0c20157146e3faefb2181` (2026-08-09) | Ignored `build-hello/` output removed. Other differences from upstream were file-mode only. |
| `vita-headers/` | https://github.com/vitasdk/vita-headers | `c00157c2abd6dfa05c126e7f2f4efb29e8431ba6` (2026-11-11) | Unmodified. |
| `vitaGL/` | https://github.com/Rinnegatamante/vitaGL | `a226645aa83088ec6824b3e2c695c9bdf5b51217` (2026-11-30) | Built sample binaries removed; `samples/video_playback/video.mp4` (6 MB) removed. **Contains the owner's local sample edits** (see below). |
| `vitaShaRK/` | https://github.com/Rinnegatamante/vitaShaRK | `df24065e65098b2d1ac533760109ad4367573f28` (2026-08-22) | Unmodified. |
| `libvita2d/` | https://github.com/xerpi/libvita2d | `a8f15ab09d5233f0a4e4ad0e8f6ade0da888cbed` (2021-11-26) | File-mode differences only. |
| `gxmfun/` | https://github.com/xerpi/gxmfun | `2b80f7c37abe433732eb267ca8be9624606582fa` (2025-03-19) | Unmodified. |

Owner's local edits in `vita/vitaGL/samples/` (not upstream):
`occlusion_queries/main.c`, `rotating_cube/main.c`, `vbo_rotating_cube/main.c` add `#include <string.h>`
so they build with GCC 15; `ssao_deferred_rendering/` was changed to run at 480x272 with
ARM 444 / BUS 222 / GPU 222 / XBAR 166 MHz clocks and links `ScePower_stub`. That SSAO
experiment is a performance probe, not a recommended configuration for this port.

## Supplied archive checksums (SHA-256, first 16 hex digits)

| Archive | SHA-256 prefix |
|---|---|
| `SCP-087-B_Extended_Edition_v4_1.zip` | `114f5b8068a10a26` |
| `SCP-087-B_Extended_Edition_v4_1_Rus.zip` | `8c33ed1b065992ae` |
| `SCP-087-B.zip` (2012) | `5fb69eeacdfbf1fc` |
| `scp087-web.zip` | `f2df63072c2eb20a` |
| `blitz3d.zip` | `c98b788ec63771ec` |
| `vitaLibsReferences.zip` | `33dfe4a1a0185e95` |
