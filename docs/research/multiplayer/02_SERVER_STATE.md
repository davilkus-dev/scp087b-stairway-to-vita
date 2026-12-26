# Multiplayer 02: the server half of `UpdateServer`

Source: `reference/original/scp087b-ee-v4.1/source/server.bb` 560-1398 (`PlayState = GAME_SERVER`), the shared tail
1756-2043, the chat 2045-2091, and what `game.bb` does around it. Engine: `reference/blitz3d/`.
Method: reading only. Nothing was run. No packet capture of the PC game exists. "Not verified" marks what reading
cannot settle. "Derived" marks arithmetic of mine on top of the cited lines.

## 1. The ten facts that shape the netcode

1. **No send limiter.** `UDPSend` / `UDP_FREQUENCY` (server.bb:35, 614-616) are written and never read again. The only
   limit is one `UpdateServer` per main loop (game.bb:852-857) and `WaitTimer` (game.bb:1280). So: one datagram per
   tick to each connected client, one per tick from each client.
2. **`SentMsgID` reaches the magic numbers.** The state datagram starts with `SentMsgID` (931). Clients read the same
   int as "host closed" at 100000 and "kicked" at 100001 (18-19, 1406-1412). It grows by 1 per tick while
   `PlayerCount > 1` (1398). After about 27 min 47 s at 60 Hz an original client closes with an error (derived).
3. **The server moves remote players only by replaying their inputs.** Position from the client is never sent. No
   packets = no movement, no gravity, no stamina.
4. **State is broadcast before simulation.** The acknowledged number is newer than the position next to it (section 6).
5. **The client corrects only at 0.3 units or more on X or Z**, never on Y (1569, 2176-2177). The correction is a snap.
6. **Command datagrams carry no usable state**, are sent once, are never acknowledged, and are not checked against
   rights or address (section 3.2).
7. **The server's chat list is never trimmed.** A new player gets the whole global history, in every datagram, until
   it acknowledges (section 7).
8. **The chat count byte is wrong** for every client after the first: it accumulates over the slots (700, 978, 980).
9. **A left click by a visible remote monster can hang the original server** (OB-008, 1075-1077; section 8).
10. **Floor events are not synchronised, because there are none** in multiplayer (section 9). Only `MapString` is shared.

## 2. Encoding

| Blitz call | Bytes | Source |
|---|---|---|
| `WriteByte n` | 1, low byte of `n` | bbstream.cpp:84-87 |
| `WriteInt n` | 4, little endian, signed | bbstream.cpp:94-97 (x86 memory copy) |
| `WriteFloat f` | 4, IEEE single, little endian | bbstream.cpp:99-102 |
| `WriteLine s` | the bytes of `s`, then `0D 0A` | bbstream.cpp:112-117 |
| `ReadLine` | up to `0A`; every `0D` dropped; stops at the end of the datagram | bbstream.cpp:72-82 |
| read past the end | returns what is left, the rest is 0; no error | bbstream.cpp:30-56, bbsockets.cpp `UDPStream::read` |

* No scale factors anywhere. Positions are world units, yaw is degrees, timers are ticks.
* An int written with `WriteLine` becomes decimal text (`IsFlying`: `"0"` or `"1"`).
* `Int("act3")` is `atoi`: 0 (basic.cpp:145-148). This matters in 3.2.
* `RecvUDPMsg` does not block (`recv_timeout` is 0 unless `UDPTimeouts` is called; it is not). It returns the sender's
  IPv4 as an int in host order, 0 if nothing is waiting (bbsockets.cpp, `UDPStream::recv`).
* A `sendto` that fails or sends short sets `e = -1` for good: the stream then neither sends nor receives
  (bbsockets.cpp, `UDPStream::send`). On the server one failed send silences **all** clients.

## 3. Messages received by the server

Every datagram starts with `Line head`, `Byte playerID` (705-706). `TempID = Int(head)` (707).
All waiting datagrams are drained in one loop (702-902).

### 3.1 State datagram (head = the client's ID as text), each client tick

Written at 1718-1734, read at 866-899.

| # | Type | Field | Notes |
|---|---|---|---|
| 1 | Line | client ID, `"1"`..`"31"` | selects the slot (707, 866) |
| 2 | Byte | client ID | read, not used on this path |
| 3 | Int | client `SentMsgID` | starts at 0; +1 per datagram (1722, 1735) |
| 4 | 60 x (Byte, Float) | keys and yaw, newest first | entry `j` = `j` ticks before the newest (1724-1729) |
| 5 | Int | `SentChatMsgID` | always 0: nothing in the sources assigns it |
| 6 | Line | `SentChatMsg` | always empty, same reason |
| 7 | Int | `RecvChatID` | highest chat ID the client has; the acknowledgement (896) |

Size: 318 bytes for a one-digit ID, 319 for two digits (derived).
At 60 Hz with 28 bytes of IP/UDP header: about 21 kB/s up per client (estimated).

Keys byte (game.bb:1214): 1 forward, 2 back, 4 left, 8 right, 16 left click, 32 right click, 64 shift.
Yaw = `EntityYaw(collider, True)` after this tick's movement (game.bb:1215).

Handling, in this order:

1. The slot must exist and its IP must equal the sender's IP (866-867). **The port is not checked.**
2. If not yet `Connected`: global chat "NAME has joined the server.", then `Connected = True` (868-871).
   This happens even when the datagram is rejected in step 3.
3. Accept only if `LastClientMsg < SentMsgID` (873). So number 0 is never accepted. Old and duplicate ones are dropped.
4. `LastMsgTime = now` (874). Only an **accepted** state datagram refreshes the timeout.
5. The whole 60-entry list is overwritten (876-879).
6. `DirsToRead = max(DirsToRead + (new - LastClientMsg), 0)` (880), then `LastClientMsg = new` (883).
7. The unused chat path (884-895). It would go to the host only, for a Class D sender.
8. `LastRecvChatMsg = ReadInt` (896).

Fields 5-7 are only read when the datagram is accepted.

### 3.2 Command datagrams

Two shapes on the wire:

| Sent by | Shape | Commands |
|---|---|---|
| `SendToServer` (481-487) | `Line command`, `Byte ID`, nothing else | `chat...`, `fly`, `disconnect` |
| `MessageSendToServer` (1714-1721) | the state datagram with field 1 replaced by the command | `act`, `rights_*`, `kick`, `teleport` |

**The state inside the second shape is thrown away.** `Int("act3")` is 0, so the code tests `Players(0)`, whose IP is 0
(574, 866-867). The client's number still advances, so the next state datagram covers the gap by its history.
Only one pending `MessageSendToServer` exists; a second command in the same tick replaces the first.

The server identifies the sender **by the byte alone** for every command except `disconnect`.
No command is checked against `Rights`. The limits live only in the client's menu (game.bb:1420, 1497, 1572).

| Command | Effect on the server | Lines |
|---|---|---|
| `act` + number (2 characters read) | `Act = n`; sets the character, texture and collision type, table below | 710-731 |
| `rights_admin` + slot | `Players(slot)\Rights = 0` | 734-737 |
| `rights_monster` + slot | `Rights = 1` | 738-741 |
| `rights_classd` + slot | `Rights = 2`, `PlayingAs = 0` on the target; texture and type changed **on the sender** (bug) | 742-748 |
| `kick` + slot | sends Int 100001 to the target, frees it, global chat | 749-760 |
| `teleport` + slot | the sender's pivot goes to the target's position, `ResetEntity` | 761-766 |
| `chat` + text | global chat "NAME: text" in the sender's colour | 767-769 |
| `fly` | toggles `IsFlying` | 770-772 |
| `map` + map string | answers `Line "1"` if equal, else `Line MapString`, to the sender's address | 773-780 |
| `connected` + version | join, section 4 | 782-852 |
| `disconnect` | removes the slot if IP **and port** match; global chat | 853-864 |

| `act` value | Character | Collision type |
|---|---|---|
| 0 | Class D (0) | `hit_friendly` |
| 3 FLASH, 4 WALK, 34 RUN, 21 DARKNESS | Mental (1) | `hit_invisible` |
| 11 173, 47 FLASH_2, 23 BEHIND | Red Mist (2) | `hit_invisible` |
| 28 BLUR | Eyekiller (3) | `hit_invisible` |

The numbers are game.bb:507-513. Rights: 0 admin, 1 monster, 2 Class D, 3 host (server.bb:13-16).

A command naming an empty slot (`playerID` or target) dereferences Null. The release code has no Null check
(varnode.cpp:112-117), so a crash is likely; not verified.

## 4. Slots, join, leave

* Slot 0 is the host, created on the first `UpdateServer` (570-596). Port 8730 (572). Clients get 1..31 (792-795).
  So 32 players in all.
* `connected`: the version must match exactly (782). Another version gets `Line "version"+v`, `Byte 0` (849-852).
* The join reply is `Line MapString`, `Byte ID`, `Int SCARE_COOLDOWN` in ticks (840-843). Default 30 * 60 = 1800
  (22, options.ini).
* The name is the line after the ID byte (839).
* New player (800-839): stamina 230, rights Class D, `Act` FLASH, `VisibilityTimer` 0, `SpookCount` 3, Class D, pivot at
  (-2.5, -1.0, -0.5), radii 0.2 / 0.72 (game.bb:431-435), `Connected = False`, `LastMsgTime = now`.
* **Duplicate `connected` before the first state datagram takes a second slot.** The search finds the old slot but only
  acts if it is `Connected` (783-790); then 792 looks for a free one. The client repeats `connected` every 3 s until it
  gets a reply (153-159). The ghost slot is broadcast to everyone until it times out.
* **Duplicate after joining, or a full server:** `giveID = -1` and `Players(-1)` is read (786, 793, 798). In a release
  build this is memory before the array (varnode.cpp:83-98). `KICK` (846-847) is the intended answer. Real result not
  verified; it may crash (`_bbObjCompare` reads through the pointer, basic.cpp:321-323).
* **Loading time counts.** `LastMsgTime` is set at `connected` (838) and next at the first accepted state datagram
  (874). `map` datagrams do not refresh it. A client that needs longer than the server's timeout to load is dropped.
* Timeout: `AUTO_DISCONNECT_TIME` = 30 s by default (21, options.ini). It is tested each tick at the end of the slot's
  work, also for slots that never connected (1383-1389). Global chat "NAME timed out.". The client is not told.
* Datagrams for an empty slot are ignored without an answer (866).
* The server stores IP and port at join and never updates them (801-802). If a NAT changes the port, the client's state
  is still accepted (IP only), but the answers go to the old port (991).
* Host quits: Int 100000 once to each slot, then the program waits 200 ms (489-498, game.bb:1410-1417). Not repeated.
* Host kicks from its menu: Int 100001 once (game.bb:1500-1507).

## 5. Messages sent by the server

| Message | Layout | When | To |
|---|---|---|---|
| World state | below | every tick | every slot with `Connected` (907-991) |
| Join reply | `Line map`, `Byte ID`, `Int cooldown` | per `connected` | sender |
| Refusal | `Line "KICK"` | full | sender (846-847) |
| Version | `Line "version"+v`, `Byte 0` | mismatch | sender (849-852) |
| Map answer | `Line "1"` or `Line map` | per `map` | sender (773-779) |
| Kick | `Int 100001` (4 bytes) | once | the kicked player (751-752) |
| Host closed | `Int 100000` (4 bytes) | once | every slot (492-497) |

### 5.1 World state (931-991)

```
Int   SentMsgID                      the same value for all clients in one tick
32 x  slot record                    slots 0..31 in order
Int   Players(receiver)\LastSpookSent
Byte  messagesToSend                 see 7: wrong after the first client
n x   chat record
```

| Slot record | Type | Remote player (936-950) | Host (951-966) |
|---|---|---|---|
| slot + 1; **0 = empty, record ends here** | Byte | `j + 1` (934) | same |
| last accepted client number | Int | `LastClientMsg` (935) | 0, never set |
| keys: 1 fwd, 2 back, 4 left, 8 right, **16 shift** | Byte | last replayed input | last tick's keys |
| character 0..3 | Byte | `PlayingAs` | `PlayingAs` |
| rights 0..3 | Byte | `Rights` | `Rights` |
| dead 0/1 | Byte | `KillTimer > 0` | `KillTimer > 0` |
| visibility timer, signed ticks | Int | `VisibilityTimer` | same |
| spook count | Int | `SpookCount` | same |
| act | Byte | `Act` | `Act` |
| name | Line | `Name` | `PlayerName` |
| flying | Line | `"0"` / `"1"` | same |
| x, y, z, yaw | 4 x Float | pivot, global | collider, global |

The keys byte differs from the client's: shift is 16 here and 64 there. Clicks are not forwarded.
The record is written for **every existing** slot, also one that is not `Connected` (933).

Chat record: `Int ID`, `Line text`, `Byte r`, `Byte g`, `Byte b` (983-987).

Sizes (derived): record 39 + name length; empty slot 1; frame 9 bytes plus chat, each 9 + text length.
Two players with 6-letter names: 129 bytes. 32 players with 12-letter names: 1641 bytes, so it is already fragmented by
IP on a 1500-byte MTU. The launcher limits what it shows of a name to 12 characters (game.bb:214-215).

There is **no filtering**: hidden monsters, their positions and all rights go to everybody. Hiding is done by the
receiver with `EntityAlpha`.

### 5.2 Two traps in the client that a host must know

* **`IsFlying` of every record overwrites the client's own flag.** 1433 reads into the global `IsFlying`, for each
  record. The last occupied slot wins. With two or more clients the lower slots lose or gain flight. A host of ours can
  write the *receiver's* own flag into all records; an original client then behaves correctly.
* **100000 / 100001 are tested on the first int of every datagram** (1406-1412), before anything else.
  A host of ours must never send these as `SentMsgID`. A client of ours on an original server can tell them apart by
  length: the real messages are exactly 4 bytes.
  Starting `SentMsgID` at 1,000,000,000 avoids both. It also outranks a late `"1\r\n"` map answer read as a state:
  that is the int 658737 (derived), above any normal number, and would make the client ignore every real datagram
  (1413). The client only compares `>`. Not tested against the PC game.

## 6. Send rate, timing and the correction window

* `CreateTimer(60)` is `timeSetEvent(1000/60)` with integers: 16 ms, 62.5 Hz (gxtimer.cpp:5-10). The event is
  auto-reset, so late ticks are not caught up. `Flip` waits for the vertical blank by default (bbgraphics.cpp:1251,
  gxruntime.cpp:288-314). So the PC runs at 60 to 62.5 Hz, or slower. The real rate is not verified.
* With frame limit 30 or 45 only rendering is skipped, not the tick (game.bb:986-992). AFK mode the same (994).
* All timers on the server count **server ticks**. Movement, gravity and stamina count **client ticks**.
  A slow server replays several inputs in one tick, but its visibility and spook timers run slow.

What the position in a datagram means (derived from 873-883, 931-991, 997-1000, 1566-1573; game.bb:855, 1213-1258):

| Step | Client tick covered |
|---|---|
| Client datagram `N` carries as newest keys | tick `N-1` |
| Replaying `N` (no loss) runs list entry 1 | tick `N-2` |
| World state sent in the tick that received `N` | says `LastClientMsg = N`, position after tick `N-3` |
| Client compares that position with its own memory of | tick `N-1` |

So a perfect connection already shows two ticks of lag. Walking that is about 0.04 to 0.08 units, under the 0.3 limit.
Each further tick of lost input adds one more: after about 7 lost datagrams in a row at running speed (0.034 per tick)
the client snaps back although nothing is wrong. At speed 3.0 about 3 are enough.
Corrections stop when the acknowledgement is 60 ticks old or more; the client shows "High packet lose" (1568-1577).
So a round trip above about 1 s disables correction.

## 7. Chat

* `AddChatMsg(text, r, g, b, player = -1, global = False, time = 15000)` (2045-2091). IDs count up from 1 (`MsgCount`).
  Text over 200 characters becomes 188 plus `- [REDACTED]` (2047-2049).
* Receivers: `SendTo[0..31]` all true if `player < 0` or `global`; **slot `ID` always** (2074-2080). On the server `ID`
  is 0, so the host sees everything. A non-global message on the server is seen by the host only.
* Reliability: each tick a client gets all records with `ID > LastRecvChatMsg` and `SendTo[i]` (977-989). They repeat
  until the client's `RecvChatID` comes back. Repeats are dropped by ID at the client (1680).
* **History is unlimited on the server.** The trimming counts only messages with `SendTo[0]` false (2053-2056), and
  `SendTo[0]` is always true there. So the count stays 0 and `>= 20` never happens (2058).
* A joiner starts with `LastRecvChatMsg = 0` and gets every global message since the server started.
  The datagram may exceed the MTU, and past the UDP limit `sendto` fails and kills the stream (section 2). That needs
  over 300 messages of full length (derived).
* **Wrong count.** `messagesToSend` is set to 0 at function entry and per received datagram, not per client (700, 704).
  Client 2 gets its own count plus client 1's, and so on, modulo 256. The records themselves are right. A client reads
  past the end, gets ID 0 and drops it (1674-1684). A client of ours must stop at the end of the datagram.
* Colours: Class D 255,255,0; monsters 255,100,100 (681-698, 912-929). Join and leave 255,255,0. Kick, timeout, fall
  255,0,0. Kill 255,100,0.
* Server texts, all global: "X has joined the server.", "X has disconnected.", "X timed out.", "X has been kicked by Y.",
  "X killed Y!", "X fell to their death!".

## 8. The tick, in order

### 8.1 Main loop (game.bb:852-1865)

1. `UpdateServer()` (855).
2. Host's own movement, with last frame's yaw (1039-1207); keys into its `DirList` (1213-1215, unused on the server).
3. Host gravity, `UpdateWorld`, floor test, fall death (1216-1254).
4. `Kill()` if the host is dead (1269). The host respawns after `KillTimer > 150` (5446-5477).
5. `WaitTimer`, `UpdateWorld`, `RenderWorld` (1280-1283). Then chat, menus, `MouseLook`, `Flip`.

### 8.2 `UpdateServer` on the server

1. First call only: open the socket, make slot 0 (570-596).
2. Read the host's clicks and the fly key (599-610). Host spook refusals (621-666).
3. Host stamina to maximum if a monster; `CanMove = False` during a visible FLASH (670-676). Host colour (679-698).
4. **Receive everything** (702-902).
5. Host `SpookCooldown - 1` (not below 0), `VisibilityTimer - 1` (not below -10000) (904-905).
6. **For each slot 1..31 in order:**
   1. If `Connected`: set the colour, build and send this client's datagram (911-992).
   2. If `KillTimer <= 0`: replay inputs (8.3), then the host's own light and sound effects near this player (995-1336).
   3. If `KillTimer > 0`: the death step (8.4).
   4. If `VisibilityTimer < 0` and `SpookCount > 0`: `SpookCount = 3` (1373).
      If `VisibilityTimer <= -SCARE_COOLDOWN`: `SpookCount = 0` (1374).
   5. `SpookCooldown - 1`, `VisibilityTimer - 1` (1375-1376).
   6. Place the model at the pivot, 0.7 lower (1378-1380).
   7. Timeout test (1383-1394).
7. `SentMsgID + 1` if `PlayerCount > 1` (1398).
8. Shared tail: the host's flight off when visible, model alpha, `IsFlying` off for visible monsters, but that only while
   the host itself is a monster (1756-1801, 1783-1785). The host's `CanMove`, sounds, kill and spook (1803-2005).
9. The host's `MoveForw/Back/Left/Right = False` (2007-2010).
10. Floor 100 or deeper: back to the start, host and clients (2015-2029). The Y uses the misspelt `ColliderYDefault`,
    an undeclared 0.0 instead of -1.0.

Because send and simulation share one loop, client 1's datagram has everyone's state from before this tick.
Client 2's already contains client 1's new position. Later slots see fresher data.

### 8.3 Replay of one input (998-1264)

`DirsToRead` is capped at 59 (997). Then, while it is above 0:

1. `keys = DirList[DirsToRead]`; `DirsToRead - 1` (999-1000). **From here the yaw index is one newer than the keys.**
   Entry 0's keys are never run in the same tick. They come as entry 1 of the next datagram.
2. Split the bits; `pmoves` = any direction (1001-1036).
3. Speed factor, in this order (1038-1058):

| Rule | Factor |
|---|---|
| default | 1.0 |
| monster and `VisibilityTimer < 0` | 2.0 |
| moving, shift, `Stamina > 0`, and Class D or act RUN | 1.7 |
| moving, shift, act 173 / FLASH_2 / BEHIND, `VisibilityTimer > 0` | 3.0 |
| act DARKNESS and `VisibilityTimer > 0` | 0.5 |

4. Class D, moving with shift: `Stamina - 1`, also below 0, no floor (1053).
5. Monsters only (1064-1192): left click = kill test; then the type is `hit_map` with `FallSpeed = 0` if flying, else
   `hit_invisible`; right click = spook.
6. Move in local axes **with the yaw set by the previous step**: forward +0.02, back -0.016, left -0.012, right +0.012,
   each times the factor (1194-1197). Diagonals add up.
7. `Stamina = min(230, Stamina + 0.25)` (1198). It stays a float; the `%` on a field is ignored (varnode.cpp:103-110).
8. `RotateEntity 0, DirListAngle[DirsToRead], 0` (1199). So keys `n` really move under yaw `n`.
9. Animation (1201-1236).
10. If not flying `FallSpeed - 0.004` (1238).
11. Class D with `FallSpeed < -0.18` and `y < -1`: `KillTimer = 1`, chat (1240-1244).
12. Move down by `FallSpeed`; **a full `UpdateWorld`** (1246-1248).
13. Floor = any contact lower than `y - 0.1` (1250-1253). On the floor: Class D with `FallSpeed < -0.09` and `y < -1`
    dies; `FallSpeed = 0` (1255-1260).

A death inside the loop does not stop it.
`UpdateWorld` runs for the whole world per input. Up to 59 per client and tick after a gap. On the Vita a host should
collide only the replayed player; whether that is identical needs a check of player-to-player contacts.

Collision pairs (game.bb:644-652): friendly to map, invisible to map, monster to map, friendly to monster both ways.
Players do not collide with Class D players. A flying player (`hit_map` as source) collides with nothing.
`hit_monster` is set at a spook (1128) but reset to `hit_invisible` by the next input (1108-1113).

**Kill test** (1065-1106). Needs `VisibilityTimer > 0` and act not FLASH, FLASH_2 or BLUR. For each other Class D slot:
distance under 0.8 and less than 45 degrees between the direction to it and `DirListAngle`. Then `KillTimer = 1` and
chat. The host is tested separately (1089-1104).
The angle is computed **before** the distance test, for every Class D slot. If it is below -180, 1075-1077 never ends:
the server freezes. A client of ours can avoid it on click ticks by sending yaw minus 360. `RotateEntity` gives the same
direction, and the difference is then never below -180. But the host test wraps only upwards (1094-1099), so killing the
host needs the normal yaw. This is an idea, not tested.

**Spook** (1115-1191). Needs `SpookCount < 3` and `SpookCooldown <= 0`. `SpookCooldown = 95`.

| Act | `VisibilityTimer` | `SpookCount` |
|---|---|---|
| FLASH | 31 | +2 (1118 and 1132) |
| FLASH_2 | 61 | +2 |
| WALK, BEHIND, DARKNESS | 301 | 3 |
| RUN | 361 | 3 |
| 173, BLUR | 1201 | 3 |

The same tick subtracts 1, so clients first see 30, 60, 300, 360, 1200. Client sounds test for exactly these values.
Then `LastSentSpook + 1`, copied to `LastSpookSent` of every slot within 8.0, the spooker included (1179-1186). The
client sets `SpookTimer = 40` when the number grows (1666-1671). `SpookTimer` is only counted down (1898), nothing reads
it, so the message has no visible effect.
After joining or a scare the player waits until the timer is -1800 (30 s) (1373-1374).
The server does not repeat the client's refusals for distance and line of sight (621-666).

### 8.4 Death and respawn of a remote player (1338-1370)

* Inputs are dropped: `DirsToRead = 0`. `FallSpeed = 0`, `SpookCooldown = 10`.
* `KillTimer + 1` per tick, also in the tick of the death. Above 95: respawn, `KillTimer = 0`. About 1.6 s.
* Floor `f = max(int((-y - 0.5) / 2) / 2, 1)`: about half as deep (1345-1346).
  Position: `x = Rnd(0.8..7.2)`, `y = -(f - 1) * 2 - 1 + 0.5`, `z = -6.54` for even `f`, `-0.31` for odd (1347-1358).
  Then `LinePick` 40 down and `y = PickedY + 0.5` (1360-1361).
* `ResetEntity` is commented out (1359, 1362), so the next `UpdateWorld` sweeps from the old place to the new one and
  can be stopped by geometry (world.cpp `World::collide` starts at the previous position). Effect not verified.
* The client is told by the dead byte only. It takes the position while dead and once more when alive (1530-1536).

### 8.5 Where the server's rules differ from the client's own prediction

| Rule | Server | Client (game.bb) | Result |
|---|---|---|---|
| Stamina regain | +0.25 (1198) | +0.35 (1121) | server tires after about 307 ticks of running, client after about 354 (derived) |
| Stamina floor | none (1053) | set to 0 (1050-1053) | on the server it goes far below 0 while shift is held |
| Landing death | `< -0.09` (1256) | `< -0.11` (1242) | the server kills in smaller falls |
| Hidden monster, shift, act RUN | 1.7 (1045-1047) | 2.0 (1102-1104) | steady drift, then snaps |

A client of ours should predict with the **server's** numbers when joined to an original server. A host of ours should
keep the original server's numbers for original clients, or accept that change by decision.

## 9. Floors and events

* `CreateMap` makes random events and builds the rooms, then clears `FloorActions` and `FloorTimer` in multiplayer
  (game.bb:2736-2740). The client does the same after `LoadMap` (server.bb:394-397).
* `UpdateFloors`, `UpdateEnemies` and `UpdateGlimpses` run only solo (game.bb:1209-1211, 1264-1267).
* So there is no floor event, enemy, door or elevator to synchronise. There is no message for one.
* The map string has two digits per floor, floors 0 to 135 (game.bb:2554-2558): 272 characters.
* The blackout (`MatchTimer`, game.bb:847, 1112-1119) and the ambient sounds run on each machine with its own random
  numbers. They are not synchronised.
* Code `80` stands for two rooms on the host, `elevator` and `map_elevator` (game.bb:2595, 2621). The client always
  builds `elevator` (server.bb:387-388). Host and client may differ there; the floor is not verified.

## 10. What our host should do differently, without breaking original clients

| Original behaviour | Safe change |
|---|---|
| `SentMsgID` hits 100000 | start far above it (5.2) |
| last record's `IsFlying` wins | write the receiver's own flag in every record |
| chat count accumulates | count per client |
| endless chat history | limit it; start a joiner at the present ID, or with the last few messages |
| double join, `Players(-1)` | same address and port: repeat the first reply with the same ID; full: `KICK` |
| infinite loop, missing wraps | the lines of `docs/PORTING_GUIDE.md` section 11 |
| commands trusted by byte | check address, port, `Rights`, slot range and existence |
| one failed send kills the stream | ignore single send errors |
| kick / close sent once | send a few times (the client closes at the first) |
| `rights_classd` changes the sender's model | change the target |

These are proposals. Each needs a decision entry (AGENTS.md).

## 11. Not verified

* Real tick rate of the PC game, and real datagram sizes on the wire.
* What `Players(-1)` and Null accesses do in the shipped EXE, and whether it was built in debug or release.
* Whether the shipped EXE matches these sources.
* The `SentMsgID` 100000 stop in practice; it follows directly from 931, 1398 and 1406-1409.
* The effect of the sweep at respawn (8.4) and of player contacts during replay.
