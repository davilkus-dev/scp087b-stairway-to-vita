# Patch 007 — Block 7: sector transition and remaining encounter variants

Merge the archive's `scp087-web/` directory over the complete project after Patch 006. This ZIP contains changed/new files only. Prepared assets and package/lock files are unchanged.

```sh
cd scp087-web
npm test
npm run build
npm run dev
```

Use the existing Node.js 24 installation and dependencies; use `npm ci` for a fresh installation. All fourteen Block 7 handlers now participate in normal source generation and the development selector. Remaining special rooms, elevator and endings keep their later block owners.

## Completed tasks

| Task | Source implementation |
| --- | --- |
| T069 / TRANSITION | Global floor-50 trigger, stationary pose, local camera turns, model-LOS shortcut, pursuit, held button, descending button, music write, lower-sector checkpoint intent and checkpoint-aware retry. |
| T070 / ATTENTION | Original pit-room actor, speed 0.013, integer remembered player position, model visibility, lethal distance and passed-floor deletion. |
| T071 / MENTAL_TRAP | Cross-room spawn, first-visible cue, speed 0.02, animation flag, latched pursuit speed, remembered-position turning, lethal distance and cleanup. |
| T072 / CORNER_TRAP | Strict parity-dependent rectangular trigger, no-fog Redmist and contact disappearance with randomized horror cue. No added kill. |
| T073 / CELL | Frozen Redmist, eager Rand(300), exact camera-X alignment, first/repeated lunges, native collision-history resets, breathing emitter and lethal repeated-roll branch. |
| T074 / CELL_2 | Distinct placement and single 1.25-unit lunge, original timer comparison and breathing emitter. No repeated lunge or scripted kill. |
| T075 / TRICK1 | Strict 0.25-unit trigger, parity-dependent path, no-fog Redmist at speed 0.01 and later lethal contact. |
| T076 / TRICK2 | Separate trigger/path from TRICK1, including its outside/inside offset signs and unchanged shared animation flag. |
| T077 / ROAR | Shared emitter below the floor, source 1→51 entry, subsequent player translations/camera turns and completion at 370. |
| T078 / UNKNOWN | Original absolute trigger/placement, Unknown skin, speed 0.15, fixed yaw/no-fog, horror 6 and disappearance after 60. |
| T079 / TURNAROUND | Original parity offset, forced 180-degree player turn and reflected Z position. No new warning audio. |
| T080 / SPIDER | Existing static spider GLB, original 0.001 scale and 270-degree yaw, world-X movement of 0.1 per selected tick and original cue. |
| T081 / RANDOM_SOUND | Three sequential Rand branches, explosion/metal/voice/behind outcomes, metal translations and camera turns, blur and exact terminal tick. |
| T082 / GORIGHT | Three localized warnings, timed/wrong-route actor pair, distinct Redmist contact rules, lethal contact and source timer/cleanup behavior. |

T069–T082 are checked in the implementation backlog. Next is T083 / Block 8.

## Source details retained

- TRANSITION is a **global** event. Its initial trigger uses absolute X/Z and source FloorY, without a new current-floor gate. The source creates a small button; its surrounding door/passage is in the original transition room mesh. No additional moving door is invented.
- Separate IF statements allow TRANSITION to advance **1 → 3**, reach **300 → 400**, and accept **400 → 401 → 402** in one tick. Loss of model LOS skips the stationary pose. The button needs held action, EntityInView and distance strictly below **0.6**, without an extra LOS requirement.
- TRANSITION's `(460-FloorTimer)/60` uses **integer division** in the original compiler. During that branch the assigned music volume is zero; a smooth fractional fade would alter the source. At 460, DeepMusicON and the Lower sector are set, and the actor has already been deleted by button activation. The button remains until restart.
- The Lower sector and legitimate-run eligibility survive repeated death/retry within the session: retry generates the original lower start, clears transition timer 50 and uses the source lower spawn/state. `events.checkpointIntent` and `checkpointRevision` expose a serializable persistence request. Development/forced/seeded runs carry `eligible:false`. **Durable storage and Yandex cloud acknowledgement remain T124–T127 / Block 12**; this patch does not claim persistence after closing/reloading the page.
- ATTENTION and MENTAL_TRAP test the **model** for LOS, unlike handlers that test the collider pivot. Remembered X/Z fields preserve nearest/even integer storage. MENTAL_TRAP retains its speed while out of sight. Its chained comparison parses left-to-right: the result of `distance < Distance2(...)` is 0 or 1, both below 1.5. Its first-visible cue therefore is not restricted to the apparent 1.5-unit range.
- Blitz `And` is an eager integer operation. Both CELL variants consume **Rand(300) on every eligible ELSE update**, even while camera X is unaligned. This matters to every later source random outcome. CELL's first successful roll can jump to timer 3000; a later successful roll kills and moves 0.75. CELL_2 checks `<3000` after increment, so a tick beginning at 2999 cannot start its lunge.
- CELL's temporary EntityType changes reset collision history before and after movement in the original engine. Scripted lunges now preserve this reset instead of sweeping back through the wall from the old position. Normal monster movement/collision remains the Block 4 implementation.
- TRICK1/2 do not enable animation themselves. UNKNOWN and CORNER_TRAP have no scripted KillTimer branch. CORNER_TRAP deletes on contact and plays a scare; UNKNOWN starts its lifetime increment on the appearance tick and deletes after 60.
- ROAR's trigger tick ends at 51 without a shake; following eligible updates increment first, then consume three player-translation and three camera-turn Rnd calls. RANDOM_SOUND's metal branch does consume its six disturbance draws on its selection tick. The explosion, brave-voice and behind branches finish that selection tick.
- GORIGHT's timed path can delete a nearby Redmist at distance below 0.9 **before** the below-0.8 kill test. Its wrong-route path sets 4000 and then increments to 4001, skipping that deletion and the 2400 timeout. Both shared actors can remain active on this path. No invented timer cap or universal cleanup is added.
- The spider has no invented rig/animation. Its source GLB node transforms/materials are shared, then its scripted scale/pose is applied. Its geometry is separate from room collision. It is preloaded only when the generated event array contains SPIDER, moves in world X only on its current floor, retains timer 2 and is reclaimed by retry.

## Development replays

Use Vite development mode, or add `platform=local` to production-preview URLs. All explicit seeds, forced actors/events and chapter shortcuts remain ineligible for competitive progress.

- `?seed=42&event=TRANSITION&eventFloor=50`
- `?seed=42&event=ATTENTION&eventFloor=10`
- `?seed=42&event=MENTAL_TRAP&eventFloor=10`
- `?seed=42&event=CORNER_TRAP&eventFloor=10`
- `?seed=42&event=CELL&eventFloor=10` / `event=CELL_2`
- `?seed=42&event=TRICK1&eventFloor=10` / `event=TRICK2`
- `?seed=42&event=ROAR&eventFloor=10`
- `?seed=42&event=UNKNOWN&eventFloor=10`
- `?seed=42&event=TURNAROUND&eventFloor=10`
- `?seed=42&event=SPIDER&eventFloor=10`
- `?seed=42&event=RANDOM_SOUND&eventFloor=10`
- `?seed=42&event=GORIGHT&eventFloor=10`

Use odd floor 11 to inspect original parity branches. Some source triggers use absolute coordinates and naturally generated parity restrictions; forcing a different parity does not invent a mirrored variant. Walk to the relevant original trigger. `eventTimer` can probe a threshold, but bypassing creation does not create missing actors/buttons. Current-floor events freeze when the player leaves that floor.

## Verification

- **274 logic tests pass**, including all earlier blocks' checks and the existing rig/physics oracles.
- **86 independent C++ replays / 90,500 event-tick snapshots** cover both parities, transition wait/LOS/death routes, passed floors, memory/visibility, CELL alignment and repeated rolls, narrow triggers, wrong/timed direction routes, all four RANDOM_SOUND outcomes, camera/player disturbance, actor/object state, audio order and source RNG state/call counts.
- **14 frozen Basic case bodies** and the normalized source SHA bind the reference to the supplied v4.1 revision. Edge checks separately verify eager random calls, chained comparisons, integer volume, strict held thresholds, same-tick transitions, collision resets, checkpoint retry and media aliases.
- Strict TypeScript + Vite production build pass. Main JavaScript is about **173 kB / 54 kB gzip**; there is no new runtime library or WASM.
- Chromium software-GPU integration checks the actual transition room, held controller button, transition MP3 playback, Lower checkpoint intent/retry, moving/rendered spider, cleanup, all three GORIGHT voices in both locales, the paired actors, and the metal audio/disturbance branch. Selected late thresholds are probed directly; the C++ fixtures cover the unskipped handler timelines. Earlier Block 2/3/4/5/6 browser suites are rerun against this build.
- Prepared textures, GLBs, MP3s and font are byte-for-byte unchanged from Patch 006. Existing full asset validation remains applicable; the existing spider asset is now loaded/rendered selectively.

Compiler/engine semantics were checked against the original primary sources:

- https://github.com/blitz-research/blitz3d/blob/master/compiler/parser.cpp (`parseExpr1/2`)
- https://github.com/blitz-research/blitz3d/blob/master/compiler/exprnode.cpp (`BinExprNode`, `ArithExprNode`)
- https://github.com/blitz-research/blitz3d/blob/master/bbruntime/bbblitz3d.cpp (`bbEntityType`)
- https://github.com/blitz-research/blitz3d/blob/master/blitz3d/object.cpp (`Object::reset`)

These are source/internal implementation checks. T012/native executable comparison, physical Firefox/Safari/iOS/Android/controller approval, durable cloud saves and later gameplay blocks remain pending. MP3 dispatch/media playback checks do not claim sample-identical onset to the original OGG recordings.
