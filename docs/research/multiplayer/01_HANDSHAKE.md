# Multiplayer 01: the handshake (connect, join, map, leave)

Source: `server.bb`, `game.bb` of v4.1 and the Blitz3D runtime in `reference/blitz3d/bbruntime/`.
Everything here is **read from code**. Nothing was run against the original program. "Model" marks a result of a small
timing model of `server.bb:200-252` (one loop pass = 216 ms), not a measurement.
Not covered here: the contents of the in-game packets (only what leaving, kicking and stray packets need).

## 1. Facts to design around

1. UDP. The server binds port **8730** (server.bb:572). The client uses any free port (server.bb:122) and always sends
   to 8730 (server.bb:139, 157). There is no port field in the launcher (game.bb:206).
2. The join is three steps: `connected` -> map string + id + cooldown; `map` + string -> `1`; first in-game tick.
3. The client takes the server address from **whoever answered first** (server.bb:171-172). Nobody checks the sender.
4. Against a host that answers like the original, the map confirmation loop breaks when a round trip is longer than about
   **one loop pass (200 ms + one `Flip`)**. See 5.2. **Our host can avoid it completely** with 3 extra bytes. See 6.2.
5. A handshake answer that arrives after the loop has ended ruins or crashes the session. See 5.3.
6. The server's packet counter starts at 0 and collides with the magic numbers 100000 and 100001 after 100000 ticks:
   **27.8 minutes at 60 Hz** with at least one client. Clients then stop with "The host has closed the server". See 6.3.
7. The client has 30 s (default) from the join answer to its second in-game tick. Loading counts. See 5.4.
8. Bytes behind the join answer are **not** always ignored by an original client: it may read them as the map. See 2.
9. The level is sent as 272 digits. The client builds one more floor than the host and another room at floor 91. See 7.

## 2. Encoding rules (Blitz runtime)

| Call | Bytes | Source |
|---|---|---|
| `WriteLine s` | the bytes of `s`, then `0D 0A` | bbstream.cpp:112-117 |
| `ReadLine` | reads up to `0A` or the end of the packet; **drops every `0D`**, also inside the text | bbstream.cpp:72-82 |
| `WriteByte`, `ReadByte` | 1 byte, low 8 bits; read as 0..255 | bbstream.cpp:84-87, 30-35 |
| `WriteInt`, `ReadInt` | 4 bytes, native order = little-endian on x86, signed | bbstream.cpp:94-97, 44-49 |
| `WriteFloat`, `ReadFloat` | 4 bytes, little-endian IEEE single | bbstream.cpp:99-102, 51-56 |

- Text has no length and no encoding mark. It is raw 8-bit (the Windows code page of the sender).
- **Missing bytes:** reads past the end give 0, 0.0 or "" (bbsockets.cpp:61-68). A partial int fills only its low bytes.
  Nothing reports an error.
- **Extra bytes:** the next datagram replaces the buffer (bbsockets.cpp:103). But if there is **no** new packet, `RecvUDPMsg`
  returns 0 before it touches the buffer (bbsockets.cpp:99): the old one stays, with its read position. So extra bytes are
  ignored only where the code tests the result of `RecvUDPMsg` first: the server (server.bb:703, 901) and the client in the game
  (1405, 1686).
- **The confirmation loop does not test it** (server.bb:216-217). A pass without a new packet reads on in the last datagram. Bytes
  behind the join answer are then taken as the map answer. So never send a trailer of our own to an original client there.
- `RecvUDPMsg` does not wait (timeout 0, bbsockets.cpp:468). One call = one datagram. It returns the sender's IP, 0 if none.
- `SendUDPMsg` sends the whole write buffer as one datagram and clears it (bbsockets.cpp:114-123).
- If `sendto` fails once, the stream is dead for good: `e=-1`, all reads and writes return 0 (bbsockets.cpp:120, 62, 71, 87).
- A receive error (Windows "port unreachable") is skipped (bbsockets.cpp:106), so a closed peer does not hurt.
- `Int("text")` is C `atoi` (basic.cpp:145-146): `"map00"` and `"kick3"` give 0, `"12"` gives 12.

## 3. Messages of the handshake

`C` = client, `S` = server. `\r\n` = `0D 0A`.

### 3.1 `connected` (C -> S:8730), server.bb:135-139, 154-157

| # | Field | Type | Value |
|---|---|---|---|
| 1 | command | line | `connected` + `GAME_VERSION`, exactly `connectedv4.1\r\n` (game.bb:12), 15 bytes |
| 2 | player id | byte | 0 |
| 3 | name | line | `PlayerName` + `\r\n` |

- Example, name "Player": 15 + 1 + 8 = 24 bytes.
- Sent at once, then again when more than 3000 ms passed since the last one (server.bb:153). The loop polls every 100 ms.
  It never gives up; `waitForCo` (server.bb:124) is not used. Only "Cancel" ends it (server.bb:149).
- Name: the launcher cuts it to 12 characters on the next frame (game.bb:214-218), so 13 can slip out. Empty names,
  duplicate names and any typed character from 32 to 255 pass (game.bb:5755-5772). Codes 7, 10-12 and 14-26 pass too: they are
  possible with Ctrl + key (gxinput.cpp:303-334), so a name can hold a line feed. The server checks nothing (server.bb:839).
- Server: reads the command and the byte for every packet (server.bb:705-706), compares the full command (server.bb:782),
  reads the name only on success (server.bb:839). A missing name becomes "".

### 3.2 Join answer (S -> C), server.bb:840-843

| # | Field | Type | Value |
|---|---|---|---|
| 1 | map string | line | 272 digits + `\r\n` (section 7) |
| 2 | your id | byte | 1..31 |
| 3 | scare cooldown | int | server's `scare cooldown` * 60 = ticks; default 30 -> 1800 = `08 07 00 00` (server.bb:22) |

- 279 bytes. Goes to the sender's IP and port.
- Client: server.bb:174-175, 198. `SCARE_COOLDOWN` of the client is overwritten. No check of the length, id or map.
- No player list, no names, no positions, no server name, no version. The first in-game packet brings the players with names
  and positions; server name and version never come.
- Extra bytes here are dangerous: see section 2.

### 3.3 Refusals (S -> C)

| Case | Bytes | Server | Client |
|---|---|---|---|
| full | `KICK\r\n` (6 bytes, **no id byte**) | server.bb:845-847 | id reads 0; "You have been kicked from the server." (server.bb:176, 188-189) |
| other version | `versionv4.1\r\n` + 1 byte | server.bb:849-852 | shows the text after `version` (server.bb:186-187) |

- The byte after `version` is `giveID`, a local of `UpdateServer`: 0, or the value left by an earlier `connected` in the same
  call (an id, or 255 for -1). The client reads it into `ID` and does not use it.
- "Other version" = the line starts with `connected` but is not equal to `connectedv4.1` (server.bb:849). No slot is used.
- In both cases the client closes the stream, deletes `Players(0)`, sets `GAME_SOLO`, waits for "Back" and returns to the
  launcher (server.bb:176-197).
- Any join answer whose map is not `KICK` and does not start with `version` counts as success, also "".
- **The full case may crash the original server.** Full sets `giveID=-1` (server.bb:793), then `Players(-1)` is read
  (server.bb:798). Blitz checks array bounds only in debug builds (varnode.cpp:91-94); a release build reads the word before
  the array and follows it as an object pointer (basic.cpp:315-323). That word belongs to the heap manager (`bbMalloc`,
  basic.cpp:218-219). Three outcomes are possible: crash, `KICK`, or, if it looks like Null, a player in slot -1 and a normal
  join answer with **id byte 255** (server.bb:800, 841). What the real program does is **not verified**.

### 3.4 `map` (C -> S), server.bb:203-206

| # | Field | Type | Value |
|---|---|---|---|
| 1 | command | line | `map` + the client's current `MapString` + `\r\n` (277 bytes; 5 when the string is empty) |
| 2 | player id | byte | **always 0**, not the id just given |
| 3 | name | line | `PlayerName` + `\r\n`; never read by the server |

- Server: `Mid(line, 4) = MapString`? (server.bb:773-780). It then also runs the last `Else` with `Int("map...")` = 0; slot 0
  is the host with IP 0, so nothing happens (server.bb:866-867).
- The comparison is of the whole line, case-sensitive. `map` alone compares "" with the map: always "different".
- The answer needs **no joined player**. Any address may ask.

### 3.5 Map answer (S -> C), server.bb:775-779

| Case | Bytes |
|---|---|
| equal | `1\r\n` = `31 0D 0A` (3 bytes) |
| different | the full map string + `\r\n` (274 bytes) |

No id, no cooldown. The client reads one line (server.bb:217). The server never sends `0`.

### 3.6 First in-game tick (C -> S), server.bb:1714-1734

`Str(ID)\r\n`, byte `ID`, int client counter (0 at first), then 60 x (byte + float), int, line, int. 318 bytes with a
one-digit id. This packet, not the map answer, makes the server set `Connected` and say "X has joined the server."
(server.bb:866-871). Only then does the server send game state to this player (server.bb:911, 991).

- The player is looked up from the **text line** (server.bb:707, 866). The sender's **IP must match, the port is not
  checked** (server.bb:867).
- When the line is a command instead (`kick3`, `chat...`), the lookup gives slot 0, the IP does not match, and the **rest of this
  packet is dropped** (keys, chat, counter). The id byte alone names the sender, without an IP check (server.bb:706-772).
- The first tick has counter 0; `LastClientMsg<newMsg` is false (server.bb:873), so it does not refresh the timeout.
  The second one does.

### 3.7 Leaving

| Message | Bytes | Sender, when | Receiver |
|---|---|---|---|
| `disconnect` | `disconnect\r\n` + byte id (13) | client, "Quit" (game.bb:1411-1412, server.bb:481-487) | the server needs id, IP **and port** to match; removes the player, chat "has disconnected." (server.bb:853-864) |
| host closes | int 100000 = `A0 86 01 00` (4) | server, "Quit" (game.bb:1414, server.bb:489-498), to slots 1..31, joined or not | client: `RuntimeError`, the program ends (server.bb:1407-1409) |
| kick | int 100001 = `A1 86 01 00` (4) | server (game.bb:1501-1502, server.bb:751-752) | client: `RuntimeError`, the program ends (server.bb:1410-1412) |
| kick request | `kick` + target id, inside a normal tick packet | client with rights (game.bb:1509, server.bb:1714-1716) | the server does **not** check rights or that the target exists (server.bb:749-760) |

- Each is sent **once**. If it is lost, only the timeout helps.
- Closing the window or a crash sends nothing.

## 4. State machines

### 4.1 Client

| State | Leaves when | To |
|---|---|---|
| LAUNCHER | "JOIN SERVER": saves name and ip, calls `ConnectToServer` (game.bb:234-237) | CONNECTING |
| CONNECTING (server.bb:135-160) | any datagram arrives | REPLY |
| | "Cancel" (149); the stream is not closed | LAUNCHER |
| | "Cancel" in the one frame after the answer (166); the server keeps the reserved slot | LAUNCHER |
| REPLY (169-198) | `KICK` or `version...` | REFUSED -> LAUNCHER |
| | anything else | CONFIRM |
| CONFIRM (200-252), one pass: send `map`, wait 200 ms, read **at most one** datagram | line = `1` | LOADING |
| | pass 51 (237), about 11 s, even if it read `1`: "Could not join due to high packet lose." | see below |
| | "Cancel" (211) | see below |
| LOADING: the launcher ends (game.bb:238), assets, `JoinServer` -> `LoadMap` (game.bb:832-834, server.bb:442-479) | done; sends nothing | IN GAME |
| IN GAME | 100000, 100001, or no state packet for `autodisconnect time` (server.bb:1736-1737) | program ends |

- `PlayState` becomes `GAME_CLIENT` before the answer is judged (server.bb:169). Only the refusal path resets it (177).
  So after "high packet lose" or "Cancel" in CONFIRM the launcher sees `GAME_CLIENT` and **starts the game**
  (game.bb:238). After the timeout the stream is already closed (238), so a crash is likely (not verified). After "Cancel" the
  client plays on with an unconfirmed map.
- "Connection lost." (server.bb:221-235) needs the answer `0`. The original server never sends it: dead code.
- An unknown host name: `CountHostIPs` gives 0 (138) and `HostIP(1)` reads an empty list without a check (bbsockets.cpp:303-310).
  A crash is likely (not verified).
- `JoinToServer` is always False (game.bb:30, 725); the real call is at game.bb:833.
- A new attempt opens a new socket, so it has a new port and gets a new slot.

### 4.2 Server

| State | Event | Result |
|---|---|---|
| NOT LISTENING | "HOST SERVER" (game.bb:226-232), then assets and `CreateMap` (game.bb:716) | no socket until the first `UpdateServer`; joiners retry every 3 s |
| LISTENING | first `UpdateServer`: `CreateUDPStream(8730)`, host = slot 0 (server.bb:570-596). No check that it worked (572) | all waiting packets are read each tick (703, 901) |

Per slot (1..31):

| Slot state | Event | Next |
|---|---|---|
| FREE (`Null`) | valid `connected`; first free slot from 1 (server.bb:792-795) | RESERVED; `PlayerCount`+1, spawn at (-2.5, -1.0, -0.5) (818), answer 3.2 |
| RESERVED (`Connected=False`) | tick packet with this id from the same IP | PLAYING, chat "has joined" (868-871) |
| | no counted tick for `autodisconnect time` (1383) | FREE, chat "timed out." |
| | **`connected` again from the same IP and port** | a **second** slot is taken (786 only handles `Connected`); the old one is a ghost until its timeout |
| PLAYING | `connected` again from the same IP and port | `giveID=-1` (786): the "full" path of 3.3 |
| | `disconnect`, kick, or timeout | FREE |

- Limits: 31 clients + host. Slot 32 is refused (server.bb:793). Arrays have 61 slots (114), the client reads 32.
- Reserved slots count in `PlayerCount`, so the server's counter runs (server.bb:1398) before anybody is in.
- Reserved slots and ghosts are in **every state packet** (server.bb:932-934 test only Null). Clients show them as players who stand
  at the spawn (1422-1423). The packet has no "is loading" mark.
- The port is stored once, at join (server.bb:802). If a NAT changes the port later, input is still accepted (IP only), but
  state goes to the old port.

## 5. Timing traps

### 5.1 Lost packets, short round trip

| Lost | Effect |
|---|---|
| `connected` | new try after 3 s |
| join answer | new try after 3 s; the client gets the next id; a ghost slot stays up to 30 s |
| `map` or its answer | `ReadLine` gives "", so **`MapString` becomes ""** (server.bb:217-219); the next pass sends an empty `map`, gets the full string, the pass after that gets `1` |

### 5.2 Round trip longer than one pass: an empty level

Pass 1 sends the right map. No answer in time -> `MapString=""`. Pass 2 sends an empty `map`, then reads the late `1` of
pass 1 and leaves the loop **with `MapString=""`**. `LoadMap` then builds one single floor (server.bb:318, 390).

Model (host behaves like the original, no loss):

| Round trip | Result |
|---|---|
| 20, 150, 210 ms | correct |
| 230, 300, 420 ms | empty map + 1 stray answer |
| 450, 700, 1000 ms | empty map + 2, 3, 4 stray answers |

So with the original's answers an original client needs a round trip under about 200 ms, jitter included. Section 6.2 removes
this limit for our host. An original client on an original host over a slow link stays broken, unless our relay answers for the host.
The same happens on a LAN if the host stalls longer than one pass (an avatar mesh is loaded on every join, server.bb:813).

### 5.3 Stray answers after the loop

The in-game client reads the first 4 bytes of any datagram as the packet counter (server.bb:1406) and keeps the highest
(1413-1416).

| Stray | Read as | Effect |
|---|---|---|
| `1\r\n` | 658737 | all later state is "old" and ignored; the client ends after 30 s with "Lost connection to the server" |
| map string (`0099...`) | 960049200 | same; also the next byte `9` = 57 makes it write to `Players(56)`, which is Null (1418-1423): a crash is likely |
| join answer | same as the map string | same |

A pass that reads a duplicate join answer and is followed by a pass without a packet sets `MapString` to the 5 bytes id + cooldown.

A **duplicate join answer** does it too, even on a fast LAN: pass 1 reads the duplicate, pass 2 the `1` of pass 1, and the `1`
of pass 2 stays in the queue (model: 1 stray at every round trip from 20 to 420 ms). It needs two `connected` in the server's queue,
so a server that did not answer for over 3 s.

### 5.4 Loading time

- Server clock: starts at the join answer (server.bb:838). `map` requests do not refresh it.
- Client clock: starts when the answer arrives (server.bb:173). It is checked at the end of the first tick (1736), so
  **over 30 s of loading ends the client in its first tick**.
- Each side uses its own `autodisconnect time` from `options.ini` (server.bb:21, default 30). It is not negotiated.

## 6. What our own code should do (proposals, not decisions)

### 6.1 Our client on an original server

- Keep the first good map string; never overwrite it with "". Accept `1` only for a non-empty string.
- Check every packet: join answer = digits + CRLF + 5 bytes. Take only packets from the server's address.
- After the handshake, drop packets that are `1\r\n`, start with `0099`, or have an impossible length.
- Send one `map` at a time and wait for its answer. Do not repeat `connected` faster than 3 s: each repeat costs a ghost slot.
- The `map` step can be skipped: the server keeps no state for it (server.bb:773-780).
- **Load the level's meshes before `connected`**, or be sure to load in under 30 s. If loading is slow, tick packets sent
  during loading keep the slot (counter must grow: server.bb:873).
- Tell the kick and close messages from state packets **by size: exactly 4 bytes**.
- Send `disconnect` a few times on quit; repeats are harmless, id, IP and port must all match (server.bb:855-856).
- A trailer behind our `connected` is safe on an original server: it reads three fields, and its next read needs a new packet.

### 6.2 Our host with original clients

- One slot per IP + port. A second `connected` from a reserved slot gets the **same id** again.
- Read the whole queue first, then answer only the **last** handshake packet per address. This stops the strays of 5.3.
- **Put `1\r\n` behind the join answer** (282 bytes: map line, id, cooldown, `31 0D 0A`) and **do not answer an equal `map`
  request**. The first pass finds no packet, reads on in the join answer, gets `1` and leaves the loop with the right map
  (server.bb:216-219, 202; bbsockets.cpp:99). No round trip is needed, so no delay limit and no stray.
- Answer a **different** `map` request with the full map line + `1\r\n` (277 bytes). This repairs a client that read a duplicate.
- New model (one pass 216.7 ms, host tick 16.7 ms), 5 to 2000 ms, with and without a duplicate join answer; 5 % loss, 0 or 80 ms jitter,
  4000 runs each at 20, 150, 300, 700, 1000 ms: always the right map, 0 strays. The original's answers in the same model: 26 % good at
  150 ms + 80 ms jitter, under 1 % from 300 ms.
- This rests on the runtime source, **not tested with the original program**. Test it first. As a net, answer `1` like the original
  after about 10 `map` requests from one address.
- Full: send `KICK\r\n`. Check ids (1..31), the sender's port and rights; the original does not.

### 6.3 Packet counter

`SentMsgID` starts at 0 and grows by 1 per tick while `PlayerCount>1` (server.bb:1398). It is never reset. It is the first int of each
state packet (931). At 100000 every original client stops (1407). The loop is paced by a 60 Hz timer (game.bb:844, 1280).
- Our client on an original host survives it with the 4-byte rule.
- Our host should **start the counter at 1000000000**. Original clients accept it (only `>` is tested, 1413), it avoids
  100000 and 100001, and it stays above both stray values of 5.3. A stray map string may still crash the client.

### 6.4 Discovery and remote play

- `connected?\r\n` + byte 0 is a free ping: the original answers `versionv4.1\r\n` + byte and takes no slot (849-852).
- `map\r\n` + byte 0 returns the level without joining (773-780). Neither tells the server's name or player count.
- Broadcast to 8730 should reach an original server (it binds all addresses, bbsockets.cpp:316). Not verified.
- The client follows the address that answered (171-172). A backend can therefore listen on 8730 and answer from another port.
  This works only if the player's NAT lets that packet in (not verified).
- Original clients cannot send a room code. Free fields: the IP or host name (`gethostbyname`, bbsockets.cpp:294-301) and the name.

## 7. The map string

### 7.1 Making it (host)

- `CreateMap(210)` at game.bb:716, function at 2219. Runs for solo and for the host, not for clients.
- Seed: `SeedRnd MilliSecs()` (game.bb:402). One `Rand(500,2000)` for `AmbientTimer` comes before it (707).
- Generator: `state = A*(state mod Q) - R*(state / Q)`, `Rand` from the low 16 bits (bbmath.cpp:29-42).
- Step 1 (2290-2537): `Rand` calls put events into `FloorActions` / `FloorTimer`. The draws do not depend on solo or host.
- Step 2 (2554-2695): for `i = 0..135` a room is chosen from `FloorActions(i+1)`; for no event or `ACT_FLASH` by `Rand(0,30)` (2625).
  Each choice calls `CreateFloor` **and** adds two digits. `CreateFloor` itself draws `Rand` for the signs (2060-2096), in between:
  `Rand(700)` only above floor 40, but `Rand(6)` and `Rand(3)` for **every** floor except 0 (`And` does not short-circuit, 2091).
- The host always starts at floor 0; the sector and area options count only in solo (2542-2545). The Second Area is solo only (2697).
- `MapString` starts empty (24), is only appended to, and is never cleared. In multiplayer `CreateMap` runs once at the start;
  the second call, in `RestartGame` (5399), is reached only in solo (5480, 5531).

Format: **136 floors x 2 digits = 272 characters**, floor 0 first, no separator. It always starts `00999999999999`:
`00`, then `99` for floors 1..6 (2556-2559).

| Code | Mesh | Code | Mesh | Code | Mesh |
|---|---|---|---|---|---|
| 00 | map0 | 11 | map11 | 22 | map22 |
| 01 | map1 | 12 | map12 | 23 | map23 |
| 02 | map2 | 13 | map13 | 26 | map26 |
| 03 | map3 | 14 | map14 | 27 | map27 |
| 04 | map4 | 15 | map15 | 28 | map28 |
| 05 | map5 | 16 | map16 | 80 | elevator **or** map_elevator |
| 06 | map6 | 17 | map17 | 81 | act_maze |
| 07 | map7 | 18 | map18 | 82 | mapending |
| 08 | map8 | 19 | map19 | 83 | mapnothing |
| 09 | map9, never sent (2647) | 20 | map20 | 84 | map_a1_transition |
| 10 | map10, never sent (2649) | 21 | map21 | 85 | map_elevator_end |
| 99 | map (default) | | | other | the client uses map (server.bb:389-390) |

Fixed floors: 49 = `84`, 91 = `80` (map_elevator), 125 = `85`, 126 = `82`, 127 and 128 = `83` (2484-2499 with `i+1` at 2561).

Port: `src/game/generation.cpp` already builds this string (`plan.mapString`, `CreateMap` with the upper section). By reading, the
draws up to floor 135 are the same for a host. The host path itself was not tested. One difference: the OB-044 repair (D-195) writes
`99` for a `map12` two floors above `16`. As a host this is fine, the string is data for the client. As a client of an original
host, build `12` as sent.

### 7.2 What each side makes itself

| Thing | Host | Client | Same? |
|---|---|---|---|
| room per floor 0..135 | from the generator | from the string (server.bb:318-392) | yes, except floor 91 |
| floor 91 (`80`) | `map_elevator.x` (2621) | `elevator.x` (server.bb:388) | **no**: two different files, so walls differ |
| floor 136 | nothing | `map` (the loop runs to `Len/2`, so one too far, server.bb:318) | **no** |
| position, turn | from the floor number (2049-2054) | same function | yes |
| sign text | own `Rand` (2061-2095) | own `Rand`, own seed | **no**, only looks |
| door, label cubes | 2273-2287 | server.bb:298-312 | yes |
| floor events | all cleared to 0 (2736-2740) | all cleared (server.bb:394-397) | none in multiplayer |
| glimpses | none (718-719) | none (715) | yes |
| spawn | (-2.5, -1.0, -0.5) (805) | same (server.bb:474), server copy 818 | yes |

For our client the exact copy of the **host's** level is better: use `map_elevator` when code `80` is at floor 91, and stop at floor 135.
The server moves each player in its own world (server.bb:1194-1248), so a wall that only one side has means corrections.

## 8. Not verified

- Nothing was run: no original server, no original client, no packet capture.
- Behaviour of the real program for `Players(-1)`, `Players(56)` and a closed stream (section 3.3, 4.1, 5.3).
- Whether the shipped program was built with debug checks.
- Broadcast to an original server, NAT behaviour, and real `Flip` times (they move the 216 ms limit).

## Checked

Second pass over every line reference, against `server.bb`, `game.bb` and `bbruntime`. Corrected or added:

- Section 2: "extra bytes are ignored" was wrong for the client's confirmation loop. This also affects any trailer of ours.
- Section 6.2: the old advice (answer only the second equal request in a row) **fails**: requests alternate between the map and "",
  so there are never two equal ones in a row, and the client gives up after 51 passes even at 5 ms. Replaced by the `1\r\n` tail.
- Section 3.3: the byte after `version`; the possible third outcome of a full server (id 255).
- Section 3.6: a command line drops the rest of its packet; the id byte is trusted. Section 3.1: control characters in names.
- Section 4: Cancel right after the answer, unknown host names, a failed bind, reserved slots and ghosts in state packets.
- Section 7.1: which sign draws happen on every floor; the solo-only restart call; the OB-044 difference of our generator.
- Confirmed as written: all byte layouts and sizes of section 3, slots 1..31, the timeouts, the stray values 658737 and 960049200,
  the counter collision, 272 digits, the fixed floors, the code table, floor 91 and floor 136.
