# shader_baker — to-do

The [graphics probe](../graphics_probe/README.md) implements a developer-only baker for a
triangle program and a texture-sampling program. The full game shader set and manifest are
future work. The baker will compile the game's shaders into precompiled binaries so
the game never compiles shaders at runtime and players do not need `libshacccg.suprx`
(decision D-101 in `docs/DECISIONS.md`).

## What it is

A small separate Vita app (its own VPK and Title ID, never shipped to players) built against the
same pinned vitaGL as the game. It runs on the developer's console, which has
`ur0:data/libshacccg.suprx` installed.

## What it does

1. Reads the shader sources (planned location: `src/engine/render/shaders/`, one vertex and one
   fragment source per program).
2. Compiles and links each program with vitaGL (`glCompileShader`, `glLinkProgram`), using the
   same attribute bindings the game uses.
3. Exports each linked program with `glGetProgramBinary` to
   `ux0:data/DAVG00087-shaders/<program>.bin`, plus a manifest listing every program and a hash
   of its sources.
4. Shows a pass/fail list on screen and exits.

The developer copies the `.bin` files and the manifest into the repository (planned location:
`assets/shaders/`), commits them, and the game loads them with `glProgramBinary`.

## Rules

- The game itself never compiles: no `glCompileShader`, no fixed-function emulation.
- At boot the game checks that every program in the manifest exists and loads; if not, it shows
  a clear error (docs/TODO.md, boot sequence step 3).
- Re-bake whenever a shader source or the vitaGL pin changes. A build check should fail if the
  source hashes no longer match the manifest, so stale binaries are never shipped.
- Same vitaGL commit and build flags as the game (`NO_DEBUG=1 NO_SPLASHSCREEN=1`), so the binary
  format matches.

## Open details (decide when writing it)

- Exact file locations above (`src/engine/render/shaders/`, `assets/shaders/`).
- Whether copying the baked files from the console back into the repository is manual (VitaShell
  USB) or scripted with `tools/deploy.py`'s drive detection.
- Its Title ID (a separate one, e.g. `DAVG00088`, so it never collides with the game).
