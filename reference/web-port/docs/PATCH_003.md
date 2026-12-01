# Patch 003 — Block 3 deterministic world generation

Apply over Patch 002 by merging this ZIP's `scp087-web/` directory into the project. There are no deletions or dependency changes. Unchanged texture/model/audio files are omitted.

```sh
npm test
npm run build
npm run dev
```

The scene now loads the actual generated world, not the previous seven-room slice. Development queries select reproducible starts:

- `?seed=42&chapter=upper`
- `?seed=42&chapter=lower`
- `?seed=42&chapter=second`

For a local production preview also add `platform=local`. Omit `seed` for a time-seeded run. Explicit developer seed selection and chapter shortcuts are marked ineligible for future competitive scoring. No leaderboard submission or cloud save has been added.

## Completed implementation tasks T025–T036

- Source RNG transitions, low-16-bit output, inclusive/swapped Rand bounds, nearest-even integer argument conversion, float Rnd results and state save/restore. Tracing records ordinal, function, input bounds, result, previous/new state and generation scope; its 20,000-entry cap does not change RNG state/call counting.
- Original assignment order and overwrites for upper/lower sectors and second-area events. Sequential conditional random calls, retries, arithmetic event selection and fixed milestones are retained.
- Original even helper rounds odd inputs **up**. Event indices 50, 92, 126, 127 and 163 retain their distinct assignments.
- Original room/prefab selection uses `FloorActions(i+1)`, correct even/odd transforms, original room restrictions and the original MapString encoding. The ambiguous legacy code 80 is preserved alongside the explicit room path; second-area/final-scene rooms do not append new codes.
- All three original chapter starts, correct clearing through FirstFloor, lower-sector timer-50 reset, second-area spawn adjustment and original source loop bounds.
- Original signs and glitch strings, including spaces and punctuation. Both random conditions are evaluated on every sign. The random upper bound in `For n=1 To Rand(4)` is re-evaluated at every loop test, including exit. Canonical sign contents are not translated or regenerated during rendering.
- One shared 2048×2048 RGBA sign atlas, with 128-pixel cells using the original sign background and Pretext font. An upper start has 166 sign cubes sharing that texture and one cube buffer, rather than one 512-square texture per floor. Atlas resolution is a deliberate memory optimization; native pixel-identical sign rendering is not claimed.
- Original incidental glimpse placement/skins, using integer StartX/EndX locals and integer-cast Rand arguments. Glimpses use a shared billboard mesh and four shared compressed textures. Their approach/disappearance/visibility lifecycle is Block 4; placement is implemented here.
- Separate source floor/event identities, displayed sign text, chapter, competitive eligibility and unassigned progress ordinal. The final scene instance 200/sign 201 is not interpreted as leaderboard progress.
- Spatial collision broad phase for the full map, preserving ordered triangle processing. Distance-based drawing avoids submitting distant geometry, without changing generation, event records, RNG or audio behavior.

## Source details preserved

`DIM FloorActions(210)`/`DIM FloorTimer(210)` are inclusive, so storage has **211 entries**, while the main source loop visits 0–209. This corrects the earlier shorthand “210 slots”; index 210 remains a sentinel. Upper generation creates room instances 0–135, second-area generation 140–170 and the ending scene 200. The intervening gaps are not filled with invented rooms.

Startup now consumes the shared RNG in source order: initial ambient timer, CreateMap including interleaved sign generation, CreateGlimpses when applicable, then initial MatchTimer. Async model/texture/font loads consume no gameplay random values. Source glyph rendering and native animation/render helpers do not replace generation calls with new random draws.

The original basic/compiler reference was checked for eager left-associative boolean evaluation, left-to-right call arguments, float-to-int conversion and re-evaluation of FOR limits. These details matter to final random state even when the resulting room choice initially looks unchanged.

## Tests and evidence

`npm test`: **59 passing logic/regression tests**. Included evidence:

- An independent Python evaluator executes preserved original Basic generation functions, rather than executing or importing the TypeScript generator. It produces 24 golden cases: eight seed cases × three chapter starts.
- Every golden case compares complete actions/timers, room choices, sign strings, glimpse positions/skins, MapString, RNG snapshots and a SHA-256 hash of the complete RNG call sequence through startup.
- A standalone native C++ oracle verifies 256 mixed next/Rand/Rnd outputs and state transitions, including float bits, across four edge seeds.
- A further 300-seed sweep checks structural room/index constraints, first-room rules, MapString size and deliberate generation gaps. Every generated model path/glimpse texture resolves against the existing EN/RU asset manifest.
- Spatial collision broad-phase results are compared with full ordered triangle scanning; earlier movement/staircase/camera/audio tests continue passing.

The source evaluator and source excerpts are in `tests/reference/`. Regenerate the world fixtures with:

```sh
python3 tests/reference/block3_reference.py
```

The separate optional C++ RNG oracle source is `tests/reference/block3_rng.cpp`; normal builds/tests use its committed fixtures and need no compiler or WASM.

Strict TypeScript/Vite build passes. Chromium software-GPU integration verifies generated upper, lower and second-area starts; exact startup RNG snapshots against the source oracle; the full upper-world event/sign/glimpse data; 168 room records and 166 shared-atlas signs; and prior audio, feedback, multi-touch and gamepad regressions. See `reports/block3-browser-chromium.json` and `reports/block3-validation.json`.

## Scope and fidelity status

This is source-level generation parity backed by independent emulation and native RNG checks, **not** a recorded comparison with the supplied game EXE. T012 and final native visual/collision/audio/device acceptance remain open. Golden fixtures are source-interpreted cases, not mislabeled EXE seed dumps.

Geometry and event assignments now exist throughout the map. Scripted doors, elevators, scares, monster behavior and finale interactions are later blocks; some routes depend on those scripts and are not yet playable end to end. Ending lightmap fidelity is also its later task. No fake connector, skipped event or modified probability was introduced to make those unfinished passages traversable.

Original `game.bb` references: even at 1878–1880; CreateFloor 2042–2119; CreateGlimpses 2157–2182; CreateMap 2219–2797; startup random order at 707, 716–720 and 847. The preserved source fixture is hashed in the validation report. Engine references: https://github.com/blitz-research/blitz3d/blob/master/bbruntime/bbmath.cpp , `compiler/exprnode.cpp`, `compiler/parser.cpp`, `compiler/stmtnode.cpp` and `compiler/codegen_x86/codegen_x86.cpp` in the same repository.

Backlog T025–T036 is checked for implementation/internal verification. Next: Block 4, beginning with T037 visibility/query parity. The working directory remains complete; this ZIP contains only added/modified files since Patch 002.
