# Wall relief: why it is barely visible, and three ways to make it stronger

## Decided (owner, 2026-12-22): Medium, both shared maps, nothing else

The owner chose **Medium** for both brick walls: "Normals are good even in 2nd section. No need for another texture."
`brickwall.jpg` keeps `bump.jpg`, `brickwall_a2.jpg` keeps `brickwallbump.jpg`; no new maps and no relief on any other texture.
The port to the game is a separate pull request (branch `claude/normals-port`). Everything below the next two sections is the
research as it stood before the choice.

## Which texture each section uses, and which map it gets

From `game.bb` (`CreateMap`, the events) and the converted meshes. The game loads `map9.x`, `map10.x` and `ending.x` but never
places them.

| Section | Walls | Floors, ceilings | Blocks, pillars, doors |
|---|---|---|---|
| Upper and lower sectors | brickwall | concretefloor | white (map0, 16, 19, 20, 21, a1_transition), marble (map14, 16, 19, 26, 27, a1_transition), map/door (start room) |
| Second area | brickwall_a2; brickwall (first room) | concretefloor_a2; concretewall and concretewall_a2 (first and box rooms) | marble (first room), marble_a2 (map1_a2, map5_a2) |
| Ending 1 | brickwall | concretefloor | marble, white |
| Ending 2 | brickwall_a2 | concretefloor, concretefloor_a2 | marble_a2, white, map/door (a door cube), brickwall_a2 (a wall cube) |
| Ending cinematic (lightmapped) | brickwall | concretefloor | marble, white, door_1 (on small round props, not a door) |

| Texture | Normal map |
|---|---|
| brickwall.jpg | `bump.jpg` (also on the hidden doors and walls that wear this texture) |
| brickwall_a2.jpg | `brickwallbump.jpg` (also on its two cubes) |
| every other texture | none |

The ending cinematic has no relief at all: its surfaces are lightmapped and the relief shader has no lightmap stage.
`concretewall.jpg` and `concretefloor.jpg` are the same picture, and so are the two `_a2` ones.

## How well the two maps fit their walls

Measured once by finding the mortar joints in each picture and in each map (the script was not kept). Distances are in texels
of the 1024 x 1024 wall picture, where one brick course is 36.6 high.

| | Level joints: median off (worst) | Upright joints: median off | Upright joints within 8 texels (chance) |
|---|---|---|---|
| `bump.jpg` on brickwall | 2.0 (4) | 2.0 | 78 % (23 %) |
| `brickwallbump.jpg` on brickwall_a2, as in the game | **13.9** (18.8) | 22 | 21 % (19 %) |
| the same with v offset 0.004 instead of 0.0183 | 1.9 (9.6) | 22 | 20 % (19 %) |

**This contradicts D-183**, which says the second map's level joints were laid on the wall's: they are about 0.4 of a course
off. `tests/test_bump.py` checks the phase of a repeat in the map that is not its joints. The owner judged the second wall
good as it is, so the offset is **left at 0.0183**; changing it is a separate decision.


Research for TODO A19. **Nothing in the game is changed.** The pictures come from a Three.js copy of the Vita picture,
rendered in a software GPU. Nothing here has been seen on a Vita.

## In short

**Why it is weak today** (wall 1, at normal brightness):

1. The virtual light is only 0.3 above your eyes, so seen head-on it is almost straight in front of the wall. At 1 unit only 29 % of
   a slope counts, at 2 units 15 %. It has no sideways part, so the upright joints get nothing.
2. The wall is very dark. Head-on at 1 unit it averages 12.5 of 255 on screen. The relief changes it by 1.6 steps, while the
   brick picture's own light and dark patches are 11.5 steps. At 2 units (fog) the relief is 0.65 steps.
3. The slopes are modest (median 0.27) and the smaller mip levels flatten them (0.16, 0.09, 0.05). The second wall's map is
   about half as steep.

Also found: today's relief makes wall 1 **darker by up to 2.8 %**, more in some spots than others.

**What changes in all three candidates:** the light no longer sits at the camera. It is a fixed light from above (and, on the
first wall, a little to one side), lying exactly along the wall. So walls cannot get darker when you come close, and nothing
moves or pulses when you walk, turn or bob. Strength goes up, a small brightness correction keeps the walls' average
where it was.

**This drops your "virtual light in the camera" idea.** With today's baked shader a camera light cannot meet your conditions
(table below). A light that follows you is possible with one new bake: see "If you want the light to follow you".

**Recommendation: Medium.** It is about 2.3 times as visible as today at 1 unit. If it is still faint on your screen, take Strong: it is
the same code with other numbers.

No new shader bake, the same cost on the GPU.

## Try it

[`preview.html`](preview.html): download the file and open it in a browser (desktop or phone). Keys 1 to 4 or the buttons switch
Was / Subtle / Medium / Strong, drag to look, WASD or the buttons to walk, a split screen compares against Was. It needs the
internet once, for three.js r128 from cdnjs.

## Was and now (the game's own brightness)

Left: today. Right: Medium. View the pictures at full size in a dark room.

![head-on at 1 unit](img/head1_was_now.png)
![head-on at 0.4 units](img/head04_was_now.png)
![along the wall](img/graze_was_now.png)
![corner](img/corner_was_now.png)
![stair flight, looking down](img/stairs_was_now.png)
![second area wall](img/area2_was_now.png)
![far view](img/far_was_now.png)

**Brightened 3 times, for study only. The game does not look like this.**

![head-on, brightened for study](img/head1_was_now_brightened.png)

## The three candidates

![candidates, first wall](img/head1_candidates.png)
![candidates, second wall](img/area2_candidates.png)

| | Wall 1: strength / brightness correction | Wall 2: strength | How much the relief changes a pixel (head-on, 1 unit; steps of 255, wall 1 / wall 2) |
|---|---|---|---|
| Was | 0.8 / none | 0.8 | 1.6 / 0.8 |
| Subtle | 0.55 / 0.993 | 0.7 | 2.2 / 1.4 |
| **Medium** | **0.95 / 0.987** | **1.2** | **3.8 / 2.4** |
| Strong | 1.4 / 0.976 | 1.8 | 5.5 / 3.5 |

Subtle is only a little stronger than today on wall 1. Its main gain is that the upright joints show and nothing darkens.

## Your conditions, in numbers

Full data in [`results/`](results/). "Brightness" is the mean of a wall compared with the same wall without relief.

| Condition | How it was tested | Was | Subtle | Medium | Strong |
|---|---|---|---|---|---|
| Brightness within 2 % | 324 cases: distance 0.3 to 6, angles 0 to 80 degrees, both walls, both wall directions, with and without fog | -2.8 to -0.2 % | -0.5 to +1.0 % | -0.9 to +1.6 % | -1.9 to +1.9 % |
| The light does not move | change of the light direction on fixed wall points while walking past, approaching, bobbing (0 = none, 2 = reversed) | 1.88 | 0.0002 | 0.0002 | 0.0002 |
| Shimmer | frame-to-frame change while sliding by 1/3 pixel, compared with no relief (median / worst) | 1.05 / 1.13 | 1.07 / 1.13 | 1.13 / 1.26 | 1.22 / 1.43 |
| Fog, black, floor, ceiling | 7 views | unchanged | unchanged | unchanged | unchanged |

- **Fog and black:** 0 of 195,876 floor and ceiling pixels change. A few pure black wall pixels (at most 49 of 76,827) become 1 of 255.
- **Shimmer** in absolute terms: 0.33 steps per frame without relief, 0.33 / 0.34 / 0.36 / 0.39 for Was to Strong. No fade with
  distance was added: fog and mips already remove the relief far away.
- **Seams and mirrored textures:** all 45 brick surfaces in 44 meshes. On flat walls the light direction agrees within about
  6 degrees everywhere, mirrored texture coordinates included. Broken-wall rubble with skewed coordinates (0.24 % of the wall
  area, in map9, map19, map27, map5_a2, mapending) can differ more, as it does today.
- **Local brightness:** in blocks of 160 x 136 pixels the mean moves by up to 5.0 / 3.9 / 6.6 / 9.1 % (Was to Strong). That is
  the relief itself on a few bricks, not a shading of the wall.
- **Dark and subtle enough, yet noticed:** this one is your eye's call.

## What was tried and dropped

| Variant | Brightness | Light moves | Why not |
|---|---|---|---|
| More strength only (2.4) | -8.4 to -0.6 % | 1.88 | walls darken |
| Camera light 2 units higher (1.5) | -3.0 to +3.0 % | 1.38 | over 2 %, slides |
| Camera light to the side and up (1.2) | -3.0 to +2.3 % | 1.86 | over 2 %, slides |
| Fixed light from straight above on both walls (1.2) | -0.2 to +3.7 % | 0 | upright joints stay flat on wall 1; no brightness correction |
| Camera light bent towards a fixed one (new bake) | -0.4 to +3.4 % | 0.94 | needs a bake; its range is 3.8 points wide, so the same correction should fit it in 2 % (not run) |
| Cavity (darker joints from the slope length), narrow highlight | not rendered | | both shift the mean by an amount that changes with the mip level (mean squared slope 0.11 up close, 0.013 at mip 3), so one correction cannot cancel it; the highlight also needs a bake |

Why the brightness shifts at all:

- Today's formula subtracts `0.5 * |slope|^2 * light.z`, which darkens the wall by an amount that changes with distance and
  angle. A light lying along the wall makes `light.z = 0`, so the term is gone.
- Wall 1's photo already has lighter texels on the slopes that face up, so any light from above brightens it on average (up to
  2.3 % at Medium). The `brightness correction` (the brush colour of that wall) cancels half of it, centred on zero.
- The pipeline's mip levels round down, which tilts the far slopes by up to -0.016. The candidates use maps without that tilt.

Slopes of the shipped maps (`results/slopes.json`):

| Mip | 0 | 1 | 2 | 3 | 4 |
|---|---|---|---|---|---|
| Wall 1, median slope | 0.27 | 0.22 | 0.16 | 0.09 | 0.05 |
| Wall 2, median slope | 0.12 | 0.10 | 0.08 | 0.06 | 0.05 |

## Porting to the Vita (not done)

**Values** (`scale v` and `offset v` of wall 2 stay 28/26 and 0.0183):

| | Wall 1: strength, tone, shear x, shear z | Wall 2: strength, tone, shear x, shear z |
|---|---|---|
| Subtle | 0.55, 0.993, 0.7, 0.7 | 0.7, 1, 0, 0 |
| Medium | 0.95, 0.987, 0.7, 0.7 | 1.2, 1, 0, 0 |
| Strong | 1.4, 0.976, 0.7, 0.7 | 1.8, 1, 0, 0 |

Wall 2 has no sideways light because its map's upright joints do not lie on the picture's (D-183); lighting them would draw
ghost edges.

**Code** (CPU side only):

1. `src/game/bump_maps.h`: `BumpMap` gets `tone`, `shearX`, `shearZ`; the two rows get the values.
2. `src/engine/render/texture.h`, `resource_set.h/.cpp`, `src/app/game_set.cpp`: carry the three floats with the normal map.
3. `src/engine/render/scene_renderer.cpp`: `kBumpLightRise = 1.0e4f` (the existing `glUniform4f` for `lightPos` then does the
   rest), and in the bump branch of `DrawUnit`:

   ```cpp
   Mat4 lit = ToMat4(model); // the matrix of the LIGHT only; mvp is untouched
   for (int c = 0; c < 4; ++c) {
       lit.m[4 * c + 1] += shearX * lit.m[4 * c] + shearZ * lit.m[4 * c + 2];
   }
   glUniformMatrix4fv(prog.uniform[kNModel], 1, GL_FALSE, lit.m);
   glUniform4f(prog.uniform[kNBrush], brush.color[0] * tone, brush.color[1] * tone, brush.color[2] * tone, brush.alpha);
   ```

   The shear tilts the "up" direction the shader sees, so the fixed light comes from above and one side while staying exactly
   along the wall.
4. `tools/assets/normal_maps.py`: build the mips of x and y without the downward tilt (`encode_centred` in
   [`src/build.py`](src/build.py)). Without this, Medium measures -1.95 to +1.14 %: inside 2 %, with no margin.
5. `tests/test_bump.py` (`bump_table` reads the table's columns) and the text of D-183.

**Do not touch `world_ffp_bump.vert/.frag`, not even a comment**: the shader check would then ask for a new bake. Their header
comment ("a point just above the camera") stays out of date until the next bake.

**Cost (estimated, not measured):** GPU the same (same program, same two texture fetches), a few multiplications per wall draw
on the CPU, no extra memory, pack entries the same size.

**Found while porting:** the `glUniform4f` line above also sets `lightPos.w` to 1.0e4, and then the normal of a
horizontal brick face (8.5 units² of floor in map7, small ledges elsewhere) is turned one way or the other depending on where
the camera stands, so its brightness jumps by about 4 %. The port sets `w` to 2.0e4: walls are not affected.

**Check on the Vita:** that the large `lightPos` (10,000 units) gives no noise or banding on the walls (32-bit floats should be
ample).

### If you want the light to follow you

One new bake. In `world_ffp_bump.frag`, `relief = dot(slope, bend.xy + normalize(vlight).xy * bend.z)` with a new uniform, no
`|slope|^2` term; the light stays 0.3 above the camera. Tried values: wall 1 strength 1.0, bend (0.45, 0.65, 0.5); wall 2
strength 1.2, bend (0, 0.8, 0.5). The joints then change slowly as you pass, by design. GPU cost slightly lower (estimated).

### A simpler route, not tested

A light fixed to the wall gives the same value for every texel, so the same relief could be painted into the two wall textures
by the asset pipeline, and the bump shader, tangents and second texture fetch would go. It would look slightly different (one
level of compression, mirrored walls lit from the other side).

## How faithful the copy is

The game's own meshes (`map.x`, `map_a2.x`, placed as `CreateFloor` does), tangents (its own `tangent_basis.h`), DXT blocks
from the built pack with their mips, -0.5 LOD bias on the walls and not on the maps, ambient 104 of 255 (brightness 80 after
the intro), black fog 1 to 2.8, 16:9 field of view, vignette, `world_ffp` and `world_ffp_bump` translated line by line.

Checked (`results/checks_copy.json`):

- The relief shader at strength 0 gives the same picture as the plain wall shader, pixel for pixel, in all 7 views.
- A separate CPU implementation agrees on 23,460 sample pixels (off, Was, Medium): mean error at most 0.46 steps, largest 5,
  at least 99.1 % within 2. MSAA is off for this check.
- Edges, camera and fog line up with the web port's screenshot of the same spot. The web port is brighter because it scales
  the vignette differently; the copy follows the engine (D-137).

**What can differ on the Vita:** the screen (size, black level, colour; this matters most at these dark levels), the GPU's mip
selection, filtering and DXT rounding, MSAA (off in Battery saver), depth precision. The copy has no signs, enemies, blur or
events, and its head bob has no camera roll.

## Make it again

```bash
W=/some/scratch/folder                 # outside the repository
python3 tools/assets build --out $W/assets
python3 docs/research/normals/src/build.py $W      # preview.html, test pages
node docs/research/normals/src/shots.js $W
python3 docs/research/normals/src/pictures.py $W   # img/
node docs/research/normals/src/checks.js $W        # results/, about 10 minutes
python3 docs/research/normals/src/slopes.py $W     # results/slopes.json
```

Needs g++, Pillow, ffmpeg and Playwright's Chromium. `THREE_JS=path/to/three.min.js` runs the pages without a network.
The PNGs are stored with 256 colours to keep them small (at most 4 steps from the render, 9 in the brightened one).

## Choices the docs do not settle

- The sign of the sideways light (which side the bricks are lit from) is arbitrary.
- The "brightness correction" changes the flat parts of wall 1 by 0.7 to 2.4 % so that the average stays.
- The page's walking limits and view spots are my own; "far view" is 2.2 units, where the fog still leaves a third.
