# Assets

Original media live in `reference/original/scp087b-ee-v4.1/{GFX,SFX}` (English) with the
Russian differences in `reference/original/scp087b-ee-v4.1-ru-overlay/`. They are the single
source for everything the Vita build ships. `assets/` (packed as `app0:/assets/…`) holds only
hand-made files; converted media come from the pipeline below and are never committed (D-121).

Recompute everything in this file with:

```bash
python3 tools/asset_inventory.py                 # summary
python3 tools/asset_inventory.py --json inv.json # full detail incl. line numbers
```

## Inventory (English v4.1)

| Type | Files | Size |
|---|---:|---:|
| `.ogg` Vorbis audio | 112 | 22.2 MiB |
| `.jpg` textures/images | 45 | 11.6 MiB |
| `.png` images/textures | 16 | 2.8 MiB |
| `.x` DirectX text meshes | 58 | 7.3 MiB |
| `.b3d` Blitz3D meshes (incl. skinned `npc/mental.b3d`) | 5 | 0.7 MiB |
| `.3ds`, `.dxs` (editor scene), `.ttf` | 1 each | < 0.2 MiB |

Audio formats: mono 44.1 kHz ×27, stereo 44.1 kHz ×63, mono 48 kHz ×20, stereo 48 kHz ×1,
stereo 22.05 kHz ×1.

Code references 133 distinct GFX/SFX paths (199 load sites); loaded models reference 126
textures by file name (Blitz looks for them next to the model).

## Quirks the pipeline must handle

| Issue | Detail | Handling (proposal) |
|---|---|---|
| Missing file | `GFX\Courier.ttf` (`game.bb:39`, 392) — Blitz falls back to its default font | Bake a substitute font (D-103) |
| Missing file | `SFX\Monsters\act_radio6.ogg` (`game.bb:556`) and `SFX\Events\transision.ogg` (593) — load fails silently, sound never plays | Keep silent; do not invent audio |
| Case mismatch | Code loads `GFX\pretext.ttf`, file is `GFX/Pretext.TTF` | Normalise all names to lowercase |
| Spaces in names | Five music files (`SFX/Music/Deep Hell.ogg`, …) and `GFX/new scene.dxs` | Replace spaces (`deep_hell.ogg`); VPK packaging rejects spaces |
| Backslash paths | `"SFX\Player\step"+(i+1)+".ogg"` | Convert to `/` at port time; keep a single mapping table |
| Embedded texture path | `npc/mental.b3d` names `mental.png` (absolute Windows path); code applies `GFX\npc\mental.jpg` instead (`game.bb:625`) | Ignore the embedded name |
| Unused files | 33 files referenced neither by code nor by a loaded model, e.g. `GFX/test.x`, `GFX/map25.x` (0 bytes), `GFX/maze.x`, `GFX/stairs*.x`, `GFX/npc/player.b3d`, `SFX/PDrumble.ogg` | Do not ship; list with `--list unreferenced` |
| Two-pass references | Room meshes are referenced through variables (`map24 = LoadMesh("GFX\ending.x")`) | Trust the tool's matched file, not variable names |

## Russian overlay

35 files differ: `GFX/intro1–5.jpg`, `GFX/launcher*.{jpg,png}`, `GFX/map/label.jpg`,
`GFX/scp.jpg`, `GFX/scpdone.jpg`, voiced lines in `SFX/Monsters/`, `SFX/Radio/`, `SFX/intro1–2.ogg`,
two ambients and two event sounds. In-game text is English in both versions. How to ship it is
decision D-106.

## Pipeline

Entry point: `python3 tools/assets build [--out build/assets]` (`verify` re-reads the packs and
checks them against `manifest.json`). Code: `tools/assets/` (`paths.py` normalisation,
`plan.py` what ships where, `pack.py` format, `manifest.py`, `cli.py`). Standard library only
so far; Pillow and `ffmpeg` arrive with the texture and audio converters. Same input gives
byte-identical output (no timestamps, sorted entries); a full run takes about 2 s in step 1.

**Status (M2 step 1 of 7):** every shipped file is stored *unconverted* (type `raw`, or `ogg`
for Ogg Vorbis). Textures, audio, meshes and fonts get their converters in the next steps and
change the entry type and size, not the layout. `build.sh` does not run the pipeline yet (step 7).

### What ships

`tools/asset_inventory.py` decides: files the code loads (dynamic names included) plus the
textures named by the loaded models. Unused files (33, plan §13) are not shipped. Two groups
the code does use are dropped as replaced (plan §13): the seven `GFX/launcher*` images and
`GFX/npc/player.jpg`. Files the code asks for that do not exist (`GFX/Courier.ttf`,
`SFX/Monsters/act_radio6.ogg`, `SFX/Events/transision.ogg`) stay absent: no entry, no
placeholder. `manifest.json` lists them under `missing` for the build report only. A Russian
overlay file is shipped only if its English counterpart ships. See D-122 for the assignment.

| Pack | Content (step 1) | Entries |
|---|---|---:|
| `menu.pak` | `sfx/button.ogg` | 1 |
| `game.pak` | language-neutral gameplay set | 169 |
| `en.pak` | English version of every path the Russian overlay replaces | 28 |
| `ru.pak` | the Russian overlay version of the same 28 paths | 28 |

### Packs and manifest

Runtime names are the normalised Blitz path: lowercase, `\` to `/`, spaces to `_`, only
`[a-z0-9_.-]` and `/` (anything else, e.g. `;` or `=`, stops the build). The ported game
applies the same normalisation to the strings it takes from `game.bb`, so
`GFX\pretext.ttf` finds the file `Pretext.TTF`.

Pack file (little-endian, uncompressed, version 1):

| Part | Layout |
|---|---|
| Header, 64 bytes | `'VPAK'`, u16 version (1), u16 header size (64), u32 pack id (0 menu, 1 game, 2 en, 3 ru), u32 entry count, u32 TOC offset, u32 strings offset, u32 strings size, u32 data start, u32 file size, zero padding |
| TOC, 32 bytes per entry | u32 path offset (into strings), u16 path length, u8 type, u8 flags (0), u32 data offset, u32 data size, u32 CRC-32 of the stored bytes, u32 source size, u32 meta0, u32 meta1 (0 for now; converters will carry width/height etc.). Sorted by path bytes, so the engine can binary-search. |
| Strings | ASCII paths, not NUL terminated |
| Data | Each entry starts at a multiple of 4096 and is padded with zeros to the next 4096 boundary; the file size is a multiple of 4096. `data start` is aligned too. |

Entry types: 0 `raw`, 3 `ogg`. Further values are assigned by the converters (never reused).
`menu.pak` is loaded at boot; `game.pak` and the active language pack on Play. The loading
screen `gfx/scp.jpg` lives in the language pack, so that pack is mounted before the game set.

`manifest.json` (host side; the pack TOC is what the engine uses): `manifest_version`,
`tools` (pipeline version, pack format version, per-converter versions; later also Pillow and
ffmpeg versions), `entries` sorted by pack then path, `missing`, `missing_model_textures`
(`mental.b3d` -> `mental.png`, ignored) and `not_shipped` (unused, replaced, overlay files
without an English file). Each entry has `blitz` (original on-disk path in Blitz spelling, e.g.
`GFX\npc\173.jpg`), `path`, `pack`, `type`, `size` (stored), `source_size`, `source_sha256`,
`crc32`, `overlay` (Russian entries) and `code_spellings` (how the code spells it when that
differs, e.g. `GFX\pretext.ttf`).

### Requirements

1. Input: the reference tree (never modified). Output: generated into the build directory by
   `build.sh`, cached on input hashes, never committed (D-121).
2. Deterministic: same input gives byte-identical output; record tool versions.
3. Only ship files the inventory marks as used, plus the RU overlay (D-106).
4. Lowercase, `/`-separated, space-free output paths; a manifest maps original Blitz paths to
   packaged paths.
5. Meshes: convert `.x` and `.b3d` to a compact binary the engine loads directly (positions,
   UVs, vertex colours, materials, skinning for `mental.b3d`). Preserve Blitz3D's left-handed
   coordinates and winding (port the logic of `reference/blitz3d/blitz3d/loader_x.cpp` and
   `loader_b3d.cpp`). `reference/web-port/tools/` documents format quirks (hints only).
6. Textures: DXT1 for opaque, DXT5 when the image has alpha, with mipmaps (plan §12.1).
7. Audio: sounds of 5 s or less are decoded offline to 16-bit PCM (mono for `Load3DSound`,
   44.1 kHz) with `ffmpeg` plus our own downmix/resample code; longer sounds and music stay the
   original Ogg bytes, renamed only (D-121, plan §12.2).
8. Fonts: TTF to bitmap atlas plus metrics at the sizes the game uses (D-103).
