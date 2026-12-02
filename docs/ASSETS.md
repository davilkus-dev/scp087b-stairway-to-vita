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
textures `uses.py`, `textures.py`, `resize.py`, `dxt.py`; for sounds `sounds.py`, `audio.py`; for
meshes `xfile.py`, `mesh.py`).
Standard library plus Pillow (it only decodes JPG/PNG, D-121) and the `ffmpeg` / `ffprobe`
commands (they only decode Ogg Vorbis, D-121; if they are missing the build stops, D-015). Same
input and tool versions give byte-identical output (no timestamps, sorted entries, the same
bytes for any `--jobs`); a different ffmpeg build is a different tool version and may decode to
different samples (see "Audio", Determinism).

**Status (M2 step 4 of 7):** step 1 (packs, manifest, paths), step 2 (textures and images),
step 3 (audio) and step 4 (static meshes, below) are done. Every JPG/PNG is a `texture` entry
(DXT); every Ogg is a `pcm` entry (short sounds) or an `ogg` entry (the original bytes); every
shipped `.x` and the static `endingScene.b3d` is a `mesh` entry. The skinned `npc/mental.b3d`
(step 5) and the font (step 6) are still stored *unconverted* (type `raw`); their converters
change the entry type and size, not the layout. `build.sh` does not run the pipeline yet (step
7). A full run (47 texture entries, 113 sound uses, 48 meshes) takes about 30 s with 4 cores
(`--jobs 4`; the default is the CPU count; the meshes are 1.4 s of that in one process), see the
measurements below; step 7 adds the input-hash cache.

### What ships

`tools/asset_inventory.py` decides: files the code loads (dynamic names included) plus the
textures named by the loaded models. Unused files (33, plan §13) are not shipped. Two groups
the code does use are dropped as replaced (plan §13): the seven `GFX/launcher*` images and
`GFX/npc/player.jpg`. Files the code asks for that do not exist (`GFX/Courier.ttf`,
`SFX/Monsters/act_radio6.ogg`, `SFX/Events/transision.ogg`) stay absent: no entry, no
placeholder. `manifest.json` lists them under `missing` for the build report only. A Russian
overlay file is shipped only if its English counterpart ships. See D-122 for the assignment.

| Pack | Content | Entries (step 3) |
|---|---|---:|
| `menu.pak` | `sfx/button.ogg.2d` | 1 |
| `game.pak` | language-neutral gameplay set | 170 (since step 4 its file is 40.55 MiB, the raw models were 4.7 MiB more) |
| `en.pak` | English version of every path the Russian overlay replaces | 30 |
| `ru.pak` | the Russian overlay version of the same 28 paths | 30 |

(Step 1 had 1, 169, 28 and 28 entries: one file, one entry. Since step 2 a file loaded both ways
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
see "Audio"), 3 `ogg` (original Ogg Vorbis bytes), 4 `mesh` (static model, see "Static meshes").
Further values are assigned by the converters (never reused). `meta0`/`meta1` are 0 except for
textures (width and height of level 0), sounds (`pcm` and `ogg`: frame count and sample rate)
and meshes (vertex count and triangle count, summed over all surfaces).
`menu.pak` is loaded at boot; `game.pak` and the active language pack on Play. The loading
screen `gfx/scp.jpg` lives in the language pack, so that pack is mounted before the game set.

`manifest.json` (host side; the pack TOC is what the engine uses): `manifest_version`,
`tools` (pipeline version, pack format version, per-converter versions, Pillow, libjpeg-turbo
and zlib versions, and `ffmpeg`: program version plus libavcodec, libavformat and libavutil), `entries` sorted by pack then path, `missing`, `missing_model_textures`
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
entries the surfaces name), `notes` (loader messages, empty today) and `uses`.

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
  Only the 2D copies are ever played; `SoundSFX` and `SoundSFXReverb` (the 3D copies) are never
  used (`game.bb:3371-3372, 3417-3418, 4065`). They ship because the inventory marks the files as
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

Decision: D-129 (**Proposed**; it builds on D-012, D-107, D-125, D-126). Code: `tools/assets/
xfile.py` (the `.x` text reader), `tools/assets/mesh.py` (the loaders, `LoadMesh` collapse, entry
writer), `cli.py` (jobs, texture links). Tests: `tests/test_mesh.py`, the independent reader
`tests/mesh_reader.py`, and `python3 tests/mesh_report.py` (re-reads a finished build).

**What converts:** the 48 model files `game.bb` loads (47 `LoadMesh`, one `LoadAnimMesh`; the
tool derives them from the call sites, `mesh.collect_uses`): `GFX/map*.x`, `map_*.x`,
`mapending*.x`, `mapnothing.x`, `ending.x`, `act_maze.x`, `elevator.x`, `endingScene.b3d`
(`game.bb:2221-2268`) and `GFX/map/radio.x` (`5174`), which are `LoadMesh`; and
`GFX/map/spider.x`, which is `LoadAnimMesh` (`4428`). `npc/mental.b3d` (skinned, `LoadAnimMesh` at
`2018`) stays `raw` until step 5. A model file reached by any other command, or a `.x` with
animation data, a `.b3d` with bones or keys, stops the build (D-015). `server.bb` is not read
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
| Header, 48 bytes | `'VMSH'`, u16 version (1), u16 load kind (0 collapsed, 1 hierarchy), u16 node count, u16 surface count, u32 vertex count, u32 triangle count, u32 node table offset (48), u32 surface table offset, u32 string table offset, u32 string table size, u32 data offset, u32 total size (= entry size), u32 reserved (0) |
| Node, 52 bytes each | i16 parent (-1 for the root; a parent always has a smaller index), u16 first surface, u16 surface count, u16 name length, u32 name offset (into the strings), f32 position[3], f32 scale[3], f32 rotation w, x, y, z. The values are what Blitz's `Entity` holds after loading (see `parseFrame` above). A collapsed mesh has one node (empty name, identity); a hierarchy has the root `MeshModel`, then every frame depth first in file order. Surfaces belong to nodes in consecutive ranges. |
| Surface, 56 bytes each | u32 vertex count, u32 triangle count, u32 vertex block offset, u32 index block offset, u8 r g b a (brush colour and alpha, `round(x*255)`), u8 blend (**effective** `Brush::getBlend`: 0 replace, 1 alpha, 2 multiply, 3 add), u8 vertex flags (1 vertex colours stored, 2 UV set 1 stored), u16 fx (the brush fx with the alpha-test bit `0x2000` set by a masked texture 0, as `getBlend` leaves it), u8 texture count (0-2), then two texture records of 12 bytes: u32 name offset, u16 name length, u8 slot, u8 texture blend (`gxScene` blend of the texture, 2 = multiply), u16 texture flags (1 = `TEX_COORDS2`, the second UV set), u16 zero; unused records are zero. |
| Strings | ASCII, not NUL terminated, padded to 4: node names and **texture entry names** (`gfx/brickwall.jpg.t9`, `gfx/endingscene_lightmap0.jpg.t57`: the packed name with the effective flags of D-125) |
| Per surface, in order | the vertex block, then the index block (u16 triangles, `3 x u16` each, **in Blitz order**, padded with zeros to 4 bytes) |
| Vertex | f32 x, y, z, f32 u, v (UV set 0), then u8 r g b a **only if the surface has a vertex that is not white** (flag 1), then f32 u, v (UV set 1) **only if a texture of the surface uses `TEX_COORDS2`** (flag 2). Stride 20, 24, 28 or 32. |

Texture links: every texture a surface names must be an existing entry **with the flags Blitz
uses for a brush texture** (`.x`: 0, so `.t9`; `.b3d`: the `TEXS` flags `& 0xffff`, so `0x10031`
gives `.t57`; `uses.effective_flags`), looked up in the packs of the texture converter. A missing
one stops the build. The only exception, `mental.b3d -> mental.png`, is not converted here (step
5). 17 distinct texture entries are named by the 48 meshes (`manifest.json`, `textures`).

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
   models are done in step 4 (see "Static meshes"); the skinned `mental.b3d` is step 5.
6. Textures: DXT1 for opaque, DXT1 with 1-bit alpha for masked, DXT5 when the image has alpha,
   with mipmaps for 3D textures (plan §12.1). Done in step 2, see below.
7. Audio: sounds of 5 s or less are decoded offline to 16-bit PCM (mono for `Load3DSound`,
   44.1 kHz) with `ffmpeg` plus our own downmix/resample code; longer sounds and music stay the
   original Ogg bytes, renamed only (D-121, plan §12.2). Done in step 3, see "Audio".
8. Fonts: TTF to bitmap atlas plus metrics at the sizes the game uses (D-103).
