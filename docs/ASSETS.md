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

Entry point: `python3 tools/assets build [--out build/assets] [--jobs N]` (`verify` re-reads
the packs and checks them against `manifest.json`). Code: `tools/assets/` (`paths.py`
normalisation, `plan.py` what ships where, `pack.py` format, `manifest.py`, `cli.py`, and for
textures `uses.py`, `textures.py`, `resize.py`, `dxt.py`). Standard library plus Pillow (it only
decodes JPG/PNG, D-121); `ffmpeg` arrives with the audio converter. Same input and tool versions
give byte-identical output (no timestamps, sorted entries, the same bytes for any `--jobs`).

**Status (M2 step 2 of 7):** step 1 (packs, manifest, paths) and step 2 (textures and images,
below) are done. Every JPG/PNG is now a `texture` entry (DXT). Meshes, fonts and audio are
still stored *unconverted* (type `raw`, or `ogg` for Ogg Vorbis); their converters in the next
steps change the entry type and size, not the layout. `build.sh` does not run the pipeline yet
(step 7). A full run converts 47 texture entries in about 48 s on one core (13 s with 4 cores,
`--jobs 4`, the default is the CPU count); step 7 adds the input-hash cache.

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

Entry types: 0 `raw`, 1 `texture` (JPG/PNG, see below), 3 `ogg`. Further values are assigned by
the converters (never reused). `meta0`/`meta1` are 0 except for textures (width and height of
level 0).
`menu.pak` is loaded at boot; `game.pak` and the active language pack on Play. The loading
screen `gfx/scp.jpg` lives in the language pack, so that pack is mounted before the game set.

`manifest.json` (host side; the pack TOC is what the engine uses): `manifest_version`,
`tools` (pipeline version, pack format version, per-converter versions, Pillow, libjpeg-turbo
and zlib versions; later also ffmpeg), `entries` sorted by pack then path, `missing`, `missing_model_textures`
(`mental.b3d` -> `mental.png`, ignored) and `not_shipped` (unused, replaced, overlay files
without an English file). Each entry has `blitz` (original on-disk path in Blitz spelling, e.g.
`GFX\npc\173.jpg`), `path`, `pack`, `type`, `size` (stored), `source_size`, `source_sha256`,
`crc32`, `overlay` (Russian entries) and `code_spellings` (how the code spells it when that
differs, e.g. `GFX\pretext.ttf`). Texture entries add `kind`, `width`, `height`, `format`,
`mips`, `flags`, `source_width`, `source_height` and `uses` (the call sites that need them).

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

Mips: width and height halve (minimum 1) down to 1x1: 1024x1024 has 11 levels, 512x1024 11,
128x256 9, 512x512 10.

#### Conversion rules

* **Alpha** follows the original (table above). A consequence: `map/radio.png` is an RGBA file
  but loaded through a model (flags 0), so its alpha is ignored and it is opaque DXT1;
  `scplogo.png` (RGBA, alpha all 255) is opaque too; `glimpse4.png` is RGB without alpha, so
  its alpha is the grey level (R+G+B)/3, DXT5; `glimpse1-3.png` use their real alpha, DXT5.
* **Size of a 3D texture:** the next power of two (nearest-neighbour stretch up, as Blitz), at
  most 1024, **except** the 567x567 NPC textures, which become 512x512 (D-118) by an area
  average (a nearest shrink would alias). `map/spinnen_bein_tex_2.jpg` 74x202 becomes 128x256,
  `npc/glimpse4.png` 434x529 becomes 512x1024 (Blitz does the same). Blitz also clamps to the
  graphics card's limits (square only, aspect ratio, maximum size); those depend on the PC and
  are not reproduced.
* **Size of a 2D image:** native, except the images the code `ScaleImage`s to the whole screen
  (`intro1-5.jpg` 1920x1080, `scplogo.png` 1280x720, `game.bb:390, 738`): area-averaged down to
  960x540 (plan 12.1). Non-power-of-two DXT works on the Vita (S-2), so no padding. `scp.jpg` and
  `scpdone.jpg` stay 640x480. `scpdone.jpg` is converted as it is, including its "Press SPACEBAR"
  line (D-123, Open).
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

#### Measured (M2 step 2, 2026-12-02; Python 3.13, Pillow 13.0.0)

47 texture entries: 43 DXT1, 4 DXT5, 0 DXT1 with 1-bit alpha (35 DXT1 + 4 DXT5 in the English
set; the Russian pack repeats 8 images, the intros, `scp`, `scpdone`, `label`).

| Group (English set) | Entries | Stored size | Source files | Plan 12.1 |
|---|---:|---:|---:|---|
| 3D textures (with mips) | 30 | 12.11 MiB | 8.35 MiB | about 14.9 MiB (it kept the NPC textures at 1024 before D-118; 5 x 0.5 MiB less now) |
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
of the encoder). Median 40.7 dB, mean 40.0 dB over the 47 entries; worst five:

| Entry | RGB PSNR |
|---|---:|
| `game: gfx/map/door.jpg.t9` | 29.49 dB |
| `game: gfx/npc/clothwander.jpg.t9` | 30.73 dB |
| `en: gfx/map/label.jpg.t9` | 32.61 dB |
| `game: gfx/brickwall_a2.jpg.t9` | 32.91 dB |
| `ru: gfx/map/label.jpg.t9` | 33.12 dB |

The three DXT5 alpha channels measure 46-49 dB. These are quality figures of the DXT step only
(the same textures through Pillow's own DDS writer, as an outside yardstick, came out 2-3 dB lower).
Nothing here was seen on the Vita: how the textures look, whether vitaGL accepts the mip tail
(2x2 and 1x1 levels as single 4x4 blocks) and the filtering cost are untested until the engine
renders them.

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
6. Textures: DXT1 for opaque, DXT1 with 1-bit alpha for masked, DXT5 when the image has alpha,
   with mipmaps for 3D textures (plan §12.1). Done in step 2, see below.
7. Audio: sounds of 5 s or less are decoded offline to 16-bit PCM (mono for `Load3DSound`,
   44.1 kHz) with `ffmpeg` plus our own downmix/resample code; longer sounds and music stay the
   original Ogg bytes, renamed only (D-121, plan §12.2).
8. Fonts: TTF to bitmap atlas plus metrics at the sizes the game uses (D-103).
