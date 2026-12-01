# SCP-087-B Extended Edition 4.1 — ordered project backlog

Version 1.12 · 15 November 2026 · progress through Patch 013

This is the live implementation backlog for the WebGL port. Code changes are delivered separately as sequential changed-file patches. Work proceeds in numbered order, one task at a time, grouped into blocks. Gameplay comes first; full web menus follow completed single-player mechanics; multiplayer is the final feature block.

## Existing baseline — do not rebuild it

The current project has source-driven procedural generation for all three starts, shared sign/glimpse resources, fixed simulation/collision, source player feel, audio streaming and atmosphere, a 60 FPS render cap, the separate JavaScript Yandex bridge and locale-aware assets. Assets are 74 unique PNGs plus native BC/ETC variants, 62 GLBs and 132 MP3s (47 mono / 85 stereo). The three duplicate texture pairs already share payloads. Unused test.x and zero-byte map25.x are excluded; intentional empty mapnothing.x remains. Asset decoding/structure and Chromium GPU tests exist; the starter headless Firefox GPU gap still requires a real rendering test.

Static scenes, collision, fixed simulation, player/audio/atmosphere, source-level generation and Block 4 foundations are implemented. Shared skeletal playback, common enemies, glimpse lifetime, held interaction, event scheduling/resources, death and retries are available. The opening/basic scares, primary chase/observation encounters and Block 7 sector/remaining cue/trap handlers are now implemented. Block 8 special rooms, both elevator sequences and legacy solo handlers are implemented. Block 9 second-area entry, its encounters, both sequential finales and final scene/credits now have source implementations. Full menus, durable cloud saves and live SDK verification remain later work. Patch 004 repairs missing mental animation KEYS while retaining its shared geometry/skin identities. The historical technical-design inventory of 64 GLBs is superseded by the starter status.

## Progress convention — Patch 011

Checked task rows record completed implementation and the internal source/logic/browser checks requested for each patch. Original “Done when” paragraphs remain the final parity targets; a checked row is not a claim of native executable or physical-device approval. Those external checks are tracked separately through T012 and the final fidelity/browser gates. T001–T011, T013–T108 and T110–T132 are implemented and internally checked; **T012 and T109 remain unchecked**. Blocks 1–9 have implementations. Block 10 source/start/pause/coverage work is implemented, but its full-run parity gate is open; Block 11 menus/settings/localization are implemented and internally checked; Block 12 client integration is internally checked; Blocks 13 onward and real console/draft acceptance remain open. Native visual/audio/executable and physical-device comparison remains pending alongside the broader original-executable comparison. Block 4 includes query/interaction and event scheduling/resource primitives, the shared animated monster family, glimpse lifetime, death and source-compatible retries; ACT_LIGHT is its isolated real-handler replay. Block 5 adds PROCEED, RADIO2–4, LOCK, STEPS, BREATH, LIGHT, LIGHTS and FLASH, including their source quirks and shared state. Block 6 adds RUN, RUN_2, RUN_3, RUN_4, 173, 173_2, WAIT, BEHIND, CHARGE173 and SUDDEN_ATTACK, with separate chase routes, source observation/audio/FX rules, button/door geometry and original terminal behavior. Its 48 independent C++ replays compare 27,280 event ticks; all 176 logic tests and Chromium software-GPU integration/regressions pass. Block 7 adds TRANSITION, ATTENTION, MENTAL_TRAP, CORNER_TRAP, CELL, CELL_2, TRICK1, TRICK2, ROAR, UNKNOWN, TURNAROUND, SPIDER, RANDOM_SOUND and GORIGHT. Its 86 independent C++ replays compare 90,500 event ticks; all 274 logic tests and Chromium software-GPU integration/regressions pass. Lower-sector retry and a serializable checkpoint intent are implemented; durable Yandex persistence remains T124–T127. Block 8 adds BROKENROOM, BIGSTAIRSROOM, MAZE, BLUR, ELEVATOR, ELEVATOR_START, verified ELEVATOR_END marker geometry and callable legacy TRAP/DARKNESS bodies. Its 48 independent C++ replays compare 52,400 event ticks; all 335 logic tests and Chromium software-GPU integration/regressions pass. The long-elevator replay includes its landing marker; source collision reset, radio mesh collision and original textured-X material color rules are applied. TRAP/DARKNESS remain absent from normal generation. Block 9 adds ILLUSIONS, ILLUSIONS_2, HALLWAYTRAP, TRICK3, the complete first-area ENDING transition and second-area ENDING_2 puzzle/escape/scripted walk/credits. EndingScene uses all five real UV1 lightmaps. Source nested loops suspend gameplay and use separate active wall-time clocks; terminal completion returns to the web menu. Its three focused independent C++ control-flow traces compare 12,628 snapshots; all 351 logic tests, Chromium finale integration in EN/RU and earlier browser regressions pass. This is source implementation with internal checks; executable/device/full-run comparison remains pending. Patch 010 adds the original ready/intro sequence with actual EN/RU recording completion, all three normal start choices, source pause restrictions and independent lifecycle owners. It fixes UpdateEnemies ordering outside the player movement gate and fully resets fresh launches independently of native death Retry. All 53 ACT IDs and 58 source cases are classified; 382 logic tests pass. Eighteen normal-generated scheduler routes (172,164 updates across three seeds, three starts and both locales) reach actual credits without forced ACTs or direct timer writes. These use waypoint/LOS fixtures and do not replace a continuous collision/input playthrough or native executable comparison. T106–T108 and T110 are checked. **T109 remains open**, as does T012; this is not a 1:1-approved single-player build. Patch 011 adds the SCP-themed HTML/CSS menu system, local validated settings, live RU/EN text/artwork/audio switching, adaptive hints, keyboard/controller focus and actual loading/error recovery. Oswald/Roboto Mono are bundled locally with Cyrillic and OFL notices. Language IDs -1/0/1 preserve Auto versus manual preference; cloud sync remains Block 12. Render cap is now selectable at the user's request; gameplay remains 60 Hz and VSync is browser-managed. All 394 logic tests and Chromium UI/gameplay regressions pass. T111–T120 are checked; T109/T012 stay open. The user explicitly requested proceeding to Block 11 despite that external comparison gate. Patch 012 implements Block 12 client integration, with source/SDK/DOM emulation checks. Live console setup and physical-browser acceptance remain separate gates. Next implementation task: T133 / Block 13.

## What “1:1” means

The behavior target is the supplied Extended Edition **v4.1**, with its original first area, lower sector, second area, finale, room probabilities, player feel, monsters, sounds and multiplayer role/scare rules. The EN/RU source files are identical; localized content is selected separately. Preserve oddities that affect observable behavior. Do not silently “improve” enemy AI, normalize keyboard diagonals, simplify random branches, alter pause/interaction gates, add a new ending or enable dead event code.

The source has not yet been proven equivalent to the supplied executable by a reference playthrough. For every gameplay task, capture or obtain the relevant original desktop behavior before approving parity. If source and executable disagree, record the discrepancy and resolve which v4.1 behavior is the target. Until that reference evidence exists, mark a feature **ported from source**, not **1:1 verified**. A missing reference is an explicit acceptance dependency, not permission to guess.

Approved differences are the browser menu/removal of desktop launcher, resolution and Exit; PNG/BC/ETC/MP3 delivery; 60 FPS browser scheduling; mobile/gamepad controls and sparse haptics; RU/EN SDK localization; cloud saves/leaderboards/platform engagement; and the new WebSocket room service. These must preserve underlying game rules. No jumping, manual crouch, inventory, new flashlight mechanic, physics puzzles or generic co-op campaign are added. Source exhaustion-related camera lowering is retained.

Asset conversion is not bit-exact output: BC/ETC and MP3 are approved lossy formats. Match appearance, atmosphere, audible timing and gameplay, and record accepted compression differences. Do not claim pixel-identical or sample-identical reproduction from these formats.

## Working rule for every task

1. Read the cited source and record its inputs, constants, branches and relevant reference trace.
2. Implement only that task, preserving update/random-call order and original numeric semantics.
3. Force/replay the relevant situation, including failure/terminal paths and both room parities where applicable.
4. Record the actual result against the task's completion check; fix regressions before moving on.
5. Check implementation progress after its internal checks pass; record outstanding native-reference acceptance separately and keep explicit approval tasks unchecked. Development teleports/forced events never count toward competitive progress.

One fixed gameplay tick is normally 1/60 second. Render callbacks never advance gameplay directly. Source intro/ending loops also contain explicit Delay calls: extract those wall-clock timings and schedule them without blocking the browser, rather than converting every source loop to a 60 Hz tick. The original floor update has an all-active-floor pass and a current-player-floor pass. Some timers and same-tick transitions depend on their order.

For seed identity, preserve the original **shared** RNG stream and call order, including random sign generation, glimpses, footsteps, breathing and runtime events where the source uses it. Only newly added port-only presentation effects may use another stream. Optimized sign rendering must not move its random calls. Full-run reproducibility needs RNG state plus the same tick/input/control-flow trace, not just the initial seed.

Task labels are stable references for future requests, such as “implement T001 only.” Implementation order is sequential; later UI, saves and networking rely on the verified gameplay rather than redefining it.

## Blocks and completion gates

| Block | Tasks | Result |
| --- | --- | --- |
| 1. First playable original staircase | T001–T012 | A player can walk from map0 into original adjoining staircases with correct camera scale and collision. |
| 2. Complete player feel and atmosphere | T013–T024 | A quiet original staircase feels like the desktop version, including sprint exhaustion and sound timing. |
| 3. Exact procedural generation | T025–T036 | Reference seeds reproduce event arrays, room choices, signs, glimpse placement and final random state. |
| 4. Monster and event foundations | T037–T048 | One isolated scripted event can be replayed and compared without changing production randomness or score eligibility. |
| 5. Opening and basic scares | T049–T058 | The original opening and upper-sector cue sequence can be played without placeholder scares. |
| 6. Chases and primary monster encounters | T059–T068 | All generated pursuit/observation encounters are survivable and lethal under the same reference conditions. |
| 7. Sector transition and remaining encounter variants | T069–T082 | The lower sector has its full original event repertoire and correct checkpoint transition. |
| 8. Special rooms and elevator sequence | T083–T091 | Every special room has its original navigation, hazards and state transitions; inactive code does not become a new random encounter. |
| 9. Second area and complete ending | T092–T105 | A continuous run reaches the actual final credits through both original area finales. |
| 10. Complete single-player parity | T106–T110 | Full upper-sector-to-credits runs and original chapter starts pass in both locales. |
| 11. Web menu and full localization | T111–T120 | Every player-facing flow works in RU/EN with mouse, keyboard, touch and controller. |
| 12. Yandex platform, durable progress and engagement | T121–T132 | Real console-draft checks prove persistence, legitimate progress and platform lifecycle behavior. |
| 13. Mobile, browser and performance completion | T133–T144 | Physical target-device runs pass without altered gameplay timing or missing off-screen events. |
| 14. Multiplayer room service — after single-player | T145–T154 | Players can create/join/explore real rooms through the new service with correct visibility and error behavior. |
| 15. Original multiplayer gameplay and network correctness | T155–T175 | A real multi-device session reproduces original multiplayer roles and scare rules with authoritative state. |
| 16. Final publication and regression | T176–T183 | One reviewable release candidate passes all gameplay, platform and room-service gates. |

## Ordered tasks

### Block 1 — First playable original staircase

Replace the triangle with one small, walkable slice of the actual game. Menus are later.

- [x] **T001 — Add the fixed 60 Hz gameplay clock.** Keep the existing 60 FPS render cap; add independent fixed simulation ticks and bounded catch-up, with clean pause reset.
  - **Done when:** The same input trace gives the same tick count and player state at 30/60/120/144 Hz presentation.
  - **Reference:** `game.bb:844,1042-1283`.
- [x] **T002 — Establish Blitz-compatible numeric and transform rules.** Record float/integer conversion, degrees, handedness, yaw signs, transform order and world/local movement conventions.
  - **Done when:** Small reference fixtures agree, including negative coordinates and floor-index boundaries.
  - **Reference:** `game.bb:1870-1941,2042-2119`.
- [x] **T003 — Load one static GLB as a scene.** Build the runtime node/primitive/accessor loader for map0 and the default stair mesh, retaining per-primitive materials.
  - **Done when:** Every primitive appears with the source node transform; geometry is shared between instances.
  - **Reference:** `game.bb:2219-2257`.
- [x] **T004 — Render original room materials.** Bind the existing capability-selected BC/ETC textures, UV transforms, material colors and relevant Blitz FX/blend settings.
  - **Done when:** Compare the original room at fixed camera poses; ETC alpha and BC3 edges have no black boxes or swapped channels.
  - **Reference:** `game.bb:494-500; GLB material metadata`.
- [x] **T005 — Place the original spawn and camera.** Match source player spawn, initial -90-degree yaw, camera offset, clipping and projection; measure original FOV/zoom behavior.
  - **Done when:** Door, walls and stairs have the original apparent size and position; no guessed FOV or second model scaling.
  - **Reference:** `game.bb:474-477,488-492,801-832,1886-1941`.
- [x] **T006 — Build collision geometry and groups.** Extract transformed static triangles and implement the source collision-type matrix, including query-only/invisible/friendly distinctions.
  - **Done when:** Collision fixtures identify the same surfaces/groups as the original.
  - **Reference:** `game.bb:397-402,644-652`.
- [x] **T007 — Implement swept player ellipsoid movement.** Use the original 0.2 horizontal / 0.72 vertical radii, continuous contacts and wall/corner sliding.
  - **Done when:** Walls, corners, stairs, ceilings and narrow passages pass reference collision routes without tunneling.
  - **Reference:** `game.bb:431-433,488-492`.
- [x] **T008 — Port walking and keyboard combinations.** Apply original ordered forward/back/strafe operations: 0.02 / 0.016 / 0.012 per tick; include arrow keys and opposing-key behavior.
  - **Done when:** Timed distances, diagonals and opposing-key cases match the reference; no automatic diagonal normalization.
  - **Reference:** `game.bb:1124-1210`.
- [x] **T009 — Port gravity and landing contacts.** Match -0.004 vertical-velocity change per tick, ground recognition, step/landing state and original movement/collision ordering.
  - **Done when:** Stair descent, ledges and landing trajectories match; falling does not float or snap to a single ground ray.
  - **Reference:** `game.bb:1217-1269`.
- [x] **T010 — Port mouse look and smoothing.** Match five-sample smoothing, source sensitivity scaling, invert-Y and normal pitch limits; adapt input capture to pointer lock.
  - **Done when:** Recorded mouse-delta sequences produce matching yaw/pitch and turn latency.
  - **Reference:** `game.bb:1886-1941`.
- [x] **T011 — Join adjacent original rooms.** Place map0 and several original stairs with alternating transforms and correct floor indexing.
  - **Done when:** Walk across both even-to-odd and odd-to-even seams without gaps or collision jumps.
  - **Reference:** `game.bb:2042-2119`.
- [ ] **T012 — Approve the first playable slice.** Compare a timed movement route against a desktop reference recording and state measurements.
  - **Done when:** Walking, camera, stairs and collision are accepted before expanding the map; unresolved differences stay listed.
  - **Reference:** `game.bb:1042-1283,1886-1941`.

**Block gate:** A player can walk from map0 into original adjoining staircases with correct camera scale and collision.

### Block 2 — Complete player feel and atmosphere

Finish all normal single-player movement/audio/render behavior before scares.

- [x] **T013 — Port sprint gating and speed changes.** Match Shift eligibility, 1.7 multiplier, original boolean expressions and event speed overrides.
  - **Done when:** Sprint starts/stops on the same ticks and preserves the source behavior with opposing and diagonal inputs.
  - **Reference:** `game.bb:1040-1064`.
- [x] **T014 — Port stamina drain and recovery.** Keep maximum 230, drain/recovery order, overload accumulation and stamina timer state.
  - **Done when:** Golden sprint/rest traces match values at every tick.
  - **Reference:** `game.bb:1065-1122`.
- [x] **T015 — Port exhaustion and camera lowering.** Reproduce forced slowing/stopping, overload recovery, breathing cue and lowering/rising camera.
  - **Done when:** Full exhaustion and repeated exhaustion recover at the same time; no invented manual crouch action.
  - **Reference:** `game.bb:1065-1105`.
- [x] **T016 — Port walking/running camera motion.** Reproduce side/up motion, shake, roll and ending-mode variations independently of mouse look.
  - **Done when:** Camera traces and footfall phase match at walking and running speeds.
  - **Reference:** `game.bb:1139-1186,1850-1868`.
- [x] **T017 — Port normal zoom and fog timers.** Match source ZoomTimer and FogTimer evolution and their precedence over ordinary camera settings.
  - **Done when:** Projection/fog changes follow reference timelines at multiple display refresh rates.
  - **Reference:** `game.bb:1033-1038,1203-1207`.
- [x] **T018 — Port player footsteps, landings and breathing.** Use the original sound pools, random selection, steptimer and breathtimer rules, including low stamina.
  - **Done when:** Footfall cadence and landing/breath cue triggers agree; sound RNG calls retain source ordering.
  - **Reference:** `game.bb:1143-1164,1238-1267`.
- [x] **T019 — Complete positional Web Audio routing.** Add listener transforms, distance gain, stereo handling and source-emitter scale/range behavior.
  - **Done when:** Fixed emitter/listener routes reproduce the original audible range and left/right image.
  - **Reference:** `game.bb:479,521-638,1227-1235,1943-2039`.
- [x] **T020 — Stream long music, ambience and radio.** Extend the starter audio subsystem with media-element streaming, fades, pause/seek and bounded short-effect buffers.
  - **Done when:** Long tracks are not all decoded into phone memory; MP3 starts, loops and voice endings remain correctly timed.
  - **Reference:** `game.bb:1007-1030; technical design 3.4`.
- [x] **T021 — Match ambient light, black fog and vignette.** Reproduce fixed-function material lighting, fog ranges and camera-attached multiplicative vignette.
  - **Done when:** Reference stills agree in bright entry rooms and dark stairs, with documented compression tolerances.
  - **Reference:** `game.bb:474-477,659-684`.
- [x] **T022 — Port the recurring match/fire blackout.** Reproduce MatchTimer, fire-off/fire-on cues, temporary darkness and its reset randomness.
  - **Done when:** Forced blackout timelines and recovery match, including interaction with other lighting overrides.
  - **Reference:** `game.bb:1109-1118`.
- [x] **T023 — Recreate temporal screen feedback.** Implement previous-frame feedback with separate read/write targets and source blend strength/timing.
  - **Done when:** Moving reference objects leave the same kind of trail; resize/pause does not leak a stale frame.
  - **Reference:** `dreamfilter.bb:3-39; game.bb:1283-1300`.
- [x] **T024 — Map touch/gamepad to the same player actions.** Complete move/look/sprint/interact/pause action semantics without changing keyboard maxima or original player rules.
  - **Done when:** Analog maximums match keyboard speeds; look is refresh-independent and simultaneous touch actions work.
  - **Reference:** `technical design 8; game.bb:1042-1283`.

**Block gate:** A quiet original staircase feels like the desktop version, including sprint exhaustion and sound timing.

### Block 3 — Exact procedural generation

Port source generation and all random dependencies before balancing or presentation changes.

- [x] **T025 — Identify and reproduce the original random generator.** Determine the actual Blitz SeedRnd/Rand/Rnd algorithm and bounds behavior from reference traces; do not substitute a convenient JS PRNG.
  - **Done when:** Known integer/float sequences, seeding and inclusive bounds agree; seed-identical claims remain blocked until verified.
  - **Reference:** `game.bb:404; CreateMap/CreateFloor/CreateGlimpses`.
- [x] **T026 — Add a complete random-call trace.** Log call order, arguments, result and RNG state across generation and later runtime systems.
  - **Done when:** A known reference seed has an explainable trace; async loads and localization do not reorder gameplay calls.
  - **Reference:** `game.bb:2042-2182,2219-2797`.
- [x] **T027 — Define floor, room, event and progress identities.** Create explicit run state with 210 source loop slots plus the inclusive DIM sentinel (211 entries), and distinct room-instance index, PlayerFloor, sign text, chapter and competitive progress.
  - **Done when:** Boundary tests distinguish all identities, including the ending scene at 200.
  - **Reference:** `game.bb:507-514,1031,2219-2797`.
- [x] **T028 — Port room placement and signs together.** Preserve even/odd transforms, sign placement and sign randomness at the same point in generation; render text through an atlas.
  - **Done when:** Sign strings and post-sign RNG state agree without one 512-square texture allocation per floor.
  - **Reference:** `game.bb:2042-2119`.
- [x] **T029 — Port upper-sector event assignments.** Copy source assignment order, probabilities, timer initializations and overwritten entries.
  - **Done when:** The complete upper-sector event/timer arrays match reference seeds, including absent optional events.
  - **Reference:** `game.bb:2293-2383`.
- [x] **T030 — Port lower-sector event assignments.** Copy weighted conditions, even-floor restrictions, retry loops and overwriting behavior exactly.
  - **Done when:** Lower-sector event/timer arrays match; no probabilities are simplified into equivalent-looking percentages.
  - **Reference:** `game.bb:2389-2480`.
- [x] **T031 — Port fixed milestones and second-area assignments.** Preserve assignments at 50, 92, 126, 127, 163, dependent empty slots and second-area parity rules.
  - **Done when:** Milestone arrays agree, including which earlier assignments are overwritten.
  - **Reference:** `game.bb:2482-2537`.
- [x] **T032 — Port first-area prefab selection.** Preserve i+1 event lookup, default-room distribution, floor restrictions and original MapString encoding.
  - **Done when:** Rooms 0-135 and the RNG trace agree for known seeds.
  - **Reference:** `game.bb:2542-2698`.
- [x] **T033 — Port second-area prefab selection.** Preserve rooms 140-170, default distributions and special event/prefab associations.
  - **Done when:** The second-area room list agrees; unused gaps are not filled with invented connecting rooms.
  - **Reference:** `game.bb:2700-2747`.
- [x] **T034 — Port original chapter start generation.** Match firstfloor behavior for upper/lower/second-area starts and clearing preceding event slots.
  - **Done when:** Each source start mode creates the same rooms and initializes the same timers.
  - **Reference:** `game.bb:2542-2553,2740-2750`.
- [x] **T035 — Port persistent glimpse placement.** Generate the original incidental sprite positions/skins only where source rules permit, consuming the correct random calls.
  - **Done when:** A complete generated glimpse list matches the reference and shares sprite resources.
  - **Reference:** `game.bb:2129-2182`.
- [x] **T036 — Approve end-to-end generator parity.** Compare full maps, signs, event timers, glimpse lists, room connectivity and final RNG state.
  - **Done when:** Multiple golden seeds and constrained edge cases pass; statistical similarity alone is not acceptance.
  - **Reference:** `game.bb:2042-2797`.

**Block gate:** Reference seeds reproduce event arrays, room choices, signs, glimpse placement and final random state.

### Block 4 — Monster and event foundations

Provide the shared primitives required by every event, with a way to force each for development.

- [x] **T037 — Port visibility and view-frustum queries.** Distinguish EntityVisible, EntityInView, line picks, distances and source bounds semantics.
  - **Done when:** Looking at, looking away from and occluding a target produce the same decisions as the reference.
  - **Reference:** `game.bb:1943-2000,2137-2155,2871-2883`.
- [x] **T038 — Port held primary-action interaction.** Match original distance and in-view requirements and MouseDown semantics; expose the same action on touch/controller.
  - **Done when:** Holding/tapping a button activates at the source threshold; no new raycast requirement changes interactions unless reference has it.
  - **Reference:** `game.bb:3627,3882,3908,3926,3947,3987,4136,4152,4647`.
- [x] **T039 — Create the complete event registry and development selector.** Account for all 53 ACT constants, including compound/global handlers, geometry-only markers and inactive or multiplayer uses.
  - **Done when:** Every ID has a coverage owner and reachability status; forced-event runs cannot update competitive progress.
  - **Reference:** `game.bb:507-514,2219-2797,2885-5339`.
- [x] **T040 — Reproduce the two event-update passes.** Keep source order: all active floors first, then current-player-floor handlers, with original timer comparisons and same-tick transitions.
  - **Done when:** A scripted trace matches on entry, leaving/re-entering, off-screen progression and concurrent active events.
  - **Reference:** `game.bb:2885-4390,4391-5339`.
- [x] **T041 — Add event-owned temporary resource handling.** Track event actors, walls, sounds and overrides while preserving observable source shared-state precedence.
  - **Done when:** Complete/abort/retry removes resources without silently changing conflicts that affect original behavior.
  - **Reference:** `game.bb:UpdateFloors,RestartGame`.
- [x] **T042 — Port scripted primitive geometry and movement.** Reproduce source cubes/doors/walls/buttons/platforms, collision group changes and motion in local/world coordinates.
  - **Done when:** Moving blockers and carried/contacting players follow reference fixtures; no general rigid-body engine changes the feel.
  - **Reference:** `game.bb:2121-2126; UpdateFloors`.
- [x] **T043 — Load and instance the mental rig with all skins.** Preserve skin matrices, source runtime scale/offset, skin textures and shared mesh resources.
  - **Done when:** Mental, Redmist/173, Eyekiller, Clothwander and Unknown variants align with their original collider.
  - **Reference:** `game.bb:1943-2040; server.bb:116,461,813`.
- [x] **T044 — Port source-frame skeletal playback.** Match Animate2, frame numbering and per-tick increments; test walk 0-14, attack 32-44, idle 205-299 and later multiplayer frames.
  - **Done when:** Pose snapshots and loop boundaries agree; GLB nominal clip FPS does not determine gameplay playback speed.
  - **Reference:** `game.bb:1943-2000,2186-2190`.
- [x] **T045 — Port common monster movement and reactions.** Reproduce pursuit/rotation flags, remembered player positions, gravity, animation choice, footstep sounds and proximity feedback.
  - **Done when:** Reference chase routes match positions, sounds and state changes without a new navmesh/pathfinder.
  - **Reference:** `game.bb:1943-2040`.
- [x] **T046 — Port glimpse update and disappearance.** Match range/visibility/random disappearance and NoSFX rules independently of draw culling.
  - **Done when:** Approach, look-away, occlusion and passed-floor routes match the source sprite lifetime.
  - **Reference:** `game.bb:2137-2155`.
- [x] **T047 — Port death and fall-death behavior.** Match free-fall and landing thresholds, KillTimer, camera collapse, lighting, music fades and delayed retry availability.
  - **Done when:** Monster/fall deaths occur on reference ticks and play the complete sequence before UI.
  - **Reference:** `game.bb:1238-1267,5429-5535`.
- [x] **T048 — Port complete restart/reset.** Reset actors, room resources, arrays, camera, fog, music and run state in the same observable way as RestartGame.
  - **Done when:** Repeated new/retry cycles leave no stale events, held inputs, sounds or resource growth.
  - **Reference:** `game.bb:5348-5427`.

**Block gate:** One isolated scripted event can be replayed and compared without changing production randomness or score eligibility.

### Block 5 — Opening and basic scares

Implement these separately, in this order. Each task includes its own forced replay and source comparison.

- [x] **T049 — Port ACT_PROCEED.** Port initial music fade and first radio cue, including the source timer advancing only in its relevant handler.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:4396 (case starts; include both passes where present)`.
- [x] **T050 — Port ACT_RADIO2.** Port timer initialization and the second radio message in the selected locale.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:4405 (case starts; include both passes where present)`.
- [x] **T051 — Port ACT_RADIO3.** Port timer initialization and the third radio message in the selected locale.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:4412 (case starts; include both passes where present)`.
- [x] **T052 — Port ACT_RADIO4.** Port the optional radio event without making it guaranteed.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:4419 (case starts; include both passes where present)`.
- [x] **T053 — Port ACT_LOCK.** Port the original door/lock sequence, progression activation and associated audio, including its timing gates.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:4813 (case starts; include both passes where present)`.
- [x] **T054 — Port ACT_STEPS.** Port distant footstep cue selection, placement and event completion.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:4539 (case starts; include both passes where present)`.
- [x] **T055 — Port ACT_BREATH.** Port the timed breathing event and its actual source modulo/reset lifetime; the supplied Basic repeats it rather than completing after one cue.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:4552 (case starts; include both passes where present)`.
- [x] **T056 — Port ACT_LIGHT.** Port the single-light event and its original prefab-dependent placement.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:3119 (case starts; include both passes where present)`.
- [x] **T057 — Port ACT_LIGHTS.** Port both the global and current-floor branches of the lighting scare, preserving shared state and timers.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:3094,4530 (case starts; include both passes where present)`.
- [x] **T058 — Port ACT_FLASH.** Port the fleeting appearance, texture/frame state, visibility conditions and cleanup.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:4466 (case starts; include both passes where present)`.

**Block gate:** The original opening and upper-sector cue sequence can be played without placeholder scares.

### Block 6 — Chases and primary monster encounters

Each variant gets its own task and complete replay; similar names do not imply identical logic.

- [x] **T059 — Port ACT_RUN.** Port the first chase variant, including both update passes, speed, sound and stopping/kill conditions.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:3131,4565 (case starts; include both passes where present)`.
- [x] **T060 — Port ACT_RUN_2.** Port the second chase variant in map26; include selection through ACT_RUN + Rand(0,3).
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:3231,4583 (case starts; include both passes where present)`.
- [x] **T061 — Port ACT_RUN_3.** Port the third chase variant with its own actor path, timing and thresholds.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:3287,4592 (case starts; include both passes where present)`.
- [x] **T062 — Port ACT_RUN_4.** Port the fourth chase variant; do not implement it as an alias of ACT_RUN.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:3180,4574 (case starts; include both passes where present)`.
- [x] **T063 — Port ACT_173.** Port look-dependent Redmist behavior, FX, trigger, sound and kill conditions.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:3343,4601 (case starts; include both passes where present)`.
- [x] **T064 — Port ACT_173_2.** Port the second 173 room, including its button interaction and both handler branches.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:3390,4612 (case starts; include both passes where present)`.
- [x] **T065 — Port ACT_WAIT.** Port the wait encounter, all timers, actor/audio behavior and both handler branches.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:3519,5003 (case starts; include both passes where present)`.
- [x] **T066 — Port ACT_BEHIND.** Port behind-player placement and the combined visibility/view tests.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:5030 (case starts; include both passes where present)`.
- [x] **T067 — Port ACT_CHARGE173.** Port charging Redmist, speed changes, trigger distance and terminal state.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:5061 (case starts; include both passes where present)`.
- [x] **T068 — Port ACT_SUDDEN_ATTACK.** Port the original sudden-attack sequence and its exact global trigger/kill behavior.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:3564 (case starts; include both passes where present)`.

**Block gate:** All generated pursuit/observation encounters are survivable and lethal under the same reference conditions.

### Block 7 — Sector transition and remaining encounter variants

Implement every remaining generated cue/trap separately. Do not replace these with a generic scare function.

- [x] **T069 — Port ACT_TRANSITION.** Port the floor-50 transition, button/door sequence, lower-sector state and source persistence intent.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:3590 (case starts; include both passes where present)`.
- [x] **T070 — Port ACT_ATTENTION.** Port the attention encounter in its original pit-room setting, including global timer progression.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:3002 (case starts; include both passes where present)`.
- [x] **T071 — Port ACT_MENTAL_TRAP.** Port the cross-room Mental trap, its trigger gates and actor behavior.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:3046 (case starts; include both passes where present)`.
- [x] **T072 — Port ACT_CORNER_TRAP.** Port the corner trap and original parity-dependent placement.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:5081 (case starts; include both passes where present)`.
- [x] **T073 — Port ACT_CELL.** Port the first window/cell encounter and its original view/distance rules.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:4734 (case starts; include both passes where present)`.
- [x] **T074 — Port ACT_CELL_2.** Port the alternate cell room and its distinct behavior.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:4777 (case starts; include both passes where present)`.
- [x] **T075 — Port ACT_TRICK1.** Port the first trick sequence and its complete sound/camera/object changes.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:4878 (case starts; include both passes where present)`.
- [x] **T076 — Port ACT_TRICK2.** Port the second trick sequence independently of TRICK1.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:4902 (case starts; include both passes where present)`.
- [x] **T077 — Port ACT_ROAR.** Port the roar event, emitter placement and any following event state changes.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:4987 (case starts; include both passes where present)`.
- [x] **T078 — Port ACT_UNKNOWN.** Port the Unknown appearance and its renderer/actor state.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:4508 (case starts; include both passes where present)`.
- [x] **T079 — Port ACT_TURNAROUND.** Port the turnaround warning/event and exact completion condition.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:4496 (case starts; include both passes where present)`.
- [x] **T080 — Port ACT_SPIDER.** Port the script-moved spider at the original scale and speed; do not invent a skeletal animation.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:4426 (case starts; include both passes where present)`.
- [x] **T081 — Port ACT_RANDOM_SOUND.** Port the sequential random branches, metal/explosion/voice outcomes and camera disturbance; preserve each Rand call.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:4438 (case starts; include both passes where present)`.
- [x] **T082 — Port ACT_GORIGHT.** Port the direction encounter and its original interaction, timing and actors.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:4673 (case starts; include both passes where present)`.

**Block gate:** The lower sector has its full original event repertoire and correct checkpoint transition.

### Block 8 — Special rooms and elevator sequence

Finish complex room geometry/timing and explicitly classify ungenerated legacy handlers.

- [x] **T083 — Port ACT_BROKENROOM.** Port broken-room geometry changes and both current/global handling.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:3436,5172 (case starts; include both passes where present)`.
- [x] **T084 — Port ACT_BIGSTAIRSROOM.** Port the large-stair event and restrictions relative to nearby BLUR events.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:3451 (case starts; include both passes where present)`.
- [x] **T085 — Port ACT_MAZE.** Port maze reveal/monster/interaction behavior without introducing pathfinding.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:5193 (case starts; include both passes where present)`.
- [x] **T086 — Port ACT_BLUR.** Port Eyekiller placement, range-based temporal feedback, audio and shared renderer effects.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:5154 (case starts; include both passes where present)`.
- [x] **T087 — Port ACT_ELEVATOR.** Port the optional elevator encounter, moving geometry and view-dependent gates.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:5230 (case starts; include both passes where present)`.
- [x] **T088 — Port ACT_ELEVATOR_START.** Port the full long elevator sequence from its fixed floor-92 assignment, including associated geometry/timers.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:2906 (case starts; include both passes where present)`.
- [x] **T089 — Port ACT_ELEVATOR_END.** Port the fixed floor-126 end-room marker and its relationship to the start sequence; do not invent a missing standalone handler.
  - **Done when:** Reference entry/exit geometry and elevator timeline agree; registry records this marker separately from a timed handler.
  - **Reference:** `game.bb:UpdateFloors`.
- [x] **T090 — Port ACT_TRAP.** Audit the existing global/current-floor trap handlers against actual reference reachability. Preserve behavior if callable, without adding it to normal generation.
  - **Done when:** Reachability is documented; any retained forced test agrees, and normal seeded maps gain no extra trap event.
  - **Reference:** `game.bb:3501,4967 (case starts; include both passes where present)`.
- [x] **T091 — Port ACT_DARKNESS.** Audit the legacy darkness handler separately from multiplayer darkness; retain the reference behavior only in the modes where it is actually available.
  - **Done when:** Normal generation remains unchanged; single-player reachability and multiplayer ownership are explicitly recorded.
  - **Reference:** `game.bb:5111 (case starts; include both passes where present)`.

**Block gate:** Every special room has its original navigation, hazards and state transitions; inactive code does not become a new random encounter.

### Block 9 — Second area and complete ending

The first-area finale leads into the second area; do not invent alternate ending choices.

- [x] **T092 — Integrate the second-area entry state.** Match area change, spawn, lighting, music and cleanup from a continuous run as well as the original chapter-start path.
  - **Done when:** Entering from area one and starting area two produce their respective correct source states.
  - **Reference:** `game.bb:812-823,4027-4057,5401-5414`.
- [x] **T093 — Port ACT_ILLUSIONS.** Port the first four-wanderer illusion room, including direction changes, distance/visibility audio and kills.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:3674 (case starts; include both passes where present)`.
- [x] **T094 — Port ACT_ILLUSIONS_2.** Port the second illusion-room variant and all distinct bounds/behavior; preserve compound random selection.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:3749 (case starts; include both passes where present)`.
- [x] **T095 — Port ACT_HALLWAYTRAP.** Port the second-area hallway trap, walls, movement and terminal conditions.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:5302 (case starts; include both passes where present)`.
- [x] **T096 — Port ACT_TRICK3.** Port the second-area trick separately from the first-area tricks.
  - **Done when:** Force the source event on each supported room parity; compare its complete trigger-to-cleanup trace, including any survival/death branches.
  - **Reference:** `game.bb:4926 (case starts; include both passes where present)`.
- [x] **T097 — Build the first-area finale setup.** Create the exact five buttons, platforms, initial monster placement and original geometry/collision.
  - **Done when:** A reference screenshot and collider inspection agree before enabling the sequence.
  - **Reference:** `game.bb:3824-3880`.
- [x] **T098 — Port the first-area finale puzzle and pursuit.** Port all five button states, platform motion, observation gates, monster speeds, sounds and deaths.
  - **Done when:** The complete successful puzzle and every lethal branch agree; held interactions cannot skip source states.
  - **Reference:** `game.bb:3881-4019,4059-4080`.
- [x] **T099 — Port the first-area finale transition timeline.** Match crush sounds, fog/brightness progression, movement lock, area switch and second-area music. Preserve source wall-clock delays where used.
  - **Done when:** The player arrives in area two at the correct narrative/audio moment with no leftover actors or overrides.
  - **Reference:** `game.bb:4015-4058`.
- [x] **T100 — Port the second-area finale puzzle.** Create the two buttons, wall, door and four wandering enemies; match bounds, turns and kill distances.
  - **Done when:** Both required interactions and all failure conditions agree with the source.
  - **Reference:** `game.bb:4082-4205`.
- [x] **T101 — Port the final escape and teleport.** Match escape trigger, slowing, white fog/zoom, audio and transition to scene index 200.
  - **Done when:** The source timeline reaches the correct destination; scene 200 is not interpreted as competitive floor 200.
  - **Reference:** `game.bb:4206-4250,4348-4371,5537-5562`.
- [x] **T102 — Render the final scene with its real lightmaps.** Use UV1 and all five endingScene lightmaps with source material multiplication; verify scene scale and camera.
  - **Done when:** Reference frames retain the original lighting and textures; lightmaps are not approximated as ambient occlusion.
  - **Reference:** `game.bb:2257,2741-2750; endingScene.b3d conversion metadata`.
- [x] **T103 — Port the final scripted walk and restricted camera.** Match EndingSceneMod movement, camera limits/roll, actor appearances/turns/positions and animation freeze.
  - **Done when:** Finale actor and camera traces agree from teleport through its last scene.
  - **Reference:** `game.bb:1908-1924,4250-4322`.
- [x] **T104 — Port ending audio, flashes and credits.** Reproduce bell, lights, ending music/radio, logo flashes, credit fades and source pacing; schedule without blocking the browser.
  - **Done when:** RU/EN timelines complete with audible lines intact; source Delay-based cadence is measured rather than assumed to be 60 Hz.
  - **Reference:** `game.bb:4323-4350 and nested ending loop`.
- [x] **T105 — Finish empty-floor and terminal-state semantics.** Preserve ACT_NOTHING and ending marker slots. Replace only desktop termination with a completed-run state returning to the web menu.
  - **Done when:** Endings finish once, cannot softlock, and never close the browser; blank prefab slots remain collision/event-correct.
  - **Reference:** `game.bb:2494-2499,2530-2537,2608-2611,2713-2716; final QUIT branch`.

**Block gate:** A continuous run reaches the actual final credits through both original area finales.

### Block 10 — Complete single-player parity

Close the gameplay loop and prove source coverage before doing the full web UI.

- [x] **T106 — Port the intro and start sequence.** Match original image order/durations, intro recordings, ready/start input and initial light/fire ramp; map confirmation to all devices.
  - **Done when:** Intro finishes/skips under the same configured conditions; audio completion gates and input lock are correct.
  - **Reference:** `game.bb:727-802,858-891`.
- [x] **T107 — Preserve original area/sector start choices.** Move original upper/lower/second-area selection into the web Singleplayer flow; preserve source availability and persistence intent.
  - **Done when:** Each supported start matches source spawn/generation and is correctly distinguished from a full competitive run.
  - **Reference:** `game.bb:96-181,803-832,CreateMap,RestartGame`.
- [x] **T108 — Resolve pause fidelity and platform interruption rules.** Match allowed in-game pauses; implement mandatory background/platform suspension with separate reasons and no catch-up burst.
  - **Done when:** Leaving one overlay does not undo another pause; any deliberate difference from source scare-time pause restrictions is recorded.
  - **Reference:** `game.bb:893-987; technical design 5.3`.
- [ ] **T109 — Run continuous single-player comparison routes.** Play multiple normal seeds and all supported chapter starts from beginning to actual completion, comparing events and transitions.
  - **Done when:** No placeholder event, wrong sector/music, inaccessible puzzle or missing finale remains in RU or EN.
  - **Reference:** `game.bb:main loop,CreateMap,UpdateFloors,Kill,RestartGame`.
  - **Patch 010 evidence / still open:** 18 normal-generated scheduler/waypoint routes across seeds 42/1337/2026, Upper/Lower/Second and EN/RU reach credits (172,164 updates); no forced ACTs/timer writes. Source case coverage and Chromium integration pass. A continuous collision/input playthrough and original Windows executable comparison have not been performed; Wine is unavailable in this environment. These remain acceptance dependencies, so T109 and this block gate stay open. See `docs/PATCH_010.md`.
- [x] **T110 — Close the 53-ID source coverage ledger.** Verify every named ACT ID, all handler branches and all side systems. Explicitly classify KALLE, WALK, FLASH_2, TRAP, DARKNESS, NOTHING and elevator-end behavior.
  - **Done when:** No unused constant becomes a new encounter; multiplayer-only behaviors are handed to their later tasks; unresolved EXE/source differences are listed.
  - **Reference:** `game.bb:507-514; game.bb/server.bb full source`.

**Block gate:** Full upper-sector-to-credits runs and original chapter starts pass in both locales.

### Block 11 — Web menu and full localization

Gameplay source implementations are in place; native full-run acceptance remains T109. The user explicitly requested this web UI milestone while that comparison gate stays open.

- [x] **T111 — Build the main menu and application states.** Add Singleplayer and Multiplayer as primary actions, then Settings, Leaderboards, More games and Credits.
  - **Done when:** Scene entry/leave is explicit; no old launcher, resolution selector or application Exit appears.
  - **Reference:** `technical design 5`.
- [x] **T112 — Build the Singleplayer start/continue flow.** Expose original start choices and New/Continue only with valid state; wire the actual completed gameplay.
  - **Done when:** Buttons start the correct run/checkpoint; there is no synthetic or stale Continue success.
  - **Reference:** `technical design 5.2,6.1`.
- [x] **T113 — Build pause, death and completion screens.** Provide Resume/Settings/Main menu and Retry/Main menu, plus the completed-run screen.
  - **Done when:** Every action disposes or resumes the intended run without page termination.
  - **Reference:** `game.bb:pause/Kill/ending UI; approved web changes`.
- [x] **T114 — Build the agreed settings panel.** Add mouse/touch/controller sensitivity, invert-Y, deadzone, gamma/brightness, audio levels and haptics toggle.
  - **Done when:** Settings apply consistently without changing source movement balance; defaults match the reference where applicable.
  - **Reference:** `technical design 5.2`.
- [x] **T115 — Translate all interface strings.** Cover loading, menus, settings, HUD, errors, prompts, endings and multiplayer placeholders; use SDK startup language.
  - **Done when:** Both catalogs have complete keys and no accidental source-language strings; fonts cover Cyrillic.
  - **Reference:** `technical design 7`.
- [x] **T116 — Select localized artwork and recordings.** Use the existing EN/RU alias manifest for original localized images/audio, including intro, radio and credits.
  - **Done when:** Only differing locale payloads switch; shared assets remain one copy and wrong-language tracks are never prefetched by default.
  - **Reference:** `docs/ASSET_DIFFERENCES.md; public/assets/manifest.json`.
- [x] **T117 — Replace hardcoded desktop control instructions.** Show keyboard, touch or gamepad hints according to active input mode while retaining narrative meaning.
  - **Done when:** No mobile screen tells the player to press an unavailable desktop key.
  - **Reference:** `technical design 7-8`.
- [x] **T118 — Complete menu focus and controller navigation.** Implement confirm/back, directional focus, repeat/deadzone rules and pointer/touch coexistence.
  - **Done when:** All menus and dialogs are operable without a mouse; focus survives scene changes and input switches.
  - **Reference:** `technical design 8`.
- [x] **T119 — Finish real loading/error states.** Group required assets by scene/locale/family and report actual load failure, unsupported compression and retry paths.
  - **Done when:** Ready is not reported for an unusable menu, and a failed asset does not become a fake success.
  - **Reference:** `technical design 3,5,11`.
- [x] **T120 — Finish in-game credits and web-only replacements.** Retain author/mod/localization credits and source sign/narrative intent; confirm the deliberate desktop removals throughout.
  - **Done when:** No executable updater, disk download UI, resolution dialog, Quit command or stale developer test UI remains.
  - **Reference:** `game.bb:launcher/Download/credits; technical design 1,5`.

**Block gate:** Every player-facing flow works in RU/EN with mouse, keyboard, touch and controller.

### Block 12 — Yandex platform, durable progress and engagement

Complete requested SDK functions through the separate bridge. The user explicitly revised monetization scope for Patch 012: banner/interstitial/rewarded advertising, permanent Disable Ads/private-room entitlements, rewarded section unlocks, free_multiplayer and public/private statistics are approved. No multiplayer backend is implemented.

- [x] **T121 — Move readiness/gameplay markers to real states.** Replace triangle-test Ready timing with interactive-menu readiness; mark active play, pause, resume, death and menus accurately.
  - **Done when:** SDK debug checks show one initialization/Ready and correct gameplay activity across all transitions.
  - **Reference:** `technical design 5-6`.
- [x] **T122 — Finish platform device/lifecycle integration.** Keep the supplied iPad-aware detection, SDK environment/language and independently owned pause reasons.
  - **Done when:** SDK-desktop iPads, overlay interruption and mobile background/resume pass; device type never forces active control mode.
  - **Reference:** `dgSDK_Core(5).jslib:IsMobilePlatform; technical design 6,8`.
- [x] **T123 — Initialize player access without blocking play.** Support guest/authorized players and explicit authorization only when needed for platform functions.
  - **Done when:** Unavailable authorization/cloud methods do not block a single-player start or pretend to save.
  - **Reference:** `technical design 6.1-6.3`.
- [x] **T124 — Define the versioned cloud-save schema.** Map source INI-style settings/area/sector state to versioned settings, profile, progress, completion, unlocks and supported entrance records.
  - **Done when:** Schema contains chapter, seed, generator version and hidden sector for reproducible entrance generation, with no GPU/audio handles; original entrance-choice semantics are documented.
  - **Reference:** `game.bb:GetINI*/PutINIValue/sector transitions; technical design 6.1`.
- [x] **T125 — Implement safe original-style checkpoints.** Restore native-style area/sector entrance choices with deterministic seed/generator version and explicit noncompetitive continuation metadata.
  - **Done when:** Reopen and continue start at the supported sector entrance; transient runtime/RNG/scare state is not falsely restored and arbitrary mid-scare saves remain unavailable.
  - **Reference:** `technical design 6.1; CreateMap/RestartGame`.
- [x] **T126 — Implement migrations and the save queue.** Add validated, idempotent migrations, serialized/debounced writes, retries and visible pending/failed state.
  - **Done when:** Old supported saves migrate once; newer schemas are not overwritten; completion does not rely on an unload write.
  - **Reference:** `technical design 6.1`.
- [x] **T127 — Test cloud conflicts and account transitions.** Apply the agreed merge policy for settings, compatible best progress and monotonic completion/unlock flags.
  - **Done when:** Cross-device, delayed writes, SDK failure and account-switch scenarios never fabricate confirmed durable progress.
  - **Reference:** `technical design 6.1`.
- [x] **T128 — Define legitimate leaderboard progression.** Use an explicit route progress ordinal and completion policy; exclude debug teleports, ending index 200 and chapter shortcuts.
  - **Done when:** Golden routes map to expected scores; in-memory Resume retains eligibility; explicit chapter/checkpoint starts remain excluded from full-run boards.
  - **Reference:** `technical design 6.2`.
- [x] **T129 — Integrate real leaderboards.** Supply exact console configuration for four boards, submit improved eligible scores and display entries/player rank through current SDK calls. Console creation is an external release step.
  - **Done when:** Authorized and unavailable/guest/error cases work honestly; there are no fake opponents or per-frame score writes.
  - **Reference:** `technical design 6.2`.
- [x] **T130 — Add the game-rating prompt.** Use platform eligibility and a calm user-facing milestone/menu action, with interruption ownership.
  - **Done when:** Ineligible, accepted, rejected and dismissed outcomes work without lost progress or repeated nagging.
  - **Reference:** `technical design 6.3`.
- [x] **T131 — Add the desktop-shortcut prompt.** Offer it only where platform capability allows and invoke it on user action.
  - **Done when:** Unsupported browsers hide the action; dismissal does not affect gameplay or saves.
  - **Reference:** `technical design 6.3`.
- [x] **T132 — Add developer-game links and required environment options.** Populate More games through SDK-returned supported destinations; add only environment/storage/time/other parameters required by actual flows.
  - **Done when:** Links work on the live platform domain; missing optional methods are handled; approved ads/purchases, flags, telemetry privacy and offline room flows are internally tested.
  - **Reference:** `technical design 6`.

**Internal implementation:** T121–T132 are checked against source/logic/DOM/SDK emulation. SDK/player/cloud/ads/purchases/flags/leaderboards/profile/carousel/fullscreen/TV events/statistics and locked section cards are implemented. See `docs/YANDEX_CONSOLE_SETUP.md` for the complete expanded scope and exact console IDs.

**External block gate — OPEN:** Configure four boards and two products in the real Yandex console, verify real draft persistence/transactions/lifecycle, then run Safari/Firefox/mobile/TV checks. Chromium launch in this turn was blocked by the execution sandbox socket policy; happy-dom/main-state emulation is not GPU or physical-browser approval. Private-room sales and multiplayer rewarded entry stay unavailable until usable servers exist.

### Block 13 — Mobile, browser and performance completion

Optimize only after the observable game is correct. Keep single-player releasable before networking.

- [x] **T133 — Finish phone/tablet touch layouts.** Provide left joystick, right look joystick/drag-look preset and sprint/interact/pause buttons with safe-area layouts.
  - **Done when:** Move/look/sprint/interact work simultaneously; orientation changes, browser gestures and canceled pointers do not stick controls.
  - **Reference:** `technical design 8`.
- [ ] **T134 — Complete real browser gamepad support.** Test standard controller mappings, deadzones, look scaling, menu controls and disconnect behavior on desktop/mobile.
  - **Done when:** Supported physical controllers can finish the game and every menu; disconnect clears input and applies the intended pause.
  - **Reference:** `technical design 8.3`.
- [x] **T135 — Finish automatic touch/gamepad switching.** Switch on deliberate fresh activity, not connection, idle noise or an old held axis; preserve the wake-touch behavior.
  - **Done when:** Mobile controller activity hides controls; touching the canvas/controls reveals them without an unintended action.
  - **Reference:** `technical design 8.2`.
- [x] **T136 — Add sparse haptics.** Map selected jumpscares/major impacts to supported phone/controller vibration, obeying setting, cooldown and cancellation rules.
  - **Done when:** Unsupported devices are a no-op; no continuous movement rumble, stacked pulses or delayed vibrations after pause.
  - **Reference:** `technical design 8.4`.
- [ ] **T137 — Bound CPU/GPU/audio resource memory.** Add reference-aware caches/eviction, shared rigs/meshes, bounded decoded effects and streaming media cleanup.
  - **Done when:** Repeated full run/retry/menu cycles stay within measured device budgets without unbounded allocation.
  - **Reference:** `technical design 11`.
- [ ] **T138 — Minimize staged downloads.** Fetch only the selected locale and compression family; stage later chapters, music and monsters before their real need.
  - **Done when:** Cold-start/complete-route byte reports contain no duplicate language-wide bundles or unused format downloads.
  - **Reference:** `technical design 3,11`.
- [x] **T139 — Optimize drawing without changing simulation.** Apply room/frustum/fog culling and render batching separately from event logic, RNG and audio activation.
  - **Done when:** Optimized and uncullled traces match for every forced event, including pits/elevators/finales.
  - **Reference:** `game.bb:UpdateFloors; technical design 11`.
- [ ] **T140 — Profile and meet frame budgets.** Measure CPU/GPU/frame pacing under actual scare-heavy runs; optimize bottlenecks while retaining the 60 FPS cap and 60 Hz rules.
  - **Done when:** Recorded target-device traces meet agreed budgets, or remaining limits are explicit; no slower monster or timer behavior masks frame drops.
  - **Reference:** `technical design 9,11,14`.
- [ ] **T141 — Verify mobile audio interruptions.** Test first gesture, screen lock/background, call/audio interruption, Bluetooth route changes, loops and long localized voice playback.
  - **Done when:** No permanently silent session, double music, early cut-off or large decoded soundtrack allocation remains.
  - **Reference:** `technical design 3.4,14`.
- [x] **T142 — Restore after WebGL context loss.** Replace the starter reload response with resource reconstruction from CPU state and correct pause ownership.
  - **Done when:** Forced context loss preserves the run and reconstructs textures/meshes/feedback without changing random/event state.
  - **Reference:** `technical design 4,11`.
- [ ] **T143 — Pass the desktop browser matrix.** Run complete routes on supported Chromium/Firefox/Safari across Windows/macOS/Linux as applicable.
  - **Done when:** Record browser/OS/GPU and actual results; the starter headless-Firefox GPU limitation is closed by a real rendering test.
  - **Reference:** `technical design 14`.
- [ ] **T144 — Pass the physical mobile/tablet matrix.** Run complete routes on iPhone/iPad Safari, Android Chromium/Firefox and supported iOS browser variants, with touch and compatible controllers.
  - **Done when:** Safe areas, orientation, memory, thermal/performance and resume are measured on actual devices; emulation alone is insufficient.
  - **Reference:** `technical design 14`.

**Block gate — OPEN:** Physical target-device runs must pass without altered gameplay timing or missing off-screen events. Patch 013 supplies internal input/render/context/audio transport checks and exact 18-route source regression, not physical certification. T134, T137–T138, T140–T141, T143–T144 remain open for real-controller completion, active audio/decode memory, staged downloads, GPU/device performance and interruption/browser acceptance. See `docs/PATCH_013.md` and `docs/DEVICE_ACCEPTANCE.md`. TV remote controls and TV IAP/developer-link exclusions are implemented as requested.

### Block 14 — Multiplayer room service — after single-player

Freeze the verified single-player behavior before adding the new WebSocket service.

- [ ] **T145 — Choose and measure the backend stack.** Compare a small verified room-simulation workload in Node.js/TypeScript and ASP.NET Core; choose using code sharing, timing and deployment results.
  - **Done when:** The selected backend and capacity assumptions are recorded; no old UDP bridge is required.
  - **Reference:** `technical design 12`.
- [ ] **T146 — Define room lifecycle and capacity rules.** Specify lobby/loading/playing/finishing/closed, public/open versus private/closed visibility, admission locks, owner rights and measured player cap.
  - **Done when:** Host departure, late joining, reconnection and cleanup have unambiguous expected outcomes.
  - **Reference:** `technical design 12.1; server.bb`.
- [ ] **T147 — Define protocol versions and room identity.** Specify bounded WSS messages, content compatibility, input sequences, room/session identity, authentication assumptions and structured errors.
  - **Done when:** Malformed/incompatible clients fail safely; unsigned identity fields cannot self-grant roles or ownership.
  - **Reference:** `technical design 12.2`.
- [ ] **T148 — Implement room creation and code allocation.** Create isolated authoritative room state, secure share codes, visibility and owner membership.
  - **Done when:** Two rooms cannot share game state; code collision, capacity and expired-room cases are covered.
  - **Reference:** `technical design 12.1`.
- [ ] **T149 — Implement code-based room joining.** Join public/private rooms by normalized code with explicit full/closed/started/incompatible responses.
  - **Done when:** A code never joins an unintended room; reconnect membership cannot be hijacked.
  - **Reference:** `technical design 12.1`.
- [ ] **T150 — Implement public room exploration.** List public rooms with actual capacity/count/joinability and compatible build data.
  - **Done when:** Private codes/names do not leak through listings; stale/full room entries fail clearly on join.
  - **Reference:** `technical design 12.1`.
- [ ] **T151 — Build create/join/explore client screens.** Connect the menu to real room operations and loading/error states in both languages and all input modes.
  - **Done when:** Navigation works end to end against the service; unavailable multiplayer does not block single-player.
  - **Reference:** `technical design 12.1`.
- [ ] **T152 — Implement SDK room-code copying.** Copy through Yandex Games clipboard on user action; await the result and keep a selectable code visible on failure.
  - **Done when:** Real draft tests cover success/rejection; there is no navigator.clipboard replacement or false success toast.
  - **Reference:** `technical design 12.1; separate SDK bridge`.
- [ ] **T153 — Implement lobby readiness and run start.** Authorize owner actions and transition all members onto an identical versioned room/run description.
  - **Done when:** Start/load/ready races, member departure and missing assets cannot start divergent worlds.
  - **Reference:** `technical design 12.1-12.2`.
- [ ] **T154 — Bring up the HTTPS/WSS room endpoint.** Configure the selected service at scp087-online.davilkusgames.com with TLS, actual platform origins and environment-separated configuration.
  - **Done when:** The real embedded client can open WSS; transport/service errors are localized and observable.
  - **Reference:** `technical design 12`.

**Block gate:** Players can create/join/explore real rooms through the new service with correct visibility and error behavior.

### Block 15 — Original multiplayer gameplay and network correctness

Port server.bb gameplay rules, replacing transport and authority—not the original roles/scares with a different co-op mode.

- [ ] **T155 — Port the original multiplayer world rules.** Reproduce multiplayer map loading/MapString and source disabling of single-player floor actions; do not automatically run the solo story in rooms.
  - **Done when:** Reference multiplayer rooms match geometry and active rules, including any MapString ambiguities resolved against the original.
  - **Reference:** `game.bb:2740-2750; server.bb:257-440`.
- [ ] **T156 — Run authoritative player simulation.** Use verified movement/collision rules on the server with role-specific overrides and bounded input frames.
  - **Done when:** Clients cannot choose authoritative transforms or bypass collision/stamina by changing local state.
  - **Reference:** `server.bb:movement/collision; technical design 12.2`.
- [ ] **T157 — Add local prediction and reconciliation.** Predict verified local movement, acknowledge input sequences and replay pending input after authoritative snapshots.
  - **Done when:** Latency does not double-apply movement; correction preserves stair/door collision and camera feel.
  - **Reference:** `technical design 12.2`.
- [ ] **T158 — Render and interpolate remote characters.** Share mental rig resources and reproduce original Class-D/monster appearance, animation, visibility and death poses.
  - **Done when:** Two devices see consistent roles/poses without double meshes or allocation per snapshot.
  - **Reference:** `server.bb:116,461,813; actor update branches`.
- [ ] **T159 — Port role assignment and permissions.** Reproduce Class D, Mental, Redmist and Eyekiller availability plus host/admin/monster rights on the authoritative server.
  - **Done when:** Every protected operation checks server permissions; the UI cannot grant itself a role.
  - **Reference:** `server.bb:8-11,569-835`.
- [ ] **T160 — Port monster flying/invisibility controls.** Implement original non-Class-D flight toggle, collision categories, hidden/revealed state and role movement overrides.
  - **Done when:** Original room traversal/visibility behavior matches for each role on all input families.
  - **Reference:** `server.bb:602-609,670-676; game.bb:multiplayer overrides`.
- [ ] **T161 — Port multiplayer ACT_FLASH scare.** Match appearance duration, movement restrictions, proximity/audio effects, charges and cooldown interaction.
  - **Done when:** A two-client reference test agrees for attacker and affected Class D.
  - **Reference:** `server.bb:UpdateServer scare branches`.
- [ ] **T162 — Port multiplayer ACT_WALK scare.** Match walking manifestation rules and effective range/cooldown behavior.
  - **Done when:** Attacker/observer tests match, with server rejection of invalid activation.
  - **Reference:** `server.bb:UpdateServer scare branches`.
- [ ] **T163 — Port multiplayer ACT_RUN scare.** Match running manifestation, stamina/speed differences and affected-player effects.
  - **Done when:** Chase/visibility/kill outcomes match under the same source conditions.
  - **Reference:** `server.bb:UpdateServer scare branches`.
- [ ] **T164 — Port multiplayer ACT_173 scare.** Match Redmist observation/movement and activation constraints.
  - **Done when:** Looking/occlusion routes agree on both clients under server authority.
  - **Reference:** `server.bb:UpdateServer scare branches`.
- [ ] **T165 — Port multiplayer ACT_FLASH_2 scare.** Match the second Redmist manifestation and its distinct ranges/timing.
  - **Done when:** This remains a distinct mode; single-player generation does not gain a FLASH_2 event.
  - **Reference:** `server.bb:UpdateServer scare branches`.
- [ ] **T166 — Port multiplayer ACT_BEHIND scare.** Match behind-player appearance and rejection while watched or too close.
  - **Done when:** All distance/view boundary fixtures agree for attacker and Class D.
  - **Reference:** `server.bb:629-666 and later scare branches`.
- [ ] **T167 — Port multiplayer ACT_BLUR scare.** Match Eyekiller manifestation and the receiving player feedback/audio.
  - **Done when:** Only the source-intended players get effects and terminal behavior.
  - **Reference:** `server.bb:UpdateServer scare branches`.
- [ ] **T168 — Port multiplayer ACT_DARKNESS scare.** Match darkness manifestation, movement limits, visibility and affected-player effects.
  - **Done when:** Timing, restoration and activation rejection match the reference.
  - **Reference:** `server.bb:UpdateServer scare branches`.
- [ ] **T169 — Complete shared scare/kill/respawn rules.** Port spook count, cooldown, distance rejection, victim effects, damage/death/respawn and remaining shared conditions.
  - **Done when:** Repeated scares and simultaneous victims cannot bypass server limits or leave stale effects.
  - **Reference:** `server.bb:569-680,1039-1335,1580 onward`.
- [ ] **T170 — Port multiplayer chat and original host controls.** Implement bounded localized chat/status messages and the source-supported moderation/role controls; replace only desktop Quit with Leave room.
  - **Done when:** Permissions, text limits and focus work with keyboard/touch/controller, and chat does not move the player.
  - **Reference:** `server.bb:chat/rights branches; game.bb:1304-1848`.
- [ ] **T171 — Implement reconnect and owner departure.** Restore membership and authoritative state within a defined grace period; apply explicit room ownership/lifetime policy.
  - **Done when:** Tab suspension, dropped sockets, reconnect/leave races and host loss have consistent results.
  - **Reference:** `technical design 12.1-12.2`.
- [ ] **T172 — Reduce snapshots with correct relevance.** Send/interpolate required nearby/visible/audible state while preserving all server-side simulation.
  - **Done when:** Bandwidth improves without vanishing relevant players, omitted scares or altered RNG.
  - **Reference:** `technical design 12.2`.
- [ ] **T173 — Enforce transport and simulation limits.** Validate message sizes/rates, roles, action timing, movement bounds and versioning; keepalive/timeouts clean up stale sessions.
  - **Done when:** Malformed/spam clients cannot control another room or unboundedly consume resources.
  - **Reference:** `technical design 12.2`.
- [ ] **T174 — Pass multiplayer network and room-load tests.** Test latency/jitter/loss, concurrent rooms, reconnect storms and measured target capacity; TCP behavior is included.
  - **Done when:** Document server/client frame, memory and bandwidth budgets; private rooms stay private and single-player remains independent.
  - **Reference:** `technical design 12,14`.
- [ ] **T175 — Approve multiplayer parity on real devices.** Compare original multiplayer scenarios and complete mixed desktop/mobile/controller rooms in RU/EN.
  - **Done when:** All roles and eight scare modes pass both attacker/victim perspectives; no client can forge authoritative results.
  - **Reference:** `server.bb full source; multiplayer tasks above`.

**Block gate:** A real multi-device session reproduces original multiplayer roles and scare rules with authoritative state.

### Block 16 — Final publication and regression

Multiplayer is the final feature block; only release verification and packaging follow it.

- [ ] **T176 — Freeze content and protocol versions.** Lock asset/generator/save/protocol compatibility and document upgrade/reconnect behavior.
  - **Done when:** Old or mismatched clients are rejected or migrated deliberately; saved data is not silently reset.
  - **Reference:** `technical design 12-15`.
- [ ] **T177 — Close all fidelity exceptions.** Review the reference discrepancy ledger and approved web additions; fix remaining unapproved gameplay differences.
  - **Done when:** There is no unreviewed change to timing, probabilities, puzzle logic, movement or monster behavior.
  - **Reference:** `all source references and parity records`.
- [ ] **T178 — Run the final original-content regression.** Repeat generation fixtures, every reachable event branch, full solo route, death/retry, chapter starts and multiplayer scenarios.
  - **Done when:** All task acceptance records point to the final candidate build/content version.
  - **Reference:** `all preceding gameplay blocks`.
- [ ] **T179 — Run the final Yandex console-draft regression.** Verify SDK readiness/gameplay state, device/language, cloud saves, scores, prompts, developer links and clipboard on the real embed.
  - **Done when:** No test stubs/local mode, ad calls, fake saves/rankings or unlocalized errors remain.
  - **Reference:** `technical design 6,14`.
- [ ] **T180 — Verify release loading and host configuration.** Check HTTPS/WSS, cache/versioning, MIME types, compressed asset families, production errors and deployment observability.
  - **Done when:** Cold/returning clients load the intended build and service configuration on supported browsers.
  - **Reference:** `technical design 11-12,14`.
- [ ] **T181 — Finalize credits and distribution notices.** Preserve original game/mod/RU and tool credits; resolve outstanding asset/license provenance before public redistribution.
  - **Done when:** Release notices identify actual authors and permitted source/content use.
  - **Reference:** `reference/; tools/vendor/THIRD_PARTY.md; technical design 17`.
- [ ] **T182 — Build and inspect publication packages.** Produce the platform upload with index.html at root, separately package the backend, and retain source/configuration instructions.
  - **Done when:** Clean-install production smoke tests pass; build contains no source archives, dev tools, credentials or test fixtures.
  - **Reference:** `technical design 16; starter README`.
- [ ] **T183 — Release and verify the published build.** Publish only the reviewed candidate, then check real-game boot, scores/saves, room discovery and an end-to-end session.
  - **Done when:** Record the live version and rollback procedure; all completion gates remain satisfied after publication.
  - **Reference:** `technical design 13-14`.

**Block gate:** One reviewable release candidate passes all gameplay, platform and room-service gates.

## Event-ID coverage — all 53 named constants

IDs are source identifiers, not a count of 53 independently reachable single-player scenes. A case with two source line numbers has multiple branches to preserve. Generation also selects RUN_2/RUN_3/RUN_4 via arithmetic and ILLUSIONS_2 via arithmetic. Some markers only select geometry or support another sequence. A code constant alone does not authorize making a new encounter.

| ID | Constant | Task owner(s) | Source coverage / reachability |
| ---: | --- | --- | --- |
| 1 | `ACT_STEPS` | T054 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 4539. |
| 2 | `ACT_LIGHTS` | T057 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 3094, 4530. |
| 3 | `ACT_FLASH` | T058, T161 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 4466. Also referenced in server.bb; distinguish scare modes from room/map-only references. |
| 4 | `ACT_WALK` | T162 | Used by multiplayer; no standalone single-player event handler/assignment found. Do not add to solo generation. Also referenced in server.bb; distinguish scare modes from room/map-only references. |
| 6 | `ACT_KALLE` | T110 | Declared legacy ID; no single-player handler or generator assignment found. Document as inactive; do not invent behavior. |
| 7 | `ACT_BREATH` | T055 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 4552. |
| 8 | `ACT_PROCEED` | T049 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 4396. |
| 9 | `ACT_TRAP` | T090 | Legacy solo handler exists, but normal CreateMap assignment was not found. Verify reference reachability; do not introduce a generation probability. Handler case starts: 3501, 4967. |
| 11 | `ACT_173` | T063, T164 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 3343, 4601. Also referenced in server.bb; distinguish scare modes from room/map-only references. |
| 12 | `ACT_CELL` | T073 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 4734. |
| 13 | `ACT_LOCK` | T053 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 4813. |
| 15 | `ACT_RADIO2` | T050 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 4405. |
| 16 | `ACT_RADIO3` | T051 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 4412. |
| 17 | `ACT_RADIO4` | T052 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 4419. |
| 18 | `ACT_TRICK1` | T075 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 4878. |
| 19 | `ACT_TRICK2` | T076 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 4902. |
| 20 | `ACT_ROAR` | T077 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 4987. |
| 21 | `ACT_DARKNESS` | T091, T168 | Legacy solo handler exists, but normal CreateMap assignment was not found. Verify reference reachability; do not introduce a generation probability. Handler case starts: 5111. Also referenced in server.bb; distinguish scare modes from room/map-only references. |
| 22 | `ACT_WAIT` | T065 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 3519, 5003. Also referenced in server.bb; distinguish scare modes from room/map-only references. |
| 23 | `ACT_BEHIND` | T066, T166 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 5030. Also referenced in server.bb; distinguish scare modes from room/map-only references. |
| 24 | `ACT_CHARGE173` | T067 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 5061. |
| 25 | `ACT_ENDING` | T097, T098, T099 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 3824. |
| 26 | `ACT_LIGHT` | T056 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 3119. |
| 27 | `ACT_ELEVATOR` | T087 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 5230. |
| 28 | `ACT_BLUR` | T086, T167 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 5154. Also referenced in server.bb; distinguish scare modes from room/map-only references. |
| 29 | `ACT_BROKENROOM` | T083 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 3436, 5172. |
| 30 | `ACT_173_2` | T064 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 3390, 4612. Also referenced in server.bb; distinguish scare modes from room/map-only references. |
| 31 | `ACT_BIGSTAIRSROOM` | T084 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 3451. Also referenced in server.bb; distinguish scare modes from room/map-only references. |
| 32 | `ACT_MAZE` | T085 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 5193. Also referenced in server.bb; distinguish scare modes from room/map-only references. |
| 33 | `ACT_NOTHING` | T105 | Intentional empty-room/marker semantics; no standalone timed event handler. |
| 34 | `ACT_RUN` | T059, T163 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 3131, 4565. Also referenced in server.bb; distinguish scare modes from room/map-only references. |
| 35 | `ACT_RUN_2` | T060 | Generated indirectly by source arithmetic; preserve range bounds and shared RNG calls. Handler case starts: 3231, 4583. Also referenced in server.bb; distinguish scare modes from room/map-only references. |
| 36 | `ACT_RUN_3` | T061 | Generated indirectly by source arithmetic; preserve range bounds and shared RNG calls. Handler case starts: 3287, 4592. Also referenced in server.bb; distinguish scare modes from room/map-only references. |
| 37 | `ACT_RUN_4` | T062 | Generated indirectly by source arithmetic; preserve range bounds and shared RNG calls. Handler case starts: 3180, 4574. |
| 38 | `ACT_ILLUSIONS` | T093 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 3674. |
| 39 | `ACT_ILLUSIONS_2` | T094 | Generated indirectly by source arithmetic; preserve range bounds and shared RNG calls. Handler case starts: 3749. |
| 40 | `ACT_HALLWAYTRAP` | T095 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 5302. |
| 41 | `ACT_TRICK3` | T096 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 4926. |
| 42 | `ACT_ENDING_2` | T100, T101, T103, T104 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 4082. |
| 43 | `ACT_TRANSITION` | T069 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 3590. |
| 44 | `ACT_ATTENTION` | T070 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 3002. |
| 45 | `ACT_ELEVATOR_START` | T088 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 2906. |
| 46 | `ACT_ELEVATOR_END` | T089 | Fixed assignment at 126 and end-room selection; no standalone case in UpdateFloors. Verify alongside elevator start. |
| 47 | `ACT_FLASH_2` | T165 | Used by multiplayer; no standalone single-player event handler/assignment found. Do not add to solo generation. Also referenced in server.bb; distinguish scare modes from room/map-only references. |
| 48 | `ACT_CELL_2` | T074 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 4777. |
| 49 | `ACT_CORNER_TRAP` | T072 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 5081. |
| 50 | `ACT_MENTAL_TRAP` | T071 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 3046. |
| 51 | `ACT_TURNAROUND` | T079 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 4496. |
| 52 | `ACT_UNKNOWN` | T078 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 4508. |
| 53 | `ACT_SPIDER` | T080 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 4426. |
| 54 | `ACT_SUDDEN_ATTACK` | T068 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 3564. |
| 55 | `ACT_GORIGHT` | T082 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 4673. |
| 56 | `ACT_RANDOM_SOUND` | T081 | Generated solo event; inspect associated conditions and all handler branches. Handler case starts: 4438. |

## Source and milestone notes

- Reference paths are relative to the previously audited originals: `originals/shared/Source code/game.bb`, `server.bb`, `dreamfilter.bb`, `bumpmapping.bb`. Line numbers refer to those original files, not converted model files. A “case start” is a navigation anchor, not a statement that the event occupies one line.
- `bumpmapping.bb` is included by the original, but the prior source audit found no InitBump call in the main/server source. Do not add a new bump-mapping feature merely because the helper exists; renderer parity/reference evidence decides whether any reachable usage is missing.
- Fixed event indices: transition 50; elevator start 92; elevator end 126; first-area finale 127; second-area finale 163; final scene room instance 200. They are not interchangeable with the sign text or leaderboard score.
- The first-area finale transitions to area two. The second-area finale proceeds into the final scene/credits. These are sequential parts of the original route, not a new selection between two alternative endings.
- Single-player source generation clears floor-action arrays in multiplayer mode. Multiplayer parity therefore means recreating the original multiplayer role/scare experience, not automatically synchronizing all solo story events into a new campaign mode.
- The backend choice remains open until its milestone. Original 32-slot arrays are evidence of legacy capacity, not a tested web player-cap promise. Measure the selected cap.
- Leaderboards use legitimate route progress, excluding developer testing, chapter shortcuts and scene-index jumps. This client-side integration does not by itself establish tamper-proof solo scoring.
- Save migration means mapping original settings/progression semantics to SDK storage. Browsers cannot automatically read a user's old desktop INI file; a file-import feature is not included in this scope. Arbitrary mid-event saves are also not promised.
- Main menu/cloud/platform work begins after the gameplay parity blocks because the latest instruction explicitly prioritizes gameplay. Minimal development entry controls are allowed earlier solely to exercise the next task.

## Project completion checklist

- [ ] All 183 task acceptance checks and 16 block gates are closed against the final candidate.
- [ ] All 53 ACT identifiers are accounted for, including inactive/marker/multiplayer distinctions; all reachable solo and multiplayer behavior is tested.
- [ ] Movement, collision, random-call order, generation, cues, scares, finales and resets match the chosen original reference.
- [ ] The full game can be completed in RU and EN using desktop controls, touch and supported gamepads.
- [ ] Real-device/browser results cover Windows/macOS/Linux/Android/iOS/iPadOS and Firefox/Safari/Chromium as applicable.
- [ ] Real Yandex integration covers initialization, Ready/Gameplay lifecycle, language/device classification, cloud saves, leaderboards, rating, shortcut, developer links and room-code clipboard.
- [ ] Native PNG/BC/ETC/MP3 delivery retains deduplication and bounded loading/memory; no runtime WASM/KTX/transcoder was added.
- [ ] Live HTTPS/WSS rooms support Create, Join by code and Explore with correct visibility, permissions and original multiplayer gameplay.
- [ ] No unapproved gameplay changes, added mechanics, desktop Exit/resolution launcher or unapproved advertising calls remain.
- [ ] Credits/notices, version compatibility, release package and post-publication smoke checks are complete.

**Single-player candidate: Patch 013.** Finish the open Block 13 acceptance/performance items before claiming universal/device-ready completion or starting networking. Internal implemented rows are checked; actual physical/browser/native approval and the long-track Web Audio memory gate remain explicit. T012/T109 remain open.
