# Research: batching and GPU instancing on the PS Vita (2026-12-22)

Research only: nothing in the game changed, nothing was built for the Vita or run on it. This is the detailed version of the
report merged in PR 106. It adds the counts, arithmetic, rejected ideas and counting programs, and **corrects one figure:
the most extreme view counted is 40 draw calls, not 33** (the second area had not been counted looking all round).

## The answer in plain words

- **Can it be done?** Yes. The Vita can draw many copies of a model in one call, and our graphics library (vitaGL) passes
  that through. (Read in the code; this project has never run it on a console.)
- **Is it worth it for the 3D world? No.** A frame is small: about 9 draw calls and 1,400 triangles on a normal floor, at
  most 20 with the usual fog, 40 in the most extreme view counted. In your benchmark the console spent its time filling
  pixels, which batching does not reduce. On a normal floor the best 3D case saves about 6 draw calls: my estimate is under
  0.2 ms of a 16.7 ms frame, and under 1 ms even in the extreme view.
- **Static geometry** is already batched as far as it matters: a room is one draw call per texture (usually two: brick and
  concrete). Rooms are not merged with each other.
- **Buttons, doors, signs, glimpses:** there are never many at once. Not worth it.
- **Many enemies:** drawing them in one call is possible with a new shader, but one event shows at most 4 identical
  enemies. It would save 3 draw calls and no graphics work. Not for this game; keep it for Containment Breach.
- **Unity's "GPU (Batched)"** groups the skinning *calculation* (compute shaders), not the drawing. Our libraries have no
  compute shaders, so there is nothing to copy. The game already skins on the graphics chip.
- **One real exception: text.** Every letter is its own draw call: up to about 720 on the Credits screen. Grouping them is
  a small change with no new shader.
- **What to do:** nothing for the release. Nobody has reported slow menus, so before touching text, take a few minutes with
  PSVShell ([section 11](#11-the-smallest-measurement)). The same check shows whether any estimate here is too low.

## Candidates

"Draws" are draw calls per frame. Draw counts are **computed** (section 1). Time saved is **estimated**, because no
per-draw time has ever been measured here: 5 to 30 µs of render-thread CPU per 3D draw, 3 to 10 µs per letter. **GPU:** no
candidate saves vertex or pixel work, except CPU skinning (less vertex work, not quantified). Details in section 6.

| Candidate and what changes | Draws saved | Render-thread CPU saved per frame (estimate) | New shader bakes on your Vita | Memory | Risk | Verdict |
|---|---|---|---|---|---|---|
| **A. Text:** one vertex list per string, not one draw per letter | Credits up to ~720 → ~20 | 700 × 3..10 µs = **2..7 ms** on that screen; nothing during play | 0 | 96 KiB buffer | Low | **Worth it only if section 11 shows heavy menus.** Do it in the CB engine |
| **B. Rooms merged** into one buffer per texture at load | 6 average, 14 worst with usual fog, 32 extreme | 6 × 5..30 µs = 0.03..0.18 ms (extreme 0.16..0.96 ms) | 0 | +3.4 MB per map | Medium to high | Not worth it |
| **C. Rooms instanced:** floors with the same room share a call | 3 average, 10 worst with usual fog, 22 extreme | 3 × 5..30 µs = 0.02..0.09 ms (extreme 0.11..0.66 ms) | 2 | < 1 KB per frame | Medium | Not worth it |
| **D. Floor signs instanced** | 1 (5 in the lights-on events) | up to 5 × 5..30 µs = 0.15 ms | 1 | < 1 KB per frame | Low | Not worth it |
| **E. Buttons, doors, platforms** merged on the CPU | up to 5, a few events only | up to 0.15 ms | 0 | few KB | Low | Not worth it |
| **F. Glimpse sprites** merged | up to 2 (0.1 visible on average) | ~0 | 0 | none | Low | Not worth it |
| **G. Skinned enemies instanced** | 3 in the biggest event (up to 15 with the debug spawner) | 3 × 10..40 µs = 0.03..0.12 ms | 1 | 3.8..6.9 KB per frame | High | **Not for this game; CB later** |
| **H. Skinning on the CPU** so that enemies can be merged | 3 | **a loss:** costs 0.07..0.17 ms per enemy | 0 | 200 KB per enemy | Medium | Not worth it |
| **I. Ending scene:** lightmaps in one atlas | 17 → 5, second ending only | 12 × 5..30 µs = 0.06..0.36 ms | 0 | +2.1 MB | Medium | Not worth it |
| **J. Unity-style batched compute skinning** | none (not draw calls) | none | - | - | - | **Not possible** |

Ideas rejected without a row are in [section 10](#10-ideas-considered-and-rejected).

## Contents

1. What a frame draws today
2. Which part of the frame is the limit
3. How static geometry is batched today
4. Moving and repeated objects
5. What the hardware and libraries offer
6. The candidates one by one
7. Skinned enemies in detail
8. Unity's "GPU (Batched)"
9. Limits any batching must respect
10. Ideas considered and rejected
11. The smallest measurement
12. What is not known

Appendices: A rooms, B draw-counting program, C enemy skin program, D menu letter program.

---

Tags: **measured** (on the owner's Vita, quoted from the docs), **computed** (on the cloud machine from the game's own code
and data, or arithmetic), **estimated** (my judgement), **unknown**.

## 1. What a frame draws today

### 1.1 Order of a frame (code)

The scene target (960 × 544, 4x MSAA in Performance) receives, in this order
(`src/engine/render/scene_renderer.cpp:1241-1321`): models with `EntityOrder` > 0, then opaque surfaces in scene order,
then the transparent queue far to near, then `EntityOrder` < 0 (the vignette). The blur history is drawn over it and the
frame copied back into the history (`:1327-1379`); `post_final` puts it on the display and the 2D layer is drawn on top
(`:1435-1460`). In normal play the fixed passes add **3 draws and 1 full-screen copy**: vignette, blur, `post_final`.

### 1.2 Measured on the console (debug scenes)

- Floor 0: 11-18 draws, 650-750 triangles. Ending scene: 18 draws, 2,815 triangles (D-135).
- Flying through 61 floors: up to 24 draws and 5,436 triangles, about 9 floors drawn at most (D-136).

### 1.3 Computed draw counts

Rooms and signs only; glimpses (section 4), events (1.5) and the two cubes at the start are extra. Each cell is
**average / 95th percentile / maximum**.

| Camera and fog | Draw calls | Triangles | Vertices |
|---|---|---|---|
| Upper sector walk, fog end 2.8 (normal play) | 8.9 / 11 / 16 | 1,427 / 2,630 / 4,024 | 1,957 / 3,502 / 5,261 |
| Upper sector walk, fog end 6.3 (start of a run) | 12.2 / 18 / 22 | 1,770 / 3,301 / 5,233 | 2,459 / 4,461 / 6,946 |
| Upper sector walk, fog end 15 (lights-on events) | 12.8 / 20 / 28 | 1,833 / 3,455 / 6,489 | 2,559 / 4,717 / 8,602 |
| Second area walk, fog end 2.8 | 9.7 / 14 / 20 | 1,228 / 1,826 / 2,448 | 2,127 / 3,142 / 4,176 |
| Second area walk, fog end 15 | 14.0 / 22 / 32 | 1,585 / 2,553 / 3,494 | 2,762 / 4,440 / 6,072 |
| Upper sector, looking all round, fog end 2.8 | 8.3 / 11 / 16 | 1,338 / 2,495 / 4,040 | 1,834 / 3,335 / 5,309 |
| Upper sector, looking all round, fog end 15 | 16.4 / 25 / 33 | 2,308 / 4,115 / 6,795 | 3,212 / 5,601 / 9,095 |
| Second area, looking all round, fog end 2.8 | 9.1 / 14 / 22 | 1,159 / 1,700 / 2,480 | 2,007 / 2,931 / 4,272 |
| **Second area, looking all round, fog end 15** | **17.7 / 27 / 40** | 1,980 / 2,950 / 3,816 | 3,454 / 5,140 / 6,678 |

The fog values: gameplay uses 2.8 (`game.bb:1036`), the first seconds of a run up to 6.0-6.3 (`game.bb:684`, `:874`), and
15 only while the RUN events switch the lights on (`game.bb:3163, 3215, 3271, 3327`).

State changes in the same frames:

| Per frame | Upper walk, fog 2.8 | Second area walk, fog 2.8 | Worst (last row above) |
|---|---|---|---|
| Program switches | 8 / 10 / 14 | 7 / 10 / 14 | 13 / 21 / 29 |
| Texture changes | 8 / 11 / 16 | 9 / 13 / 19 | 17 / 26 / 39 |
| `glUniform*` calls | 108 / 135 / 177 | 115 / 165 / 217 | 200 / 300 / 426 |
| Of the draws, brick-relief (`world_ffp_bump`) | 4.1 / 5 / 5 | 3.8 / 5 / 6 | 6.0 / 9 / 10 |

**How it was counted.** The unchanged `generation.cpp`, `floor_stack.cpp`, `view_cull.cpp` and `scene.cpp` compiled for
the host; mesh bounds and surfaces from the packs that `tools/assets` makes from `reference/`; the camera on the debug fly
path (`src/debug/fly_path.cpp`), a sample every 0.25 units; 40 seeds; "looking all round" is 8 yaws by 3 pitches at each
sample. State changes and uniform calls follow the renderer's draw order and code. The program is in appendix B.
**Not simulated:** floor events (their enemies, objects, fog and light). The path crosses walls in unusual rooms. The second
area walk is the same path moved to floors 140-168.

### 1.4 Uniform data per draw (computed from the baked shader binaries)

| Program | Vertex + fragment bytes copied per draw |
|---|---|
| `world_ffp` | 124 + 48 = **172** |
| `world_ffp_bump` | 216 + 48 = **264** |
| `world_ffp_lm` | 156 + 72 = **228** |
| `sign_text` | 96 + 24 = **120** |
| `world_skinned` | 1,856 + 48 = **1,904** |
| `ui_text` | 16 + 24 = **40** |

A normal frame copies 4.5 × 172 + 4.1 × 264 + 0.25 × 120 = about **1.9 KB**. Sixteen enemies copy 30 KB. vitaGL's uniform
pool is 2 MiB (`utils/gxm_utils.c:32`). Uniform traffic is not a problem.

### 1.5 Events (call sites read from `game.bb`, not simulated)

Objects are `CreateCube` (12 triangles, one draw each). Enemies are skinned (one draw, 5,412 triangles, 3,348 vertices
each). Events not listed create at most 2 enemies and no objects.

| Event | Objects at once | Enemies at once | Note |
|---|---|---|---|
| ENDING (floor 127) | **7**: 2 platforms, 5 buttons (`:3833-3869`) | 2: two different textures (`:3893-3895`) | one enemy has no fog (`:3897`) |
| ENDING_2 (floor 163) | 4: door, 2 buttons, wall (`:4101-4123`) | **4** of one texture (`:4086-4089`), later 2 others (`:4248-4253`) | the later two come after all are deleted |
| ILLUSIONS, ILLUSIONS_2 | 0 | **4** of one texture (`:3677-3680`, `:3752-3755`) | |
| GORIGHT | 0 | 2 (`:4682-4694`) | two different textures |
| ELEVATOR_START | 2 doors (`:2912-2975`) | 0 | |
| 173_2, BIGSTAIRSROOM, LOCK, DARKNESS | 2 each | 0 to 2 | |
| TRAP, WAIT, TRANSITION, TRICK3, ELEVATOR | 1 each | 1 to 2 | |
| SPIDER | a static model, 2,136 triangles, 4,308 vertices (`:4428`) | 0 | one draw |
| BROKENROOM | the radio model, 2,042 triangles, 1,700 vertices (`:5174`) | 1 | one draw |

- **Ending scene** (floor 200): 17 lightmapped surfaces, 2,813 triangles, 4,663 vertices. With the vignette that is 18
  draws and 2,815 triangles, the same as measured in D-135, which checks the method for that scene.
- **Enemy benchmark:** up to 5 enemies, 4.5k-29k triangles per frame (**measured**, D-108).
- **Debug spawner,** 16 enemies: +16 draws, +86,592 triangles, +53,568 vertices.
- **All events together:** D-143 estimates at most about 12 enemies alive at once (**estimated** there); they are on
  different floors and mostly culled.

### 1.6 Screens with text

One draw per letter (spaces are free). **Computed** for Credits from the strings and the baked fonts (appendix D): English
433 letters in the lines at the top and 684 at the densest position, Russian 437 and 643, plus about 40 for title and
prompts. The main menu has about 80. Settings about 250-300, pause and death screens under 100 (**estimated**). The debug
HUD lines are also per letter.

## 2. Which part of the frame is the limit

**Measured** by the D-108 benchmark (frame rate unlocked, average ms per frame, worst 1 % in brackets):

| GPU clock (MHz) | No MSAA | 2x MSAA | 4x MSAA |
|---|---|---|---|
| 222 | 10.1 (11.5) | 10.4 (12.1) | 11.1 (13.1) |
| 166 | 13.4 (15.0) | 13.7 (15.2) | 14.7 (16.7) |
| 111 | 19.6 (21.2) | 20.6 (22.6) | 21.8 (24.5) |

**Computed** from that table:

- 111 against 222 MHz: × 1.94, × 1.98, × 1.96 for a clock ratio of 2.00. 166 against 222: × 1.33, × 1.32, × 1.32 for a
  ratio of 1.34. Frame time follows the GPU clock almost one to one.
- 4x MSAA adds 1.0, 1.3 and 2.2 ms at the three clocks.

Also measured there: the swap wait is 75-91 % of the frame; ARM 444 against 333 makes no difference; 4.5k to 29k triangles
gave the same frame time.

So:

- **Pixel stage: the limit.** A gameplay frame shades one layer of world (the GPU removes hidden opaque pixels itself) and
  four screen-sized passes of 522,240 pixels: vignette, blur draw, blur copy, `post_final` (computed from the code).
  Batching changes none of these. The benchmark predates the brick relief shader (D-183), which adds pixel work.
- **Vertex stage: not the limit** up to 29k triangles. Above that, for example 16 enemies: **unknown**.
- **Render thread CPU (core 0): not the limit.** What is not swap wait is 9 to 25 % of a 10.1-11.1 ms frame, so about
  **0.9 to 2.8 ms** for everything that thread does (**computed**, rough).
- **Simulation thread (core 1): the one open CPU problem, but not this one.** 18-39 ms per tick in the benchmark
  (**measured**, cause **unknown**; no late ticks in normal play). Draw calls are made on core 0, so batching does not
  touch it.

## 3. How static geometry is batched today

- The converter collapses each `.x` file into one mesh and keeps **one surface per brush**
  (`tools/assets/mesh.py:977-1004`, following Blitz's own merging). Each surface has its own vertex and index buffer and is
  one draw call (`src/engine/render/mesh.h:6`).
- No mesh has two surfaces with the same brush (**computed** over all 49), so nothing is left to merge inside a mesh.
- A usual room is two surfaces: brick wall (`world_ffp_bump`) and concrete floor (`world_ffp`). `map0_a2` has 6, the
  ending scene 17. All rooms are listed in appendix A.
- Each floor is its own entity sharing the GPU mesh (`src/game/floor_placement.cpp:52`), with its own matrix
  (`scene_renderer.cpp:826`), culled as a floor and again as an item. Nothing is merged across floors or by texture, and
  draws are not sorted by state.
- A full map has 168 floors, 105,330 vertices and 70,292 triangles (**computed**, average of 40 seeds). The standard
  hallway `map.x` is 64 of the floors and `map_a2.x` another 16.5.
- Copies do occur. Frames by the largest number of visible floors sharing one mesh, upper sector walk at fog 2.8:

| Copies | 1 | 2 | 3 | 4 | 5 |
|---|---|---|---|---|---|
| Share of frames | 15.9 % | 34.3 % | 30.3 % | 15.2 % | 4.3 % |

- The floor sign text is already batched, all letters of a sign in one draw (`scene_renderer.cpp:980-1038`). That is the
  pattern to copy for menu text.

## 4. Moving and repeated objects

**Computed**, average / maximum visible per frame:

| Camera and fog | Floor signs | Glimpse sprites |
|---|---|---|
| Upper walk, 2.8 | 0.25 / 2 | 0.11 / 3 |
| Upper walk, 6.3 | 1.06 / 2 | 0.47 / 5 |
| Upper, looking all round, 15 | 1.63 / 6 | 1.05 / 7 |

- Signs share the cube and the picture; each has its own letters.
- Glimpses have four textures and are alpha blended, so they must stay in far-to-near order. The second area has none.
- Buttons, doors, walls and platforms exist only in the events of 1.5: at most 7 together. Each is 24 vertices.

## 5. What the hardware and libraries offer

### 5.1 GXM (`reference/vita/vita-headers/include/psp2/gxm.h`)

- `sceGxmDrawInstanced(..., indexCount, indexWrap)` (`:1638`). Each vertex stream steps per vertex or per instance
  (`SceGxmIndexSource`, `:930-935`; 16-bit values below 64,000).
- 16 attributes, 16 streams, 14 uniform buffers (`:1285-1288`); vertex textures (`:1617`) and vertex uniform buffers
  (`:1630`).
- Texture formats include `F32`, `F32F32` and `F16F16F16F16`, but no four 32-bit floats (`:472-484`).

### 5.2 vitaGL, pinned a226645 (`third_party/vitaGL/source/`), built with `NO_DEBUG=1` (`cmake/VitaGL.cmake:33`)

- `glDrawElementsInstanced` (`draw.c:561-599`) calls `sceGxmDrawInstanced` with the mesh's own index buffer and
  `indexWrap = count`. `glDrawArraysInstanced` likewise (`draw.c:290-339`).
- `glVertexAttribDivisor` (`custom_shaders.c:3519-3549`): 0 or 1 only; in our build a higher value becomes 1 silently. The
  stream's index source follows it (`:1746-1756`).
- **Instance number in a shader:** the GLSL translator writes `int gl_InstanceID : INSTANCE`
  (`utils/glsl_utils.c:1429, 1466`), so our Cg shaders would declare an input with the `INSTANCE` semantic. **Never tried
  with our Shader Baker.**
- `glMultiDrawElements` is a loop of `glDrawElements` (`draw.c:404-418`): it saves nothing.
- **Precompiled programs:** `glProgramBinary` links the stored binary through the normal path
  (`custom_shaders.c:2337-2366`), and uniform block descriptions are stored in it (`:717-757`, `:841`). Instancing does not
  need runtime compilation.
- **Uniform limit:** vitaGL reports 128 vertex vectors (`get_info.c:682`) and, elsewhere, 2,048 components (`:477`).
  Neither is a measured GXM limit.
- **Uniform buffers:** `glBindBufferBase` (`custom_shaders.c:3770`), bound per draw (`:157-235`).
- **Vertex texture fetch:** vitaGL binds vertex textures (`custom_shaders.c:1505`). Its only 4-channel float format is
  `GL_RGBA16F` (`textures.c:798`).
- **No compute shaders or transform feedback** (`vitaGL.h` has no such symbols).

### 5.3 What one draw costs today

The renderer, per surface: combines the brushes (`scene_renderer.cpp:1165`, `:1180`), selects the program, makes 10-15
`glUniform*` calls, binds the texture, sets blend and culling (cached), binds two buffers, sets 2-4 attribute pointers, draws
(`:766-968`).

vitaGL, per draw (`custom_shaders.c:1453-1770`): fragment program, textures with their sampler state, attribute packing
check, vertex program lookup (compare with the last one, else hash and a cache table, `utils/gxm_utils.c:121`), copy of the
uniform buffers, vertex streams, `sceGxmDraw`. There is no published or measured time for this in this project.

### 5.4 What the GPU's maker says

Imagination describes batching as a remedy for CPU cost: state changes cause
["CPU overhead in the graphics driver"](https://docs.imgtec.com/starter-guides/powervr-architecture/html/topics/rules/do-group-per-material.html),
and many light draws can ["lead to a CPU bottleneck"](https://docs.imgtec.com/performance-guides/graphics-recommendations/html/topics/determining-optimal-draw-call-size.html).

## 6. The candidates one by one

Times are **estimated** as in the table above unless marked otherwise.

### A. Text in one draw per string

- **Change:** `painter::DrawText` (`src/engine/render/painter.cpp:160-190`) fills a fixed vertex array (two triangles per
  letter) and draws once. Today it calls `DrawQuad`, one `glDrawArrays` per letter (`:59-67`).
- **Bakes:** none. Same `ui_text` program, same uniforms, same order of letters, so the same pixels.
- **Draws:** Credits about 720 → 14 lines plus title and prompts. The glyph count stays.
- **CPU:** 700 × 3..10 µs = 2.1..7 ms per frame on the densest screen. Settings about 0.75..3 ms. Play: nothing but the pause
  and death screens (under 1 ms).
- **GPU:** same pixels. **Memory:** 1,024 letters × 6 vertices × 16 B = 98,304 B, allocated once.
- **Risk:** low. It is menu and HUD code; a mistake is visible at once.
- **Verdict:** the only large count in the game. Worth doing **only if** the measurement (section 11) shows menus using
  much of core 0. For the Containment Breach engine, do it anyway.

### B. Rooms merged into one buffer per texture

- **Change:** at run start, transform every room's vertices into world space and concatenate them per texture, floors in
  order, so that the visible range of floors is one draw per texture.
- **Bakes:** none (same programs; the model matrix becomes the identity, tangents must be rotated for odd floors).
- **Draws:** upper walk 8.9 → 2.7 average, 16 → 5 worst. Second area 9.7 → 4.0, 20 → 9. Extreme view 40 → 9.
  Saved in the same frame: 6 average, 14 worst with usual fog, 32 extreme.
- **CPU:** 6 × 5..30 µs = 0.03..0.18 ms; worst usual 14 → 0.07..0.42 ms; extreme 32 → 0.16..0.96 ms.
- **GPU:** none saved, and a little more: floors in the range that are culled today would be drawn.
- **Memory:** 105,330 × 28 B + 70,292 × 6 B = 3.4 MB, on top of the room meshes, which collision still needs. At least two
  buffers per texture, because 16-bit indices stop at 64,000.
- **Risk:** medium to high. Per-floor hiding and culling must be rebuilt as index ranges; the map changes at every restart;
  the draw order changes (section 9); events that swap a room (debug tools) must rebuild.
- **Verdict:** not worth it.

### C. Copies of one room instanced

- **Change:** after culling, collect the matrices per room surface and call `glDrawElementsInstanced`.
- **Bakes:** 2 new programs (instanced `world_ffp` and `world_ffp_bump`).
- **Draws saved:** 3.3 average, 9 worst (upper walk); 2.6 and 10 (second area); 6.3 and 22 (extreme view).
- **CPU:** 3 × 5..30 µs = 0.02..0.09 ms; 10 → 0.05..0.3 ms; 22 → 0.11..0.66 ms.
- **Vector budget (computed):** a copy needs 4 vectors (matrix) or 8 (matrix and model matrix for the relief), so about 31
  or 15 copies fit in the reported 128. At most 5 copies are visible with usual fog and 9 with fog 15, so it fits.
- **Shader sketch, never compiled:**

```
uniform float4x4 mvp[16];
void main(float3 position, float2 uv0, int instance : INSTANCE, /* outputs as world_ffp */) {
    float4 clipPos = mul(float4(position, 1.0f), mvp[instance]);
    /* the rest as world_ffp.vert */
}
```

- **Risk:** medium: a new path through vitaGL and GXM, and reordered draws.
- **Verdict:** not worth it.

### D. Floor signs instanced

At most 2 signs with usual fog (1 draw saved), 6 in the lights-on events (5 saved, up to 0.15 ms). One new program. The
letter quads differ per sign and would need merging as well. Not worth it.

### E. Buttons, doors and platforms merged on the CPU

Ending 1 has 7 cubes with two textures: 7 draws → 2, so 5 saved (up to 0.15 ms). Ending 2 saves 1, the elevator 1. No
shader bake; a few KB. The buttons move when pressed, so the buffer would be rebuilt. A few seconds of the game. Not worth
it.

### F. Glimpse sprites merged

0.1 visible on average, at most 3 with usual fog; four textures; far-to-near order must be kept, so only neighbours with the
same texture could share a call. Saves at most 2 draws in a rare frame. Not worth it.

### G. Skinned enemies instanced

Section 7. Verdict: not for this game; a real candidate for Containment Breach.

### H. Skinning on the CPU so that enemies can be merged

3,348 vertices per enemy at 20..50 ns each = 0.07..0.17 ms per enemy (**estimated**). For the 4 enemies of an event that
is 0.3..0.7 ms of CPU to save 3 draws (under 0.12 ms). Memory: 3,348 × 20 B = 67 KB per enemy per frame, × 3 frames in
flight = 200 KB. The vertex shader would get cheaper, but the vertex stage is not the limit. Not worth it.

### I. Lightmap atlas for the ending scene

- **Change:** the asset converter packs `endingscene_lightmap0-4` (five 1024 × 1024 textures) into one atlas and rewrites
  the second UV set; the 17 surfaces then group by base texture: brick, concrete, marble, white, door = **5 draws**.
- **Bakes:** none.
- **CPU:** 12 × 5..30 µs = 0.06..0.36 ms, only during the second ending.
- **Memory:** five times 699,080 B = 3.5 MB today; a 4096 × 2048 DXT1 atlas with mips is 5.6 MB, so **+2.1 MB** (or half the
  lightmap resolution).
- **Risk:** medium: lightmaps bleeding into each other at small mip levels; an asset pipeline change.
- **Verdict:** not worth it.

### J. Unity-style batched compute skinning

Not possible: no compute shaders (section 8).

## 7. Skinned enemies in detail

**What one enemy costs:** 1 draw, 5,412 triangles, 3,348 vertices; a palette of 36 objects × 3 rows = 108 vectors
(1,728 B); the shader uses 116 vectors in all (`shaders/world_skinned.vert:23`). Building the pose takes about 115 µs on the
simulation thread (**measured**, D-140).

**New fact (computed, appendix C):** all 3,348 vertices have exactly **one** bone, and together they use only **20 of the
36** palette objects.

**Where the palettes of several enemies could live:**

| Place | How many enemies per call | Open points |
|---|---|---|
| Default uniforms, palette as today | 1 (116 of 128 vectors) | none; this is what happens now |
| Default uniforms, 20-object palette, entity transform folded into it | 2: 2 × 60 + 8 shared = exactly 128 | no vector to spare; only 1 draw saved per pair |
| Uniform buffer | 4: 4 × 960 B = 3.8 KB (full palettes 6.9 KB) | size limit and speed of reading it with a computed index are **unknown**; needs a bake |
| `GL_RGBA16F` vertex texture | many | precision is fine, see below; updating a texture the GPU is reading, and fetch speed, are **unknown** |

**Half-float precision (computed, appendix C):** rounding every palette entry to half precision and skinning all vertices
over all 305 frames (half-frame steps) moves a vertex by at most 0.0095 model units = 0.0014 world units, about **half a
pixel** at 1 unit distance. The translations reach 23.9 model units, which is what limits precision. This is better than
the first version of this report assumed. D-140 keeps skinning in 32-bit floats, so using it would still be a recorded
decision.

**Other conditions:**

- **One texture per call.** The 4 enemies of ILLUSIONS, ILLUSIONS_2 and ENDING_2 share one. Mixed kinds would need an atlas
  of the five 512 × 512 enemy textures (2048 × 1024: 1.4 MB against 0.87 MB).
- **Per-enemy state.** `EntityFX 8` (no fog) is read by the fragment program, so an enemy with it (`game.bb:3897`) goes in
  its own call.
- **Instance number** through the `INSTANCE` semantic (5.2), untried.

**What it gains:** draw calls only. The GPU still transforms every vertex and fills every pixel. The pose and collision
work on the CPU is unchanged: 4 poses are 0.46 ms on the simulation thread, more than instancing could save on the render
thread (0.12 ms).

**Two cheaper ideas, not batching, if enemies ever become a problem:** upload only the 20 used objects (1,904 → about
1,140 B per enemy), and use a one-bone shader (D-140 item 8 notes the four slots are evaluated although one is used). The
second is the one that would cut vertex work. Both need a bake, and neither is needed today.

## 8. Unity's "GPU Skinning: GPU (Batched)"

From Unity's documentation:

- [`MeshDeformation.GPUBatched`](https://docs.unity.com/en-us/engine/current/script-reference/unityeditor/meshdeformation):
  "compute shaders to process mesh deformations on the GPU, and combining multiple meshes and blendshapes into batches".
- [Its own page](https://docs.unity.com/en-us/engine/current/script-reference/unityeditor/meshdeformation/gpubatched): it
  combines them into "fewer dispatch calls to the GPU". It needs a graphics API that supports batching and at least 3
  batchable meshes in a frame, and it warns that batching "uses dynamic branching which has a high resource intensity".
- [GPU instancing](https://docs.unity.com/en-us/engine/current/manual/analysis/graphics-performance-profiling/reduce-draw-calls/gpuinstancing/gpuinstancing):
  "Skinned Mesh Renderer components are not supported."

So it batches **compute dispatches**. A compute shader writes the deformed vertices into a buffer, and each mesh is still
drawn separately afterwards.

| Unity setting | What it does | On the Vita, here |
|---|---|---|
| CPU skinning | the CPU deforms vertices | possible (candidate H), not built |
| GPU | a compute shader deforms them, one call per mesh | no compute shaders |
| GPU (Batched) | the same, several meshes per call | no compute shaders |
| (our game) | the vertex shader deforms them while drawing | this is what we do, one draw per enemy |

The batching idea that *could* carry over is instancing the vertex-shader skinning (section 7), which Unity itself does not
offer for skinned renderers.

## 9. Limits any batching must respect

- **Draw order.** Opaque surfaces are drawn in scene order with `LEQUAL`, so among equal depths the later one wins. Exactly
  coplanar faces exist (Z1, the `map3.x` alcove, `docs/ZFIGHT_SCAN.md`). Grouping by texture or mesh reorders draws and can
  change what shows there. Ties of `EntityOrder` or distance follow scene order (D-135 item 6).
- **Blending.** Models with `EntityOrder` and the transparent queue (far to near by origin,
  `scene_renderer.cpp:1205-1236`) keep their order; only neighbours in it could share a call. Sign text is drawn right after
  its cube, with a depth bias.
- **Per-object state:** matrix, brush colour and alpha, texture matrix, `EntityFX` (full bright, no fog, two-sided).
  Instanced copies need these per instance or equal. Fog range and colour are per camera.
- **Culling:** floors are hidden or render-culled one by one and every item is frustum-tested. Instancing keeps that (build
  the list after culling); merged buffers lose it.
- **MSAA:** unaffected.
- **D-126:** drawing only. Collisions, picks and visibility read the entities and must stay as they are.

## 10. Ideas considered and rejected

1. **Merging the visible rooms on the CPU every frame** (Unity's "dynamic batching"): 1,957 vertices on average and 5,261
   at most to transform, at 20..50 ns each = 0.04..0.26 ms, to save 0.03..0.18 ms. Breaks even at best.
2. **Sorting draws by program and texture without merging:** the number of draws stays. vitaGL copies the uniforms at every
   draw anyway, because the renderer sets them at every draw, and `glUseProgram` itself only sets flags
   (`custom_shaders.c:2824-2837`). It would change what wins on coplanar faces.
3. **Skipping unchanged `glUniform*` calls in the renderer:** about 108 small calls per frame, and the matrix differs for
   every floor, so the buffer is copied anyway.
4. **Sorting front to back against overdraw:** the GPU already removes hidden opaque pixels
   (["not necessary to submit geometry in depth-order to reduce overdraw"](https://docs.imgtec.com/starter-guides/powervr-architecture/html/topics/rules/do-group-per-material.html)).
5. **One atlas for wall and floor textures:** both repeat across faces, brick and concrete use different programs (relief
   against flat), and repeating inside an atlas needs shader work and breaks mip selection.
6. **`glMultiDrawElements`:** a loop inside vitaGL.
7. **GXM's precomputed draw state** (`gxm.h:1866-1886`) would cut the CPU cost per draw without batching, but needs a native
   GXM renderer, which D-101 excludes.
8. **vitaGL's speed-up build flags** (for example `HAVE_VERTEX_LAYOUT_CACHE=1`, `README.md:84`): not batching, effects and
   side effects **not checked**. The first thing to look at if per-draw CPU ever matters.
9. **Rendering menu text once into a texture** and drawing one quad: a 2 MiB extra target and a redraw at every scroll or
   focus change. Candidate A does the job without it.
10. **Skinning by compute or transform feedback:** neither exists in our libraries.
11. **Merging the letter quads of different floor signs:** possible on the CPU, saves at most 1 draw with usual fog.

## 11. The smallest measurement

No code and no build. PSVShell (the overlay whose buttons D-146 keeps the debug menu clear of) shows the load of each core.
Use Performance mode with the debug overlays **off** (the debug HUD is itself per-letter text).

1. Main menu: note **core 0** load and FPS.
2. Credits, at the top, then scrolled down: note the same. Both screens have the same background, so the difference is
   almost only the letters: about 400 more at the top, about 640 at the densest place.
3. In a run on a normal floor: note core 0 load.

Cost per draw call = load difference (as a fraction) × 16.7 ms ÷ extra letters. Example: +12 points is 2 ms, 5 µs each.

| Result | Meaning |
|---|---|
| Difference under 3 points (about 1 µs per letter or less) | Drop batching altogether, 3D included |
| Difference 3 to 10 points | Menus are comfortably within the frame: leave them for this game |
| Difference 10 points or more | Batch text (candidate A), and redo the 3D estimates with the real per-draw figure |
| Step 3 under about 50 % | Nothing 3D is worth batching |

Assumption, **not verified**: PSVShell counts a thread waiting for the swap as idle. If core 0 reads near 100 % on every
screen, the substitute is a small worker step: log the render thread's time from the start of the frame to the swap in the
per-second stats line. That line (`src/debug/render_test.cpp:2219`, debug mode on) already logs `draws=` and `tris=`, which
checks the computed 3D draw counts in real play.

## 12. What is not known

- The real GXM limit of default uniforms, the size limit of a uniform buffer, and the speed of indexed reads from one.
- Whether Sony's compiler, through our Shader Baker, accepts the `INSTANCE` semantic.
- The CPU time of one draw call on the console.
- The vertex stage beyond 29k triangles.
- How PSVShell counts a swap wait.
- What a frame draws during floor events: counted from the code only.

---

## Appendix A: room meshes (computed)

Floors per map: average over 40 seeds (upper sector start; the second area's floors are in the same map). The two hierarchy
models, `npc/mental.b3d` (1 draw, 5,412 triangles) and `map/spider.x` (1 draw, 2,136 triangles), are not in this table.
`cube` objects are made by the game, not loaded.

| Mesh | Floors per map | Draws (surfaces) | Triangles | Vertices | Textures |
|---|---|---|---|---|---|
| `map.x` | 64.17 | 2 | 242 | 301 | concretefloor, brickwall |
| `map_a2.x` | 16.52 | 2 | 245 | 425 | concretefloor_a2, brickwall_a2 |
| `map2.x` | 8.75 | 2 | 318 | 411 | concretefloor, brickwall |
| `map3.x` | 7.53 | 2 | 1,411 | 1,656 | concretefloor, brickwall |
| `map7.x` | 6.83 | 2 | 472 | 800 | concretefloor, brickwall |
| `map14.x` | 4.10 | 3 | 441 | 751 | concretefloor, brickwall, marble |
| `map4.x` | 4.03 | 2 | 309 | 545 | brickwall, concretefloor |
| `mapnothing.x` | 4.00 | 0 | 0 | 0 | - |
| `map12.x` | 3.52 | 2 | 473 | 839 | brickwall, concretefloor |
| `map18.x` | 3.50 | 2 | 417 | 747 | concretefloor, brickwall |
| `map5.x` | 3.33 | 2 | 309 | 545 | brickwall, concretefloor |
| `map6.x` | 3.27 | 2 | 302 | 363 | concretefloor, brickwall |
| `map26.x` | 3.15 | 3 | 878 | 1,482 | concretefloor, brickwall, marble |
| `map19.x` | 2.60 | 4 | 738 | 1,228 | concretefloor, brickwall, white, marble |
| `map6_a2.x` | 2.60 | 2 | 313 | 555 | brickwall_a2, concretefloor_a2 |
| `map1_a2.x` | 2.52 | 4 | 373 | 645 | brickwall_a2, concretewall_a2, marble_a2, concretefloor_a2 |
| `map27.x` | 2.40 | 3 | 923 | 1,511 | brickwall, concretefloor, marble |
| `map8.x` | 2.38 | 2 | 595 | 1,027 | concretefloor, brickwall |
| `map5_a2.x` | 2.35 | 3 | 424 | 724 | concretefloor_a2, brickwall_a2, marble_a2 |
| `map21.x` | 1.48 | 3 | 1,034 | 1,730 | brickwall, concretefloor, white |
| `map15.x` | 1.30 | 2 | 479 | 833 | concretefloor, brickwall |
| `map3_a2.x` | 1.15 | 2 | 539 | 923 | concretefloor_a2, brickwall_a2 |
| `endingscene.b3d` | 1.00 | 17 | 2,813 | 4,663 | brickwall x4, concretefloor x3, marble x4, white x4, door_1 x2 |
| `map0.x` | 1.00 | 3 | 296 | 374 | concretefloor, brickwall, white |
| `map0_a2.x` | 1.00 | 6 | 469 | 815 | brickwall_a2, concretewall_a2, brickwall, concretewall, marble, concretefloor_a2 |
| `map11.x` | 1.00 | 2 | 361 | 641 | concretefloor, brickwall |
| `map16.x` | 1.00 | 4 | 1,081 | 1,809 | concretefloor, brickwall, white, marble |
| `map2_a2.x` | 1.00 | 2 | 317 | 557 | concretefloor_a2, brickwall_a2 |
| `map_a1_transition.x` | 1.00 | 4 | 1,431 | 2,367 | concretefloor, brickwall, marble, white |
| `map_elevator.x` | 1.00 | 2 | 46 | 86 | brickwall, concretefloor |
| `map_elevator_end.x` | 1.00 | 2 | 287 | 505 | concretefloor, brickwall |
| `mapending.x` | 1.00 | 4 | 1,268 | 2,124 | brickwall, concretefloor, marble, white |
| `mapending_a2.x` | 1.00 | 5 | 816 | 1,380 | brickwall_a2, concretefloor_a2, marble_a2, white, concretefloor |
| `map22.x` | 0.95 | 2 | 285 | 501 | brickwall, concretefloor |
| `map4_a2.x` | 0.85 | 2 | 563 | 955 | concretefloor_a2, brickwall_a2 |
| `elevator.x` | 0.80 | 2 | 265 | 463 | concretefloor, brickwall |
| `act_maze.x` | 0.78 | 2 | 727 | 1,209 | brickwall, concretefloor |
| `map17.x` | 0.68 | 2 | 527 | 921 | concretefloor, brickwall |
| `map13.x` | 0.55 | 2 | 277 | 489 | brickwall, concretefloor |
| `map20.x` | 0.35 | 3 | 1,769 | 2,989 | concretefloor, brickwall, white |
| `map23.x` | 0.28 | 2 | 411 | 727 | brickwall, concretefloor |
| `map28.x` | 0.20 | 2 | 399 | 671 | brickwall, concretefloor |
| `map1.x` | 0.10 | 2 | 339 | 438 | concretefloor, brickwall |
| `ending.x` | 0.00 | 3 | 1,344 | 2,166 | brickwall, concretefloor, white |
| `map/radio.x` | 0.00 | 1 | 2,042 | 1,700 | radio |
| `map10.x` | 0.00 | 2 | 339 | 605 | concretefloor, brickwall |
| `map9.x` | 0.00 | 2 | 339 | 601 | brickwall, concretefloor |

## Appendix B: the draw-counting program

From the repository root, with `OUT` any folder outside the repository:

```
python3 tools/assets build --out $OUT/packs
python3 $OUT/meshes.py $OUT/packs $OUT/meshes.txt       # also writes $OUT/mental.h
g++ -std=c++17 -O2 -ffp-contract=off -Isrc -o $OUT/count $OUT/count.cpp \
    src/engine/scene/{scene,view_cull,frustum,camera,brush}.cpp \
    src/game/{floor_stack,floor_placement,floor_sign,generation}.cpp src/core/blitz_primitives.cpp \
    src/engine/anim/{anim_instance,skin_model}.cpp src/engine/draw2d/canvas_text.cpp \
    src/engine/assets/{mesh_entry,font_entry}.cpp src/debug/fly_path.cpp
$OUT/count $OUT/meshes.txt 2.8 0 0     # fog end, section (0 upper, 2 second area), look all round (0 or 1)
```

`meshes.py`:

```python
# Writes meshes.txt from the converted game.pak (per collapsed mesh: name, surfaces, triangles, vertices,
# bounds, then one "texture|texture_count|triangles|vertices" word per surface) and mental.h (the enemy's
# entry, for skin.cpp).
# Usage (repository root): python3 meshes.py <packs dir> <out file>; mental.h is written beside <out file>.
import os
import struct
import sys
sys.path.insert(0, 'tools')
from assets.pack import read_pack
from shader_variants import read_surfaces

HDR = struct.Struct('<4sHHHHIIIIIIIII')
SURFACE = 56
_, entries = read_pack(sys.argv[1] + '/game.pak')
for e in entries:
    if e['path'].endswith('mental.b3d.h'):
        with open(os.path.join(os.path.dirname(sys.argv[2]), 'mental.h'), 'wb') as out:
            out.write(e['data'])
        print('mental.h: meta0', e['meta0'], 'meta1', e['meta1'])
with open(sys.argv[2], 'w') as out:
    for e in entries:
        if e['type'] != 4 or not e['path'].endswith('.m'):
            continue
        blob = e['data']
        surf_off = HDR.unpack_from(blob, 0)[8]
        surfaces = read_surfaces(e['path'], blob)
        lo, hi = [1e30] * 3, [-1e30] * 3
        for i in range(len(surfaces)):
            vc, _tc, voff, ioff = struct.unpack_from('<IIII', blob, surf_off + i * SURFACE)
            stride = (ioff - voff) // vc
            for v in range(vc):
                p = struct.unpack_from('<3f', blob, voff + v * stride)
                lo = [min(a, b) for a, b in zip(lo, p)]
                hi = [max(a, b) for a, b in zip(hi, p)]
        if not surfaces:
            lo = hi = [0.0] * 3
        words = [e['path'][:-2], str(len(surfaces)), str(sum(s.triangles for s in surfaces)),
                 str(sum(s.vertices for s in surfaces))] + [repr(x) for x in lo + hi]
        words += ['%s|%d|%d|%d' % (s.textures[0]['name'] if s.textures else '-', len(s.textures),
                                   s.triangles, s.vertices) for s in surfaces]
        out.write(' '.join(words) + '\n')
```

`count.cpp`:

```cpp
// Counts what SceneRenderer would submit, with the game's own generation, floor stack, culling, scene and
// publish code. No GL. The camera follows the debug fly path (src/debug/fly_path.cpp).
// Usage: count <meshes.txt> <fog end> <section 0|1|2> <look around 0|1>
#include "core/blitz_primitives.h"
#include "debug/fly_path.h"
#include "engine/scene/scene.h"
#include "engine/scene/snapshot.h"
#include "engine/scene/view_cull.h"
#include "game/floor_placement.h"
#include "game/floor_stack.h"
#include "game/generation.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <vector>

struct Surface {
    std::string texture;
    int textures, triangles, vertices;
};
struct Mesh {
    std::string name;
    bool sign = false; // the floor sign's cube
    float lo[3], hi[3];
    std::vector<Surface> surfaces;
};
// Programs, in the renderer's terms.
enum Program { kFfp, kLightmap, kBump, kSign };
static const int kUniformCalls[] = {10, 15, 15, 6}; // glUniform* calls per draw, scene_renderer.cpp

static Program ProgramOf(const Surface &s) {
    if (s.textures == 2) return kLightmap;
    if (s.texture == "gfx/brickwall.jpg.t9" || s.texture == "gfx/brickwall_a2.jpg.t9") return kBump; // bump_maps.h
    return kFfp;
}

enum Stat { kRooms, kSigns, kDraws, kTriangles, kVertices, kPrograms, kTextures, kUniforms, kBumpDraws,
            kMergedDraws, kInstancedDraws, kSavedByMerging, kSavedByInstancing, kGlimpses, kStats };
static const char *kStatName[kStats] = {"rooms drawn", "signs drawn", "draw calls", "triangles", "vertices",
    "program switches", "texture changes", "glUniform calls", "world_ffp_bump draws",
    "draws if merged per program+texture", "draws if instanced per mesh+surface",
    "draws saved by merging (same frame)", "draws saved by instancing", "glimpses in view"};

int main(int argc, char **argv) {
    if (argc != 5) return 2;
    std::map<std::string, Mesh> meshes;
    std::ifstream in(argv[1]);
    for (std::string line; std::getline(in, line);) {
        std::istringstream words(line);
        Mesh m;
        int n, triangles, vertices;
        words >> m.name >> n >> triangles >> vertices;
        for (float &v : m.lo) words >> v;
        for (float &v : m.hi) words >> v;
        for (int i = 0; i < n; ++i) {
            std::string w;
            words >> w;
            std::replace(w.begin(), w.end(), '|', ' ');
            std::istringstream part(w);
            Surface s;
            part >> s.texture >> s.textures >> s.triangles >> s.vertices;
            m.surfaces.push_back(s);
        }
        meshes[m.name] = m;
    }
    Mesh cube;
    cube.sign = true;
    for (int c = 0; c < 3; ++c) { cube.lo[c] = -1; cube.hi[c] = 1; }

    const float fogEnd = std::atof(argv[2]);
    const auto section = static_cast<game::Section>(std::atoi(argv[3]));
    const bool lookAround = std::atoi(argv[4]) != 0;
    const bool second = section == game::Section::Second;
    std::vector<int> frames[kStats];
    std::map<std::string, long> floorsPerRoom;
    long sameRoom[16] = {};
    long floorsTotal = 0, mapVertices = 0, mapTriangles = 0;
    const int seeds = 40;

    for (int seed = 1; seed <= seeds; ++seed) {
        static game::MapPlan plan;
        core::blitz::Random rng;
        rng.Seed(seed);
        game::CreateMap(rng, section, plan);
        game::CreateGlimpses(rng, section, plan);
        auto scene = std::make_unique<scene::Scene>();
        auto stack = std::make_unique<game::FloorStack>();
        // Dummy pointers: the floor stack and the scene store them and never follow them.
        game::SignResources signs;
        signs.cube = reinterpret_cast<const render::Mesh *>(&cube);
        signs.texture = scene->AddTexture(reinterpret_cast<const render::Texture *>(&cube), 9);
        signs.font = reinterpret_cast<const render::Font *>(&cube);
        static assets::FontView noGlyphs{};
        stack->SetSignResources(signs, &noGlyphs);
        for (int i = 0; i < game::kFloorSlots; ++i) {
            if (plan.floors[i].room == game::Room::None) continue;
            const auto it = meshes.find(game::RoomName(plan.floors[i].room));
            if (it == meshes.end()) return 1;
            game::FloorRoom room;
            room.mesh = reinterpret_cast<const render::Mesh *>(&it->second);
            room.bounds.a = core::b3d::Vec3(it->second.lo[0], it->second.lo[1], it->second.lo[2]);
            room.bounds.b = core::b3d::Vec3(it->second.hi[0], it->second.hi[1], it->second.hi[2]);
            stack->AddFloor(*scene, room, i, nullptr);
            ++floorsPerRoom[it->first];
            ++floorsTotal;
            for (const Surface &s : it->second.surfaces) { mapVertices += s.vertices; mapTriangles += s.triangles; }
        }
        const scene::EntityId camera = scene->CreateCamera();
        scene->CameraRange(camera, 0.001f, 10.0f); // game.bb:474
        scene->CameraFogMode(camera, 1);
        scene->CameraFogRange(camera, 1.0f, fogEnd);
        debug::FlyPath path;
        static scene::Snapshot snap;
        // The second area has floors 140 to 168: the same path, 280 units lower and 28 floors long.
        const float length = second ? path.OneWayLength() * 28 / 40 : path.OneWayLength();
        for (float d = 0; d < length; d += 0.25f) {
            const debug::FlyPose pose = path.At(d);
            const float y = pose.y - (second ? 280.0f : 0.0f);
            for (int view_i = 0; view_i < (lookAround ? 24 : 1); ++view_i) {
                const float yaw = lookAround ? (view_i / 3) * 45.0f : 0.0f;
                const float pitch = lookAround ? (view_i % 3 - 1) * 45.0f : 0.0f;
                scene->PositionEntity(camera, pose.x, y, pose.z);
                scene->RotateEntity(camera, pitch, pose.yaw + yaw, 0);
                scene::ViewCull view;
                view.Begin(scene->WorldTransform(camera), *scene->Camera(camera), 1);
                stack->Update(*scene, view, game::PlayerFloorAtY(y - 0.58f));
                scene->Publish(snap);

                int f[kStats] = {};
                int lastProgram = -1;
                std::string lastTexture;
                std::set<std::pair<int, std::string>> merged;
                std::set<std::pair<const void *, int>> instanced;
                std::map<const void *, int> copies;
                const auto draw = [&](Program p, const std::string &texture, const void *mesh, int surface) {
                    ++f[kDraws];
                    if (p != lastProgram) { ++f[kPrograms]; lastProgram = p; }
                    if (texture != lastTexture) { ++f[kTextures]; lastTexture = texture; }
                    f[kUniforms] += kUniformCalls[p];
                    if (p == kBump) ++f[kBumpDraws];
                    merged.insert({p, texture});
                    instanced.insert({mesh, surface});
                };
                for (unsigned i = 0; i < snap.itemCount; ++i) {
                    const scene::DrawItem &item = snap.items[i];
                    const Mesh &m = *reinterpret_cast<const Mesh *>(item.mesh);
                    scene::Box box;
                    box.a = core::b3d::Vec3(m.lo[0], m.lo[1], m.lo[2]);
                    box.b = core::b3d::Vec3(m.hi[0], m.hi[1], m.hi[2]);
                    if (!m.sign && m.surfaces.empty()) continue;
                    if (view.TestModel(item.tform, box, scene::CullTarget{}) != scene::CullResult::Visible) continue;
                    if (m.sign) { // the cube, then its glyph quads (one draw, a mesh of its own)
                        ++f[kSigns];
                        draw(kFfp, "sign", item.mesh, 0);
                        draw(kSign, "font", item.mesh, 1 + static_cast<int>(i));
                        f[kTriangles] += 12 + 4;
                        f[kVertices] += 24 + 24;
                    } else {
                        ++f[kRooms];
                        ++copies[item.mesh];
                        for (int k = static_cast<int>(m.surfaces.size()) - 1; k >= 0; --k) { // model.cpp queue order
                            draw(ProgramOf(m.surfaces[k]), m.surfaces[k].texture, item.mesh, k);
                            f[kTriangles] += m.surfaces[k].triangles;
                            f[kVertices] += m.surfaces[k].vertices;
                        }
                    }
                }
                f[kMergedDraws] = static_cast<int>(merged.size());
                f[kInstancedDraws] = static_cast<int>(instanced.size());
                f[kSavedByMerging] = f[kDraws] - f[kMergedDraws];
                f[kSavedByInstancing] = f[kDraws] - f[kInstancedDraws];
                const core::b3d::Transform &c = scene->WorldTransform(camera);
                for (int g = 0; g < plan.glimpseCount; ++g) { // ScaleSprite 0.3 (game.bb:2133), free view mode
                    const core::b3d::Vec3 p(plan.glimpses[g].x, plan.glimpses[g].y, plan.glimpses[g].z);
                    const core::b3d::Vec3 r = c.m.i * 0.3f, u = c.m.j * 0.3f;
                    const core::b3d::Vec3 quad[4] = {p - r + u, p + r + u, p + r - u, p - r - u};
                    if (view.TestPoints(quad, 4, scene::CullTarget{}) == scene::CullResult::Visible) ++f[kGlimpses];
                }
                for (int s = 0; s < kStats; ++s) frames[s].push_back(f[s]);
                int most = 0;
                for (const auto &kv : copies) most = std::max(most, kv.second);
                ++sameRoom[std::min(most, 15)];
            }
        }
    }

    const size_t n = frames[0].size();
    std::printf("fog end %.1f, section %d, look around %d, %d seeds, %zu frames\n", fogEnd, static_cast<int>(section),
                lookAround ? 1 : 0, seeds, n);
    for (int s = 0; s < kStats; ++s) {
        std::vector<int> v = frames[s];
        std::sort(v.begin(), v.end());
        double sum = 0;
        for (int x : v) sum += x;
        std::printf("  %-38s avg %8.2f  p50 %5d  p95 %5d  p99 %5d  max %5d\n", kStatName[s], sum / n, v[n / 2],
                    v[(n - 1) * 95 / 100], v[(n - 1) * 99 / 100], v[n - 1]);
    }
    std::printf("  frames by the most visible copies of one room mesh:");
    for (int k = 0; k < 16; ++k)
        if (sameRoom[k]) std::printf(" %d:%.1f%%", k, 100.0 * sameRoom[k] / n);
    std::printf("\n  per map: floors %.1f, room vertices %.0f, room triangles %.0f\n", double(floorsTotal) / seeds,
                double(mapVertices) / seeds, double(mapTriangles) / seeds);
    std::vector<std::pair<long, std::string>> use;
    for (const auto &kv : floorsPerRoom) use.push_back({kv.second, kv.first});
    std::sort(use.rbegin(), use.rend());
    std::printf("  floors per map by room:");
    for (const auto &u : use) std::printf(" %s=%.2f", u.second.c_str(), double(u.first) / seeds);
    std::printf("\n");
}
```

## Appendix C: the enemy skin program

```
g++ -std=c++17 -O2 -ffp-contract=off -Isrc -o $OUT/skin $OUT/skin.cpp \
    src/engine/anim/{anim_instance,skin_model}.cpp src/engine/assets/mesh_entry.cpp
$OUT/skin $OUT/mental.h 3348 5412
```

```cpp
#include "engine/anim/anim_instance.h"
#include "engine/anim/skin_model.h"
#include "engine/assets/mesh_entry.h"
#include "engine/assets/pack.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <set>
#include <vector>
// Usage: skin <mental.h> <vertices> <triangles>: which palette objects the vertices use, and how large the palette gets.
int main(int argc, char **argv) {
    std::ifstream f(argv[1], std::ios::binary);
    std::vector<std::uint8_t> data((std::istreambuf_iterator<char>(f)), {});
    assets::Entry e{};
    e.meta0 = std::atoi(argv[2]);
    e.meta1 = std::atoi(argv[3]);
    e.dataSize = data.size();
    assets::MeshView view;
    if (assets::ParseMesh(e, data.data(), data.size(), view) != assets::ParseStatus::Ok) return 1;
    std::set<int> used;
    long bones[5] = {};
    for (unsigned s = 0; s < view.surfaceCount; ++s) {
        const auto r = view.Surface(s);
        for (unsigned v = 0; v < r.vertexCount; ++v) {
            const std::uint8_t *p = data.data() + r.vertexOffset + v * r.stride + r.skinOffset;
            int live = 0;
            for (int k = 0; k < 4 && p[k] != 255; ++k) { used.insert(p[k]); ++live; }
            if (live == 0) used.insert(0); // no bone: the mesh object
            ++bones[live];
        }
    }
    anim::SkinModel model;
    const char *error = nullptr;
    if (!model.Build(view, error)) return 1;
    std::printf("objects %u, used by vertices %zu, frames %u; vertices by bone count 0:%ld 1:%ld 2:%ld 3:%ld 4:%ld\n",
                model.ObjectCount(), used.size(), model.FrameCount(), bones[0], bones[1], bones[2], bones[3], bones[4]);
    float maxRot = 0, maxTrans = 0, maxVertex = 0;
    static anim::BonePalette palette;
    for (float t = 0; t < model.FrameCount(); t += 0.5f) {
        anim::AnimInstance::BuildPalette(model, t, palette);
        for (int k : used)
            for (int c = 0; c < 12; ++c) {
                const float a = std::fabs(palette.m[k][c]);
                if (c % 4 == 3) maxTrans = std::fmax(maxTrans, a);
                else maxRot = std::fmax(maxRot, a);
            }
    }
    for (unsigned s = 0; s < view.surfaceCount; ++s) {
        const auto r = view.Surface(s);
        for (unsigned v = 0; v < r.vertexCount; ++v)
            for (int c = 0; c < 3; ++c)
                maxVertex = std::fmax(maxVertex, std::fabs(reinterpret_cast<const float *>(data.data() + r.vertexOffset + v * r.stride)[c]));
    }
    // A half-float (GL_RGBA16F) palette texture: round every entry to binary16 and skin every vertex both ways.
    double worst = 0;
    for (float t = 0; t < model.FrameCount(); t += 0.5f) {
        anim::AnimInstance::BuildPalette(model, t, palette);
        for (unsigned su = 0; su < view.surfaceCount; ++su) {
            const auto r = view.Surface(su);
            for (unsigned v = 0; v < r.vertexCount; ++v) {
                const std::uint8_t *base = data.data() + r.vertexOffset + v * r.stride;
                const int k = base[r.skinOffset] == 255 ? 0 : base[r.skinOffset];
                const float *pos = reinterpret_cast<const float *>(base);
                double d2 = 0;
                for (int row = 0; row < 3; ++row) {
                    const float *m = &palette.m[k][row * 4];
                    float full = m[3], half = static_cast<float>(static_cast<_Float16>(m[3]));
                    for (int c = 0; c < 3; ++c) {
                        full += m[c] * pos[c];
                        half += static_cast<float>(static_cast<_Float16>(m[c])) * pos[c];
                    }
                    d2 += double(full - half) * double(full - half);
                }
                worst = std::fmax(worst, std::sqrt(d2));
            }
        }
    }
    // game.bb:2019 ScaleEntity 0.15; 544 px cover 1.5 units at 1 unit distance (800 x 600 original vertical angle).
    std::printf("half-float palette: worst vertex error %.5f model units = %.5f world units = %.2f px at 1 unit distance\n",
                worst, worst * 0.15, worst * 0.15 * 544.0 / 1.5);
    std::printf("largest |rotation/scale entry| %.4f, largest |translation entry| %.4f, largest |vertex coordinate| %.4f\n",
                maxRot, maxTrans, maxVertex);
}
```

Its output:

```
objects 36, used by vertices 20, frames 305; vertices by bone count 0:0 1:3348 2:0 3:0 4:0
half-float palette: worst vertex error 0.00947 model units = 0.00142 world units = 0.52 px at 1 unit distance
largest |rotation/scale entry| 1.0000, largest |translation entry| 23.9448, largest |vertex coordinate| 9.5860
```

## Appendix D: the menu letter program

`python3 $OUT/glyphs.py $OUT/packs`, from the repository root.

```python
# Letters (one draw call each) on the Credits screen, from the strings, the baked menu fonts and the
# screen's layout constants (src/app/screens/credits_screen.cpp). Greedy word wrap like ui::Wrap.
# Usage (repository root): python3 glyphs.py <packs dir>
import re
import sys
sys.path.insert(0, 'tools')
sys.path.insert(0, 'tests')
from assets.pack import read_pack
import font_reader

_, entries = read_pack(sys.argv[1] + '/menu.pak')
fonts = {e['path'].rsplit('.', 1)[1]: font_reader.read_entry(e['data'], (e['meta0'], e['meta1']))
         for e in entries if 'menu.ttf' in e['path']}
small, large = fonts['f24'], fonts['f30']
for language in ('en', 'ru'):
    strings = {}
    for line in open(f'assets/strings/{language}.txt', encoding='utf-8'):
        if '=' in line and not line.startswith('#'):
            key, value = line.split('=', 1)
            strings[key.strip()] = value.strip()
    source = open('src/app/screens/credits_screen.cpp', encoding='utf-8').read()
    lines = []
    for kind, key in re.findall(r'\{Kind::(Heading|Paragraph), "([^"]+)"\}', source):
        font = large if kind == 'Heading' else small
        wrapped, current = [], ''
        for word in strings[key].split(' '):
            joined = (current + ' ' + word).strip()
            if font.string_width(joined) > 800 and current:
                wrapped.append(current)
                current = word
            else:
                current = joined
        wrapped.append(current)
        for i, text in enumerate(wrapped):
            before = (18 if kind == 'Heading' else 6) if i == 0 else 0
            lines.append((before, font.font_height(), text))

    def view(first):
        y, shown, letters = 84, 0, 0
        for i, (before, height, text) in enumerate(lines[first:]):
            y += 0 if i == 0 else before
            if y + height > 488:
                break
            y += height
            shown += 1
            letters += sum(c != ' ' for c in text)
        return shown, letters

    views = [view(i) for i in range(len(lines))]
    print(language, 'lines', len(lines), '| top view: lines, letters', views[0],
          '| densest view: letters', max(v[1] for v in views))
```
