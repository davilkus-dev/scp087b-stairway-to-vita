# Multiplayer: the design (D-200 to D-203, Proposed)

Working document of the branch `claude/multiplayer`. The original's wire format and state machines are in
[MULTIPLAYER_PROTOCOL.md](../MULTIPLAYER_PROTOCOL.md) and the numbered reports next to this file.

## What the original's multiplayer is

Up to 32 players walk the same 136 floors (one map string of 272 digits from the host). In multiplayer the original runs
**no** floor events, no enemies, no glimpses, no intro and no ending (`game.bb:715-720, 1209, 1264, 2736-2740`): the danger is
another player. A player with the right "monster", "admin" or "host" may become a monster with one of eight acts, scare
(right click) and kill (left click). The host simulates everybody from their key history; a client predicts itself and is
put back when it differs by more than 0.3. From floor 100 on a player is put back to the start. We rebuild exactly that.

## Layers

```
app/screens, app/mp_*          menus, lobby, chat, player list, errors (EN/RU)
game/multiplayer/              the session: a port of UpdateServer and its helpers, on net::messages structs only
  update_server.h                function templates over a Host (Blitz commands), like player_loop.h, so the same source
                                 is compared with the original text on the host computer
  session.*                      joining, slots, codec per peer, timers, chat, commands, repairs, balance
net/                           portable C++17, no Vita header, no allocation after construction
  transport.h  messages.h        the two contracts
  blitz_stream.*                 a UDP message as Blitz3D writes and reads it (WriteLine, WriteByte, ... past the end: 0)
  classic_wire.*                 the original's messages <-> messages.h, byte for byte
  ee_wire.*                      our own compact messages <-> messages.h, every field checked
  relay_wire.* relay_transport.* the online server's protocol and its client side (a Transport over a Transport)
  virtual_net.*                  tests only: loss, delay, reordering, duplicates, a virtual clock
platform/net_*                 sockets, ad-hoc, the radio's state, the system keyboard (the only place with <psp2/...>)
server/                        the online server (C++17, one static program): cookies, rooms, codes, relay
```

- **One session logic, two codecs.** The host picks the codec per player, the client per host. The simulation, the
  chat, the rights and the acts are one implementation (D-015: this is not a fallback, an original game cannot read ours).
- **The host player simulates, everywhere.** Online too: the server only makes rooms and passes datagrams on. It then
  needs no maps and no collision, costs almost nothing per room, and there is one simulation instead of two. The price:
  the host player is trusted, as in the original, and the session ends when the host leaves.

## Joining and telling our own game from the original

The first message is the original's own (`"connected" + "v4.1"`, a byte, the name; `server.bb:127-129`) with a **trailer**
behind it: `53 32 56 31` ("S2V1"), protocol (1 byte), capabilities (2), nonce (4), little-endian. An original server
reads the three fields and throws the rest of the datagram away at its next `RecvUDPMsg`. An original server answers map, slot,
cooldown; our host answers the same three fields with a trailer: `S2V1`, protocol, capabilities, the nonce again, a random
connection number (4), a balance byte. An original client reads only its three fields.

- No trailer in the answer: the host is an original. The client uses the classic wire, the classic balance, and only the
  repairs marked safe with an original server.
- No trailer in the request: the client is an original. The host uses the classic wire for this slot, and the repairs and
  numbers not safe with an original client are off for the whole session from the moment one is in it.
- Both trailers: our wire, all repairs, the host's balance.
- A different protocol number: the reply is the original's version answer; the menu says who needs the update.

An unknown peer is therefore never sent anything the original does not send, except bytes behind the end of a message it
has finished reading.

**Finding a game on the LAN.** Broadcast to port 8730: `"connected?"` CR LF, a 0 byte, an empty line, and our trailer. An
original server answers every wrong version with `"version" + "v4.1"` (`server.bb:848-851`) and makes no slot. Our host
answers the same with a trailer and its name, players and slots. Both therefore show up in the list.

## Our own wire (`ee_wire`)

Little-endian, every packet at most 1200 bytes. Header: `EB`, protocol, type, connection (4), sequence (2). A packet with a wrong
connection number, a bad length, an unknown type, bytes left over or a value out of range is dropped whole.

- **Rate:** the simulation stays at 60 ticks a second; packets go at **20 a second** (every third tick). Walking speed is
  0.02 per tick, so 3 ticks are 6 cm; monsters appear for at least 30 ticks. Each input packet carries the last 15 ticks
  (keys run together, yaw as 16 bits), so four lost packets in a row lose no input.
- **State:** per player present, keys, character, rights, act, dead, flying, visibility timer, spooks, position (3 floats),
  yaw (16 bits), last applied input. Names, chat lines and commands go on a small reliable list (numbered, sent again
  until acknowledged, at most 32 waiting).
- Other players are drawn 100 ms behind and in between two states; the own player is predicted as in the original.

## Limits

Our host offers 8 places (`kMaxHostedPlayers`): each remote player costs a collision sweep per tick on the Vita (not
measured yet). As a client we handle the original's 32.

## Compatibility switches

`game/multiplayer/repairs.h`: one flag per repaired bug and one row per balance number, each with its verdict for an original
server and an original client, and a function that gives the set for a session. The table in
[MULTIPLAYER_PROTOCOL.md](../MULTIPLAYER_PROTOCOL.md) has the same rows.

## Never

No multiplayer run is saved or counted in the statistics. No network call blocks a tick or a frame. No allocation per
tick. No solo code path changes its result.
