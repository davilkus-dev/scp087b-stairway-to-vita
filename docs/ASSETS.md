# Assets

Original media live in `reference/original/scp087b-ee-v4.1/{GFX,SFX}` (English) with the
Russian differences in `reference/original/scp087b-ee-v4.1-ru-overlay/`. They are the single
source for everything the Vita build ships. `assets/` (packed as `app0:/assets/…`) is empty
until the asset pipeline exists.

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

Formats are decided (D-107, [STACK.md](STACK.md#content-pipeline-offline-in-wsl)); the
converters are not written yet. Requirements:

1. Input: the reference tree (never modified). Output: generated into the build directory by
   `build.sh`, cached on input hashes, never committed (D-121).
2. Deterministic: same input → byte-identical output; record tool versions.
3. Only ship files the inventory marks as used, plus the RU overlay if D-106 says so.
4. Lowercase, `/`-separated, space-free output paths; keep a manifest mapping original Blitz
   paths (`GFX\npc\173.jpg`) to packaged paths so ported code can use original names.
5. Meshes: convert `.x`/`.b3d`/`.3ds` to a compact binary the engine loads directly
   (positions, normals, UVs, vertex colours, materials, skinning for `mental.b3d`). Preserve
   Blitz3D's left-handed coordinates and winding (port the logic of
   `reference/blitz3d/blitz3d/loader_x.cpp` / `loader_b3d.cpp`).
   `reference/web-port/tools/legacy_models.py`, `static_b3d.py` and `b3d_animation.py` (same
   folder) document format quirks (DeleD `;;,` typo, material names with spaces).
6. Textures: DXT1 for opaque, DXT5 when the image has alpha, with mipmaps; check how vitaGL
   handles non-power-of-two sizes before deciding whether to resize.
7. Audio: sounds of 5 s or less are decoded offline to 16-bit PCM (mono for `Load3DSound`,
   44.1 kHz) with `ffmpeg` plus our own downmix/resample code; longer sounds and music stay the
   original Ogg bytes, renamed only, streamed with `WavStream` (D-121, plan §12.2).
8. Fonts: TTF → bitmap atlas + metrics at the sizes the game uses (D-103).

Large originals stay out of `assets/` until the pipeline decides their final form.
