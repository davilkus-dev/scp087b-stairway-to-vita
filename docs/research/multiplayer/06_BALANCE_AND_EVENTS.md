# Balance numbers and repaired bugs in multiplayer

Lane 6 of the multiplayer research, 2026-12-26. Read from the sources only. Nothing was run on a PC, a Vita or a network.
Line numbers: `game.bb` and `server.bb` of v4.1 (decoded, same numbering). Our files: `src/game/`, events in
`src/game/events/`.

## 1. Result

1. **No balance number reaches a multiplayer session.** The original runs `UpdateEnemies`, `UpdateFloors` and
   `UpdateGlimpses` only in solo (game.bb:1209-1211, 1264-1267). Every one of the 37 numbers sits inside `UpdateFloors`.
2. The original also clears all events: host game.bb:2736-2740, client server.bb:394-397. Glimpses are made only in solo
   (game.bb:718-719). The multiplayer monsters are **players**, with their own numbers in server.bb (section 5).
3. So the Classic balance setting has no effect on a session, and nothing about it needs to be negotiated.
4. **Condition:** our main loop has no `PlayState` test yet. Our netcode must skip the solo steps itself (section 6).
   If it ran them, our player would meet monsters that nobody else has.
5. Of the repairs, only three touch a session's rules or map: **OB-044** (map), **OB-008** and **OB-009** (angles).
   **OB-012** touches the host's own kill test, almost without effect. The rest is solo only or presentation.
6. **OB-008 can hang an original server.** Our client can avoid causing it by the angle it sends (section 4).

## 2. Who computes what in the original

| Thing | Computed by | Lines |
|---|---|---|
| Map | Host only; sent as `MapString`; the client builds the rooms from it | game.bb:715-716; server.bb:174, 318-392, 840 |
| Events, their monsters, glimpses | Nobody in multiplayer | game.bb:1209, 1264, 2736-2740; server.bb:394-397 |
| Position of a client's player | Host, from the sent key bits and yaw; the client predicts | server.bb:998-1263; game.bb:1124-1218 |
| Correction of the prediction | Client, when x or z is off by 0.3 or more | server.bb:1566-1572, 2176-2177 |
| Kill by a client monster | Host | server.bb:1064-1106 |
| Kill by the host's own monster | Host | server.bb:1904-1929 (`i=1 To 31`) |
| Fall death of a client | Host; the client's own test is only a prediction | server.bb:1240-1259, 1530-1536; game.bb:1237-1242 |
| Fall death of the host | Host | game.bb:1237-1242 |
| Respawn | Host (clients: server.bb:1343-1367; itself: game.bb:5452-5478) | |
| "Am I seen" (173, BEHIND may move) | The machine of the monster player, for itself | server.bb:1840-1890 |
| Scare timers and counts | Host for clients; each machine also counts its own | server.bb:1115-1190, 1373-1376, 1901-1902 |
| Lights, fog, blur, sounds of scares | Every machine for itself | server.bb:1271-1334, 1586-1654, 1809-1838 |
| Floor sign texts, match flicker, ambient sounds | Every machine, own random numbers | game.bb:2061-2096, 1113-1119, 1227-1231 |

The last row means two players can read different odd signs on one floor. That is the original's behaviour.

## 3. The 37 balance numbers (D-195)

**A** = original server, our client. **B** = our host, original client. "yes" = safe with the rebalanced value.
The reason is the same for every row: the code that reads the number does not run in multiplayer
(game.bb:1264-1267), and its event does not exist there (game.bb:2736-2740, server.bb:394-397).

"If run" says what the number would change **if we ever ran events in a mode of our own** (section 7):
K = who gets caught or dies; G = also moves world geometry; 2 = second area, never built in multiplayer
(game.bb:2697); T = floor 127, unreachable, players at floor 100 or deeper go back to the start (server.bb:2021-2029).

| # | Number | Classic | New | Original (game.bb) | Our code | A safe | B safe | If run |
|---|---|---|---|---|---|---|---|---|
| 1 | `rushDistance173` ACT_173 rush distance | 2.3 | 1.9 | 3361 | act_173.h:46 | yes | yes | K |
| 2 | `lightsFarEnd` ACT_LIGHTS spawns at the far end | 0.0 | 3.6 | 3106 (rule is new) | act_lights.h:41 | yes | yes | K |
| 3 | `runFarEnd` ACT_RUN spawns at the far end | 0.0 | 3.6 | 3158 (rule is new) | act_run.h:63 | yes | yes | K |
| 4 | `runSpeed` ACT_RUN speed | 0.035 | 0.028 | 3158 | act_run.h:69 | yes | yes | K |
| 5 | `run2Speed` ACT_RUN_2 speed | 0.035 | 0.031 | 3263, 3265 | act_run_2.h:76 | yes | yes | K |
| 6 | `run3Speed` ACT_RUN_3 speed | 0.035 | 0.028 | 3319, 3321 | act_run_3.h:78 | yes | yes | K |
| 7 | `run4Speed` ACT_RUN_4 speed | 0.035 | 0.040 | 3207, 3209 | act_run_4.h:67 | yes | yes | K |
| 8 | `run4Start` ACT_RUN_4 start Z offset | 6.0 | 4.0 | 3207, 3209 | act_run_4.h:61, 64 | yes | yes | K |
| 9 | `trickStart` TRICK1/2 173 Z offset | 2.0 | 1.0 | 4882, 4890, 4906, 4914 | act_trick1.h:35, 46; act_trick2.h:35, 46 | yes | yes | K |
| 10 | `trickStay` TRICK1/2 173 leaves after ticks | 0 | 160 | 4878-4920 (rule is new) | act_trick1.h:59; act_trick2.h:59 | yes | yes | K |
| 11 | `waitMoveAt` ACT_WAIT mental starts moving | 70 | 130 | 5027 | act_wait.h:125 | yes | yes | K |
| 12 | `waitSpeed` ACT_WAIT speed | 0.022 | 0.018 | 5028 | act_wait.h:127 | yes | yes | K |
| 13 | `waitGiveUp` ACT_WAIT gives up | 0 | 90 | 3519-3564 (rule is new) | act_wait.h:45 | yes | yes | K |
| 14 | `mentalTrapStare` MENTAL_TRAP only stares | 0 | 40 | 3074-3076 (rule is new) | act_mental_trap.h:70 | yes | yes | K |
| 15 | `mentalTrapSpeed` MENTAL_TRAP speed | 0.02 | 0.018 | 3076 | act_mental_trap.h:70 | yes | yes | K |
| 16 | `mentalTrapGiveUp` MENTAL_TRAP gives up | 0 | 120 | 3046-3080 (rule is new) | act_mental_trap.h:93 | yes | yes | K |
| 17 | `transitionHeadStart` TRANSITION head start not cut short | 0 | 300 | 3608-3610 | room_events_loop.h:249 | yes | yes | K |
| 18 | `transitionSpeed` TRANSITION hunter speed | 0.02 | 0.018 | 3614 | room_events_loop.h:257 | yes | yes | K |
| 19 | `transitionGiveUp` TRANSITION hunter gives up | 0 | 90 | 3590-3660 (rule is new) | room_events_loop.h:324 | yes | yes | K, G |
| 20 | `bigStairsHunt` BIGSTAIRSROOM mental is gone | 500 | 380 | 3493 | room_events_loop.h:203 | yes | yes | K |
| 21 | `rushDistance173_2` ACT_173_2 rush distance | 1.9 | 1.5 | 3407 | room_events_loop.h:43 | yes | yes | K |
| 22 | `attentionStay` ATTENTION mental leaves | 0 | 1650 | 3002-3045 (rule is new) | act_attention.h:46 | yes | yes | K |
| 23 | `goRightStay` GORIGHT pair leaves | 0 | 300 | 4688 (rule is new) | act_goright.h:75 | yes | yes | K |
| 24 | `goRightSpeed` GORIGHT speed | 0.015 | 0.011 | 4683, 4685 | act_goright.h:42, 46, 57, 61 | yes | yes | K |
| 25 | `hallwayTrapSpeed` HALLWAYTRAP speed | 0.012 | 0.010 | 5307, 5309 | act_hallwaytrap.h:30, 34 | yes | yes | 2 |
| 26 | `hallwayTrapEnd` HALLWAYTRAP ends | 200 | 170 | 5324 | act_hallwaytrap.h:54 | yes | yes | 2 |
| 27 | `illusionSpeed` ILLUSIONS(_2) speed | 0.0166 | 0.010 | 3682-3685, 3757-3760 | room_events_loop.h:359-362 | yes | yes | 2 |
| 28 | `illusionKill` ILLUSIONS(_2) contact distance | 0.8 | 0.6 | 3726, 3801 | room_events_loop.h:411 | yes | yes | 2 |
| 29 | `trick3Z` TRICK3 spawn Z | 2.0 | 1.0 | 4937, 4944 | act_trick3.h:35, 45 | yes | yes | 2 |
| 30 | `trick3End` TRICK3 ends | 200 | 100 | 4958 | act_trick3.h:63 | yes | yes | 2 |
| 31 | `ending173Speed` ENDING 173 speed | 0.1 | 0.05 | 4073, 4076 | ending_loop.h:126, 135 | yes | yes | T |
| 32 | `ending173Stops` ENDING 173 stops when seen | 0 | 1 | 4072-4076 (rule is new) | ending_loop.h:122 | yes | yes | T |
| 33 | `ending173Rush` ENDING 173 rush distance | 3.0 | 2.3 | 4072 | ending_loop.h:125 | yes | yes | T |
| 34 | `liftDownSteps` ENDING lift steps per tick | 1 | 2 | 3964 | ending_loop.h:303 | yes | yes | T |
| 35 | `liftWait` ENDING lift waits | 0 | 30 | 3972 (rule is new) | ending_loop.h:316 | yes | yes | T |
| 36 | `ending2Speed` ENDING_2 speed | 0.013 | 0.010 | 4091-4094 | ending_loop.h:565-568 | yes | yes | 2 |
| 37 | `ending2Kill` ENDING_2 contact distance | 0.8 | 0.6 | 4194 | ending_loop.h:678 | yes | yes | 2 |

The report's 38th number, the first 173's place (1.8 beside the Int StartX, now 1.3 beside 7.5 / 0.5; game.bb:4604,
4606; `act_173.h:92-97`) is a repair in both columns. It is also `UpdateFloors` only: safe in A and B.

**Not rebalanced:** walking, sprint, stamina, gravity and fall limits. `player_loop.h` holds the original's numbers.
Prediction depends on them, so they must stay so.

## 4. The repaired bugs

### 4.1 Repairs that matter in multiplayer

| Bug | Who computes it | A: original server, our client | B: our host, original client |
|---|---|---|---|
| **OB-044** `map12` two floors above the big stairs becomes a plain room (`generation.cpp:80-96`) | Host makes the map (game.bb:2617, 2653), all build it from the string | **Safe only if we build the string as received.** Swapping the room on our side gives other walls than the server's: corrections all the time there (server.bb:1569-1572). The blocked stairs (about 3 maps in 100, D-195) stay | **Safe.** Our string already says "99"; the original client builds `map` (server.bb:322-323, 390) |
| **OB-008** endless loop (server.bb:1075-1077) | Host, for each client monster's left click | **Danger: our click can hang the server.** See 4.2 | **Safe with the repair**, and needed: any original client could hang our host |
| **OB-009** 180 and above never wrapped (server.bb:1097, 1853, 1879, 1917) | 1097: host. 1917: the monster's own machine, but only the host's result counts. 1853 and 1879: the monster's own machine | Safe. Line 1097 stays wrong on the server: some of our hits on the **host player** do not count. Our own look tests are right after the repair; the server does not check them | Safe. Our host counts hits the original misses. Original clients keep their own wrong look test: their 173 sometimes walks while looked at |
| **OB-012** `EntityInView` uses the 16:9 view (`engine/collision/world.cpp:675`) | Two calls in server.bb: 1581 (result `IsVisible` is never read) and 1921 (kill by the local monster) | Safe. On a client 1921 only gives a local chat line and a local timer; the next packet overwrites the timer (server.bb:1508) | Safe. 1921 decides the host's own kills, but the yaw limit of 45 degrees beside it is the old view's half width: practically no change |

The same wrapping at server.bb:646-651 ("someone is looking at you") is written correctly in the original.

### 4.2 OB-008: how our client avoids hanging an original server

- The loop runs when a client monster left-clicks while visible, with an act other than FLASH, FLASH_2 or BLUR
  (server.bb:1065-1067). It runs for every other Class D **client**, at any distance and on any floor
  (1068-1080): the distance test comes after it (1082). The host player is tested by other code (1089-1104).
- `vYawa = VectorYaw - sent angle` (1074). Both lie in -180..180, so it can be below -180. Then line 1076 changes
  `vYaw`, not `vYawa`, and the loop never ends. The server stops for everybody.
- With evenly spread directions that is 1 click in 8 per such victim (**computed, not measured**).
- **Fix on our side:** the angle on the wire need not be in -180..180; the server only feeds it to `RotateEntity` and to
  these differences (1074, 1093, 1199). Send it in **(-360, 0]**: subtract 360 when positive. The difference is then
  -180 or more, and the correct second loop (1078-1080) wraps the rest.
- **Price:** against the host player the difference is not wrapped down (OB-009, 1097). With a positive yaw reduced
  by 360, a straight hit gives about 360 and does not count.
- **Best rule:** send the raw yaw unless some other Class D client j has `VectorYaw(j) - yaw < -180`; only then
  subtract 360. Leave a margin of a few degrees: the server's positions differ a little from ours. Alternatively use the
  reduced angle always, except for a click aimed at the host.
- Every angle is sent 60 times (`DirListAngle` history, server.bb:1724-1729; read at 876-879). Choose the
  form once, when the entry is stored.
- Original clients on an original server can hang it as well. We cannot prevent that.

### 4.3 Repairs that are harmless in multiplayer

"Solo" = the code is in `UpdateFloors`, `UpdateEnemies`, `CreateGlimpses` or the intro and does not run there.

| Bug | Where | A | B | Why |
|---|---|---|---|---|
| OB-001, OB-007 | game.bb:44, 1271 | yes | yes | Nothing was changed |
| OB-002 wall relief | bumpmapping.bb | yes | yes | Picture on our screen only |
| OB-003, OB-043 vignette | game.bb:664, 4223 | yes | yes | Picture only; the 0.5 zoom is in a solo ending |
| OB-004, OB-013 intro | game.bb:730, 781 | yes | yes | Solo (`PlayState = GAME_SOLO` at 730, 761) |
| OB-005, OB-006, OB-041 ending, credits | game.bb:4369, 4311-4312 | yes | yes | Solo |
| OB-010 pause after a lost connection | server.bb:1750-1751 | yes | yes | Never reached: 1737 ends the program |
| OB-011 red-mist voice in 3D | game.bb:3371-3372, 3417-3418 | yes | yes | Solo, **but see the trap below** |
| OB-014 3D sounds with `PlaySound` | game.bb:4165, 4863, 4869, 4872 | yes | yes | Solo |
| OB-015 StartX / EndX 7.5 and 0.5 | game.bb:2160-2175, 2891-2903 | yes | yes | Solo; the respawns declare their own floats |
| OB-016 reverb channel fades | game.bb:4002, 5441 | yes | yes | 5441 does run at a death, but no reverb voice exists in multiplayer |
| OB-017 last seen position | game.bb:1946-1983 | yes | yes | Solo |
| OB-020, OB-021, OB-022 | game.bb:3077; 3555, 3562; 4881-4913 | yes | yes | Solo |
| OB-040, OB-042 | game.bb:3641; 2996-3000 | yes | yes | Solo |
| OB-045 leftover monsters | `leftover_enemies.h` | yes | yes | No `ENEMIES` in multiplayer |

The respawns with their own floats: server.bb:1344-1356 and game.bb:5450-5463 (7.2 and 0.8).

The offsets corrected together with OB-015 are solo too: CELL 4.5 to 4.0 (4738-4808), LOCK 0.5 to 0 (4826, 4828), TRAP
0.5 to 0 (4972, 4974), WAIT 0.5 to 0 (5014-5019), ELEVATOR 3.5 to 3.0 (5253, 5280), TRICK1 1.5 to 1.0 and TRICK2 0.5 to 1.0
(4881-4914). OB-022 widens the TRICK trigger from 0.25 to 0.5.

**Trap of OB-011:** the multiplayer scare plays `PlaySound(DontlookSFX)` (server.bb:1313, 1632, 1863), the 2D copy. Our
`sounds.cpp:76` still loads it. Do not use `SoundSFX`, which is the 3D copy: without a place it sounds at (0, 0, 0).

## 5. Multiplayer's own numbers: keep them classic

They are in server.bb, not in our balance table. The host decides; the client repeats them to predict.

| Number | Value | Lines |
|---|---|---|
| Walk forward / back / sideways per tick | 0.02 / 0.016 / 0.012 | server.bb:1194-1197; game.bb:1127, 1133, 1191, 1197 |
| Sprint; invisible monster; 173, FLASH_2, BEHIND running; DARKNESS | x1.7; x2; x3; x0.5 | server.bb:1038-1058; game.bb:1044, 1059, 1103, 1108 |
| Stamina back per step | server 0.25, client 0.35 | server.bb:1198; game.bb:1121 |
| Fall death on landing | server faster than 0.09, client 0.11 | server.bb:1256; game.bb:1242 |
| Fall death in the air | 0.18 | server.bb:1240; game.bb:1238 |
| Monster hit | nearer than 0.8, within 45 degrees | server.bb:1082, 1100, 1921 |
| Visible ticks: FLASH, FLASH_2, WALK, BEHIND, DARKNESS, RUN, 173, BLUR | 31, 61, 301, 301, 301, 361, 1201, 1201 | server.bb:1130-1176, 1934-1989 |
| Scare cooldown | host's `options.ini`, seconds x 60, sent at joining | server.bb:22, 842, 198 |

- The stamina and landing differences are the original's own. A client can run on in its prediction after the server
  has run out of stamina and is pulled back. Do not "repair" our client: only the server's value counts.
- On our host, keep 0.25 and 0.09 for original clients. An original client on our host then feels as on an
  original host.
- The solo exhaustion (`StaminaTimer`, `StaminaOverload`, crouching) is off in multiplayer (game.bb:1064). Instead
  stamina stops at 0 (1050-1053). Our `SprintAndStamina` has only the solo branch.

## 6. What our netcode must switch

1. Skip in every session: `UpdateEnemies`, `UpdateFloors`, `UpdateGlimpses`, the OB-045 step, `CreateGlimpses`, the intro and
   its light (`run.cpp:475, 687-715`; `player_loop.h` `IntroLight`).
2. Clear all FloorActions and FloorTimer **after** the map is made, as game.bb:2736-2740. They choose the rooms, so not before.
3. Host map: always the section from the top, floors 0 to 135 (game.bb:2542, 2555). Leave out floors 140 and up and
   the ending scene (2697, 2741-2743). Our `mapString` already carries the OB-044 room.
4. Client map: build from the string only. Never apply OB-044 to it. A string with "12" two rooms above "16" means a blocked
   stairway; we could tell the player.
5. **Code "80" stands for two rooms.** The host writes it for `elevator` (2595) and `map_elevator` (2621); an original
   client always builds `elevator` (server.bb:387-388). Room 91 is always `map_elevator` on the host (2487, 2561), the
   random one is at 51-89 (2463). As a client, build `map_elevator` at 91: it is what the server collides with. An original
   client has the wrong walls there, on any host. How far the two meshes differ: not verified.
6. Call `UpdateWorld` in every tick in a session (game.bb:1220), also in Battery saver: solo skips it (984-995, 1283).
7. `Kill`: use the server branch on our host (`death_loop.h`, `kServer`). A client follows the packets (server.bb:1530-1536) and
   never restarts the run (game.bb:5480).
8. Our collision world follows the floor of the **local** player (`FloorStack::Follow`, `run.cpp:964`). On our host, remote
   players stand on other floors and need theirs too, or they fall through. Extent not verified.
9. Wrap every angle on our host correctly in one helper (`PORTING_GUIDE.md` section 11), and treat angles outside
   -180..180 or not a number as input that must not loop.

## 7. If we want events in sessions of our own

This is new design, not the original. It is only possible when **every** member runs our game.

- An original client has no message for an event monster and clears its events (server.bb:394-397). It would see nothing.
- Our host could still kill it through the "dead" byte (server.bb:940, 1530): the player would die of nothing visible.
- So: no events as soon as one original program is in the session, on either side.
- Then the host must own the events and **its** balance column must hold for all. All K, G and T rows change who dies or
  where the lift is, so two machines with different columns would disagree. Send the column once, at joining.

## 8. Not verified

- Everything about running programs: the hang of OB-008, the feel of corrections, the look of the scares.
- Whether all rooms can be passed without their events (set pieces with doors or lifts, for example room 91).
- The original's behaviour when `EntityInView` and the hit test disagree at steep up or down angles.
