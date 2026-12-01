# Patch 006 — Block 6: chases and primary monster encounters

Merge the archive's `scp087-web/` folder over the complete project after Patch 005. The ZIP contains changed/new files only. Prepared assets and dependencies are unchanged.

```sh
cd scp087-web
npm test
npm run build
npm run dev
```

Use your existing Node.js 24 installation and dependencies (`npm ci` for a fresh checkout). Normal generation now dispatches all ten Block 6 encounters in addition to the opening events. Common actor movement, collision, rig playback and death remain the source implementations from Block 4.

## Completed tasks

| Task | Implementation |
| --- | --- |
| T059 / RUN | Both passes, center trigger, actor creation at 100, speed 0.035, source yaw/rotation gates, music writes, lighting/fog timeline, lethal contact and cleanup. |
| T060 / RUN_2 | Independent map26 route, initial 178/0-degree yaw, turns at 240/330, rotation at 380 and its distinct kill cleanup. Generation still selects it through RUN + Rand(0,3). |
| T061 / RUN_3 | Independent map26 placement/height and route, turns at 190/260, rotation at 300 and its own cleanup behavior. |
| T062 / RUN_4 | Elevated/stair placement, distinct initial yaw, rotation at 254 and lethal retention. It does not inherit RUN's music writes. |
| T063 / 173 | Separate EnemyRedmist handle, activation delay, observation/visibility rules, close-range override, kill and passed-floor cleanup, source FX flag and paired voice channels. |
| T064 / 173_2 | Distinct observation/animation rules, button and door geometry/collision, held interaction, button movement, door cues and rising door. |
| T065 / WAIT | Original wall/UV scale, remembered integer player coordinates, visibility-dependent rotation, movement release, lethal distance and cross-floor timer writes. |
| T066 / BEHIND | Both source trigger alternatives, parity-dependent appearance, FX, blur, combined view/visibility charge, lethal distance and current-floor lifetime. |
| T067 / CHARGE173 | Original center trigger, actor speed/FX, randomized horror cue and contact deletion. The source does not kill the player here. |
| T068 / SUDDEN_ATTACK | Current-floor-gated global progression, delayed appearance, distance-dependent speed and deletion at 350. The source contains no kill branch. |

T059–T068 are checked in `SCP087_Implementation_Backlog.md`. The next task is T069 / Block 7. Later solo and multiplayer implementations remain assigned to their existing tasks.

## Source behavior retained

- RUN and RUN_4 set timer 451 and stop the shared actor on lethal contact, bypassing normal timer-450 deletion. RUN_2 and RUN_3 decrement their newly assigned 451 to 450 and delete the actor on that same update. These are separate handlers.
- The four chases preserve their own spawn points, heights, turns, rotation gates and music behavior. Lighting/fog pulses share only their identical source statements. Off-floor updates continue through the global pass.
- Redmist uses **EnemyRedmist**, independently of **CurrEnemy**. Source shared handles still allow later writes to replace a pointer; deleting an actor clears every handle pointing at it. Retry reclaims all owned actors and scripted geometry.
- In 173, observation begins only after timer 150; the first visible/in-view observation sets 10001. At close range, speed 0.1 overrides the apparent freeze even while looking. 173_2 has no matching delay or automatic timer increment and uses its own 1.9 proximity threshold. Neither encounter receives an invented flee/puzzle rule.
- The two prerecorded `dontlook` and `dontlook_reverb` MP3 channels are independent. Each starts only when its source handle is not playing; distance gains follow the original formulas and range/floor gates. The second recording is already reverberated audio, not a generated reverb effect. Spatial emitters follow the collider/model; a deleted actor leaves the already-playing cue at its last position.
- **FX 8 means no fog**, as defined by the original engine. It keeps ambient/material lighting. The shader now supports this per actor; it does not reinterpret 8 as full-bright.
- The 173_2 button requires held primary action, distance **strictly below 1.6**, and EntityInView. No additional LOS/raycast gate is added. Mouse, touch Action and gamepad A/right trigger use the same interaction. Separate IF statements allow **3 → 5** and **61 → 101** in one tick.
- WAIT intentionally writes **FloorTimer(PlayerFloor)** from inside the global event-index loop. Backtracking can advance another slot or repeat its horror/stone cues. The wall remains after ordinary actor cleanup. Its source ScaleTexture(2.5,2) corresponds to reciprocal UV multipliers 0.4/0.5.
- BEHIND's charge speed stays latched when visibility is subsequently lost. Its timer runs only while its current-floor handler is selected. SUDDEN_ATTACK similarly freezes off-floor despite being in the global pass.
- Short best-effort haptics use the existing cooldown and do not consume source gameplay randomness. No source kill condition, cooldown or pathfinder is added.

## Replays

Use Vite development mode, or add `platform=local` to a production preview. Explicit seed/forced-event tests remain ineligible for competitive progress.

Examples:

- `?seed=42&event=RUN&eventFloor=10`
- `?seed=42&event=RUN_2&eventFloor=10`
- `?seed=42&event=RUN_3&eventFloor=11`
- `?seed=42&event=RUN_4&eventFloor=11`
- `?seed=42&event=173&eventFloor=10`
- `?seed=42&event=173_2&eventFloor=10`
- `?seed=42&event=WAIT&eventFloor=10`
- `?seed=42&event=BEHIND&eventFloor=10`
- `?seed=42&event=CHARGE173&eventFloor=10`
- `?seed=42&event=SUDDEN_ATTACK&eventFloor=10`

Walk toward the relevant original start/center/end trigger. `eventTimer` can probe a late threshold, but bypassing an actor-creation tick cannot create its missing actor. Development spawn uses real room ground; it is not a new spawn/checkpoint rule. Both parities are covered by the reference traces.

`window.__scp.events` exposes source handles, optional event traces, ordered audio/channel commands and visibility callbacks. Browser probes accelerate selected late thresholds; the independent reference traces check the complete unskipped handler timelines.

## Verification

- **176 logic tests pass**, including previous blocks' regressions and the existing 900-position rig oracle.
- **48 independent C++ replays / 27,280 tick snapshots** cover both parities, each chase route and lethal/cleanup outcome, observation/occlusion changes, held interaction, off-floor behavior, shared state, audio gains, geometry, source timers and RNG calls/state. Common actor physics remain independently covered by Block 4; these new fixtures isolate event bodies with explicit query/input results.
- **17 frozen Basic case bodies** and their normalized source hash bind the reference to the supplied v4.1 source. Additional edge tests exercise strict thresholds and the source's unusual same-tick/cross-floor transitions.
- Strict TypeScript and Vite production build pass. Main JavaScript is about **164 kB / 52 kB gzip**. No additional runtime dependency or WASM.
- Chromium software-GPU integration checks actual chase prefabs/actors, RUN death/retry, other chase cleanup, Redmist MP3 playback, held controller/button/door behavior, the no-fog shader and restart cleanup. Prior Block 2/3/4/5 browser suites are rerun against this build.
- Textures, GLBs, MP3s, font and package/lock files are byte-for-byte unchanged from Patch 005. The existing complete asset validation remains applicable.

The automated browser uses emulated controller inputs and threshold probes. T012/native executable comparison and physical Firefox/Safari/iOS/Android/controller approval remain pending. Audio checks cover dispatch and media playback; they do not claim sample-identical MP3/OGG onset. This patch completes Block 6's source port and internal checks, not final executable/device parity acceptance.
