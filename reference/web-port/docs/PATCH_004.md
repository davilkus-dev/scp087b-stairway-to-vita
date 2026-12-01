# Patch 004 — Block 4: monster and event foundations

Apply this archive over the complete project after Patch 003, preserving the `scp087-web/` directory. It contains changed/new files only. No dependency installation changes are required. Git remains yours to initialize.

```sh
cd scp087-web
npm ci
npm test
npm run test:models
npm run build
npm run dev
```

Production preview outside Yandex still requires `?platform=local`. Existing movement, sprint, mouse/touch/controller and pause controls remain. Interaction is **held** mouse button 1 / touch Action / gamepad A or right trigger. Strict source distance and view tests are shared; an extra line-of-sight condition is not added to buttons. Death exposes Retry only after `KillTimer > 240`; Escape, the button, or a fresh controller action retries. There is no Exit option. Death uses a short, best-effort touch/controller vibration with a cooldown.

## Foundation coverage

T037–T048 are implemented and internally checked. Event-specific stories and puzzles remain their numbered tasks in Blocks 5–10. The real ACT_LIGHT handler provides this block's isolated replay; its broader T056 acceptance remains with Block 5. Other registry entries describe pending implementations honestly, rather than running placeholder scares.

| Foundation | Source behavior retained |
| --- | --- |
| Queries | `EntityVisible` is origin-to-origin LOS through enabled pick geometry/obscurers; it is independent of view, fog and collision categories. Native polygon picks are one-sided. GLB winding is restored to native LH winding for room picking. `EntityInView` tests transformed bind-box corners for meshes and origin points for pivots/sprites, with original camera zoom/aspect/near/far. A cached triangle hierarchy accelerates LOS. |
| Event registry | All 53 ACT IDs have their original pass membership, backlog owners and generated/inactive/marker/multiplayer status. No legacy event is added to ordinary generation. |
| Scheduler | Ascending active-floor pass, then a freshly evaluated current-floor pass. No automatic timer increment, automatic completion, or next-tick delay is inserted between source statements. PlayerFloor is captured before movement for the event phase. |
| Resources | Explicit ownership for objects, actors, stoppable sounds and other callbacks; idempotent cleanup. Shared writes remain last-writer wins. Releasing an event does not resurrect an earlier ambient/CurrEnemy override. Named audio channel reassignment does not implicitly stop an older channel. |
| Geometry | Source cubes start with collision/pick type zero. Position, scale, yaw/pitch/roll, local MoveEntity, parent/global translation, previous collision transforms and explicit player/platform placement are separate. The original finale carries players explicitly; no rigid-body friction/carry behavior is invented. |
| Mental family | One shared mesh/20-joint rig and shared skin textures for Mental, 173/Redmist, Eyekiller, Clothwander and Unknown. Source scale 0.15, creation Y offsets, later mesh offset −0.4 and collider radii 0.2 × 0.5. WebGL 1 CPU skinning avoids mandatory GPU bone-texture/uniform extensions and WASM. Per-actor position buffers are reused and freed at removal/retry. |
| Animation | Original 305-frame sequence, source metadata FPS conversion, quaternion interpolation, `SetAnimTime` modulus and literal Animate2 increments/strict bounds. Walk 0–14, attack 32–44, idle 205–299, and 166–173 / 301 poses are covered. |
| Common enemies | Mesh position/yaw lag, temporary +1 collider lifts, facing flag, forward movement, integer remembered/old positions, animation decisions, previous map contacts/gravity, step cues, proximity blur/zoom and original LOS-memory behavior. No pathfinder. Event-specific kill distances remain in their own handlers. |
| Glimpses | Passed-floor deletion; proximity, visibility and random disappearance; eager RNG consumption; view-dependent NoSFX; independent sprite lifetime and draw culling. |
| Death | Free-fall < −0.18 and landing < −0.11 checks; first death cue; timer increment before camera/light/fade decisions; collapse through 89, retained camera afterward, native red/black phases, delayed retry and 20 ms prompt blink. Player input movement stops, gravity/event progression continues until the death prompt. |
| Restart | Event/actor/object/sprite/atlas/voice cleanup, room regeneration, source spawn differences on retry, reset fog/intro/music/death/contacts/input. Texture/model caches remain bounded and reusable. |

## Important asset repair

The existing Assimp mental GLB had lost earlier animation keys: Assimp retained only the final B3D KEYS chunk per node. Patch 004 repairs **mental-b06487ad91ae.glb** from all original KEYS chunks and updates its manifest byte count. Geometry, skin joints, bind matrices, indices, texture aliases and source identity are retained. The offline converter now merges these chunks before compacting the GLB, so regeneration preserves the fix. No textures or audio are retranscoded or duplicated.

`tests/reference/block4_pose.py` independently reads the original B3D hierarchy, keys and bone weights with NumPy. Its saved fixture checks 15 poses × 60 mapped vertices against runtime skinning. This catches a rig that loads and validates structurally but silently stands still. Maximum observed coordinate difference is approximately 0.0000012 model units in the sampled checks, before runtime scale.

## Developer replay

Use the local Vite URL with:

- `?seed=42&event=LIGHT&eventFloor=2&actor=mental` — isolated foundation replay on a flat opening flight, followed by normal controls. Add `platform=local` for production preview.
- `event=ACT_LIGHT` or `event=26` is also accepted. `eventTimer` defaults to 1. All registry names/IDs can be selected; pending handlers remain pending and geometry/legacy IDs do not gain invented behavior.
- `actor=mental|173|eyekiller|clothwander|unknown` selects a development actor. Its common behavior is available; an actor alone does not add an event-specific lethal rule.
- `chapter=upper|lower|second` keeps its existing meaning. Select a floor within that area's generated rooms when forcing an event there. Developer spawn uses a downward pick to avoid starting inside solid floors or in a pit; it does not fill missing source rooms or replace their geometry. Some events require walking to their real trigger location.

Explicit seeds, forced events, actor testing and chapter shortcuts are excluded from competitive progress. Ordinary generation retains the Patch 003 golden startup RNG results. Developer object/query/interaction/restart diagnostics and the registry are exposed through `window.__scp`. No leaderboard is implemented in this block.

## Restart details that must not be “fixed” silently

Original RestartGame does **not** reset stamina/overload/exhaustion timer, MatchTimer, AmbientTimer, zoom timer, pitch or all camera-bob variables. It appends to MapString and continues the RNG instead of reseeding. These omissions are preserved and tested. Upper-sector retry starts at Y −1.2, lower retry at −98.4 and second-area retry at −280.4; these differ from some initial start positions. Browser held-input queues, contacts, active voices and GPU instance resources are cleared to prevent stale browser state/resource growth.

## Verification

- `npm test`: 79 passing tests, including the prior blocks' regressions.
- Independent native C++ transliteration: 240 enemy updates, 240 death updates and 28 glimpse scenarios across four seeds. Also tests scheduler transitions, both ACT_LIGHT parities, all 53 selectors, native transforms, strict interaction/fall gates and 100 cleanup cycles.
- Raw B3D pose oracle: 900 sampled positions across 15 poses; all runtime output coordinates finite.
- `npm run test:models`: 62 GLBs validated, zero errors.
- Strict TypeScript + Vite production build passes. Main JavaScript is approximately 148 kB / 48 kB gzip; the repaired GLB is 1,089,088 bytes uncompressed on disk.
- Chromium software-GPU integration and previous browser regression results are in `reports/`.

The native game executable and physical iOS/Android/Safari/Firefox/gamepad devices have not been used to approve this patch. T012 and final platform/native acceptance remain open. These are source ports with internal reference/GPU checks, not a claim that the complete game or all scares are already 1:1 verified.

Relevant upstream engine references used alongside the supplied Basic: [query wrappers](https://github.com/blitz-research/blitz3d/blob/master/bbruntime/bbblitz3d.cpp), [LOS and collision update](https://github.com/blitz-research/blitz3d/blob/master/blitz3d/world.cpp), [frustum](https://github.com/blitz-research/blitz3d/blob/master/blitz3d/frustum.cpp), [animation time](https://github.com/blitz-research/blitz3d/blob/master/blitz3d/animator.cpp), [key interpolation](https://github.com/blitz-research/blitz3d/blob/master/blitz3d/animation.cpp), and [B3D KEYS loading](https://github.com/blitz-research/blitz3d/blob/master/blitz3d/loader_b3d.cpp).
