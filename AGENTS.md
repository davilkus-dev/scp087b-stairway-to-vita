# Agent instructions — SCP-087-B Extended Edition PS Vita port

Native PS Vita port (VitaSDK, C++17, CMake/Ninja, built in WSL2 Ubuntu) of the Blitz3D game
SCP-087-B Extended Edition v4.1, by Davilkus Games. Goal: behave like the original. The engine
is meant to be reused later for SCP – Containment Breach. Current stage: `src/main.cpp` boots the
vitaGL renderer and presents a triangle from a baked program packaged in the game VPK.

**Stack (docs/STACK.md):** vitaGL for graphics, SoLoud for audio, direct Vita APIs for system
services, offline-converted assets (DXT textures, own mesh format, baked bitmap fonts, original
Ogg audio). PS Vita only — no PC build. Tested in Vita3K, accepted on hardware.

## Read first

1. `README.md` — commands and repository map.
2. `docs/STACK.md` and `docs/DECISIONS.md` — what is Accepted, Proposed, Open. **Open items
   are the owner's call.**
3. For gameplay work: `docs/SOURCE_MAP.md` (where), `docs/PORTING_GUIDE.md` (how).
4. `reference/README.md` — what each reference snapshot is and how far to trust it.

## Hard rules

- **`reference/` is read-only.** Never edit, reformat, re-encode, move or delete anything in it.
  `reference/original/SHA256SUMS` must keep verifying.
- **Do not commit, push, tag or create branches** unless the owner asks in this session.
- **Do not implement an Open decision** (currently: performance targets D-108). Proposed
  items (D-010, D-011, D-104) may be followed but confirm before
  building anything large on them. You may add options/evidence to `docs/DECISIONS.md`.
- **One implementation per subsystem, no fallbacks (D-015).** Use only the libraries in
  `docs/STACK.md`. Never add a second backend, an "if unavailable, use X" path, or runtime
  switching between implementations. No SDL, OpenAL, native GXM renderer, FreeType or runtime
  image decoders. No PC/desktop build (D-110).
- **Precompiled shaders only (D-101):** never call `glCompileShader` and never use vitaGL's
  fixed-function emulation (`glBegin`, built-in lighting/fog/texenv) in game or engine code.
  Shaders are baked by `tools/shader_baker/` and loaded with `glProgramBinary`. Link our own
  vitaGL build (`NO_SPLASHSCREEN=1`), never the VitaSDK vitaGL package: no vitaGL splash screen.
- vitaGL calls only in the engine's renderer module; SoLoud only in the engine's audio module.
  Game code talks to the engine, never to these libraries directly.
- **Do not change** `VITA_TITLEID` or `GAME_OWNER` in `cmake/Game.cmake`.
- **Do not deploy** (`./deploy.sh`, `tools/deploy.py`) unless asked, and only after the owner
  confirms the game is closed and VitaShell USB mode is on. Never bypass the ownership check or
  write outside the app folder / `ux0:data/<TITLEID>*` paths the deployer uses.
- Safe homebrew only: no `GAME_UNSAFE`, kernel plugins, NOASLR, forced clocks or system
  modifications without an explicit, recorded reason (`docs/DECISIONS.md`).
- Never write persistent data into `app0:` or `ux0:app/`. Settings/saves go to
  `ux0:data/DAVG00087/` (D-014).
- Do not install another SDK or replace global VitaSDK packages without asking. Using a vdpm
  package not listed in `docs/STACK.md` is a decision — propose it first.
- Do not download assets or code from the internet into the repo without asking.

## Build, test, verify

```bash
./build.sh                                   # default preset; --release / --debug / --clean
unzip -l build/vita/game.vpk                 # package contents
python3 -m unittest discover -s tests -v     # tool tests; run after changing tools/
python3 tools/asset_inventory.py             # after anything touching asset paths
(cd reference/original && sha256sum -c --quiet SHA256SUMS)   # reference untouched
```

- A change is done when `./build.sh` succeeds with no new warnings in project code, the tests
  pass, and docs touched by the change are updated.
- **Report verification honestly.** Say exactly what ran. If VitaSDK is not available in your
  environment, you may at most syntax-check against the reference headers and must say the
  code was *not* built:

  ```bash
  # only when VitaSDK is unavailable; needs clang. Provide minimal libc shims via -I if needed.
  clang++ --target=armv7a-none-eabi -mfloat-abi=hard -ffreestanding -std=c++17 -fsyntax-only \
    -Wall -Wextra -I reference/vita/vita-headers/include -I src src/main.cpp
  ```
- Runtime behaviour is only known when the owner runs it in Vita3K or on a Vita. Never claim it.
  Say which one an observation came from (Vita3K is not proof of hardware behaviour), and mark
  performance numbers as measured or estimated.

For authorized USB deployments, use the production pipeline through
`deploy.sh --target <app>` or the Windows `deploy.cmd` launcher. Register new app targets in
`build.sh`. The deployment authorization and ownership rules above apply to both launchers.
In Windows instructions use the Vita drive `E:` (for example `E:\data\DAVG00087\boot.log`).

## Maintainer duties (orchestrator and reviewer only, not workers)

Applies to the agent that reviews and merges pull requests for the owner. Worker agents that only
write code do not do this and never merge.

- **Remind the owner to test live on the PS Vita before merging a critical change.** Critical
  means a change that can break a feature on the console: boot, rendering and shaders, input,
  pause/resume, clock profiles, audio, save data, packaging, build or deploy. Say so once, give
  the exact build and deploy commands, the pass criteria and which log files to send back, and do
  **not merge until the owner reports a pass**. Do not overdo it: one reminder per change, none
  for the same change again.
- **Cosmetic changes need no live test and no reminder.** Documentation, text, manual and
  LiveArea images, comments, formatting and tooling that does not touch the game package. They
  may be merged after review, and each one is listed in `docs/PENDING_REVIEW.md` as *pending
  review*. The owner verifies those in one batch at a later session. Remove an entry only after
  the owner confirms it.
- Never claim a change works on the console until the owner has run it. State what was verified
  on the Vita, in Vita3K, or only by syntax checks.

## Porting rules

- Authority: original `.bb` > Blitz3D engine source (`reference/blitz3d/`) > web port (hints
  only) > your assumptions. Verify every Blitz command you translate.
- Preserve behaviour, not code shape: same update order inside a tick, same `Rand` call order,
  Blitz float→int rounding (nearest-even), non-short-circuit `And`/`Or`, 32-bit floats, fixed
  60 Hz ticks. Details: `docs/PORTING_GUIDE.md`.
- Mark origin on ported blocks: `// game.bb:1042-1106 sprint/stamina`.
- Deliberate differences get a decision entry and `// DEVIATION(D-xxx): reason`.
- Keep original identifiers where practical (`FloorTimer`, `KillTimer`, `ACT_WAIT`) so code can
  be compared with the source.
- When you port a block, update its "Port target" in `docs/SOURCE_MAP.md` to the real file.

## Code conventions

- C++17, formatted with the repo `.clang-format`. C files only for third-party code.
- List every source file explicitly in `CMakeLists.txt` (`GAME_SOURCES`); no globbing.
- `<psp2/...>` includes only in `src/main.cpp` and `src/platform/`; vitaGL only in the engine
  renderer, SoLoud only in the engine audio module. `src/core/` is plain C++.
- Layout and dependency direction: `docs/ARCHITECTURE.md` (create folders when first needed).
- No per-frame heap allocation in gameplay code; load assets before gameplay.
- Assets go in `assets/` with lowercase, space-free paths (packaging rejects spaces, `;`, `=`).
  `README.md` files inside `assets/` are not packaged.
- Python tools: standard library only unless already used (Pillow for `make_art.py`). Run
  them with `python3`; they must not modify `reference/`.

## Where things are

| Need | Look in |
|---|---|
| Original game logic | `reference/original/scp087b-ee-v4.1/source/game.bb` (+ `server.bb`, `dreamfilter.bb`) |
| What a Blitz command does | `reference/blitz3d/_release/help/commands/`, then `reference/blitz3d/bbruntime/bbblitz3d.cpp` |
| Original media | `reference/original/scp087b-ee-v4.1/GFX`, `SFX`; RU overlay next to it |
| How the web port solved something | `reference/web-port/src/game/`, `reference/web-port/docs/` |
| Vita API signature | `reference/vita/vita-headers/include/psp2/` |
| Vita API usage example | `reference/vita/samples/<topic>/` |
| vitaGL usage and link flags | `reference/vita/vitaGL/` (README, `samples/*/Makefile`) |
| SoLoud on Vita | `reference/vita/samples/soloud/` |

Tips: `.bb` files are Windows-1252 with CRLF — read with `iconv -f cp1252 -t utf-8` and strip
`\r` before grepping by line. Some comments are Finnish (`parillinen` = even, `pariton` = odd).
Skip binary media and `reference/vita/vita-headers/db/` (large NID tables) when searching text.
