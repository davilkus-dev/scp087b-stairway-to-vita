# Audit 2026-12-26: state note

All agents were stopped at 15:21 UTC on the maintainer's order (the account's 5-hour limit). `results.json` holds every finished agent's
full answer (`read:` = auditor, `refute-*:` = skeptic). **No finding here has been through both skeptics yet**: they are reports, not verdicts.

Finished: read:E06, read:R01, read:R02, read:R03, read:R04, read:R05, read:R06, read:R07, read:R08, read:R11, read:R12, read:R17, read:R19, read:R20, read:R21, read:R22, read:R23, read:R24, read:R25, read:T02, read:T03, read:T07, read:T08

Started, not finished (nothing kept but scratch files): a14a0c9f113c1333b, a17af1158fd70db53, a21a8bb55c9f2f1df, a21fcaa53bc10e0dd, a222c05d664a437a1, a2d199a6393d1e904, a309e287e8a26ff5d, a3829b86b88a15ee6, a3cffe2718e030be2, a3e41fa1e3f0538dd, a420a497c08ac64d7, a4615205aa0633bf6, a55a1209049bbbfcb, a605fd2c44cafd20d, a67721d1a7d59f40d, a6e23c7cf58e0a9a9, a7863fd291628558c, a7a883aca5482df71, a824b2d2708676245, a848717a8692e6dfe, a88cd32610060e23f, a89093c029b8a1870, a8992995547313d1b, a8d5cec21bf182021, a8ea5c3a84546cc3f, a9099fbed27a40dca, a94df317d60fd3cec, a9caa97a8a5f7edff, aa6f8ed797da49e7b, aaf55d11eae7cb7f9, ab31e4d8efafd8c8f, abb35d680529903b7, ac2dd32a048a2ab00, ac530a53ae6a42891, accaeff70de0e0480, ace6d9af47dc7b6dd, adc8c66f087fada4f, ae17f4e75edfe0653, ae33db752bf7d2924, af7a4245e74fb01bf, find:O1, find:O2, find:O3, find:O4, find:O5, find:O6, find:O7, find:O8, read:E01, read:E02, read:E03, read:E04, read:E05, read:E07, read:E08, read:E09, read:P01, read:P02, read:P03, read:P04, read:P05, read:P06, read:P07, read:P08, read:R09, read:R10, read:R13, read:R14, read:R15, read:R16, read:R18, read:R26, read:R27, read:R28, read:R29, read:R30, read:R31, read:R32, read:T01, read:T04, read:T05, read:T06, read:T09, read:T10, read:T11, read:T12, refute-effect:R08, refute-source:R08, run:X1, run:X2, run:X3, run:X4, run:X5, run:X6, run:X7, run:X8

Never started: every other item of the workflow arguments (T13, T14, E10-E12, P09-P12, X9, G1, G2 and all judges).

Workflow run ids (resumable only inside the same container): wf_97bae992-e4e (R01-R16), wf_5f980dbf-6fb (R17-R32), wf_034ee00d-441 (T01-T14),
wf_7e1236c2-d2b (E01-E12), wf_f265a67e-484 (P01-P12), wf_1eee19fe-128 (running tests X1-X9, G1, G2), wf_1ce89475-e4a (optimisation O1-O8).

`wip/X2.patch` to `X8.patch`: unfinished test code of the running agents, not reviewed, not run by the maintainer of this branch; apply with `git apply`.

## Next step

**Stopped on the maintainer's order (about 15:24 UTC); start nothing until the maintainer says resume.** No task or agent is running. Then, in smaller waves: the unfinished and never started items, two skeptics
for every finding, the running tests, the optimisation search. Work of the orchestrator alone, checked against both sources:
- Done: R02-1, R02-2, R03-1, R04-1, R04-2, R04-3, R21-1, T02-2 (one fix, D-198 item 1); the balance simulator builds again (`PrepareMesh` / `UploadMesh`).
- Read and agreed, **next to build**: R06-1 = R07-1, `UpdateBlur(0.95)` of 1115 and 3126. Design: `Scene` remembers the power in force at RenderWorld
  (a latch called in `Run::Impl::AfterKill` before `BlurByState`, when the tick renders), the snapshot carries it, and the renderer draws the
  history with it instead of the power of the frame before. Do not take "the power before the last UpdateBlur" as a shortcut: `BlurByState` can call it
  twice in one tick (1288, then 1290). Keep: nothing drawn after a drop (D-186), the held pause and its tail (D-171), a snapshot drawn
  twice, the 30 fps rhythm (a tick that does not render must not leave its 0.95 behind). Every other RenderWorld (pause, death, credits,
  white-out) needs the latch too, or the old rule. Tests: `test_blur_history.py`, `test_pause_blur.py` (both pin renderer lines).
- To log with the numbers OB-046 on: R25-1 = T03-1 (loudstepsound not Global), R06-2 (sprint + right), R03-2 (fog colour after a death in the white-out).

## Findings so far (reports of the auditors)

- E06-1 (docs_only, visible: no): Port and D-140 say Blitz makes no animator for spider.x; it does
- E06-2 (docs_only, visible: no): CopyEntity of an animated model keeps the time; Blitz resets it to 0
- E06-3 (docs_only, visible: no): ORIGINAL_BUGS note on uninitialised bone slots is wrong for mental.b3d
- R02-1 (port_mistake, visible: rare): A later run in the same launch keeps the last run's camera fog colour and camera range
- R02-2 (port_mistake, visible: rare): The broken room's radio (and the spider) of an earlier run stay in the world of the next run
- R03-1 (port_mistake, visible: rare): A new run keeps the camera fog colour and CameraRange that an ending of an earlier run left
- R03-2 (original_bug, visible: rare): RestartGame does not put the fog colour and camera range back after a death in the first ending's white-out
- R04-1 (port_mistake, visible: yes): SoundEmitter keeps the last run's position, so the floor 7 roar has the wrong loudness from the second run on
- R04-2 (port_mistake, visible: rare): CameraRange and CameraFogColor from the endings carry over into the next run
- R04-3 (port_mistake, visible: no): The spider and the radio mesh of a run are not freed when the run ends
- R05-1 (port_mistake, visible: rare): The pause loop (and the death screen's loop) leaves out the wait of Flip: 50 passes a second instead of about 30
- R06-1 (port_mistake, visible: yes): The match going out has lost its heavy smear: UpdateBlur(0.95) of line 1115 never reaches a drawn frame
- R06-2 (original_bug, visible: yes): Sprint does not work while also strafing right (missing brackets in line 1042), not logged as an original bug
- R07-1 (port_mistake, visible: yes): UpdateBlur(0.95) of the match flicker and of ACT_LIGHT never reaches the picture
- R08-1 (docs_only, visible: no): Source map rows for RectBox, the INI functions and the MP ranges are not accurate
- R11-1 (docs_only, visible: no): Wrong game.bb line numbers in comments about the door and label textures and four other generation lines
- R12-1 (docs_only, visible: no): RuleOf's line references are shifted by one event for UNKNOWN, BROKENROOM and GORIGHT
- R21-1 (port_mistake, visible: rare): The camera range and fog colour set by the ending carry over into the next run started from the menu
- R25-1 (original_bug, visible: yes): ACT_STEPS is silent in the original (loudstepsound is not Global), but the port plays the footsteps, and nothing documents it
- T02-1 (decision_mismatch, visible: rare): ACT_LOCK: the OB-014 repair emits four sounds at SoundEmitter, which normally still stands at the world origin there
- T02-2 (port_mistake, visible: rare): A second run in one launch starts with SoundEmitter where the last run left it
- T03-1 (original_bug, visible: yes): The footstep sound loudstep.ogg plays in ACT_STEPS and ACT_LOCK, but the original is silent there
- T08-1 (decision_mismatch, visible: rare): GORIGHT: the rebalanced speed also slows the pair of the "wait at the left" branch, which the decision's table does not list
- T08-2 (docs_only, visible: no): D-195 item 6 does not list the extra random draws of the longer TRANSITION head start
