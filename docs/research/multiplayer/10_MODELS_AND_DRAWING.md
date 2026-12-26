# 10. Other players: models, textures, animation, names, chat, 2D text

Research report, 2026-12-26. Read from the original source, the port's source and the asset tools. **Nothing was run
on a Vita.** The converter calls marked "run" were run on the host, in memory, with no file of the repository changed.
`server.bb` and `game.bb` are in `reference/original/scp087b-ee-v4.1/source/`. "Proposal" marks advice, not a fact.

## 1. Short answer

- Every other player is `mental.b3d` at scale 0.15. Only the texture says who he is. All of it is in our packs except
  `player.jpg`.
- Shipping `player.jpg` is one deleted line in `tools/assets/plan.py` plus four test numbers and three lines of code. It costs 174,792 bytes.
- The renderer already draws many instances of the mesh, each with its own texture, time and alpha: one draw call
  each.
- The hard limit is **16** animated models in a run. As a client of the original up to 31 are needed.
- A pose costs about 115 us of the simulation thread (measured before, D-140). It is spent also on models nobody sees.
- The original draws **no name over a player**. Names are only in the chat and in two lists.
- The baked fonts have ASCII and Russian. They have **no** accented Latin letters. The source font has all of them.

## 2. The original: the model

| Fact | Value | Source |
|---|---|---|
| Mesh | `LoadAnimMesh("GFX\npc\mental.b3d")`, one per player | server.bb:461, 813 |
| Parent | `Players(n)\Pivot`; the mesh is `GetChild(Pivot,1)` | server.bb:463-466, 816 |
| Scale | 0.15, set again every tick in world space | server.bb:467, 814, 1379, 1392, 1711 |
| Height | mesh = pivot y **- 0.7** | host server.bb:1380, 1391-1393; client 1476 |
| Turn | pivot yaw only; pitch is never sent | server.bb:1199, 1464, 1477 |
| Radius of the pivot | `ColliderXRadius, ColliderYRadius` | server.bb:465, 819 |
| Client: how many | 32 made at join (0-31), alpha 0, x = -200.5 | server.bb:459-472 |
| Client: own slot | also has a model; it is never moved by packets | server.bb:459, 1465 |
| Client: absent slot | pivot moved to 0, 100, 0 | server.bb:1658-1663 |
| Host | one per player when he joins; host has no model (his pivot is `collider`) | server.bb:576, 798-820 |
| Freed | kick 754-755, time-out 1384-1385 | server.bb |

The enemies of the solo game put the same mesh elsewhere: `ny-0.05` at creation (game.bb:2023). Do not reuse that
offset.

### Texture per character

| `PlayingAs` | Name | Texture | Loaded | Acts | Chat colour |
|---|---|---|---|---|---|
| 0 | Class D | `GFX\npc\player.jpg` | server.bb:117, 458, 799, 1480 | 0 | 255, 255, 0 |
| 1 | Mental | `mental` = `mental.jpg` | game.bb:625 | FLASH 3, WALK 4, RUN 34, DARKNESS 21 | 255, 100, 100 |
| 2 | Redmist | `tex173` = `173.jpg` | game.bb:626 | 173 11, FLASH_2 47, BEHIND 23 | 255, 100, 100 |
| 3 | Eyekiller | `eyekiller.jpg` | game.bb:627 | BLUR 28 | 255, 100, 100 |

- Constants: server.bb:8-11. Act to skin: server.bb:714-730. Colours: server.bb:681-698, 912-929. Act numbers:
  game.bb:507-513.
- The act does not travel as a skin. The state packet has character and act as two bytes (server.bb:1426, 1431).
- A client changes the texture only when the character changes (server.bb:1479-1495).
- `player.jpg` is an orange suit with "CLASS D" on it (looked at). 567 x 567, the same UV layout as `mental.jpg`.
- `LoadTexture` runs again on each change (server.bb:716, 746, 1480). A leak in the original. We need one texture.

### Visibility

`VisibilityTimer` of the monster: above 0 = appeared, 0 = just changed, below 0 = hidden.

| Viewer | Monster, timer < 0 | Monster, timer >= 0 | Class D | Source |
|---|---|---|---|---|
| Class D | alpha 0.0 (not drawn) | 1.0 | 1.0 | server.bb:1789-1799 |
| Monster | alpha **0.4** | 1.0 | 1.0 | server.bb:1775-1787 |

- The client's packet code also sets 0.5 (server.bb:1496-1504). The block above runs later in the same pass and wins.
  Port only it.
- The host loop starts at 1, the client loop at 0: `i=(PlayState=GAME_SERVER)` (server.bb:1775, 1791).
- The original hides nothing on the wire. A hidden monster's position reaches every client.
- `EntityFX 8` (no fog) is set on the model for the acts FLASH_2, 173, BEHIND, BLUR while shown and within 8.0 (host
  server.bb:1279-1283, 1312-1328; client 1596-1600, 1631-1648).
- It is cleared only on the tick with timer = 1, and for BLUR never. A monster that skips that tick, or did BLUR,
  keeps glowing through the fog. Quirk (log it as OB if it is ported).

### Animation (time per tick, 60 Hz)

`mental.b3d` has 305 frames (read from its ANIM chunk). `SetAnimTime` is modulo 305, so 301 is a real frame.

| State | Host | Client |
|---|---|---|
| Any of the 4 keys | `t += 0.2 * speedMult`; `t >= 14` gives 1 (server.bb:1202-1207) | `t += 0.2`, or `0.34` with shift; same wrap (1692-1699) |
| No key, act 173 shown | `Animate2(205, 299, 0.08)` (1229-1230) | same (1701-1702) |
| No key, act BLUR shown | `Animate2(205, 299, 0.08)` (1229) | **stands at 301** (1701-1704) |
| No key, else | `t = 301` (`AnimStandTime`, server.bb:52, 1233) | same (1704) |
| Dead | `301 -> 166`, then `t = clamp(t + 0.1, 166, 173)` (1368-1369) | same (1708-1709) |

- `speedMult` on the host: 1; 2 hidden monster; 1.7 sprint; 3 the redmist acts with shift; 0.5 DARKNESS
  (server.bb:1038-1058).
- The host steps the animation once per **received input step**, inside the input loop (1194-1264), not once per tick.
- Walking backwards plays the walk forwards. The reverse version is commented out (server.bb:1218-1225).
- The fall takes 70 ticks (7 / 0.1). The host puts the player back when `KillTimer` passes 95 (server.bb:1343).
- Death while idling at 205-299 jumps to 173 at once, without the fall (result of the clamp).
- `Animate2` (game.bb:2186-2190) is ported: `src/game/animate2.h`.
- The walk time is local to each machine. It is **not** in the packet. Two screens show different steps.

For our own wire (states at 20 a second): keep the clock local. Drive it from keys, shift, act, dead. No byte is
needed.

## 3. The original: 2D

All of it uses `font1` = `LoadFont("GFX\Courier.ttf", 18)` (game.bb:392, 1303). The file is missing, so Windows chose
a font. The original's sums assume **10 px** a character (game.bb:1329, 1835). Our baked HUD font is **9 px** wide, 18
high (run).

### Chat

| Item | Value | Source |
|---|---|---|
| Line | x 5, y = `GraphicsHeight - 20*n + 20*k`; `n` = shown lines, `k` = 0.. from the oldest | server.bb:2095-2101, 2142-2144 |
| Chat open | everything 25 px higher | server.bb:2096 |
| Shadow | black, +1, +1, drawn first | server.bb:2132-2133 |
| Life | 15,000 ms; paused or chat open: all stored lines are shown | server.bb:2045, 2098 |
| Fade | last 3,000 ms: colour times rest / 3000, to black, not to transparent | server.bb:2134-2138 |
| Stored | 20 messages | server.bb:2058-2061 |
| Length | over 200: `Left(188) + "- [REDACTED]"`; typed text at most 100 | server.bb:2047-2049; game.bb:1334 |
| Input box | x 0, y height-22, 22 high, 130 wide, +10 per character after 12 | game.bb:1325-1332 |
| Box look | white frame 2 px, black inside, white text at x+2, caret 2 x 12, 400 ms on / 400 off | game.bb:5774-5800 |
| Open / send | Enter (key 28); no movement while open | game.bb:1308-1323, 1124 |
| Form | `Name: text` in the sender's colour | game.bb:1314; server.bb:768 |

- **No wrap.** 960 / 9 = 106 characters fit. Name 12 + `: ` + 100 = 114 do not. Proposal: wrap ours (presentation).
- Host quirk 1: it draws the black shadow of messages that are not for it (server.bb:2109-2110 stand before the test
  at 2111) and counts them in `n`, so there is an empty row at the bottom.
- Host quirk 2: the count at 2052-2057 skips messages the host can see (`-1 + 1`). They are never deleted. The list
  grows without end. Our host must use a fixed ring.

Colours of system lines: joined, left 255,255,0 (server.bb:860, 869); kick, time-out, fall, lost connection 255,0,0
(757, 1386, 1242, 1738); killed 255,100,0 (1083, 1922); promoted 0,255,0 and demoted 255,0,0 (1548-1550); scare hints
150,50,50 (622, 633, 654); teleported 100,0,100 (game.bb:1519).

### Player list and panels

| Item | Layout | Source |
|---|---|---|
| Tab list (held) | x = w/2 - 100, 200 wide, y = h/2 - 12.5 * players, 25 px per row | game.bb:1807-1812, 1837 |
| Tab row | name only, x = w/2 - 5 - len*5, +3 px down; the floor is commented out | game.bb:1835-1836 |
| Row colour = **right** | Class D 255,255,0; Monster 255,100,100; Admin 0,0,255; Host 100,255,255 | game.bb:1824-1833 |
| Panel box (paused) | 400 x 400 centred; more than 15 players: +13 px up and down for each | game.bb:1420-1429 |
| Who sees the panel | Admin, Monster, Host | game.bb:1420 |
| Tab buttons | PLAYERS, RIGHTS (admin, host), ACTS: 90 x 40, right of the box | game.bb:1433-1455 |
| Tab PLAYERS | name, `Floor n`, buttons TP (50 x 25) and Kick (80 x 25), 25 px rows | game.bb:1457-1537 |
| Tab RIGHTS | Admin (host only) / Monster / Class D | game.bb:1537-1605 |
| Tab ACTS | 8 act buttons 120 x 25, "Become a Monster / Class D" 200 x 80, help text from y 370, 20 px lines | game.bb:1607-1788 |
| Connection trouble | red, 5,5 and 5,25, after 5 s of silence | game.bb:1338-1347 |

- Button captions: Flash, Walk, Run, Flash 2, DLAM, Behind, Blur, Darkness. "DLAM" is "Don't Look At Me" (act 173).
- The act buttons are locked while `Act = 0` or `VisibilityTimer > 0` (game.bb:1617).
- On 544 px the Tab list is taller than the screen from 22 players, and the panel from 21 (400 + 26 * 6 = 556).
  Proposal: scroll.
- **`SpookTimer` draws nothing.** It is only set and counted down (server.bb:1670, 1898). `game.bb` never reads it.
- The name box shows 12 characters (game.bb:213-218). A host accepts any length (server.bb:839). Cut names when
  drawing.

## 4. What we already have

| Asset | Pack entry (`game.pak`) | Size | Handle |
|---|---|---|---|
| Mesh | `gfx/npc/mental.b3d.h` | 3,348 vertices, 5,412 triangles, 1 surface, 36 objects; 126,216 B VRAM | `res.mentalMesh`, `mentalSkin`, `mentalGeometry` |
| Mental | `gfx/npc/mental.jpg.t9` | 512 x 512 DXT1, 10 mips, 174,792 B | `res.mental` |
| Redmist | `gfx/npc/173.jpg.t9` | same | `res.tex173` |
| Eyekiller | `gfx/npc/eyekiller.jpg.t9` | same | `res.eyekiller` |
| Class D | **missing** | would be the same (run) | - |

Handles: `src/game/resources.cpp:42-46, 57-64`. Nothing of this lies in `assets/`: converted media come out of
`reference/` at build time (docs/ASSETS.md, D-121).

### The texture pipeline

1. `tools/asset_inventory.py` scans the code for loaded files. `player.jpg` is found through game.bb:1596.
2. `tools/assets/plan.py` `build_plan` drops what is in `NOT_SHIPPED` (lines 20-27). `player.jpg` is line 26.
3. `tools/assets/uses.py` reads the flags from the call: 1 | 9 = 9, hence the name `.t9`.
4. `tools/assets/textures.py`, `resize.py`, `dxt.py`: 567 becomes 512, DXT1, mips.
5. `tools/assets/cache.py` hashes inputs **and** the converter code. An edit of `plan.py` rebuilds by itself. No
   version bump.
6. The engine loads every texture entry of the pack. `player.jpg` is then loaded in solo too (from 08_INTEGRATION.md;
   not run).

### How to add `player.jpg`

Checked on the host with the exclusion lifted in memory: the plan gives one more item, pack `game`, use `game.bb:1596
LoadTexture` flags 9, and `textures.convert_file` gives `gfx/npc/player.jpg.t9`, 512 x 512, DXT1, 10 mips, 174,792
bytes.

| File | Change |
|---|---|
| `tools/assets/plan.py:26` | delete the line `'gfx/npc/player.jpg', ...` |
| `src/game/resources.h:35` | add `playerTex` |
| `src/game/resources.cpp:46` | `out.playerTex = MakeTexture(set, scene, "gfx/npc/player.jpg.t9", log, m); // server.bb:117` |
| `tests/test_assets.py:217-228` | total 205 -> **206**, excluded 9 -> **8**, and the comment |
| `tests/test_textures.py:611-612` | dxt1 40 -> **41**, rows 44 -> **45** |
| `docs/ASSETS.md:82, 176` and counts | text |
| `docs/DECISIONS.md:360`, `IMPLEMENTATION_PLAN.md:586` | new decision: D-104 and section 13 said "not shipped" |
| `docs/LICENCE_REPORT.md:282`, table at 262-266 | new row, see below |

```bash
python3 -m unittest tests.test_assets tests.test_textures tests.test_pipeline tests.test_assets_cache -v
python3 tools/assets build --out build/assets     # needs ffmpeg; build.sh does it anyway
python3 tools/assets verify --out build/assets
```

Other tests may hold counts too. Not verified: the suite was not run with the change. `MakeTexture` counts a missing
entry, and the run then refuses to start (D-015). So ship code and pack together. Scene textures: at most 64
(`scene.h:41`); `resources.cpp` makes about 20. One more fits.

**Licence.** `player.jpg` was "not examined" (LICENCE_REPORT.md:282). It is painted on the `mental` layout, with a
photographed eye, head and boots. Source unknown: the same class as `clothwander` and `unknown`
(LICENCE_REPORT.md:264, "unconfirmed"). The owner should confirm it before a release. This does not block the code.

## 5. Drawing many of them

| Step | Where | Fact |
|---|---|---|
| Make | `SceneHost::LoadMentalMesh`, scene_host.h:64-73 | shared mesh and skeleton, own animator, own brush |
| Texture, alpha, FX | `EntityTexture`, `EntityAlpha`, `EntityFX`, scene.h | per entity; alpha <= 0 is not published (scene.cpp:845) |
| Pose | `Scene::Publish`, scene.cpp:861-877 | one 36-matrix palette per **published** model, simulation thread |
| Draw | `DrawUnit`, scene_renderer.cpp:847-880 | `world_skinned`, 108 float4 of uniforms, 1 draw call |
| Half visible | scene_renderer.cpp:1259-1277 | queue sorted far to near, no depth write |

So 0.4 works today. The far limbs show through the near ones, as in Blitz (depth is tested, not written).

### Limits

| Limit | Now | Need | Raise to 32 costs |
|---|---|---|---|
| `kMaxSkinned` (snapshot.h:25), palettes | 16 | up to 31 | 16 x 1,728 B x 3 snapshots = 82,944 B |
| `kMaxAnimInstances` (scene.h:46) = the same | 16 | up to 31 | about 28 KiB (estimate) |
| `kMaxEntities` 1,024 (scene.h:40) | about 400 used | + 62 | 0 |
| `kMaxItems` 512 (snapshot.h:19) | - | + 31 | 0 |
| `kMaxPendingUnits` 1,024 (scene_renderer.cpp:181) | - | + 31 | 0 |

- Our own host has 8 places (DESIGN.md), so 7 models: **fits in 16 unchanged**. Multiplayer runs no floor events
  (game.bb:1209-1212), so no enemies take a place.
- Full pool: `LoadAnimMesh` returns `kNoEntity`. A player must then stay logical (pivot only), never crash.
- Proposal: change the one constant to 32. Then every server works. `tests/test_anim.py:429` has the number 16 in it
  twice.
- Else: make models only for connected players and give the 16 to the nearest. More code, same result. Not worth it
  for 110 KiB.
- Free the models when the session ends (`FreeEntity` of the host, which tells the audio first; scene_host.h:75-78).

### Cost

- Measured before on the owner's Vita: 7 instances = 0.91 ms a tick, about **115 us a pose** (DECISIONS.md D-140,
  hardware result).
- 7 models: about 0.8 ms. 31 models: about **3.6 ms** of a 16.7 ms tick (estimate from that number).
- Two wastes, both easy to remove:
  1. `SetAnimTime` marks the pose stale even when the time is the same (anim_instance.cpp:105-111). A standing player
     (`301` every tick) is rebuilt every tick. Do not call it when `AnimTime` is already 301, or test for equal
     inside.
  2. The pose is built before the renderer culls. A player 20 floors away costs the same. Only floors use
     `SetRenderCulled` today (floor_stack.cpp:254). Call it for the model when it is out of reach.
- Reach: Class D has fog to 2.8, a monster sees to 20 with fog to 30 (server.bb:2150-2172). A floor is 2.0 high. An
  `EntityFX 8` model ignores fog: use the camera range (20) for it, not the fog distance.
- Triangles: 31 x 5,412 = 168 k if all are on screen. GPU time not measured. It needs 31 players in one corridor.
- Texture binds: at most 4 textures. No batching is possible or needed (one palette per draw).

### Placing the models (order)

Set position, yaw, texture, alpha and time before `PublishFrame` (run.cpp:367-381). The later value wins, once per
tick. For our own wire, interpolate the **mesh**, and keep the pivot (collision, picks) on the state the logic uses.

## 6. 2D text in the port

| Font | Entry | Cell | Advance | Glyphs now | Atlas |
|---|---|---|---|---|---|
| HUD | `gfx/courier.ttf.f18` | 18 | 9 | ASCII 32-126, Russian, 3 buttons = 164 | 128 x 256 |
| Menu small | `gfx/menu.ttf.f24` | 24 | 12 | ASCII, Russian, 9 signs, 10 buttons = 181 | 128 x 512 |
| Menu large | `gfx/menu.ttf.f30` | 30 | 16 | same | 128 x 512 |
| Sign | `gfx/pretext.ttf.f128` | 128 | varies | ASCII 32-122, no Russian | do not use |

- In the run, on the render thread: `draw2d::SetFont`, `Color`, `Text(x, y, s, centreX, centreY)`, `StringWidth`,
  `Rect` (draw2d.h). This is Blitz's `Text`, so the original's numbers go in as they are. `GraphicsWidth` 960,
  `GraphicsHeight` 544 (layout.h:20-21).
- Hook: `RunOverlay::Draw(const RunHud &)` (run_overlay.cpp:170). `RunHud` is plain data, copied once per tick
  (run_hud.h:1-5). Add the chat lines, list and tags there as fixed `char` arrays. No pointers into the session.
- In menus, on the simulation thread: `ui::DrawList::Text` with `ui::FontSet::Width` and `ui::Wrap` (draw_list.h,
  font_set.h). Limits: 200 commands, 6,144 bytes; wrap 6 lines of 191 bytes. 32 rows with buttons can pass 200
  commands. A scrolling list avoids it.
- Measuring is a sum of advances. The font table is in RAM and constant, so both threads may measure.
- Draw calls: one per string, or one per run of equal font and colour inside a `painter::TextBatch` (painter.h:14-16,
  36-48), up to 1,024 glyphs.
- Black text comes out as 0,0,16, as in Blitz (draw2d.h). The 2D layer lies over the blur and the display gamma.
- `draw2d::Color` takes no alpha. The chat fades to black, so none is needed.

### Which characters

| Need | HUD 18 | Menu 24 / 30 | Source font (Liberation Mono) |
|---|---|---|---|
| ASCII | yes | yes | yes |
| Russian letters with Ё ё | yes | yes | yes |
| Latin-1 letters (ä ö å é ñ ß) | **no** | **no** | yes, all |
| Rest of cp1252 (€ „ “ ” ™) | no | a few | yes, all |
| Rest of cp1251 (Ukrainian, Belarusian, Serbian) | no | no | yes, all |

An unknown character draws as a **space** (`DEFAULT_CHAR` 32, tools/assets/fonts.py:37). It does not crash. The name
just has holes.

Cost of adding them, run with the real converter (entry bytes, atlas):

| Font | Now | + cp1252 | + cp1252 + cp1251 |
|---|---|---|---|
| HUD 18 | 35,440, 128 x 256 | 70,176, 128 x 512 | **70,640**, 128 x 512, 316 glyphs |
| Menu 24 | 68,480, 128 x 512 | 70,304, 128 x 512 | **70,752**, 128 x 512, 323 glyphs |
| Menu 30 | 68,480, 128 x 512 | 135,840, 128 x 1024 | 136,288, 128 x 1024 |

Proposal: cp1252 at least; with cp1251 the atlases stay the same size. All of both for all three, about **+105 KB** in
total. Change `EXTRA_CHARS` in `tools/assets/fonts.py:107-108`. `tests/test_fonts.py:759` (128, 256, 164) and the menu
glyph test near line 666 change with it.

### Code pages: a trap

- The engine's text is UTF-8. A byte that is not valid UTF-8 is read as the code of the same number
  (`src/core/utf8.h`), so Latin-1.
- The original sends **raw Windows bytes**. `rInput` appends `Chr(GetKey())` (game.bb:5755-5772). There is no code
  page on the wire.
- A Russian PC sends cp1251, a western one cp1252. The bytes are the same numbers: `0xE4` is `д` or `ä`.
- Some cp1251 pairs are valid UTF-8 by chance (a byte C2-DF, then 80-BF). Raw bytes must never reach `Text`.
- `src/net/text_1252.h` (new on this branch, being written while this report was) fixes the rule: the wire is cp1252,
  Cyrillic is sent as Latin letters, control characters are dropped. Then cp1252 is what the fonts need for the
  classic wire. `ee_wire` carries UTF-8.
- What it leaves open: a **Russian PC player** sends cp1251. His text arrives as accented Latin (`Привет` becomes
  `Ïðèâåò`). That can be read only with a second table and a choice (our language setting is Russian, or a per-host
  setting). A design question.
- A line end inside a name or a chat line breaks `WriteLine`.
- Length limits count characters in the original. In UTF-8 a Russian letter has 2 bytes. Size buffers for it: name 12
  -> 25 bytes, chat line 200 -> 601 bytes (3 bytes for `€`), 20 lines = 12 KB.

## 7. Name tags in the world

**The original has none** (no `CameraProject` in either file). A tag is an addition of the port. It needs the owner's
yes and a `DEVIATION`. It also changes the game: a tag shows where a player is in the dark. Proposal: a setting, off
with an original server.

The cheap way: project one point and draw 2D text.

```
c  = inverse(camera world transform) * (x, pivotY + h, z)   ; camera looks along +z, y up
if c.z < 0.1 : skip
k  = 362.667 * zoom                                         ; 272 * 4/3
sx = 480 + k * c.x / c.z        sy = 272 - k * c.y / c.z
Text(round(sx), round(sy) - 18, name, True, False)
```

- `k` follows from the frustum of D-117: the height is `near * 2 / zoom * 600 / 800`, the width that times 960 / 544
  (camera.h:12-17). So 272 / (0.75 / zoom) = 362.667 * zoom, for x and y alike. Calculated by hand, not tested.
- `zoom` moves all the time in the game (`1 + Abs(ZoomTimer / 3000)`, game.bb:1205). Read `scene.Camera(id)->zoom`. Do
  not assume 1.
- `h` = **0.82**: the head is 1.44 over the mesh origin when standing (frame 301; 1.37-1.44 walking), so 0.74 over the
  pivot, plus a gap. Calculated with `tests/skin_pose.py` from the converted mesh. The dead body lies up to 2.3 behind
  the pivot (frame 173).
- Do it on the simulation thread, next to `PublishFrame`, and store `sx, sy, name, colour` in `RunHud`. The scene
  snapshot and `RunHud` are two buffers. A tag can be one tick off its model. If that is visible, do the sum in the
  overlay from the snapshot's camera.

Who gets one, cheapest test first:

1. Connected, not me, alive, and drawn at alpha 1. **Never** a hidden monster for a Class D. Better: never a monster
   at all.
2. Distance below 2.8 for a Class D (behind that the fog is black).
3. In front, and inside the screen.
4. Not behind a wall: `EntityVisible(collider, pivot)` (world.h:138). This one is dear (DECISIONS.md D-163). Test one
   player per tick in turn and keep the answer. With 7 players that is an answer 7 ticks old at most.

Drawing: open a `TextBatch`; all shadows in black; then the names grouped by colour. **2 to 3 draw calls** for any
number of players. No depth test, no size change with distance: 18 px, sharp. `CanvasText` (the floor signs) is not
usable: 12 glyphs, cube faces (canvas_text.h:25).

## 8. Open points

| Point | State |
|---|---|
| 31 models in one view: GPU time | not measured |
| Licence of `player.jpg` | owner |
| Name tags yes / no | owner (addition to the game) |
| What a Windows PC used for the missing `Courier.ttf` | not known; 10 px is what the source assumes |
| Tests with `player.jpg` shipped or wider fonts | not run |
| Room for a list of 32 on 544 px | needs a scrolling page; design |
