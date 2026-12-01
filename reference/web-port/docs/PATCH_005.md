# Patch 005 — Block 5: opening and basic scares

Merge the archive's `scp087-web/` folder over the complete project after Patch 004. This ZIP contains changed/new files only. Assets and dependencies are unchanged.

```sh
cd scp087-web
npm test
npm run build
npm run dev
```

Use Node.js 24 and your existing installed dependencies (`npm ci` for a fresh installation). The normal start now runs the original first radio messages, lock/door transition, distant steps/breath, LIGHT, LIGHTS and FLASH. Later event families remain their numbered blocks. Controls, the Yandex bridge, mobile/gamepad switching and death/retry UI retain their existing behavior.

## Completed tasks

| Task | Source implementation |
| --- | --- |
| T049 / PROCEED | Current-floor handler advances literal timer slot 1, fades the existing music channel and plays radio 1 at 200. Leaving the floor stops this handler. |
| T050–T052 / RADIO2–4 | Exact IF/ELSEIF threshold: 149 becomes 150 without playing yet; a following eligible update plays the selected recording and clears the timer. Existing randomized initial timers and optional fourth-radio assignment are retained. |
| T053 / LOCK | Source door/wall cubes, collision and global handles, trigger distance, GameStarted transition, roar emitter, music replacement/fade, local camera turns, integer lighting ramp, fog, door movement and late sound sequence through 1000. Geometry remains after completion, as in the source, and is freed on retry. |
| T054 / STEPS | Strict end-point distance, current-floor-only progression, Rand(50), modulo/reset rhythm, shared sound emitter and its original cue. |
| T055 / BREATH | Strict end-point distance and source modulo/reset rhythm. The supplied Basic repeats this cue; no artificial one-shot completion is added. |
| T056 / LIGHT | The real handler from Block 4 is now accepted with its full replay and the three original prefab choices: map2, map4 and map13. |
| T057 / LIGHTS | Current-floor trigger followed by global off-floor progression, dimming, shared Mental creation at 100, speed 0.013, lethal distance after 100, fire/lighting/horror cues and cleanup at 500. |
| T058 / FLASH | All three starting variants and their distance triggers, random horror cue, frame-zero appearance, animation disable, current-floor-only lifetime and shared-actor deletion after 40. No extra view/LOS trigger or scripted kill rule. |

The registry now marks these ten solo implementations as ported. Separate multiplayer owners and later solo handlers remain pending. T049–T058 are checked in the implementation backlog; next is T059 / Block 6.

## Source details deliberately retained

- PROCEED uses **FloorTimer(1)** even if you force its ACT onto another floor. Its source music gain can exceed 1; the audio backend clamps the audible channel range. For its natural replay use floor 1.
- RADIO4 is optional. Radios 1–3 select distinct EN/RU recordings; radio 4 uses the same original payload in both editions. No duplicate file is added.
- LOCK's `<250` and `>=250` blocks are separate IF statements: a tick beginning at 249 advances to **251**. Its ambient-17 cue inside the `<250` block at 340 is unreachable and remains unreachable. The untagged local `r` is an integer, so the lighting ramp preserves nearest/even conversion rather than using a smooth fractional ramp.
- LOCK mutes the old music channel and creates a new Gathering Darkness channel. It does not stop the muted old channel immediately. The detached channel is released when it ends or when the run is reset.
- LOCK's camera turns compose local rotations, consume exactly three Rnd calls per eligible update and affect the rendered camera before normal mouse positioning resets it. The player-facing yaw is not replaced by camera shake.
- STEPS and BREATH retain their original `<3000` guard, but their reset loops are not a normal one-shot ending. Their timers freeze when their current-floor handler is not selected and resume on returning.
- EmitSound cues follow the actual shared SoundEmitter or moving door. Existing spatial channels move with those entities; a second emitter write can move an already-playing cue. Ambient placement and the scripted cues use the same emitter state.
- LIGHTS and FLASH use the shared **CurrEnemy** pointer. A later write wins; cleanup operates on the then-current actor. Older overwritten actors are not silently removed by a new private per-event manager. Their owned resources are still reclaimed on retry.
- FLASH disables DO_ANIMATION without restoring it on completion. LIGHTS enables it; source-compatible retries preserve this flag. Common movement/gravity remains the Block 4 implementation.
- Brief best-effort haptics on FLASH/LIGHTS reuse the existing cooldown. No extra gameplay RNG calls are consumed by audio, rendering or haptics.

## Replays

Development Vite mode uses local platform initialization. For a production preview add `platform=local`. All explicit seeds, actor/forced-event testing and chapter shortcuts remain ineligible for competitive progress.

Examples:

- `?seed=42&event=PROCEED&eventFloor=1`
- `?seed=42&event=RADIO2&eventFloor=2&eventTimer=149`
- `?seed=42&event=LOCK&eventFloor=7`
- `?seed=42&event=LIGHT&eventFloor=2`
- `?seed=42&event=LIGHTS&eventFloor=2`
- `?seed=42&event=FLASH&eventFloor=2&eventTimer=1` (also 2 or 3)
- `?seed=42&event=STEPS&eventFloor=2` / `event=BREATH`

Some trigger locations require walking toward the original end/center/start point. Developer spawn avoids pits/initial floor penetration; it does not replace source room geometry. The isolated LIGHT floor-2 example uses an opening flight; ordinary generation retains all three original LIGHT-prefab choices. The normal start without an event selector is the opening-sequence integration path.

`window.__scp.events` exposes bounded optional traces, ordered audio commands, source camera turns, shared resources and CurrEnemy for inspection. `tests/block5-browser.py` also probes late LOCK thresholds directly; the full unskipped handler timelines are checked independently by the native reference fixtures.

## Verification

- **120 tests pass**, including all previous blocks' logic regressions.
- An independent C++ transliteration produces **32 replays / 17,280 tick snapshots**. Both floor parities, leaving/re-entering, all FLASH initial variants, source timer guards, LIGHTS survival/lethal outcomes, sound selection/order, actor/resource state, music/light/fog and RNG state/call counts are compared.
- Frozen excerpts contain all **11 relevant Basic case bodies** and the source hash. Additional checks cover optional radio assignment, strict thresholds, moving/shared emitters, shared actor overwrite/cleanup, native camera composition and LIGHT's three prefab mappings.
- Strict TypeScript + Vite build passes. Main JavaScript is about **154 kB / 50 kB gzip**. No runtime WASM or new codec/library dependency.
- Chromium software-GPU integration passes for opening radio playback, EN/RU radio assets, lock geometry and music replacement, moving emitters, late cues, all FLASH variants, lethal LIGHTS and death/retry cleanup. Existing Block 2/3 and Block 4 browser suites also pass.
- Texture, model, MP3 and font payloads are byte-for-byte unchanged from Patch 004. Existing model validation remains applicable; the 900-position rig oracle is included in the passing regression suite.

Sound checks verify dispatch on source ticks and MP3 media playback. They do not claim sample-identical onset to the native OGG files. T012/native executable comparison and physical Firefox/Safari/iOS/Android/controller approval remain open. This patch completes the source port and internal acceptance for Block 5, not the later gameplay blocks or final native/device parity approval.
