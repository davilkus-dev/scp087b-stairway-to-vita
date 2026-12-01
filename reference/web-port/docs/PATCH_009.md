# Patch 009 — Block 9: second area and complete ending

Merge the archive's `scp087-web/` folder over the complete project after Patch 008. The ZIP contains changed/new files only. Prepared media and dependencies are unchanged.

```sh
cd scp087-web
npm test
npm run build
npm run dev
```

Use the existing Node.js 24 installation/dependencies (`npm ci` for a fresh installation). The source route now connects the first-area finale to area two, its encounters and puzzle, the actual final scene, ending recordings, flashes and credits. The completed-run screen returns to the existing minimal Start menu. Full web menus and the original intro remain their numbered later tasks.

## Completed tasks

| Task | Implementation |
| --- | --- |
| T092 | Continuous first-to-second-area state, source spawn/collision reset, actor cleanup, fog/light/music changes and serializable area checkpoint intent. Retry uses the second-area start while preserving legitimate provenance. |
| T093 / ILLUSIONS | Four Clothwander actors, phased step timers, original turn/random/bounds rules, view/range sound and lethal distances, all-actor exit deletion. |
| T094 / ILLUSIONS_2 | Independent source exit and prefab association; the otherwise identical actor/bounds rules retain their original shared-state behavior. |
| T095 / HALLWAYTRAP | Original two-actor trigger, speed, contact timer reset/kill and cleanup at 200. |
| T096 / TRICK3 | Original door/texture, two separate approach triggers, named Clothwander, contact kill and late door relocation/cleanup. |
| T097 | First-finale two platforms and five buttons at exact source positions/scales; the Mental/Redmist pair appears at its source threshold 260. |
| T098 | All five held interactions, Redmist observation/speed rules, sounds, platform down/up cycle and explicit player carry. |
| T099 | Source whiteout loop, crush/fire/light sequence, movement lock, area switch, cleanup and second-area music. |
| T100 | Second-finale two buttons, wall/door, four wandering actors, random turns, bounds and failure conditions. |
| T101 | Escape trigger, slowing and white fog/zoom, final recording, original TeleportToFloor(200) state and collision reset. |
| T102 | All five endingScene lightmaps sampled on UV1 with source multiplication and ambient/material lighting. |
| T103 | Final restricted-camera mode, scripted walk, Mental/Unknown appearances, rotations, relocations and animation freeze. |
| T104 | Bell/lights/ending music/radio, retained logo flashes, credit text/fades and separate source Delay clocks. |
| T105 | Empty/terminal marker semantics, one-shot completion intent and an EN/RU completed-run screen with Main menu instead of desktop termination. |

T092–T105 are checked in the implementation backlog. Next is T106 / Block 10: original intro/start flow and final single-player acceptance/coverage work.

## Source behavior retained

- ILLUSIONS and ILLUSIONS_2 only progress on the current floor. Timer 1 becomes 2 before their actors are created on a later update. At 123, the script turns **every ENEMIES instance**, not just its own four; 124 resets to 4 and then increments to 5. Exit deletes every actor and advances -1→0. The variants preserve their different exit coordinates.
- Clothwander initialization retains speed 0.0166, step phases 0/0.2/0.4/0.6 and disabled automatic rotation. Original ordered X/Z bounds can override one another. A close view-dependent horror cue shares SoundChannel. The second finale likewise rolls Rand(50) for every actor before applying its bounds.
- HALLWAYTRAP contact sets the timer back to 2 before its normal increment, while also setting KillTimer. TRICK3 retains its two independent approach statements and begins its lifetime increment on the appearance tick. No new pathfinding, door puzzle or probability distribution is added.
- First-finale creation occurs at timer 2; the initial ramp stops at 201. Button 1's completed movement creates the named Mental and Redmist, then waits at 299 for observing the Redmist. Button 2 moves two buttons, button 3 relocates platform 1, and button 4 controls the long platform-2 cycle. Their separate IF blocks preserve same-tick transitions.
- Platform carry is the source's explicit X/Z condition and player-Y write, with DropSpeed set to zero. The 1799 update can execute both the down and up movement and finish at **1801**. At 3000 the fourth button is repositioned and the timer returns to 500. This is the original repeated platform cycle, not a new rigid-body mechanism.
- Button 5 stops Mental and enters the white-fog sequence. Redmist changes from FX 8 (no fog) to **FX 1 (full bright)**. Camera far range, fog colour, channel gains and source Rand/Rnd calls are preserved. View queries after scripted camera turns now use the composed current camera pose.
- The first finale's >=3500 block supplies the later timer increment. Its >=4000 fade block does **not** add another increment. Source audio remains at 4000, 4120, 4240 and 4980; at 5020 it sets the area to The Second, deletes its named actors, restores movement/lighting and starts looping Ice Demon with MusicTimer 150 and gain 0. The seven puzzle objects remain until retry, as in the source.
- Continuous area entry and a fresh second-area chapter start retain their different source states. The live area/sector state determines retry generation; no new map or RNG stream is generated during the continuous transition. Durable Yandex acknowledgement of the checkpoint intent remains Block 12.
- The second-finale first/second interactions move their own buttons in Z. At 260 the wall moves away and the timer becomes 300. The original escape position starts the slowdown, freezes match timing, clears all actors and starts Escape audio. `Rand(-0.3,0.3)` converts its arguments to integers: it consumes three draws while producing zero turns.
- TeleportToFloor(200) retains the original helper's immediate **PlayerFloor=100** assignment for the remainder of that event pass, then normal floor calculation becomes 200. Source position is (1,-399.28,1.2), with collision history/drop speed reset. Neither floor 200 nor that temporary helper value awards competitive progress.
- The final walk sets EndingSceneMod, uses the existing source camera restrictions and advances world Z by 0.007, then 0.0055. Unknown turns at 3700 and is deleted at 4000; Mental changes at 4590 and the player Z resets at 4591. Animation freezes on the original threshold.
- EndingScene uses its real **TEXCOORD_1** values and five prepared lightmap textures. The shader multiplies base colour × source lighting × lightmap; it does not treat those images as ambient occlusion. Fog colour/range, full-bright and no-fog are independent source flags. The camera clear colour remains black, independently of fog colour.
- Isolated ENDING/ENDING_2 selectors retain their two following ACT_NOTHING slots so ordinary staircases cannot occupy the puzzle's intended blank space. Ordinary generation arrays/RNG remain unchanged. Forced runs and presentation fast-forward diagnostics stay ineligible for competitive progress.

## Nonblocking source loops

The native ending contains nested loops that stop ordinary gameplay updates. They now use active wall-time scheduling, while the browser remains responsive to mandatory lifecycle/audio interruption events.

| Source loop | Port timing and state |
| --- | --- |
| `For j=0 To 30 : ... Delay 20` | 31 × 20 ms = **620 ms**. There is no Flip in this loop, so the previous displayed frame is retained. Ordinary player/event/RNG updates stop; afterward the suspended ascending event pass resumes once at the source continuation. |
| Credits `While QUIT ... Delay 16` | A separate **16 ms** clock, not 60 Hz simulation. It processes 5500 through 9260 inclusive, then completes at 9261: **60.176 seconds** of nominal Delay time. |

The clock preserves persistent logo/black frames between explicit source draws, both credit fades and exactly-once audio cues. Bell starts at 5500, lights at 5620, ending music at 5650 and ending radio at 5720. After 5620, the opaque presentation replaces world rendering; gameplay, monster AI and RNG remain suspended. Hidden/platform-paused time does not advance the clock. The web completion screen keeps the page open and exposes the existing Start menu through Main menu.

These durations are derived from the supplied loop bounds and Delay statements. Native rendering/Flip/OS overhead has not been measured against an executable recording; that remains part of the external parity gate. MP3 playback is not claimed sample-identical to the original OGG onset.

Credits preserve JackFastGame attribution and the original logo. The two visible credit lines and completed/menu controls select EN/RU. The existing prepared PNG supplies the logo; no additional image or codec is introduced.

## Replays

Use Vite development mode, or add `platform=local` in production preview. Explicit seeds, chapter shortcuts, forced events and fast-forward diagnostics are ineligible for competitive progress.

- `?seed=42&chapter=second&event=ILLUSIONS&eventFloor=145`
- `?seed=42&chapter=second&event=ILLUSIONS_2&eventFloor=145`
- `?seed=42&chapter=second&event=HALLWAYTRAP&eventFloor=144`
- `?seed=42&chapter=second&event=TRICK3&eventFloor=151`
- `?seed=42&chapter=lower&event=ENDING&eventFloor=127`
- `?seed=42&chapter=second&event=ENDING_2&eventFloor=163`

The actual puzzles use mouse held action, touch Action or gamepad A/right trigger with their source distance/view gates. `eventTimer` does not create skipped actors/buttons. `window.__scp.advancePresentation(ms)` is an explicitly ineligible development aid for the active nested presentation clock, not a gameplay shortcut or save API.

## Verification

- **351 logic tests pass**, including all previous blocks' regressions.
- A standalone C++ control-flow oracle checks **4,153 first-finale updates**, **4,714 second-finale updates** and **all 3,761 credits frames**: **12,628 snapshots**. It compares puzzle/timer progression, platform/button coordinates, ordered milestone audio, escape speed/fog and credit flashes/fades. It is a focused control-flow oracle; common physics/animation and detailed actor/query/RNG behavior have their separate source/logic tests.
- **Six frozen Basic case bodies** and the normalized source SHA bind this patch to the supplied revision. New checks cover both illusion parities, all-actor turns/deletion, shared cue gates, hallway/trick failures, carry boundaries, whiteout suspension/resumption, temporary floor identity, current-camera view queries, second-area retry and all five UV1 lightmap mappings.
- Strict TypeScript + Vite production build pass. Main JavaScript is about **198 kB / 61 kB gzip**, with no new runtime library or WASM.
- Chromium software-GPU integration drives the actual five-button first finale, carry boundary, no-Flip pause, transition/music/checkpoint retry, second-area buttons/escape, scene-200 actors, five-lightmap sampling comparison, EN/RU ending recordings, logo/credit presentation, background pause/resume, one-shot completion and Main menu cleanup. Selected long thresholds are accelerated; the control-flow fixtures check the unskipped timelines.
- Earlier Block 2/3/4/5/6/7/8 browser suites are rerun against this build. Prepared PNG/BC/ETC/GLB/MP3/font payloads and dependency files remain byte-for-byte unchanged from Patch 008.

Native executable/reference-recording approval, physical Firefox/Safari/iOS/Android/controller runs, continuous original-vs-port full-run comparison, the original intro, full menus and durable SDK persistence remain their explicit backlog gates. This patch completes Block 9's source implementation and internal checks; it does not mark those separate gates complete.
