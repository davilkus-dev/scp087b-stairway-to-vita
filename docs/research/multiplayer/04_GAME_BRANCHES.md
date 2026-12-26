# 04 - Multiplayer branches of `game.bb`

Read from `game.bb` (5949 lines) and `server.bb` (2177 lines) of v4.1. Nothing was run: neither the PC game nor a Vita.
"Not verified" marks what the source alone cannot settle. "Host" = `GAME_SERVER` (1), "client" = `GAME_CLIENT` (2),
"solo" = `GAME_SOLO` (0) (server.bb:4-6). Bare line numbers in a table belong to the file named in its heading.

## 1. The answer in short

- **No floor event runs in multiplayer.** `UpdateFloors` and `UpdateGlimpses` are called only in solo (game.bb:1264-1267).
  `UpdateEnemies` is solo only too (game.bb:1209-1211). The host also clears every `FloorActions` / `FloorTimer` after
  building the map (game.bb:2736-2740), and the client clears its own (server.bb:394-397).
- So there are **no AI enemies, glimpses, radio, doors, buttons, elevator ride, endings or floor deaths** in multiplayer.
- **The monsters are players.** A player with rights picks an "act" in the ESC panel (game.bb:1607-1788). The act ids reuse
  the floor event ids (`ACT_FLASH`, `ACT_WALK`, ...), but the behaviour is all in `UpdateServer`.
- **The host decides** positions, visibility timers, deaths and respawns. A client predicts its own movement and is
  corrected (server.bb:1566-1573). Light, sound, blur and fog are worked out by each machine for itself from the snapshot.
- **The host runs once per tick:** `UpdateServer` is the first call of the loop body (game.bb:853-857).
- The only shared random result is the **map**: the host's `MapString` (game.bb:2554-2695, server.bb:840).

## 2. Order of the main loop

| # | Lines (game.bb) | Step | Solo | Host | Client |
|---:|---|---|---|---|---|
| 1 | 853-857 | `UpdateServer()` | no | yes | yes |
| 2 | 870-885 | `introtimer` count-down, light fade-in | yes | no (stays 150) | no (stays 150) |
| 3 | 887-961 | blocking pause loop | yes | no | no |
| 4 | 963-981 | ESC | pause, or "Can't pause" | toggles the overlay | toggles the overlay |
| 5 | 1008-1030 | music | yes | yes | yes |
| 6 | 1032 | `PlayerFloor` from the collider | yes | yes | yes |
| 7 | 1039-1109 | speed multiplier, stamina | exhaustion model | simple model | simple model |
| 8 | 1113-1119 | `MatchTimer` blackout | yes | yes, own random | yes, own random |
| 9 | 1124-1207 | local movement, camera shake, step sounds | yes | yes | yes (prediction) |
| 10 | 1209-1211 | `UpdateEnemies` | yes | no | no |
| 11 | 1213-1215 | write the input into `DirList` (ring of 60) | yes | yes, unused | yes, sent next tick |
| 12 | 1216-1218 | gravity, 0 when flying | yes | yes | yes |
| 13 | 1220 | extra `UpdateWorld` | no | yes | yes |
| 14 | 1222-1254 | floor contact, ambient sound, fall death | yes | Class D only | Class D only |
| 15 | 1256-1258 | `MemX/Y/Z` = predicted position | yes, unused | yes, unused | yes, compared with the snapshot |
| 16 | 1264-1267 | `UpdateFloors`, `UpdateGlimpses` | yes | no | no |
| 17 | 1269 | `Kill()` if `KillTimer > 0` | yes | yes | yes, on top of server.bb:1531 |
| 18 | 1280 | `WaitTimer` (60 Hz) | yes | yes | yes |
| 19 | 1283 | `UpdateWorld`, `RenderWorld` if `DoRender` | yes | yes | yes |
| 20 | 1285-1302 | `UpdateBlur` | yes | yes | yes |
| 21 | 1304-1347 | chat, chat box, connection warning | list empty | yes | yes |
| 22 | 1349-1841 | AFK button, ESC panel, TAB list | no | yes | yes |
| 23 | 1850-1864 | `MouseLook`, camera, `Flip` | yes | yes | yes |

Consequences:
- The packet a client sends in tick N holds inputs up to tick N-1. The yaw is recorded before that tick's `MouseLook`.
- Both sides send **one packet per tick**. `UDPSend` / `UDP_FREQUENCY` are set but nothing tests them (server.bb:613-617).
- The host calls `UpdateWorld` once per replayed remote input (server.bb:1248), once at game.bb:1220, once at 1283.
- `UpdateServer` reads both mouse buttons itself (server.bb:599-600). `MouseHit1/2` then also feed `DirList` (1214).

### Inside `UpdateServer` (server.bb)

| Lines | Step | Side |
|---|---|---|
| 570-596 | first call: open port 8730, create `Players(0)`, `EntityType collider, hit_friendly` | host |
| 602-610 | Space toggles flying for a monster (also while typing a chat message: `ChatOpened` is not tested) | both |
| 621-666 | refuse a scare: cooldown running, too close, or BEHIND while seen | both |
| 702-902 | read all client messages | host |
| 904-905 | host's own `SpookCooldown`, `VisibilityTimer` | host |
| 907-1396 | per client 1..31: send the snapshot, **then** replay its inputs, acts, death, timers, time-out | host |
| 1402-1687 | read snapshots; own state, other players, acts, chat | client |
| 1688-1713 | animate the other players | client |
| 1714-1735 | send one packet | client |
| 1736-1752 | time-out, ends in `RuntimeError` | client |
| 1756-1801 | monster light, collision type and alpha of the players | both |
| 1803-1896 | own act: sounds, fog, `CanMove` | both |
| 1899-2005 | own attack (left click) and scare (right click) | both |
| 2007-2010 | clear `MoveForw/Back/Left/Right` (after they were sent) | both |
| 2015-2037 | floor 100 and below: back to the start | host |

The snapshot for client i is written before i's new inputs are replayed, yet it already carries the new `LastClientMsg`
(server.bb:883, 935, 998). The position is therefore about one tick older than the acknowledged input. The 0.3 tolerance
of `FloatEquals` (server.bb:2176-2177) hides it.

## 3. Every multiplayer branch of `game.bb`

### 3.1 Start-up and map

| Line | Condition | Host | Client | Solo |
|---|---|---|---|---|
| 226-232 | HOST SERVER button | `PlayState=1`, `Players(0)\IP=1` (init marker) | - | - |
| 234-238 | JOIN SERVER button | - | `ConnectToServer`, leaves the menu when it became a client | - |
| 645-652 | `Collisions` rules | see 3.6 | see 3.6 | only `hit_player`, `hit_monster` matter |
| 715-721 | `<> GAME_CLIENT` | `CreateMap` | no map here | `CreateMap`, `CreateGlimpses` |
| 725-727 | `JoinToServer` | never: it is always False (30) | never | never |
| 730, 753, 761 | solo | no intro, no Space wait | same | intro |
| 803-807 | none | collider to the start, `hit_player` | same | same |
| 809-823 | solo | always the top | always the top | "Lower" and "The Second" starts |
| 832-834 | client | - | `JoinServer`: `LoadMap`, 32 player bodies, `hit_friendly` | - |
| 836-838 | not solo | `GameStarted=True` | `GameStarted=True` | set later by an event (4832) |
| 2542-2545 | solo | first floor 0 | - | 49 or 140 by sector / area |
| 2697-2734 | solo | no second area (140-170) | - | second area |
| 2736-2743 | not solo | all events cleared, no ending scene (200) | - | floor 200 created |

- `GameStarted=True` means that the normal music starts at once, not `MusicIntro` (1008-1028), and that ambient sounds run.
- `introtimer` stays 150, so the **landing step sound** (1243, needs `introtimer = 0`) never plays in multiplayer.
- `DeepMusicON` is never set in multiplayer. The deep and second-area music never play (1010-1019).
- The host creates floors 0-135 (2554-2555). The client's loop runs one further and adds a default room (server.bb:318, 390).
- **Host and client geometry differ on floor index 91.** The host builds `map_elevator.x` but writes code `80` (2620-2621).
  The client builds `elevator.x` for `80` (server.bb:387-388). The two files differ. `map_elevator` is loaded by the client and
  never used (server.bb:294). An original client predicts against the wrong room there. Our client on an original host should
  build `map_elevator.x` at index 91; our host with original clients should build `elevator.x`, as they do.
- Floor signs above 40 use `Rand` in `CreateFloor` (2060-2096), so the sign texts differ per machine. Cosmetic.

### 3.2 Pause, movement, camera

| Line | Condition | Host and client | Solo |
|---|---|---|---|
| 870 | solo | skipped | light and fog fade in |
| 887 | solo | skipped: the world never stops | blocks the program |
| 964-970 | not solo, not AFK | ESC toggles `IsPaused` = overlay with the mouse pointer | - |
| 971-980 | solo, alive | - | pause; refused when `FloorTimer(PlayerFloor) > 1` |
| 994 | `AFKMode` | no render, no `Flip`; the logic and the network go on | cannot be set |
| 1050-1053 | not solo, `Stamina < 0` | speed 1.0, stamina 0 | - |
| 1054-1061 | `VisibilityTimer > 0`, Shift held | WALK 1.0; 173, FLASH_2, BEHIND 3.0; other acts keep 1.7 | timer is always 0 |
| 1064-1100 | solo | no breathless state, no crouch | exhaustion, blur, crouch |
| 1102-1104 | monster, `VisibilityTimer < 0` | speed 2.0 | - |
| 1107-1109 | DARKNESS, visible | speed 0.5 | - |
| 1124 | common | needs alive, `CanMove`, no chat box, no AFK. **`IsPaused` is not tested** | same test |
| 1209-1211 | solo | no enemies | `UpdateEnemies` |
| 1216-1217 | `isFlying` | no gravity | never |
| 1220 | not solo | `UpdateWorld` | - |
| 1237-1239 | solo or Class D | in the air: `dropspeed < -0.18` kills | same |
| 1242 | solo or Class D | on landing: `dropspeed < -0.11` kills | same |
| 1264-1267 | solo | no events, no glimpses | both |
| 1850-1854 | `IsPaused` | no `MouseLook`, camera fixed; walking still works | - |

### 3.3 Chat, connection, quit

| Line | Host | Client | Solo |
|---|---|---|---|
| 1307-1323 | Enter opens / sends: `AddChatMsg(..., -1, True)` to all | `SendToServer("chat"+text)`, own text comes back in a snapshot | - |
| 1325-1335 | text box, 100 characters at most | same | - |
| 1338-1347 | - | after 5 s without a snapshot: "Lost connection" and a count-down; or "High packet lose" | - |
| 1349-1371, 1798-1804 | AFK button | same | - |
| 1410-1418 | Quit: `SendToPlayers(100000)` | Quit: `SendToServer("disconnect")` | - |
| 1807-1841 | TAB: names coloured by rights | same | - |

`SentChatMsg` / `SentChatMsgID` travel in every client packet (server.bb:1731-1732), but nothing in the two files ever sets
them. They are always 0 and empty. Real chat uses the `chat` command.

### 3.4 The ESC panel (needs rights ADMIN, MONSTER or HOST: 1420)

`MessageSendToServer` is one string. Only a client sends it, in place of the id line of its next packet
(server.bb:1714-1721). A second command in the same tick replaces the first.

| Line | Button | Host | Client |
|---|---|---|---|
| 1497-1511 | Kick (host or admin; never on an admin or the host) | sends 100001, frees the player | sends `kick<i>` |
| 1518-1528 | TP (disabled while visible) | moves its own collider | sends `teleport<i>` |
| 1572-1577 | Admin (host only) | sets `Rights` | cannot reach it |
| 1583-1586 | Monster | sets `Rights` | sets it locally, sends `rights_monster<i>` |
| 1591-1598 | Class D | sets `Rights`, `PlayingAs`, texture, `hit_friendly` | same locally, sends `rights_classd<i>` |
| 1617-1703 | the 8 acts (disabled while visible or as Class D) | sets `Act`, `Players(ID)\Act`, `UpdateLights` | same, sends `act<id>` |
| 1714-1728 | Become a Monster / Class D | `Act` = FLASH or 0 | same, sends `act3` or `act0` |
| 1735-1786 | per frame while the ACTS tab is open: `PlayingAs` from the chosen act | authoritative | overwritten by the next snapshot |

- `UpdateLights()` runs **every frame** while the ACTS tab is open (1787). It overwrites the light of any running effect.
- The server does not check the sender's rights for `kick`, `rights_*`, `teleport` or `act` (server.bb:710-766).
- `rights_classd` changes the texture and type of the **sender**, not of the target (server.bb:746-747).

### 3.5 Death (`Kill`, game.bb:5429-5535)

| Line | Host | Client | Solo |
|---|---|---|---|
| 5430 | `DeathSFX` at `KillTimer = 1` | same | same |
| 5434-5442 | red light, camera falls, volumes to 0 over 90 calls | same, about twice as fast | same |
| 5452-5478 | after 150 calls: respawn at half the depth, `KillTimer=0` | not run | not run |
| 5480-5532 | not run | not run | after 240: "YOU DIED", then `RestartGame` |

### 3.6 Collision types

| Type | Who | Collides with (game.bb:645-652) |
|---|---|---|
| `hit_player` (6) | solo player; host and client only until the first server call or `JoinServer` | player, map |
| `hit_friendly` (3) | Class D (server.bb:475, 587, 820) | map, visible monster |
| `hit_monster` (2) | monster while visible (server.bb:1128, 1773) | map, Class D |
| `hit_invisible` (4) | monster while invisible (server.bb:1112, 1769) | map only |
| `hit_map` (1) as the mover | flying monster (server.bb:606, 1109, 1770) | nothing: flies through walls |

Class D players do not collide with each other: there is no `hit_friendly,hit_friendly` rule.

On the host, a **remote** monster falls back to `hit_invisible` on its next replayed input (server.bb:1112). The `hit_monster`
of 1128 lasts one input. The host's own monster stays `hit_monster` for the whole appearance (1773). On a client the other
monsters are always `hit_invisible` (server.bb:1487-1493), so a client's prediction walks through a visible host monster while
the host's copy is stopped by it: one more source of corrections.

### 3.7 Names from the search that have no effect

| Name | Finding |
|---|---|
| `SpookTimer` | set and counted down (server.bb:1188, 1670, 1898, 1937...), never read for an effect. The `LastSpookSent` int in the packet does nothing visible |
| `Client_HighPacketLose` | text only (game.bb:1343) |
| `Players()\IsVisible`, `InView`, `VisibleTimer` | written at most, never used for logic |
| `ACT_DARKNESS` in `UpdateFloors` (5111-5153) | `CreateMap` never assigns it: dead in solo, and not run in multiplayer |

## 4. Who decides what

| Question | Decided by | Where |
|---|---|---|
| Which rooms exist | host, once, at start | game.bb:716; sent server.bb:840, checked 773-780 |
| Does a floor event start | nobody: events are off | game.bb:1264, 2736 |
| Where are the enemies | there are none; monsters are players | game.bb:1209 |
| Where is a player | host, by replaying inputs with collisions | server.bb:998-1264 |
| Where is the host player | the host's own movement code | game.bb:1124-1218 |
| Which role and act | the player asks, the host stores it without a check | server.bb:710-731 |
| When does a monster appear | host, on `MClick2` of a replayed input | server.bb:1115-1190 |
| Does a kill happen | host, on `MClick1` of a replayed input | server.bb:1064-1106 |
| Does a remote player die from a fall | host | server.bb:1240-1259 |
| Does the host player die from a fall | host, own code | game.bb:1238, 1242 |
| When and where to respawn | host | server.bb:1338-1367, game.bb:5452-5478 |
| May 173 / BEHIND / BLUR move | **the monster's own machine** (`CanMove`); the host never checks | server.bb:1840-1896 |
| Too close, or seen while appearing | **the monster's own machine** only | server.bb:626-666 |
| Light, fog, sound, blur of an act | every machine for itself, by distance to its own collider | server.bb:1272-1334, 1588-1654 |

### 4.1 The acts (all times in ticks)

`VisibilityTimer > 0` = visible, counting down. Below 0 = invisible, counting to -10000. A scare is possible again at
`-SCARE_COOLDOWN` (`options.ini` 30 s = 1800 ticks; the host's value is sent: server.bb:22, 842, 1374).

| Act (id) | Skin | Visible | Can kill | Movement while visible | Effect on others within range |
|---|---|---:|---|---|---|
| FLASH (3) | mental | 31 | no | none | < 4.0: random horror 0-2, full light |
| WALK (4) | mental | 301 | yes | 1.0 | < 8.0: horror 1, dimmer light |
| RUN (34) | mental | 361 | yes | 1.7 with Shift and stamina | < 8.0: light and fog switch at 360/300/240/170/120/50 |
| 173 (11) | 173 | 1201 | yes | 3.0 with Shift, not while seen | < 8.0: "don't look" sound, body full-bright |
| FLASH_2 (47) | 173 | 61 | no | 3.0 with Shift | < 8.0: random horror 0-2, body full-bright |
| BEHIND (23) | 173 | 301 | yes | 3.0 with Shift, only while seen | < 8.0: `BehindSFX`, body full-bright |
| BLUR (28) | eyekiller | 1201 | no | none | < 8.0: sound; `BlurTimer=270` while in sight |
| DARKNESS (21) | mental | 301 | yes | 0.5 | < 5.0: at 300 light 10, `FireOff`, blur 270; at 50 `FireOn` |

Sources: timers server.bb:1130-1176 and 1934-1989; kill filter 1067 and 1905; speeds 1038-1058 and game.bb:1054-1109; effects
server.bb:1273-1334 (host) and 1590-1654 (client).

- Effects are tied to **exact timer values** (30, 60, 300, 360, 1). The host counts each tick. A client counts its copy per
  accepted snapshot, not per tick, and resyncs only when it is more than 20 off (server.bb:1509-1514). With lost packets a
  value can come late, or not at all if a resync jumps over it. At value 1 the lights are restored, so a skipped 1 leaves
  wrong light until the next `UpdateLights`.
- Effects are only tested while in range. Leaving the radius before value 1 also leaves the changed light on.
- Kill test: 3D distance < 0.8 and less than 45 degrees off the attacker's yaw (server.bb:1082, 1100, 1921). No line of sight
  test on the host for remote monsters. The host's own attack also needs `EntityInView` (1921).
- A client monster runs the kill test locally too, against `Players(1..31)` (server.bb:1904-1928). It only sets a local
  `KillTimer` and prints a local chat line; the next snapshot overwrites the timer. It never tests player 0 (the host).
- Invisible monsters: alpha 0 for Class D, about 0.4 for other monsters (server.bb:1760-1801).

## 5. What differs between the machines

| Topic | Same everywhere | Local to each machine |
|---|---|---|
| Random numbers | the room list | `SeedRnd MilliSecs()` on each (game.bb:402): signs, ambient sounds, steps, breath, horror pick |
| Blackout | - | `MatchTimer`: first `Rand(15600,30000)`, then `Rand(26000,60000)` ticks (847, 1113-1119) |
| Ambient sounds | - | every 400-1000 ticks, random sound and place (1227-1231) |
| Music | - | each starts and loops its own (1008-1030) |
| Enemies | player positions from the host | body animation (server.bb:1688-1713) |
| Sounds | the trigger (`VisibilityTimer`) | choice, distance test, and all footsteps: **remote players make no step sounds** |
| Darkness, fog | the act and its timer | `AmbientLight`, `CameraFogRange` per machine and role |
| Blur | the act and its timer | `BlurTimer`, `EntityVisible(monster, own camera)` |
| Camera | yaw of each body | pitch, bobbing, zoom, roll. **Pitch is never sent** (server.bb:1728) |
| Stamina | - | two different models, see below |

**The blackout is the one "event" of the environment left in multiplayer.** It is not synchronised: every machine goes dark for
about 4 s at its own time. It starts 260-500 s after the loop starts and repeats 433-1000 s later.

**The two stamina models disagree** (Class D, Shift held):
- Local: -1 +0.35 per tick, floor at 0 (game.bb:1046, 1050-1053, 1121).
- Host's copy: -1 +0.25 per input, **no floor** (server.bb:1053, 1198). It goes far below 0 while Shift is held, so the
  player walks on the host while the client already predicts a run. This gives position corrections.

Other differences the prediction has to live with:

| Case | Local (game.bb) | Host's copy (server.bb) |
|---|---|---|
| Landing kills below | -0.11 (1242) | -0.09, and only for y < -1 (1256) |
| Falling kills below | -0.18 (1238) | -0.18, and only for y < -1 (1240) |
| Invisible monster, act RUN, Shift | 2.0 (1102-1104) | 1.7 while stamina lasts (1045-1047) |
| `CanMove = False` | no movement | not known; it sees only the empty inputs |

A death that only the client predicts plays `DeathSFX` and red light, until the next snapshot says "alive". Then the client is
moved to the host's position and `KillTimer` is 0 again (server.bb:1533-1536).

## 6. Death and respawn

| | Host player | Remote player |
|---|---|---|
| Length | 150 calls of `Kill`, one per tick: 2.5 s (5446) | 95 host ticks: about 1.6 s (server.bb:1342-1343) |
| Where | floor number halved, at least 1; random x in the hallway (5453-5471) | same rule (server.bb:1345-1364) |
| Ends with | `KillTimer=0`, `AmbientLight Brightness`, `UpdateWorld` | `KillTimer=0`; the client sees `isDead=0` and calls `UpdateLights` |
| Inputs while dead | blocked at 1124 | dropped: `DirsToRead=0` (server.bb:1339) |
| Chat line | kills by a client monster only (1102); none for its own fall | kills (1083, 1922) and falls (1242, 1258) |

- The client calls `Kill()` up to twice per tick (server.bb:1531 per accepted snapshot, and game.bb:1269).
- `Kill` turns the music down to 0 and nothing in multiplayer turns it up again. The music stays silent until the track ends
  and line 1008 starts a new one.
- There is no lives count, no spectator mode, no score, no round end.
- Respawn uses `PositionEntity` without `ResetEntity` (commented out: 5466, 5469, server.bb:1359, 1362), then `UpdateWorld`.
  Blitz sweeps a collider from its previous position (`world.cpp:307-319`), so rooms in between can stop it. Whether the PC
  game really ends up at the target was not verified.
- Causes of death in multiplayer: a visible monster player, or a fall (pits in rooms such as `map8` and `map12`).

## 7. Endings, bottom of the map

- No ending exists. `ACT_ENDING` (floor 127) and `ACT_ENDING_2` run only in `UpdateFloors`.
- `RestartGame` is called only from the solo death screen (game.bb:5531).
- The host puts any player at floor 100 or deeper back at the start, monsters included (server.bb:2018-2029). The host uses
  `ColliderYDefault#`, an undeclared name (the real one is `ColliderDefaultY#`, game.bb:435). It is 0, so y = 0, not -1.
- So **floors 0-99 are the whole multiplayer world**. Whether floor 91 (elevator room) can be passed on foot was not verified.
  In solo the elevator event carries the player to y = -250.8 (2963).

## 8. Pause, focus loss, leaving

| Case | Solo | Host | Client |
|---|---|---|---|
| ESC | world stops | overlay, world goes on, can still walk and be killed | same |
| AFK | - | no drawing; loop and network go on | same |
| Window mode, focus lost | goes on | goes on | goes on |
| Fullscreen, focus lost | program suspended | **all stops**; clients warn after 5 s, end after 30 s | stops; the host drops it after 30 s |
| Quit | ends | clients end with `RuntimeError` "The host has closed the server" (server.bb:1408) | host prints "has disconnected" |
| Kicked | - | - | `RuntimeError` (server.bb:1411) |
| Time-out | - | frees the player, "timed out" (server.bb:1383-1389) | `RuntimeError` (server.bb:1737) |

Focus: `Graphics3D` in fullscreen (game.bb:368) sets `auto_suspend`, window mode 2 (370) does not (`gxruntime.cpp:876-917`,
`bbgraphics.cpp:401-412`). When suspended, `idle()` waits in `GetMessage` (`gxruntime.cpp:497-501`). The 30 s are
`autodisconnect time` of `options.ini`; each machine uses its own value (server.bb:21).

For the Vita: the PS button and sleep stop our loop like the fullscreen case. A Vita host that sleeps for more than 30 s closes
the game of every original client. The original has no reconnect; a client must join again as a new player.

## 9. Each floor event in multiplayer

**None of these runs on a host or a client.** The table shows what is missing, and what a synchronised version would need.
A = loop over all floors, B = only the player's floor. "Room only" would be a mesh without its event. Lines are `game.bb`.

| Event | Handler | Creates enemies | Creates objects | Light, fog | Moves the player | Kills |
|---|---|---|---|---|---|---|
| 173 | A 3343-3389 / B 4601-4611 | 4604, 4606 | - | - | - | 3357 |
| 173_2 | A 3390-3435 / B 4612-4672 | 4615, 4617 | 4622, 4632 | - | - | 3403 |
| ATTENTION | A 3002-3045 | 3006, 3008 | - | - | - | 3027 |
| BEHIND | B 5030-5060 | 5034, 5036 | - | - | - | 5047 |
| BIGSTAIRSROOM | A 3451-3500 | 3479 | 3454, 3464 | - | - | 3489 |
| BLUR | B 5154-5171 | 5158, 5160 | - | - | - | - |
| BREATH | B 4552-4564 | - | - | - | - | - |
| BROKENROOM | A 3436-3450 / B 5172-5192 | 5187 | - | - | - | - |
| CELL | B 4734-4776 | 4738, 4740 | - | - | - | 4757 |
| CELL_2 | B 4777-4812 | 4781, 4783 | - | - | - | - |
| CHARGE173 | B 5061-5080 | 5065 | - | - | - | - |
| CORNER_TRAP | B 5081-5110 | 5096, 5103 | - | - | - | - |
| DARKNESS | B 5111-5153 | 5143 | 5114, 5124 | 5140 | - | 5150 |
| ELEVATOR | B 5230-5301 | 5269 | 5233 | 5261, 5275, 5289 | - | 5297 |
| ELEVATOR_START | A 2906-3001 | - | 2912..2975 (4) | 2941, 2995 | 2963 | - |
| ENDING | A 3824-4081 | 3893, 3895 | 3833..3869 (7) | 3878..4053 (6) | 3968, 3976, 4034 | 4067, 4070 |
| ENDING_2 | A 4082-4377 | 4086..4253 (6) | 4101..4120 (4) | 4231, 4241, 4366 | 4224, 4277 | 4195 |
| FLASH | B 4466-4495 | 4470, 4476, 4482 | - | - | - | - |
| GORIGHT | B 4673-4733 | 4682..4694 (4) | - | - | - | 4722, 4727 |
| HALLWAYTRAP | B 5302-5338 | 5306, 5308 | - | - | - | 5315, 5319 |
| ILLUSIONS | A 3674-3748 | 3677..3680 (4) | - | - | - | 3727 |
| ILLUSIONS_2 | A 3749-3823 | 3752..3755 (4) | - | - | - | 3802 |
| LIGHT | A 3119-3130 | - | - | 3127, 3129 | - | - |
| LIGHTS | A 3094-3118 / B 4530-4538 | 3106 | - | 3108, 4536 | - | 3102 |
| LOCK | B 4813-4877 | - | 4815, 4823 | 4855, 4856 | - | - |
| MAZE | B 5193-5229 | 5197, 5199 | - | - | - | 5227 |
| MENTAL_TRAP | A 3046-3093 | 3050, 3052 | - | - | - | 3072 |
| PROCEED | B 4396-4404 | - | - | - | - | - |
| RADIO2 | B 4405-4411 | - | - | - | - | - |
| RADIO3 | B 4412-4418 | - | - | - | - | - |
| RADIO4 | B 4419-4425 | - | - | - | - | - |
| RANDOM_SOUND | B 4438-4465 | - | - | - | - | - |
| ROAR | B 4987-5002 | - | - | - | - | - |
| RUN | A 3131-3179 / B 4565-4573 | 3158 | - | 3163..4571 (7) | - | 3147 |
| RUN_2 | A 3231-3286 / B 4583-4591 | 3263, 3265 | - | 3271..4589 (7) | - | 3249 |
| RUN_3 | A 3287-3342 / B 4592-4600 | 3319, 3321 | - | 3327..4598 (7) | - | 3305 |
| RUN_4 | A 3180-3230 / B 4574-4582 | 3207, 3209 | - | 3215..4580 (7) | - | 3195 |
| SPIDER | B 4426-4437 | - | - | - | - | - |
| STEPS | B 4539-4551 | - | - | - | - | - |
| SUDDEN_ATTACK | A 3564-3589 | 3570, 3572 | - | - | - | - |
| TRANSITION | A 3590-3673 | 3597 | 3619 | - | - | 3653 |
| TRAP | A 3501-3518 / B 4967-4986 | 4981 | 4969 | - | - | 3507 |
| TRICK1 | B 4878-4901 | 4882, 4890 | - | - | - | 4899 |
| TRICK2 | B 4902-4925 | 4906, 4914 | - | - | - | 4923 |
| TRICK3 | B 4926-4966 | 4937, 4944 | 4928 | - | - | 4955 |
| TURNAROUND | B 4496-4507 | - | - | - | - | - |
| UNKNOWN | B 4508-4529 | 4512 | - | - | - | - |
| WAIT | A 3519-3563 / B 5003-5029 | 5015, 5019 | 5011 | - | - | 3522 |

`-` = no such call in the handler (found by a text search for `CreateEnemy`, `CreateObject`, `AmbientLight` / `CameraFogRange`,
`PositionEntity collider` / `TeleportToFloor`, `KillTimer = max`). `NOTHING` (33) and `ELEVATOR_END` (46) are rooms without a handler.

What stays in multiplayer is the **room** an event chose, because `CreateMap` picks rooms before it clears the events
(2561-2623). Examples: the maze (81), the big stairs (16), the transition room (84), the 173 rooms (02, 22). Doors, walls, buttons
and platforms that a handler creates are absent (column "Creates objects"), so LOCK on floor 7 blocks nobody.

If our own Vita-to-Vita mode ever wants floor events, these assumptions break (design input, not a proposal):
- `FloorTimer`, `CurrEnemy`, `EnemyRedmist`, `EnemyMental`, `EnemyClothwander*` are single globals. Two events on two floors
  would share `CurrEnemy`.
- Part B runs only for `PlayerFloor`, one value per machine (4383, 4395). Enemies chase `camera` / `collider`, the local player
  (1964, 1976).
- Handlers mix logic with local light, sound, camera shake and `Rand` / `Rnd`. The host would have to own the logic and send
  positions and cues.
- An **original** host never runs events and an original client has no message for them. Events can only exist between our builds.

## 10. Bugs of the original to know

| Line | Bug | Effect |
|---|---|---|
| server.bb:1075-1077 | OB-008: the loop changes `vYaw`, tests `vYawa` | **the host hangs for ever** when a visible client monster clicks and the angle difference is < -180 |
| server.bb:1097, 1853, 1879, 1917 | OB-009: `vYaw` tested instead | angles >= 180 are not wrapped; the 45 degree tests miss |
| server.bb:1433 | the snapshot's `IsFlying` goes into the **global** for every player | a client's own flying state becomes that of the last player in the packet |
| server.bb:746-747 | `PlayerID` instead of `temp` | demoting someone re-skins the sender |
| server.bb:2023, 2026 | `ColliderYDefault#` undeclared | return to y = 0 |
| server.bb:758-759 | set to `Null`, then `Delete` | the player object is never freed; harmless otherwise |
| server.bb:1645 | `Players(i)` where `ttmp-1` is meant | same index in this loop, no effect |
| server.bb:1938 | a client never counts `SpookCooldown` down (only 904, host) | after the first scare the client no longer starts its timer itself; it waits for the snapshot |

- OB-008 can be set off by an ordinary click: `VectorYaw` and the sent yaw are both in -180..180, so the difference spans
  -360..360. The loop also runs for Class D players far away, because the distance is tested later (1082). It needs another
  Class D **client** in the game: the test against the host player has its own, correct first loop (1094-1096).
- **Our client on an original host** can avoid the hang by sending `yaw - 360` with a click. The difference is then never
  below -180, and the second loop (1078-1080) wraps it. But the test against the host player does not wrap angles >= 180
  (1097), so a shifted yaw cannot kill the host player. Shift only when a Class D client gives a difference below -180.
  The yaw used is the one of the input **after** the click (`DirListAngle[DirsToRead]` after the decrement: 1000, 1074).
  Derived from the source, not tested on the PC game.
- OB-010 (server.bb:1750-1751) is unreachable: `RuntimeError` comes first.

## 11. Not verified

- Nothing was run. All timings are tick counts divided by 60.
- Respawn sweep through floors (section 6) and passing floor 91 on foot (section 7).
- Blitz behaviour of a name used without its type tag (`Stamina%` for a `Stamina#` field, server.bb:1198).
- The byte layout of the packets: see the protocol report of this folder.
