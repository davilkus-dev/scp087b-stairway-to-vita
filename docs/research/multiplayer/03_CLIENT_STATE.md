# Multiplayer 03: the client half of `UpdateServer`

Scope: `server.bb:1335-2177` (client branch, code shared by client and host, helpers), plus the lines of `game.bb`
that feed it. Method: source reading only. **Nothing was run**: no original client, no packet capture, no Vita.
Numbers marked "computed" are arithmetic from the source.
Stream rules are from `reference/blitz3d/bbruntime/bbstream.cpp` and `bbsockets.cpp`.
"Tick" = one pass of `While QUIT` (`game.bb:852-1865`), paced by `WaitTimer(CreateTimer(60))` (`game.bb:844`, `1280`).

## 1. Most important facts

1. One state packet from the server per tick, one input packet from the client per tick. No send throttle:
   `UDPSend` is updated (`server.bb:613-617`) but never gates a send.
2. The client simulates only its own body. Remote players are set straight to the last received position
   (`server.bb:1475-1478`). There is no interpolation and no extrapolation.
3. Reconciliation is a snap, not a replay. It tests X and Z only, tolerance 0.3 per axis (`server.bb:1569-1571`, `2177`).
   **Y is never compared.**
4. Message ids 100000 and 100001 are also the "closed" and "kicked" codes (`server.bb:18-19`, `1407-1412`). The
   host's packet counter passes 100000 after 100000 ticks with a client present: 27 min 46 s at 60 Hz (computed).
   Every original client then stops with "The host has closed the server". See section 9.
5. Any datagram whose first 4 bytes read as a number above `LastMsgID` is taken as a state packet (`server.bb:1413`).
   A late handshake reply `1\r\n` poisons the session. See section 9.
6. The per-player flag `IsFlying` is read into the client's **own** global `IsFlying` (`server.bb:1433`). The last
   player in the packet wins. See section 9.
7. The chat count byte can be larger than the number of chat entries that follow (`server.bb:704`, `978-980`).
   A client must treat reads past the end as 0 and "".
8. The original host never trims its chat list (`2053-2061`), and the count is one byte. See 9.3.
9. The client must send its first input packet within the timeout after the join reply, loading included. See section 9.9.

## 2. Stream types

| Call | Bytes | Past the end of the datagram | Source |
|---|---|---|---|
| `ReadByte` | 1, unsigned 0-255 | 0 | `bbstream.cpp:30-35` |
| `ReadInt` | 4, little-endian (x86 memory copy) | missing bytes are 0 | `bbstream.cpp:44-49` |
| `ReadFloat` | 4, IEEE single, little-endian | missing bytes are 0 | `bbstream.cpp:51-56` |
| `ReadLine` | up to `\n`; every `\r` is dropped | "" or the part read so far | `bbstream.cpp:72-82` |
| `WriteByte` | low 8 bits of the int | - | `bbstream.cpp:84-87` |
| `WriteLine` | text + `\r\n` | - | `bbstream.cpp:112-117` |

- String to int is C `atoi` (`basic.cpp:145-148`): "act3" gives 0, "5" gives 5.
- `RecvUDPMsg` takes one whole datagram and returns the sender IP, 0 if none (`bbsockets.cpp`, `UDPStream::recv`).
  It replaces the read buffer, so unread bytes of the previous datagram are dropped.
- `SendUDPMsg` sends and empties the write buffer. A failed `sendto` sets `e=-1` and the stream is dead from then on
  (`UDPStream::send`, first line of each method). The original client then only notices by its 30 s timeout.
- The client never checks the sender address of a received packet (`server.bb:1402-1413`).

## 3. State packet, server to client

Read at `server.bb:1405-1687`, written at `server.bb:931-991`.

| # | Type | Value | Client use |
|---|---|---|---|
| 1 | Int | message id | 100000: closed, 100001: kicked, else must be `> LastMsgID` (`1406-1416`) |
| 2 | 32 slots, `i` = 0..31, slot `i` always describes player `i` | see below | `1417-1664` |
| 3 | Int | `LastSpookSent` | sets `SpookTimer = 40` if newer (`1666-1671`); `SpookTimer` is read nowhere else |
| 4 | Byte | chat count `n` | loop 1..n (`1673-1674`); can be too large, section 9 |
| 5 | n times | Int id, Line text, Byte R, Byte G, Byte B | added if `id > RecvChatID` (`1675-1683`) |

One slot is a single Byte 0 (empty) or the record below, for every non-null player of the host (`933`).
This includes a player that is still loading (not `Connected` on the host). The client marks it `Connected` (`1423`), so
it already stands at the spawn point and is in the lists.

| # | Type | Value | Client variable |
|---|---|---|---|
| a | Byte | slot + 1 | `ttmp` (`1418`); index used is `ttmp-1` |
| b | Int | last client message id the server took from that player | `lastClientMsg` (`1424`) |
| c | Byte | keys: 1 forward, 2 back, 4 left, 8 right, 16 shift | `isForw` (`1425`, unpacked `1435-1459`) |
| d | Byte | character 0 Class D, 1 Mental, 2 Redmist, 3 Eyekiller | `1426` |
| e | Byte | rights 0 admin, 1 monster, 2 Class D, 3 host | `1427` |
| f | Byte | dead (server sends `KillTimer>0`) | `isDead` (`1428`) |
| g | Int, signed | server `VisibilityTimer` | `VisibleTimer` (`1429`) |
| h | Int | `SpookCount` | `1430` |
| i | Byte | act number (`ACT_*`, `game.bb:507-514`) | `Players()\Act` (`1431`) |
| j | Line | name | `1432` |
| k | Line | "0" or "1", flying | **global** `IsFlying` (`1433`) |
| l | Float x4 | X, Y, Z, yaw (world) | `1461-1464` |

- The key bits differ from the input packet: here 16 is shift; in the input packet 16 and 32 are clicks and 64 is shift.
- Size (computed): `41 + players * (38 + name length) + chat`, chat entry `9 + text length`.
  With 12-letter names 29 players pass 1472 bytes, so the datagram is fragmented. 20 waiting chat lines of 200
  characters add 4180 bytes. A new player gets the whole chat backlog of the session at once (section 9.3).
- The server keeps sending chat until the client's `RecvChatID` acknowledges it (`977-989`, `896`).
- An own-body Y of the server is present in the packet but is applied only on a snap or on death.

## 4. Input packet, client to server

Written every tick at `server.bb:1714-1734`, even if nothing was received.

| # | Type | Value | Source |
|---|---|---|---|
| 1 | Line | command, or the own ID as text if there is no command | `1714-1720` |
| 2 | Byte | own ID | `1716`, `1719` |
| 3 | Int | `SentMsgID` | `1722` |
| 4 | 60 times | Byte keys + Float yaw, newest first (`DirListShift - i`, wrapped) | `1724-1729` |
| 5 | Int | `SentChatMsgID`: always 0, never assigned | `1731` |
| 6 | Line | `SentChatMsg`: always "" | `1732` |
| 7 | Int | `RecvChatID` (chat acknowledgement) | `1733` |

- Size (computed): 318 bytes for ID 1-9, 319 for 10-31. About 19 kB/s up at 60 Hz, without UDP/IP headers.
- Key byte: 1 forward, 2 back, 4 left, 8 right, 16 left click, 32 right click, 64 shift (`game.bb:1214`).
- `MouseHit` is a count, not a flag (`server.bb:599-600`). Two left clicks in one tick give 32 = a right click;
  two right clicks give 64 = shift.
- A click on a menu button uses the same `MouseHit1` (`server.bb:546`), so it is also sent as bit 16.
- The shift bit is set without looking at `ChatOpened`, `CanMove` or death (`game.bb:1042-1045`). It has no effect on the
  server without a movement bit (`server.bb:1043`), but it drains the client's own stamina.
- A command packet carries the full body, but the server does not read it as input: `Int("act3")` = 0 selects
  slot 0, whose IP is 0 (`707`, `866-867`). The next packet fills the gap, because the list holds 60 ticks.
- Commands are sent **once, without acknowledgement**. Two commands in one tick: the later one overwrites
  (`MessageSendToServer` is one string).

Separate short datagrams through `SendToServer` (`481-487`): Line text, Byte ID.

| Text | When | Source |
|---|---|---|
| `chat<message>` | Enter in the chat box | `game.bb:1312` |
| `fly` | Space as a monster, **also while typing in the chat** (no check); a toggle on the server | `server.bb:602-604`, `771` |
| `disconnect` | Quit button, once, then `Delay 200` | `game.bb:1412-1417` |

Commands through `MessageSendToServer`:

| Text | Meaning | Source |
|---|---|---|
| `act<n>` | choose act n; `act0` = back to Class D | `game.bb:1619-1722` |
| `kick<slot>` | kick | `game.bb:1509` |
| `teleport<slot>` | move me to that player | `game.bb:1526` |
| `rights_admin<slot>`, `rights_monster<slot>`, `rights_classd<slot>` | change rights | `game.bb:1576`, `1585`, `1593` |

A lost `fly` is not a lasting inversion: the client's flag is overwritten by the next state packet (`1433`).
For the same reason the local toggle flips back for one round trip until the echo arrives.

The server does not check the sender's rights for any of these (`server.bb:710-766`). Only the menu hides them.

## 5. Order inside one client tick

1. `UpdateServer()` (`game.bb:853-857`):
   1. Read `MouseHit1/2` (`server.bb:599-600`). Space toggles flying and sends `fly` (`602-610`).
   2. Scare refused locally: cooldown text, too close, someone is looking (`621-666`). This clears `MouseHit2`,
      so bit 32 is not sent later.
   3. Monster: `Stamina = STAMINA_MAX` (`670-672`). Flash and visible: `CanMove = False` (`674-676`).
   4. `getconn = RecvUDPMsg`, then `VisibilityTimer - 1` (`1402-1403`).
   5. Drain **all** waiting datagrams. Each one with a newer id is applied completely (`1405-1687`, section 6).
   6. Animate the remote players, once per tick (`1688-1713`).
   7. Send the input packet, `SentMsgID + 1` (`1714-1735`). It holds input up to the **previous** tick.
   8. Timeout check (`1736-1752`).
   9. Shared code: own `IsFlying` off while the timer is > 0 (`1756-1758`), see 9.4; ambient light, collider type and alpha of the others
      (`1760-1801`); `CanMove` and own act sounds (`1803-1896`); `SpookTimer` (`1898`); own click handling
      (`1899-2005`); clear `MoveForw/Back/Left/Right` (`2007-2010`). `updatelight` is always False (`2013-2041`).
2. Pause key: only toggles the menu, the loop goes on (`game.bb:963-970`; the pause loop `887` is solo only).
3. `PlayerFloor`, speed, stamina (`1032-1122`).
4. Move from the keys if alive, `CanMove`, chat closed, not AFK (`1124-1207`). An open menu does **not** stop movement.
5. `DirListShift + 1`, store keys and yaw in `DirList` / `DirListAngle` (`1213-1215`).
6. Gravity, `MoveEntity`, `UpdateWorld`, floor test, fall death (`1216-1254`).
7. Store the result in `MemX/Y/Z[DirListShift]` (`1256-1258`).
8. `If KillTimer>0 Then Kill()` (`1269`). No `UpdateFloors`, `UpdateEnemies` or glimpses (`1209`, `1264`).
9. `WaitTimer`, `UpdateWorld`, `RenderWorld`, blur (`1280-1302`).
10. Chat lines (`1304`), chat box (`1307-1336`), connection warnings (`1338-1347`), menu (`1349-1804`), Tab list
    (`1807-1841`).
11. `MouseLook` turns the collider (`1850-1854`). This yaw is used by the **next** tick. Camera, `Flip` (`1856-1864`).

## 6. Applying a state packet

### 6.1 Header
`PlayerCount = 0`, `Players(0)\LastMsgTime = now`, `LastMsgID = id` (`1414-1416`). Old or equal ids are ignored whole.

### 6.2 Every present player
Set `Connected`, `Act`, `Name`, key flags; count `PlayerCount` (`1422-1460`).

### 6.3 A remote player (`ttmp-1 <> ID`, `1465-1516`)
1. `PositionEntity` pivot, mesh at Y - 0.7, yaw, `ResetEntity` (`1475-1478`).
2. If the character changed: texture and collision type; Class D `hit_friendly`, others `hit_invisible` (`1479-1495`).
   Only the host's own body stays `hit_monster` on the server while visible (`1773`). It blocks Class D there
   (`game.bb:649`), while this client has it as `hit_invisible` and walks through. A client monster is `hit_monster` on
   the server only from the right click to its next input step (`1128`, reset at `1112`).
3. Alpha 0.5 or 1.0 (`1496-1504`). Overwritten in the same tick by the shared code (6.6).
4. Copy rights, character, `KillTimer = isDead` (0/1) (`1506-1508`).
5. Local `VisibilityTimer`: if > 0 subtract 1 **per accepted packet**, else copy; copy again if it is more than 20
   away from the server value (`1509-1514`).

### 6.4 The own player (`1518-1578`)
1. Monster: if own `VisibilityTimer <= 0` copy the server's; Class D: 0. Then copy if more than 20 apart (`1519-1528`).
   The test uses the old `PlayingAs`. The own timer counts down once per tick (`1403`), not per packet. For Class D the
   server's timer runs down to -10000 (`1376`), so the client's is soon negative too.
2. Dead: `Kill()` and set the collider to the server position (`1530-1532`).
   Alive but `KillTimer > 0`: set the position, `UpdateLights()`, `KillTimer = 0` (`1533-1536`). This is the respawn.
   Neither calls `ResetEntity`, so the next `UpdateWorld` may sweep the body from the old place; normally the
   reconciliation of the same packet (`1569-1571`) resets it.
3. Rights changed: chat line "You have been promoted / demoted to ..." (`1538-1552`).
4. Became Class D: ambient and fog reset (`1553-1556`).
5. Take over `Rights`, `PlayingAs`, `SpookCount` (`1558-1564`). The global `Act` is **not** taken from the server.
6. Reconcile (section 7).

### 6.5 Acts of the remote players (`1580-1655`)
`dist` = 3D distance from the own collider (`game.bb:5341-5346`). The code also runs for the own slot, but the own pivot
is never moved from (-200.5, ..) (`server.bb:463-464`), so nothing is in range. Own act sounds are at `1809-1896`.
Triggers are **exact equality** on the local timer of that player. The start value (30, 60, 300, 360) is seen only if the
packet that carries it arrives. Later values are reached by local counting, one per accepted packet; only a jump of the
"more than 20 apart" rule can skip them. With lost packets they come late.

| Act | Range | Effect |
|---|---|---|
| FLASH (3) | 4 | sound at 30; ambient 255; lights back at 1 (`1590-1594`) |
| FLASH_2 (47) | 8 | sound at 60; mesh FX 8 (`EntityFX`); FX 0 at 1 (`1596-1600`) |
| WALK (4) | 8 | sound at 300; ambient `max(Brightness-50,10)`; lights back at 1 (`1603-1607`) |
| RUN (34) | 8 | 360/240/120 dark, fog 2.8; 300/170/50 ambient 255, fog 10; sounds at 360, 300; reset at 1 (`1609-1629`) |
| 173 (11) | 8 | `DontlookSFX` loop while > 120; FX 8 (`1631-1636`) |
| BEHIND (23) | 8 | sound at 300; FX 8 (`1638-1642`) |
| BLUR (28) | 8 | `EyekillerSFX` loop while > 600; FX 8, never set back here; `BlurTimer = 270` if visible (`1644-1648`) |
| DARKNESS (21) | 5 | 300: FireOff, blur 270, ambient 10; 50: FireOn; 1: lights back (`1650-1654`) |

`Players()\IsVisible` is computed (`1581-1585`) and read nowhere.

### 6.6 Absent slots and alpha
- Byte 0: `Connected = False`, pivot to (0, 100, 0) (`1658-1663`). There is no leave event; the text comes as chat.
- Every tick, for all 32 slots (`1775-1799`): a monster with timer **< 0** gets alpha 0.4 if I am a monster, 0.0 if I am Class D.
  Everyone else gets 1.0. A timer of exactly 0 is visible.

### 6.7 Animation of remote players (`1688-1713`)

| State | Frame |
|---|---|
| Any key flag | +0.2 per tick, +0.34 with shift; at >= 14 back to 1 (`1692-1699`) |
| Still, act 173, timer > 0 | `Animate2` 205-299 at 0.08 (`1701-1702`) |
| Still, otherwise | frame 301 (`AnimStandTime`) (`1704`) |
| Dead | from 301 to 166, then +0.1 up to 173 (`1708-1709`) |

It runs from the last received flags, so a player with no new packets keeps walking on the spot.
The host also uses the 205-299 loop for BLUR (`1229`); the client does not.

## 7. Prediction and reconciliation

Arrays: `DirList`, `DirListAngle`, `MemX/Y/Z`, 60 entries each, index `DirListShift` (`server.bb:58-63`).
`SentMsgID` and `DirListShift` both start at 0 and both grow by 1 per tick, so `DirListShift = SentMsgID Mod 60`.

- Entry e: keys and yaw of one tick's movement. `Mem[e]`: position after that movement.
- Packet id k carries entries k, k-1, ... k-59.

Test (`1566-1577`), with `d = SentMsgID - lastClientMsg` (round trip in ticks):

```
bbb = DirListShift - d ; +60 if negative
If 0 < d < 60:  if |MemX[bbb]-posx| >= 0.3 or |MemZ[bbb]-posz| >= 0.3: position collider to X,Y,Z, ResetEntity
                Client_HighPacketLose = False
Else            Client_HighPacketLose = True, no check
```

Consequences (computed from the source):

- **The server is one entry behind by design.** It runs `DirList[DirsToRead]` for `DirsToRead` = n..1, never index 0
  (`998-1000`). After packet k it has moved through entry k-1. The yaw is read after the decrement (`1199`), so each
  move still uses its own yaw.
- **One more tick:** the server writes the packet to player i before it simulates player i (`931-991`, then `994-1264`).
  A state labelled k is therefore the position after entry k-2 in steady flow. `Mem[k]` is compared with it.
  The 0.3 tolerance hides this: 2 ticks of sprint are 0.068.
- **Bursts cause false snaps.** n input packets in one server tick give an offset of n+1 ticks. Straight along an axis
  the limit is reached at n = 8 when sprinting (0.034 per tick), 7 as an invisible monster (0.04), about 4 at speed 3.0.
  Forward plus sideways can add up to 0.040 per tick on one axis when sprinting, then n = 7.
- **No replay.** After a snap the body is at an old position (about one round trip back). `Mem` is not corrected, so
  the next packets compare old entries again and snap again until the wrong entries are older than the round trip.
- **Round trip limit 60 ticks (1 s).** Above it there is no correction at all, only the warning text.
- **Start:** until the server takes packet id 1 (id 0 is not greater than 0, `873`), `bbb` = 0, `Mem[0]` = 0,0,0,
  so the client is snapped to the spawn point every packet. Harmless.
- Input reaches the server one tick late (sent before the move) and is run one entry late.

Known differences between the two simulations (each one can end in snaps, except the order of moves):

| Topic | Client | Server |
|---|---|---|
| Stamina, sprint | -1.0, +0.35 per tick (`game.bb:1046`, `1121`) | -1, +0.25 (`server.bb:1053`, `1198`) |
| Stamina empty | clamped to 0, speed 1.0 (`game.bb:1050-1053`) | keeps falling below 0 while shift is held (`1045-1053`) |
| Invisible RUN monster + shift | 2.0 (`game.bb:1102-1104`) | 1.7 replaces 2.0 (`1039-1047`) |
| Landing death limit | drop speed < -0.11 (`game.bb:1242`) | < -0.09 and Y < -1 (`1256`) |
| Death in free fall | < -0.18 (`game.bb:1238`) | < -0.18 and Y < -1 (`1240`) |
| Order of moves | back, forward, left, right (`game.bb:1126-1201`) | forward, back, left, right (`1194-1197`); harmless, collisions run later |
| Own body as a visible monster | `hit_monster` (`1773`): blocked by the Class D pivots (`game.bb:650`) | `hit_invisible` again from the next input step (`1112`): passes through them |
| Host as a visible monster | `hit_invisible`: I walk through (`1487-1493`) | `hit_monster` (`1773`): blocks me (`game.bb:649`) |
| Back to Class D | collider type is not reset (no line does it; join sets it at `475`); after flying it stays `hit_map` = no collisions | `hit_friendly` (`717`) |
| Flying while visible | off locally (`1756-1758`) | cleared only if the host itself plays a monster (`1783`, inside `1760-1787`) |
| Act, own scare timer | own `Act` and own timer set the speed (`game.bb:1054-1109`) | its own copies; a lost `act` packet leaves them different |

With 230 stamina (`game.bb:425`) a held sprint ends after about 354 ticks on the client and 307 on the server (computed).

## 8. What the client decides, what it takes

| Thing | Owner |
|---|---|
| Own X, Z | client, snapped by the server beyond 0.3 |
| Own Y | client; the server value only with a snap or a death |
| Own yaw | client only; the received yaw is ignored for the own player |
| Death | server. A local fall death starts `Kill()` but the next packet with `dead = 0` cancels it (`1534-1535`) |
| Respawn | server (`1343-1366`, after about 95 ticks); no client action |
| Killing by click | server (`1065-1105`). The client also shows its own chat line, so the killer sees two, and sets a flag that the next packet overwrites (`1904-1929`) |
| Scare start | server. Local copy at `1931-2003`, but see below |
| Character, rights, spook count | server |
| Act | client sets it in the menu; server echo is used only in `Players()` |
| Doors, monsters, events | none: all floor actions are cleared in multiplayer (`game.bb:2736-2740`) |

- **Death counts twice as fast on the client:** `Kill()` runs per dead packet (`1531`) and per tick (`game.bb:1269`).
- `DeathSFX` plays when `Kill()` is entered with `KillTimer = 1` (`game.bb:5430`). A fall predicted locally and
  confirmed later can play it twice.
- `Kill()` fades the music (`game.bb:5439`). I found no code that restores it after a multiplayer respawn.
- **Scare prediction is almost dead.** The next packet differs by more than 20 and overwrites the timer (`1528`).
  Client `SpookCooldown` is never reduced (only the host does it, `904`), so the local branch runs once per session.
- `CanMove`: True when the timer is < 0; False for FLASH, BLUR, and by gaze for 173 and BEHIND (`1803-1896`). It is
  computed on the client only. The server does not check it.
- The client's own click loop starts at slot 1 (`1907`), so it never shows a local hit on the host.

## 9. Traps for compatibility

**9.1 Id collision.** Ids 100000 and 100001 are control codes (`1407-1412`). The host counter grows by 1 per tick while
`PlayerCount > 1` (`1398`) and is sent as the packet id (`931`).
- Port client: treat them as codes only if the datagram is exactly 4 bytes long. Real ones are: `server.bb:489-498`,
  `751-752`, `game.bb:1501-1502`.
- Port host: skip both ids. Original clients only need a growing id (`1413`).

**9.2 Late handshake text.** `1\r\n` reads as the int 658737 (0x0A0D31). It becomes `LastMsgID`, every real packet is
then "old", and the client ends after 30 s. A late map string (ASCII digits) does the same.
- Possible when the reply takes over 200 ms, because `map...` is repeated every 200 ms (`202-216`). Likely in remote play.
- Port client: check the sender, the length and the slot structure; drain the socket after joining.

**9.3 Chat count wrong.** Two separate faults.
- Too large: `messagesToSend` starts at 0 each tick and is set to 0 when a packet arrives (`700-704`), but not per player
  (`978`). With two or more clients a later slot gets its own count plus the counts of the earlier slots. The original
  client reads id 0 for the missing entries and ignores them (`1680`).
- Wrapped: the limit of 20 lines does not work on the host. Every host line has `SendTo[0]` set (`2080`, the host's `ID`
  is 0), and such lines are counted as 0 (`2053-2056`). The list grows for the whole session (join, kill and death lines
  too). A player who joins after 256 or more lines for everybody gets the count modulo 256. The client reads that many,
  acknowledges, and then a multiple of 256 is left: the count is 0 and its chat stays 256 lines behind, while every
  packet carries all of them (over 2 kB plus the text, computed).
- Port client: stop at the end of the datagram. Port host: count per player, trim the list to 20, never above 255.

**9.4 `IsFlying`.** Line `1433` writes the client's own flag from every record; the highest present slot wins.
- While its own timer is > 0 the client clears the flag each tick (`1756`), but the server keeps its flag set unless the
  host plays a monster. The flag comes back when the scare ends.
- Nothing clears the server's flag on "Become a Class D" (`714-717`), and Space no longer works then (`602`). A monster
  that was flying becomes a Class D without gravity on both sides.
- Effect: a Class D client with the flag set has no gravity (`game.bb:1216-1217`), and Y is never corrected. A flying
  monster in a lower slot loses its flight locally and is then snapped.
- Port client: take the flag only from the own slot. Original clients on our host keep the bug.

**9.5 Commands without acknowledgement.** `act`, `rights_*`, `kick`, `teleport`, `chat`, `fly`, `disconnect`.
- `act` and `rights_*` may be repeated until the state packet shows them.
- Never repeat `fly` (toggle), `chat` (would show twice) or `teleport` blindly.

**9.6 Unused chat fields.** `SentChatMsgID` / `SentChatMsg` work on the server, but Class D text sent that way goes to
the host only (`889-890`, `2071-2080`). Send 0 and "", use `chat`.

**9.7 Angle wrap.** OB-008 (`1075-1077`) hangs the original host when a monster's click angle is below -180.
OB-009 (`1853`, `1879`, `1917`): angles >= 180 are never wrapped on the client. Repairs: `PORTING_GUIDE.md` section 11.

**9.8 Session globals.** `LastMsgID`, `SentMsgID`, `RecvChatID`, `DirListShift`, `Mem*` are never reset; the original
process ends after a session. A port that returns to the menu must reset them on join.

**9.9 Loading time.** `Players(0)\LastMsgTime` is set when the first reply arrives (`173`) and next by the first state
packet (`1415`). The host sends state only after the first input packet (`911`, `871`), and drops a silent player after
its own `AUTO_DISCONNECT_TIME`, loading players included (`838`, `1383`; `map...` does not refresh it).
- Original client: loading longer than its timeout ends in "Lost connection" in the first tick (`1736`). Longer than 5 s
  shows the red text for a moment.
- Port client: restart the timer when loading ends, and be in the second tick within 30 s of the join reply (id 0 does
  not refresh the host's timer, `873-874`), or load before joining.

## 10. Ends of a session

| Cause | Reaction | Source |
|---|---|---|
| Id 100000 | `RuntimeError("The host has closed the server")`: message box, program ends | `1407-1409` |
| Id 100001 | `RuntimeError("You have been kicked from the server")` | `1410-1412` |
| No newer state for 5 s | red text "Lost connection to the server", "Disconnecting in x s" | `game.bb:1339-1342` |
| No newer state for `AUTO_DISCONNECT_TIME` | `RuntimeError("Lost connection to the server")` | `1736-1737` |
| Quit button | `disconnect` once, 200 ms, end | `game.bb:1410-1418` |
| `d <= 0` or `d >= 60` | red text "High packet lose detected" | `1576`, `game.bb:1343-1345` |

- `AUTO_DISCONNECT_TIME` is each machine's own `options.ini` value, 30 s as shipped (`server.bb:21`).
- Lines 1738-1751 after the third `RuntimeError` are never reached (OB-010).
- Both 4-byte messages are sent once. If lost, the client ends by timeout.
- A port should return to the menu with the same text. That is a deliberate difference and needs a decision entry.

## 11. Chat and menus

**Chat.** Enter opens, Enter sends and closes (`game.bb:1308-1323`). While open, movement stops (`1124`). Text is cut to
100 characters (`1334`). The sender sees its own line only when the server echoes it.
`AddChatMsg` (`server.bb:2045-2091`): over 200 characters becomes 188 + `- [REDACTED]`; a line lives 15 s.
The client keeps 20 lines; the host keeps all of them (section 9.3).
`UpdateChatMsgs` (`2093-2148`): bottom left, x 5, 20 px per line, black shadow at +1,+1, oldest on top.
Colour fades to black in the last 3 s. With the menu or chat open all lines show, unfaded; chat open moves them up 25 px.
There are no typed slash commands.

**Names.** No name is drawn over a player's head. Names appear in the Tab list and in the menu only.

**Tab list** (`game.bb:1807-1841`): all connected players, 25 px per row, coloured by rights: Class D 255,255,0; monster
255,100,100; admin 0,0,255; host 100,255,255.

**Menu** (`1373-1796`), with Esc. Everybody: Quit, AFK (stops rendering, network goes on), sensitivity keys.
Class D rights see nothing more.

| Page | Who | Content |
|---|---|---|
| PLAYERS | admin, monster, host | name, floor, Kick, TP (`1457-1535`) |
| RIGHTS | admin, host | Monster, Class D; Admin button only for the host (`1537-1605`) |
| ACTS | admin, monster, host | 8 acts, "Become a Monster / Class D" (`1607-1788`) |

- Kick is disabled for monster rights and when the target is an admin; there is none for the host (`1495-1497`).
- TP and all act buttons are disabled while `VisibilityTimer > 0`.
- Acts are disabled while `Act = 0`; "Become a Monster" sends `act3` (`1714-1719`).
- The ACTS page writes `PlayingAs` locally every frame (`1735-1786`) and the next packet overwrites it.
- Kick prints a local line and the server sends its own (`1498`, `server.bb:757`), so the kicker sees two.

**`UpdateLights`** (`2150-2173`): ambient, fog range and fog colour per character. Class D: `Brightness`, fog 1-2.8, black.
Monsters: fog 1-30. The camera range is always 0.001-20 in the end (`2172`).

## 12. Not verified

- Every runtime effect, above all the 27:46 disconnect and the late `1\r\n` case. Both follow from the source only.
- How often false snaps happen on real Wi-Fi.
- Behaviour of the shipped exe if it was built from other source than this snapshot.
- Whether a debug or release build was shipped (null-object checks exist only in debug, `varnode.cpp:112-117`).

## 13. Checked

Second pass, line by line against `server.bb:1335-2177`, the host's writer (`700-1264`) and `game.bb:852-1864`.
Every byte layout, type and size in sections 3 and 4 was confirmed. Corrected or added:

- **Corrected:** a client monster is not `hit_monster` on the server for the whole scare, only until its next input step
  (`1112`). The real collision differences are in the table of section 7.
- **Corrected:** the 20-line chat limit holds on the client only; the host never trims, and the count byte can wrap (9.3).
- **Corrected:** a lost `fly` does not invert the state for good (section 4).
- **Corrected:** a lost packet skips a sound only at the start value of an act; the own slot never triggers 6.5.
- **Corrected:** the order of moves causes no snaps. The server's death limits also need Y < -1.
- **Added:** loading players are in the packet; when the count is too large; `fly` from a space typed in the chat; flying
  kept as Class D and during a scare; double kill line; walking with the menu open; menu clicks sent as bit 16; no
  `ResetEntity` on death and respawn; loading time limit (9.9).
