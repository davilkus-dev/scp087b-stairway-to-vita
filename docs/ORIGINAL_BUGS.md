# Bugs of the original game

Policy: D-127. Obvious, unintended bugs of SCP-087-B EE v4.1 found while porting. Each one is
ported **as it is** and marked `// ORIGINAL-BUG(OB-xxx)` in our code. At the end of the port they
are fixed in one pass, and the owner tests every fix for faithfulness. Deliberate quirks are not
bugs: they are listed at the end so nobody "fixes" them.

Line numbers are in `reference/original/scp087b-ee-v4.1/source/*.bb` after decoding cp1252 and
stripping `\r`. Every entry below was checked against that source and, where it matters, the
Blitz3D runtime in `reference/blitz3d/`, on 2026-12-02. Sources: the owner, the maintainer's own
reading, and reports from three earlier sessions (claims that did not hold are noted).

## Bugs in code the port uses

| ID | Where | What is wrong | Effect | Proposed fix at the end | Status |
|---|---|---|---|---|---|
| OB-001 | `game.bb:44` | `GetINIInt("options.ini","opt)ons","fullscreen")`: typo in the section name, so this read always misses. Line 363 reads it correctly later. | The PC launcher shows the wrong window mode at start. | None: the Vita has no window mode and `options.ini` is replaced (D-014). | Nothing to repair in the port: no window mode, no `options.ini` (D-014); the misread was not carried over (D-184) |
| OB-002 | `bumpmapping.bb` (included at `game.bb:480`) | A bump-mapping and light renderer (`InitBump`, which calls `LoadLightBox` and `RenderLight`) is included but `InitBump` is never called, not even in a comment. `GFX/bump.jpg` and `GFX/brickwallbump.jpg` ship unused. The file starts with `; This is an test.` | No bump mapping in the game. | The owner reports the feature was meant to be on: restore it at the end as a baked shader effect (D-101), then ship the two textures. Which surfaces and lights it was meant for is unknown; needs a design and the owner's test. (Earlier sessions advised keeping it off as unfinished; the owner decides.) | **Fixed (D-183), passed on the Vita 2026-12-22 (PR #102).** Relief on both brick walls (`world_ffp_bump`). The owner finds it barely visible: TODO.md A19 |
| OB-003 | `game.bb:664` | `ScaleSprite(Vignette, Max(GraphicWidth / 1240.0, 1.0), Max(GraphicHeight / 960.0 * 0.8, 0.8))`: `GraphicWidth` / `GraphicHeight` are undeclared (one character off `GraphicsWidth()`; line 738 spells it right), so they are 0. | The vignette is always 1.0 x 0.8 and never grows with the resolution. This is most likely the "one character off" camera bug the owner remembers: no field-of-view typo exists in the `CameraZoom` code (`game.bb:1205`, `4223`, `4368`). | `GraphicsWidth()` / `GraphicsHeight()`. At the Vita's 960x544 both `Max` calls still give 1.0 and 0.8, so the fix changes nothing on screen; the widescreen vignette widening (plan §7.5) is a separate presentation change. | **Fixed (D-184), passed on the Vita 2026-12-22 (PR #102).** The formula uses the real screen size; still 1.0 x 0.8 at 960x544 |
| OB-004 | `game.bb:730` | `If introskip = False ...`: `introskip` is undeclared; the option is `skipintro` (line 49, used at 761). | Intro sounds and images are loaded even when the intro is skipped. The intro itself is skipped correctly (line 761). | `skipintro`. The port preloads the game set anyway (plan §14), so nothing visible changes. | **Fixed (D-183), passed on the Vita 2026-12-22 (PR #102).** Intro pictures and voices are not loaded while Skip intro is on |
| OB-005 | `game.bb:4369` | `TurnEntity(camera,Rand(-0.3,0.3),Rand(-0.3,0.3),Rand(-0.3,0.3))`: `Rand` takes integers (`bbmath.cpp:39-42`), so both bounds become 0. | The ending camera shake turns by 0 on every axis; the three calls still advance the RNG. | `Rnd(-0.3,0.3)`: still one RNG draw per call, so the random sequence and everything seeded after it stay the same. Owner checks the look. | **Fixed (D-180), passed on the Vita 2026-12-22 (PR #102).** `Rnd(-0.3,0.3)`, the same draws |
| OB-006 | `game.bb:4312`, `dreamfilter.bb:35-36` | `UpdateBlur(camera)` passes the camera **handle** where `UpdateBlur(power#)` expects the blur opacity; it goes straight into `EntityAlpha`. Every other call passes 0.4-1.0. | During the ending (floor timer below 5620) the blur overlay gets an alpha of 1 or more (`brush.cpp:104-108`), so the feedback trail is fully opaque. What that looked like on PC is unverified. | Use a deliberate strength (probably the surrounding `0.7+(BlurTimer/1000.0)` or similar); compare with the original on PC before choosing. | **Fixed (D-180), passed on the Vita 2026-12-22 (PR #102).** The blur power is `0.7+(BlurTimer/1000.0)` = 0.9 |
| OB-007 | `game.bb:1271` | `If FrameLimit > 0 Or FrameLimit < 255` is true for every value. | None: `WaitTimer` runs every loop, which is what the game needs; 30/45/60 are handled at 986-995. | None, or remove the misleading condition. | Nothing to repair in the port: the condition was not carried over; pacing is `core::FixedTick` (D-010, D-184) |
| OB-011 | `game.bb:557-558`, `585-586`, `3371-3372`, `3417-3418` | `dontlook.ogg` and `dontlook_reverb.ogg` are loaded twice: 2D (`DontlookSFX`, `DontlookSFXReverb`) and 3D (`SoundSFX`, `SoundSFXReverb`, declared together with `SoundChannel` / `SoundChannelReverb`). The `EmitSound` calls use the 2D copies, so the 3D ones are never played. | The red-mist voice is not positioned in 3D; the game only fades it by distance (`3373-3376`, `3419-3422`). | Emit `SoundSFX` / `SoundSFXReverb` at 3371-3372 and 3417-3418 (the names and their channel globals point there); check the distance fades still sound right. Owner tests. The 3D entries already ship (D-128). | **Fixed (D-181), passed on the Vita 2026-12-22 (PR #102).** The 3D copies are emitted, panned only (the game's distance curves stay the only fade) |
| OB-012 | `EntityInView` (22 calls: buttons, enemies, sounds), `bbblitz3d.cpp:1009-1019`; D-117 | Not a bug of the PC game but of the port's widescreen view: the render camera shows 16:9 (the original vertical FOV, wider sides, D-117), while game logic keeps the original 4:3 frustum so every trigger fires as on PC at 800x600. | Something at the left or right edge of the Vita screen can be visible to the player but "not in view" for the game (e.g. an enemy that reacts to being looked at). | Decide at the end, with the owner's test, whether the logic frustum should match the 16:9 view. That changes trigger timing (gameplay), so it is a deliberate fidelity choice, not a silent fix. Until then: port with the 4:3 logic frustum (plan §7.4). | **Fixed (D-182), passed on the Vita 2026-12-22 (PR #102).** `EntityInView` uses the drawn 16:9 frustum: 19 of the 22 calls can fire sooner, 3 later |
| OB-013 | `game.bb:781` | The second intro loop draws `introimg(i)` but centres it with `ImageWidth(introimg(4-i))` / `ImageHeight(introimg(4-i))` (the loop at 769 uses `4-i` for both). Found in M3 step 3.5 while reading the 2D calls. | None while the five intro pictures have the same size, which they have (1920 x 1080, scaled alike at 738). | Use `introimg(i)` for the size too. | **Fixed (D-184), passed on the Vita 2026-12-22 (PR #102).** `introimg(i)`'s own size; no visible change |
| OB-014 | `game.bb:4165`, `4863`, `4869`, `4872` (plus `loudstepsound` at 4547: that one is emitted) | Sounds loaded with `Load3DSound` (`AmbientSFX(i)` at 571, `loudstepsound` at 541) are started with `PlaySound`, not `EmitSound`. In the same event the neighbouring lines emit them (`4861` `EmitSound(AmbientSFX(18), door)`, `4866` `EmitSound(AmbientSFX(2), SoundEmitter)`, `4547` `EmitSound(loudstepsound, SoundEmitter)`), and `AmbientSFX(18)` is played both ways (at `FloorTimer` 410 emitted, at 720 plain), and `AmbientSFX(1)` is emitted at `4663` and played plain at `4165`. A 3D sample started without a position has none to use; FMOD 3 is assumed to put it at the world origin (D-141 A6, not documented for software samples: the "FMOD 3.75 API reference" documents only that an `FSOUND_HW3D` sample started with `FSOUND_PlaySound` gets the **listener's** position and velocity; if software samples did the same, these sounds would be at the listener, full volume and centred). D-128 counted only `loudstepsound`. | If that assumption holds, these four sounds are attenuated by the listener's distance to (0, 0, 0): loud on floors near the origin, faint far below it. If FMOD plays them unpositioned they are simply loud. | Emit them at `SoundEmitter` (the pivot the neighbouring lines use) or play the 2D copy; the owner compares with the PC game first. | **Fixed (D-181), passed on the Vita 2026-12-22 (PR #102).** All four are emitted with a position; `kPlain3dAtOrigin` removed |

| OB-015 | `game.bb:2160-2175` (`CreateGlimpses`) and `2891-2903`, `4386-4394` (`UpdateFloors`) | `StartX` and `EndX` are never declared (`Local FloorX#, FloorY#, FloorZ#` stops short of them), so they are Int variables and `StartX = 7.5`, `EndX = 0.5` store 8 and 0 (round to nearest even). Found in M5 step 5.1 with the interpreter of `tests/bb_interp.py`. | The glimpses' x is `Floor(Rand(0, 8)) + 0.5`: 0.5 to 8.5, one column wider than the room (0.5 to 7.5), so a glimpse can stand in the wall. Every event that places an enemy or object with `startX` / `endX` puts it 0.5 further out than the written 7.5 / 0.5 (`CreateEnemy(startx-0.3, ...)` is at 7.7, not 7.2). | Declare them `StartX#, EndX#`: then the events' positions change by 0.5 (gameplay), while `Rand(StartX, EndX)` still takes the floats as Ints (8 and 0). Needs the owner's judgement per event, not a blanket edit. | **Fixed (D-182), passed on the Vita 2026-12-22 (PR #102).** `StartX` / `EndX` are 7.5 and 0.5; offsets placed by eye against 8 / 0 corrected by 0.5; a glimpse at 8.5 stands at 7.5 |
| OB-016 | `game.bb:4002`, `5441` (`SoundChannel2`) | `SoundChannel2` is not declared anywhere, so inside `UpdateFloors` and `Kill` it is a fresh local Int, always 0: `ChannelVolume SoundChannel2, ...` addresses channel 0 and does nothing. Found while reading for M5 step 5.1; the code is ported by steps 5.2 and 5.4. | The ending's and the death's fade of that channel never happens (the intended sound, if any, plays at full volume). | Give it a channel variable that the code that plays it assigns (find the `PlaySound` that was meant); needs the owner to hear what is intended. | **Fixed (D-180), passed on the Vita 2026-12-22 (PR #102).** `SoundChannelReverb`, in `Kill` and in the first ending |
| OB-017 | `game.bb:449-450`, `454-455` (`Type ENEMIES`) and every use: `1946-1947`, `1982-1983`, `3010-3011`, `3033-3041` ... | `oldX`, `oldZ`, `playerlastx` and `playerlastz` are declared without `#`, so they are **Int** fields, but every access spells them with `#` (`enemy\playerlastx# = EntityX(collider)`). The compiler types an access by the field's declaration and ignores the suffix (`varnode.cpp:103-110`), so the player's last seen position is stored rounded to a whole unit. Found in M5 step 5.2. | The enemies that walk to where the player was last seen (`ACT_ATTENTION`, `ACT_MENTAL_TRAP`, ... `3033-3041`, `3081-3084`) aim at a point up to 0.5 units off and turn when `dx` / `dz` fall under their limit a little earlier or later than a float would give. `oldX` / `oldZ` are written every tick and never read. | Declare `Field oldX#, oldZ#, playerlastx#, playerlastz#`; it changes how close an enemy comes to the remembered spot (gameplay), so the owner tests it. | **Fixed (D-182), passed on the Vita 2026-12-22 (PR #102).** The four fields are floats |
| OB-020 | `game.bb:3077` (`ACT_MENTAL_TRAP`, part A) | `If (floortimer(i) = 2 And distance# < Distance2(EntityX(CurrEnemy\collider), ...) < 1.5) Then PlaySound(HorrorSFX(Rand(0,2)))`: the comparisons are left-associative, so `(distance# < Distance2(...)) < 1.5` compares the Int 0 / 1 of the first test with 1.5, which is always True (and `distance#` is a stale local of `UpdateFloors` besides). The author meant `distance# < D And D < 1.5` or similar. Found in M5 step 5.3 with the interpreter of `tests/bb_interp.py`. | The scare sound plays the first time the enemy is seen with `FloorTimer(i) = 2`, wherever the enemy stands, instead of only when it is within some distance. | Decide what was meant (probably `D < 1.5`), then write that; gameplay change, the owner tests it. | **Fixed (D-181), passed on the Vita 2026-12-22 (PR #102).** The sting plays when the enemy is within 1.5; the RNG draw is unchanged |
| OB-021 | `game.bb:3555`, `3562` (`ACT_WAIT`, part A) | Three increments index the timer by `PlayerFloor` instead of `i`: `FloorTimer(PlayerFloor) = FloorTimer(PlayerFloor) + 1` (3555: at `FloorTimer(i) = 2` with the enemy within 2.0; 3562: while `FloorTimer(i)` is 3..398). Part B's text, where the two are the same floor, was copied. Found in M5 step 5.3. | With the player on floor `i` nothing differs. When he is on another floor (the event is still running above him) the timer of THAT floor is incremented instead of the event's own: the event stops counting, and the player's floor timer (a floor with its own event, or a finished one at 0) is bumped. | Use `FloorTimer(i)` in the three places; gameplay change, the owner tests it. | **Fixed (D-182), passed on the Vita 2026-12-22 (PR #102).** `FloorTimer(i)`, counted only with the player on floor `i` |
| OB-022 | `game.bb:4881`, `4889`, `4905`, `4913` (`ACT_TRICK1`, `ACT_TRICK2`, part B) | The trigger is `Distance2(startx-1.5, FloorY-0.5, FloorZ-5.0) < 0.25` (and its three siblings), but a player standing on the floor has his collider centre at `FloorY-0.5+0.22` (surface `FloorY-1` plus 0.724), so 0.22 of the 0.25 radius is spent on the height and only a disc of radius 0.11 in the plane fires it. Measured on the host with the real rooms (`tests/pick_cost_53.py`, report C): the spots are on the floor, with no wall within 0.2, on both parities and in every room floor f can have; StartX is the Int of OB-015 (8 or 0). Found in M5 step 5.3 after the owner never saw the 173 of a forced TRICK1 / TRICK2. | The trick (a 173 that appears 3 units ahead) fires only if the player's centre passes within 0.11 of a point in a corner of the room 5 units off the hallway: practically never by accident. | Test `FloorY` (centre height 0.72 above the surface, as LIGHTS does at 4532) or a larger radius; gameplay change, the owner tests it. | **Fixed (D-182), passed on the Vita 2026-12-22 (PR #102).** Radius 0.5 (as ACT_TRICK3), spots in the middle of the side passage. The passage now kills: see TODO.md, "Rebalance the game" |
| OB-040 | `game.bb:3641` (`ACT_TRANSITION`) | `ChannelVolume MusicChannel,(460-FloorTimer(i))/60`: both operands are Ints, so `/` is an integer division and the volume is `(460-FloorTimer)/60` = 0 for every pass of the fade (`FloorTimer` 401 to 459 give 59/60 .. 1/60 = 0). Every other fade of the game divides by a float (`/30.0` at 2937, `/99.0` at 4130). Found in M5 step 5.4. | The transition's music is cut at once instead of fading over 60 ticks. | `/60.0`. Owner listens. | **Fixed (D-181), passed on the Vita 2026-12-22 (PR #102).** `/60.0` |
| OB-041 | `game.bb:4311-4314` with `dreamfilter.bb:35-38` (the credits' `Cls : UpdateBlur(camera) : UpdateWorld : RenderWorld`) | Consequence of OB-006, found in M5 step 5.4: `UpdateBlur` copies the BACK BUFFER into the history texture, and the loop calls `Cls` first, so the history is black; `RenderWorld` then draws it with alpha >= 1 (OB-006) over the world. | By the source, the world of the credits' first 120 passes (`FloorTimer` 5500-5619, about 4 s on a PC with a vertical blank per `Flip`) is covered by an opaque black frame, not by a frozen picture of the last frame. Not verified on a PC (unverified, like OB-006). | `Rnd`-style fix of OB-006 first (a deliberate power), then decide what that part should look like. | **Fixed (D-180), passed on the Vita 2026-12-22 (PR #102).** The `Cls` before `UpdateBlur` is left out: the last view stays while the bell rings |
| OB-042 | `game.bb:2996-3000` (`ACT_ELEVATOR_START`) | `If FloorTimer(i) = 2000 Then FloorTimer(i) = 0` is followed, in the same pass, by `floortimer(i) = floorTimer(i) + 1` (3000), so the event ends at `FloorTimer` 1, not 0. Found in M5 step 5.4. | The event stays "running" at 1; if the player climbs back up to floor 92 (`PlayerFloor = i And FloorTimer(i) = 1`) it starts again (new doors, the elevator ride). Probably not intended; nothing proves it. | End at 0 (move the increment into the `Else`). Owner decides. | **Fixed (D-182), passed on the Vita 2026-12-22 (PR #102).** The event ends at `FloorTimer` 0 |
| OB-043 | `game.bb:4223` (`ACT_ENDING_2`) with `659-668` (the vignette) | The vignette is a sprite parented to the camera and sized to fill the view at zoom 1. `CameraZoom camera,0.5` at `FloorTimer` 2020 halves its size on the screen and nothing rescales it. Reported by the owner on the Vita, 2026-12-22 (PR #90 test). | A black-edged rectangle over about 50 % x 53 % of the screen, from the white fade at the entrance door through the cutscene. By the source the PC game shows it too (not verified on a PC). | Scale the sprite by 1 / zoom while the zoom is below 1. | **Fixed (D-177), passed on the Vita 2026-12-22 (PR #102).** The vignette is scaled by 1 / zoom below zoom 1 |

## Bugs only in code the port does not use

Multiplayer (`server.bb`) is not ported (D-104); listed so the record is complete. The repaired lines for a later port are in PORTING_GUIDE.md section 11 (D-184).

| ID | Where | What is wrong |
|---|---|---|
| OB-008 | `server.bb:1075-1077` | `While vYawa<-180.0` increments `vYaw` instead of `vYawa`: an endless loop if the angle is ever below -180. |
| OB-009 | `server.bb:1097`, `1853`, `1879`, `1917` | `While vYaw>=180.0` tests the undeclared `vYaw` (0) while the body changes `vYawb` / `vYawa`: angles of 180 or more are never wrapped, so the 45-degree checks can fail. |
| OB-010 | `server.bb:1750-1751` | `Paused = True` and `KeyHit1 = True` set undeclared variables (the game's pause flag is `IsPaused`, `game.bb:692`). Unreachable: `RuntimeError` at 1737 closes the program first. |

## Harmless leftovers (no fix planned)

Not bugs in play; recorded so nobody mistakes them for missing features.
- `CheckHit()` (`game.bb:2871-2882`) tests the undeclared `playerweapon`, calls `EntityCollided` with the undeclared
  `Righthand` / `RightHand` (the same name in two spellings, an entity that was never created: 0) and the undeclared
  `hit_head` (0, no such constant in `game.bb:395-400`); the function is never called, so it is not ported and
  `EntityCollided` is only ported for the use at `game.bb:1992`.
- **What 5.2 found in the death and restart code, none of it visible in solo play** (M5 step 5.2): `MapString` (`game.bb:23-24`) is set to
  `""` once at load and only ever appended to by `CreateMap` (`2557-2640`), so after a restart it holds the old and the new map's
  string; nothing in solo reads it (multiplayer sends it), the port's plan holds one map's string. `RestartGame` resets
  `FloorTimer(i)` and `FloorActions(i)` for `i = 0 To flooramount-1` (5369), which leaves index 210; `CreateMap` never writes 210
  either. `RestartGame` leaks the old door and label cubes (`CreateMap` makes a new pair each time) and `CreateEnemy` leaks a sound
  emitter pivot per enemy (the events free `collider` and `obj` only): the port frees them (D-142, D-143, `DEVIATION`). `Kill`
  turns the camera by `EntityRoll(collider)-(KillTimer/2)`, an integer division (roll steps of 1 degree every second tick).
  `Kill`'s `PlayState=GAME_SERVER` branch (5453-5478) is the multiplayer respawn; the solo game never takes it (D-104).
  A restart puts the player at `-1.3 + 0.1` (5377, 5421), a first start at `ColliderDefaultY` (-1.0, 805): 0.2 lower, same floor.
- `FreeEntity testmap` (`game.bb:2785`): `testmap` is never created, and Blitz ignores a null entity.
- `DrawFloorMarkers()` (`game.bb:2799-2868`) is an older copy of the floor-sign code in `CreateFloor`
  (other literals: `"665"`, `"DED"`, `"pr  l m"`, other conditions) and is never called; the signs
  come from `CreateFloor` (`game.bb:2042-2119`). `WordWrap()` (`game.bb:5601`) is never called
  either. The font converter scans the first for characters (it adds none) and ignores the second.
- Never called: `CurveValue#` (1882), `GetMentalRoomMesh` (2192; only a commented-out call at `server.bb:260`), `DrawFloorMarkers` (2799), `CheckHit` (2871), `WordWrap%` (5601). Unused constant `ACT_KALLE` (507).
- Loaded but never used (from one earlier session's scan, not all re-checked): sounds `BellSFX`, `DamageSFX`, `SoundSFX`, `SoundSFXReverb`, `ActRadioSFX`, `TransisionSFX` (the last two point at missing files); `whitetexture`; several variables and type fields.
- Sounds loaded with `LoadSound` (2D) but played with `EmitSound` (3D): `StoneSFX`, `NoSFX`,
  `BreathSFX`, `RoarSFX`, `columnmoveSFX`, `eyekillerSFX`, `DontlookSFX`, `DontlookSFXReverb`
  (e.g. `game.bb:2147, 3371-3372, 3477, 3959, 4560, 4834, 5170`); the 3D-loaded copies of the
  two `dontlook` files (`SoundSFX`, `SoundSFXReverb`, `game.bb:585-586`) are never used (OB-011). In the
  Blitz source `EmitSound` sets 3D attributes on a channel of a sample loaded with `FSOUND_2D`
  (`gxaudio.cpp:200-206, 217`); whether FMOD 3 then positions it is not shown by the repository
  (no FMOD in `reference/`), and next to two of these calls the game sets the volume by distance
  itself (`game.bb:3373-3376, 3419-3422`). Not logged as a bug (nothing proves the intent). The
  port follows the load command (D-128); the owner can say how those sounds should behave when the
  engine plays them.
- `TransisionSFX` (`game.bb:593`, file `transision.ogg`, missing) is a misspelt twin of
  `TransitionSFX` (564); only the correct one is played (`game.bb:3630`).
- **Not logged, unverified (M2 step 4): the spider's mirror.** The root frame of `GFX/map/spider.x`
  (`LoadAnimMesh`, `game.bb:4428`) is a reflection (`[1 0 0; 0 0 1; 0 1 0]`, determinant -1, a
  Blender export). Blitz keeps only position, scale and rotation (`Entity::setLocalTform`,
  `entity.cpp:150-155`), so it applies the rotation that maps `(x, y, z)` to `(-x, z, y)` instead
  of the reflection `(x, z, y)`: the spider is the X-mirror of what was exported. The port
  reproduces the original's result (the entry stores the rotation Blitz holds). Whether the
  mirror (or inside-out faces, from the unchanged winding) was visible or intended in the PC
  game was not checked; the owner can compare the spider on PC. Not a code bug, so no OB number.
- **Not logged, unverifiable (M2 step 5): uninitialised bone slots in the Blitz3D loader.**
  `Surface::Vertex::Vertex` sets only `bone_bones[0] = 255` (`blitz3d/surface.h:19-22`);
  `readVertices` declares one `Surface::Vertex t` and copies it for every vertex
  (`loader_b3d.cpp:155, 168`), so `bone_bones[1..3]` and the four `bone_weights` hold stack garbage
  when `MeshLoader::addBone` tests `bone_bones[i] == 255` (`meshloader.cpp:52-55`), when `endMesh`
  sums them (`:89-100`) and when `Surface::getMesh` picks the one-bone path by `bone_bones[1] == 255`
  (`surface.cpp:133`). It is a bug of the Blitz3D engine source in `reference/`, not of the game's
  code, and the version Davilkus linked may differ; `mental.b3d` gives every vertex exactly one
  bone, so the game looked right only if that stack byte was 255. The converter reads the slots
  as 255 and 0.0 (`DEVIATION(D-130)`); the rest pose of the converted mesh reproduces the stored
  vertices. Nothing to fix.
- **`mental.b3d` is loaded twice, once for nothing (M2 step 5).** `server.bb:116` (included by
  `game.bb:26`) does `Global PlayerMesh = LoadAnimMesh("GFX\npc\mental.b3d")` at start-up;
  `game.bb:622` copies the handle into `mentalmesh`, whose only use is the commented-out
  `;CopyMesh(mentalmesh)` after the `LoadAnimMesh` at `game.bb:2018` (a Blitz comment: `;` outside
  a string). The start-up entity is never shown or freed. Not ported; harmless.
- **Model oddities, harmless** (M2 step 4): `GFX/map25.x` is 0 bytes (unused); `map5.x` and others
  define `Material concretefloor` twice (identical); DeleD writes `TextureFileName` where the
  template is `TextureFilename` (see D-129) and `;;,` in coordinate lists; `radio.x`'s material
  colour is black under a texture (the loader forces white).
- Missing files (`GFX/Courier.ttf`, `SFX/Monsters/act_radio6.ogg`, `SFX/Events/transision.ogg`) and the `pretext.ttf` / `Pretext.TTF` case mismatch: handled by D-103 and the asset pipeline (D-122).

## Deliberate quirks: keep them

These look odd but are behaviour. Port them exactly (D-011, D-126).
- **Monster collision response is 3.** `game.bb:644` registers `hit_monster,hit_map, 2,3`; the
  duplicate at 651 (`2,2`) is ignored because Blitz keeps the first rule per type pair
  (`world.cpp:70-80`).
- **Frame limit skips `UpdateWorld` too.** At 30/45 fps the original runs `UpdateWorld :
  RenderWorld` only on some ticks (`game.bb:986-995`, `1283`), so collisions resolve less often.
  Battery saver reproduces this.
- **Floor signs and RNG.** `game.bb:2091-2096` evaluates both `Rand` calls of the `Or` (no short-circuit, left side first) and
  the `For` bound before every pass (corrected in M5 step 5.1: the compiler evaluates it each time, `stmtnode.cpp:329-355`).
  Keep the exact RNG consumption; `tests/test_generation.py` proves it.
- **Event assignment order.** `game.bb:2478-2537` assigns fixed floor events (50, 92, 126, 127,
  163) and random ones in an order where later assignments may overwrite earlier ones. Keep the
  order and every `Rand` call.
- **Movement.** Forward, backward and strafing move separately with their own speeds
  (`game.bb:1124-1210`); diagonal speed is not normalised.
- **`Animate2` and a new enemy's first pose (M4 step 4.2, `game.bb:2186-2190`).** A model made by `LoadAnimMesh` has `AnimTime` 0. The first
  `Animate2(…, 205, 299, 0.08)` (idle) finds 0.08 below the range and calls `SetAnimTime ent, quit`: the model shows frame 299 for one tick, the next call is past
  `quit` and goes to `start`. The same happens for 206-250, 32-44 and 88-94, but not for the walk range 0-14 (0.13 is inside it). `SetAnimTime ent, start` after an
  overshoot also drops the fraction past `quit`. Possibly not what the author pictured, but nothing proves it, so it is not logged as a bug: the port runs
  the same arithmetic (`game/animate2.h`, tested bit for bit against a single-precision twin for every call site).
- **Render culling of a skinned mesh by the rest-pose box (M4 step 4.2, `meshmodel.cpp:213-217`).** Blitz tests the box of the vertices as loaded, which the
  animated model leaves (y up to 20 units at scale 1 against 9.6), so an enemy whose body is on screen can be skipped when its rest box is not. Not a bug of the game's
  code (the Blitz engine does it for every skinned mesh) and not logged as OB. The port's renderer culls with a larger box (D-140 item 7, `DEVIATION(D-140)`); logic
  (`EntityInView`) keeps the rest box, as OB-012 and D-139 say.
- **Camera zoom pulse** at `game.bb:1203-1205` and the ending zoom at 4223 and 4368 are intended.
