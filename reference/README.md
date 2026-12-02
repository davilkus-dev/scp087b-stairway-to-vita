# reference/ — read-only material for the port

Nothing in this folder is compiled, packaged into the VPK, or edited. It exists so people and
agents can look things up. Upstream sources, commits and removed parts are in
[PROVENANCE.md](PROVENANCE.md).

## Authority order

When sources disagree, the higher one wins:

1. **`original/scp087b-ee-v4.1/source/*.bb`** — the behaviour to reproduce. Ground truth.
2. **`blitz3d/`** — what each Blitz3D command actually does (RNG, collisions, fog, entity
   order, timers). Use it to interpret (1) precisely.
3. **`web-port/`** — the owner's TypeScript port. A useful *map* of how (1) was understood and
   split into modules, with C++ "oracle" programs in `web-port/tests/reference/`. It is **not**
   a source of truth: it contains web-only design (Yandex SDK, menus, touch, MP3/DDS/ETC
   assets) and may contain mistakes. Always confirm against (1) before copying logic.
4. **`vita/`** — how to call PS Vita APIs. Not about game behaviour at all.

`original/scp087b-2012/` (the pre-EE original) is history only; use it to understand why EE
code looks the way it does, never as the behaviour to port.

## Map

| Path | What it is | Use it for |
|---|---|---|
| `original/scp087b-ee-v4.1/source/game.bb` | Main program, ~5.9k lines | All single-player logic. See `docs/SOURCE_MAP.md` for a line map. |
| `original/scp087b-ee-v4.1/source/server.bb` | Multiplayer + shared helpers | Also holds single-player essentials: `flooramount`, `PlayerMesh`, `Button()`, `LoadMap()`, `UpdateLights()`. |
| `original/scp087b-ee-v4.1/source/dreamfilter.bb` | Motion-blur feedback filter | `CreateBlurImage` / `UpdateBlur`. |
| `original/scp087b-ee-v4.1/source/bumpmapping.bb` | Bump-mapping helper | `Include`d by `game.bb`, but nothing outside the file calls it. Dead code; do not port. |
| `original/scp087b-ee-v4.1/GFX`, `SFX` | Original media (.x/.b3d/.3ds, jpg/png, ogg, ttf) | Input to the future asset pipeline. Run `python3 tools/asset_inventory.py`. |
| `original/scp087b-ee-v4.1/options.ini` | Original launcher settings | Default option values. The Windows executable and `fmod.dll` are not included (licensing). |
| `original/scp087b-ee-v4.1-ru-overlay/` | Russian files that differ | Copy over the English tree for the Russian build. |
| `original/SHA256SUMS` | Checksums of `original/` | Prove the reference is untouched. |
| `blitz3d/bbruntime/bbblitz3d.cpp` | Blitz command → engine binding | Start here to find a 3D command's implementation. |
| `blitz3d/bbruntime/bbmath.cpp` | `Rand`/`Rnd`/`SeedRnd` | Exact RNG (Park–Miller, A=48271). |
| `blitz3d/blitz3d/collision.cpp`, `meshcollider.cpp`, `world.cpp` | Ellipsoid sliding collisions | `Collisions`, `EntityRadius`, `ResetEntity`, `CountCollisions`. |
| `blitz3d/blitz3d/loader_x.cpp`, `loader_b3d.cpp`, `loader_3ds.cpp` | Model loaders | Axis/winding/UV conventions of the original meshes. |
| `blitz3d/gxruntime/` | DirectX 7 / FMOD backend | Fog, lighting, blending, sound channel behaviour. |
| `blitz3d/_release/help/commands/` | Official command reference (HTML) | `3d_commands/<Name>.htm`, `2d_commands/<Name>.htm`, `scancodes.htm` for `KeyDown(n)`. |
| `web-port/docs/SCP087_Technical_Design.md` | Web port design | How the game was decomposed; ACT/event inventory. |
| `web-port/src/game/` | TS game modules | Cross-check of generation, events, enemies, finales. |
| `web-port/tests/reference/*.cpp`, `*.py` | Reimplementations of original sub-systems used as test oracles | Starting points for C++ unit tests (RNG, generation, poses). |
| `web-port/reports/singleplayer-source-coverage.json` | 53-ID source coverage ledger | Checklist of ACT handlers to port. |
| `web-port/tools/*.py` | `.x`/`.b3d` parsing and conversion scripts | Ideas for the Vita asset pipeline. |
| `vita/samples/` | Official VitaSDK samples (CMake) | `soloud` (our audio, D-102), `ctrl`, `power`, `pretty_livearea` (LiveArea template syntax). SDL samples are not relevant (no SDL, D-109). |
| `vita/vita-headers/include/psp2/` | SDK headers (also installed with VitaSDK) | Grep for API signatures and constants. `docs/` has Doxygen notes. |
| `vita/vitaGL/` | OpenGL-style wrapper over GXM (+ samples) | **Our renderer (D-101).** API, build flags (README), link lines (`samples/*/Makefile`). |
| `vita/gxmfun/` | Minimal raw GXM sample with Cg shaders | Background on what vitaGL does underneath. Not used directly. |
| `vita/vitaShaRK/` | Runtime Cg shader compiler | Used by vitaGL internally (needs `libshacccg.suprx`). |
| `vita/libvita2d/` | 2D drawing over GXM | Background only. Not used (2D goes through vitaGL). |

## Notes

- `.bb` files are CRLF and Windows-1252. Read them with `iconv -f cp1252` or as latin-1; never
  re-save them.
- Blitz paths use `\` and are case-insensitive. The port will normalise both (see
  `docs/ASSETS.md`).
- This folder is large (~90 MB, ~48 MB of it original media). If repository size becomes a
  problem, move `original/**/GFX` and `SFX` to Git LFS rather than deleting them.
