# Agent instructions — SCP-087-B Extended Edition PS Vita port

Native PS Vita port (VitaSDK, C++17, CMake/Ninja, built in WSL2 Ubuntu) of the Blitz3D game
SCP-087-B Extended Edition v4.1. Goal: behave like the original. Current stage: `src/main.cpp`
shows a black screen; renderer, audio, fonts and asset formats are **not chosen yet**.

## Read first

1. `README.md` — commands and repository map.
2. `docs/DECISIONS.md` — what is Accepted, Proposed, Open. **Open items are the owner's call.**
3. For gameplay work: `docs/SOURCE_MAP.md` (where), `docs/PORTING_GUIDE.md` (how).
4. `reference/README.md` — what each reference snapshot is and how far to trust it.

## Hard rules

- **`reference/` is read-only.** Never edit, reformat, re-encode, move or delete anything in it.
  `reference/original/SHA256SUMS` must keep verifying.
- **Do not commit, push, tag or create branches** unless the owner asks in this session.
- **Do not implement an Open decision** (renderer, audio library, fonts, asset formats, scope,
  controls, RU build). You may research it and add options/evidence to `docs/DECISIONS.md`.
- **Do not change** `VITA_TITLEID` or `GAME_OWNER` in `cmake/Game.cmake`.
- **Do not deploy** (`./deploy.sh`, `tools/deploy.py`) unless asked, and only after the owner
  confirms the game is closed and VitaShell USB mode is on. Never bypass the ownership check or
  write outside the app folder / `ux0:data/<TITLEID>*` paths the deployer uses.
- Safe homebrew only: no `GAME_UNSAFE`, kernel plugins, NOASLR, forced clocks or system
  modifications without an explicit, recorded reason (`docs/DECISIONS.md`).
- Never write persistent data into `app0:` or `ux0:app/`. Settings/saves go to
  `ux0:data/DAVG00087/` (D-014).
- Do not install another SDK or replace global VitaSDK packages without asking. Adding a vdpm
  package is a decision — propose it first.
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
  # fallback only; needs clang. Provide minimal libc shims via -I if <cstring> etc. are missing.
  clang++ --target=armv7a-none-eabi -mfloat-abi=hard -ffreestanding -std=c++17 -fsyntax-only \
    -Wall -Wextra -I reference/vita/vita-headers/include -I src src/main.cpp
  ```
- Hardware behaviour (launch, frame rate, audio, controls) is only known when the owner runs it
  on a Vita. Never claim it. Mark performance numbers as measured or estimated.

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
- `<psp2/...>` includes only in `src/main.cpp` and `src/platform/`. Keep `src/core/` (and as
  much of `src/game/` as possible) free of Vita headers so it can be unit-tested on the host.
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
| Renderer candidates | `reference/vita/vitaGL/`, `reference/vita/gxmfun/`, `reference/vita/libvita2d/` |

Tips: `.bb` files are Windows-1252 with CRLF — read with `iconv -f cp1252 -t utf-8` and strip
`\r` before grepping by line. Some comments are Finnish (`parillinen` = even, `pariton` = odd).
Skip binary media and `reference/vita/vita-headers/db/` (large NID tables) when searching text.
