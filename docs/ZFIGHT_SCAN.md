# Z-fight scan of the game's geometry

Host analysis for the post-port item "texture corruption (A2) + z-fighting". **Nothing here ran on a Vita**: every number is
computed on the host from `reference/original` through the asset tools (`tests/zfight_scan.py`, standard library only, 29 s;
its geometry predicates are pinned by `tests/test_zfight_scan.py`). Where this report says what the Vita *would* show, that is
a model of its depth buffer (below), not an observation; the owner's eyes decide. No game code was changed.

Reproduce: `python3 tests/zfight_scan.py` (add `--json build/zfight.json` for every ranked place, `--at X Y Z [--odd]
[--radius R]` to list the places near a point of a floor, y relative to that floor's `-2 n`).

## Fixed (D-191, 2026-12-22; host-tested, not yet seen on a Vita)

The port now draws with camera-relative matrices and depth layers (`src/core/depth_layers.h`,
[D-191](DECISIONS.md#d-191-overlapping-surfaces-depth-layers-and-camera-relative-matrices)). The report below is the state BEFORE the fix.
`tests/test_zfight_fix.py` puts every place through the port's float32 vertex arithmetic from many eyes (`--report` prints the table).

| ID | Fixed? | How, and what wins | Proof (host model) |
|---|---|---|---|
| Z1 | fixed | floor layers: the lower room's ceiling | 136 places (114 on floors a map can have), no eye wrong or tied; before, 34% of eyes within 2 steps |
| Z2 | fixed | event cube layer: the wall | 84 places (lock door standing and rising), no eye wrong |
| Z3 | fixed | event cube layer: the wall | 4 places, none wrong |
| Z4 | fixed (cannot occur) | floor layers: the deeper room. No generated map has a room that could make these patches: below the end room (floor 162) are two `mapnothing` | 514 places, one winner each |
| Z5 | fixed (cannot occur) | floor layers: `map0_a2.x`; there are no floors 138 and 139 above it | 62 places, one winner |
| Z6 | fixed | `map3.x` over `map7.x`: map7's two cap triangles drawn 3 floors farther. The `endingscene.b3d` pairs cannot occur (no room within 30 floors above floor 200) | 4 places, map3's floor wins |
| Z7 | fixed | sign 4 units in front of its room (10 mm + 1/1024 of the distance) | 97 places, none wrong; margin 27 steps or more |
| Z8 | fixed | label (and door) the same, on floor 0's layer | 10 places, none wrong |
| Z9 | fixed | the door cube is farther than the room: the wall, at every distance. (The door's face is 1 mm BEHIND the wall, not in front.) | 4 places, none wrong |
| Z10 | needs nothing | 10 mm inside one mesh: 2 steps apart only from 9.2 m; floor 140's fog ends at 2.8 m | the matrices are shared, so no rounding between them |
| Z11 | needs nothing | the same picture on both: `map7.x` ceiling (same texels), `ending.x` (the same triangle twice) | |
| Z12 | joint patches fixed by the floor layers; the rest needs nothing | inside one mesh, 46 pairs: 18 apart until beyond their fog, 7 the same texels, 4 the same triangle twice, 2 under 1 cm², 15 in the ending scene: coplanar ones up to 36 cm² with lightmap texels at most 4/255 apart; its door's two copies 7.5 mm apart (up to 790 cm², 16/255), which tie only from 7.9 m, where the black fog leaves a quarter of that | `InsideOneMesh` |
| (not in the scan) | fixed | event cubes where the events MOVE them (rising, sliding doors) and against the rooms one floor up and down; the elevator ride's two doors, which the list lacked (`EVENT_MOVES`); the ACT_DARKNESS walls are multiplayer only and were dropped | 116 places |
| (not in the scan) | fixed | world-space matrices let the z and w rows round apart: on floors 100 and deeper the depth of one mesh against another's was off by 97 steps rms (of the order of 1 cm at 1 m), so the signs too could flicker deep down | 4.6 steps rms now, on the same pairs |

## Summary (ranked)

Frame of the "Where" column: the **upper** floor `n`, even parity, y relative to `-2 n` (the room's own coordinates). For an odd
upper floor turn the box half a turn: `x -> 8 - x`, `z -> -7 - z` (CreateFloor, game.bb:2049-2054). "Weight" is the expected
number of floors out of 100 that have the place, from 25 seeds of the real map generator in the three sections
(`tests/generation_twin.py`, 7,975 floors, 7,775 joints). "Fights from" is the eye distance at which the two surfaces are
no more than 2 depth steps apart (float depth of the port); the fog of the normal game ends at 2.8 m.

| ID | Sev | What | Where (model, triangles, box) | Area | Sep | Fights from (Vita / 16-bit Z) | Weight | In the original? |
|---|---|---|---|---|---|---|---|---|
| Z1 | **CRITICAL** | Ceiling patch of `map3.x`'s alcove lies exactly in the ceiling of the room one floor below (41 lower rooms) | `map3.x` surf 0 tris 70, 71 (y -2, normal down) over the lower room's ceiling (`map.x` surf 0 tris 7, 8, ...); box (7, -2, -7)..(8, -2, -6), i.e. the far stairwell corner; with `map3.x` on an odd floor (0, -2, -1)..(1, -2, 0), the near corner | 1.00 m2 | 0 | 0 / 0 (always) | **3.94** (every `map3.x` floor, 1 in 25) | yes, same geometry, same near/far, 24-bit Z |
| Z2 | MAJOR | "Lock" door cube (ACT_LOCK, floor 7 of the upper sector, every normal run) with its +X face coplanar with a stair wall | event cube `lock door` (game.bb:4816) vs `map.x` surf 1 tris 42-45; box (7, -2, -1.5)..(7, 0, -1) | 1.00 m2 | 0 | 0 / 0 | 1 floor per run (floor 7); 0.16 per 100 in the table | yes |
| Z3 | MAJOR | "Big stairs" door cube (ACT_BIGSTAIRSROOM) +Z face coplanar with a wall of `map16.x` | `bigstairs door` (game.bb:3456-3462) vs `map16.x` surf 1 tris 293-296; box (7, -1, 3)..(9, 0, 3) | 2.00 m2 | 0 | 0 / 0 | 0.31 | yes |
| Z4 | MAJOR (rare) | Area 2's end room `mapending_a2.x` (y -6..0, three floors tall) overlaps the rooms 2 floors below it in about 15 coplanar patches (walls, floor) | `mapending_a2.x` over `map_a2.x`, `map14.x`, `map5_a2.x`, `map4.x`, ... ; biggest (1, -6, 0)..(5, -4, 0), +Z, tris A (0, 87..90) B (1, 155, 156); list: `--top 40` | 8.00 m2 (biggest) | 0 | 0 / 0 | 0.1-0.4 each (one room, once per area-2 run) | yes |
| Z5 | MAJOR (rare) | Area 2's start `map0_a2.x` (y -4..3) with the rooms 2 floors above it | `map_a2.x`, `map15.x`, `map1_a2.x`, `map5_a2.x`, `map14.x`, `map16.x`, `map20.x` over `map0_a2.x`; (0, -2, 1)..(3, -1, 1), -Z | 2.98 m2 | 0 | 0 / 0 | 0.14-0.30 | yes |
| Z6 | MAJOR (rare) | Smaller patches: `map3.x` over `map7.x` (7, -4, -2.04)..(8, -4, -1.75); `map7.x`/`map1_a2.x` over `endingscene.b3d`; `mapending_a2.x` over seven rooms | see `--top 40` | 0.03-1 m2 | 0 | 0 / 0 | 0.1-0.3 | yes |
| Z7 | MINOR | Floor sign cube 1 cm in front of the wall, on every floor but 0 and 140 | `sign` vs 41 rooms; even floors box (0.01, -0.85, -0.75)..(0.01, -0.35, -0.25) (+X face at x = 0.01, wall at x = 0); odd floors the mirror (7.99) | 0.25 m2 | **10 mm** | **9.2 m / 0.57 m** | 100 (every floor) | yes; invisible at 24-bit-class precision (beyond the fog), a flicker from 0.57 m in a 16-bit buffer |
| Z8 | MINOR | The entrance label (the "SCP sign" of TODO.md, `label.jpg`, game.bb:2281-2287) 1 cm in front of the wall of `map0.x` | `label` vs `map0.x`, box (-0.01, -1.05, -1.84)..(-0.01, -0.35, -1.14), -X face | 0.49 m2 | **10 mm** | **9.2 m / 0.57 m** | floor 0 of every upper run | yes (same as Z7) |
| Z9 | MINOR | `trick3 door` (ACT_TRICK3, area 2): its -X face is 1 mm in front of a wall, the original author's own nudge `3.001` (game.bb:4932) | vs `map2_a2.x`, box (2.0, -2, 0.5)..(2.0, 0, 2.5) | 1.0 m2 | 1 mm | 2.9 m / 0.18 m | 0.47 | yes |
| Z10 | MINOR | `map0_a2.x` wall pieces 1 cm in front of walls (x 7.01 / 8.01) | `map0_a2.x` surf 0 tris 11-14 vs 182-186; (7.01, -2, -1)..(7.01, 0, 0) and (8.01, ..) | 1.99 m2 each | 10 mm | 9.2 m / 0.57 m | 0.94 | yes |
| Z11 | MINOR (invisible) | Real coplanar overlaps with **the same texture and the same texture coordinates** (or identical triangles drawn twice): equal or equal-looking, a flicker shows the same picture | `map7.x` ceiling (7, 0, 0)..(8, 0, 1.04) (1.04 m2, 3.4 per 100 floors); `ending.x` doubled walls and floors (identical triangles, 9 m2); `map_a1_transition.x`, `endingscene.b3d` small patches | up to 9 m2 | 0 | 0 / 0 | up to 3.4 | yes |
| Z12 | MINOR | Hidden, tiny or rare: 300 more joint patches 2 floors apart and 400 more places that are < 0.02 m2, have no free line of sight in front, or fight only beyond the fog | `--top 400` | | | | | |

Not found: **no coplanar or near-coplanar overlap at all between two default hallways (`map.x` over `map.x`)**, none between
`map.x` and the common rooms except Z1, none between a sign and the rooms 1-3 floors above or below it, none between the door cube
and the rooms of floors 1-3. Of 7,775 generated joints, only those with `map3.x` on top carry a patch that fights inside the fog (Z1);
four more k = 1 places (1 cm, `map0_a2.x` under the first rooms) are fogged out.

## What the depth buffer can separate

* **Camera:** `CameraRange 0.001, 10` (game.bb:474; 20 at 3997 and 30 at 4210 in the ending), fog 1..2.8 black (game.bb:476).
  The port keeps both (`render_test.cpp:91`, `run.cpp:999`; D-135 item 17 "kept despite z-fighting risk").
* **Vita (port).** vitaGL allocates the framebuffer's depth/stencil surface as `SCE_GXM_DEPTH_STENCIL_FORMAT_DF32M`, a **32-bit
  float** depth (`third_party/vitaGL/source/gxm.c:551`, `init_depth_stencil_buffer`; the same build D-157 item 4 measured:
  4 bytes per sample). The projection is the standard one (`core::PerspectiveLH`, `glDepthRange 0..1`, `GL_LEQUAL`,
  `scene_renderer.cpp:664`), so stored depth is `f / (f - n) * (1 - n / z)`: it is above 0.5 for every `z > 0.002` m, where a
  float has a constant spacing of 2^-24. **A 32-bit float buffer is therefore no better than a 24-bit integer one with this
  projection.** One step in eye distance: `2^-24 * (f - n) * z^2 / (f * n) = 6.0e-5 * z^2` m.
* **Original.** Blitz3D picks the Z-buffer format whose bit depth equals the primary surface's, else the largest below it
  (`gxgraphics.cpp:391-401, 520-531`): on a 32-bit desktop that is D24S8/D32, a 24-bit integer Z with the same n and f, so the
  **same step**; a W-buffer only for a 16-bit Z-buffer on a device that can W (`gxscene.cpp:61`). The original is therefore
  as exposed as the port to every case below, and `tests/zfight_scan.py` shows the same sizes for "24-bit integer" and "float32".
* **Step table** (mm per step; `python3 tests/zfight_scan.py` prints it):

| eye distance | 0.5 m | 1 m | 2 m | 2.8 m | 5 m | 10 m |
|---|---|---|---|---|---|---|
| float32 `DF32M` (Vita) = 24-bit Z | 0.01 | 0.06 | 0.24 | 0.47 | 1.49 | 5.96 |
| 16-bit Z (the web port of D-158) | 3.8 | 15.3 | 61.0 | 119.6 | 381.4 | 1526 |

* **Separation to onset** (two steps, interpolation rounding of differently triangulated faces is one to a few ulp):

| separation | 0.1 mm | 0.2 | 0.5 | 1 | 2 | 5 | 10 | 20 | 50 |
|---|---|---|---|---|---|---|---|---|---|
| fights from, Vita / 24-bit (m) | 0.92 | 1.30 | 2.05 | 2.90 | 4.10 | 6.48 | 9.16 | never | never |
| fights from, 16-bit (m) | 0.06 | 0.08 | 0.13 | 0.18 | 0.26 | 0.40 | 0.57 | 0.81 | 1.28 |

  So with a 1 mm near plane **anything closer than about 1 mm to another front face fights inside the fog**, and 1 cm
  fights from 9 m (outside the fog) but from 0.57 m in a 16-bit buffer: the D-158 web-port sign z-fighting is this row.
* **Exactly coplanar faces (separation 0) always fight**, whatever the depth format: the two triangles have different
  vertices, so their interpolated depths differ by rounding noise (identical triangles do not: equal depth to the last bit,
  `LEQUAL`, the later-drawn wins deterministically). A better format (reversed-Z, a larger near plane) cannot fix Z1-Z6 and
  Z11; only a bias, a draw rule or a mesh change can.
* **What this model left out (found with D-191):** it takes the matrices as exact. The port built them around world
  coordinates, so far down the stairwell the float32 rounding of a model's z and w rows differed by much more than a
  step (97 steps rms between two rooms on floors 100 and deeper); the "fights from" distances below are therefore too kind for the deep floors of
  the port as it was. D-191 builds them relative to the eye.
* **Floor signs (D-138 item 8):** the glyph quads lie in the sign face's plane and are drawn with `kSignDepthBias` = 2 * 2^-20 of
  clip z = 9.5e-7 of depth = **16 float steps** = 0.95 mm at 1 m, 7.5 mm at 2.8 m, 95 mm at 10 m: always above the 1-2 steps
  of rounding noise, so glyph vs sign face is safe. The sign cube vs the **wall** is a different pair: 10 mm (Z7).

## Method

* Every static mesh of the pack is converted by the asset tools (the same calls as `tests/pick_cost_53.py`): 45 rooms and models
  (all `map*.x` of both areas, `elevator`, `act_maze`, `ending`, `mapending*`, `map_elevator*`, `map_a1_transition`, `endingscene.b3d`; only the 2-cm `radio.x` is left out), 6,034 zero-area
  triangles (T-junction fillers) are ignored. Visible = front face (Blitz clockwise = the cross product `(b-a) x (c-a)` of the
  stored coordinates, checked against `CreateCube`'s table and the up-facing landing of `map.x`); back-to-back pairs never
  show both from one side and are not scanned.
* **Placement as the game does it:** each room as an even and as an odd floor; every pair of rooms with the second one 1, 2 and
  3 floors below (y shifted by `-2 k`; rooms are 4 m tall, y -4..0, so neighbours interpenetrate by 2 m); the sign cube of
  floor 0 / 1 (`game.bb:2113-2117`), the door and label (`2272-2287`) with the rooms 3 floors above and below; 26 event
  cubes (door, wall, button and platform `CreateObject`s of 12 acts, listed in `EVENT_OBJECTS` with their `game.bb` lines)
  in the rooms CreateMap binds to the act, both parities. 13,507 pair scans.
* **A finding** = two same-facing triangles whose planes are within 1.8 degrees and 5 cm over their overlap and that overlap by
  at least 1 mm2, clustered into patches (same plane within 2 cm, touching), merged across room pairs by place (the stairwell
  shell is shared, so the same corner appears for many pairs). Crossing planes (an intersection line) are not findings.
* **Ranking**: `visible` = a free line of at least 0.25 m in front of the patch (the normal and four 45-degree rays, against both rooms);
  `onset` from the table above (smallest separation); `weight` from the generator. CRITICAL: visible, area >= 0.25 m2, fights
  from <= 1 m, on 1 floor in 100 or more. MAJOR: visible, area >= 0.02 m2, fights inside the 2.8 m fog, 1 floor in 1000 or
  more (or an event cube). MINOR: the rest, with the reason printed (hidden, tiny, fogged out, rare, invisible).
  *Invisible* = identical triangles with the same texture, or the same texture with texture coordinates within 0.02.
* **Limits (honest):** vertex colours / lightmaps (`endingscene.b3d`) are not compared; event cubes are placed from
  `game.bb` constants (floor y `FloorY = -2 n - 1`, branch by the parity of the player floor) and only the acts listed in
  `EVENT_OBJECTS` are covered; skinned NPC models (`mental.b3d`, `spider.x`) and the radio are not scanned (animated or
  small); the 3-floor and 2-floor joint weights treat the two floors as independent; the free-line test is a proxy for "the
  player can look at it", not a camera-reachability proof; no screenshot, no hardware.

## Details

### Z1 CRITICAL: `map3.x` alcove ceiling over every lower room's ceiling corner
`map3.x` (game.bb:2225, "big room with a stair leading to the lower floor") has two triangles facing **down** at `y = -2` over
its alcove `x 7..8, z -7..-6` (surface 0, `concretefloor`, tris 70 and 71, UV (3.5..4, 3..3.5)). The room one floor
below (`n + 1`, rotated half a turn) has its own ceiling at its `y = 0` = the upper room's `y = -2` over the same place (for
`map.x`: surface 0 tris 7 and 8, `concretefloor`). 41 of the 45 models have a ceiling there, so every `map3.x` floor with
almost any room below has it: **expected on 3.94 floors in 100**, about 5 per normal run.
* **World position:** floor `n` with `map3.x`, `n` even: x 7..8, z -7..-6, `y = -2 n - 2` (the ceiling of the storey below,
  at the stairwell's far corner `x = 8, z = -7..-6`); `n` odd: x 0..1, z -1..0 (the near corner). Seen from the storey below,
  looking up into the corner. Free line of sight 8.5 m.
* **Symptom:** two down-facing concrete patches, 1 m2, exactly in the same plane, with texture coordinates that differ by up to
  5.7 tiles: per-pixel flicker between two phases of the concrete texture in the ceiling corner, visible from the stairs of
  floor `n + 1` as soon as the camera is within a few metres, from the first step. **This is the best match for "classic
  z-fighting at a wall corner".**
* **Original:** the same geometry, near/far and a 24-bit Z: yes, it flickers there too (an original quirk; which of the two
  wins at a pixel depends on the GPU's interpolation, so the pattern differs, not the fact).
* **Fix options** (maintainer's choice; none applied):
  1. *Draw rule by floor number (recommended).* Draw each floor with the clip-space bias of D-138 item 8 (`core::DepthBias`,
     pushed away from the camera) of `(n mod 4) * 16` steps (16 steps = 1 mm at 1 m, 7.5 mm at 2.8 m): any two rooms that can
     overlap (1 to 3 floors apart, rooms are 4 m tall) then differ by at least 16 steps, so at every exactly coplanar patch of
     two floors the one with the smaller `n mod 4` always wins, deterministically (Z1 and the k = 2 patches Z4-Z6); no mesh change,
     no logic change, no baked shader changes (D-101); the cost is one extra matrix per room draw (the sign path already has it).
     **The floor's sign cube and glyph quads must take the same bias as their room** (the sign is 10 mm in front of the wall:
     48 steps are 22 mm at 2.8 m and would push it behind), and nothing else changes inside one floor. A parity-only bias would
     not do: rooms two floors apart have the same parity.
  2. *Mesh nudge at conversion* (`DEVIATION(D-126)`): move `map3.x` surface 0 tris 70-71 up by 5-10 mm so they sit behind the
     lower ceiling. Where the lower room has no ceiling there (4 models) the patch is still the only ceiling, so it must
     stay; but a nudge opens a 5-10 mm crack to the alcove walls: option 1 is cleaner.
  3. *Delete the patch* only where a ceiling exists below: not possible per pair at conversion time.
  A larger near plane or reversed-Z does **not** help here (separation 0).

### Z2, Z3 event cubes (MAJOR)
`CreateObject` cubes are drawn like rooms (D-135 mesh, brick texture) and hit-tested as `hit_map`.
* **Z2** (floor 7, always in the upper sector, game.bb:4816): the 2 x 2 x 2 "lock" door at `(6.0, FloorY, -0.5)` has its +X face
  at `x = 7`, the plane of the stair wall (`map.x` surface 1 tris 42-45, brickwall, 1 m2 of the 2 m2 face overlap, z -1.5..-1,
  y -2..0): a 0.5 x 2 m stripe at the door's edge flickers when the door is in view (free line 1.4 m). Original: yes.
* **Z3** (`map16.x`, rare): the 2 x 2 cube at `(8.0, FloorY, 2.0)` (odd player floor) has its +Z face at `z = 3`, the plane
  of the wall `map16.x` surface 1 tris 293-296; 2 m2.
* **Fix:** the cubes are logic (`hit_map`: moving them by a millimetre changes the collision), so keep them where they are and draw
  them with the sign-style bias (`kSignDepthBias`, towards the camera): the cube then wins the stripe. Same texture on both
  (brickwall), so only a UV phase difference is visible: low priority.

### Z4-Z6 MAJOR (rare): tall rooms and rooms two floors apart
`mapending_a2.x` (y -6..0), `map0_a2.x` (y -4..3) and `endingscene.b3d` (y -12..4) are taller than the 4 m of the others, so the
rooms 2 floors below/above them interpenetrate (k = 2 in the scan, `joint 2` in the output). 21 patches, 8 m2 at most, all exactly
coplanar. Each exists on one floor of an area-2 run (end room, start room) or on the ending floor: 0.1-0.4 per 100 floors.
Fixed by the same `(n mod 4)` draw rule as Z1 (parity alone would not: both rooms have the same parity at k = 2). Original: yes.

### Z7, Z8, Z9, Z10 MINOR: things 1 cm (or 1 mm) in front of walls
The sign (`sign.jpg`), label (`label.jpg`) and `map0_a2.x`'s wall pieces sit **1 cm** in front of the wall plane; the
`trick3` door **1 mm** (`3.001`, the author's own nudge). At float32 (= 24-bit) depth 1 cm fights from 9.2 m, 1 mm from 2.9 m: both
beyond the black fog (2.8 m), **so they are not visible in the normal game** and in the original. With a white fog 0..4.8 or
wider (ending, events) the 1 mm door would show. A 16-bit buffer (the web port of D-158 item 1(b)) fights from 0.57 m / 0.18 m:
that is the web port's sign artifact, and a useful check of this model.
* **TODO.md "SCP sign artifacts in the entrance section" = Z8** (the label cube at the entrance of the upper sector, floor 0). By
  this analysis the label's -X face (x = -0.01) is 10 mm in front of the entrance corridor's wall at x = 0, which a
  float32 depth buffer separates beyond 9 m. **If the owner still sees artifacts on that label on the Vita, depth precision of
  this pair is not the explanation under this model**: look at texture sampling of the 1-2 texel `label.jpg` at grazing
  angle (D-138 item 3 chose level-0 sampling for signs) or at the other ids near the label (`--at 0.3 -0.7 -1.5`).
  A cheap check, with no risk: draw the label cube with the sign bias (16 steps) for one test build; if the artifact stays,
  it is not z-fighting.
* **Fix if needed:** the same bias, or move the cubes 2-5 mm further from the wall (they are cosmetic, no collision on
  signs; the label has `hit_map`, game.bb:2282, so a visual-only offset is safer than moving the entity).

### Z11 MINOR (invisible): overlaps whose two sides look the same
`map7.x`'s ceiling has a 1.04 m2 patch where four triangles lie over one in the same plane (`concretefloor`, texture coordinates
equal to 1.5e-7): the depth fight is real but both pixels are identical, so there is nothing to see (3.4 floors in 100);
the identical triangle pairs of `ending.x` (9 + 9 + 3 + 3 m2, two copies of walls and floors, drawn once on the ending floor) are
deterministic (equal depth, later wins). Nothing to do; they are listed so a symptom on those floors is not hunted in vain.
The same holds for the small `map_a1_transition.x` and `endingscene.b3d` patches with `white` / lightmap surfaces
(< 0.02 m2).

## Which fix, in order
1. **Find out what the owner saw** with the table above: the floor sign (the number shown is `n + 1`) and the room give the row. A
   corner ceiling flicker with `map3.x` on the floor above (Z1) is the one geometry case that is both common and visible.
   If the flicker is on a sign or label instead (Z7, Z8), the model says it should not be (separation 10 mm), so the
   depth buffer or the viewing distance is not what it looks like; the 16-step bias test above separates the two.
2. **Z1, Z4-Z6:** the `(n mod 4)` draw rule with `core::DepthBias` (option 1 above), a few lines in `scene_renderer.cpp`
   reusing the sign path (one constant, one extra matrix per room draw, no baked shader changes: D-101 holds). **Z2, Z3:**
   the sign-style bias towards the camera on the event cubes (they are logic, do not move them).
3. **Anything below ~1 mm** (Z9, a future decal): near plane 0.001 -> 0.01 gives 10 times finer steps (0.047 mm at 2.8 m) for
   one constant, a presentation change (D-126) the owner decides; reversed-Z with the float `DF32M` surface would give a
   relative step of ~6e-8 of the distance (0.17 um at 2.8 m) but needs a changed projection, `GL_GEQUAL`, a 0 clear and a flipped
   bias sign, a larger change for a gap the fog hides.
4. **Do not "fix" the rest** (Z7-Z12): hidden by the fog or invisible; no change is also the faithful port.
