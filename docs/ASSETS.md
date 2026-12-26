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
| Missing file | `GFX\Courier.ttf` (`game.bb:39`, 392) — Windows falls back to a system font | Liberation Mono is baked as `gfx/courier.ttf.f18` (D-103, step 6, "Fonts" below); the 16 px launcher use is not baked |
| Missing file | `SFX\Monsters\act_radio6.ogg` (`game.bb:556`) and `SFX\Events\transision.ogg` (593) — load fails silently, sound never plays | Keep silent; do not invent audio |
| Case mismatch | Code loads `GFX\pretext.ttf`, file is `GFX/Pretext.TTF` | Normalise all names to lowercase |
| Spaces in names | Five music files (`SFX/Music/Deep Hell.ogg`, …) and `GFX/new scene.dxs` | Replace spaces (`deep_hell.ogg`); VPK packaging rejects spaces |
| Backslash paths | `"SFX\Player\step"+(i+1)+".ogg"` | Convert to `/` at port time; keep a single mapping table |
| Embedded texture path | `npc/mental.b3d` names `mental.png` (absolute Windows path); `CreateEnemy` applies one of five `GFX\npc\*.jpg` textures with `EntityTexture` (`game.bb:2037`, `625-629`) | Ignore the embedded name; the file does not exist, so the brush has no texture ("Skinned mesh") |
| Unused files | 33 files referenced neither by code nor by a loaded model, e.g. `GFX/test.x`, `GFX/map25.x` (0 bytes), `GFX/maze.x`, `GFX/stairs*.x`, `GFX/npc/player.b3d`, `SFX/PDrumble.ogg` | Do not ship; list with `--list unreferenced` |
| Two-pass references | Room meshes are referenced through variables (`map24 = LoadMesh("GFX\ending.x")`) | Trust the tool's matched file, not variable names |

## Russian overlay

35 files differ: `GFX/intro1–5.jpg`, `GFX/launcher*.{jpg,png}`, `GFX/map/label.jpg`,
`GFX/scp.jpg`, `GFX/scpdone.jpg`, voiced lines in `SFX/Monsters/`, `SFX/Radio/`, `SFX/intro1–2.ogg`,
two ambients and two event sounds. In-game text is English in both versions. How to ship it is
decision D-106.

## Pipeline

Entry point: `python3 tools/assets build [--out build/assets] [--jobs N]` (`verify` re-reads
the packs and checks them against `manifest.json`). Code: `tools/assets/` (`paths.py`
normalisation, `plan.py` what ships where, `pack.py` format, `manifest.py`, `cli.py`, and for
textures `uses.py`, `textures.py`, `resize.py`, `dxt.py`; for sounds `sounds.py`, `audio.py`; for
meshes `xfile.py`, `mesh.py`; for fonts `ttf.py`, `fonts.py`).
Standard library plus Pillow (it only decodes JPG/PNG and rasterises glyphs, D-121) and the `ffmpeg` / `ffprobe`
commands (they only decode Ogg Vorbis, D-121; if they are missing the build stops, D-015). Same
input and tool versions give byte-identical output (no timestamps, sorted entries, the same
bytes for any `--jobs`); a different ffmpeg build is a different tool version and may decode to
different samples (see "Audio", Determinism).

**Status (M2 step 7 of 7):** step 1 (packs, manifest, paths), step 2 (textures and images),
step 3 (audio), step 4 (static meshes), step 5 (the skinned mesh, "Skinned mesh" below), step 6
(baked bitmap fonts, "Fonts" below) and step 7 (build integration, the cache, the C++ pack reader
and the boot check, "Build integration" below; proposed as D-132, not tested on the console yet) are done. Every JPG/PNG is a `texture` entry (DXT); every Ogg
is a `pcm` entry (short sounds) or an `ogg` entry (the original bytes); every shipped `.x` and
`.b3d` (the static `endingScene.b3d` and the skinned `npc/mental.b3d`) is a `mesh` entry; the two
fonts are `font` entries. Nothing is stored unconverted any more (type `raw` is unused).
`build.sh` runs the pipeline for the game VPK since step 7. A full run (47 texture entries, 113 sound uses,
49 meshes, 2 fonts; 232 entries) takes 19.0 s with 4 cores (`--jobs 4`, measured 2026-12-02;
70.2 s with `--jobs 1`; the default is the CPU count; the two fonts together take 0.07 s), see the
measurements below; the input-hash cache of step 7 turns a run with nothing changed into 0.27 s.

### What ships

`tools/asset_inventory.py` decides: files the code loads (dynamic names included) plus the
textures named by the loaded models. Unused files (33, plan §13) are not shipped. Two groups
the code does use are dropped as replaced (plan §13): the seven `GFX/launcher*` images and
`GFX/npc/player.jpg`. Files the code asks for that do not exist (`SFX/Monsters/act_radio6.ogg`,
`SFX/Events/transision.ogg`) stay absent: no entry, no placeholder. `manifest.json` lists them under
`missing` for the build report only. The third, `GFX/Courier.ttf`, is replaced by Liberation Mono
(D-103): it gets a `font` entry named `gfx/courier.ttf.f18` and is listed under `substituted`
(blitz path -> description) instead of `missing`. A Russian
overlay file is shipped only if its English counterpart ships. See D-122 for the assignment.

| Pack | Content | Entries (step 3) |
|---|---|---:|
| `menu.pak` | `sfx/button.ogg.2d`; since M6 step 6.1 also the menu font `gfx/menu.ttf.f30` and `gfx/menu.ttf.f24` (D-150); since M6 step 6.6 the credits card's emblem `gfx/scp_emblem.png.img` (D-154); since M7 the main menu background `gfx/menu_background.png.img` (960x544 DXT1) and the music of the main menu and the ending-2 credits `music/menu_endless_staircase.ogg.stream` (a raw entry: the Ogg file unchanged, streamed by the engine, never loaded into RAM; `tools/assets/port_streams.py`, D-159); since post-port batch 2 the calibration screen's picture `gfx/calibration_smiler.png.img` (224x224 opaque DXT1, 25,104 bytes: the original's `glimpse1.png` over black, `tools/assets/port_images.py`, D-170) | 3 (7 since batch 2: 4.0 MiB, of which 3.5 MiB is the streamed music) |
| `game.pak` | language-neutral gameplay set | 171 (since step 6 its file is 41.79 MiB: the fonts add 1.34 MiB; before step 4 the raw models were 4.7 MiB more) |
| `en.pak` | English version of every path the Russian overlay replaces | 30 |
| `ru.pak` | the Russian overlay version of the same 28 paths | 30 |

(Step 1 had 1, 169, 28 and 28 entries: one file, one entry; step 6 replaced the raw `gfx/pretext.ttf` by `gfx/pretext.ttf.f128` and added `gfx/courier.ttf.f18`. Since step 2 a file loaded both ways
has one entry per use: `sign.jpg` in `game.pak`, and `dontlook.ogg` and `dontlook_reverb.ogg`
in `en.pak` and `ru.pak`.)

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

Entry types: 0 `raw`, 1 `texture` (JPG/PNG, see below), 2 `pcm` (short sound decoded offline,
see "Audio"), 3 `ogg` (original Ogg Vorbis bytes), 4 `mesh` (model, see "Static meshes" and "Skinned mesh"), 5 `font` (baked bitmap font, see "Fonts"),
6 `ogg_stream` (D-176: the same original Ogg bytes as an `ogg` entry, for the game's long music; the loader reads none of it and the engine streams
it from the pack while it plays, see "Streamed music").
Further values are assigned by the converters (never reused). `meta0`/`meta1` are 0 except for
textures (width and height of level 0), sounds (`pcm` and `ogg`: frame count and sample rate; `ogg_stream`: sample rate and channel count, as the raw `.stream` entry of D-159),
meshes (vertex count and triangle count, summed over all surfaces) and fonts (atlas width and
height).
`menu.pak` is loaded at boot; `game.pak` and the active language pack on Play (since M6 step 6.1 `ResourceSet::Load` opens `menu.pak` together with them, for the menu font; the sound loader has always read it). The loading
screen's logo `gfx/scp.jpg.img` lives in `game.pak` (one logo for both languages and both screens since M4 step 4.2, D-140),
so `game.pak` is opened on its own before the whole set is loaded.

`manifest.json` (host side; the pack TOC is what the engine uses): `manifest_version` (2 since step 7),
`cache` (the build cache key, the number of hashed input files and the size and SHA-256 of each pack),
`tools` (pipeline version, pack format version, per-converter versions, Pillow, libjpeg-turbo,
zlib and FreeType (Pillow's) versions, and `ffmpeg`: program version plus libavcodec, libavformat and libavutil), `entries` sorted by pack then path, `missing`, `substituted`, `missing_model_textures`
(`mental.b3d` -> `mental.png`, ignored) and `not_shipped` (unused, replaced, overlay files
without an English file). Each entry has `blitz` (original on-disk path in Blitz spelling, e.g.
`GFX\npc\173.jpg`), `path`, `pack`, `type`, `size` (stored), `source_size`, `source_sha256`,
`crc32`, `overlay` (Russian entries) and `code_spellings` (how the code spells it when that
differs, e.g. `GFX\pretext.ttf`). Texture entries add `kind`, `width`, `height`, `format`,
`mips`, `flags`, `source_width`, `source_height` and `uses` (the call sites that need them).
Sound entries add `kind` (`sound`), `use` (`2d`/`3d`), `group` (`short`/`medium`/`music`),
`channels`, `sample_rate`, `frames`, `duration` (seconds), `source_channels`, `source_rate`,
`source_frames`, `clipped` (samples that hit full scale in the int16 stage) and `uses`.
Mesh entries add `kind` (`mesh`), `load` (`LoadMesh` or `LoadAnimMesh`), `nodes`, `surfaces`,
`vertices`, `triangles`, `max_surface_vertices`, `vertex_attrs`, `textures` (the packed texture
entries the surfaces name), `notes` (loader messages, empty today) and `uses`. Font entries add
`kind` (`font`), `load_height` (the `LoadFont` size), `ppem`, `cell_height`, `ascent`, `descent`,
`internal_leading`, `external_leading`, `vertical_metrics_from` (`VDMX` or `win metrics`),
`glyphs`, `chars` (the baked codes as ranges), `atlas_width`, `atlas_height`, `mips`,
`bleed_free_mips`, `antialiased`, `max_advance`, `ink_beyond_blitz_cell`,
`widened_by_negative_bearing`, `uses` and, for the substitute, `substitute` (what the source is).

### Textures and images (M2 step 2)

All 46 shipped JPG/PNG files (30 language-neutral, 8 English, 8 Russian) become 47 `texture`
entries (`sign.jpg` gets two). Pillow decodes the file to RGBA. Everything after that is our own code, so the output
does not depend on Pillow's resizer or compressor: alpha rules and size rules (`textures.py`),
resizing and mip chains (`resize.py`), DXT compression (`dxt.py`). Reference for how Blitz3D
behaves: `reference/blitz3d/` (file:line below).

#### How the original loads them (verified in the Blitz3D source)

| Fact | Source |
|---|---|
| `LoadImage` makes a 2D surface (`loadCanvas(file, 0)`): never stretched, no mips, **no alpha**: alpha is forced to 255. `DrawImage` colour-keys black (the default mask is 0). | `bbgraphics.cpp:674-685`, `ddutil.cpp:500-509`, `gxcanvas.cpp:114`, `:447-462` |
| `LoadTexture(file, flags=1)` makes a texture. `blitz3d_open` installs a texture filter `""` with flags RGB\|MIPMAP, `Texture::Texture` ORs it in: **every texture is `flags \| 9`**, so `LoadTexture(f)`, `LoadTexture(f, 1)` and a `.x` brush (flags 0) are the same texture, and every texture has a mip chain. | `bbblitz3d.cpp:1938`, `texture.cpp:21-30, 79-83` |
| Flag 4 (mask) implies RGB\|ALPHA, alpha = 255 unless RGB is exactly black. Flag 2 uses the file's alpha if it has one (32 bpp or palette transparency), else alpha = (R+G+B)/3 with RGB kept. Without flag 2 the alpha is forced to 255, whatever the file holds. | `texture.cpp:81`, `ddutil.cpp:494-509`, `buildMask` `:113-131`, `buildAlpha` `:133-153` |
| **Non-power-of-two textures are stretched up to the next power of two**, always (not only on old cards), **nearest neighbour**: dest(x, y) = src(x*sw/dw, y*sh/dh) with integer division. Then the mip chain is built from the stretched image. | `ddutil.cpp:60-93` (`adjustTexSize`), `:237-259` (`copy`), `:518-520` |
| Mip chain: down to 1x1, each level is the **floor of the mean of the 2x2 pixels per 8-bit channel, alpha included**, no gamma handling. A 1-wide or 1-high level averages pairs. | `ddutil.cpp:155-235` (`buildMipMaps`) |
| Sampling: linear min, mag and mip filter (trilinear). Wrap by default, clamp when flag 16 / 32 are set. | `gxscene.cpp:84-86`, `:142-143` |
| `.x` brush textures load with flags 0; `.b3d` textures use their own flags `& 0xffff` (flag `0x10000` selects the second UV set, a mesh matter). The name stored in a model is looked up next to the model by base name. | `loader_x.cpp:138`, `loader_b3d.cpp:92-106`, `cachedtexture.cpp:111-125` |
| `ScaleImage` resamples the image with bilinear filtering (`TFormFilter` is on after `Graphics`). | `bbgraphics.cpp:140-181`, `:1182` |

#### Flag table (derived by `tools/assets/uses.py` from the call sites)

| Use | Files | Call site | Blitz flags | Effective | Entry name | Format |
|---|---|---|---|---|---|---|
| 3D texture | `brickwall.jpg`, `brickwall_a2.jpg`, `white.jpg`, `sign.jpg`, `map/door.jpg`, `map/label.jpg` (EN, RU) | `game.bb:496-498, 2278, 2286, 2910, 2966, 3471, 3622, 3836-3872, 4105-4117, 5022` | none | 9 | `<path>.t9` | DXT1 |
| 3D texture | `npc/173`, `eyekiller`, `clothwander`, `unknown`, `mental` (`.jpg`) | `game.bb:625-629` | none | 9 | `<path>.t9` | DXT1, 512x512 (D-118) |
| 3D texture | `fog.jpg` (vignette) | `game.bb:661` | 1 | 9 | `gfx/fog.jpg.t9` | DXT1 |
| 3D texture | `npc/glimpse1-4.png` | `game.bb:632-635` | 1+2 | 11 | `<path>.t11` | DXT5 |
| 3D texture | `brickwall*`, `concrete*`, `marble*`, `white`, `door_1`, `map/spinnen_bein_tex_2.jpg`, `map/radio.png` | brush textures of `.x` models and `endingScene.b3d` | 0 (`.x`), 1 (`.b3d`) | 9 | `<path>.t9` | DXT1 (`radio.png` is RGBA but opaque, see below) |
| 3D texture | `endingscene_lightmap0-4.jpg` | brush textures of `endingScene.b3d` | `0x31` (RGB, clamp U and V; `0x10000` UV set 2) | 57 | `<path>.t57` | DXT1 |
| 2D image | `scp.jpg`, `scpdone.jpg` (EN, RU), `scplogo.png`, `sign.jpg`, `intro1-5.jpg` (EN, RU) | `game.bb:384, 746, 389, 499, 737` | (`LoadImage`) | - | `<path>.img` | DXT1, no mips |

`sign.jpg` is the only file loaded both ways, so it has two entries: `gfx/sign.jpg.t9` and
`gfx/sign.jpg.img`. No call site uses the mask flag (4), so there is **no DXT1 1-bit-alpha
entry** in the current data; the converter and the format support it (tested) for later use.

#### Output

Entry type `texture` (1). Names: the normalised path of the original plus a suffix: `.t<flags>`
for a 3D texture, `.img` for a 2D image. `<flags>` is the effective Blitz flag value; the engine
computes it the way `uses.effective_flags()` does (`(flags & 0xffff) | 9`, and `| 3` more when
bit 4 is set) and looks `normalise(path) + ".t" + flags` up in the packs. One entry per distinct
flag set of a file; the clamp bits (16, 32) only select a sampler state but are part of the
name, so they cannot be mixed up. TOC `meta0` / `meta1` = width / height of level 0. Entry
body, little endian:

| Offset | Field |
|---|---|
| 0 | `u8` format: 0 DXT1 (BC1, four-colour blocks only, read as `RGB_S3TC_DXT1`), 1 DXT1 with 1-bit alpha (`RGBA_S3TC_DXT1`), 2 DXT5 (BC3) |
| 1 | `u8` mip count (1 for 2D images) |
| 2 | `u16` flags: effective Blitz texture flags (1 RGB, 2 ALPHA, 4 MASK, 8 MIPMAP, 16 CLAMPU, 32 CLAMPV); `0x8000` marks a 2D image (`LoadImage`) |
| 4 | `u16` width and `u16` height of the **source file** (before any resize) |
| 8 | 8 reserved bytes, zero |
| 16 | level 0, then level 1 ... down to 1x1: each `ceil(w/4)*ceil(h/4)` blocks, row-major, top row first, 8 bytes (DXT1) or 16 bytes (DXT5, alpha block first) per block. Levels smaller than 4x4 are one block with the last row and column repeated. |

Mips: width and height halve (minimum 1) down to 1x1: 1024x1024 has 11 levels, 128x256 9,
512x512 10 (512x1024 would have 11).

#### Conversion rules

* **Alpha** follows the original (table above). A consequence: `map/radio.png` is an RGBA file
  but loaded through a model (flags 0), so its alpha is ignored and it is opaque DXT1;
  `scplogo.png` (RGBA, alpha all 255) is opaque too; `glimpse4.png` is RGB without alpha, so
  its alpha is the grey level (R+G+B)/3, DXT5; `glimpse1-3.png` use their real alpha, DXT5.
* **`npc/glimpse4.png` at 512x512 (DEVIATION(D-124), owner, 2026-12-02).** Order of operations,
  in `textures.fit()`: (1) the grey alpha (R+G+B)/3 is computed on the 434x529 source pixels,
  exactly as before; (2) the width is stretched 434 -> 512 with Blitz's nearest neighbour
  (`resize.stretch_nearest`, as before); (3) the height is shrunk 529 -> 512 with the exact area
  average (`resize.resample_area`, one axis: the width is unchanged); (4) the Blitz mip chain
  (10 levels) is built from that and encoded as DXT5. Entry `gfx/npc/glimpse4.png.t11`: 512x512,
  10 levels, 349,568 bytes (0.33 MiB; 0.67 MiB at 512x1024). Only 17 rows of vertical detail are
  merged; texture coordinates are normalised, so the shape on screen does not change.
  `glimpse1-3.png` are untouched.
* **Size of a 3D texture:** the next power of two (nearest-neighbour stretch up, as Blitz), at
  most 1024, **except** the 567x567 NPC textures, which become 512x512 (D-118) by an area
  average (a nearest shrink would alias). `map/spinnen_bein_tex_2.jpg` 74x202 becomes 128x256,
  `npc/glimpse4.png` 434x529 becomes **512x512** (Blitz would make it 512x1024, see below). Blitz also clamps to the
  graphics card's limits (square only, aspect ratio, maximum size); those depend on the PC and
  are not reproduced.
* **Size of a 2D image:** native, except the images the code `ScaleImage`s to the whole screen
  (`intro1-5.jpg` 1920x1080, `scplogo.png` 1280x720, `game.bb:390, 738`): area-averaged down to
  960x540 (plan 12.1). Non-power-of-two DXT works on the Vita (S-2), so no padding. `scp.jpg` and
  `scpdone.jpg` stay 640x480. `scpdone.jpg` has the "Press SPACEBAR to continue" line covered with
  black by the converter (texture converter version 3, D-123 option A, `DEVIATION(D-123)`, see "Fonts" below and
  D-137): rectangle (56, 344)-(584, 416) of the 640x480 picture, both languages. **Since M4 step 4.2 (D-140) the
  "Creating stairwell . . ." line of `scp.jpg` is covered with the same rectangle (texture converter version 4,
  `DEVIATION(D-123)`) and the two pictures are one logo: only `gfx/scp.jpg.img`, converted from the English file, ships,
  in `game.pak`; the Russian overlay's `scp.jpg` and both `scpdone.jpg` are not shipped. Both labels are text of the
  string table (`loading.creating`, `prompt.continue`) drawn with the HUD font; see "The shared logo" below.**
* **Colour space of all averaging (mips and the area average): the stored 8-bit values, not
  linear light.** This is what Blitz3D does (`buildMipMaps`), so every mip level matches the
  original; a linear-light average would make distant surfaces brighter than the game ever
  showed them. Mip levels use Blitz's exact floor; the area averages round half up.
* **DXT encoder** (`dxt.py`, deterministic: integer and IEEE-double arithmetic only, same bytes
  on every machine): solid blocks use exact-match tables (within 1 of the colour for any RGB);
  other blocks fit the principal axis of the block's colours, assign pixels to the nearest of
  the four palette colours and refine the endpoints by least squares (up to two rounds, kept only
  if the error drops). For 1-bit alpha, pixels with alpha below 128 take index 3 in a
  three-colour block; for DXT5, colours under fully transparent pixels are ignored and the alpha
  block picks the better of the 8-level and the 6-level (exact 0 and 255) mode. Opaque DXT1
  never contains a three-colour block with an index-3 pixel, so it is safe to read as
  `RGB_S3TC_DXT1`. Palette interpolation is `(2*c0+c1)/3` with truncating division; a GPU may round
  one step differently.
* **Decoding failures stop the build** (unknown image mode, a shipped image no call site or model
  uses, flags outside RGB/ALPHA/MASK/MIPMAP/CLAMP). No default, no fallback (D-015).

#### Normal maps (OB-002, D-183, D-188)

`GFX/bump.jpg` (really a PNG, 300x300) and `GFX/brickwallbump.jpg` (JPEG, 512x512) are never loaded by the original
code; the port's `world_ffp_bump` shader draws them, so `tools/assets/normal_maps.py` ships them in `game.pak` as
`gfx/bump.jpg.nm` and `gfx/brickwallbump.jpg.nm`. Both are tangent-space normal maps (not height or shade maps):
red = x along +U, green = y along +V, mortar recessed. Stored 512x512 (next power of two, nearest, as Blitz would) as
DXT5: **x in alpha, y in green**, red and blue 0, so the two values do not share a DXT1 colour
block; the shader rebuilds z (the blue channel of `bump.jpg` is not a normal's z). Header flags 9 (no ALPHA flag).
349,568 bytes each (computed).
The mip chain is the converter's own (D-188): a box filter of the slopes of level 0 in floating point, every level
shifted so that the mean of x and y is zero slope, also after compression (Blitz's rounding down tilts far levels).

#### Measured (M2 step 2, 2026-12-02; Python 3.13, Pillow 13.0.0; glimpse4 re-measured in step 3)

47 texture entries: 43 DXT1, 4 DXT5, 0 DXT1 with 1-bit alpha (35 DXT1 + 4 DXT5 in the English
set; the Russian pack repeats 8 images, the intros, `scp`, `scpdone`, `label`).

| Group (English set) | Entries | Stored size | Source files | Plan 12.1 |
|---|---:|---:|---:|---|
| 3D textures (with mips) | 30 | 11.78 MiB (12.11 MiB before the glimpse4 change) | 8.35 MiB | about 14.9 MiB (it kept the NPC textures at 1024 before D-118; 5 x 0.5 MiB less now) |
| Full-screen 2D images (`intro1-5`, `scplogo`, 960x540) | 6 | 1.48 MiB | 1.69 MiB | about 3.5 MiB (planned padded to power of two; not needed after S-2) |
| `scp.jpg`, `scpdone.jpg` (640x480) | 2 | 0.29 MiB | 0.07 MiB | about 0.5 MiB |
| `sign.jpg` as 2D image | 1 | 0.13 MiB | | |

The Russian pack adds 1.70 MiB of textures (intros 1.24, `scp`/`scpdone` 0.29, `label` 0.17).
Packs (4 KiB aligned) before and after step 2: `game.pak` 33.8 MiB -> 37.4 MiB, `en.pak` 5.0 -> 5.3
MiB, `ru.pak` 6.8 -> 4.9 MiB (the Russian intros were large JPEGs), `menu.pak` unchanged. DXT is a
GPU format: the files are bigger than the JPEGs, but the GPU-resident set is the stored size (about
14 MiB for `game.pak` + `en.pak` textures), against about 117 MiB as RGBA8.

PSNR of the decoded level 0 against the pixels that went into the compressor (`python3
tests/psnr_report.py`; RGB over visible pixels; test decoder in `tests/dxt_decode.py`, independent
of the encoder). Median 40.7 dB, mean 40.0 dB over the 47 entries (step 3, glimpse4 at 512x512);
worst five:

| Entry | RGB PSNR |
|---|---:|
| `game: gfx/map/door.jpg.t9` | 29.49 dB |
| `game: gfx/npc/clothwander.jpg.t9` | 30.73 dB |
| `game: gfx/npc/glimpse4.png.t11` | 30.83 dB |
| `en: gfx/map/label.jpg.t9` | 32.61 dB |
| `game: gfx/brickwall_a2.jpg.t9` | 32.91 dB |

`glimpse4.png.t11` was 33.22 dB (RGB) and 46.29 dB (alpha) at 512x1024 and is 30.83 dB and
43.70 dB at 512x512 (measured against the pixels that went into the compressor in each case; the
two images differ, so the figures are not a like-for-like quality comparison of the resize). It
replaced `ru: label.jpg` (33.12 dB) in the worst five. The other DXT5 alpha channels measure
46-49 dB. These are quality figures of the DXT step only
(the same textures through Pillow's own DDS writer, as an outside yardstick, came out 2-3 dB lower).
Nothing here was seen on the Vita: how the textures look, whether vitaGL accepts the mip tail
(2x2 and 1x1 levels as single 4x4 blocks) and the filtering cost are untested until the engine
renders them.

### Audio (M2 step 3)

Decisions: D-121 (split and tools), D-128 (names, `pcm` format and filter; **Proposed**, the owner
has not accepted it yet).

All 110 shipped sounds (every `.ogg` the inventory marks as used) are loaded by `game.bb` with
`LoadSound` or `Load3DSound`: 113 load sites, 112 distinct (file, mode) uses (`tools/assets/
sounds.py` derives them, the way `uses.py` does for textures). Each use is one entry: 112 in the
English set (`menu` + `game` + `en`), 112 in the Russian set (`ru` replaces `en`), 134 over the
four packs, of which 57 are `pcm` (decoded, 5.0 s or less) and 77 are `ogg` (the original bytes).
`python3 tools/assets sounds` prints the table of every entry from `manifest.json`.

#### Streamed music (D-176)

Ten of the `ogg` sounds of `game.pak` are `ogg_stream` entries instead (type 6; 10.99 MiB, 6.4 minutes; the same bytes, the same `<path>.2d` names,
so `LoadSound` finds them as before): `sfx/music/{the_beginning, deep_hell, ice_demon, elevator, gathering_darkness, escape, last_seconds_of_life, ending}.ogg.2d`,
`sfx/events/ambient_cave.ogg.2d` (the cave's music channel) and `sfx/events/chase.ogg.2d`. `tools/assets/music_streams.py` lists them with the line of
`game.bb` that uses each, and the build stops if a listed sound is 3D, in a language pack, not 44.1 kHz or shorter than 20 s. The English set is then 112 sounds:
49 `pcm` (11.69 MiB), 53 `ogg` (9.66 MiB, in RAM) and 10 `ogg_stream` (10.99 MiB, on the card only). A 3D sound, a voice line, a radio line and
every sound of a language pack stay in RAM (D-176 item 1 gives the reason for each group).

#### How the original loads them (verified in the Blitz3D source)

| Fact | Source |
|---|---|
| `LoadSound` and `Load3DSound` both call `gxAudio::loadSound(file, use3d)`; `Load3DSound` exists only in the PRO runtime. | `bbaudio.cpp:13-25, 105-109, 139-141` |
| **`flags = FSOUND_NORMAL \| (use3d ? FSOUND_FORCEMONO : FSOUND_2D)`**, then `FSOUND_Sample_Load(FSOUND_FREE, file, flags, 0, 0)`. A 3D sound is therefore loaded with FMOD's force-mono flag; a 2D sound keeps its channels. The whole file is decoded into memory (a *sample*, not a stream). | `gxaudio.cpp:215-224` |
| `PlaySound` plays the sample on a free channel; `EmitSound` plays it paused on a free channel, sets the channel's 3D position and velocity, then unpauses; the entity updates the channel's position while it plays. | `gxsound.cpp:22-30`, `gxaudio.cpp:194-206`, `object.cpp:143-160`, `bbblitz3d.cpp:1331-1337` |
| `LoopSound` sets the loop mode **of the sample** (all later channels loop). | `gxsound.cpp:32-34`, `bbaudio.cpp:33-37` |
| `SoundVolume` / `ChannelVolume` set default or channel volume 0..1 (x255). The mixer runs at 44.1 kHz. | `gxsound.cpp:41-44`, `gxaudio.cpp:24-26`, `gxruntime.cpp:678` |
| Music is not special: `game.bb` never calls `PlayMusic`/`StreamSound`; every track is a `LoadSound` sample played with `PlaySound` and looped with `LoopSound` (`game.bb:1012, 1016, 2983, 4054, 4131`). | `game.bb:579-584, 602-604` |

What the repository cannot show: FMOD 3 itself (`fmod.dll`, headers and documentation are not in
`reference/`). `FSOUND_FORCEMONO` is passed for every `Load3DSound`, and only for those
(`gxaudio.cpp:217`, proven); that FMOD then mixes a stereo file down to mono when it loads it
(and with which weights) is FMOD 3's documented behaviour and was not checked here. The converter
uses the plain average (L+R)/2, as the task and plan 12.2 specify.

#### Findings that matter for the engine

* **A file can be loaded both ways.** `SFX/Monsters/dontlook.ogg` and `dontlook_reverb.ogg` are
  loaded by `LoadSound` (`game.bb:557-558`) and by `Load3DSound` (`585-586`): one entry per use.
  The original only ever plays the 2D copies; `SoundSFX` and `SoundSFXReverb` (the 3D copies) are never
  used (`game.bb:3371-3372, 3417-3418, 4065`); the port emits them at 3371-3372 and 3417-3418 (OB-011, D-181). They ship because the inventory marks the files as
  used; all four files are above 5 s, so the extra entries are two more copies of Ogg bytes (0.16
  MiB English, 0.30 MiB Russian).
* **The load command decides, not the play command.** Eight 2D-loaded sounds are played with
  `EmitSound` (`StoneSFX`, `NoSFX`, `BreathSFX`, `RoarSFX`, `columnmoveSFX`, `eyekillerSFX`,
  `DontlookSFX`, `DontlookSFXReverb`; e.g. `game.bb:2147, 3371-3372, 3477, 3959, 4560, 4834,
  5170`), and one 3D-loaded sound is played with `PlaySound` (`loudstepsound`, `game.bb:4872`).
  The converter follows the load command (that is what the Blitz source does with the file). The
  original sets the volume by hand next to two of those `EmitSound` calls
  (`ChannelVolume(SoundChannel, 25.0/(dist*dist))`, `game.bb:3373-3376, 3419-3422`), which
  suggests the developer attenuated by distance himself; whether FMOD 3 positions a channel of a
  2D-flagged sample at all is not shown by the repository (see ORIGINAL_BUGS.md).
* **3D sounds above 5 s stay stereo.** 26 Ogg entries are 3D: 13 of them are stereo
  (10 ambients, `radiomusic.ogg` at 22.05 kHz stereo, and the two Russian `dontlook*` files). The
  original's mono down-mix of these cannot be baked into Ogg bytes; the engine has to play them as
  mono (or the owner decides to convert them: not done, "never re-encode Vorbis").
* **One sound is not the original's (D-190).** `radiomusic.ogg.3d` is made from `assets/sfx/radio_music.ogg` (`tools/assets/port_sounds.py`; the
  original is a commercial song): the same name, format and frame count, 1,591,871 bytes instead of 1,595,985. The manifest entry has a `replacement` text.
* **Dynamic names.** `"SFX\Radio\radio"+(i+1)+".ogg"` becomes the glob `radio*.ogg` in the
  inventory, which also matches `radioEnding.ogg` and `radioMusic.ogg` (they are loaded by their
  own lines). `sounds.py` reads the glued expression from the source line, requires it to be a
  loop counter, and lets `*` stand for digits only; anything else stops the build.
* **Missing files stay missing.** `act_radio6.ogg` (`game.bb:556`) and `transision.ogg` (`593`)
  have no entry. A shipped file no load site reaches, or a sound reached by any other command,
  stops the build.

#### Entries and names

Names follow D-125 (`.t<flags>` / `.img` for textures): the normalised path plus the load mode,
**`<path>.2d`** for `LoadSound`, **`<path>.3d`** for `Load3DSound`, one entry per distinct use of a
file: `sfx/player/step1.ogg.3d`, `sfx/button.ogg.2d`, `sfx/monsters/dontlook.ogg.2d` and
`.3d`. The suffix applies to `pcm` and to `ogg` entries alike, so the engine looks up
`normalise(path) + (".3d" if Load3DSound else ".2d")` and the TOC type says what it found. A plain
`<path>.ogg` name would not work: the *language* can change the type of a path
(`sfx/radio/radio2.ogg` is 5.34 s in English, so Ogg, and 4.05 s in Russian, so `pcm`;
`goright.ogg` likewise), and the engine would have to try two names. Ogg bytes are stored once per
use (two files, small).

#### Short sounds: `pcm` (type 2)

A sound of **5.0 s or less** (decoded frames <= 5 x its sample rate, counted from what ffmpeg
outputs) becomes `pcm`; anything longer is stored as the original Ogg file, never re-encoded
(`group` `medium`, or `music` above 20 s; 17 tracks, 19.35 min, the plan's "17 tracks, 19.3 min";
the group only labels the report). For all 130 shipped Ogg files (English and Russian), ffmpeg's
frame count equals the final granule position stored in the Ogg stream and the first granule is
0 (a test checks this), so no file loses or gains frames at the 5 s line. The closest are
`ru/ambient31.ogg` (220,487 frames, 13 under the limit, `pcm`) and `ru/radio3.ogg` (5.135 s, Ogg).

Entry body, little endian. The TOC carries `meta0` = frame count and `meta1` = sample rate.

| Offset | Field |
|---|---|
| 0 | `u32` sample rate of the samples (always 44100 so far) |
| 4 | `u32` frame count (one frame = one sample per channel) |
| 8 | `u8` channels of the samples (1 or 2) |
| 9 | `u8` sample format: 0 = signed 16-bit little endian, interleaved (only value defined) |
| 10 | `u16` channels of the source Ogg (1 or 2; differs from byte 8 for a stereo file loaded 3D) |
| 12 | `u32` sample rate of the source Ogg (22050, 44100 or 48000) |
| 16 | frames x channels `i16` samples, L R L R ... |

The size of an entry is exactly `16 + frames x channels x 2`; a reader checks it.

Conversion (`tools/assets/audio.py`; `python3 tools/assets build` runs it, no other tool):

1. **Decode** with `ffmpeg -fflags +bitexact -flags:a +bitexact -i f.ogg -map 0:a:0 -f f32le
   -acodec pcm_f32le -`, keeping the native rate and channels (read with `ffprobe`). Any decoder
   message on stderr, a non-zero exit, a codec that is not Vorbis or more than 2 channels stops the
   build.
2. **Down-mix** (3D use of a stereo file only): mono = (L + R) / 2, in double. 2D sounds keep
   their channels.
3. **Resample** 48 kHz and 22.05 kHz to 44.1 kHz (44.1 kHz is left alone) with a polyphase
   windowed-sinc filter (below). Frame count: `round_half_up(n x 44100 / rate)` in integers: exactly
   2n for 22.05 kHz, `round(n x 147 / 160)` for 48 kHz.
4. **Quantise** to int16: `round(x x 32768)`, half to even, clipped to [-32768, 32767], no dither.
   (+1.0 clips to 32767; -1.0 is exactly -32768.) The number of clipped samples is recorded as
   `clipped`.

*The resampler.* Linear interpolation is not enough (measured with a plain linear-interpolation
resampler, tones of amplitude 1): it has no stop band and a drooping pass band. A 23 kHz tone in a
48 kHz file folds back to 21.1 kHz at -7.1 dB, 19 kHz comes out 4.7 dB low and 10 kHz 1.3 dB low;
an 8 kHz tone in a 22.05 kHz file comes out 3.0 dB low with its image at 14.05 kHz only 7.7 dB
below it. The filter is a
Kaiser-windowed sinc, `h(x) = 2 fc sinc(2 fc x) w(x / W)`, with beta = 9 (stop band about -90 dB),
W = 64 input samples either side (128 taps), evaluated at the exact sub-sample position of each
output frame (the rates are rational, 147/160 and 2/1, so there are 147 and 2 phases, each a
separate set of taps). The transition band of that window is (A-8)/(2.285 x 2 x 2pi x W) of the
input rate: 2.1 kHz at 48 kHz, 1.0 kHz at 22.05 kHz. The cut-off `fc` is chosen so that the stop
band **starts at the lower of the two Nyquist frequencies** (22.05 kHz for 48 kHz input, 11.025 kHz
for 22.05 kHz input): nothing aliases or images. Measured response of the taps (several sub-sample
phases): flat to within 0.001 dB up to 19.9 kHz (48 kHz input) and 10.0 kHz (22.05 kHz input),
-6.02 dB at the cut-off (20.98 kHz and 10.53 kHz), at least 86 dB down at 22.05 kHz and 101 dB at
23 kHz (48 kHz input), at least 81 dB down at 11.025 kHz (22.05 kHz input). Each
phase is normalised so its taps sum to exactly 1 (DC passes unchanged at every phase) and the
taps are rounded to a 2^-32 grid so the few `sin` calls cannot give a different byte on another
C library. Input outside the file counts as silence and the filter is symmetric, so there is no
delay: output frame 0 is centred on input frame 0, and the first and last 64 input samples fade
as the window slides over the edge (the same as ffmpeg's resampler). All sums are `math.fsum`
(Python's plain `sum` changed in 3.12, `fsum` is exact on every version). Cost: 128 multiply-adds
per output frame, about 40 microseconds of Python each.

*What could be wrong with a short sound, and how it was measured.* `tests/test_audio.py`: DC and a
1 kHz sine keep their level (error below 5e-5 = -86 dB re full scale, level within 0.001 dB, on
both rates), 23 kHz at 48 kHz is removed (below 1e-4), 19 kHz passes (within 0.01 dB), nothing
leaves the int16 range. `python3 tests/audio_report.py` (test only, never part of the build) compares every
`pcm` entry with an independent conversion by ffmpeg itself (`-ar 44100`, and
`pan=mono|c0=0.5*c0+0.5*c1` for 3D), clipped to the int16 range, as SNR in dB.

#### Determinism and the ffmpeg version

The manifest records `tools.ffmpeg` (program version and the three libraries that decide the
samples: `6.1.1-3ubuntu5`, libavcodec `60.31.102`, libavformat `60.16.100`, libavutil
`58.29.100`), `tools.converters.audio` (1) and `tools.pipeline` (3). **The ffmpeg version is part of
the cache key: a different ffmpeg build is a different tool version, and may decode to different
samples.** With the version used here, two full runs (`--jobs 4` and `--jobs 1`) give identical
bytes in all four packs and the manifest, and ffmpeg's own thread count (`-threads 1` vs `4`)
does not change a single decoded byte of the 130 files. Whether another ffmpeg release (for
instance the one in the owner's WSL, if it differs) decodes the same bytes was **not tested**: only
one ffmpeg exists in this environment. Vorbis decoding is a fixed algorithm, so identical
output is likely but not guaranteed (the float output of a different libavcodec could differ in
the last bit and change a rounding).

#### Measured (M2 step 3, 2026-12-02; ffmpeg 6.1.1, Python 3.13)

Entries by language set (the English set is `menu` + `game` + `en`, the Russian `menu` + `game` +
`ru`; stored bytes, not 4 KiB aligned) against plan 12.2:

| Group | English set | Russian set | Plan 12.2 |
|---|---:|---:|---|
| Short SFX, `pcm` (<= 5.0 s) | 49 entries, 11.69 MiB, 1.9 min | 51, 13.85 MiB, 2.1 min | about 12 MiB (11.7 MiB) |
| Medium SFX, Ogg (> 5 s, <= 20 s) | 46, 5.52 MiB, 7.2 min | 44, 5.15 MiB, 7.0 min | about 20.5 MiB (61 files) |
| Music, Ogg (> 20 s) | 17, 15.14 MiB, 19.35 min | 17, 15.05 MiB, 19.4 min | about 15.1 MiB (17 tracks, 19.3 min) |

Short and music match the plan. **Medium does not, and the plan's figure cannot be Ogg bytes:** the
110 used `.ogg` files of the English game total 22.1 MiB, and the music alone is 15.1 MiB, so every
other sound together is 7.0 MiB at most. The count (61) does not match either (the English set
has 46 medium sound uses, 44 files). Per pack (stored sound bytes; the pack file is bigger because
every entry is padded to 4 KiB):

| Pack | Short `pcm` | Medium Ogg | Music Ogg | Pack file (all types) |
|---|---:|---:|---:|---:|
| `menu.pak` | 0.17 MiB | | | 0.18 MiB |
| `game.pak` | 9.50 MiB (42) | 3.55 MiB (33) | 13.63 MiB (14) | 45.22 MiB |
| `en.pak` | 2.02 MiB (6) | 1.97 MiB (13) | 1.52 MiB (3) | 7.28 MiB |
| `ru.pak` | 4.19 MiB (8) | 1.60 MiB (11) | 1.43 MiB (3) | 8.98 MiB |

Full run, `python3 tools/assets build` (231 entries: 47 texture, 134 sound, the rest unconverted):
**29.3 s** with `--jobs 4` on 4 cores, 105 s with `--jobs 1`. The 57 `pcm` entries by source: 27
at 44.1 kHz that are only rounded to int16 (12 mono, 15 stereo), 9 stereo 44.1 kHz files
down-mixed to mono for 3D use, and 21 resampled from 48 kHz (20 mono 3D footsteps and similar, 1
stereo 2D `damage.ogg`).
Seven entries clip (a Vorbis decoder overshoots full scale; int16 cannot hold it, and FMOD would
clip the same samples): `death.ogg.2d` 7261, `horror6.ogg.2d` 8487, `damage.ogg.2d` 764,
`step1.ogg.3d` (monsters) 64, `behind.ogg.2d` 59, `stone.ogg.2d` 20, `ambient1.ogg.3d` 16.

SNR against ffmpeg's own conversion (`python3 tests/audio_report.py`, 57 `pcm` entries, reference
clipped to the int16 range): **median 71.8 dB, mean 73.2 dB**. Worst five: `breath3.ogg.2d`
61.5 dB, `button.ogg.2d` 62.9, `fireout.ogg.2d` 63.1, `run8.ogg.3d` 65.2, `step4.ogg.3d`
(player) 65.3. The three lowest are 44.1 kHz entries that are only quantised: their SNR *is* the
int16 limit of that quiet sound (the `limit` column of the report is the SNR of the same
reference merely rounded to int16, and they sit exactly on it). The 21 resampled entries
(median 66.5 dB, worst 65.2 dB) are 0.01 to 2.2 dB below their own int16 limit, i.e. the
difference between the two resamplers is below the int16 noise floor of the sounds. The frame
counts of the 21 resampled entries differ from ffmpeg's by at most one frame (our rule rounds
halves up, swresample's rounds differently).
None of this was heard: how the sounds sound, the mix levels and the cost of the mixer on the
Vita are untested until the engine plays them.

### Static meshes (M2 step 4)

Decision: D-129 (Accepted; it builds on D-012, D-107, D-125, D-126). Entry version 2 since step 5
(the header's last field is the skin offset, 0 here; vertex flag 4; "Skinned mesh"). Code: `tools/assets/
xfile.py` (the `.x` text reader), `tools/assets/mesh.py` (the loaders, `LoadMesh` collapse, entry
writer), `cli.py` (jobs, texture links). Tests: `tests/test_mesh.py`, the independent reader
`tests/mesh_reader.py`, and `python3 tests/mesh_report.py` (re-reads a finished build).

**What converts:** the 48 model files `game.bb` loads (47 `LoadMesh`, one `LoadAnimMesh`; the
tool derives them from the call sites, `mesh.collect_uses`): `GFX/map*.x`, `map_*.x`,
`mapending*.x`, `mapnothing.x`, `ending.x`, `act_maze.x`, `elevator.x`, `endingScene.b3d`
(`game.bb:2221-2268`) and `GFX/map/radio.x` (`5174`), which are `LoadMesh`; and
`GFX/map/spider.x`, which is `LoadAnimMesh` (`4428`). `npc/mental.b3d` (skinned, `LoadAnimMesh` at
`2018`) is step 5, below. A model file reached by any other command, a `.x` with animation data,
or a `.b3d` with bones or keys that is loaded with `LoadMesh` stops the build (D-015). `server.bb` is not read
(D-104). The 15 unused model files (13 `.x`/`.b3d` in plan 13, `GFX/map/Door.3ds`, `GFX/npc/player.b3d`) are not shipped.

#### How the original loads them (verified in the Blitz3D source)

| Fact | Source |
|---|---|
| `LoadMesh` = `loadEntity(file, HINT_COLLAPSE)` and then `collapseMesh` into one new `MeshModel`. `loadEntity` lower-cases the name, picks the loader by extension, sets the texture search folder to the model's folder and gets the conversion matrix from `loader_mat_map[ext]`. `LoadAnimMesh` is the same with hint 0 and keeps the entity tree. The game never calls `LoaderMatrix`. | `bbblitz3d.cpp:149-166, 551-571` |
| `x` has the identity matrix (so `conv` is off and **no triangle is flipped**: `.x` winding and axes are what the file says); `3ds` swaps Y and Z; `b3d` has no matrix and ignores it. | `bbblitz3d.cpp:1940-1941`, `loader_x.cpp:372-377`, `loader_b3d.cpp:318` |
| **`collapseMesh`** walks the tree **children first** (first child, each one depth first, then the next child), then the node itself: the node's mesh is transformed by its world transform and `add`ed to the new mesh. | `bbblitz3d.cpp:168-179` |
| `Rep::add`: for every source surface, `findSurface` (an *equal* brush) or a new surface at the end; the **triangles are appended first** with their indices shifted by the surface's vertex count, then the vertices. `Rep::transform`: every vertex `t*v`. | `meshmodel.cpp:51-71, 73-84` |
| `.x` is read by Microsoft's DXFile library, which Blitz asks for objects of the D3DRM templates. Only `Mesh`, `Frame`, `FrameTransformMatrix`, `MeshMaterialList`, `Material`, `TextureFilename`, `MeshTextureCoords`, `MeshVertexColors`, `MeshNormals` and `AnimationSet` matter; everything else (`Header`, skin templates, ...) is skipped. | `loader_x.cpp:332-370` |
| `parseMesh`: vertices as written (no conversion); a face with `n >= 3` indices becomes the **fan** `(v0, v[j-1], v[j])` for `j = 2..n-1`, flipped only if `flip_tris`; `MeshTextureCoords` sets **both** UV sets to the same value (only if its count equals the vertex count); `MeshVertexColors` `int(c*255)` truncated; no material list gives one default brush. | `loader_x.cpp:200-216, 233-254, 271-284` |
| `parseMaterial`: brush colour from the material, alpha only if it is non-zero, texture `Texture(name, 0)` and then the colour is **forced to (1,1,1)**. A material in a list may be nested or a `{ name }` reference. | `loader_x.cpp:119-147, 149-177` |
| `parseFrame`: a `FrameTransformMatrix` becomes `Entity::setLocalTform`, which keeps **position, the row lengths as scale, and `matrixQuat` of the orthogonalised matrix as rotation**; the matrix is rebuilt from those (`getLocalTform`). A reflection (determinant -1) cannot survive this. Children are appended in file order. | `loader_x.cpp:291-330`, `entity.cpp:75-93, 145-155`, `geom.h:327-331, 526-556` |
| `MeshLoader::endMesh`: triangles are grouped in a `std::map<Brush, ...>`; for each brush **in map order** the surface is found (`findSurface`) or created, and vertices are added **in the order triangles first use them** (one copy per surface, nothing welded, unused vertices are not copied). | `meshloader.cpp:45-81, 83-130`, `meshmodel.cpp:35-42` |
| `Brush::operator<` is `memcmp` of the whole `gxScene::RenderState`: colour, shininess, alpha, **effective** blend and fx, then per texture slot **canvas pointer**, matrix pointer, blend, flags. Equal brushes (same colour, blend, fx, same cached canvas) are the same surface. | `brush.cpp:209-211`, `gxscene.h:67-76` |
| A canvas is cached per (full lower-cased file name, flags): the file is looked up as *model folder + lower-cased base name*, so a directory stored in the model is ignored. | `cachedtexture.cpp:97-127` |
| Surface triangles are `unsigned short`: more than 65535 vertices in a surface would wrap silently. | `surface.h:29-31` |
| `.b3d`: `TEXS` entries (name, flags, blend, position, scale, rotation; `Texture(name, flags & 0xffff)`, flag `0x10000` sets `TEX_COORDS2`), `BRUS` entries (colour, alpha, shininess, blend, fx, texture ids), `VRTS` (optional normals, optional colour, 0-8 UV sets of 1-4 floats, **sets 0 and 1 kept**), `TRIS` (brush id and triangles), `NODE` tree (position, scale, rotation quaternion, optional `MESH`). No conversion. | `loader_b3d.cpp:92-182, 248-316` |
| `LoadAnimMesh` of a `.x` also reads `AnimationSet`s (only when not collapsing) and gives every entity an `Animator`; `spider.x` has none. | `loader_x.cpp:358-364`, `bbblitz3d.cpp:562-571` |
| `CopyMesh` makes a new `MeshModel` and `add`s the source (same `findSurface` merging, same order). | `bbblitz3d.cpp:598-605` |

**What the game gets from `LoadMesh`: one mesh built from the nodes in `collapseMesh` order (the
first child's subtree, ..., the last child's subtree, then the root's own meshes); within a node
surfaces come in brush order, within a surface vertices and triangles in the order above.** That
is what the entry stores; the only transform applied is each node's world transform.

#### Surface order: the original's own order is not a function of the files

`std::map<Brush, ...>` orders brushes by `memcmp`, and the brush's texture slot holds a
`gxCanvas*`, a heap address. For every shipped model the brushes differ **only** in that pointer
(all 132 surfaces have colour white, alpha 1, blend 0, fx 0; only the textures differ), so the
order of the surfaces of a loaded mesh in the original depends on where the heap placed the
canvases, in bytes compared lowest byte first. It cannot be recovered, and it can differ between
runs and PCs. What it can change in the game: the draw order of opaque surfaces (no visible
effect) and the order of triangles in the collision tree (`MeshCollider` splits at the median
with `multimap` order, so only ties on the split axis are affected; a collision or pick that
hits two triangles at the same distance may pick the other one). **D-129 fixes one order:** the
canvas pointer is replaced by the *creation rank of the canvas in the file* (materials in the
order of their first appearance in a material list, or `TEXS` order for a `.b3d`), big endian so
that `memcmp` orders it numerically; every other field is compared as in the original. For the
shipped files this means: **surfaces are in the order of the material list of the file** (for
the two-slot `endingScene` brushes: first by the first texture, then by the lightmap).

#### Output: entry type `mesh` (4)

Names: `<normalised path>.m` for what `LoadMesh` returns (one collapsed mesh, `gfx/map5.x.m`) and
`<path>.h` for what `LoadAnimMesh` returns (hierarchy kept, `gfx/map/spider.x.h`); the engine
looks up `normalise(path) + (".m" or ".h")` according to the command, like the `.2d` / `.3d` of
sounds. Meshes are language neutral, so all 48 are in `game.pak`. TOC `meta0` / `meta1` = vertex
count and triangle count. The pack stores the entry uncompressed. Little endian, every table and
block 4-byte aligned, all offsets from the start of the entry:

| Part | Layout |
|---|---|
| Header, 48 bytes | `'VMSH'`, u16 version (**2**; 1 in step 4, same layout), u16 load kind (0 collapsed, 1 hierarchy), u16 node count, u16 surface count, u32 vertex count, u32 triangle count, u32 node table offset (48), u32 surface table offset, u32 string table offset, u32 string table size, u32 data offset, u32 total size (= entry size), u32 skin section offset (0 = none, see "Skinned mesh") |
| Node, 52 bytes each | i16 parent (-1 for the root; a parent always has a smaller index), u16 first surface, u16 surface count, u16 name length, u32 name offset (into the strings), f32 position[3], f32 scale[3], f32 rotation w, x, y, z. The values are what Blitz's `Entity` holds after loading (see `parseFrame` above). A collapsed mesh has one node (empty name, identity); a hierarchy has the root `MeshModel`, then every frame depth first in file order. Surfaces belong to nodes in consecutive ranges. |
| Surface, 56 bytes each | u32 vertex count, u32 triangle count, u32 vertex block offset, u32 index block offset, u8 r g b a (brush colour and alpha, `round(x*255)`), u8 blend (**effective** `Brush::getBlend`: 0 replace, 1 alpha, 2 multiply, 3 add), u8 vertex flags (1 vertex colours stored, 2 UV set 1 stored, 4 skin data stored), u16 fx (the brush fx with the alpha-test bit `0x2000` set by a masked texture 0, as `getBlend` leaves it), u8 texture count (0-2), then two texture records of 12 bytes: u32 name offset, u16 name length, u8 slot, u8 texture blend (`gxScene` blend of the texture, 2 = multiply), u16 texture flags (1 = `TEX_COORDS2`, the second UV set), u16 zero; unused records are zero. |
| Strings | ASCII, not NUL terminated, padded to 4: node names and **texture entry names** (`gfx/brickwall.jpg.t9`, `gfx/endingscene_lightmap0.jpg.t57`: the packed name with the effective flags of D-125) |
| Per surface, in order | the vertex block, then the index block (u16 triangles, `3 x u16` each, **in Blitz order**, padded with zeros to 4 bytes) |
| Vertex | f32 x, y, z, f32 u, v (UV set 0), then u8 r g b a **only if the surface has a vertex that is not white** (flag 1), then f32 u, v (UV set 1) **only if a texture of the surface uses `TEX_COORDS2`** (flag 2), then 4 x u8 bone numbers and 4 x u8 weights **only in a skinned entry** (flag 4). Stride 20, 24, 28 or 32, plus 8 when skinned. |

Texture links: every texture a surface names must be an existing entry **with the flags Blitz
uses for a brush texture** (`.x`: 0, so `.t9`; `.b3d`: the `TEXS` flags `& 0xffff`, so `0x10031`
gives `.t57`; `uses.effective_flags`), looked up in the packs of the texture converter. A missing
one stops the build. The only exception is a texture file that does not exist at all (`mental.b3d`
-> `mental.png`, which the game replaces with `EntityTexture`): Blitz makes a texture without
frames of it and the brush has no texture in that slot, so the entry stores none (see "Skinned
mesh", Texture). 17 distinct texture entries are named by the 49 meshes (`manifest.json`,
`textures`).

**No normals.** The game has no lights: there is no `CreateLight` in `game.bb`, `server.bb`,
`dreamfilter.bb` or `bumpmapping.bb`; every light is `AmbientLight` (42 uses in `game.bb`), and
`LightMesh`, `EntityShininess`, `UpdateNormals`, `FlipMesh` and `LoaderMatrix` are never called.
Direct3D's ambient term does not use normals. The only other users of normals in Blitz's renderer
are specular highlights (`shininess > 0`, `gxscene.cpp:423`) and sphere / cube texture mapping
(texture flags 64 / 128, `gxscene.cpp:145-165`); no model has a brush with shininess (the
converter stops if one has) and `uses.effective_flags` already rejects those texture flags. A
`.b3d` that stores normals has them read and dropped (`endingScene` stores none; the original
computes them with `updateNormals`).

**Collision.** Blitz does not build a collision mesh at `EntityType`: that only stores the type
(`object.cpp:44-46`, `bbblitz3d.cpp:1693-1703`). `MeshModel::getCollider` builds the `MeshCollider`
lazily on the first `collide` / `intersects` call (`meshmodel.cpp:133-160, 315-321`), from the
mesh as it is then: **for every surface in order, for every triangle in order, one collision
triangle** with indices shifted by the number of vertices of the earlier surfaces, vertex
coordinates from the surface vertices in order (each surface's vertices are appended after the
previous surface's), the triangle remembering `(surface, index)`; the tree is then built by
`MeshCollider::createNode` (`meshcollider.cpp:35-48, 121-165`, leaves of up to 16 triangles,
median split along the longest axis of a `multimap` ordered by triangle centre). **The engine
builds exactly that list from the same entry**: the entry holds each surface's vertices and
triangles in Blitz order and count (nothing welded, reordered or dropped), so no second copy is
stored. `tests/mesh_reader.py::collision_triangles` is that loop. The model's `(surface, index)`
pair is what Blitz's `CollisionSurface` / `CollisionTriangle` / `PickedSurface` / `PickedTriangle`
return; the game uses none of them (`grep`; it uses `EntityPickMode room\mesh, 2` at `2046` and
one `LinePick` at `5467`; method 2 is the polygon test through the same collider, `world.cpp:132-134`), but the numbering is preserved.
One copy per floor is made by `CreateFloor` (`CopyMesh`, `game.bb:2044`); whether the port shares
one collider between the copies is an engine decision (plan 9).

#### Deliberate differences (D-126, `DEVIATION(D-129)`)

| Difference | Why the player cannot notice |
|---|---|
| Surface order is one fixed rule instead of heap-pointer order (above). | The original's order is itself arbitrary; see above for what it can affect. |
| Normals are not stored (and not computed). | No lights; no specular; no sphere mapping (above). |
| Brush colour and alpha as RGBA8 (`round(x*255)`) instead of floats. | Shipped values are 1.0 (white) and 1.0 everywhere, so the stored colour is 255 255 255 255; a colour that is not representable would round by at most 1/510. The blend that depends on `alpha < 1` is computed from the float before it is rounded. |
| UV set 1 only where a texture selects it; vertex colours only where one is not white. `.x` UV set 1 is a copy of set 0 (`loader_x.cpp:240-241`) and is dropped. | Nothing reads a set that no texture selects. Only `endingScene.b3d` stores set 1. No shipped model has a vertex colour. |
| Frame transforms and coordinates are computed in Python with IEEE single precision after every operation, not in the original's compiled code (x87 or SSE, unknown). Decimal text in a `.x` is read as a double and rounded to single (DXFile's own text conversion is not in `reference/`). | Same operations in the same order; a result can differ from the original's in the last bit at most. Vertices that go through the identity transform (all but `spider.x`) are exact. |
| `.x` type names are matched case-insensitively (`TextureFileName` in the DeleD files is the D3DRM `TextureFilename`). | **Assumption, not verifiable here** (DXFile is not in `reference/`): the game shows textured walls, so the original must have accepted that spelling. If DXFile did not, those brushes would be white without texture; the owner would know from the PC game. |

#### Findings

* **`spider.x` is static but has a hierarchy** (`LoadAnimMesh`, `game.bb:4428`): `Root` >
  `Spider_Armature` > `Spider`, the mesh (4,308 vertices, 2,136 triangles, one brush) in the
  innermost frame; **no `AnimationSet`**, no skin weights. The game only moves, rotates and scales the whole entity
  (`4430-4436`), never a child. The entry keeps the four nodes (root, three frames) with
  the transforms Blitz holds after loading; the vertices stay in the mesh's own space. The root
  frame's matrix is `[1 0 0; 0 0 1; 0 1 0]` (swaps Y and Z, determinant -1, a Blender export): Blitz's
  `setLocalTform` turns it into the rotation `(w 0, x 0, y .7071, z .7071)`, which maps
  `(x, y, z)` to `(-x, z, y)`, not to `(x, z, y)`. So the spider the player sees is the
  X-mirror of the exported shape and, being a rotation and not a reflection, its triangles keep
  their file winding. The converter reproduces this exactly (test: against a double precision
  evaluation, relative error 2.5e-7). Whether it looks right in the original was not checked; see ORIGINAL_BUGS.md ("not logged").
* **47,438 vertices in the 47 `.x` files, not 128k** (plan 12.3 said about 128,000, largest `map20.x` at 8,972; nothing in the
  files reproduces those: `map20.x` has 2,989 vertices and its largest surface 1,279). The stored
  meshes hold 52,105 vertices (the 47 `.x` files 47,442, `endingScene.b3d` 4,663). The 47,442
  are net +4 against the sources' 47,438: a vertex used by two brushes is copied into both
  surfaces, and vertices no triangle uses are dropped.
* **Faces are not all triangles**: the 47 `.x` files have 6,359 quads and 3,402 faces with five
  or more vertices, which the fan split turns into triangles (`loader_x.cpp:279-283`); it is only
  correct for convex faces, and the original does the same.
* **Several top-level `Mesh` objects** in the DeleD files (one per editor object: 2 in most room
  files, 11 in `ending.x`, several named `Mesh1`); equal brushes merge into one surface across
  them (`endMesh` `findSurface`), the later object's vertices after the earlier one's.
* **A material name is used twice** (`concretefloor` in `map5.x`, for example): both definitions
  are identical; the converter resolves a reference by name and stops if two *different*
  materials share a name.
* **`radio.x`'s material colour is black** (0,0,0) with a texture: the texture forces white
  (`loader_x.cpp:139`), so it is a white brush.
* **No shipped model has a vertex colour, an alpha below 1, a masked or transparent texture, a
  texture matrix, a bone or an animation key.** All 132 surfaces are opaque white brushes with
  one texture (`.x`) or a texture and a lightmap on UV set 1 (`endingScene.b3d`, 17 surfaces).
* `GFX/mapnothing.x` is an empty mesh (0 vertices): a valid entry with no surfaces (100 bytes).
* Not models, but meshes the game builds itself: `CreateCube` (door at `game.bb:2273`, label
  `2281`, floor sign `2100`, `2123`), `CreateSprite` (vignette `663`, glimpses `2131`) and
  `CreatePivot`s. They are engine primitives, not converted.

#### Determinism and checks

Same input, same Python: identical bytes for any `--jobs` (a test converts the real tree with
one and three processes; a full build with `--jobs 4` and `--jobs 1` gave identical packs and
manifest). The independent reader (`tests/mesh_reader.py`, shares no code with the converter)
checks header, sizes, alignment, parent order, padding, index range, finite floats, string ranges,
texture links and the TOC counts, for every shipped entry; a second test re-reads the source text
with a regex (no `xfile.py`) and compares the multiset of position triples of every triangle of
the 46 frame-free `.x` files (27,233 triangles) with the entry.

#### Measured (M2 step 4, 2026-12-02; Python 3.13)

48 entries, **1,288,416 bytes (1.23 MiB)**: vertex data 1,079,404 bytes, index data 193,092
bytes (6 bytes per triangle), tables and strings the rest. 52,105 vertices, 32,182 triangles,
132 surfaces; the largest mesh is `endingScene.b3d` (4,663 vertices; `spider.x` 4,308; the largest
room `map20.x` 2,989) and the largest surface `spider.x` with 4,308 vertices (no surface comes
near 65,535). As GPU data this is 1.0 MiB of vertices and 0.2 MiB of indices (plan 12.3: 3-4 MiB;
see the correction there); the collision input is the 0.6 MiB of positions plus the same indices
for one copy of every model. The pack file `game.pak` shrank from 45.22 MiB to 40.55 MiB (the raw
`.x` files were 7.3 MiB and are padded to 4 KiB each). Converting the 48 files takes 1.4 s in
one process; a whole `python3 tools/assets build --jobs 4` 29.5 s, `--jobs 1` 103.6 s. Nothing
here was run on a Vita: vertex formats, the draw order of surfaces and the load time are
untested until the engine reads the entries.

### Skinned mesh (M2 step 5)

Decision: D-130 (**Proposed**; it builds on D-012, D-107, D-126, D-129). Code: `tools/assets/
mesh.py` (`_B3D.bone_chunk` / `keys_chunk` / `anim_chunk` / `seqs_chunk` / `build_skin`,
`Loader.add_bone` / `fix_weights`, `pack_skin`, `quantise_weights`). Tests: `tests/test_skin.py`
(a hand-written skinned `.b3d` and the real file), the independent reader `tests/mesh_reader.py`
(skin section included), `tests/skin_pose.py` (the sampling and skinning rules below, in Python,
test only) and `python3 tests/skin_report.py` (re-reads a finished build, prints the numbers and
the bounding box per frame).

**What converts:** `GFX/npc/mental.b3d`, the one skinned model. The game loads it with
`LoadAnimMesh` for every enemy (`game.bb:2018`), so the entry is `gfx/npc/mental.b3d.h`. The text
after it on that line, `;CopyMesh(mentalmesh)`, is a Blitz comment (`;` outside a string starts
one): nothing is copied, and `mentalmesh` (`game.bb:622`) is only the handle of the
`PlayerMesh` that `server.bb:116` loads from the same file at start-up and nothing ever uses (the
port does not need it, D-104). Everything the game does to the entity: `ScaleEntity` 0.15
(`2019`), `EntityTexture enemy\obj, texture` (`2037`), `SetAnimTime` / `AnimTime` through
`Animate2` (`2186-2190`) and `SetAnimTime(…, 0)` (`4760`, `4796`).
`Animate`, `ExtractAnimSeq`, `AddAnimSeq`, `LoadAnimSeq`, `AnimLength` and `AnimSeq` are never
called (grep over the four `.bb` files).

#### How Blitz loads it (verified in the Blitz3D source)

| Fact | Source |
|---|---|
| A `NODE` holds its name, position, scale and rotation quaternion `w x y z`, then chunks in file order. The switch handles `MESH`, `BONE`, `KEYS`, `ANIM` and `NODE`; **any other chunk (here `SEQS`) is skipped unread**. The rotation goes through `setLocalRotation`, which normalises it. | `loader_b3d.cpp:248-296`, `entity.cpp:145-148` |
| `BONE`: the node becomes a `Pivot` appended to the static vector `bones`; the number given to its vertices is `bones.size()` **after** the push, so **bone numbers are 1-based, in the order of the `BONE` chunks in the file** (a parent's `BONE` precedes its children's). Entries are (vertex number, weight) and may name a vertex more than once. | `loader_b3d.cpp:200-224` |
| **At most 4 bones per vertex** (`MAX_SURFACE_BONES`): `addBone` walks the vertex's slots and stops at the first slot that is empty (255) **or whose weight is strictly smaller than the new weight**, shifts the lower slots down and inserts there. So the slots are sorted by weight, largest first; an equal weight goes **behind** the older one; a fifth bone smaller than or equal to all four is **dropped** (returns without inserting). The same bone can occupy several slots. Which slot is dropped never depends on the order of the BONE chunks except for ties. | `meshloader.cpp:49-62`, `surface.h:7, 16-17` |
| **Weights are renormalised** in `endMesh`: for every vertex with at least one bone, `t = 1.0f / (sum of the kept weights)` and **all four** weights are multiplied by `t` (float arithmetic, sum in slot order). A vertex whose kept weights sum to 0 would divide by zero; the converter stops there. A vertex with no bone is left alone (slot 0 = 255). | `meshloader.cpp:85-101` |
| `endMesh` copies a vertex (with its bone data) into the surface the first time a triangle uses it, in triangle order, one copy per surface; **vertices no triangle uses are dropped with their bones**. Nothing is welded. | `meshloader.cpp:102-125` |
| **Skinning at run time:** no bone in slot 0 uses `bones[0]` (the mesh object itself); **exactly one bone (slot 1 empty) uses that bone's matrix and does not read its weight**; two or more add `matrix * position * weight` over the kept slots (normals: cofactor matrix, unused here). | `surface.cpp:127-148` |
| `KEYS`: `flags` 1 position, 2 scale, 4 rotation; per key an `int` frame and, per flag set, 3 / 3 / 4 floats (rotation `w x y z`, **not normalised**). Keys go into three `map<int,Quat>` per node, **a later key at the same frame replaces the earlier one**, and a node may have several `KEYS` chunks, which all add to the same maps. | `loader_b3d.cpp:226-246`, `animation.cpp:9, 50-52, 100-113` |
| `ANIM`: `readInt()` (flags, discarded), `anim_len = readInt()` (frames), `readFloat()` (fps, discarded). **Only the frame count is used.** | `loader_b3d.cpp:277-281` |
| When a mesh node ends and `bones` is not empty: the mesh is inserted at the **front** of `bones`, `new Animator(bones, anim_len)` makes it the animator, `createBones()` runs, `bones` is cleared. So the animator's objects are **`[mesh, bone 1, bone 2, …]`** and the numbers in the vertices index that list. | `loader_b3d.cpp:304-308`, `animator.cpp:26-30` |
| `Animator` with one sequence of `anim_len` frames: `addSeq` moves each object's own `Animation` (its key maps) into the animator and leaves the object an empty one. A node with `KEYS` that is **not** a bone is never in the list, so its keys are never played (the converter stops if it finds one). | `animator.cpp:43-52` |
| **Rest transforms (bind pose):** `createBones` stores `-getWorldTform()` of every object, computed at that moment from the loaded `NODE` transforms (position, scale, rotation; parent chain) - **before** any key is applied. `-Transform` is the matrix inverse by cofactors over the determinant (`1.0f/det` first), then `v = m' * -v`. The mesh is also switched to render in world space. | `meshmodel.cpp:198-209`, `geom.h:296-303, 410-414`, `entity.cpp:75-93` |
| `LoadAnimMesh` then calls `animate(1, 0, 0, 0)`: mode 1, speed 0, seq 0 -> `_time = 0`, `updateAnim()` (every track is sampled at time 0), and because the speed is 0 the mode is set back to 0. **The animator never advances by itself**: `Animator::update` returns at once while `_mode` is 0, and only `SetAnimTime` changes the pose. | `bbblitz3d.cpp:562-572`, `animator.cpp:156-177, 179-181`, `object.cpp:61-69` |
| Each frame the bone matrix is `renderTform(object) * inverseBind(object)`; `RenderWorld` with the default tween 1 uses the world transform. | `meshmodel.cpp:239-247`, `object.cpp:87-92`, `bbblitz3d.cpp:1981` |
| `bbSetAnimTime` -> `Animator::setAnimTime(time, seq)`; `AnimTime` returns `_time`. | `bbblitz3d.cpp:1441-1448, 1495-1499`, `animator.cpp:137-154` |

#### What the converter finds in `mental.b3d`

| | |
|---|---|
| Nodes / bones | 36 nodes; 35 `BONE` chunks (every node except the root `Scene_Root`, which carries the `MESH`). 15 of the bones have no vertices; 20 do. |
| Mesh | 1 surface (brush `Material0`), **3,348 vertices (all used), 5,412 triangles**. Brush colour 0.8, 0.8, 0.8, alpha 1, blend 1, fx 0 (the `.b3d` loader does **not** force the colour to white, unlike `.x`). The file stores normals (flag 1) and one UV set; normals are dropped (D-129). |
| **Influences** | **Every vertex has exactly one bone**: 3,348 `BONE` entries for 3,348 vertices (the largest, `head`, owns 529). **No vertex has more than 4 influences, none loses one, and the weights are never read** (the one-bone path ignores them). The sorting, dropping and renormalisation above are therefore exercised only by the hand-written test file, not by the game's data. |
| Weights | Every weight in the file is 1.0, so every stored weight is 255, 0, 0, 0. |
| Chunks Blitz skips | Two `SEQS` chunks in `Scene_Root`: `Animation` frames 1-300 and `Animation1` frames 301-305 (name, first, last, 0). Recorded in the manifest `notes`, otherwise ignored, as Blitz does. |
| `ANIM` | flags 0, **305 frames**, fps 1.0 (not used by Blitz). One sequence. |
| `KEYS` | 69 chunks: `Skeleton` has one, the other 34 bones have two (frames 1-300, then 301-305). They merge into one track per bone and kind: **1,905 position keys, 1,905 scale keys, 1,905 rotation keys** in total (160 distinct key frames, from 1 to 305; no key was replaced by a later chunk). All scales are 1; all rotation keys are unit quaternions (within 1e-4); every node's loaded rotation is the identity and its scale 1. |
| Rest pose | Frames **301-305 are the bind pose**: the bounding box at frame 304.5 equals the box of the stored vertices. |
| Stored size | **230,272 bytes**: nodes 1,872, surface 56, strings and header 0.3 KiB, skin section 101,828, vertices 93,744 (28 bytes each), indices 32,472. |

**The frame ranges the game animates all exist.** Key frames inside each range (any track):
0-14 (`game.bb:1968`): 1-14, 11 key frames; 32-44 (`1971`): 8; 88-94 (`3607`): 7; 205-299 (`1969`):
20 (205-294); 206-250 (`3397`): 10. The sequence is 305 frames long, so none of the ranges reaches
its end. **Past the last frame:** `SetAnimTime` reduces every time with `fmod(time, 305)`
(a negative result gets 305 added), so the animator never holds a time of 305 or more; frame 0 and
everything below the first key (frame 1) give the first key's value. Whatever `Animate2` does
(`SetAnimTime ent, curr + speed`, then back to `start` when `AnimTime > quit`, then up to `quit`
when below `start`), the last pose it leaves is inside its range.

#### How Blitz samples a key track at a fractional time (for the engine)

All arithmetic is 32-bit float (`time` is the float `AnimTime`; frames are `int`).

1. **Time.** `SetAnimTime(entity, time, seq = 0)`: `_time = fmod(time, seq_len)` and, if it is
   negative, `+ seq_len`; then every animator object is updated (`animator.cpp:137-154`). A
   sequence number below 0 or above `numSeqs` is ignored (note `>`, not `>=`: an off-by-one that
   cannot matter, only sequence 0 exists, `animator.cpp:138`).
2. **Which objects, which kinds.** For every object in animator order (`mesh`, then bones 1..35),
   for each of position, scale, rotation **that has at least one key**, the object's local value is
   replaced by the sample; a kind without keys keeps the value the node was loaded with
   (`animator.cpp:82-99`). The mesh object has no keys. Rotation goes through
   `setLocalRotation`, i.e. **normalised** (`entity.cpp:145-148`); `getLocalTform` then builds the
   matrix from the quaternion and multiplies the rows by the scale (`entity.cpp:75-85`,
   `geom.h:264-271`).
3. **Position and scale** (`Animation::getLinearValue`, `animation.cpp:22-34`):
   `next = first key with frame > (int)time` (`upper_bound((int)time)`; `(int)` truncates toward
   zero).
   - `next` is the first key (time below the first frame, including everything in `[0, 1)`
     here): **the first key's value**, no extrapolation.
   - `next` is past the end (time at or beyond the last key's frame): **the last key's value**.
   - otherwise `curr` is the key before `next`, `delta = (time - curr.frame) / (next.frame -
     curr.frame)` (the float time, not the truncated one) and the result is
     `(next.value - curr.value) * delta + curr.value`, component by component. Exactly on a
     key frame `delta` is 0 and the result is `curr.value`.
4. **Rotation** (`Animation::getSlerpValue`, `animation.cpp:36-48`): the same key selection and
   `delta`, and the result is `curr.slerpTo(next, delta)` (`geom.h:221-232`): `d = dot`,
   `b = 1 - delta`; if `d < 0` the second quaternion is negated and `d = -d` (shortest way); if
   `d < 1 - 1e-6` then `om = acosf(d)`, `si = sinf(om)`, `delta = sinf(delta*om) / si`,
   `b = sinf(b*om) / si`; the result is `curr * b + next' * delta`. It is **not normalised**
   here; step 2 normalises it.
5. **World and bone matrices.** `world(object) = world(parent) * local(object)`
   (`Transform * Transform`: `m = m1*m2`, `v = m1*v2 + v1`, `geom.h:427-430`) over the node tree
   (`Scene_Root` is the root; **the entity's own position, scale and rotation are above it**: the
   game scales the entity by 0.15 and moves it). `bone matrix = world(object) * inverseBind(object)`
   (`meshmodel.cpp:245`); the entry stores `inverseBind` as Blitz computed it.
6. **A vertex** with no bone: `bone matrix(0) * position`; with one bone: `bone matrix(b) *
   position`; with 2-4: the sum over the kept slots of `weight * (bone matrix(b) * position)`
   (`surface.cpp:127-148`; the weights are the renormalised ones).
7. **Between 300 and 301** the maps interpolate across the boundary of the two `SEQS` ranges as for
   any two keys. The game never samples there.

`tests/skin_pose.py` is these rules in Python (doubles). Blitz rounds to float after every
operation, so an engine in float32 will differ from it by about 1e-6 relative.

Culling: Blitz culls the skinned mesh with `getCullBox()` = the box of the **stored (rest pose)
vertices**, tested in the mesh's own space (`meshmodel.cpp:129-131, 213-217`). Posed vertices leave
that box (at frame 150 the model is up to y = 13.6 against 9.6 at rest), so the original can cull a
visible enemy; the engine decides whether to copy that or use a larger box (plan 9).

#### At run time (M4 step 4.2, D-140 accepted)

The engine reads the skin section into an `anim::SkinModel` at load (`engine/anim/skin_model.cpp`: the node table, the 36 objects with their inverse bind transforms and
the three key arrays; 105,108 bytes in RAM; the raw section is not kept). One instance per enemy (`anim::AnimInstance`: one float, `_time`) builds its bone matrices on the
simulation thread with the rules of "How Blitz samples a key track" above, **in the entity's space** (the root of the tree is the identity, the entity's own transform
is in the model matrix), and the vertex shader `world_skinned` applies them (28-byte vertices, 126,216 bytes of VRAM for the mesh). The culling box is the rest box
united with the posed boxes of each bone's vertices at every half frame, plus 0.05 units: (-3.4851, -1.7170, -15.6495) to (4.3037, 20.3233, 13.9101) model units;
`EntityInView` keeps the rest box. `spider.x` (no animation) is drawn as a static hierarchy with `entity * nodeWorld[node]`.

#### Output

The entry is the static layout of D-129 (version 2) with the same node table, one surface and
`u16` indices, **plus**:

* **A skin flag (4) in the surface's vertex flags**: every vertex ends with `u8 bone[4]` (the
  animator object number, 1-based for bones, **255 = empty slot**, empty slots always last) and
  `u8 weight[4]`. A vertex with at least one bone has weights that **sum to exactly 255**, empty
  slots 0; a vertex with no bone has four zeros. Blitz holds f32 weights (`surface.h:17`): see
  "Weights", below.
* **The skin section**, at the header's skin offset (after the strings, before the vertex data),
  little endian, 4-byte aligned:

| Part | Layout |
|---|---|
| Skin header, 32 bytes | u32 object count (the mesh + the bones, 36), u32 frame count (`ANIM`, 305), u32 `ANIM` flags (0), f32 `ANIM` fps (1.0), u32 position key count, u32 scale key count, u32 rotation key count, u32 zero |
| Object record, 76 bytes each | u16 node index (into the node table), u16 flags (1 = the mesh, object 0), f32 x 12 **inverse bind transform**: `i`, `j`, `k` (the images of the X, Y, Z axes, Blitz's `Matrix` layout, `geom.h:262-263`) then `v` (the translation): `p' = i*x + j*y + k*z + v`; u32 first key and u32 key count for position, then for scale, then for rotation (indices into that kind's array) |
| Position keys, 16 bytes each | i32 frame, f32 x, y, z |
| Scale keys, 16 bytes each | i32 frame, f32 x, y, z |
| Rotation keys, 20 bytes each | i32 frame, f32 w, x, y, z (as in the file, **not normalised**) |

Object `k` is `bones[k]` of Blitz: object 0 is the mesh (its node is node 0), object `n` is the node
whose `BONE` chunk was the n-th in the file; the u8 numbers in the vertices are these. Each
object's keys of one kind are consecutive and **sorted by frame, one key per frame** (the order of
Blitz's `map`); the merged result of all `KEYS` chunks is what is stored, nothing is resampled,
reduced or baked. A kind with no keys has a count of 0 (the node keeps its loaded value). The node
table holds each node's loaded position, scale and rotation (the rest transforms; here every
rotation is the identity and every scale 1), parents before children, children in file order.

**Weights (a choice D-130 asks the owner to confirm).** Plan 12.3 said `4 x u8`; the entry keeps
that. Quantisation: `floor(w * 255)` for each kept weight, the missing units given to the largest
fractional parts (ties to the lower slot), so the sum is exactly 255; error per weight below
1/255 = 0.0039 (the unit test's two-bone vertex with weights .5 and .5 measures 0.00196). **In `mental.b3d` the
error is exactly 0**: every vertex has one bone and every weight is 1.0. If a later model needs
more precision, f32 weights cost 12 bytes more per vertex (this model: 40 KB) and need entry
version 3; nothing in this file asks for it.

**Texture.** The brush's texture 0 is `TEXS` `C:\Documents and Settings\HP_Administrator\My
Documents\Joonas\mental.png` (flags 1, blend 2). Blitz looks for `gfx/npc/mental.png` next to the
model (only the lower-cased base name), then for the full stored path; neither exists on a player's
PC, so `CachedTexture` has no frames (`cachedtexture.cpp:30-41, 111-128`), `Texture::getCanvas`
returns 0 (`texture.cpp:149-151`) and `Brush::setTexture` leaves no canvas in the slot
(`brush.cpp:124-136`; `max_tex` counts only slots with a canvas). **The converter therefore stores
the surface with 0 textures**, colour 204, 204, 204, 255, effective blend 0 (replace: no
transparent texture, alpha 1) and fx 0; the `notes` in the manifest say why. The name is looked up,
not trusted: a model texture that exists on disk but has no texture entry still stops the build.

**How the engine applies the real texture.** `CreateEnemy(x, y, z, texture)` ends with
`EntityTexture enemy\obj, texture` (`game.bb:2037`) with **one of five textures**, not only
`mental.jpg` (the call sites: `mental` 29, `tex173` 21, `clothwandertex` 16, `eyekiller` 2,
`unknownTex` 1): `GFX\npc\mental.jpg`, `173.jpg`, `clothwander.jpg`, `eyekiller.jpg`,
`unknown.jpg`, loaded by `LoadTexture(…)` with the default flags 1 (`game.bb:625-629`), i.e.
the entries `gfx/npc/<name>.jpg.t9` (D-125, DXT1 512x512). `EntityTexture` puts the texture in slot 0
of the **entity's** brush (`bbblitz3d.cpp:1539-1543`, `model.h:57`); when the mesh renders, its
brush is combined with the surface brush (`brush.cpp:58-84`): colours multiply (0.8 x 1), alphas
multiply, the requested blend and fx are OR-ed/taken, and slot 0 takes the entity's texture
because it has a canvas. The texture is opaque (a JPG), so the effective blend is replace
(`brush.cpp:150-196`): **an opaque, 80 % grey-modulated, textured mesh** with the texture's own
blend (multiply, the default of `Texture::Rep`, `texture.cpp:58`). The engine does this per
instance: the entry has no texture, the instance supplies one of the five entries.

#### Deliberate differences (D-126, `DEVIATION(D-130)`)

| Difference | Why the player cannot notice |
|---|---|
| Weights are u8, sum 255, instead of f32 (`quantise_weights`). | Error 0 for this file (all weights 1.0, one bone per vertex); below 1/255 in general. |
| Normals are not stored (D-129; this file has them). | No lights in the game. |
| Brush colour as RGBA8: 0.8 (stored as the float 0.80000007) becomes 204. | 204/255 = 0.8 exactly; the float differs by 7e-8. |
| The unused bone slots and weights of a vertex are read as 255 and 0.0 (`Vertex`). | The original leaves them **uninitialised**: see "Findings" below. |
| Arithmetic in `fix_weights` and the inverse bind transforms is IEEE single, operation by operation, in Python; Blitz's compiled code (x87 or SSE) may differ in the last bit. | Same operations in the same order; the rest pose of the converted mesh reproduces the stored vertices to 4.5e-8. |

#### Findings

* **Every vertex of `mental.b3d` is rigidly attached to one bone.** The four-bone logic of Blitz
  (and the 4 x weights of plan 8) is never used by the game's data; a shader for this model
  needs one bone index per vertex and no weights. The format keeps the general case because the
  engine is meant to be reused (D-012), and the unit tests cover it.
* **The `.b3d` has two animation ranges in one sequence.** `SEQS` says `Animation` 1-300 and
  `Animation1` 301-305, but Blitz ignores `SEQS`: there is one sequence of 305 frames and the
  second range (frames 301-305) is the bind pose.
* **Frame 0 is not a key frame.** All tracks start at frame 1, so everything below it (the game's
  range 0-14 starts at 0) shows the frame-1 pose.
* **The model is used for five different enemies** (textures above); the mesh and animation are
  the same, only slot 0 differs.
* **Bone numbers are 1-based and object 0 is the mesh** (`bones.insert(bones.begin(), mesh)`).
  Slot value 255 means empty, so a model with 255 or more bones cannot be stored (the converter
  stops).
* **The original leaves part of each skinned vertex uninitialised.** `Surface::Vertex::Vertex`
  sets only `bone_bones[0] = 255` (`surface.h:19-22`), and `readVertices` reuses one stack
  `Vertex` for every vertex of the file (`loader_b3d.cpp:155`), so `bone_bones[1..3]` and the four
  weights hold whatever the stack held when `addBone` and `endMesh` read them
  (`meshloader.cpp:52-55, 89-100`; `Surface::getMesh` tests `bone_bones[1] == 255` to pick the
  one-bone path, `surface.cpp:133`). For this file the outcome depends on one byte of stack
  garbage being 255 for every vertex. The game ran, so it was 255; the converter reads the
  slots as initialised (255 and 0.0), which is what the code plainly means. Logged in
  `ORIGINAL_BUGS.md` as an engine issue, not a game bug.
* `mental.b3d` is also loaded once at start-up by `server.bb:116` into `PlayerMesh`, never used
  (`ORIGINAL_BUGS.md`).

#### Determinism and checks

Same input and Python give identical bytes for any `--jobs` (a test converts the real tree with
one and three processes and compares every mesh entry; a full build with `--jobs 4` (22.3 s) and
`--jobs 1` (85.7 s) gave byte-identical `menu.pak`, `game.pak`, `en.pak`, `ru.pak` and
`manifest.json`). The independent reader checks the skin section
(sizes, offsets, key counts, **bone numbers in range, empty slots last, weights summing to 255,
keys sorted and unique per frame**, finite values) and `tests/skin_report.py` cross-checks the
manifest. The `tests/test_skin.py` fixture has three bones (and the mesh object), a vertex with 5 influences (4 kept, one
dropped, renormalised by 0.95), a tie, an unused vertex with bone data, keys on some frames only,
overlapping `KEYS` chunks, a missing texture and seventeen cases that stop the build.

#### Bounding box per frame (test-only pose, `tests/skin_pose.py`)

Model units, entity scale 1, doubles. For comparison with an independent implementation; the
rows are the output of `python3 tests/skin_report.py`.

| Frame | min x, y, z | max x, y, z |
|---:|---|---|
| rest (stored vertices) | -1.5019, 0.0130, -0.7179 | 1.5019, 9.5860, 0.8175 |
| 0 (= frame 1) | -1.4185, 0.0146, -2.3362 | 1.1988, 9.2601, 3.1594 |
| 7.5 | -1.3800, -0.1137, -2.8603 | 1.4007, 9.2538, 2.2567 |
| 40 | -1.6121, 0.1370, -1.7638 | 1.7937, 9.0154, 3.4570 |
| 250 | -1.1693, 0.0119, -2.4633 | 2.8635, 8.7255, 3.6191 |
| 304.5 (bind pose) | -1.5019, 0.0130, -0.7179 | 1.5019, 9.5860, 0.8175 |

### Fonts (M2 step 6)

Decision: D-131 (**Proposed**; it builds on D-103, D-121, D-126). Code: `tools/assets/ttf.py`
(TrueType table reader and the GDI metric rules), `tools/assets/fonts.py` (character sets,
rasterising, atlas, mips, entry). Tests: `tests/test_fonts.py`, the independent reader and text
renderer `tests/font_reader.py`, and `python3 tests/font_report.py` (re-reads a finished build,
prints the numbers below and draws test PNGs into `<build>/font_test/`).

**What is baked** (two fonts, nothing else; `LoadFont` call sites in `game.bb`):

| Entry | `LoadFont` | Source font | Used for |
|---|---|---|---|
| `gfx/pretext.ttf.f128` | `GFX\pretext.ttf`, 128 (`game.bb:393`, `font`) | **Floor 173**, the port's own font (D-193; until then `Pretext.TTF`, D-120) | floor signs, "PAUSED", "YOU DIED" |
| `gfx/courier.ttf.f18` | `GFX\Courier.ttf`, 18 (`game.bb:392`, `font1`) | Liberation Mono Regular (D-103, SIL OFL 1.1) | the HUD texts, the credits |

Not baked: `MenuFont1` (`LoadFont("verdana",16)`, `game.bb:38`, a system font without a file) and
`MenuFont2` (`GFX\Courier.ttf`, 16, `game.bb:39`): both are used only by the launcher, which is not
ported (D-104). The new menu font is not chosen yet.

#### How Blitz makes and measures a font (verified in the Blitz3D source)

Blitz3D never draws TrueType text at run time. `gxGraphics::loadFont` asks GDI to draw every
character of the font once into a strip and keeps the cell widths; `Text` later copies cells.

| Fact | Source |
|---|---|
| `LoadFont(name, height=12, bold=0, italic=0, underline=0)`; the default height is 12. | `bbgraphics.cpp:611-619`, `:1292` |
| A name with a `.` is a file: it is added with `AddFontResource` and the face asked for is the file name without its extension (`"Pretext"`, `"Courier"`). | `gxgraphics.cpp:241-248` |
| `CreateFont(height, 0, 0, 0, FW_REGULAR (FW_BOLD only with the bold flag), italic, underline, 0, ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH \| FF_DONTCARE, face)`. **`height` goes in as it is, positive: GDI reads a positive `lfHeight` as the *cell height* (ascent + descent, the internal leading included), not the em height.** So Blitz sizes 128 and 18 are cell heights. | `gxgraphics.cpp:255-259` |
| Font smoothing is turned off with the system parameter around the load (`SPI_SETFONTSMOOTHING`), not with the quality argument; it is restored on every exit. | `gxgraphics.cpp:250-253`, `:263`, `:275`, `:344`, `:357` |
| `GetTextMetrics`: **`height = tm.tmHeight`** (the font height Blitz uses everywhere), first and last character. | `gxgraphics.cpp:270-281` |
| Width of a character: `GetTextExtentPoint32` of the one character; then `GetCharABCWidths`: **if A < 0 the cell is widened by `ceil(-A)` and the glyph is drawn that far to the right; if C < 0 the cell is widened by `ceil(-C)`**. The widened width is the advance Blitz stores. | `gxgraphics.cpp:288-311` |
| The strip: white text on black, every cell drawn once with `ExtTextOut` at `x + shift`, clipped to the cell `{x, y, x + width, y + height}`. | `gxgraphics.cpp:317-332` |
| The font object keeps `tmMaxCharWidth`, the height, first and last+1 character, `tmDefaultChar`, the cell positions and the widths. Characters outside first..last use the default character's cell. | `gxgraphics.cpp:340`, `gxfont.cpp:22-25`, `:41-43`, `:61-63` |
| `FontHeight()` and `StringHeight(s)` are `height`; `StringWidth(s)` is the sum of the widths (no kerning); `FontWidth()` is `tmMaxCharWidth` (the game never calls it). | `bbgraphics.cpp:627-643`, `gxfont.cpp:51-67` |
| **`Text(x, y, s, centre_x, centre_y)`:** `if centre_x: x -= StringWidth(s) / 2`; `if centre_y: y -= FontHeight() / 2`; then draw with (x, y) as the **top-left of the cell row**. `/` is C++ `int` division: the widths are never negative, so it is a floor (width 258 gives 129, width 27 gives 13). Nothing else is added: no baseline, no leading. | `bbgraphics.cpp:596-601`, `gxcanvas.cpp:464-483` |
| Drawing: the pen starts at x and advances by each character's width; each cell is copied from the strip. | `gxfont.cpp:38-48` |
| **Black text is not black.** If the text colour's RGB is exactly 0, the cell is drawn in `0x10`, i.e. RGB (0, 0, 16), because black is the colour key that makes the background transparent. Every `Color 0,0,0` text, **the floor-number signs included**, is (0, 0, 16). | `gxfont.cpp:34-36`, `gxcanvas.cpp:261-265` |

#### What GDI reports and what the converter uses

GDI is not in the repository and there is no Windows here, so the metrics are computed from the
font's tables by `ttf.py` with the rules below. The first four are the model; rules 2 and 4 are an
**ASSUMPTION** (not checked on a real Windows). Where evidence exists it is given.

1. **Em size for a cell height.** The em size (ppem) is the largest one whose cell height does not
   exceed the requested height; the converter requires it to be exactly equal (both game fonts
   are, and a font that cannot reach its height stops the build: D-015).
2. **Ascent and descent at a ppem** (ASSUMPTION for fonts without VDMX): from the `VDMX` table when
   it has the ppem, else `ceil(usWinAscent * ppem / unitsPerEm)` and `ceil(usWinDescent * ppem /
   unitsPerEm)`. Evidence for "ceil": **all 248 rows of Pretext's own VDMX table (ppem 8-255) equal the ceilings
   of its win metrics** (e.g. ppem 99: 103 / 24 = ceil(102.37) / ceil(23.07); rounding to nearest
   matches only 62 rows), a table made to say what the Windows rasteriser does. The alternative, rounding to nearest, would
   make Liberation Mono at size 18 an em of 16 (13 + 5 = 18) with 10 px advances instead of 15 and
   9 px.
3. `tmHeight = ascent + descent` (= `FontHeight()`), `tmInternalLeading = tmHeight - ppem`,
   `tmExternalLeading = hhea.lineGap` (0 for both; Blitz never reads it).
4. **Advance** (ASSUMPTION for the rounding of exact halves): the `hdmx` table when it has the
   ppem (Pretext's covers 9-24, Liberation Mono has none, so neither is used at 100 or 15); else
   `hmtx` scaled linearly, rounded to nearest with halves up. Pretext's `LTSH` table says its
   glyphs scale linearly from ppem 25 up. Pillow's FreeType (hinted advances) gives exactly the same
   advance for every one of the 91 + 95 baked characters, as a cross-check. **17 Pretext characters,
   all ten digits among them, are exact halves** (a digit is 855 units = 85.5 px): rounding down
   would make a digit 85 px and "152" 255 px wide instead of 258.
5. **ABC:** A = `floor(xMin * ppem / unitsPerEm)`, B = `ceil(xMax * ppem / unitsPerEm) - A`,
   C = advance - A - B, from the glyph's header in `glyf` (the unhinted box). A hinted outline can
   move an edge by a pixel, so a Blitz width can be one off for a glyph whose edge sits on a pixel
   boundary; not checkable here.

Pillow's own layout (`getlength`, `getbbox`) is not used for any number that decides where text
lands. Pillow only draws the glyph bitmaps.

#### Measured (2026-12-02; Python 3.13, Pillow 13.0.0, FreeType 2.14.3)

| | `gfx/pretext.ttf.f128` | `gfx/courier.ttf.f18` |
|---|---|---|
| Em size (ppem) for the Blitz size | **100** (VDMX: ppem 99 gives cell 127, 100 gives 128, 101 gives 129) | **15** (cell 14: 17, 15: 18, 16: 19) |
| `FontHeight()` = ascent + descent | **128** = 104 + 24 | **18** = 13 + 5 |
| Internal leading / external leading | 28 / 0 | 3 / 0 |
| Vertical metrics from | `VDMX` | `usWinAscent` / `usWinDescent` |
| Rasterising | aliased (1-bit coverage stored as 0 / 255) | antialiased (0-255) |
| Glyphs (characters) | 91 (32-122: the space has an advance only) | 95 (32-126) |
| Characters that Blitz widens (A < 0 or C < 0) | 80 of 91 (A < 0: 77, C < 0: 62) | 2 (`%`, `_`) |
| Widest character | 89 (`0`) | 11 (`_`) |
| Atlas, mips | 1024 x 1024 A8, 11 levels (1x1 at the end) | 128 x 128 A8, 1 level |
| Bleed-free mip levels | 0-3 | - |
| Entry size | 1,399,605 bytes (1.335 MiB) | 17,952 bytes (0.017 MiB) |
| Ink beyond the Blitz cell | 9 glyphs by 1 px on the right (`)`, `A`, `O`, `Q`, `U`, `\`, `i`, `o`, `y`) | 0 |

String widths (sum of the widths Blitz stores): Pretext `PAUSED` **412** (the plain advances add up
to 379), `YOU DIED` **516** (483), `123` and `152` **258**, `Created by JackFastGame` 1,551;
Liberation Mono `Press ESC to continue` 189, `123` 27.

**`Text(256, 256, "152", True, True)` on the 512 x 512 sign:** `StringWidth` 258, `FontHeight` 128,
so the cell row starts at (256 - 129, 256 - 64) = **(127, 192)**; the pens are at x = 127, 213, 299.
The inked pixels of the baked glyphs (the test render of `tests/font_report.py`) are
**x 147..371, y 215..298** (225 x 84 px, centre (259.5, 257.0)): 3.5 px right of and 1 px below the
sign's centre, because the cell is centred and not the ink. The plan's "x - width / 2, y - height /
2" is right, with Blitz's widths and integer division.

#### Which characters

Derived from `game.bb` by `fonts.derive` (the build stops if a text needs a character the baked
range does not hold):

* **Pretext, 91 characters (32-122).** Sign text (`Text(256,256,number,True,True)`, `game.bb:2107`):
  `Chr(Rand(33,122))` (`2094`) gives 33-122; the floor numbers and `Rand(1200,2400)` are digits;
  the literals `"!"`, `"662"`, `"LEFT"`, `"D AT "`, `"stop"`, `"CA T ON"`, `"pro l m"`,
  `"b hin  y  "`, `" "`, `"ifrfk"` (`2063-2083`) are inside that range and give the space (32).
  `"PAUSED"` (`game.bb:895`, `897`) and `"YOU DIED"` (`5491`, `5493`) too. The set is the range
  32-122: nothing in the game needs more, and nothing outside it can be drawn (the random
  characters stop at `z`). `DrawFloorMarkers` (`game.bb:2799`) has the same sign code with other
  literals but **no caller**; it is scanned too and adds nothing.
* **Liberation Mono, 95 characters (32-126).** The literals under `font1`: `"Press ESC to
  continue"`, `"Press SPACEBAR to quit"`, `"Press +/- to change mouse sensitivity"`, `"Sensitivity: "
  + number`, `"Can't pause on this floor"`, `"Press ESC to restart"` and the credits `"Created by
  JackFastGame"`, `"Thank you for playing"` (`game.bb:4336`, `4348`; see "Findings"), plus the
  multiplayer texts that are not ported. They need 63 characters; the whole printable ASCII range
  is baked because it is cheap (17,952 bytes) and the new menus or player input may use more.
  In-game text is English in both languages, so the original needs no Cyrillic; the Vita prompts do (next section).
* A character that is not in an entry draws as `default_char` (32, the space): Blitz's own rule for
  a character outside the font's range (`gxfont.cpp:41-43`). The value is the converter's choice,
  nothing in the game reaches it.

#### Output: entry type `font` (5)

Names: `<normalised font path>.f<LoadFont height>`: `gfx/pretext.ttf.f128`,
`gfx/courier.ttf.f18` (the name the game asks for; the manifest `substitute` field says the source is
Liberation Mono). One entry per (font file, height) the game loads and the converter bakes. Pack:
`game.pak` (language-neutral, D-122). TOC `meta0` / `meta1` = atlas width and height. Entry body,
little endian:

| Offset | Field |
|---|---|
| 0 | `u8` version (1); `u8` flags (bit 0: antialiased, else 1-bit coverage stored as 0 / 255); `u8` mip count (1 or the full chain); `u8` bleed-free levels M (mip levels 0..M can be sampled without a neighbour's ink; 0 without mips) |
| 4 | `u16` atlas width, `u16` atlas height (powers of two, at most 1024), `u16` glyph count, `u16` ppem |
| 12 | `i16` cell height (`FontHeight()`), `i16` ascent, `i16` descent, `i16` internal leading, `i16` external leading |
| 22 | `u16` default character, `u16` first and `u16` last code in the table, `u16` glyph record size (16), `u16` zero |
| 32 | `u32` glyph table offset (48), `u32` atlas offset (16-aligned), `u32` atlas size (all levels), `u32` zero |
| 48 | glyph table, sorted by code, 16 bytes each: `u16` code, `u16` x, `u16` y, `u16` w, `u16` h (the ink rectangle in the atlas, level 0; `w = h = 0` and x = y = 0 for the space), `i16` xoff, `i16` yoff (the ink's top-left from the pen position and the line's top), `u16` advance (Blitz's width, widening included) |
| atlas offset | A8 level 0 (row-major, top row first), then level 1 ... 1x1: sizes `max(1, w >> k) * max(1, h >> k)`, no padding |

**Drawing a string (what the engine does, and `tests/font_reader.py` does in Python):** start with
`Text`'s rule above to get the top-left (x, y) of the line; for each character take its record (the
default one if there is none), draw the glyph's atlas rectangle with its top-left at
`(pen + xoff, y + yoff)`, then `pen += advance`. `xoff` already holds Blitz's shift for a
negative left bearing; `yoff = ascent + (top of the ink above the baseline)`. All ink lies inside
`0 <= yoff` and `yoff + h <= FontHeight` (the reader checks it). Text colour: RGB (0, 0, 16) for
black text (above); coverage is the glyph's alpha. Pretext is 1-bit at level 0, so the engine
draws it alpha-tested at level 0 (plan 8, `ui_text`); the sign glyph quads also sample level 0, bilinear (the
original's sign canvas has no mips, D-138); the mip chain of the atlas is for the 2D text only.

**Atlas rules.** Each glyph's ink bitmap is cropped to its bounding box. Pretext: every glyph sits in
a cell whose position and size are multiples of 2^M with the ink at a margin of 2^M on every side,
M = 3: **8 pixels of padding** and an 8 px grid. At mip level L <= 3 a texel is inside one cell,
and the one-texel ring that a bilinear sample can touch around a glyph is empty or its own, so no
neighbour bleeds into mips 0-3 (tested: `bleed_violations` finds none at 0-3 and finds some at
level 6). M = 4 would need 999,680 px of cells (the 90 inked glyphs; M = 3 needs 635,776) and the
shelf packer cannot fit them into 1024 x 1024. Mips 4-10 do mix neighbours (a sign seen at 1/16 of
its 512 x 512 size or smaller; the signs do not use these levels, D-138). Liberation Mono: 1 px padding for
bilinear sampling, no mips, power-of-two atlas. Packing (`pack_cells`): shelf packing, cells sorted by
(height, width, code); the narrowest power-of-two width with the smallest power-of-two area wins.
Mips are the floor of the mean of the 2x2 stored values, the same rule as the textures
(`resize.py`; Blitz `buildMipMaps`).

#### Deliberate differences (D-126, `DEVIATION(D-131)`)

| Difference | Why the player cannot notice, or why it is accepted |
|---|---|
| Glyph bitmaps come from FreeType (hinted, 1-bit for Pretext), not GDI. | Shapes may differ by a pixel (the metrics do not). Pretext's glyphs are strange by design: the `D` looks like `)` and the `5` has a gap in the test render; both are in the outline (the antialiased render shows the same shapes), not an artefact of the 1-bit hinting. |
| The ink is not clipped to the Blitz cell. | GDI's `ExtTextOut` clips (`gxgraphics.cpp:330-331`); our glyphs keep the one pixel column that 9 Pretext glyphs have beyond the cell. |
| Only the used characters are baked (91 and 95), not `tmFirstChar..tmLastChar`. | No text of the game needs more; `fonts.derive` checks it. |
| Courier: Liberation Mono, antialiased, em 15 (D-103). | The original asked for a file it never shipped; what GDI really used on a player's PC is not known (see "Findings"). |
| Mips of the Pretext atlas are bleed-free only to level 3. | Signs sample level 0 only (D-138), so this does not matter for them; 2D text at a smaller size would cap the level. |
| The black text colour is (0, 0, 16). | Not a difference: this is what the original does (above); the engine's `sign_text` / `ui_text` must use it. |

#### Findings

* **Pretext carries GDI's own device tables.** It has `VDMX` (ascent and descent per ppem), `hdmx`
  (advances for ppem 9-24) and `LTSH` (linear scaling from ppem 25), plus `fpgm`/`prep` hinting.
  GDI uses them, so Blitz size 128 is not a plain `128 * 1000 / 1267 = 101` em: it is **ppem 100**,
  the one VDMX row with a cell of exactly 128.
* **Blitz's widths are not the font's advances.** 80 of the 91 Pretext characters hang over their
  cell on the left or the right, and Blitz widens the cell for them: `StringWidth("PAUSED")` is
  412, the advance sum 379. The widths in the entry are Blitz's.
* **Black text is (0, 0, 16).** Blitz avoids the colour key by drawing black text in `0x10`.
* **The credits are drawn with `font1`, not Pretext.** `game.bb:4336` and `4348` run inside
  `UpdateFloors`, which the main loop calls at `game.bb:1265` and which starts every pass with
  `font1` (the pass ends with `SetFont font1`, `game.bb:1303`). The `SetFont font` at `game.bb:4011`
  is in a one-shot block (floor timer 3800) and is reset at the end of that pass. In Pretext at
  128 the credits would be 1,551 and 1,387 px wide, wider than the Vita screen.
* **`Courier.ttf` is missing.** Blitz asks GDI for the face `"Courier"`; on Windows that name maps
  to a raster font with fixed sizes, not Courier New, so the original's HUD text metrics are
  unknown. The port bakes Liberation Mono (D-103) with its own metrics at a cell height of 18; the
  hand-placed offsets in `game.bb` (`GraphicsWidth () / 2 - 114`, ...) were made for the other font,
  so those texts will sit a few pixels differently.
* `GFX/Pretext.TTF` has glyphs for all of 33-122; no random sign character falls back to a missing
  glyph. `DrawFloorMarkers` and `WordWrap` (`game.bb:5601`) are never called.

#### The sign font is the port's own since D-193
`gfx/pretext.ttf.f128` is baked from `tools/font_sources/floor_173/Floor173.ttf` (`fonts.PORT_REPLACED`), drawn by `tools/make_sign_font.py`. The
sections above describe the original's file, which is now only read by tests as evidence for the GDI rules. **Unchanged:** em 100, 128 = 104 + 24,
every width Blitz stores, 91 characters, 1-bit, 1024 x 1024 with 11 levels, bleed-free to level 3, 1,399,605 bytes. **Changed:** the glyph shapes; the vertical
metrics come from `usWinAscent` / `usWinDescent` (the font has no `VDMX`, `hdmx` or `LTSH`; the result is the same); no glyph has ink beyond the Blitz cell; "152"
on the sign has its ink at x 146..372, y 214..297; the entry's CRC in the boot log differs from the sample log below. The manifest names the source as `replacement`.

#### Step 3.6 additions: the Start symbol (D-138 accepted)

* **HUD font** (`gfx/courier.ttf.f18`, font converter version **3**): a third generated symbol, U+E002 (Start), a 14 x 8
  outline pill with advance 16 (`fonts.icon_pixels(code)`; Cross and Circle are unchanged, `tests/test_fonts.py` checks
  their pixels by hash). **164 glyphs**, atlas 128 x 256, **35,440 bytes** (was 163 glyphs, 35,424). ASCII metrics and
  bitmaps stay byte-identical (`TestHudFontExtension`). Pretext is unchanged. The string tables gain the `{start}`
  placeholder (`prompt.resume`, `prompt.restart`, `assets/strings/{en,ru}.txt`).
* **Signs.** `gfx/sign.jpg.t9` (DXT1, 9 levels) is used by the engine as a texture without mips (`kSignTextureFlags = 1`:
  level 0 only), because the original's 512 x 512 canvas has none; the same file keeps its mips for any other user. Which
  other 3D users there are (door, label, brick) is unchanged. The logos `scp.jpg` / `scpdone.jpg` were left alone in this step: they
  are not pixel-identical outside the labels (D-138; `python3 tests/logo_report.py`). They became one logo in M4 step 4.2 (below).

#### The shared logo (M4 step 4.2, D-140; the owner's approval of 2026-12-03)

* **What changed.** `textures.PROMPT_COVERS` has `gfx/scp.jpg` next to `gfx/scpdone.jpg`, both with the rectangle (56, 344)-(584, 416)
  (`textures.LABEL_COVER`). The "Creating stairwell . . ." line measures x 176-478, y 368-394 (luma above 16; 399 with the JPEG noise) in the English file
  and x 152-479, y 369-397 in the Russian overlay's, inside the rectangle, and the rows above 344 hold only the logo and its tagline (last row 301).
  Texture converter 3 -> 4, pipeline 6 -> 7 (a cached build is rebuilt once).
* **One logo ships.** With both labels gone `scp.jpg` and `scpdone.jpg` show the same logo; the tagline "Secure. Contain. Protect." is English in the
  Russian overlay too. `plan.SHARED_LOGO` = `gfx/scp.jpg` is shipped once, from the **English** file, in **`game.pak`**
  (`gfx/scp.jpg.img`, 640 x 480 DXT1, no mips); `plan.LOGO_REPLACED` = `gfx/scpdone.jpg` is not shipped, and the Russian overlay's `scp.jpg` is not either
  (reported as `overlay_unused`). Why `scp.jpg` and why the English one: it is the largest of the four files (45,097 bytes against 33,651 `scpdone.jpg`,
  27,295 Russian `scp.jpg`, 30,736 Russian `scpdone.jpg`, so the least JPEG noise) and the loading screen, which needs it first, was its user. `en.pak` and
  `ru.pak` have two entries fewer each (30 -> 28), `game.pak` one more (171 -> 172): 229 entries in all, 232 before.
* **The noise.** Rows 0-343 of the shipped logo against the other three files: `scpdone.jpg` EN 23,290 of 220,160 pixels differ, at most 10 levels, 51.0 dB;
  Russian `scp.jpg` 25,517 pixels, at most 16 levels, **47.7 dB** (the picture a Russian player used to see); the DXT1 error alone is about 38.7 dB.
  The owner accepted that. `python3 tests/logo_report.py` prints the numbers and writes the pictures; `TestLogoCheck` in `tests/test_signs.py` keeps them.
* **The labels** are strings of `assets/strings/{en,ru}.txt` (`loading.creating`), drawn with the HUD font at the centre of the old label line, y = 380 of the
  picture = screen y 412 (`GraphicsHeight() / 2 + 140`, the same line as the done screen's prompt; the old labels were centred near (327, 381) and (318, 383)):
  English "Creating stairwell . . .", Russian "Генерация лестницы ..." (read from the overlay's picture: a space before three tight dots).

#### Step 3.5 additions: Cyrillic, button symbols, the covered prompt (D-123, D-137 Proposed)

* **HUD font** (`gfx/courier.ttf.f18`, font converter version 2): the 95 ASCII characters, the Russian alphabet
  (U+0401, U+0410-044F, U+0451: 66 characters) and two generated symbols, U+E000 (Cross) and U+E001 (Circle). 163
  glyphs, atlas 128 x 256 (was 128 x 128), 35,424 bytes (was 17,952). The Russian glyphs follow the same Liberation
  Mono rules as the Latin ones; the symbols are drawn by `fonts.icon_pixels` (10 px, advance 12: a cross of two
  anti-aliased diagonals, a ring). ASCII widths, advances and bitmaps are byte-identical to the earlier bake
  (`tests/test_fonts.py` TestHudFontExtension). Pretext is unchanged. `EXTRA_CHARS` in `tools/assets/fonts.py` holds
  the additions; they are not read from `game.bb`.
* **`gfx/scpdone.jpg` (EN and RU)**: `textures.PROMPT_COVERS` paints the rectangle (56, 344)-(584, 416) of the
  640 x 480 picture black before DXT compression; the numbers are multiples of 4, so only whole DXT blocks change. The
  measured prompt text spans x 96-527, y 362-398 (EN) and x 74-559, y 368-399 (RU), inside the rectangle. Nothing
  else changes (`tests/test_textures.py` TestPromptCover). Pictures: `python3 tests/d123_report.py` writes
  `build/d123/scpdone_{en,ru}_{before,after,diff,screen}.png` and `symbols_x3.png`. The converter versions are in
  the manifest (`texture` 3, `font` 2, `font` 3 from step 3.6), so a cached build is rebuilt once.
* **String tables** are not converted: `assets/strings/en.txt` and `ru.txt` are plain UTF-8 files packaged as
  `app0:assets/strings/` (D-106). Format and rules: `core/string_table.h`.

#### Determinism and checks

Same input, Python, Pillow and FreeType give identical bytes for any `--jobs` (a test converts the
fonts with one and two processes; a full build with `--jobs 4` and `--jobs 1` gave byte-identical
`menu.pak`, `game.pak`, `en.pak`, `ru.pak` and `manifest.json`). The glyph bitmaps depend on
FreeType's hinter, so the FreeType version is recorded in the manifest; a different FreeType can
change pixels (never metrics). The independent reader checks header, sizes, alignment, power-of-two
atlas, mip count, ascending codes, rectangles inside the atlas, ink inside the line, the vertical
metrics' consistency and the entry size; `tests/test_fonts.py` has a damaged-entry case for each.

### Menu font and button symbols (M6 step 6.1, D-148 items 2 and 3, D-150)

Code: `tools/assets/fonts.py` (`MENU_FONT`, `MENU_SIZES`, `PORT_FONTS`, `MENU_ICON_CODES`, `icon_shape`, `icon_pixels`), the plan and driver wire it in
(`plan.py`, `cli.py`, `cache.py`). Tests: `tests/test_fonts.py`, class `TestMenuFont`. Converter version of `font`: 3 -> 4.

- **The font:** Liberation Mono Regular 2.1.5 (SIL OFL 1.1, D-103), the same file as the HUD font, baked **antialiased, no mips** at two Blitz cell heights
  (D-131 item 2): **30** (em 26, advance 16 px; titles and items) and **24** (em 20, advance 12 px; hints, values, paragraphs, the prompt row), as
  `gfx/menu.ttf.f30` and `gfx/menu.ttf.f24` in **`menu.pak`** (the port's own font, not one the original loads: it is not a "substitute", and it is
  not in `font_uses`; the report lists it as `port_font_uses`). Each entry: 181 glyphs, atlas 128 x 512, 68,480 bytes.
- **Characters:** ASCII 32-126, the Cyrillic alphabet (Ё, А-я, ё; Liberation Mono has every letter), `… — – « » № • ° × ’`, and the ten symbols below.
- **Why 30 and 24:** the loader rejects a glyph that leaves its line (`font_entry.cpp`, `tests/font_reader.py`). At cell heights 21 and 22 the breve of
  the Cyrillic Й (U+0419) leaves the line by one pixel, so the font would not load; every height from 24 up passed (checked for 21-34). 30 and 24 also keep a clear
  step between the two sizes.
- **Symbols** (U+E000-U+E009, one colour, drawn at 16x and averaged down like the fonts, ink = 55 % of the cell height, advance = ink + max(2, ink / 6) -
  the HUD font keeps its three at 10 px, tested by digest): E000 Cross (two strokes), E001 Circle (a ring), E002 Start (a rounded bar; in the menu font
  with a right-pointing triangle), **E003 Triangle** (an outline), **E004 Square** (an outline), **E005 Select** (a rounded bar with two bars),
  **E006 L** and **E007 R** (a filled shoulder button with the letter cut out), **E008 D-pad** (the outline of a plus), **E009 left stick** (a ring with a dot).
  In the menu font the symmetric ones are made exactly symmetric (union with their mirror image); the flat ones (bars, shoulder buttons) are centred on
  the height of the square ones. At 17 and 13 px of ink (cells 30 and 24) they are legible in the preview, which the owner judges on the Vita.
- **Placeholders** in the string tables: `{enter}`, `{back}`, `{cross}`, `{circle}`, `{start}`, `{triangle}`, `{square}`, `{select}`, `{l}`, `{r}`, `{dpad}`,
  `{stick}` (`core/string_table.h`). Keys that start with `ui.` are drawn with the menu font; `tools/check_strings.py` checks every character of every key against
  the baked set of its font.

### Build integration (M2 step 7)

Proposed as D-132; the Python side was run on the host, the C++ side was only syntax-checked and
nothing has run on the console.

**Where things land.** `./build.sh` (game target) runs `python3 tools/assets build --out
build/<preset>/assets` before it packages; CMake does it through the custom target `game_assets`
that the game VPK depends on (`CMakeLists.txt`). The probe targets (`shader_baker`,
`graphics_probe`, `platform_probe`, `blitz_probe`) do not depend on it and `build.sh` skips its
prerequisite checks for them. `./build.sh --clean` deletes the whole `build/<preset>` folder, so
the packs are converted again. `build.sh` stops with a clear message if `python3` has no Pillow,
or `ffmpeg` or `ffprobe` is missing (no fallback, D-015); the tool itself also stops on either.

| In the build folder | In the VPK | Note |
|---|---|---|
| `assets/menu.pak` | `assets/menu.pak` (`app0:assets/menu.pak`) | |
| `assets/game.pak` | `assets/game.pak` | |
| `assets/en.pak` | `assets/en.pak` | |
| `assets/ru.pak` | `assets/ru.pak` | |
| `assets/manifest.json` | not packaged | host-only record; also the cache record |

Nothing converted is committed to `assets/` (D-121). The four packs are 61,046,784 bytes
(58.2 MiB) together (menu 184,320, game 43,814,912, en 7,630,848, ru 9,416,704; measured
2026-12-02 with ffmpeg 6.1.1, Pillow 13.0.0, FreeType 2.14.3; they depend on those versions, see
"Determinism"). The VPK is a zip: if the packer stores the files as they are, the packs add 58.2
MiB to the roughly 0.3 MiB of LiveArea art, manual pages and shader, plus `eboot.bin`; if it
deflates them (estimate: `zlib` level 6 gives 41.7 MiB for the four packs; Ogg and DXT do not shrink much), about
42 MiB. The real figure is what `unzip -l build/vita/game.vpk` shows (`eboot.bin` was not measured).

**The cache** (`tools/assets/cache.py`). Every `python3 tools/assets build` first computes a key,
the SHA-256 over: every file under the game folder and under the Russian overlay folder (path
and SHA-256; 302 files today, shipped or not, so a changed `source/game.bb` or an unused file also
counts), the substitute font file, the tool versions that `manifest.json` records under `tools`
(pipeline, pack format, one per converter, Pillow with libjpeg-turbo, zlib and FreeType, ffmpeg
with its three libraries), and the pipeline's own Python files (`tools/assets/*.py`,
`tools/asset_inventory.py`; hashed in addition to the hand-bumped versions, so a forgotten bump
cannot give a stale hit). If `manifest.json` in the output folder has the same key and the four
packs on disk have the size and SHA-256 recorded there, it prints `[OK] assets up to date` and
exits without converting. Otherwise it prints `[INFO] rebuilding all assets: <reason>` and rebuilds
everything. Reasons: `no manifest.json`, `manifest.json has no usable cache record`,
`manifest.json is from another pipeline version`, `inputs or tool versions changed`,
`<pack> is missing`, `<pack> does not match the manifest`. A rebuild deletes the old
`manifest.json` first and writes the new one last, through a rename: a build that stops half way
has no manifest, so the next run rebuilds. The key does not depend on where the checkout lives or
on file times. Measured 2026-12-02 (4 cores, files in the page cache): full run 24.2 s, run with
nothing changed 0.27 s (it hashes 302 files, 60 MB, and the four packs).

**The reader** (`src/engine/assets/pack.{h,cpp}`, namespace `assets`). Plain C++17 over `std::FILE`
(`fopen("app0:assets/game.pak", "rb")`); no Vita, vitaGL or SoLoud header. `Pack::Open(path,
expectedPackId)` checks, in this order: file size at least 64 and under 2 GiB; magic `VPAK`;
version 1; header size 64; header bytes 40 to 63 zero; pack id equals the expected one; header file
size equals the real size; file size and data start multiples of 4096; TOC offset at least 64, TOC
end not past the strings offset, strings end not past the data start, data start not past the file
end. Then for every TOC record: path length not 0, path inside the strings and only `[a-z0-9_.-/]`;
flags 0; data offset a multiple of 4096; data inside `[data start, file size]`; path strictly
greater than the previous (byte order, a prefix first). On the first failure `Open` returns a
`Status` (named values, `StatusText` for logs) and keeps nothing open. Not checked: data ranges
overlapping each other, the type byte (the converters add types), the CRC (on demand with
`assets::Crc32`, zlib polynomial, byte-wise table). `Find(path)` is a binary search on the
normalised path (it does not normalise); `Read(index, buffer, capacity)` copies the stored bytes
(`BufferTooSmall` if short; the caller compares the CRC with `Entry::crc32`). `Open` makes the only
heap allocation: one block of 32 bytes per entry plus the path strings (menu 1 entry, game 171, en 30,
ru 30: under 12 KiB for all four); nothing is allocated after it. One thread at a time per `Pack`.

`tests/pack_reader_port.py` repeats these rules in Python in the same order, with the same status
names, because the reader cannot be run on a host (D-110). `tests/test_pack_reader.py` opens the four
real packs with the port and compares every entry with the writer's own reader and the manifest;
reads and CRC-checks every entry; looks every name up and a set of near-misses; then damages a
pack with 154 entries one rule at a time (every status, at several TOC positions around the
64-record read chunks) and injects read failures. Further tests compare the port with the C++ text
(status list and texts, constants, path alphabet, no platform headers) and the boot check's sample
list and buffer size with the real packs. That proves the rules, not the C++ compile or run:
the C++ was checked with `clang++ -fsyntax-only` only.

**The boot check** (`src/main.cpp`, `RunAssetCheck`, runs after the clock profile is applied and
before the renderer starts; temporary, the loaders of M3 and later replace it). It opens the four packs,
reads the first and last entry of each (menu has one entry, so only its first), then
`sfx/button.ogg.2d` (menu), `gfx/pretext.ttf.f128` and `gfx/npc/mental.b3d.h` (game) by name, ten reads and
5,255,697 bytes in all, computes each CRC-32 and compares it with the TOC. The reads go to one static buffer of 1,597,440
bytes: the largest sample is `sfx/radio/radiomusic.ogg.3d`, the last entry of `game.pak`, 1,595,985
bytes, rounded up to 4 KiB. If a later pipeline change makes a sample bigger, the check logs
`read failed: buffer too small` and fails: raise the constant. Everything goes to
`ux0:data/DAVG00087/boot.log` through `platform::Log`; a failure never stops the boot. A good run
writes (from the packs of the 2026-12-02 measurement; the sizes and CRCs of `pcm`, `texture`, `mesh` and `font` entries can differ
with other ffmpeg, Pillow or FreeType versions, the entry counts, the `ogg` entries and the word `ok` do not; since D-190
`radiomusic.ogg.3d` has 1,591,871 bytes, CRC 0x3e41f0f6):

```text
ASSETS: checking app0:assets/*.pak, sample buffer 1597440 bytes
ASSETS: pack menu.pak entries=1 size=184320 header+toc=ok
ASSETS: pack game.pak entries=171 size=43814912 header+toc=ok
ASSETS: pack en.pak entries=30 size=7630848 header+toc=ok
ASSETS: pack ru.pak entries=30 size=9416704 header+toc=ok
ASSETS: sample menu.pak [first] sfx/button.ogg.2d type=2 size=176516 crc=0x87812fee toc=0x87812fee ok
ASSETS: sample game.pak [first] gfx/act_maze.x.m type=4 size=28800 crc=0x85ce68c0 toc=0x85ce68c0 ok
ASSETS: sample game.pak [last] sfx/radio/radiomusic.ogg.3d type=3 size=1595985 crc=0xb9431111 toc=0xb9431111 ok
ASSETS: sample en.pak [first] gfx/intro1.jpg.img type=1 size=259216 crc=0x0e24d27e toc=0x0e24d27e ok
ASSETS: sample en.pak [last] sfx/radio/radioending.ogg.2d type=3 size=647496 crc=0x757943b5 toc=0x757943b5 ok
ASSETS: sample ru.pak [first] gfx/intro1.jpg.img type=1 size=259216 crc=0x78557222 toc=0x78557222 ok
ASSETS: sample ru.pak [last] sfx/radio/radioending.ogg.2d type=3 size=482075 crc=0xa86648ab toc=0xa86648ab ok
ASSETS: sample menu.pak [name] sfx/button.ogg.2d type=2 size=176516 crc=0x87812fee toc=0x87812fee ok
ASSETS: sample game.pak [name] gfx/pretext.ttf.f128 type=5 size=1399605 crc=0x24036754 toc=0x24036754 ok
ASSETS: sample game.pak [name] gfx/npc/mental.b3d.h type=4 size=230272 crc=0x25218d77 toc=0x25218d77 ok
ASSETS: 10 samples read and checked in <ms> ms
ASSETS: OK
```

Any problem writes `ASSETS: FAIL <reason> (<n> failure(s))` as the last ASSETS line, after the
per-item lines (`header+toc=<reason>`, `MISMATCH`, `read failed: <reason>`, `not found`).

### Runtime loading (M3 step 3.2)

Proposed as D-134; nothing below has run on a Vita. Code: `src/engine/assets/{texture,mesh,font}_entry.cpp`
(decoders), `src/engine/render/{texture,mesh,font,resource_set}.cpp` (GPU objects), the Python twin
`tests/loader_port.py`. The decoders check every rule of the entry formats above and refuse an entry that breaks
one; the loader stops at the first refusal (D-015).

| Entry | GPU object | Sampler and layout |
|---|---|---|
| texture (3D, flag `0x8000` clear) | one `glCompressedTexImage2D` per stored level, `GL_COMPRESSED_RGB_S3TC_DXT1_EXT`, `..RGBA_S3TC_DXT1_EXT` or `..RGBA_S3TC_DXT5_EXT` | minification `LINEAR_MIPMAP_LINEAR` with a chain (`LINEAR` for one level), magnification `LINEAR`; wrap `REPEAT`, `CLAMP_TO_EDGE` on S for flag 16 and on T for flag 32 |
| texture (2D image, `0x8000`) | one level | `NEAREST` both ways, `CLAMP_TO_EDGE` (Blitz `DrawImage` is an unfiltered copy; S-2 on the Vita showed nearest) |
| mesh | per surface one `GL_ARRAY_BUFFER` (the stored interleaved block as it is) and one `GL_ELEMENT_ARRAY_BUFFER` (u16) | attribute 0 position (3 floats at 0), 1 UV set 0 (2 floats at 12), 2 UV set 1 (2 floats at its offset, `world_ffp_lm`); front faces clockwise |
| font | A8 `GL_ALPHA` atlas, level 0 uploaded, `glGenerateMipmap` when the entry stores a chain | magnification `NEAREST`, minification `LINEAR_MIPMAP_LINEAR` (`LINEAR` for one level), clamp |

Findings from reading vitaGL (`third_party/vitaGL/source`, pinned commit):

* **Compressed levels are laid out on power-of-two boxes.** `gpu_alloc_compressed_texture` sizes a texture
  from `nearest_po2(width)` x `nearest_po2(height)`. A 960 x 540 image therefore takes the memory of
  1024 x 1024 (524,288 bytes DXT1, stored 259,216), a 640 x 480 image that of 1024 x 512. The six full-screen
  images and the two `scp` images cost 3.2 MiB instead of 1.8 MiB: the plan's "about 3.5 MiB" (section 12.1)
  was the right size for the GPU, even though the converter does not pad any more. The earlier note "the
  GPU-resident set is the stored size" holds for the mip-mapped textures only. `gpu_sizes.h` states the rule.
* **A8 mip levels are generated, not uploaded.** vitaGL builds the chain of an A8 texture itself
  (`glGenerateMipmap`), so only level 0 of the font atlas is sent; the stored font chain is the reference for
  what the generator should produce.
* **Tail levels of a DXT chain.** For 2 x 2 and 1 x 1 levels the swizzling copy
  (`sceGxmTransferCopy(w / 4, ...)`) is handed a width of 0. The loader uploads every stored level as the task
  requires, and the mip strip (page a/6 of the debug screen) shows a wrong tail as noise or a dark square. If it
  does, the fix is to stop uploading at the 4 x 4 level (one line in `render/texture.cpp`); D-134 asks the owner.
* **Temporary upload memory** vitaGL allocates during an upload is freed when a frame is swapped, so the
  loader calls a progress hook (one frame every 2 MiB of stored bytes, three frames at the end).

Expected load numbers (computed by `tests/test_loader_port.py` from the real packs, English set = `game.pak` +
`en.pak`; the Russian set is the same size). "GPU est." follows `gpu_sizes.h`; the console log also shows what
`vglMemFree` measured.

| Type | Entries | On disk | GPU est. | RAM kept |
|---|---:|---:|---:|---:|
| texture | 39 | 14,337,168 | 16,144,160 | 0 |
| mesh | 49 | 1,518,688 | 1,398,712 | 992,828 (891,000 collision copies, 101,828 skin section) |
| font | 2 | 1,417,557 | 1,414,520 | 3,072 (glyph tables) |
| total | 90 | 17,273,413 | 18,957,392 | 995,900 |

That is about 18.1 MiB on the GPU and 1.0 MiB in RAM against the plan's budget of about 60 MiB (section 11),
before audio. Largest entry 1,399,605 bytes (`gfx/pretext.ttf.f128`): the loader's one read buffer is
1,400,832 bytes.

Log lines the loader writes to `boot.log` (the Vita fills in the numbers):
`RESOURCES: pack ...`, `MEM before loading: ...`, one `RESOURCES: textures|meshes|fonts count= disk= gpu_est=
gpu_measured= cpu= read_ms= upload_ms= total_ms= read_MBps=` per type, `RESOURCES: total ...`,
`MEM after loading: ...`, `RESOURCES: OK` or `RESOURCES: FAIL <pack> <entry>: <reason>`.

### Requirements

1. Input: the reference tree (never modified). Output: generated into the build directory by
   `build.sh`, cached on input hashes, never committed (D-121).
2. Deterministic: same input gives byte-identical output; record tool versions.
3. Only ship files the inventory marks as used, plus the RU overlay (D-106).
4. Lowercase, `/`-separated, space-free output paths; a manifest maps original Blitz paths to
   packaged paths.
5. Meshes: convert `.x` and `.b3d` to a compact binary the engine loads directly (positions,
   UVs, vertex colours, brushes, skinning for `mental.b3d`). Preserve Blitz3D's left-handed
   coordinates and winding (port the logic of `reference/blitz3d/blitz3d/loader_x.cpp` and
   `loader_b3d.cpp`). `reference/web-port/tools/` documents format quirks (hints only). Static
   models are done in step 4 (see "Static meshes"), the skinned `mental.b3d` in step 5 ("Skinned
   mesh").
6. Textures: DXT1 for opaque, DXT1 with 1-bit alpha for masked, DXT5 when the image has alpha,
   with mipmaps for 3D textures (plan §12.1). Done in step 2, see below.
7. Audio: sounds of 5 s or less are decoded offline to 16-bit PCM (mono for `Load3DSound`,
   44.1 kHz) with `ffmpeg` plus our own downmix/resample code; longer sounds and music stay the
   original Ogg bytes, renamed only (D-121, plan §12.2). Done in step 3, see "Audio".
8. Fonts: TTF to bitmap atlas plus metrics at the sizes the game uses (D-103). Done in step 6, see
   "Fonts".

## Pictures made for the port, the boot image and the intro video (M6 step 6.6, D-154)

- `menu.pak` gains `gfx/scp_emblem.png.img`: 128 x 128, opaque DXT1, one level, 8,208 bytes (entry type texture, flag 0x8000 like every 2D image).
  `tools/assets/port_images.py` draws it, white on black, from the owner's `tools/art_sources/scp_foundation_emblem.svg` (the plan adds the item
  to the menu pack, the cache key hashes the SVG, the manifest `uses` line says "port: credits card emblem ..."). Tests: `tests/test_boot_66.py`.
- `menu.pak` gains `gfx/save_icon.png.img`, the save icon: 64 x 64, **DXT5** with its own soft alpha (straight, one level, 4,112 bytes, flags
  0x8002), drawn at 1:1 over the running picture. `tools/make_save_icon.py` draws the source `tools/art_sources/save_icon.png` (`--check` compares);
  `PortImage.alpha` in `tools/assets/port_images.py` keeps the alpha. Tests: `tests/test_save_icon.py`.
- `sce_sys/pic0.png` (system boot image): `tools/make_boot_image.py`, 960 x 544, 8-bit palette, scplogo scaled to 960 x 540 on black.
- `assets/video/davilkus_intro.mp4` is packaged as is (`app0:assets/video/`, not in a pack: the system's player reads the file). H.264 Main@3.1
  960x544 24 fps + AAC-LC 48 kHz stereo, 6.0 s, 553 KB, BT.709 tags (`tools/video/encode_intro.sh`).
