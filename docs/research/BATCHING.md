# Research: batching and GPU instancing on the PS Vita (2026-12-22)

Research only: nothing in the game changed, nothing was built for the Vita or run on it.

## The answer in plain words

- **Can it be done?** Yes. The Vita can draw many copies of a model in one call, and our graphics library (vitaGL) passes
  that through. (Read in the code; this project has never run it on a console.)
- **Is it worth it for the 3D world? No.** A frame is small: about 9 draw calls and 1,400 triangles on a normal floor, at
  most 20 along the walked paths, 33 in the most extreme view counted. In your benchmark the console spent its time
  filling pixels, which batching does not reduce. On a normal floor the best 3D case saves about 6 draw calls: my estimate
  is under 0.2 ms of a 16.7 ms frame.
- **Static geometry** is already batched as far as it matters: a room is one draw call per texture (usually two: brick and
  concrete). Rooms are not merged with each other.
- **Buttons, doors, signs, glimpses:** there are never many at once. Not worth it.
- **Many enemies:** drawing them in one call is possible with a new shader, but one event shows at most 4 identical
  enemies. It would save 3 draw calls and no graphics work. Not for this game; keep it for Containment Breach.
- **Unity's "GPU (Batched)"** groups the skinning *calculation* (compute shaders), not the drawing. Our libraries have no
  compute shaders, so there is nothing to copy. The game already skins on the graphics chip.
- **One real exception: text.** Every letter is its own draw call: up to about 720 on the Credits screen. Grouping them is
  a small change with no new shader. Nobody has reported slow menus, so **measure first** (a few minutes with PSVShell,
  [last section](#8-the-smallest-measurement)). That same measurement tells whether any estimate here is too low.

## Candidates

"Draws" are draw calls per frame. Draw counts are **computed** (section 1); time saved is **estimated** (no per-draw time
has ever been measured here): 5 to 30 µs of render-thread CPU per 3D draw, 3 to 10 µs per letter. **GPU:** no candidate
saves vertex or pixel work, except CPU skinning (less vertex work, not quantified).

| Candidate and what changes | Draws saved | Render-thread CPU saved per frame (estimate) | New shader bakes on your Vita | Memory | Risk | Verdict |
|---|---|---|---|---|---|---|
| **Text:** `painter::DrawText` sends one vertex list per string, not one quad per letter | Credits up to ~720 → ~20 | 700 × 3..10 µs = **2..7 ms** on that screen; nothing during play | 0 | ~100 KB vertex buffer | Low | **Worth it only if section 8 shows heavy menus.** Do it in the CB engine |
| **Rooms merged:** one world-space buffer per texture, made at run start, floor ranges drawn | 8.9 → 2.7 average (worst walked 16 → 5, second area 20 → 9; extreme view 33 → 6) | 6..11 × 5..30 µs = 0.03..0.33 ms (extreme view up to 0.8 ms) | 0 | ~3.5 MB per map | Medium to high: culling, draw order, rebuild on every restart | Not worth it |
| **Rooms instanced:** floors with the same room share a call | 3 average, 10 worst walked | 3..10 × 5..30 µs = 0.02..0.3 ms | 2 (instanced `world_ffp`, `world_ffp_bump`) | few KB | Medium: draw order | Not worth it |
| **Floor signs instanced** | 1 (5 with 15-unit fog) | 1..5 × 5..30 µs = up to 0.15 ms | 0 if the row above is built, else 1 | few KB | Low | Not worth it |
| **Buttons, doors, platforms** merged on the CPU, per texture | up to 5, a few events only | up to 5 × 5..30 µs = 0.15 ms | 0 | few KB | Low | Not worth it |
| **Glimpse sprites** merged, per texture | up to 2 (0.1 visible on average) | ~0 | 0 | none | Blend order | Not worth it |
| **Skinned enemies instanced:** palettes in a uniform buffer, instance number picks one | 3 in the biggest event (up to 15 with the debug spawner) | 3 × 10..40 µs = up to 0.12 ms | 1 | 7 KB per frame for 4 palettes | High: unproven path, unknown limits | **Not for this game; CB later** |
| **Skinning on the CPU** (NEON) so that enemies can be merged | 3 | **a loss:** costs about 0.07..0.17 ms per enemy | 0 | ~67 KB per enemy per frame in flight | Medium | Not worth it |
| **Ending scene:** the asset converter puts its lightmaps in one atlas | 17 → 5, second ending only | 12 × 5..30 µs = 0.06..0.36 ms | 0 | atlas texture | Medium: bleeding between lightmaps | Not worth it |
| **Unity-style batched compute skinning** | none (not draw calls) | none | - | - | - | **Not possible** (no compute shaders) |

---

## Evidence

Tags: **measured** (on the owner's Vita, quoted from the docs), **computed** (on the cloud machine from the game's own
code and data, or arithmetic), **estimated** (my judgement), **unknown**.

### 1. What a frame draws today

Order (code): the scene target (4x MSAA) gets the world in Blitz order, then the vignette sprite, then the blur history
drawn over it and copied; `post_final` puts it on the display; the 2D layer is drawn last
(`src/engine/render/scene_renderer.cpp:1241-1321`, `:1327-1379`, `:1435-1460`). In normal play the fixed passes add **3
draws and 1 full-screen copy**: vignette, blur, `post_final`.

**Measured** (debug scenes): floor 0 at 11-18 draws and 650-750 triangles, ending scene 18 draws and 2,815 triangles
(D-135); flying through 61 floors up to 24 draws and 5,436 triangles, about 9 floors drawn at most (D-136).

**Computed**, rooms and signs only (glimpses, 0.1 on average, and the two cubes at the start are extra), average / 95th
percentile / maximum:

| Per frame | Normal floor walk, upper sector (fog end 2.8) | Second area walk (fog end 2.8) | Worst: fog end 15, looking all round |
|---|---|---|---|
| Draw calls | 8.9 / 11 / 16 | 9.7 / 14 / 20 | 16.4 / 25 / 33 |
| Triangles | 1,427 / 2,630 / 4,024 | 1,228 / 1,826 / 2,448 | 2,308 / 4,115 / 6,795 |
| Vertices | 1,957 / 3,502 / 5,261 | 2,127 / 3,142 / 4,176 | 3,212 / 5,601 / 9,095 |
| Program switches | 8 / 10 / 14 | 7 / 10 / 14 | 14 / 21 / 28 |
| Texture changes | 8 / 11 / 16 | 9 / 13 / 19 | 16 / 25 / 33 |
| `glUniform*` calls | 108 / 135 / 177 | 115 / 165 / 217 | 189 / 280 / 360 |

*How it was counted:* the unchanged `generation.cpp`, `floor_stack.cpp`, `view_cull.cpp` and `scene.cpp` compiled for the
host, mesh bounds and surfaces from the packs that `tools/assets` makes from `reference/`, the camera on the debug fly path
(`src/debug/fly_path.cpp`, a sample every 0.25 units), 40 seeds; "looking all round" is 8 yaws by 3 pitches at each sample.
Switches and uniform calls follow the renderer's draw order. **Not simulated:** floor events (their enemies, objects, fog
and light). The path crosses walls in unusual rooms. The harness is not committed.

**Events, computed from the code** (not simulated):

- Ending 1 (floor 127): the rooms, 7 cubes (2 platforms, 5 buttons, `game.bb:3833-3869`), 2 enemies (`:3893-3895`).
- Ending 2: the rooms, a door, 2 buttons, a wall (`:4101-4123`), 4 enemies (`:4086-4089`); then the ending scene, 17
  lightmapped surfaces, 2,813 triangles, 4,663 vertices, plus 2 enemies (`:4248-4253`). With the vignette that is 18 draws
  and 2,815 triangles, the same as measured in D-135.
- Most identical enemies from one event: **4** (`game.bb:3677-3680`, `3752-3755`, `4086-4089`, all one texture).
- One enemy: 1 draw, 5,412 triangles, 3,348 vertices, a 1,728-byte bone palette.
- Enemy benchmark: up to 5 enemies, 4.5k-29k triangles per frame (**measured**, D-108).
- Debug spawner, 16 enemies: +16 draws, +86,592 triangles, +53,568 vertices.

**Which part of the frame is the limit**

- **Pixel stage.** **Measured** (D-108): the swap wait is 75-91 % of the frame; frame time doubles (x1.94) at half the GPU
  clock; ARM 444 against 333 makes no difference; 4x MSAA costs 10-11 %. This was before the brick relief shader (D-183),
  which adds pixel work.
- **Vertex stage.** Not the limit up to 29k triangles (**measured**: 4.5k to 29k gave the same frame time). Above that,
  for example 16 enemies: **unknown**.
- **Render thread CPU (core 0).** Roughly 1 to 2.8 ms of an 11.1 ms unlocked frame (**computed** from the swap-wait share;
  it includes all draws and the 2D layer). Far from the 16.7 ms budget.
- **Simulation thread (core 1).** 18-39 ms per tick in the benchmark (**measured**, cause **unknown**; no late ticks in
  normal play). Building one enemy pose takes about 115 µs (**measured**, D-140). Draw calls are made on core 0, so
  batching touches none of this.

### 2. How static geometry is batched today

- The converter collapses each `.x` file into one mesh and keeps one surface per brush (`tools/assets/mesh.py:977-1005`).
  Each surface has its own vertex and index buffer and is one draw call (`src/engine/render/mesh.h:6`). No mesh has two
  surfaces with the same brush (**computed** over all 49), so there is nothing left to merge inside a mesh.
- A usual room is two surfaces: brick wall (`world_ffp_bump`) and concrete floor (`world_ffp`). `map0_a2` has 6, the
  ending scene 17.
- Each floor is its own entity sharing the GPU mesh (`src/game/floor_placement.cpp:52`), with its own matrix
  (`scene_renderer.cpp:826`), culled as a floor and again as an item. Nothing is merged across floors or by texture, and
  draws are not sorted by state.
- Copies do occur: in 84 % of normal frames at least two visible floors use the same room mesh (**computed**).
- The floor sign text is already batched, all letters of a sign in one draw (`scene_renderer.cpp:980-1038`): the pattern
  to copy for menu text. Menu and HUD text is one `glDrawArrays` per letter (`src/engine/render/painter.cpp:59-67`, loop at
  `:160-190`). Credits letters, **computed** from the strings and font: about 470 at the top, about 720 at the densest
  scroll position; the main menu about 80.

### 3. Moving and repeated objects

- Signs: at most 2 visible with fog end 2.8, 6 with 15 (**computed**). Same cube and picture, different letters.
- Glimpses: 0.1 visible on average, at most 3 (7 with fog end 15) (**computed**). Four textures, alpha blended, so they
  must stay in far-to-near order.
- Buttons, doors, walls, platforms are `CreateCube` entities made by single events: at most 7 together (ending 1). Each is
  24 vertices, so merging them on the CPU needs no shader, and saves almost nothing.
- Merging *rooms* on the CPU every frame would transform 2,000 to 5,000 vertices to save the same few draws: about as
  costly as what it saves (**estimated**).
- Merging rooms once at load: a whole map is 168 floors, about 110,000 vertices and 73,000 triangles (**computed**, seeds
  1-3), about 3.5 MB with tangents. Drawn whole it would feed every floor to the vertex stage each frame, so it needs
  floor ranges; 16-bit indices stop at 64,000 vertices per buffer (`gxm.h:931`).

### 4. What the hardware and libraries offer

GXM (`reference/vita/vita-headers/include/psp2/gxm.h`):

- `sceGxmDrawInstanced(..., indexCount, indexWrap)` (`:1638`). Each vertex stream steps per vertex or per instance
  (`SceGxmIndexSource`, `:930-935`; 16-bit values below 64,000).
- 16 attributes, 16 streams, 14 uniform buffers (`:1285-1288`); vertex textures (`:1617`) and vertex uniform buffers
  (`:1630`).

vitaGL, pinned a226645 (`third_party/vitaGL/source/`), built by us with `NO_DEBUG=1` (`cmake/VitaGL.cmake:33`):

- `glDrawElementsInstanced` (`draw.c:561-599`) calls `sceGxmDrawInstanced` with the mesh's own index buffer and
  `indexWrap = count`. `glDrawArraysInstanced` likewise (`draw.c:290-339`).
- `glVertexAttribDivisor` (`custom_shaders.c:3519-3549`): 0 or 1 only; in our build a higher value becomes 1 silently.
  The stream's index source follows it (`:1746-1756`).
- Instance number in a shader: the GLSL translator writes `int gl_InstanceID : INSTANCE`
  (`utils/glsl_utils.c:1429, 1466`), so our Cg shaders would declare an input with the `INSTANCE` semantic. **Never tried
  with our Shader Baker.**
- `glMultiDrawElements` is a loop of `glDrawElements` (`draw.c:404-418`): it saves nothing.
- Precompiled programs: `glProgramBinary` links the stored binary through the normal path (`custom_shaders.c:2337-2366`),
  and uniform block descriptions are stored in it (`:717-757`, `:841`). Instancing does not need runtime compilation.
- Uniform limit: vitaGL reports 128 vertex vectors (`get_info.c:682`) and, elsewhere, 2,048 components (`:477`). Neither
  is a measured GXM limit; the real one is **unknown**.
- Uniform buffers: `glBindBufferBase` (`custom_shaders.c:3770`), bound per draw (`:157-235`). Size limit and the cost of
  indexing one with a computed index: **unknown**.
- Vertex texture fetch: vitaGL binds vertex textures (`custom_shaders.c:1505`). Its only 4-channel float format is
  `GL_RGBA16F` (`textures.c:798`), half precision; GXM has no 4 x 32-bit float texture (`gxm.h:472-484`).
- No compute shaders or transform feedback (`vitaGL.h`: no such symbols).
- What a normal draw costs in vitaGL: texture set, attribute layout, vertex program lookup (`utils/gxm_utils.c:121`),
  uniform buffer copy, streams, `sceGxmDraw` (`custom_shaders.c:1453-1770`). If this cost ever matters, the vitaGL build
  flag `HAVE_VERTEX_LAYOUT_CACHE=1` (`README.md:84`) is a cheaper lever than batching; its effect and side effects were
  **not checked**.

Imagination (the GPU's maker) describes batching as a remedy for CPU cost: state changes cause
["CPU overhead in the graphics driver"](https://docs.imgtec.com/starter-guides/powervr-architecture/html/topics/rules/do-group-per-material.html),
and many light draws can ["lead to a CPU bottleneck"](https://docs.imgtec.com/performance-guides/graphics-recommendations/html/topics/determining-optimal-draw-call-size.html).

### 5. Can skinned meshes be instanced?

Technically yes, with these conditions:

- **The palettes need another home.** `world_skinned` holds 36 x 3 = 108 vectors and uses 116 of the reported 128
  (`shaders/world_skinned.vert:23`), so the default uniforms fit one enemy. Four enemies need a uniform buffer (432
  vectors, about 7 KB) or a float texture (half precision, or a hand-made GXM format). Both are unproven here.
- **One texture per call.** The 4 identical enemies of an event qualify; mixed kinds would need an atlas.
- **Per-enemy data** (matrix, brush colour, fog off for `EntityFX 8`, which ending 1 sets on one enemy, `game.bb:3897`)
  must travel per instance or split the group.
- **Gain:** draw calls only. The GPU still transforms every vertex and fills every pixel; the pose and collision work on
  the CPU is unchanged.

Not batching, but related: `mental.b3d` uses one bone per vertex while the shader evaluates four slots (D-140 item 8). A
one-bone variant is the thing to try if the vertex stage ever limits.

### 6. Unity's "GPU Skinning: GPU (Batched)"

From Unity's documentation:

- [`MeshDeformation.GPUBatched`](https://docs.unity.com/en-us/engine/current/script-reference/unityeditor/meshdeformation):
  "compute shaders to process mesh deformations on the GPU, and combining multiple meshes and blendshapes into batches".
- [Its own page](https://docs.unity.com/en-us/engine/current/script-reference/unityeditor/meshdeformation/gpubatched): the
  batching gives "fewer dispatch calls to the GPU"; it needs a graphics API that supports batching and at least 3 batchable
  meshes in a frame.
- [GPU instancing](https://docs.unity.com/en-us/engine/current/manual/analysis/graphics-performance-profiling/reduce-draw-calls/gpuinstancing/gpuinstancing):
  "Skinned Mesh Renderer components are not supported."

So it batches **compute dispatches**: the deformed vertices are written to buffers first, and each mesh is drawn
afterwards. It is not draw-call batching. **On the Vita** there is no compute stage in our libraries. The equivalents are
what we do (skin in the vertex shader, per draw) or skinning on the CPU (NEON) into dynamic buffers, which moves work to
the busier side for no gain (table).

### 7. Limits any batching must respect

- **Draw order.** Opaque surfaces are drawn in scene order with `LEQUAL`. Exactly coplanar faces exist (Z1, the `map3.x`
  alcove, `docs/ZFIGHT_SCAN.md`); grouping by texture or mesh reorders draws and can change what shows there.
- **Blending.** Models with `EntityOrder` and the transparent queue (far to near by origin,
  `scene_renderer.cpp:1205-1236`) keep their order; only neighbours in it could share a call. Sign text is drawn right
  after its cube.
- **Per-object state:** matrix, brush colour and alpha, texture matrix, `EntityFX` (full bright, no fog, two-sided).
  Instanced copies need these per instance or equal. Fog range and colour are per camera, so no problem.
- **Culling:** floors are hidden or render-culled one by one and every item is frustum-tested. Instancing keeps that
  (build the list after culling); merged buffers lose it.
- **MSAA:** unaffected.
- **D-126:** drawing only. Collisions, picks and visibility read the entities and must stay as they are.

### 8. The smallest measurement

No code and no build: PSVShell (the overlay D-146 and D-148 keep the debug combos clear of) shows the load of each core.
Performance mode, debug overlays **off** (the debug HUD is itself per-letter text).

1. Main menu: note **core 0** load and FPS.
2. Credits, at the top, then scrolled: note the same. Both screens have the same background, so the difference is almost
   only the letters (about 400 more at the top, about 640 at the densest place).
3. In a run on a normal floor: note core 0 load.

Cost per draw call = load difference (as a fraction) × 16.7 ms ÷ extra letters. Example: +12 points is 2 ms, 5 µs each.

- Difference **under 3 points** (under about 1 µs per letter): drop batching altogether, 3D included.
- **10 points or more**: batch text; then redo the 3D estimates with the real figure (they would still have to be several
  times too low to matter).
- Step 3 under about 50 %: nothing 3D is worth batching.

Assumption, **not verified**: PSVShell counts a thread waiting for the swap as idle. If core 0 reads near 100 % on every
screen, the substitute is a small worker step: log the render thread's time from the start of the frame to the swap in the
per-second stats line. That line (`src/debug/render_test.cpp:2219`, debug mode on) already logs `draws=` and `tris=`, which
checks the computed draw counts in real play.
