# Patch 008 — Block 8: special rooms and elevator sequence

Merge the archive's `scp087-web/` directory over the complete project after Patch 007. This ZIP contains changed/new files only. Prepared assets and package/lock files are unchanged.

```sh
cd scp087-web
npm test
npm run build
npm run dev
```

Use the existing Node.js 24 installation and dependencies; use `npm ci` for a fresh installation. Block 8 now implements eight timed event families and verifies the separate ELEVATOR_END room marker. Second-area entry and the endings remain Block 9.

## Completed tasks

| Task | Source implementation |
| --- | --- |
| T083 / BROKENROOM | Original static broken-room prefab, radio mesh/collision/3D music, distance gain, stationary Redmist appearance and global model-view disappearance counter. |
| T084 / BIGSTAIRSROOM | Global blocker/button creation, held-distance-only button, door movement, common actor, lethal distance and timer-500 actor cleanup. Existing generation keeps its even-floor and nearby-BLUR restrictions. |
| T085 / MAZE | Original maze prefab, parity spawn, speed 0.02, view/range cue, original-spawn-point deletion and lethal contact. No pathfinder or added button puzzle. |
| T086 / BLUR | Absolute Eyekiller placement, no-fog FX, close-range feedback and shared named sound channel. |
| T087 / ELEVATOR | Optional-room wall/view gate, darkness, wait cue, pursuit/stop/flash/relocation and cleanup at 470. |
| T088 / ELEVATOR_START | Full two-pass-independent global cabin sequence, doors/UVs, fades and shake ranges, music stop, elevator cue, large collision-reset teleport, landing doors, looping cave channel and original terminal timer. |
| T089 / ELEVATOR_END | Original floor-126 marker and room-125 landing prefab. No standalone handler is invented. Forced long-elevator replays retain this necessary paired marker. |
| T090 / TRAP | Callable legacy global/current bodies, blocker, trigger, pursuit, lethal distance, wall deletion at 60 and actor cleanup at 1000. Absent from normal generation. |
| T091 / DARKNESS | Callable legacy solo enclosure/fade/appearance/kill sequence. Absent from normal generation; multiplayer darkness remains its separate later owner. |

T083–T091 are checked in `SCP087_Implementation_Backlog.md`. Next is T092 / Block 9.

## Source details retained

- BROKENROOM's radio is the existing **radio.x GLB**, with original scale 1 and yaw 60, rather than a cube. Collision uses the transformed mesh triangles. Its cue is emitted before positioning in the script, then follows the final mesh position for playback. The radio and its shared SoundChannel remain after the apparition disappears.
- BROKENROOM counts **model EntityInView**, without a new LOS gate, while on its floor or one floor above. At counter 10 it deletes the then-current shared actor and sets the counter back to 3. It retains the original shared CurrEnemy/Radio/channel behavior and disables animation in the current-floor pass.
- The browser radio check exposed a conversion mismatch: the original **loader_x.cpp resets textured material RGB to white**, while Assimp retained a black diffuse tint on the radio. RoomScene now applies that original rule to textured X models. B3D material colors are retained. Model and texture payloads do not change.
- BIGSTAIRSROOM initializes in the global pass. Its button checks held primary action and distance strictly below **1**, with **no current-floor, view or LOS condition**. The same input action is supplied by mouse, touch and gamepad. The button moves from the activation tick, the actor timer advances 3→4 on that tick, and the door/button remain after actor cleanup.
- MAZE's exit is proximity to the original actor spawn point, rather than the moving actor. Exit deletion precedes the lethal-contact test. A view/range scare uses the collider pivot and the existing shared RNG.
- BLUR uses the same absolute X/Z on both parities. At distance below 5 it writes BlurTimer 270 without a visibility test. It restarts its Eyekiller recording only when the shared SoundChannel is no longer playing. It adds no scripted kill or completion timer.
- The optional ELEVATOR uses a cube-bounds EntityInView test on its wall. Its independent IF statements can advance **80 → 82** in one tick. At 400 it sets ambient 255, relocates both actor collider/model to literal coordinates, moves the wall to (0,10,0), resumes animation and plays horror 1. At 470 actor cleanup happens before the final kill test. The wall remains until retry.
- The long ELEVATOR_START preserves **29 → 31**: its door/fade block increments to 30, then its >=30 block runs and increments again. The stop/elevator-music statement runs on the next update beginning at 31.
- At long-elevator timer 1900 the source resets player collision at Y **-250.8**, then moves down **0.5**. The port resets the sweep origin there, preserving X/Z and the source's remaining local drop. It does not sweep the player through roughly 68 world units of intervening map geometry or simulate a new moving-platform ride. The landing is floor **126**.
- Long-elevator door geometry uses reciprocal UV scaling **0.5/1**, source sizes/positions and exact motion increments. New landing doors replace the shared handles; the original two door objects remain. MusicElevator is a separate cue after stopping MusicChannel. At 1900 the new MusicChannel plays **ambient_cave** with looping enabled and the default gain 1.
- The long-elevator global pass pins AmbientTimer to 1000 and consumes **three Rnd calls on every >=30 update**, including when shake strength is zero. Its terminal block sets the timer to 0 and then increments it to **1**. Off the source floor it stays 1; returning can reinitialize the sequence. No artificial terminal zero or automatic old-door cleanup is added.
- ELEVATOR_END is a generated geometry marker at 126, not another timed event. Isolated long-elevator selectors now preserve marker 126 so its landing prefab is present. This changes only development isolation; ordinary generated arrays and RNG traces retain their original rules, and development runs remain ineligible for competitive progress.
- TRAP and solo DARKNESS have source handlers but **no normal FloorActions assignment**. Their port does not add them to random generation. DARKNESS reaches 600, creates its actor, assigns 601, and checks lethal contact only on a later update. TRAP's blocker is freed independently of its actor. Shared resources are reclaimed on retry.

## Development replays

Use Vite development mode, or add `platform=local` to production-preview URLs. Every explicit seed, chapter shortcut or forced event remains ineligible for competitive progress.

- `?seed=42&event=BROKENROOM&eventFloor=10`
- `?seed=42&event=BIGSTAIRSROOM&eventFloor=52`
- `?seed=42&event=MAZE&eventFloor=10`
- `?seed=42&event=BLUR&eventFloor=10`
- `?seed=42&event=ELEVATOR&eventFloor=10`
- `?seed=42&chapter=lower&event=ELEVATOR_START&eventFloor=92`
- `?seed=42&chapter=lower&event=ELEVATOR_END&eventFloor=126` (geometry marker only)
- `?seed=42&event=TRAP&eventFloor=10` (legacy test only)
- `?seed=42&event=DARKNESS&eventFloor=10` (legacy solo test only)

Use odd floor 11 for the original alternate branches. Some source placements are absolute and generation normally restricts parity; forcing a different parity does not invent mirrored coordinates. Walk to the original trigger. The lower chapter setting supplies the appropriate established-game state for the long elevator. `eventTimer` can probe a threshold but cannot create an actor, radio or door whose creation was skipped.

Browser integration accelerates selected late thresholds and disables the introductory fade when probing a later flash, so unrelated startup state does not obscure the check. Full unskipped handler timelines are compared by the independent source replays.

## Verification

- **335 logic tests pass**, including all previous blocks' generator/player/rig/event regressions.
- **48 independent C++ replays / 52,400 event-tick snapshots** cover both parities, off-floor behavior, view/held/channel inputs, radio gain and appearance, maze survival/lethal routes, feedback, optional-elevator phases, complete long-elevator timelines/re-entry, legacy traps, geometry, ordered audio commands and RNG state/call counts.
- **10 frozen Basic case bodies** and normalized source SHA bind the reference to the supplied v4.1 revision. Additional edge checks cover the marker/prefab pair, BIGSTAIRSROOM generation restrictions, strict button distance without view, mesh collision/freeing, shared channels, independent-IF transitions and the player's collision-reset drop.
- Strict TypeScript + Vite production build pass. Main JavaScript is about **181 kB / 56 kB gzip**. No new runtime library or WASM.
- Chromium software-GPU integration checks the long elevator's actual start/landing rooms, music ownership/loop, collision-reset landing, retained doors and retry; radio mesh rendering/collision/spatial playback/view disappearance; held controller interaction behind the player; optional-elevator flash/cleanup; and Eyekiller playback/feedback. Earlier Block 2/3/4/5/6/7 browser suites are rerun against this build.
- Prepared PNG/BC/ETC textures, GLBs, MP3s, font and dependency files are byte-for-byte unchanged from Patch 007. The radio's existing mesh/material payload is loaded selectively when its event is generated.

The original engine rules referenced above can be inspected in:

- https://github.com/blitz-research/blitz3d/blob/master/blitz3d/loader_x.cpp (`parseMaterial`)
- https://github.com/blitz-research/blitz3d/blob/master/bbruntime/bbblitz3d.cpp (`bbEntityType`, `bbPositionEntity`)
- https://github.com/blitz-research/blitz3d/blob/master/blitz3d/object.cpp (`Object::reset`)

These are source/internal checks. T012/native executable comparison and physical Firefox/Safari/iOS/Android/controller approval remain open. No sample-identical MP3/OGG onset is claimed. Durable cloud saves, multiplayer and later gameplay blocks remain their numbered tasks.
