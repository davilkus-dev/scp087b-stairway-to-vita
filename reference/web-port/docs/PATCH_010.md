# Patch 010 — Block 10: single-player source audit and start flow

Merge `scp087-web/` over the complete project after Patch 009. This archive contains changed/new files only; prepared media and dependencies are unchanged.

```sh
cd scp087-web
npm test
npm run build
npm run dev
```

The original ready screen and intro now precede gameplay. The small start panel exposes First area / Upper sector, First area / Lower sector and Second area, plus the original Skip intro setting. Confirm with Start, Space/Enter, a canvas tap/click or controller A/right trigger. Movement keys alone do not start a run. Full menus/settings/cloud persistence remain Blocks 11–12.

## Acceptance status

| Task | Result |
| --- | --- |
| T106 — intro/start | Source implementation, independent timing checks and real EN/RU MP3 playback checks. Both voice-completion gates suspend gameplay/RNG; every image is displayed even after a slow frame. |
| T107 — original starts | All three choices remain available without invented unlocks. Normal generation/spawn/startup RNG matches the existing original-source fixtures. Lower/second starts and explicit development seeds remain ineligible for a full-run record. The hidden sector preference survives selecting Second area and Retry. Choice/area state is serializable; durable SDK acknowledgement is later work. |
| T108 — pause/interruption | Source scare/death/nested-loop restrictions, denial timer and Delay-20 blink; independent user/hidden/platform/focus/pointer-lock/context owners. Mandatory suspension still works when manual pause is forbidden. |
| T109 — continuous original comparison | **Partially verified, still open.** Eighteen normally generated scheduler routes reach actual credits, across three seeds × three starts × two locales. These are waypoint/LOS emulation, not continuous collision/input playthroughs or an executable comparison. |
| T110 — 53-ID source ledger | All 53 constants and all 58 single-player case bodies have explicit runtime/marker/inactive/deferred classifications and source-test ownership. No generated solo handler remains a placeholder. Native/executable differences remain unapproved. |

T106–T108 and T110 are checked. **T109 and T012 remain unchecked**, so Block 10's final parity gate is not declared closed. The supplied `SCP 087-B_v4.1.exe` is an Intel i386 PE32 Windows GUI executable; neither `wine` nor `wine64` is installed in this Linux environment. This patch does not claim it ran the original executable or that source emulation proves 1:1 visual/audio/navigation parity.

## Source behavior and fixes

- `game.bb:747–798`: the ready screen retains the source's 30 ms confirmation-loop delay. For an upper-sector start with Skip intro off, black lasts 1500 ms; images **5→4→3→2→1** each hold at least 70 ms; intro1 completes under 30 ms polling; images **1→2→3→4→5** each hold at least 80 ms; black lasts 200 ms; intro2 completes under 30 ms polling. Lower/second starts and the configured skip omit the cinematic, while retaining ready confirmation. Nominal times exclude frame/OS/media overhead. Web asset preparation replaces the native loading-stage Delay 50.
- Prepared PNGs are used unchanged. Intro images fill the viewport like the source's 1920×1080 scaling. The unscaled ready image restores its original 640×480 aspect despite the power-of-two prepared texture dimensions. RU/EN image and audio aliases remain separate where their source bytes differ.
- No automatic mid-intro skip was invented. Esc does not enter the native pause screen inside intro/ending nested loops. A failed intro stream exposes an error instead of silently passing its completion gate. Mandatory background/platform suspension freezes both the scheduling clock and media position.
- A slow presentation frame previously could catch up through unseen intro images. Each source DrawImage/Flip now owns its following Delay, so delayed frames lengthen the sequence instead of dropping images. New tests exercise large frame gaps.
- `game.bb:1122–1211`: **UpdateEnemies belongs outside the player movement gate.** It now runs while death, exhaustion/crouch, CanMove, chat or AFK prevents walking. Their player controls remain blocked. This corrects a parity defect inherited from earlier blocks; regression tests assert ordering before gravity/ambient/events.
- A fresh launch has a complete reset independent of the deliberately partial native RestartGame reset. Returning from a finale cannot carry ending camera mode, stamina 150, a zero speed limit, white fog, a long camera range or disabled animation into a new run. Existing settings and the shared RNG/hook identities are retained. Fresh generation uses AmbientTimer → CreateMap/CreateGlimpses → MatchTimer in original order. Death Retry continues to retain the source's distinct stamina/overload/pitch/timer state.
- `game.bb:963–987`: manual pause is allowed only with KillTimer 0, outside nested loops, and when the current timer is at most 1 or GameStarted is false. An active scare denies it and displays the source message for 150 gameplay ticks. The paused blink retains its separate 20 ms clock, with the >200/<100 turning bounds; the paused scene uses feedback 0.97 and BlurTimer 250.
- User pause, hidden page, SDK interruption, focus loss, pointer-lock loss and context loss have independent owners. A resume from one owner cannot resume another. Input, queued pause presses, smoothing and catch-up clocks reset at interruption boundaries. A pointer-lock interruption is acknowledged with a canvas click/tap. Death and completion overlays release mouse capture themselves so their buttons receive clicks. A controller action held before death does not become an automatic Retry press. Mandatory lifecycle pauses during a scare are an explicit browser/platform adaptation.

## Coverage and evidence

`reports/singleplayer-source-coverage.json` records source/server SHA256, all 53 ID classifications, source case lines, registered passes, frozen handler evidence, observed assignments across 512 ordinary seeds, side-system ownership and unresolved acceptance work. The ledger is regenerated and checked by `tests/coverage-ledger.mjs` / Block 10 tests.

| Special identity | Source classification |
| --- | --- |
| KALLE | Unused constant; no case or assignment. Deliberately inactive. |
| WALK / FLASH_2 | No reachable solo handlers. Multiplayer scare work remains T162/T165; geometry references are not solo generation. |
| TRAP / DARKNESS | Their legacy solo bodies are ported and testable, but normal generation does not assign them. Multiplayer darkness remains T168. |
| NOTHING | Empty/paired finale marker. No timed handler. |
| ELEVATOR_END | Fixed landing marker at 126, verified with the source elevator sequence. No timed handler. |

All 58 UpdateFloors cases are bound to the supplied Basic bodies (LIGHT also retains its Block 4 implementation tests). This is a source coverage ledger, not a claim that an instrumented native executable achieved 100% branch coverage. Unused DrawFloorMarkers, CheckHit, Download and bump helpers are not introduced as new features.

`tests/reference/block10_reference.cpp` independently transcribes nominal intro timing, 150 lighting-ramp updates and 500 pause-blink records. Five additional frozen Basic spans bind intro/start/pause and enemy ordering to the supplied revision. **382 logic tests pass.** All previous blocks' generation, numeric, movement, collision, animation, event, death/retry and finale C++/logic evidence is rerun.

`reports/block10-routes.json` contains **18 continuous scheduler routes**: seeds 42, 1337 and 2026; Upper, Lower and Second starts; EN/RU. Each uses one normal generated world and shared RNG through its applicable LOCK, transition, big stairs, full elevator, first finale/platform cycle, second area, two-button puzzle, escape, scene 200 and actual credits completion. There are no forced ACTs or direct event-timer writes. Every emitted sound resolves through the selected locale; EN/RU runs agree on generation, timers, milestones, RNG and cue-path traces. Development replay completion remains ineligible.

Those route fixtures supply positions and visibility results. They do not establish collision-safe paths through every generated room, executable audio pacing, practical puzzle accessibility or a normal user's full-run completion. Earlier physical-logic and browser geometry checks complement them but do not erase that limit.

## Remaining acceptance for T109

1. Run the original Windows build and this patch side by side, recording the seed/input/tick traces where feasible and documenting any EXE/source discrepancy.
2. Complete normal collision/input routes for multiple seeds from Upper through both finales and credits in EN/RU; repeat Lower/Second chapter starts and checkpoint retries. Do not substitute forced-event, teleport, timer or waypoint diagnostics.
3. Compare navigation, monster contacts/observation, sound onset/completion, music ownership, lighting/camera state and puzzle accessibility at each milestone. Resolve differences before closing T109/T012 and the later final fidelity gates.

Physical Firefox/Safari/iOS/iPadOS/Android/controller testing remains Block 13/final acceptance. SDK cloud saves/leaderboards and full menus remain their existing later tasks. No multiplayer implementation is included.

The strict TypeScript/Vite production build and all **382 logic tests** pass. Chromium software-GPU suites for Blocks 2–9 also pass after these changes, including both finales and return to menu. The Block 4 fixed-pose GPU fixture now explicitly disables animation while assigning its five sample poses: CanMove no longer freezes enemy animation. Its distinct-pose, geometry and interaction assertions remain in place. Earlier isolated replays explicitly select Skip intro; the Block 10 playback test runs both actual intro recordings to their ends. `block10-starts-chromium.json` adds final-build checks for hidden-sector persistence, pointer-lock interruption and a held controller action across death/Retry.
