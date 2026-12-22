# Shader Baker

A small separate Vita app (own VPK, Title ID `DAVG00088`, never shipped to players) that compiles the
game's shaders on the developer's console and exports them as precompiled programs, so the game never
compiles a shader and players do not need `libshacccg.suprx` (D-101). It is built against the same pinned
vitaGL as the game (`third_party/vitaGL`, `NO_DEBUG=1 NO_SPLASHSCREEN=1`; only the baker archive also has
`HAVE_SHARK_LOG=1`, which gives it the compiler's messages). Design and every choice: D-133.

## What is where

| What | Where |
|---|---|
| Shader sources, one vertex and one fragment file per program (Blitz equations in the comments) | [`src/engine/render/shaders/`](../../src/engine/render/shaders/) |
| The program table: names, source files, attribute locations, uniform names (shared by the baker and the game) | [`src/engine/render/shader_programs.h`](../../src/engine/render/shader_programs.h) |
| The baker | `main.cpp` (+ `sha256.h`, `manifest.h`), built by `tools/graphics_probe/CMakeLists.txt` |
| Baked result, committed by the maintainer | [`baked/`](baked/): `<program>.bin` for every program and `manifest.json` |
| Build check and staging into the game package | [`tools/check_shaders.py`](../check_shaders.py) |
| The game side (loads every program at boot) | `src/engine/render/shader_registry.{h,cpp}` |

## The programs

`world_ffp`, `world_ffp_lm`, `sign_text`, `ui_2d`, `ui_text`, `fx_blur`, `fx_fade`, `post_final` and, since M4 step 4.2,
`world_skinned` (the animated enemy; D-140; its fragment stage is `world_ffp.frag`; **never compiled before the first bake
of step 4.2**) and, for OB-002, `world_ffp_bump` (the walls' relief; D-183; **never compiled before its first bake**). Why these and why two world variants:
[D-133](../../docs/DECISIONS.md). Run `python3 tools/shader_variants.py build/vita/assets` after
`./build.sh` to see which variant each converted surface needs.

## Bake (owner, on the Vita)

Needs `ur0:data/libshacccg.suprx` in its normal place (the compiler). With VitaShell USB mode on and the
Shader Baker closed:

```bash
./deploy.sh --target shader_baker --debug --drive E:
```

On Windows use `.\deploy.cmd --target shader_baker --debug --drive E:`. Start **Shader Baker**. It

1. bakes the two graphics-probe programs (`probe.bin`, `texture.bin`, as before) and every program of the
   table: compile, link with the attribute locations of the table, check that every uniform of the table
   exists in the linked program, export with `glGetProgramBinary`;
2. only if **every** program passed, writes all binaries and `manifest.json` together (the old
   `bake-pending` / `bake-work` transaction, now for the whole set), to
   `ux0:data/DAVG00087-shaders/` (`E:\data\DAVG00087-shaders\`);
3. shows one line per program with a green or red mark and, at the bottom, `PASS: WROTE ALL PROGRAMS AND
   MANIFEST.JSON` (green) or `FAIL: ...` (red); `baker.log` in the same folder has the compiler messages;
4. exits when you press **Cross** or **Circle**.

If a bake was interrupted and `E:\data\DAVG00087-shaders\bake-pending` exists, keep it and run the baker
again with the compiler available (it restores the previous set first).

### What to send back

Copy from `E:\data\DAVG00087-shaders\` and send to the maintainer: `manifest.json`, the ten game programs
(`world_ffp.bin`, `world_ffp_lm.bin`, `sign_text.bin`, `ui_2d.bin`, `ui_text.bin`, `fx_blur.bin`,
`fx_fade.bin`, `post_final.bin`, `world_skinned.bin`, `world_ffp_bump.bin`) and `baker.log`. The maintainer commits them to
`tools/shader_baker/baked/` (the new `manifest.json` replaces the old one; the nine older binaries come with it, they are
rewritten by the same bake) and empties `PENDING_BAKE` in `tests/test_shaders.py`. Do **not** replace the repository's `probe.bin`: the
bake also rewrites `probe.bin` and `texture.bin` for the Graphics Probe, but the boot triangle's `probe.bin`
has its own record ([baked/README.md](baked/README.md)) and a new export would not match `probe.json`.
If any line is red, send `baker.log` and a photo of the screen instead.

## The manifest

`manifest.json` (written by `manifest.h`, read by `check_shaders.py`):

```json
{"format": 1, "baker": "DAVG00088", "vitagl_commit": "<40 hex>",
 "programs": [{"name": "world_ffp", "binary": "world_ffp.bin", "size": 1234, "sha256": "<hex>",
               "sources": {"world_ffp.vert": "<hex>", "world_ffp.frag": "<hex>"}}]}
```

`size` and `sha256` are those of the exported file (a 12-byte envelope, `VBP1`, size and FNV-1a checksum,
then vitaGL's program binary: `src/engine/render/shader_binary.h`); `sources` are the SHA-256 of each
shader source file exactly as packaged in the baker VPK (a stage shared by two programs, `ui_2d.vert`, is
listed under both). Sources are LF text (`.gitattributes`), so the hashes are the same on every checkout.

## The build check (no stale binary is ever shipped)

`./build.sh` for the game runs `tools/check_shaders.py --stage` before packaging. It stops, naming the
program, if:

- a program of the table has no manifest entry or no binary, or the manifest lists one the table does not;
- a source changed after the bake (the SHA-256 differs), a source is missing, or a source file in the folder
  is used by no program;
- the manifest was baked with another vitaGL commit than `third_party/vitaGL` pins now;
- a binary differs from the size or SHA-256 in the manifest, or its envelope or checksum is invalid.

There is no fallback and no option to build anyway (D-015). The fix is always the same: change the
source, re-bake, commit the new files together. A vitaGL pin or build-flag change is a re-bake too.
Probe VPKs (`--target shader_baker`, `graphics_probe`, ...) do not run the check.

## Using the baked programs in the game

The game packages each binary as `app0:assets/shaders/<program>.bin`. At boot `shader_registry` reads every
program of the table with `glProgramBinary`, checks `GL_LINK_STATUS`, the attribute locations and every
uniform, and writes `SHADER: <name> ok <bytes>` per program and `SHADERS: OK` or
`SHADERS: FAIL <program>: <reason>` to `ux0:data/DAVG00087/boot.log`. A failure never stops the boot.

## Rules

- The game itself never compiles: no `glCompileShader`, no fixed-function emulation (`tests/test_shaders.py`
  greps `src/` for it).
- Same vitaGL commit and flags as the game (`NO_DEBUG=1 NO_SPLASHSCREEN=1`), so the binary format matches.
- Never edit a baked file by hand. `manifest.json` and the binaries belong together.
