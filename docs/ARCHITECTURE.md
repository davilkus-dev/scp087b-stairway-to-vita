# Architecture

**Status (M6 step 6.6, D-154 proposed: the boot sequence, the intro video, the language switch and the control hints are built, not yet run on the Vita; see "The boot sequence" below).** Before that, **(M6 step 6.4, D-151 proposed; built, not yet run on the Vita):** the main menu is real (Play opens the section selector, with unreached sections as "???"; the credits and licences scroll; the manual screen points at the LiveArea), see "The main menu screens" below. **Step 6.1 (D-150 accepted)**: the game boots into a placeholder main menu (Play, a disabled
Multiplayer, Settings, Credits, Manual); Play goes through the loading screen and the intro into the run, and the pause screen's quit, the
death screen's quit and the end of the credits come back to the menu ([App flow and the menu toolkit](#app-flow-and-the-menu-toolkit-m6-step-61-d-150-accepted)).
Before that (M5 step 5.1, D-142 accepted; passed on the Vita 2026-12-03) the game booted into its run (upper sector, floor 1):
the generation of the original (`CreateMap`, the sign texts, the glimpses), the player and the main loop in the original's
order, the pause screen, and the dispatcher of the floor events with empty handlers (below). The debug views of M3 and M4 are
a second mode of the same host, reached from the hidden debug menu (M6 step 6.3, D-153 proposed: [The debug menu](#the-debug-menu-m6-step-63-d-153-accepted)). Earlier steps: the VPK carries the four asset packs and the baked
shader set, the engine renders, collides, animates and plays sound (M3, M4: all passed on a Vita).
Create folders when the first code for them is written, not before. Libraries and formats:
[STACK.md](STACK.md) (vitaGL, SoLoud, direct Vita APIs; one implementation per area, D-015).
The engine is meant to be reused for the SCP – Containment Breach port later.

## Goal

A native PS Vita build of SCP-087-B Extended Edition v4.1 that plays like the original:
same generation, events, timings, sounds and endings, adapted to 960×544 and Vita controls.

## Layers

```
src/
  main.cpp      Boot sequence, Vita thread setup and render loop.
  app/          M6 step 6.1: the app flow (states, the one place that owns the transitions, Play and Quit), the screen
                registry and the placeholder screens (app/screens/). Above the debug host and the game, below main.cpp.
  platform/     Raw controls, app lifecycle, Vita time, clock profiles, logging, file reads
                (sceIoRead), free-memory queries and threads with a fixed core (`thread.h`, M4 step 4.3).
  core/         Plain C++ fixed 60 Hz scheduler. Future Blitz maths, RNG and strings.
  engine/assets Pack reader (opens and validates the four .pak files, looks entries up, reads
                them, CRC-32) and the decoders of texture, mesh and font entries. Plain C++17 over
                platform::FileReader (no Vita, vitaGL or SoLoud headers).
  engine/anim   The Blitz animator for what the game uses (`SetAnimTime`, `AnimTime`, key sampling, the bone palette of a
                skinned model; M4 step 4.2). Plain C++17, no GL.
  engine/ui     M6 step 6.1: the menu toolkit (pages, items, screens, the screen stack, touch, the draw list). Plain C++17 with
                no GL; only ui_renderer.cpp draws, through the painter. No game code.
  engine/       Blitz3D-like runtime, no game code: entities/pivots with parent transforms,
                camera + fog, static and skinned meshes, sprites, ellipsoid sliding
                collisions, picking/visibility, 3D sound emitters + listener, 2D images and
                bitmap text, feedback blur and vignette. engine/render/ is the only place
                that calls vitaGL; engine/audio/ the only place that uses SoLoud.
  debug/        Temporary: the M3 renderer test scene (`render_test`, `log_queue`; step 3.4 added `test_layout.h` and
                `fly_path`; M4 step 4.1 added the WALK mode, `walk_mode`; M4 step 4.2 the animation view, `anim_view`; step 4.3 the sound page,
                `sound_test`). The step 3.2 screens and the read-speed
                comparison are gone.
  game/         The port of game.bb: generation (CreateMap/CreateFloor/CreateGlimpses: generation.*), the run
                (run.*: scene, start of a run, the main loop), the player's loop (player_loop.h), floor
                events (UpdateFloors in update_floors.*, one file pair per event in events/), enemies,
                glimpses, objects, death/restart, teleport. Later: intro, menus, finales.
tools/          Python tools run in WSL (deploy, art, asset inventory, asset converters).
tests/          Python tests for tools/.
assets/         Hand-made files packed into the VPK as app0:/assets/... Converted media are not
                here: tools/assets writes the packs into build/<preset>/assets and the VPK gets them
                as app0:/assets/{menu,game,en,ru}.pak (D-121, D-132).
```

Dependency direction: `app → game, debug → engine → platform`; everyone may use `core`. Keep `core/` free of
Vita and library headers (plain C++), so it stays easy to reason about and to reuse for CB.
Verification of the pure logic in `src/core/` is planned for the console under the
[Blitz-primitive verification proposal (D-115, commit `78dcce5`)](https://github.com/davilkus-dev/scp087b-stairway-to-vita/commit/78dcce59af361e7862279b343b9dcaaf3e0219c7),
with no desktop build (D-110).

## Boot scene runtime

- Core 0 owns vitaGL and presents the frames. Core 1 polls the app and pad and advances the
  simulation. The threads share two atomics for the debug screens: the tick counter (the rotation
  runs on it) and the buttons that went down since the render thread last looked.
- `core/fixed_tick` counts elapsed monotonic microseconds at exactly 60 ticks per second.
  Each batch executes up to four ticks and discards any remaining whole ticks. A tick
  counts as late if its successor was already due at the start of its batch.
- `platform/runtime` reads the VitaSDK system timer and raw sticks and buttons. The
  [controller sample](../reference/vita/samples/ctrl/src/main.c) demonstrates analogue
  mode and positive polling. Enter-button preference is deferred to menu input (D-105).
- LiveArea events come from `sceAppMgrReceiveSystemEvent`. The AppMgr state query checks
  `isSystemUiOverlaid` for the PS quick menu. The simulation thread registers a ScePower
  callback and services it during callback-aware sleeps, following the
  [power sample](../reference/vita/samples/power/src/main.c). After resume, it reapplies
  the active clock profile and resets tick phase before advancing the scene.
- Clock setters, settling delay and readbacks follow the
  [platform probe](../tools/platform_probe/clock_test.cpp). The profile comes from
  the save data's Mode setting (`SaveSettings::powerMode`, M6 step 6.2; the M1 `options.ini` is retired). Startup and resume each allow three retries after
  the initial attempt, with a 100 ms settling delay before each readback. The scene
  continues after a persistent mismatch and records `verified=no`.
- Logs are buffered. `platform.log` appends a launch header and flushes at startup,
  transitions, the first tick batch after a resume and every five seconds of active
  sampling. At 256 KiB it rotates to `platform.log.1` before the next event, keeping one backup.
  From the first picture on, both logs are **deferred** (D-187): `Write` and `Flush` only copy into RAM and the
  `log_writer` thread writes the file.
- **The return from the system (D-187).** The clocks are set at once and read back 100 ms later while the
  loop and the render thread go on (`platform::ClockApply`); the voices are held until the readback.
  `app::ReturnReport` writes `RETURN n:`, `SLOW:` and `STALL:` lines to `platform.log`.

## The boot sequence (M6 step 6.6, D-154 proposed)

What happens from the tap on Start to the main menu (`src/main.cpp`; the logic is `src/app/boot_sequence.*`, `boot_checks.*`,
`game_set.*`; the pictures `src/engine/render/boot_screens.*`, `video_surface.*`; the player `src/platform/video_player.*`):

```
system: sce_sys/pic0.png (the original's scplogo, 960x544)
 1  vitaGL (EMPTY phycont pool) -> baked programs -> boot_screens::Init -> PresentLogo      "first frame", same picture as pic0
 2  save + clocks -> prerequisite checks (packs, strings, video file, data folder)         failure: system dialog (EN/RU) + exit
 3  audio start (saved volumes), simulation thread, enter button
 4  BootSequence::Start -> splash 1 (video, sceAvPlayer) -> splash 2 (credits card) -> [loading screen if still loading] -> Done
    meanwhile: the loader (core 1) reads the MENU set (menu.pak); this thread makes its GPU objects in slices and calls
    BootSequence::Frame between them (ResourceSet::LoadMenu, D-156); then RenderTest::InitRenderer, AppFlow::Init, with a frame between
    the steps (D-194)
 5  Finish(): video released, vitaGL gets its phycont pool (vglPhycontMemLazyInit), sceneReady -> render loop -> main menu

FIRST PLAY (app/game_set.*): Loading state -> GameSet::Request -> the render thread's poll runs GameSet::RenderStep behind scp.jpg:
ResourceSet::LoadGame (the loader on core 1 reads game.pak, the language pack and the sounds; its worker sets the sounds up and prepares the
meshes; the render thread makes the GL objects and presents a frame between slices), then RenderTest::InitGame (scene, run, overlays), then
the map.
The set stays resident; a changed Language setting replaces the language pictures and sounds in place at the next Play.
```

- **Frames while loading (M7 step 7.4, D-156).** The files are read by a loader on core 1 (see "The loader thread" below); the thread
  that owns vitaGL only makes GPU objects of what the loader staged, about 6 ms per frame, and presents one frame between the slices
  (`ResourceSet::LoadMenu` / `LoadGame`, the `LoadHooks::frame` hook), so the loading screen keeps the display's rate. At boot the hook is
  `BootSequence::Frame`, which presents one frame per call (the old 30 ms gate belonged to the read pump and is gone; the swap waits for the
  vertical blank) and always polls the enter button (an edge, so no press is lost); at the first Play it is `GameSet::Frame`, one frame per call. The longest gap between frames, the gaps over 20 ms and every
  gap over 33 ms (Play) or 100 ms (boot) are logged. The read pump of M6 step 6.6 no longer exists.
- **Video.** `VideoPlayer` (the only `<psp2/avplayer.h>`) plays `app0:assets/video/davilkus_intro.mp4` on the hardware decoder; frames are
  `YVU420P2_CSC1` planar textures whose descriptors point at the decoder's phycont blocks (`VideoSurface`, vitaGL `vglSetupTexture`, zero
  copy, 5 textures); `ui_2d` samples them (no shader of its own). The audio blocks are moved by a feeder thread into
  `audio::Engine::VideoAudioPush` -> `Mixer::StreamPush` (a lock-free ring read by SoLoud's mixer thread; the Effects gain and the Master
  volume apply). Close order: `VideoShutdown` (glFinish, textures) -> stop the feeder -> stop the stream -> `VideoPlayer::Close` -> give vitaGL
  its phycont pool.
- **Timeline** (`BootSequence`): Video (fade in 0.25 s, plays 6 s, fade out 0.4 s) -> Card (0.5 in, 1.0 hold, 0.5 out; 2 s) -> Loading screen
  (only while not loaded) -> Done. The enter button skips the splash on screen. Suspend: the hook `appPaused` stops the sequence, the player
  and the video voice; the clock counts only running time. `BootHooks` carry the pad and the system state so that `app/` includes no `<psp2/...>`.
- **Checks** (`RunBootChecks`): data folder probe, the four packs (also the byte totals for the loading bar), the string tables, the video file.
  `FormatBootFailure` texts are compiled in (EN/RU): the string files may be the missing thing.
- **Game set and language switch.** `app::LanguageIsRussian` (setting + system language) picks the language of the first Play's load. At Play,
  `AppFlow::TickLoading` asks `GameSet::Request` when the set is not loaded or its language differs; the render thread's poll runs `RenderStep`
  (`Load` the first time, else):
  `ResourceSet::SwitchLanguage` (the language pack read by the loader like a load, D-194; textures replaced in place, flagged
  `NamedTexture::language`) with `Engine::BeginLanguageReload` / `ReloadLanguageSound` (on the loader's worker) / `EndLanguageReload`
  -> `SoundBank::Reload` (entries replaced in place by name, `Mixer::ReplaceSource`, `SoundInfo::pack`).
- **Control hints.** `AppFlow` counts 750 ticks (12.5 s) in the Run state after the first intro (`controlHintsShown` 0), publishes a small top-left
  panel (small menu font, symbol column + action column) in the `AppView` (`hints`), draws it with the menu renderer, then saves the flag.
- **Debug menu** in the main menu opens only once the game set is loaded (its tools need `InitGame`).
- **Pictures made for the port.** `tools/assets/port_images.py` draws `gfx/scp_emblem.png.img` (menu pack) from the owner's SVG `tools/art_sources/scp_foundation_emblem.svg`, in white, and (D-170) `gfx/calibration_smiler.png.img` from the original's `glimpse1.png` over black; the system
  boot image comes from `tools/make_boot_image.py`.

## The loader thread (M7 step 7.4, D-156; its worker, D-194)

`engine/assets/pack_loader.*`: two threads on core 1. The **reader** does all file reads of a loading phase, in the order of the data in each
pack, 1 MiB requests (`Pack::ReadPart`), pause hook checked between requests. The **worker** (lower priority) takes what was read, in the
same order, and does the CPU work that needs no GL: `JobKind::Direct` entries (sounds, read into their final storage) go to
`audio::Engine::AddSound` / `ReloadLanguageSound` (no logging from the loader's threads), and a mesh is prepared
(`ResourceSet::PrepareThunk` -> `render::PrepareMesh`: vertex copies, tangents, boxes, collision tree, skin model and animation box).
Graphics (`JobKind::Staged`) land in a 4 MiB staging ring made once. One array of 256 slots used in order by three threads: published
(reader), prepared (worker), released (render thread, `PackLoader::Poll` / `Release`), each count a release store read with acquire; ring
space returns by a release store of the consumer's byte position. `ResourceSet::RunFrames` drives it: `Consume` (at most 6 ms or 2 MiB of
GL objects per frame; an entry of 256 KiB or more is the only one of its slice; a mesh is only `UploadMesh`) then `hooks.frame`.

```
core 1  reader:  [read 1 MiB][read][read]...        -> staging ring (4 MiB) / sound blobs -> slots
core 1  worker:       [prepare mesh]   [sound set-up]...      (while the reader waits for the card)
core 0  render:  [GL objects <= 6 ms][frame][GL objects][frame]...                        (vitaGL only here)
core 2  audio mixer + control thread: untouched by loading
```

Logs: `LOADER:` (MB/s per kind, reader and worker times, waits, ring, memory), `RESOURCES:`, `GAMESET:`, `APP: Play to the first frame`,
`BOOT:` (D-156 item 8, D-194). A gameplay frame that misses a vertical blank is named by a `SLOWFRAME:` line (at most one a second, D-194).

## Memory budget, the MEM: log and the spill check (M7 step 7.3, D-157 proposed)

Pools (`boot_renderer::Init`, `vglInitWithCustomSizes`): vitaGL CDRAM 72 MiB, RAM 48 MiB, phycont 4 MiB (given at the first Play, `GameSet::Load`),
dialog none. (RAM 48 MiB since D-176 item 14.) The RAM pool is the 24 MiB circular temporary-data pool + about 5 MiB of vitaGL's own tables; the CDRAM pool holds every texture,
render target and vertex / index buffer (about 45 MiB measured at 4x MSAA with the English game set). A texture's data that is not in CDRAM,
a pool below its margin (CDRAM free 8 MiB, RAM free 6 MiB, any phycont or dialog use, kernel free user 6 MiB) or a load that grew the RAM pool
is a spill: `SPILL:` in the log; fatal (log, flush, exit) when `NDEBUG` is not defined, i.e. `./build.sh --debug`.

```
render thread  RenderTest::Frame -> memory_monitor::Service(playing)
                 requests from other threads (AppFlow: "returned to the main menu") -> Point(label) -> one MEM: line
                 1 s sample -> low-water marks + margin check;  every 30 s of play -> "play +30 s" line + window lows
               Points taken in place: boot, menu, GameSet::Load / SwitchLanguage, first gameplay frame, ENDING (sequence 1),
                 ENDING_2 (sequence 2), debug scene jobs (RunPendingJob), Quit -> Summary
               spill_check::CheckBoundTexture (CreateTexture, scene target, blur history), CheckLoad (ResourceSet::EndLoad)
```

`platform/memory_info.*` holds the kernel side (`QueryFreeMemory`, `QueryHeapUse` = newlib `mallinfo`, `KindOfAddress` =
`sceKernelGetMemBlockInfoByAddr` block type); `engine/render/memory_monitor.*` and `spill_check.*` hold the vitaGL side (`vglMemFree`,
`vglMemTotal`, `vglGetTexDataPointer`). Logs: `MEM:`, `SPILL:`, `SCENE: target check` (now three windows: creation, first scene frame, other
loads in between).

**The circular pool (D-176).** The "circular pool" of the RAM pool is vitaGL's temporary-data pool (`vgl.c`, `vgl_reserve_data_pool`):
client-array vertex and index data, uniform-array copies and the staging copies of texture uploads. It is cut into
`gxm_display_buffer_count` equal parts, one per frame in flight; a part is reset when its frame is swapped. A full part does not wrap or corrupt:
the rest of that frame's allocations are ordinary mapped blocks freed a few frames later. `boot_renderer` sets the size
(`vglSetCircularPoolSize`, 24 MiB; measured peak 854 KiB per frame, D-176 item 13-14) and logs it once (`BOOT: vitaGL circular pool:`).

## Asset packs (M2 step 7)

- `build.sh` (game target) runs `tools/assets` through the CMake target `game_assets`; the packs
  are cached on input hashes and tool versions, so a build with nothing changed only checks the
  cache. Details: [ASSETS.md](ASSETS.md#build-integration-m2-step-7).
- `engine/assets/pack.{h,cpp}` is the whole reader: `assets::Pack::Open(path, expectedPackId)`
  validates the header and the table of contents against the format in
  [ASSETS.md](ASSETS.md#packs-and-manifest) and keeps the file open; `Find` is a binary search on
  the normalised path; `Read` copies one entry's stored bytes into a caller-owned buffer;
  `assets::Crc32` is the zlib CRC-32. Status codes, no exceptions. `Open` makes the only
  allocation (the decoded table and the path strings, about 32 bytes per entry); reads allocate
  nothing. Decoding an entry (texture, mesh, font, sound) is the job of the loader that owns that
  type, and only the renderer and the audio module may turn the bytes into GPU or SoLoud objects.
- The M2 boot check of `main.cpp` is gone (M3 step 3.2): loading every texture, mesh and font entry
  and the read comparison replace it.

## File reads and memory queries (M3 step 3.2)

- `platform/file_reader.{h,cpp}`: `platform::FileReader::Open / ReadAt / Close`, `sceIoOpen` and
  `sceIoRead` in requests of 1 MiB (a fixed multiple of 4 KiB, as the pack's entry alignment), one
  seek only when a read does not continue where the last ended. `assets::Pack` reads its header, table and
  entries through it, so the engine never includes `<psp2/...>`. It is the single product read path
  accepted in D-134; the stdio path and the comparison module (`debug/read_compare`) are deleted (M3 step 3.3).
- `platform/memory_info.{h,cpp}`: `sceKernelGetFreeMemorySize` (user RAM, CDRAM, physically contiguous
  RAM). `engine/render/gpu_memory.{h,cpp}` puts it next to `vglMemFree` of vitaGL's own pools for the log.

## GPU resources (M3 step 3.2)

- `engine/assets/{texture,mesh,font}_entry.{h,cpp}`: plain C++ decoders. Each checks an entry's bytes against the
  format of [ASSETS.md](ASSETS.md) and returns the layout (mip levels with offsets, node, surface and texture-link
  records, glyph table) or a `ParseStatus` with a fixed text. The Python twin is `tests/loader_port.py`.
- `engine/render/{texture,mesh,font}.{h,cpp}`: the only code that turns those layouts into vitaGL objects
  (DXT levels with `glCompressedTexImage2D`, one vertex and one index buffer per mesh surface, an A8 atlas).
  `gpu_sizes.h` holds the size rules (vitaGL lays compressed levels out on power-of-two boxes); the loader logs
  its estimate next to the measured change of `vglMemFree`.
- `engine/render/resource_set.{h,cpp}`: `ResourceSet::Load(language, log, hook, user)` opens `game.pak` plus
  `en.pak` or `ru.pak`, reads every entry of the three types with one reusable buffer (sized from the largest
  entry), uploads, sorts by name and checks that every mesh texture link names a loaded texture. `FindTexture /
  FindMesh / FindFont(name)` look up by pack path. Any failure stops loading with one `RESOURCES: FAIL <pack>
  <entry>: <reason>` line and frees everything (D-015, no placeholder). `Unload` deletes every GL object.
- **Texture LOD bias (post-port batch 2, D-173; D-172: GXM has no anisotropic filtering on the retail firmware, vitaGL accepts only 1, so nothing of that is built).**
  A small NEGATIVE bias picks a finer mip level at grazing angles. `render::EnableTextureLodBias` (`engine/render/texture.cpp`, renderer only, no GXM code) binds a
  texture and calls vitaGL's `glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_LOD_BIAS, steps)`: vitaGL stores `steps + 31` in its own texture state and writes it into the
  descriptor's 6-bit `lod_bias` field now and at every later upload or filter change, so it sticks; the unit is the field's, **1/8 mip level per step** (Vita3K's reading,
  `(lod_bias - 31) / 8`), the locked value `kReleaseLodBiasSteps` = -4 = -0.5 level (the owner's A/B). `ResourceSet::EnableLodBias` does it once for every 3D texture with a mip chain, except
  eleven left alone by name (`fog.jpg`, `white.jpg`, the ending lightmaps, the glimpse sprites; the floor signs' `sign.jpg.t9` is included, the signs' glyph atlas is a font
  entry and is not touched), called by `GameSet::Load` right after `LoadGame`, one summary line in `boot.log`; a language texture that `SwitchLanguage` replaces (the map's
  `label.jpg.t9`) gets the value in force again (`Texture::lodBiased`). Both D-108 profiles; nothing per frame.
- Memory kept in RAM for M4: per mesh surface the positions (12 bytes per vertex) and the u16 indices, and the
  skin section of `mental.b3d.h` as it is stored; per font the 48 + 16 x glyphs byte table. About 1 MB for the
  English set (`tests/test_loader_port.py` prints the exact numbers).
- Suspend and resume: vitaGL keeps no shadow copy of texture or buffer memory and has no code for a suspend
  (checked in `third_party/vitaGL/source`); textures and buffers live in CDRAM and user RAM that the system keeps
  while the app is suspended in the background. Nothing is re-uploaded on resume; the owner's PS-button test
  (D-134) is the proof for these screens.
- `engine/render/painter.{h,cpp}` is a debug-grade immediate-mode painter over the 8 baked programs (2D images and
  text, one static mesh). It is not the renderer of M3 step 3.3.

## Shaders and the registry (M3 step 3.1)

- Eight shader programs (`src/engine/render/shaders/*.vert|*.frag`, Cg dialect of the graphics probe) are compiled
  only by the developer's Shader Baker (`tools/shader_baker/README.md`) into `tools/shader_baker/baked/` (D-101,
  D-133). The one list of programs, with the attribute locations and uniform names the renderer relies on, is
  `engine/render/shader_programs.h` (plain C++, shared with the baker).
- `tools/check_shaders.py` runs in the game build: sources, table, manifest and the pinned vitaGL commit must agree,
  or the build stops naming the program; it stages `app0:assets/shaders/<program>.bin`.
- `engine/render/shader_registry.{h,cpp}` (the only new vitaGL user) reads each program at boot with
  `glProgramBinary`, checks link status, attribute locations and uniforms, logs one `SHADER:` line per program and
  `SHADERS: OK` or `SHADERS: FAIL <program>: <reason>`, and never stops the boot. `Get(Id)` returns the GL handle and
  the uniform locations (in the order of the table) for the renderer that M3 steps 3.2 to 3.6 build. No
  `glCompileShader` exists in the game, and none of vitaGL's fixed-function paths is used.

## Scene graph, camera and renderer (M3 step 3.3, D-135 accepted)

Everything below is ported from `reference/blitz3d/` (file:line comments in the code) and has been **syntax-checked
only** against the Vita headers; nothing of it ran on a Vita. D-126 applies: 32-bit floats, the original operation
order, `-ffp-contract=off`.

**Modules.**
- `core/b3d_geom.h`: Blitz `Vector`, `Quat`, `Matrix`, `Transform`, `Plane` (geom.h, geom.cpp). `engine/scene/` is plain
  C++ with no GL: `frustum`, `camera` (settings, the two frusta, the projection), `brush` (brush rules, packing),
  `scene` (the entity pool), `snapshot` and `snapshot_exchange.h` (what the renderer draws and how it gets it).
- `engine/render/scene_renderer.{h,cpp}`: the only new vitaGL user. `render/mesh.cpp` gained the bounds of a mesh and
  `CreateCubeMesh` (Blitz `CreateCube`, the one procedural mesh the game uses for doors and signs).
- `debug/render_test.{h,cpp}` is the test scene (below); `debug/log_queue.h` carries log lines across threads.

**Commands ported** (live `game.bb` uses counted with comments removed; M4 commands are not part of this step):
CreateCamera 1, CreatePivot 4, CreateSprite 2, CreateCube 4, CopyMesh 1, LoadMesh 47 / LoadAnimMesh 2 (both are
`CreateModel` of an already loaded GPU mesh), FreeEntity 128, EntityParent 1, PositionEntity 96, MoveEntity 45,
TranslateEntity 7, TurnEntity 16, RotateEntity 43, ScaleEntity 37, PointEntity 1, EntityX/Y/Z 117/97/112,
EntityYaw 13, EntityRoll 3, EntityAlpha 1, EntityFX 17 (values 1 and 8 only), EntityBlend 1 (2), EntityOrder 1,
EntityTexture 36, ScaleSprite 2, ScaleTexture 3, AmbientLight 41, CameraZoom 3, CameraRange 3, CameraFogMode 1,
CameraFogRange 26, CameraFogColor 7. Ported although game.bb does not use them: CopyEntity, HideEntity, ShowEntity,
EntityColor, EntityPitch, CameraClsColor, CameraClsMode, PositionTexture, RotateTexture, RotateSprite, HandleSprite,
SpriteViewMode. **Not ported here:** `CreateMesh` / `CreateSurface` (game.bb:2193-2216, an invisible proxy: alpha 0),
LoadTexture and the texture loader (textures come from the packs), `EntityInView`, `EntityVisible`, picking and
collision (M4 step 4.1), animation (M4 step 4.2, below), `CameraViewport` (unused), orthographic cameras, lights (none are used).

**Scene graph.** A fixed pool of 1024 entities (`scene::Scene`), addressed by an id, a free slot is reused. Parent and
child lists, lazy local and world transforms and the invalidation rules are those of `entity.cpp:57-197`;
`EntityParent` keeps the world transform by default (`global` true) and is a no-op for a cycle. A mesh is shared, never
copied: `CopyMesh` and `CopyEntity` point at the same GPU buffers. `Publish()` walks the tree in the order of
`World::enumVisible` (entity.cpp:119-125), skips hidden subtrees and models with alpha <= 0 (model.cpp:81) and copies
what drawing needs.

**Threads (D-116).** The scene graph is changed by one thread only: the simulation thread on core 1
(`RenderTest::Tick`, `Publish`). The render thread on core 0 never reads it; it draws the newest completed
`Snapshot` taken from a lock-free triple buffer (`TripleBuffer<T>`: one atomic word holds the middle buffer and a dirty
bit, each side owns one more buffer; nobody waits, nothing is allocated after construction; a 512-item, 2-camera
snapshot is a few hundred KiB, three of them live in one heap object). The main thread builds the scene before the
simulation thread may touch it: it stores a ready flag with release order and the simulation thread loads it with
acquire order. Log lines of the simulation thread go through a 64-slot single-producer ring (`LogQueue`) that the
render thread writes to `boot.log`; a full ring drops the line and counts it. No change to the split of the plan: sim on
core 1, render on core 0, one frame of latency.

**The view frustum (D-117, D-182).** Blitz fixes the horizontal field of view: the near plane is `nr * 2 / zoom` wide,
the height follows from the viewport (camera.cpp:60-62). `h` is that height for the original's 800 x 600 (options.ini),
`w = h * 960 / 544`: the vertical angle is the original's and the horizontal angle widens (Hor+). Drawing, culling and
`EntityInView` all use it (`scene::RenderFrustum`, the same position, rotation and zoom). D-117 had kept the original's
4:3 frustum for `EntityInView`; D-182 (OB-012) replaced it, so the game sees what the player sees.
The projection is `gxscene.cpp:338-351` in OpenGL clip space (`m[0] = 2nr/w`, `m[5] = 2nr/h`, `m[10] = (f+n)/(f-n)`,
`m[11] = 1`, `m[14] = -2fn/(f-n)`): clip `w` is the eye depth, which the fog needs.

**Frame structure (plan 7.1, D-101).** `SceneRenderer::DrawFrame`: the scene is drawn into a 960 x 544 RGBA8
texture through an FBO with MSAA (`Init(msaaSamples)`: 1, 2 or 4; the test scene passes a constant 4, not tied to a
clock profile, D-108 stays Open), then `post_final` (gamma 1.0) draws it to the display, then the overlay hook (2D),
then the swap. `FrameHooks::afterWorld` is called with the scene target still bound: M3 step 3.5 puts the history
blur and the fades there. Only the 8 baked programs are used for the world: `world_ffp` for a surface with one
texture, `world_ffp_lm` for two, and `post_final`.

**Wall relief (OB-002, D-183, D-188).** A surface whose only texture has a normal map (`Texture::normalMap`, set from
`game/bump_maps.h` after the load; the two brick walls) is drawn with `world_ffp_bump` instead of `world_ffp`,
whether the texture is the mesh's own or an `EntityTexture`. Not lightmapped, skinned or full-bright surfaces. The
light is fixed: from above, on the first wall also from one side, lying along the walls (`core/bump_light.h`: a point
far above the camera and a sheared world matrix for the light only). The tangent vectors are appended to the vertex
block at load (`core/tangent_basis.h`, 8 bytes per vertex).

**Render order (world.cpp:599-677).** Cameras: highest `EntityOrder` first. Per camera: clear (its `CameraClsColor`,
packed like the ambient), then (1) models with order > 0, highest first, depth test and writes off, each followed by
the flush of the transparent queue; (2) the unordered models in tree order with depth on: an opaque surface is drawn
at once, a blended one is queued; (3) the transparent queue, far to near by the distance of the model's origin
from the camera, ties broken by traversal order (D-135), depth compared but not written (CMPONLY); (4) models with
order < 0 (the vignette, -1000), lowest last, depth off, so they land on top. Queues are drawn from the back as in
Blitz. Frustum culling uses the model-space bounds of the mesh (meshmodel.cpp:213) and, for sprites, the quad corners.

**Brush and blend (brush.cpp:58-188, texture.cpp:47-52).** Surface brush and entity brush combine as
`Brush(a, b)`: colours multiply, alpha multiplies, the blend of `b` wins when it is set, fx are ORed. A texture's own
blend defaults to multiply. The effective blend (`getBlend`) is: replace/alpha/multiply/add by the first texture's
rule. Stage modes in the shaders are one-hot (alpha, add, multiply, multiply x2). Entity blend 1 uses
`SRC_ALPHA, ONE_MINUS_SRC_ALPHA`, 2 `DST_COLOR, ZERO`, 3 `SRC_ALPHA, ONE`. A surface with no texture draws with a 1 x 1
white texture (the original draws it flat with its brush colour). A texture matrix (ScaleTexture etc.) reaches the
shader as two rows (`uvU`, `uvV`).

**EntityFX.** Bits implemented by the baked programs: 1 full-bright (the ambient is white for that model,
gxscene.cpp:249-252), 8 no fog (254-257), 16 double-sided (culling off). The other bits (2 vertex colour, 4 flat
shaded, 32 vertex alpha, 0x2000 alpha test, 0x4000 conditional light, 0x8000 emissive) and mask textures are not in the
baked programs; a model that sets one is drawn without it and the renderer logs `SCENE: fx bits 0x.. are not
implemented ...` once per bit (a mask texture logs once too). The game uses 1 and 8 only; no mask texture ships in the packs.

**Back-face culling.** The meshes are Blitz order (clockwise from the front): `glFrontFace(GL_CW)`, back faces
culled, off for fx 16. The task text expected a mirrored scale to flip the winding. Blitz's own source does not:
`gxScene` only flips the cull mode for `Mirror` (a different command that the game does not use), and
`ScaleEntity` with a negative component keeps the normal cull mode, so a model scaled by (-1, 1, 1) shows its
inside. This port follows the source (D-135); the debug row has a mirrored cube so that the owner can see it.

**Ambient packing.** `AmbientLight(r, g, b)` (bbblitz3d.cpp:257-261) multiplies each argument by `1/255` and
`gxScene::setAmbient` (gxscene.cpp:307-310) stores `(int(r*255) << 16) | (int(g*255) << 8) | int(b*255)` with C
truncation and **no clamp**. `scene::PackRgb` does the same bit for bit, with the shifts on unsigned values, and the
renderer reads the packed word back through its three low bytes (Direct3D reads `D3DRENDERSTATE_AMBIENT` as
0xAARRGGBB). In range (0..255) every integer comes back unchanged (checked for all 256 values in
`tests/test_b3d_math.py`). Out of range:
a component of 256 or more sets bits of the next-higher component (they are ORed, not added), and the bits above bit 23
land in the alpha byte, which ambient ignores: `AmbientLight 300,300,300` gives `0x012D2D2C`, i.e. red `0x2D`, green
`0x2D`, blue `0x2C` (about 0.18), not a brighter white. A negative value sets every higher bit: `-20` gives
`0xFFFFFFEC`, i.e. red and green `0xFF`, blue `0xEC`. The renderer therefore shows exactly what the packed word says;
it never clamps first. The game stays in range (Brightness is clamped to 10..150, `game.bb:46`; the highest ambient
used is `Brightness + 34`, and the fade factors `light#` of game.bb:2940 and 2994 are 0..1), so this only
matters for the debug preset "300 out of range". Fog and clear colours use the same packing with the same rule.

**Fog.** Linear, per pixel, on the eye depth: `f = clamp((end - d) / (end - start))`, colour `lerp(fog, lit, f)`
(world_ffp.frag). That is the Direct3D linear table fog that Blitz sets up (gxscene.cpp:63-65, 254-257, 353-364).
`start == end` (game.bb:881, `CameraFogRange camera, 0.1, 0.1` with ambient 0) divides by zero in the formula. The
port limits the span to 1e-6, so fog is a step at `end`: lit up to `end`, fog colour beyond. What a Direct3D7 driver
does for equal start and end is not documented in the Blitz source or its help; **this is not known** and the step is
my choice (D-135). In the game the case only occurs together with ambient 0 and black fog, where both readings are
black. The debug scene has a preset for it.

**Test scene (`debug/render_test`).** Replaces the 3.2 screens. Loads as before (progress frames, then the scene).
Floor 0 (map0 at 0,0,0) and floor 1 (map1, turned 180 degrees at 8,-2,-7) placed as `CreateFloor` does
(game.bb:2043-2046), the door and label cubes (2271-2285), the vignette (663-668), endingScene as floor 200 with its
lightmaps (2742), and a row of nine test objects. Presets carry their `game.bb` line in the name. Controls: left
stick move, right stick look, L down, R up, Cross next fog preset, Circle next ambient preset, Triangle start view,
Square floor 0 / endingScene, Up vignette on/off, Down CameraZoom 1 / 1.5 / 2, Left/Right CameraRange far 10 / 20 / 5,
Select overlay on/off. One log line per change; once per second `RENDER_TEST: stats ...` (fps, frame ms, draws,
triangles, drawn / culled items, skipped surfaces, transparent queue, msaa).

**Not known until the owner runs it:** that the scene target is the right way up (the one constant
`kSceneUvMap` in `scene_renderer.cpp` flips it), that MSAA with `glFramebufferTexture2DMultisample` resolves into the
texture on this vitaGL, the frame rate with 4 samples, and that no transcendental result differs from the PC by more
than an ulp (the Vita's `sinf`/`cosf` are not x87's; the effect is below visible, and the logic of the game does not
take its decisions from these results except through comparisons that M4 will test).

## Stacked floors, culling and the render profiles (M3 step 3.4, D-136 accepted)

**Status:** implemented and syntax-checked (`clang++ -fsyntax-only` against the Vita headers) and its rules checked on the
host (`tests/test_floors.py`, `tests/floors_port.py`); **not built, not run on a Vita**. Anything about speed, memory or how
it looks is unknown until the owner runs it. D-126 applies (the placement is logic and is ported exactly).

**Placement (`game/floor_placement.{h,cpp}`, game layer, no random numbers).** `CreateFloorRoom(scene, mesh, floornum)` is
`CreateFloor` without the sign (game.bb:2044, 2049-2054): `CopyMesh` (a new top-level entity sharing the GPU mesh,
D-135), `TurnEntity 0, 180, 0` for odd floors, `PositionEntity`: even floor `(0, -2n, 0)`, odd floor `(8, -2n, -7)`. An odd
floor is therefore the even layout turned half a turn about the vertical axis through `(4, y, -3.5)`. Nothing is parented
to anything (game.bb:2044). `CreateDoorAndLabel` is the door and label cube of `CreateMap` (2272-2287). `PlaceSign` /
`FloorHasSign` give the sign cube position (2100-2117; none on floors 0 and 140, 2056); the sign itself is step 3.6, see
"Floor signs" below. `PlayerFloorAtY` is `PlayerFloor = (-y - 0.3) / 2 + 0.1` (827, 1032). M5 calls `CreateFloorRoom` unchanged; **which room
goes on which floor** is `CreateMap` (with its `Rand` calls) and stays M5. Until then `debug/test_layout.h` assigns rooms:
floor 0 `map0`, floors 1-6 `map` (game.bb:2557-2559), floors 7-60 the other 35 first-area meshes in `LoadMesh` order
(2221-2257, repeating after the last), floor 200 `endingScene` (2742).

**Culling.** Three rules, all in `engine/scene/view_cull.{h,cpp}` (plain C++, no GL), used per entity by the renderer and per
floor by `game/floor_stack.{h,cpp}`. They only skip work: a skipped item could not have changed a pixel.
1. *Frustum.* Blitz's own box test (frustum.cpp:29-42) against the **render** frustum (D-117, 16:9). The far plane is the
   camera range, so range culling is part of this rule.
2. *Fog distance.* Beyond `fog end + 0.5` the shader writes exactly the fog colour (`f` clamps to 0). If that equals the
   clear colour, the pixel was already that colour. The rule is **off** unless: fog is linear with `end > start`; fog and
   clear colour are the same 8-bit colour (the white ending fails this); there is exactly one camera and it clears colour
   and depth; and `fog end + 0.5` lies inside the camera range. It never applies to an entity with `EntityOrder` != 0 (it
   draws without depth, e.g. the vignette) nor to an entity or mesh surface with `EntityFX 8` (no fog), which only the far
   plane culls. `start == end` (game.bb:881) is left alone because what Direct3D does there is not known (D-135).
3. *Vertical reach.* A floor whose world y interval does not meet the y interval of the camera frustum's corners is outside
   that frustum: two compares instead of a box test.

**Floor stack.** Per tick, after the camera moved and before `Scene::Publish`, for every floor: *window* (player floor
-3..+6, `floor_window.h`, extends at once, shrinks with one floor of slack, a teleport moves it in one step) and *reach*.
A floor outside the window but reachable by the frustum is **kept** ("kept by reach"): the window is a minimum, never a
reason to hide something that can be seen. A floor that is inactive is `HideEntity`-ed (out of the list; from M4 also out
of collision). An active floor that rules 3, 1 or 2 remove gets `Scene::SetRenderCulled`, a new render-only flag: unlike
`HideEntity` it keeps the entity enabled for collision and logic. A floor with a no-fog entity (`SetNoFog`, M5 events) is
judged against the full camera range. Logic is never culled: `UpdateFloors` keeps looping over every floor in M5.
No allocation, file access or upload anywhere in this path (fixed arrays, `kMaxFloors = 256`).

**Render profiles (D-108).** `engine/render/render_profile.h`: Performance = 60 fps (swap interval 1), 4x MSAA; Battery
saver = 30 fps (interval 2), no MSAA. The profile comes from the save data's Mode setting at start (`ClockProfileForPowerMode`, M6 step 6.2);
`RenderTest::Init` gets it and calls `SceneRenderer::Init(msaa, interval)`. The debug scene switches with **Start** and keeps the new
profile as the Mode setting of the save data. Order of a switch: (1) the simulation thread's loop in `main.cpp` takes the request
(`TakeClockRequest`), applies the clocks with `platform::ApplyClockProfileWithRetry` (it owns `platform.log`, like resume),
stores the profile (a resume re-applies the stored one), calls `ClocksApplied`; (2) the render thread sees it and calls
`SceneRenderer::RequestReconfigure`: the next frames **delete the old scene target and log memory**, present
`kSettleFrames = 8` black frames while vitaGL frees it (its garbage collector runs a few swaps later), create the new target,
call `eglSwapInterval`, log memory again and `SCENE: reconfigured ...`. The simulation keeps ticking at 60 Hz throughout
(D-010); `ProfileSettings::updateWorldEveryNthTick` (1, or 2 at 30 fps, game.bb:986-995) is a **hook for M4/M5 and is read by
nothing yet**.

**Measurements (`debug/render_test`).** Every second one line `RENDER_TEST: stats ...` (profile, msaa, vsync, fps, frame ms
average and max, draws, triangles, floors active/drawn and hidden by window / span / frustum / fog, entities drawn and
culled by frustum / fog, floor number). **Up** starts the fixed fly-through (`debug/fly_path.{h,cpp}`): from the start view
down an assumed stair centreline of the standard hallway `map.x` (not verified against the mesh, see SOURCE_MAP) to the corridor of floor 40 and back, at the original's walking
speed (0.02 per tick, 1.2 units/s; **R + Up** = 4x), about 1084 units, about 15 minutes at 1x. It first puts fog, ambient,
zoom and range back to the game's defaults. At the end, or on cancel (Up again), `FLY: summary ...` logs seconds, frames, fps,
frame ms average and max, a frame-time histogram (<=17, <=34, <=51, >51 ms) and the per-frame averages of draws, triangles,
entities and floors. The path is a camera path: rooms other than `map` may have walls where it goes, and it does not
collide.

**Test scene.** As step 3.3 (the row of nine objects, the vignette, the presets) with 62 floors instead of two. Controls:
left stick move (squared, up to 0.12 per tick), right stick look, L / R down / up (ramping to 0.2 per tick, 6 floors/s),
Cross fog, Circle ambient, Triangle start view, Square floor 0 / endingScene view, Down zoom, Left/Right range, Select
overlay, **Start** profile switch, **Up** fly-through. (The vignette toggle of 3.3 is gone: its button became the
fly-through.) The overlay shows the floor number, the window, the floor and entity counts, whether fog-distance culling is
on, the profile, MSAA, swap interval and the fly state. Only the eight baked programs are used; no shader changed.

**Expected `boot.log` lines** (render thread; `platform.log` gets the clock lines): `RENDER_TEST: floors added=62 of 62`,
`SCENE: ok target=960x544 msaa=4x vsync_interval=1 ...`, `RENDER_TEST: init ok profile=performance ...`, `RENDER_TEST:
floors total=62 active=7 window=-3..6 ...`, one `RENDER_TEST: stats ...` per second, and on a switch `PROFILE: switch
requested ...`, `MEM profile switch: ...` (four lines), `PROFILE: render switch to ...`, `SCENE: reconfigured ...`,
`PROFILE: render switch done ...` plus `clocks event=profile-switch ... verified=yes` in `platform.log`.

## The 2D layer and screen effects (M3 step 3.5, D-137 accepted)

Nothing here has been built or run on a Vita: syntax-checked with the host clang, rules tested on the host (D-110).
Decisions and open points: [D-137](DECISIONS.md#d-137-the-2d-layer-screen-effects-and-the-vita-prompts-m3-step-35).

**Frame order** (`SceneRenderer::DrawFrame`, `scene_renderer.h`): cameras on the scene target (the vignette is a
camera-child sprite, order -1000) -> `FrameHooks::afterWorld` -> feedback blur (`fx_blur` draws the history with alpha =
power, then the scene is blitted into the history if `UpdateBlur` was called) -> `post_final` scene -> display with the
display gamma -> `FrameHooks::overlay` on the display (2D layer) -> swap. The blit is the last use of the scene target.
Deviation from the literal step order: the 2D layer follows `post_final` (D-137 item 4).

**Files**

| File | Role |
|---|---|
| `engine/draw2d/layout.h` | Plain C++: 960 x 544, `TextOrigin`, `ImageOrigin`, `MidHandle`, `PackColor`, `InverseGamma`, `BlurShaderPower`, vignette constants. Tested. |
| `engine/render/draw2d.*` | The Blitz 2D API over the painter: `Color`, `ClsColor`, `Cls`, `SetFont`, `Text`, `StringWidth/Height`, `FontHeight`, `DrawImage`, `Rect`, `Fade`. |
| `engine/render/painter.*` | Quads with `ui_text` / `ui_image` / `fx_fade`; UTF-8 text; `FillRect`, `Clear`. Text is drawn in runs: one call per string, or per run of equal font and colour inside a `TextBatch` (D-189). |
| `engine/render/loading_screen.*` | The shared logo `gfx/scp.jpg.img` (`game.pak`, M4 step 4.2, D-140) centred, its label `loading.creating` as HUD-font text at y = 412, and a thin bar, before the packs are loaded. |
| `engine/render/scene_renderer.*` | History target, `DrawBlurAndCopy`, `SetDisplayGamma`, the MSAA target check. |
| `engine/scene/vignette.h` | `CreateVignette` (OB-003 repaired, D-184; Hor+ widening). `Scene::UpdateBlur` and `CreateBlurImage` are in `scene.*`. |
| `core/utf8.h`, `core/string_table.*` | UTF-8 decoding; `key=value` string tables with `{enter}`. |
| `engine/assets/string_file.*` | Reads a table through `platform::FileReader`. |
| `platform/system_settings.*` | Enter button (the only `<psp2/...>` code of this step). |
| `debug/overlay_test.*`, `debug/test_input.h` | The 2D test page over the floor scene (L + Select). |

**2D coordinate rule.** `GraphicsWidth()` = 960, `GraphicsHeight()` = 544, origin top left, y down, integer pixels,
Blitz integer division. A position written as `GW/2 + k` is `k` pixels from the screen centre, so an original
`GraphicsWidth()/2 - 197` (800 wide) lands 197 px left of the centre of the Vita screen, not of the PC window.
Corner-anchored and full-screen things are not scaled. Hand values from `game.bb`:

| Original | Vita position | Source |
|---|---|---|
| `Text GW/2-197, GH/2-115` (PAUSED shadow, colour 10; text `-194/-118` in `PauseTimer` grey, Pretext) | 283, 157 (text 286, 154) | `game.bb:895-897` |
| `Text GW/2-227, GH/2-115` (YOU DIED shadow; text `-224/-118`) | 253, 157 (text 256, 154) | `game.bb:5491-5493` |
| "Press SPACEBAR to quit", left-aligned at `GW/2-114` (shadow) and `GW/2-111`, y +21 / +19; the Vita line is centred at `GW/2-15` / `GW/2-12` (the original's 198 px width / 2 added) | 465 / 468 | `game.bb:906-908`, `5502-5504` |
| `DrawImage img, GW/2-ImageWidth/2, GH/2-ImageHeight/2` (640 x 480) | 160, 32 | `game.bb:385`, `747` |
| "Can't pause on this floor" at `GW/2-151, GH-150` | 329, 394 | `game.bb:1846` |
| scpdone prompt `Text GW/2, GH/2+140, True, True` | centre (480, 412) | D-123 |

**Blitz commands ported** (`draw2d.cpp` carries the same references): `Text` `bbgraphics.cpp:596-601`, `DrawImage`
`806-810`, `MidHandle` `877-881`, `Color` `547-549`, `Cls` `576`, `Rect` `gxcanvas.cpp:365-390`, `StringWidth` `635`, `StringHeight` `640`,
`FontHeight` `631`, `SetFont` `571`, `ClsColor` `567`, `GraphicsWidth/Height` `527/531`. The
font and picture files are the packs'.

**Feedback blur.** `dreamfilter.bb`: `CreateBlurImage` once (renderer: `CreateBlurImage()`), `UpdateBlur(power)` once
per game tick while the effect is on. The renderer draws with the power of the previous copy; after the copy it takes
the new power. Power >= 1 is clamped (fully opaque history: a frozen picture). The history is 960 x 544 RGBA8 without
MSAA, black at creation, 2,040 KiB plus 2,040 KiB depth that vitaGL allocates at the first copy. **Pause screen (D-171, post-port):** the history is sampled exactly 1:1 (NEAREST, no
offset), which makes a still picture a fixed point; while the game is paused `Snapshot::blurTexelOffset` (3/16 texel,
`PauseBlur::kTexelOffset`; Blitz3D's D3D7 sprite is half a texel off, which smeared the Vita picture) makes the renderer
sample it LINEAR with a `uvMap` offset of (-d / 960, +d / 544): a fraction of a texel up and left, so the
feedback blurs and drifts the picture. The pause loop caps it (`game/pause_blur.h`: 100 passes, then no more `UpdateBlur`)
and the resume recovers in 9 ticks by replacing the POWER of the 250-tick tail (`BlurTimer` itself is untouched).
**A new run (D-186, A18):** the history outlives a run, so `Run::Impl::StartRun` calls `Scene::DropBlurHistory`
(`Snapshot::blurDrops`): the renderer draws nothing of it until a copy has replaced it (`engine/scene/blur_history.h`);
without this the last run's picture was drawn over the black start.

**Display gamma.** `post_final` `invGamma` = `InverseGamma(gamma)`; default 1.0 identity; clamp 0.5..2.5; render thread
only; the setting is saved by the Settings row. The 2D layer is drawn after it and is not affected, except a picture that is
there to show the gamma: `painter::DrawImageGamma` draws an image through the `post_final` program (clip-space quad, `uvMap`
onto the image), used by the calibration screen's Smiler (`DrawCommand::Image`, D-170).

**Text and strings.** UTF-8 everywhere. Russian texts come from `assets/strings/{en,ru}.txt` (loose files, not packed);
`{enter}` becomes U+E000 (Cross) or U+E001 (Circle), glyphs of the HUD font. The HUD font holds the Russian alphabet and
the symbols (163 glyphs, 128 x 256 atlas, 35,424 bytes).

**MSAA diagnostics.** After a target is created (start-up and each profile switch) the renderer logs
`SCENE: target check (...)` once the first frame on it was drawn, because vitaGL makes the multisampled depth buffer at
the first scene, not at creation (D-137 item 16).

**Expected `boot.log` lines** (a boot into the floor test; wording as in the source):
`SYSTEM: enter button cross (...)`, `STRINGS: app0:assets/strings/en.txt ok, 2 entries` (and `ru.txt`), `LOADING: screen
ready (gfx/scp.jpg.img 640x480, bar 3 px high)`, `SCENE: ok target=960x544 msaa=4x ...`, `SCENE: blur history created
960x544 RGBA8 1x (...)`, `OVERLAY: 2D test page ready (L+Select), enter button ...`, `SCENE: target check (start):
requested 4x ... measured N KiB, estimated 14280 KiB (colour 2040 + depth 8160 + blur history 4080)` (about 10,200 KiB
without the history), then per change `OVERLAY: blur preset ...` / `display gamma ...` / `picture ...` / `text screen ...` /
`language ...` / `fade ...` / `white flash ...`, and every second `RENDER_TEST: stats ... | 2d page=... blur=... gamma=...
picture=... text=... lang=... fade=... blur_drawn=... history_copied=...`. After a live switch: `SCENE: creating the scene
target with Nx MSAA after a profile switch`, `SCENE: reconfigured ...`, `SCENE: target check (profile switch): ...`.

## Floor signs (M3 step 3.6, D-138 accepted)

Nothing here has been built or run on a Vita: syntax-checked with the host clang, rules tested on the host
(`tests/test_signs.py`, `tests/signs_port.py`), `canvas_text.cpp` compared with its Python twin by a throwaway C++
harness (D-110). Decisions: [D-138](DECISIONS.md#d-138-floor-signs-the-vita-prompts-and-the-logo-check-m3-step-36).

- `core/blitz_cube.h`: the vertex, UV and corner tables of Blitz `CreateCube` (`meshutil.cpp:4-33`), shared by
  `render/mesh.cpp` (`CreateCubeMesh`) and the glyph quads. `core/mat4.h` gained `DepthBias`.
- `engine/draw2d/canvas_text.{h,cpp}` (plain C++, no game knowledge): `LayoutCanvasText` is `Text(x, y, text, True,
  True)` on a canvas as a list of at most 12 glyph rectangles; `BuildCubeGlyphQuads` makes the triangles for the
  faces of a cube model that face the camera, in the plane of each face, mapped through the cube's UVs.
- `game/floor_sign.{h,cpp}`: `LayoutSignText` (the 512 x 512 canvas at (256, 256)) and `CreateFloorSign` (the cube,
  `ScaleEntity 0.25`, `PlaceSign`, the shared texture, the glyph list). Which text a floor shows is M5.
- `game/floor_stack.*`: `SetSignResources`, `AddFloor(..., signText)`, `SetSignText`; the sign entity is shown, hidden and
  render-culled together with its floor (D-136), and the floor's world box includes the sign's cube.
- `engine/scene`: an entity has an optional pointer to a `CanvasText`; `Scene::Publish` copies it into the snapshot (up to
  `kMaxCanvasTexts` = 32 per frame), so the render thread never reads the floor's storage. `TexState::mipmapped` carries
  the texture's Blitz MIPMAP flag.
- `render/scene_renderer.cpp`: a cube with a glyph list draws as usual (`world_ffp`), then `DrawCanvasText`: one draw
  call for all quads of the sign with the `sign_text` program, alpha blend, depth test LEQUAL without a depth write, the clip
  z of the matrix lowered by `kSignDepthBias` (2 * 2^-20) so the coplanar quads pass. Both the sign texture and the glyph
  atlas are sampled at level 0 with bilinear filtering (the original canvas has no mips); the sampler of the draw is set
  and restored. `FrameStats` has `canvasTextsDrawn` and `glyphQuads`.
- Debug scene (`debug/render_test.cpp`): R + Select opens the sign view (cycle texts, faces, fog presets, floors, distance,
  and an automatic walk-away); boot.log lines `SIGN: ...` per change and the per-second stats line gets `signs drawn`,
  `glyph_quads` and the view state.

Expected `boot.log` (the owner's check): the existing `SHADER:` lines (all eight `ok`), `RESOURCES: ...` with
`gfx/sign.jpg.t9` and `gfx/pretext.ttf.f128`, `RENDER_TEST: floors added=62 of 62`, no `FAIL`; in the sign view
`SIGN: view on floor=1 face=-Z dist=1.00 text="2" glyphs=1 fog="game 1..2.8 black (3166)" ...`, then a `SIGN:` line per
button press; every second `RENDER_TEST: stats ... | signs drawn=<n> glyph_quads=<n> sign_view=1 floor=<n> face=<f> dist=<d>`.

## Overlapping surfaces: depth layers (D-191 proposed)

Drawing only; host-tested (`tests/test_zfight_fix.py`), not yet run on a Vita.

- `render/scene_renderer.cpp` places models and sprites relative to the eye (`core::RotationOnly`, `RelativeToEye`).
- `core/depth_layers.h`: what each entity gets (`scene::Scene::SetDepthLayer`, copied into the snapshot's `DrawItem`):
  its floor number (rooms, signs, door, label), a fixed amount (event cubes), or nothing; `core::DepthPull` applies it
  to the mvp as a fraction of the eye distance. One rule for every world program. The glyphs' `DepthBias` goes on top.
- A new model that can lie in the plane of a room's face needs a layer, or it ties with it.

## Collision, picks and the walker (M4 step 4.1, D-139 accepted)

Nothing here has been built or run on a Vita: syntax-checked with the host clang, the rules tested on the host
(`tests/test_collision.py`, twin `tests/collision_port.py`), and the real C++ compiled for the host and run by a throwaway
harness that is not in the repository (D-110). Decisions: [D-139](DECISIONS.md#d-139-collisions-picks-entityvisible-and-entityinview-m4-step-41).

- `core/b3d_geom.h`: `Line`, `Box` (with `overlaps`, `expand`, `update`), `Plane` (point/normal form, `t_intersect`,
  `intersect`, `nearest`), `Transform * Line / Box`: the geometry of `geom.h` that the collision code needs.
- `engine/collision/collision.{h,cpp}`: `Collision` (`update`, `sphereCollide`, `triangleCollide`, `edgeTest` of
  `collision.cpp` "NEW VERSION"). One DEVIATION(D-139): a zero-area triangle is skipped (its NaN normal is not a hit).
- `engine/collision/mesh_collider.{h,cpp}`: the bounding tree of `meshcollider.cpp` (16 triangles per leaf, longest axis,
  stable sort by centre), built at load from the RAM positions and indices (D-134 item 3), shared by every copy of a mesh;
  `Collide` allocates nothing and never writes to the collider. Plain C++17, no GL.
- `engine/collision/world.{h,cpp}`: `World` over a `scene::Scene` (simulation thread only, D-116): the collision table,
  `UpdateWorld`, the collision results, `LinePick` / `Picked*`, `EntityVisible`, `EntityInView`, the broad phase and `Stats`.
  Fixed pools: 32 rules, 512 collision records, the scene's 1024 entities (`sizeof(World)` 131,632 bytes since step 4.1b; 125,480 before).
- `engine/scene/object_data.h`: the collision part of a Blitz `Object` that every entity carries (`collisionType`, `radii`,
  pick mode and obscurer flag, `prevTform`, velocity, the collision list, the mesh's `ModelGeometry`). `Scene` got
  `EntityType`, `EntityRadius`, `EntityPickMode`, `ResetEntity`, `SetModelGeometry`, `EnumEnabled`, `EnumAll` (step 4.1b);
  `ShowEntity` and
  `CopyEntity` reset the collision state as Blitz does.
- `engine/render/mesh.{h,cpp}`: `Mesh::collider` (a `shared_ptr<const MeshCollider>`, built by `CreateMesh` and
  `CreateCubeMesh` for collapsed meshes; the surfaces' CPU copies are released after it), `MeshGeometry(mesh)`. The mesh
  layer is the only place that knows both the GL mesh and the collider; the collision code never sees GL.
- `game/collision_types.h`: `hit_*` (`game.bb:395-400`) and `SetupCollisions` (`game.bb:644-652`, in the original order).
  `game/floor_placement`: `CreateFloorRoom` sets `EntityPickMode 2` and `EntityType hit_map` before it turns and places
  the floor (`game.bb:2046-2054`); `CreateDoorAndLabel` sets the type between `ScaleEntity` and `PositionEntity`
  (`2275`, `2283`).
- `debug/walk_mode.{h,cpp}`, integrated in `debug/render_test.cpp`: the WALK mode (below).

**How a sweep runs.** `UpdateWorld` enumerates the enabled entities (a hidden floor is not enabled), groups those with a
type, and for each entity in enumeration order: clears its collision list, runs `collide` if it has a type, then stores the
transform and velocity. `collide` is `world.cpp:145-282`: if the position did not move more than `EPSILON` per axis it is
snapped back and nothing else happens; otherwise the ellipsoid is turned into a sphere by scaling y with `radius_x /
radius_y`, and up to 9 hits are resolved by sliding along the planes hit (two planes: along their crease, three: stop), with
the response 2 / 3 limits on the length of the slide, ending at `hits < 10` with the new position, else at the old one.
Per pass the candidates are the entities of the destination types in creation order; `Collision::update` keeps the LAST of
equal hit times, so the order is part of the result. The broad phase only removes meshes that the root box test of
`MeshCollider::collide` would remove (D-139 item 5).

**Picks see hidden floors (step 4.1b, D-139 item 6).** The floor window hides far floors with `HideEntity`, which takes them
out of every sweep (D-136, unchanged). `LinePick` and `EntityVisible` instead walk `Scene::EnumAll` and test every entity
that is enabled or marked with `World::SetPickWhenHidden`, in creation order, box test first: the result is the one a scan
over all floors gives, like the original's. The debug scene marks floors 0..60. Cost: one box test per pickable mesh
(`Stats::pickBoxTests`; 61 per pick on the test layout, 51 of them `pickHiddenBoxTests`).

**The walker** (`debug/walk_mode`, R + Triangle in the render test; R + Triangle again leaves). It puts the player's collider
(`game.bb:489-491`) under the camera, runs the movement and gravity of the main loop and `World::UpdateWorld` per the frame
limit, and writes the camera at the collider + 0.58. The free camera, the fly-through and the sign view are off while it
runs; Start (profile switch), Select (overlay) and L + Select (the 2D page) work as before.

| Button in WALK mode | Does |
|---|---|
| left stick | walk: forward 0.02, back 0.016, sideways 0.012 per tick at full deflection (the fixed dead zone of `platform/stick.h` since M5 step 5.1; 0.2 before) |
| right stick | look |
| L (hold) | sprint x1.7 |
| Cross | respawn at the start of this floor: floor 0 the game's start (`game.bb:805`, -2.5, -1.0, -0.5), every other floor the stair landing (0.5, -1.0 of the floor) settled on the floor under it (`LinePick` 40 down, `game.bb:5466`); dropspeed 0, `ResetEntity` |
| Left / Right | previous / next floor of the layout (0..60), respawn there |
| Square | put the test pivot (an enemy collider, radii 0.2 / 0.5) 1.5 units in front, at the walker's height |
| Down | take the test pivot away |
| Circle | probes: `LinePick` straight down 4 units, `EntityVisible` camera to pivot, `EntityInView` of the pivot and the door; one `WALK: probe` line (with `boxes=` and `hidden=`, the box tests of the pick) |
| R + Triangle | leave WALK mode (the free camera continues at the walker's eye) |
| Start / Select / L + Select | as in the free camera |

The overlay adds three lines (floor, collider y, drop speed, ground contact, collision count and the `UpdateWorld` rhythm;
the counters of the last second and the `UpdateWorld` time; pivot visibility, in view, door in view, pick) and a button
line. Up (the fly-through) is off in WALK mode.

Expected `boot.log` (the owner's check): the existing lines, then `COLLIDER: meshes=47 without=2 triangles=30046 nodes=5159
biggest_triangles=2813 bytes=1501028` after the `RESOURCES:` lines (the 47 collapsed meshes; `mental.b3d` and `spider.x` keep
their hierarchy and have none; these numbers are from the host's conversion of the same files and should match),
`WALK: init collisions_table=ok refused=0 radii=0.20/0.72 enemy_radii=0.20/0.50 (game.bb:431-432, 2025)`, `RENDER_TEST: floors
added=62 of 62`, no `FAIL`. In WALK mode `WALK: entered floor=<n> collider at x,y,z radii 0.20/0.72`, then every second
`WALK: floor=<n> at=<PlayerFloor> y=<y> drop=<d> ground=<0|1> coll=<n> | upd=<n>/<N>tick avg=<us>us max=<us>us | sweeps=<n>
passes=<n> cand=<n> rej=<n> tri=<tested>/<in leaves> hits=<n> lim=<n>`; standing on a floor, `ground=1`, `y` about 0.7236 above the
floor surface (floor 0: -1.2764), `drop=0.000`, `lim=0`, and `at=<floor+1>` (the original's `PlayerFloor` rounds up while standing).
Every respawn (Cross, Left, Right) pushes `WALK: respawn floor=<n> room=<mesh> game start x,y,z` (floor 0) or `... landing
x,y,z floor under it at y=<y>`; on floors 38 and 41 of the test layout (`mapnothing`, `map_elevator_end`) instead `WALK: respawn
floor=<n> room=<mesh> no floor under the landing (pick down 40 from y=<y> hit floor <m> at y=<y>)` and the walker falls on to
that other floor (`at` then differs from `floor+1`). `upd=` is 60/1tick in Performance and 30/2tick in Battery saver. `cand` should stay a
handful per sweep (the walker's own floor and, near the stair, a neighbour) while `rej` is about 60 per pass.

## Engine audio (M4 step 4.3, D-141 accepted)

**Not built, not run on a Vita.** Syntax-checked with the host clang against hand-written SoLoud declarations
(`tests/syntax_stubs/`, with the signatures of the package's pinned SoLoud commit as the maintainer checked them; not the package headers); the rules are tested on the host through a Python twin
(`tests/audio_engine_port.py`, `tests/test_audio_engine.py`). Decision and assumptions: [D-141](DECISIONS.md#d-141-engine-audio-on-soloud-commands-threads-channels-and-the-3d-model-m4-step-43);
Blitz-to-SoLoud mapping: [STACK.md](STACK.md#audio--soloud).

- `engine/audio/types.h`, `path.h`, `pcm_entry.h`, `model3d.h`, `command_queue.h`, `channel_table.h`: plain C++ (no SoLoud, no Vita):
  the handle (23-bit serial + 8-bit slot), the sound path rule, the `pcm` entry parser, the 3D model (inverse-distance gain
  and a constant-power pan from the listener pose), the 512-command ring and the channel table with its mirror.
- `engine/audio/mixer.h` + `mixer_soloud.cpp`: the only code that includes SoLoud (rule 8). `Mixer` starts SoLoud
  (VITA_HOMEBREW, 44.1 kHz, 1024 frames, stereo, as S-4), owns one `PcmSource` (int16) or `WavStream` per sound and one silent
  keep-alive voice, and exposes `Play / Stop / SetGains / SetPause / LoopSource`. Compiled with `-fno-rtti`.
- `engine/audio/sound_bank.{h,cpp}`: loads every `pcm` and `ogg` entry of the opened packs (menu, game, language) into RAM and
  the mixer, by entry name (`<path>.2d` / `.3d`); `Find(path, use3d)` is `LoadSound` / `Load3DSound`. One `AUDIO: FAIL` line and
  no placeholder when an entry is bad (D-015).
- `engine/audio/audio.{h,cpp}`: `Engine`, the facade of the Blitz commands (`LoadSound`, `Load3DSound`, `SoundVolume`, `LoopSound`,
  `PlaySound`, `StopChannel`, `ChannelPlaying`, `ChannelVolume`) and the control thread.
- `engine/audio/sound_scene.{h,cpp}`: `EmitSound(sound, scene, entity)`, `CreateListener(scene, parent, ...)`, `RenderWorld`
  (positions of the emitted channels and the listener, once per rendered frame as Blitz does), `EntityFreed` (before `FreeEntity`).
- `platform/thread.{h,cpp}`: a thread on a chosen core, `CurrentThreadId`, `PinThreadToCore`.
- `debug/sound_test.{h,cpp}`: the sound page (**L + R + Square**), hooked into `debug/render_test.cpp` with three calls.

Threads (D-116):

| Thread | Core | What it does |
|---|---|---|
| simulation | 1 | Calls the Blitz commands; never SoLoud, never blocks. Each command is a slot of the ring; `EndTick()` publishes the tick. `ChannelPlaying` reads the simulation's own channel table plus the mirror. |
| audio control (`audio_control`) | 2 | Every 4 ms: if a tick is published, applies its commands (play, stop, volume, positions, listener), recomputes the gains of every positioned channel (`setVolume`, `setPanAbsolute`), and every 16 ms ends the voices SoLoud has finished (writes their serial into the mirror), applies pause and master volume. Pins SoLoud's mixer thread to core 2 once it is known. |
| SoLoud mixer | 2 (pinned) | SoLoud's own thread: mixes 32 voices, decodes Ogg (`WavStream`), reads the int16 sources, outputs through the Vita backend. It never reads the card (D-187). |
| stream reader (`audio_reader`) | 2 | Reads the streamed sounds ahead into RAM (`engine/audio/stream_cache.*`), one 32 KiB block at a time, playing voices first; sleeps 20 ms when nothing is missing. |

Main-thread start-up (`main.cpp`): `Engine::Start` (SoLoud, control thread) before the simulation thread, the sounds on the loading
screen by the loader thread (core 1, M7 step 7.4: `BeginSoundLoad` / `AddSound` / `EndSoundLoad`), `RenderTest::SetAudio`. The lifecycle in `RunSimulation` calls `SetSystemPaused(true)` on every pause
reason and at the start of a resume, `false` when ticking restarts.

Game hook-up for M5 (not done here): call `SoundScene::RenderWorld(scene)` wherever the game calls `RenderWorld`, `EndTick()` at the end of
every tick, `EntityFreed(scene, e)` before `Scene::FreeEntity(e)`, `Engine::SetGamePaused` from the pause screen.

**The end of a run (post-port A14).** `Engine::StopAllChannels` (`Run::Impl::TearDown`) stops every channel, kept or not, 2D, 3D, streamed or
paused, and drops plays that were requested but not started. It is not a queued command: it counts a stop generation that each `Play` command
carries, and the control thread applies it before it applies a pause change, so it works without a further `EndTick` and nothing resumes. The menu
music and the video stream are not channels.

Expected `boot.log` (the owner's check): `AUDIO: SoLoud <version> backend=<name> 44100 Hz 2 channels buffer=1024 frames max_active_voices=32 (set
result 0)`, `AUDIO: control thread started on core 2 (poll 4 ms, queue 512 commands of 52 bytes, 256 channel slots)`, after the
`RESOURCES:` lines `AUDIO: bank sounds=112 (2d 57, 3d 55) pcm=49 (11.69 MiB RAM) ogg=53 (9.66 MiB RAM) streamed=10 (10.99 MiB in the pack, none in RAM; D-176) read=<ms> total=<ms>` (before D-176: `ogg=63 (20.66 MiB RAM)`), then
`SOUNDTEST: ready, 112 sounds; circle sound=sfx/radio/radiomusic.ogg.3d music sound=sfx/music/ice_demon.ogg.2d; open with L + R + Square`.
With the page open, one line per action and every second `SOUNDTEST: t=<n>s voices=<active>/<all> live=<n> queue_hw=<n> overflows=0
pos_dropped=0 refused=0 noslot=0 mixer_cb=<n>(+~43) max_gap_ms=<n> late=<n> drains=<n> paused=0` (about 43 mixer callbacks a second:
44100 / 1024), and once `SOUNDTEST: mixer thread 0x<id> affinity mask 0x00040000 pinned_to_core2=1 (S-4)`. No `FAIL`.

**Streamed game music (D-176).** Ten long 2D tracks of `game.pak` are `ogg_stream` entries (type 6): the loader thread hands the bank an empty blob
(`PackLoader::Run`, nothing read) and `SoundBank::Add` makes the mixer source with `SoundData::stream`. `Mixer` keeps, per streamed source, one or
more **lanes** (`StreamLane`: a `PackStreamFile` over a `StreamCache`, and a `WavStream` over that). The sound's `StreamEntry` (its own `assets::Pack`
handle and the entry's first 128 KiB) is shared by the lanes; the first lane parses the Ogg at the load and later ones copy the result, so a new lane
needs no card access. `Mixer::Play` takes an idle lane of the source (its last voice is no longer a valid SoLoud handle) or makes another one for an
overlapping voice (the game does that: `ChaseSFX` on the chase channel and the music channel), up to 4 per source; everything above the mixer
(channels, volume, `LoopSound`, `ChannelPlaying`, the end mark) is the same code as for a sound in RAM. `AUDIO: game streams (...)` counts the reads.

**Read-ahead (D-187).** Each lane has a ring of 5 x 32 KiB that the `audio_reader` thread keeps filled with what follows the decoder's position (and,
past the end, what follows the head, for a loop). The decoder runs behind a gate (`GatedStreamInstance`): it is called only with 16 KiB in RAM,
otherwise the voice is silent, keeps its place and fades back in once 48 KiB are there. SoLoud's `getAudio` loops for ever on a short read, so it
must never see one.

## Animation and skinned drawing (M4 step 4.2, D-140 accepted)

Nothing here has been built or run on a Vita: syntax-checked with the host clang against the Vita headers, the animator
compiled for the host with the real `mental.b3d` entry and tested (`tests/test_anim.py`, twins `tests/anim_port.py`,
`tests/skin_pose.py`), and **the new shader has never been compiled** (the owner's bake round, D-140 item 10). Decisions:
[D-140](DECISIONS.md#d-140-animation-gpu-skinning-the-animation-view-and-the-shared-logo-m4-step-42).

- `engine/anim/skin_model.{h,cpp}`: `SkinModel`, built once from the skin section and node table of a mesh entry (plain C++17, no
  GL): the node tree with the loaded transforms, one `SkinObject` per animator object (the mesh and the 35 bones: node, inverse
  bind transform, the slices of its key arrays, the rest box of the vertices it moves) and the 1,905 position, scale and rotation
  keys. Shared and read-only; `render::Mesh::skinModel` points at it. `LocalTransform` is `Entity::getLocalTform`.
- `engine/anim/anim_instance.{h,cpp}`: `AnimInstance`, the state of one `LoadAnimMesh` entity: one float, `_time`.
  `SetAnimTime` / `AnimTime` are `animator.cpp:137-154` and `bbblitz3d.cpp:1441-1499`; `Update` builds the `BonePalette` (36 x 12
  floats) for the current time when it changed (`BuildPalette`: keys, `slerpTo`, normalise, world transforms, `* inverseBind`,
  all in the file's float order); `ComputeAnimatedBox` is the culling box. Built with `-ffp-contract=off`.
- `engine/scene/scene.{h,cpp}`: `LoadAnimMesh(mesh, skinModel)`, `SetAnimTime`, `AnimTime`, a pool of 16 `AnimInstance`
  (`kMaxAnimInstances`; `CopyEntity` gives the copy its own at the same time). `Publish` builds a pose lazily for a drawn skinned model
  whose time changed, copies the palette into `Snapshot::skins` (`DrawItem::skin` is its index, -1 for other models) and counts the
  time spent (`TakeSkinStats`: poses, total and longest). **Snapshot 115,976 -> 143,632 bytes**; three buffers: +82,968.
- `engine/render/mesh.{h,cpp}`: `Mesh::skinModel`, `Mesh::nodeWorld` (each node's transform below node 0, so that a hierarchy that is
  drawn static, `spider.x`, is drawn with `entity * nodeWorld[surface.node]`), `Mesh::cullMin` / `cullMax` (the rest box, enlarged
  for a skinned mesh), `MeshSurface::node`, `BindSkinnedSurface` (attributes 2 and 3: bone numbers and weights as normalised
  bytes) and `UnbindSkinnedSurface`. `MeshGeometry` gives a skinned mesh the rest-pose box for `EntityInView` (logic stays on it).
  The CPU copies of the positions and indices of a hierarchy are freed after loading.
- `engine/render/scene_renderer.cpp`: `DrawUnit` uses `world_skinned` for a surface that has skin data when its item has a palette:
  the same uniforms as `world_ffp` plus `glUniform4fv(boneRows, 108, palette)`, one texture stage (the entity's `EntityTexture`),
  drawn in the same order and with the same states as any model (the enemy is an opaque textured model). `FrameStats` has
  `skinnedDraws` and `bonesUploaded` (36 per draw). The cull box is `Mesh::cullMin` / `cullMax`.
- `engine/render/shaders/world_skinned.vert` (+ `world_ffp.frag`): see D-140 item 8; `shader_programs.h` has the ninth program.
  Fixed: 116 of vitaGL's reported 128 vertex vectors.
- `game/animate2.h`: the game's `Animate2`; `debug/anim_view.{h,cpp}`: the animation view (L + Triangle in the render test).
- The loading screen: `render/loading_screen` draws the shared logo (`gfx/scp.jpg.img` in `game.pak`) and the label
  `loading.creating` with the HUD font; `LoadGameTexture` / `LoadGameFont` read them before the resource set.

What to look for in the owner's log (`boot.log`): `SHADER: world_skinned ok` and `SHADERS: OK`; `RESOURCES: OK` and, in the mesh line of
`mental.b3d`, a cull box larger than the rest box; `LOADING: screen ready (gfx/scp.jpg.img 640x480, label "...")`; `ANIM_VIEW: ready
instances=8 spider=1 animators=8 (pool 16)`; in the view `ANIM_VIEW: stats instances_drawn=` (up to 8), `bones_uploaded=` (36 per draw),
`skin_us_avg_per_tick=` and `frame_ms_avg=`.

## The run, the generation and the main loop (M5 step 5.1, D-142 accepted)

Nothing here has been built or run: syntax-checked with the host clang against the Vita headers, and the logic proven on the host
against the original's text (below). Decisions and the choices the docs did not settle: [D-142](DECISIONS.md).

**Files** (`src/game/` unless noted)

| File | Role |
|---|---|
| `generation.{h,cpp}` | Plain C++. `CreateMap`, the sign text of `CreateFloor`, the Rand use of `CreateGlimpses` -> a `MapPlan` (FloorActions, FloorTimer, the room of each floor, every sign text, the glimpses, MapString). No scene, no GL: the host test compiles it. |
| `run.{h,cpp}` | `Run`: owns the game's `scene::Scene`, the collision `World`, the `FloorStack` (up to 168 floors + signs), the audio hook-up, the `GameState`; `StartRun(section, seed)` is game.bb:707-849; `Tick(GameInput)` is one pass of `While QUIT` (852-1865, solo); it publishes its snapshots at the place of `RenderWorld` (1283). |
| `player_loop.h` | The player's part of the loop as function templates over a `Host` (the Blitz commands): music, fog, sprint, stamina, the match, movement, head bob, zoom, gravity, ambient sounds, the fall, the blur, MouseLook, camera follow. The same source runs in the game (host over scene, audio, RNG) and in `tests/test_player_loop.py` (recording host). |
| `state.h`, `entities.h`, `sound_ids.h`, `resources.{h,cpp}`, `sounds.{h,cpp}`, `game_context.h`, `game_audio.h`, `game_log.h`, `game_input.h`, `run_hud.h`, `run_overlay.{h,cpp}` | The Globals and Types of game.bb, the sound handles, the textures, what a handler receives, the audio commands with a null engine, the pad as keys and mouse, the 2D layer of the run. |
| `update_floors.{h,cpp}`, `events/*` | The dispatcher and the event files (below). Step 5.2 filled `enemies`, `glimpses`, `death` and `teleport` (below). |
| `platform/stick.h` | The fixed dead zone and the eight-sector digital directions, for both sticks. |
| `core/blitz_math.h` | `min#`, `max#`, `even`, `Distance2#`. |
| `debug/render_test.*` | The host: one object that owns the renderer, the exchange and the log; RUN mode (default) and TEST mode (the M3/M4 views). |

**Per tick** (`Run::Tick`, game.bb line numbers): the match lights up 870-885 -> the pause loop's pass 887-934 -> Esc 936-961 ->
frame-limit rhythm 986-995 -> music, PlayerFloor, fog 1008-1040 -> sprint, stamina, match flicker, regeneration 1041-1122 ->
movement and head bob 1124-1208 -> `UpdateEnemies` 1209-1211 -> input history, gravity, floor contact, ambient sounds,
fall death 1213-1262 -> `UpdateFloors`, `UpdateGlimpses` 1264-1267 -> `Kill` 1269 (and, from KillTimer 241, the death screen's passes instead of the rest of the tick) -> `UpdateWorld` (every Nth tick, the
D-108 profile) 1283 -> blur by state 1285-1302 -> **snapshot published** (with this tick's `UpdateBlur`, at the place of
`RenderWorld`) -> "Can't pause" 1843-1848 -> `MouseLook` or the frozen camera 1850-1854 -> camera follows the collider + 0.58
1856-1864 (only on a rendered tick) -> `Engine::EndTick`. The snapshot is taken before `MouseLook` and the camera follow, as the
original renders before them, so the first frame of a tick shows the previous tick's camera plus the roll of 1171.

**The proof of exact generation** (plan 23, `tests/test_generation.py`): `tests/generation_twin.py` does not port anything; it
runs the original text of `CreateFloor`, `CreateGlimpse(s)` and `CreateMap` with `tests/bb_interp.py`, a small Blitz3D BASIC
interpreter written from the compiler sources (types by suffix, untyped variables are Ints, nearest-even conversions, 32-bit
floats, no short circuit, and the x86 back end's order of evaluation of sibling operands). The test compiles the real
`generation.cpp` for the host and compares, for 254 seeds (the edges of `SeedRnd` and a spread) and the three starts, every
FloorActions and FloorTimer value, the room (or absence) of every floor, every sign text, every glimpse, MapString, the
AmbientTimer and MatchTimer draws and the Rand state after `CreateMap`, after `CreateGlimpses` and at the end: 762 dumps, all
bit-identical. Two facts the docs had wrong and this proof found (D-142 item 1): a `For` bound is evaluated before every pass, and
the arguments of a call are not evaluated left to right.

**Pools** (all fixed, nothing allocated while playing): enemies 16 (the animator pool of the scene; the largest event makes 4 + 2),
glimpse entries 93 (floors 8..100), objects 128 (30 `CreateObject` sites in the original, each run once when its event starts, never per tick), floors 256 slots (168 used: 0..135,
140..170, 200), scene entities 1024 (at most about 435 live at the start: 168 floors + 167 signs + up to 93 glimpses + door, label, camera,
collider, emitter, vignette), `DirList` 60, snapshot items and canvas texts as before. The only things that allocate are the loaders
and `StartRun` (strings of the resource lookups), never a tick.

### UpdateFloors and the event files

`update_floors.cpp` is `UpdateFloors` (game.bb:2885-5339): part A (2889-4378) loops `For i = 0 To flooramount-1`, and for every
floor whose `FloorTimer(i) > 0` builds the locals `FloorX#, FloorY#, FloorZ#, StartX, EndX` (`events/floor_env.cpp`) and dispatches
on `FloorActions(i)`; part B (4381-5338) does the same once for `PlayerFloor`. Each `Case` calls one handler, in the original's
order, with the original line numbers in its comment; `tests/test_update_floors.py` parses `game.bb` and checks cases, order and
line ranges. **The event steps never edit a shared file:**

- one pair per event, `events/act_<name>.h` and `.cpp` (47 of them: 21 have a part A, 36 a part B), each holding `Act<Name>All`
  (part A) and/or `Act<Name>Player` (part B) as empty stubs, and `struct Act<Name>State {}` for whatever the event keeps between
  ticks (embedded in `GameState` through `events/event_state.h`, generated once);
- every `.cpp` is already in `CMakeLists.txt` (`GAME_SOURCES`);
- a handler gets `GameContext &g` (the Globals `g.s`, the scene, the collision world, the floors, the RNG `g.rng`, the audio
  `g.audio` with the sound handles `g.snd`, the loaded resources `g.res`) and `const FloorEnv &env`. A handler reads like the
  original: `g.s.FloorTimer(i)`, `g.audio.PlaySound(g.snd.StoneSFX)`, `g.s.collider`, `CreateObject(g)`, `TeleportToFloor(g, n)`.
  `StartX` and `EndX` are the floats 7.5 and 0.5 (even floors) or 0.5 and 7.5 (odd): D-182 (OB-015; the original has Ints,
  8 and 0).
- **Before porting a line with two or more calls that draw random numbers, read "Order of evaluation" in
  [PORTING_GUIDE.md](PORTING_GUIDE.md)**: the draws are not in the order they are written.

Sizes (original lines) and a proposed split for the parallel steps; the maintainer assigns:

| Step | Events |
|---|---|
| 5.3 small events | PROCEED, RADIO2, RADIO3, RADIO4, SPIDER, RANDOM_SOUND, FLASH, TURNAROUND, UNKNOWN, LIGHTS, LIGHT, STEPS, BREATH, RUN, RUN_2, RUN_3, RUN_4, 173, GORIGHT, CELL, CELL_2, LOCK, TRICK1, TRICK2, TRICK3, TRAP, ROAR, WAIT, BEHIND, CHARGE173, CORNER_TRAP, BLUR, BROKENROOM, MAZE, HALLWAYTRAP, ATTENTION, MENTAL_TRAP, SUDDEN_ATTACK (all under about 75 lines per part) |
| 5.4 set pieces (**done: [Set pieces](#set-pieces-endings-and-intro-m5-step-54-d-145-accepted)**) | ELEVATOR_START (96), ELEVATOR (72), 173_2 (46 + 61), BIGSTAIRSROOM (50), TRANSITION (84), ILLUSIONS (75), ILLUSIONS_2 (75), ENDING (258), ENDING_2 (294) and the intro, the endings' sequences |

## Input (M5 step 5.1, D-105, D-142)

`platform/stick.h` is the one place that reads the stick bytes: both sticks go through `ApplyStickDeadZone`, fixed and not
configurable: a radial **inner dead zone of 0.12** (below it the stick reads zero), an **outer one of 0.05** (from 0.95 of the
travel on it reads full), linear between. The movement keys have a third fixed number, the **press threshold 0.40** of the dead-zoned
magnitude (raw travel 0.45): a direction is a pressed key only from there, so a stick that rests a little off the centre never walks
the player (console finding, D-142 item 5). The look stick does not use it. `main.cpp` turns the pad into `game::GameInput` (the original's keys and mouse):

| Original | Vita |
|---|---|
| `KeyDown` W A S D (17, 30, 31, 32) | the left stick, from a dead-zoned magnitude of 0.40 (press threshold), in eight sectors of 45 degrees centred on the axes and the diagonals (within 22.5 degrees of an axis only that direction, in a diagonal sector two), or the D-pad; the arrows are never set |
| `KeyDown(42)` | L, or L3 on a PS TV |
| `MouseDown(1)` | R or Cross (held) |
| `KeyHit(1)` | Start |
| `KeyDown(12)`, `KeyDown(13)` (pause screen) | D-pad left, right (held) |
| `KeyDown(57)` (pause screen: quit) | the system's enter button, see D-142 item 10 |
| `MouseXSpeed()`, `MouseYSpeed()` | the right stick: `16 * s * |s|` counts per tick (a signed square, D-142 item 8), then the original's five-sample average x 0.3 x sensitivity |

Speed never scales with the tilt. The sensitivity is the original's `0.75` and its pause steps (0.01 per pass, 0.05 after a
second of holding, 0.1 to 10); it is not saved before M6.

**Debug tools** (since M6 step 6.3 in the hidden debug menu, [below](#the-debug-menu-m6-step-63-d-153-accepted); the Select chords of M5 and the always-on debug text are gone): floor jumps (up the stairs
is a lower floor number, deeper a higher one; `TeleportToFloor`), restart with the chosen section and seed (random, 1, 2, 3, 12345, 87087, 20261203), the HUD debug lines, and the render test scene with
its views.

## Enemies, glimpses, death and restart (M5 step 5.2, D-143 accepted)

Nothing here has been built or run: every changed `.cpp` is syntax-checked with the host clang against the Vita headers, the vitaGL
sources and the SoLoud stubs, and the logic is proven on the host against the original's text (below). Decisions and the choices the
docs did not settle: [D-143](DECISIONS.md).

**Files** (`src/game/`)

| File | Role |
|---|---|
| `enemy_loop.h` | `CreateEnemy` (2002-2040), `UpdateEnemies` (1943-2000) and `UpdateGlimpses` (2137-2155) as templates over a `Host` that is the Blitz command set (`EntityX`, `MoveEntity`, `PointEntity`, `EntityVisible`, `Rand`, `EmitSound` ...). |
| `death_loop.h` | `Kill` (5429-5535), the pass of the death screen's loop (5482-5530), `RestartGame` (5348-5427) and `TeleportToFloor` (5537-5562), same style. `Kill<true>` is the multiplayer respawn (5453-5478), proven but never instantiated by the game. |
| `scene_host.h` | `SceneHost`: the Host over `Scene`, `collision::World`, `GameAudio` and the RNG (`FreeEntity` calls the audio's `EntityFreed` first). `Run::Impl::RunHost` adds what only the run can do (the floors, the door and label, `CreateMap`, the glimpse sprites, the published frame). |
| `enemies.{h,cpp}`, `glimpses.cpp`, `death.{h,cpp}`, `teleport.cpp` | The instantiations with the game's host and the helpers the events use: `CreateEnemy(g, ...)`, `EnemyOf(s, handle)`, `DeleteEnemy(g, handle)`. |
| `entities.h` | `HandlePool<T, N>` (the enemies), `FixedList<T, N>` (glimpses, objects). |

**Enemy handles.** The events keep enemies in object variables (`CurrEnemy`, `EnemyMental`, `EnemyRedmist`, `EnemyClothwander` .. `4`) and
test them with `<> Null`. In Blitz a deleted object stays allocated while a variable points at it and compares equal to Null
(`_bbObjCompare` compares `fields`, `basic.cpp:321`), and a field of it stops the program. `HandlePool` has the same semantics: a handle is
a serial number that is never reused, `Get(h)` answers `nullptr` for Null (-1), a deleted enemy or a stale handle, iteration is creation
order and `Next(h)` may be asked of a handle the loop body deleted (so `For ... Each` with `Delete` works as in Blitz). `FixedList::Erase`
shifted the indices, which would have broken `CurrEnemy`. The events (5.3, 5.4) write `g.s.CurrEnemy = CreateEnemy(g, ...)`,
`if (Enemy *e = EnemyOf(g.s, g.s.CurrEnemy)) e->speed = 0.013f;` and `DeleteEnemy(g, g.s.CurrEnemy)` (docs in `enemies.h`).

**Pools.** Enemies 16 (`kMaxEnemies`, equal to the 16 animators of the scene: `LoadAnimMesh` of `mental.b3d` fails with the 17th), glimpses 93,
objects 128. How many enemies the events can keep alive at once, counted from the original (`python3 tests/enemy_pool_report.py`):
five events never free theirs (`CELL`, `CELL_2`, `TRICK1`, `TRICK2`, `BLUR`), at most **4** of them in any of 357 generated maps (119 seeds x
three sections); the largest single event makes **6** (`ENDING_2`); plus two more events running at once: **about 12**, leaving 4 free. An
**estimate from reading the source, not measured and not proven for every path**: the events delete through the global `CurrEnemy`, which can
delete another event's enemy and leave this one for good, and `ACT_ILLUSIONS`, `ACT_ILLUSIONS_2` and `ACT_ENDING_2` delete every enemy. If the pool
is ever full, `CreateEnemy` answers Null and writes `GAME: FAIL CreateEnemy ...` to `boot.log`; raising it also needs a larger `kMaxSkinned` (D-140
item 4, snapshot size). Every enemy's mesh draws a bone palette: with more than 16 skinned models in one snapshot the rest would draw without one.

**What allocates.** Nothing per tick: the pools are fixed arrays, `CreateEnemy` takes an entity slot and an animator slot (no heap), the
glimpse and sign entities of a restart come from the same entity pool. A restart allocates like the original's load: `CreateMap` builds the
floors (168 `AddFloor` calls: mesh entities, sign cubes, glyph lists), `CreateGlimpseSprites` the glimpse sprites; the previous run's entities
are freed first (floors, signs, the door and label pair, every enemy's three entities, glimpses, objects), so the entity count after a
restart should equal the count after the first start (not run: `GAME: restart #n ... entities=` in `boot.log` shows it, next to
`GAME: run start ... entities=`).

**The death screen.** `Kill` runs once per tick while `KillTimer > 0`: the camera falls (KillTimer 2..89), the ambient light goes red and black,
the music and voice channels fade, `DeathSFX` at KillTimer 1. At KillTimer 241 it sets `GameState::DeathScreen`, which replaces the original's
blocking `While temp = False` loop: from then on `Run::Tick` does only `DeathPass` (one pass every 20 ms, like the pause screen: 50 per
second, the first at once) and returns. A pass is `RenderWorld` + `UpdateBlur(1.00)` (the frame is published in `UpdateBlur`, as in the main
loop), the PauseTimer ramp 0 .. 200 and back to 100 that fades the text in, and the keys: Start (`KeyHit(1)`) restarts, the enter button
(`KeyDown(57)`, only after it was up once, DEVIATION as D-142 item 9) quits (the host decides, M6: the menu). On the restart `RestartGame`
runs and the same tick goes on with the rest of the iteration (`AfterKill`: `UpdateWorld`, the blur, the camera), as the original returns from
`Kill`. The text ("YOU DIED" in Pretext, `prompt.restart`, `prompt.quit`) is drawn by `RunOverlay` from `RunHud::deathScreen` /
`deathGrey` at the original's positions (5489-5504).

**RestartGame** frees the floors, enemies, glimpses and objects, zeroes `FloorTimer` / `FloorActions` for 0..209, resets the fields listed in
5373-5394 and 5396-5398 (fog, GameStarted, the collider's pose and radii, IsPaused, PauseTimer, PauseBool, GAME_END, dropspeed, steptimer,
breathtimer, crouchtimer, IsCrouched, KillTimer, MusicTimer, BlurTimer 350, introtimer 150, DeepMusicON, the ambient light, the music
volume), draws the new map and glimpses from the RNG as it is (not reseeded), places the player per section (second area, lower sector, else
the pre-run pivot), computes PlayerFloor, moves the collider up by 0.1, turns it to -90 and stops the music, voice and chase channels. It
keeps everything else: the stamina, ZoomTimer, the head bob, the mouse look, AmbientTimer, MatchTimer, the events' state, the sensitivity.

**Proof on the host** (`python3 -m unittest tests.test_hunt_loop`, with `tests/hunt_twin.py` and the extended `tests/bb_interp.py`): the real C++
templates run with a recording host over scripts of ticks (8 seeds x 500 ticks of enemies and glimpses in the upper sector, plus the lower
sector and the second area; the death in the three sections with the restart key on pass 1, 7 and 40; the quit key; the multiplayer branch;
`TeleportToFloor` over 52 floors); `hunt_twin.py` runs the original text of the same functions on the interpreter. The traces (every
command with its float arguments as bit patterns, every `Rand` and `Rnd` call, the sound commands, the Globals and every enemy's fields at
intervals) are compared line by line and are equal. The interpreter learned `For ... Each`, `Delete` inside the loop, the dead object equal to
Null and the type of a field access (by the field, not the suffix). Mutation check: a short-circuited `Rand(0,2)` and a float `KillTimer/2`
are both caught. No site in these functions has two operands that draw random numbers, so the x86 evaluation-order model is never consulted
(`CreateGlimpse`'s three draws are generation, proven in 5.1).
**Not provable on the host:** collisions, picks, `EntityVisible`, `EntityInView`, the animation sampling and the audio (the engine's, M4); here
they are inputs (a model world and a hash oracle, the same function in both languages). The scene work of `RestartGame` is one call per
piece (`FreeFloors`, `CreateMap` ...), compared as one line. The overlay's text drawing is not part of it.

**Debug tools** (debug menu, *Enemies* page): the enemy preset (mental 0.013, mental 0.035, mental 0.0 still, 173 still, 173 0.01, 173 0.035, eyekiller, clothwander, unknown, REMOVE ALL), *Spawn* makes it 2.5 units in front of the player at the level
of the feet through `CreateEnemy` (`CurrEnemy` is set, as the events do) or removes every enemy (**a spawned enemy kills the player when Distance2 < 0.8**, the rule the events use, e.g. 4896: nothing in `UpdateEnemies` kills and the events are steps 5.3 and 5.4; debug only, `Run::Impl::DebugTouchKills`), *Kill the player* sets
`KillTimer = max(1, KillTimer)`, the fall death's line. The HUD debug lines overlay shows `ENEMIES n/16`, `killtimer`, `restarts`,
the preset, and for the first six enemies the handle, position, distance, speed, animation time, turning and whether it sees the player
(`*` = `CurrEnemy`); `DEAD` while the death screen is up. The table of the menu is in `debug/render_test.h`.

## The small floor events (M5 step 5.3, D-144 accepted)

Nothing here has been built or run: every changed `.cpp` is syntax-checked with the host clang against the Vita headers, the vitaGL sources and
the SoLoud stubs, and the logic is proven on the host against the ORIGINAL text of `UpdateFloors` (below). Decisions and the choices the docs
did not settle: [D-144](DECISIONS.md).

**Files** (`src/game/events/` unless noted)

| File | Role |
|---|---|
| `act_<name>.{h,cpp}` (38 pairs) | One event: `Act<Name>AllT` (part A) and / or `Act<Name>PlayerT` (part B), function templates over the state `S` (`GameState`) and the host `H`, in the header; the `.cpp` holds `Act<Name>All` / `Act<Name>Player` of the dispatcher, each one line: `SmallEventsHost h(g); Act<Name>AllT(g.s, h, g.snd, env);`. Origins in the comments are game.bb line numbers ([SOURCE_MAP.md](SOURCE_MAP.md) lists them per event). |
| `event_common.h` | `KillPlayer` (`KillTimer = max(KillTimer,1)`), `Distance2` / `DistanceTo`, `Obj` (an enemy variable's field: nullptr for Null, see below), `FreeEnemy` (`FreeEntity E\collider : FreeEntity E\obj : Delete E` in the site's own order), `AmbientBrightness`, `AmbientDim`. |
| `small_events_host.{h,cpp}` | `SmallEventsHost`: `SceneHost` (5.2) plus `TurnEntity`, `EntityFX`, `ChannelPlaying`, `EmitSound` that returns the channel, `CreateEnemy`, `CreateObject`, the three loads (`LoadSpider`, `LoadRadio`, `LoadBrickwallScaled`), the textures of the original's Globals, `Brightness`, `NullObject`. The only file of the events that reads `render::` types is the `.cpp` (through `GameResources`). |
| `event_debug.{h,cpp}` | The debug tool: the table of the 38 events (act, the timer CreateMap gives, the room it gives the floor above) and `ForceEventOnPlan`. Plain C++, host-tested. |
| `resources.{h,cpp}` (5.1's, additive) | `spiderMesh`, `radioMesh` + `radioGeometry`, `brickwallWait` (the `LoadTexture("GFX\brickwall.jpg") : ScaleTexture brick,2.5,2` of `ACT_WAIT`, made once at load). |

A template instead of `GameContext &g` in the handler because the same source has to run in the game and in the proof (as `enemy_loop.h` and
`player_loop.h` do); `S` and `H` are template parameters so that the headers, which `state.h` includes through `event_state.h`, need nothing from
`state.h`. No handler touches a file outside its own pair except through the host.

**Reading an event.** `FloorEnv` carries the locals of 2891-2903 / 4386-4394 (`StartX`, `EndX` floats, D-182). `Floor(i/2.0)=Ceil(i/2.0)` is
`env.even`. A handler reads `s.FloorTimer(i)`, `s.CurrEnemy`, `h.CreateEnemy(...)`, `h.PlaySound(snd.HorrorSFX[h.Rand(0, 2)])`; every `Rand` /
`Rnd` is drawn where the original draws it (the `And` / `Or` that hold a `Rand` evaluate both sides; the three-draw `TranslateEntity` and
`TurnEntity` sites draw y, z, x / yaw, roll, pitch, PORTING_GUIDE 2b). `r = FloorTimer/10.0` (LOCK 4848) is an Int, so the quotient is rounded to nearest
even. Float math is 32-bit and in the original's operand order (`-ffp-contract=off`).

**A deleted or Null enemy.** The events keep enemies in the global object variables (`CurrEnemy`, `EnemyRedmist`, `EnemyClothwander`, ...), and
several events write `CurrEnemy` at once, so a handler can read a field of a variable that another event deleted: the original stops there
("Object does not exist"). `Obj(s, h, handle, line)` answers nullptr, calls `h.NullObject(line)` (one `GAME: event touched a deleted enemy at
game.bb:<line>` line to `boot.log` per source line) and the handler skips that statement; the tick goes on. The proof stops both sides at the
same statement instead (below).

**Proof on the host** (`python3 -m unittest tests.test_events_53`, about 2 minutes): `tests/events_harness_53.py` compiles the real templates with a
recording host (`CreateEnemy` is the template of `enemy_loop.h` over the same host; the dispatcher of the harness is generated from
`update_floors.cpp`, so it is the real order of the cases and the two parts); `tests/events_twin_53.py` interprets the original text of
`UpdateFloors` (2885-5339, the Cases of step 5.4 emptied), `CreateEnemy`, `CreateObject`, `Distance2`, `min`, `max` with `tests/bb_interp.py`. The traces
(every command that changes something with float arguments as bit patterns, every `Rand` / `Rnd`, the sound commands with channel numbers, one `FT` line per
tick, a `STATE` line every 25 ticks with the Globals, every enemy's fields, the objects, a digest of all floors and the RNG state) are compared line by line.
- 375 one-floor scenarios (273,200 ticks, 698,730 trace lines): every event, both parities of its floor (PROCEED: floor 1), five behaviours of the player (left alone,
  hunted: put on the enemies' places, walks downstairs, upstairs, wanders between floors), positions drawn from the points the original's own `Distance2` calls name
  (read from its text) and from the floor, a new salt per tick for `EntityVisible` / `EntityInView` / `ChannelPlaying`. Each event reaches the end of its sequence in
  some scenario (the timer back to 0) and, where its Case has a kill rule, the kill (`test_b_sequences_run_through` prints the table).
- 1,584 injected states: the timer constants of every Case (each, one below, one above) entered at once, with and without live enemies in the variables; 354 of them stop in
  the original's "Object does not exist", and the two sides stop on the same statement (the line is compared).
- 24 mixed maps with six events at once (14 of them end in "Object does not exist": the global `CurrEnemy` is overwritten by the next event).
- Mutation check (`Mutations53`): six one-line slips (a short-circuited `Rand(300)`, a constant, a dropped `Rand`, mixed `TranslateEntity` arguments, a kill distance, a `Rand` range)
  each fail the comparison.
- The debug table is checked against `CreateMap` for 240 generated maps (rooms, timers) and `ForceEventOnPlan` against the plan.
**Not provable on the host:** collisions, picks, `EntityVisible`, `EntityInView`, `ChannelPlaying`, the animation sampling, the audio and what the host does with the three loads
(`small_events_host.cpp`, `resources.cpp`) and the objects: inputs or one trace line each. The enemies' movement (`UpdateEnemies`, 5.2) is not run between the ticks: the script puts enemies
and the player where the Case under test needs them.

**Debug tools** (debug menu, *Events* page): *Small event* chooses one of the 38 events (the HUD line `EVENT to force:` shows it), *Force that event* forces it on the
floor below the player and goes there: `FloorActions` / `FloorTimer` of floor PlayerFloor + 2 as CreateMap writes them, the room of floor PlayerFloor + 1 as `CreateMap` picks it for that event
(the floors are rebuilt when the room changes: a second or so), the other event of that landing floor cleared, then `TeleportToFloor(PlayerFloor + 1)`, one flight above the event. PROCEED lives
on floor 1 only (it forces floor 1). `TRICK3` and `HALLWAYTRAP` belong to the second area (start that section from the *Run* page). The event goes on PlayerFloor + 2, or + 3 when CreateMap gives the event only even (SPIDER, UNKNOWN, BROKENROOM, GORIGHT, BLUR, HALLWAYTRAP) or odd (TRICK3) floors; a first-area event is refused in the second area and the other way round.

## Set pieces, endings and intro (M5 step 5.4, D-145 accepted)

Nothing here has been built or run: every changed `.cpp` is syntax-checked with the host clang against the Vita headers, the vitaGL sources and the SoLoud stubs, and
the logic is proven on the host against the original's text (below). Decisions and the choices the docs did not settle: [D-145](DECISIONS.md).

**Files** (`src/game/` unless noted)

| File | Role |
|---|---|
| `events/event_common.h` | The ONE header of both steps (combined build, PR 45): 5.3's part in `game` (see the table above) and 5.4's in `game::set_pieces`: `Ctx<H>` (= `CtxT<H, GameState>`: the state, the host, the sounds, the textures, `BRIGHTNESS`; generic over the state so that the header stays free of `state.h`), `Distance2` of the original, `KillTimer = max(...)`, the list of host commands. Null enemies: one policy (D-144 item 1, D-145 item 10). |
| `events/elevator_loop.h`, `events/room_events_loop.h`, `events/ending_loop.h` | The handlers as templates (every statement with its `game.bb` line): `ElevatorStartAll`, `ElevatorPlayer`, `Act173_2All/Player`, `BigStairsRoomAll`, `TransitionAll`, `IllusionsAll`, `Illusions2All`, `EndingAll` (+ `EndingTail`, `EndingWhiteoutPass`), `Ending2All` (+ `Ending2Fade`, `Ending2CreditsPass`). |
| `events/event_host.{h,cpp}` | `EventHost`: `SceneHost` + the commands of the events (textures, objects, enemies, 2D frame building, progress); `EventRun` bundles it for the wrappers. |
| `events/act_<name>.{h,cpp}` | The dispatcher's entry (a wrapper) and the event's state (`ActEndingState`, `ActEnding2State` hold the loops' flags). |
| `events/sequence_types.h`, `sequence_clock.h`, `screen_state.h` | `PassTiming` / `FramePublisher`, the clock of a loop (1/3 ms units), what a loop's last `Flip` shows. |
| `intro_loop.h`, `intro_host.h` | The done screen and the intro as a state machine; its host. |
| `progress.{h,cpp}` | The `PutINIValue` hook: in memory, logged `GAME: progress`. |
| `debug_events.{h,cpp}` | The debug presets and milestones (force an event with its room, jump to an ending, go on). |
| `run.cpp`, `run_overlay.cpp`, `run_hud.h`, `update_floors.cpp`, `floor_stack.*`, `resources.*`, `state.h` | Small hooks: see "Sequences" and D-145. |

**Sequences** (plan section 5, "Blocking sequences"). The original blocks inside one iteration in three places that belong to this step: the intro (game.bb:742-801, before the first iteration), the white-out of the
first ending (4012-4017, inside `UpdateFloors` part A) and the credits (4294-4357, inside part A). Each is a state of the run, not a freeze:
* `Run::Impl::Tick` checks, first, whether the intro runs (`IntroTick`: `IntroStep` runs up to the next `Delay` of the original, the clock lets that time pass, the screen is `ScreenState`), then whether a loop of
  `UpdateFloors` runs (`SequenceTick`: the clock runs the passes that are due: `EndingWhiteoutStep` / `Ending2CreditsStep`).
* A handler that reaches its loop sets its flag and returns; `UpdateFloors` returns (`SequencePending`) and `Tick` records the resume floor (`BeginSequence`); the original does nothing else while the loop runs, and neither does the port.
* When the last pass has run and its Delay has passed, `Tick` calls `UpdateFloors(g, resumeFloor)`: floors before it are skipped, its handler (with `resume` set) carries on with the statements after the loop (4018 and on / 4360), the later floors and
  part B run, and `AfterFloors` (glimpses, `Kill`, `UpdateWorld`, the blur, the camera) finishes the iteration. A new loop in the same pass would begin again.
* The clock (`sequence_clock.h`): a tick is 50 units, a `Delay n` 3n, a `Flip` 50. The first pass runs at once. Passes are the original's statements; only the waiting between them is the clock's.
* The white-out passes call `UpdateWorld` and the audio's `RenderWorld` but publish no frame (the original does not `Flip` there: the screen keeps the last frame); the credits' passes with `RenderWorld` publish it, and what their `Flip`s show
  (world, black, the logo, a text in a grey) is `RunHud::screen`, drawn over the world by `RunOverlay::DrawScreen` (a black rectangle, then the picture or text: the logo `gfx/scplogo.png.img`, the credits' HUD font, the done
  picture `gfx/scp.jpg.img` with `prompt.continue`, the intro pictures `gfx/intro1-5.jpg.img`, Russian from `ru.pak`).
* When the credits end (`QUIT = False`), `Run::QuitRequested` is set; the debug host starts a new run.
* The credits' music (D-159, D-178) is the menu's streamed track: `Run` counts the ticks of the sequence (`CreditsMusicTick`, `game/credits_music.h`),
  the app flow hands the engine the mode and the level (`Engine::SetMusicLevel`), and the menu takes the same voice over.

**Proof on the host** (`python3 -m unittest tests.test_events_54`; `tests/events_twin_54.py` is the twin): the real templates, the real `update_floors.cpp` and `floor_env.cpp` are compiled with a recording host; the twin interprets the original text of
`UpdateFloors` (all of it) and the functions it calls with `tests/bb_interp.py`. The scenarios read the twin's state to choose the stimulus (where a button is, which enemy exists) and the script they produce is replayed by the C++ side.
Compared line by line: every command with its float arguments as bit patterns, every `Rand` / `Rnd`, the sounds, the 2D commands, the `STATE` lines (the Globals the events write, the enemies' fields, the objects, a digest of FloorActions and FloorTimer).
Covered: every event of this step from its first FloorTimer to its last on both even and odd floors; the first ending through the five buttons (or from the jumps), the white-out (31 passes, the commands inline in the twin, as passes plus the resume in
C++) and the second area; the second ending through the buttons, the walk, the teleport to floor 200 and the credits to FloorTimer 9261 (3761 passes); the done screen and the intro with the key at several polls and with and without the intro.
The interpreter assigns the type of every variable of `UpdateFloors` from its first use, and a test asserts the locals it gave the function (an undeclared Global would silently be a local).
**Not provable on the host:** collisions, picks, visibility, the animation, the audio and the drawing (inputs here: a model world and hash oracles), the clock's relation to the display (tested for its arithmetic only), what `RunOverlay::DrawScreen`
draws, the build itself.

**Debug tools** (debug menu, *Events* page): *Set piece* chooses one of the 11 presets, *Force that set piece* forces it on the floor below the player (or its own floor: 50, 92, 126, 127, 163) with
its room, *Jump to ending 1 / 2* (floor 127 / 163), *Next milestone* of the running event (FloorTimer, e.g. 3799 and 5499), *Play the done screen and the intro*,
*Pictures in Russian* (the language of the pictures), *Skip the intro or ending that runs*.

**Console findings 2 (PR 45): what changed in the engine and the tools.** `FloorStack::Follow` (before every `UpdateWorld`, and the snapshot uses
the collider's floor): the floors of the window around where the collider IS collide, so a jump of the player (the end of the elevator ride,
`TeleportToFloor`) never lands on a hidden floor. `MeshCollider::Collide` rejects what the sweep cannot touch (the ray of the line against the box
grown by the radius) with identical results; `CollideReference` is the old traversal for the comparison test (D-139 note). The debug force of the
set pieces refuses where `CreateMap` cannot put an event (`game/event_floors.cpp`) and the milestones (*Next milestone*) run chains
(`game/debug_events.cpp`: the monsters, the escape, the teleport, the credits; the player cannot be killed during them).

## The debug menu (M6 step 6.3, D-153 accepted)

Every developer tool of M3 to M5 stays in the shipped game, hidden (D-146). **Hidden** means: no debug text is drawn, nothing extra is logged (the per-second `RENDER_TEST: stats` lines, the
`INPUT:` line and the per-second view lines are written only while debug mode is on; the boot and error lines, the `APP:` state lines and the one-off `GAME:` lines of a run are as before), no tool
can be reached, and the game logic is untouched. The state is not saved: every launch starts hidden.

**The two combinations** (`debug/debug_combo.h`, the only place that names them; chosen by the owner on 2026-12-05): **L + D-pad Down + Triangle + Square** held together turn debug mode on and open the
menu (with debug mode already on and the menu closed it opens it again); **Select + Start** held together turn debug mode off (only read while it is on; with it off Start is the pause and Select is not read at all).
While debug mode is on a Start press waits 4 ticks (67 ms) to see whether Select joins it, so the "off" combination never opens the pause screen, and a press of Triangle, Square or Down waits 8 ticks (133 ms) and is dropped when two of the four buttons of the enable hold are down, so the test scene's views do not act while the hold is put together (`AppFlow::Impl::TickDebug`). They share no button; the game's controls (D-105) never use Triangle and
Square together; the menus use the D-pad, the stick, Cross / Circle; the overlays named by the owner and found (PSVShell Select + L + Up / Down, L + R, Select + R, L + R + Start / Select, Start + Square) are avoided.

**Where it lives.** `debug/debug_state.h` (plain C++): `DebugState` (enabled, menu open, overlays) and `Tools`, the interface the menu's screens call; `RenderTest::Impl` implements `Tools` over the run and the test scene;
`app::Services::DebugApi()` hands both to the screens. `app/app_flow.cpp` (`TickDebug`, first in every tick): watches the combinations, owns a **second `ui::ScreenStack`** for the menu (so it opens over the run, where the main menu's stack is
empty, and over the main menu), and while the menu is open **does not tick the run** (`Tools::FreezeRun`: its voices pause, as in the test scene); the picture goes through the same triple buffer (`AppView::debugMenu`, the world dimmed behind it).
The screens (`app/screens/debug_*.cpp`) use literal English texts (the toolkit draws a text that is no key as it is); the only string-table keys are the answers `ui.debug.*` (D-186, English and Russian).

**Answers (D-186, A17).** No action is refused without a word: every debug command of `game::Run` returns a `game::DebugReply` (`game/debug_rules.{h,cpp}`, plain C++, `tests/test_debug_rules.py`: the refusals, which section would help, the floors each section builds). `debug_menu::Answer` (`debug_screen_util.h`) shows a one-button notice (`ui::ConfirmScreen` with an empty `no`), or asks and then calls `Tools::RestartThen(section, request)`, which starts the run there and carries the request out after its first tick.

**Over the pause screen (D-186, A16).** `AppFlow::Impl::OpenDebugMenu` freezes the run, then `Run::DebugHoldPause` leaves the run's pause without a tick and the app state goes Pause -> Run (the pause menu closes). `CloseDebugMenu` calls `Run::DebugReturnPause` before it lets the run go. A tool that moves the player or changes the world ends the held pause as a resume does (`game::HeldPause`, `Run::Impl::DropHeldPause`).

| Page | Entries (each calls `debug::Tools`) |
|---|---|
| **Overlays** | HUD lines (the run's seed / floor / position / enemies / event lines; in the test scene its text), frame and tick stats, pick and audio counters, input values, performance (CDRAM and RAM free, profile, MSAA, vsync; GPU time: not available), all off |
| **Player** | Noclip, a floor slider with *Go to that floor*, up / down 1 and 10 floors, kill the player |
| **Run** | start section (upper, lower, second), seed (random, 1, 2, 3, 12345, 87087, 20261203), restart now |
| **Enemies** | preset (10), spawn 2.5 ahead (or remove all), kill the player |
| **Events** | small event (38) and force, set piece (11) and force, ending 1 / 2, next milestone, done screen and intro, pictures in Russian, skip the sequence that runs |
| **Test views** | the render TEST scene on / off; view: free camera and fly-through, sign view, WALK, animation view, 2D page, sound page; the D-108 profile (the Mode setting of Settings, D-152; works anywhere) |
| root | Close the menu, Turn debug mode off |

A button that changes the world closes the menu (unless it was refused), so the run goes on and shows the result; the toggles, choices, sliders and the floor steps stay in it. Entries that need a running game (all the run tools) are grey with a hint
when there is none (the main menu, the test scene); the test views need the world on screen.

**Noclip** (`Run::DebugSetNoclip`, `Run::Impl::NoclipStep`; port only, no `game.bb` line): the player's collider is given type 0 (nothing sweeps it, nothing is blocked by it), the stick or the D-pad
(on or off, D-105) moves it along the look direction (pitch included) at 0.05 per tick, 0.25 with L held, gravity is off and `KillTimer` is held at 0 so nothing kills the flying player; the rest of the tick (enemies, floors,
events, glimpses) runs as it does. **Leaving puts the collider back where it stood when noclip began** (a place that was valid), facing the same way, at rest, through hit_map and back as `TeleportToFloor` does; it also
ends with a restart, the end of the run and *Turn debug mode off*.

**The animation view** (`debug/anim_view.cpp`, fixed by D-146 item 2): each of the eight models takes its nominal place in the start room of floor 0 (two columns of four, 3 x 3 units: the old grid put half of them into the corridor's
walls), is moved 0.4 clear of any wall by four sideways `LinePick`s from the height of its middle, and is stood on the floor surface by a `LinePick` straight down (the spawner's way): origin at `PickedY + 0.1`; the spider is picked too.
Each placement is one `ANIM_VIEW:` line of boot.log.

**The debug scenes are lazy (M7 step 7.1 commit A, D-153 item 11).** The game set builds none of them: after the first Play `boot.log` has no `RENDER_TEST: floors added`, `WALK: init`, `ANIM_VIEW: ready`, `SOUNDTEST: ready` or `OVERLAY: 2D test page ready` line
(it has `RENDER_TEST: game part ready; no debug scene is built ...`). Each is built the first time the debug menu opens it, and every one that is built is freed when debug mode is turned off (Select + Start, *Turn debug mode off*), one line each in `boot.log`:

| Scene | Built by the first | Line when built |
|---|---|---|
| test scene (scene, cube mesh, camera, 62 test floors, test row, vignette, signs) | *Render test scene* on | `DEBUG_SCENE: built the test scene (62 floors, N entities) in N ms` |
| WALK collision world | WALK view (or the animation view, which places its models with its picks) | `DEBUG_SCENE: built the WALK collision world ok in N ms` |
| animation view models | animation view | `DEBUG_SCENE: built the animation view ok in N ms` |
| sound page (listener, emitters) | sound page | `DEBUG_SCENE: built the sound page ok` |
| 2D test page (pictures, string tables) | 2D page | `DEBUG_SCENE: built the 2D test page ok` |
| all of the above | debug mode off | `DEBUG_SCENE: freed the debug scenes (debug mode off)` |

The simulation thread asks, the **render thread builds and frees** (vitaGL: the cube mesh and the page's pictures are GL objects): `Impl::RunJob` stores the request and waits (a sleep loop, 60 s limit) for `Frame()`, which takes the request first thing, acquires the newest snapshot and HUD, then
carries the job out (`RunPendingJob`). A free is preceded by `FreeDebugScenes` on the simulation thread: the test scene has been left (the run is the mode), the sound page's channels are stopped, an empty snapshot and the run's HUD are published; because the frame takes the request before it acquires them, no
snapshot or HUD that the frame holds points into the freed cube mesh or test entities. A built scene stays while debug mode is on (turning the test scene off and on again is instant); a freed scene is rebuilt on the next use (the test scene takes about a second; the line says how long). The one exception is a host whose run did
not start (`GAME: the run did not start`): its debug scenes are built at once on the render thread, because they are all there is to show.

## Save data (M6 step 6.2, D-149; plan section 19, D-114, D-148 item 1)

Settings and progress live in one payload, written through the system save data API (they show in Settings > Saved Data
Management and in the system's backups). `ux0:data/DAVG00087/` keeps logs only; the M1 `options.ini` is gone.

| Piece | File | Role |
|---|---|---|
| Layout, CRC, defaults, A/B rule, game API | `src/core/save_data.{h,cpp}` | Plain C++, host-tested (`tests/test_save_data.py` compiles the real file) |
| The system side | `src/platform/save_data.{h,cpp}`, `app_util.*` | `sceAppUtilInit` once, `sceAppUtilSaveDataSlotCreate` + `sceAppUtilSaveDataDataSave`, reads through `sceIo` on `savedata0:`, the writer thread |
| The notice | `src/platform/message_dialog.*`, `src/game/save_notice.*`, `boot_renderer::PresentDialogFrame` | One `sceMsgDialog` (OK button) in the system language when no slot is valid; drawn by `vglSwapBuffers(GL_TRUE)` |

**The file** (little-endian, 137 bytes, version 1; `save_a.bin` and `save_b.bin`). Every field has an explicit offset in
`save_data.cpp`; the C structs of plan section 19 are never copied (their `sizeof` differs: 44 vs 41 for the settings).

| Offset | Size | Field |
|---|---|---|
| 0 | 4 | magic `S087` |
| 4 / 6 | 2 / 2 | version (1) / header size (32) |
| 8 | 4 | payload size (105) |
| 12 | 4 | sequence (every write adds one; the higher is newer) |
| 16 | 4 | CRC-32 of the payload (zlib polynomial `0xEDB88320`) |
| 20 | 12 | reserved, zero |
| 32 | 1,1,1,1 | settings: language (0 auto, 1 en, 2 ru), powerMode (0 performance, 1 battery saver), invertLookY, skipIntro |
| 36 / 38 | 2 / 2 | brightness (int16, 10..150), gammaX100 (80..160) |
| 40 | 4 | lookSensitivity (float32, 0.1..10) |
| 44 | 1 | unused dead zone byte |
| 45 / 46 / 47 | 1 each | volMaster, volMusic, volEffects (0..100) |
| 48 / 49 / 50 | 1 each | unlockAllSections, controlHintsShown, calibrationDone (set by the first-launch gamma calibration screen, D-170; 0 in every save written before it, so existing players see the screen once; no version change) |
| 51 | 1 | classicBalance (Settings > Classic balance, D-195; 0 = rebalanced, so every save written before it gives the default; no version change) |
| 52..72 | 21 | reserved, zero |
| 73 | 1,1,1,1 | progress: reachedLowerSector, reachedSecondArea, lastSection (0 upper, 1 lower, 2 second), introSeen |
| 77 | 4 | endingsSeen (bit 0 ENDING, bit 1 ENDING_2) |
| 81 / 85 / 89 | 4 each | deaths, runsStarted, deepestFloor |
| 93..136 | 44 | reserved, zero |

**Defaults** (first launch, damaged save, and the value of a field whose range check fails): language auto, Performance,
no invert, no skip, brightness 80 and sensitivity 0.75 (the shipped `reference/original/scp087b-ee-v4.1/options.ini`
lines 6, 11; game.bb:46 clamps brightness 10..150, 949 sensitivity 0.1..10), gamma 1.00 (plan 15.3), volumes 100, every
flag and counter 0. A file that passes the CRC still goes through `Sanitize` (ranges, booleans).

**Load and write.** `SaveSlots::Load` reads both slots and takes the valid one (magic, version, sizes, CRC) with the
higher sequence (a tie: slot A). One valid slot is enough (the other is only logged). Both files missing = first launch:
defaults, silent. At least one file present and none valid = damaged: defaults and the notice. In both cases `Load()` asks for a write at once (`RequestWrite` + `Commit`): a first launch creates the files, a damaged load replaces them, so the notice appears once. `SaveSlots::Write`
encodes with `sequence + 1` into the slot that is NOT current; on success it becomes current; on failure nothing
changes, so the current slot stays whole and the next write tries the same slot again.

**The game's API** (`core::Save()`, one `SaveState`; after boot the simulation thread only, no locks): `Settings()`,
`Progress()`, `SetSettings(...)` (clamped), `MarkReachedLowerSector/SecondArea` (the second area sets both: D-186; `Sanitize` repairs an old save and `platform::SaveData::Load` writes it back once), `MarkEnding(bit)`, `MarkIntroSeen`,
`SetLastSection`, `CountRunStarted`, `CountDeath`, `NoteFloor`, `Dirty()`, `Commit()`. A setter marks the state dirty
only if the value changes. **Commit is the only thing that writes**, and it is called at moments, never per frame:
`game::PutProgress` (the original's `PutINIValue` lines 3647 and 4041), the start of a run, a death screen, the end of
the ENDING_2 credits, the end of the intro, a profile switch of the debug scene, quit. Step 6.5 commits when the
player leaves Settings. `Commit` copies the payload to `platform::SaveData::Submit`, which signals the writer thread.

**Threads.** `platform::SaveData::Load()` runs on the main thread before the clocks are set (the Mode setting chooses the
profile). The writer thread `save_writer` (user core 0, with the render thread, which waits for the GPU; core 1 is the
simulation, core 2 the audio) encodes, writes with `sceAppUtilSaveDataDataSave`, reads the file back and compares it,
and logs `SAVE: write slot=.. seq=.. ok=.. us=..` to `ux0:data/DAVG00087/save.log`. A commit that arrives during a write
is coalesced (only the newest payload is written next). `main` waits for the last write at quit (`Flush`). The duration of
one write is not measured yet (estimated tens of milliseconds, owner's log to confirm).

**Developer marker.** A file `ux0:data/DAVG00087/save_test.txt` containing `a`, `b` or `ab` makes the next launch overwrite
those slots with garbage (through the same API) before loading, then removes the file: the owner's way to test the
fallback to the other slot and the damaged-save notice.

## App flow and the menu toolkit (M6 step 6.1, D-150 accepted)

Built and compiled; **not run on the Vita yet**. The decision entry: [D-150](DECISIONS.md#d-150-the-app-flow-and-the-menu-toolkit-m6-step-61).

```
main.cpp  (pad, lifecycle, the two threads)
  -> app::AppFlow          src/app/app_flow.*   states, transitions, Play and Quit, one boot.log line per state change
       -> debug::RenderTest   the run (game::Run), the renderer, the debug views; draws the world
       -> engine/ui           pages, screens, the screen stack, touch; its picture is a ui::DrawList
```

### States and transitions

| State | What is on the display | Entered when | Left when |
|---|---|---|---|
| `boot` | the plain loading screen of M3 (main.cpp) | the process starts | `AppFlow::Init` succeeds |
| `main_menu` | the screen stack (root: the screen with the id `main_menu`) on black | boot finished; the run ended | Play was chosen |
| `loading` | `scp.jpg`, the label and the bar (`app/app_draw.cpp`) | Play | `Run::StartRun` returned (the map is made) |
| `intro` | the run's "SCP done" picture and the intro (`RunOverlay`) | the run is in `Phase::Intro` | the intro is over |
| `run` | the world and the run's HUD | the run is `Playing` (or `WhiteOut`, or the debug render test is up) | pause, death, credits, quit |
| `pause` | the original's frozen, blurred frame and "PAUSED" (`RunOverlay`) with the pause menu (step 6.5, D-152) over it | `Phase::Paused` | resumed, or the quit asks for the menu |
| `death` | the death screen (`RunOverlay`) | `Phase::Dead` | the restart (Start) -> `run`; the quit -> `main_menu` |
| `credits` | the credits of the second ending | `Phase::Credits` | they are over -> `main_menu` |

`AppFlow::Impl::Transition(to, reason)` is the **only** code that assigns the state. It writes `APP: state <from> -> <to> (<reason>)` to
`boot.log` for each change (through the host's log queue, like the run's lines; the lines of the menu stack come as `UI: push|pop <id>`).
The states from `intro` on are **read from the run** (`game::Run::CurrentPhase`, after every tick): the app watches the run and never drives
it, so the run's tick order, `Rand` order and timings are untouched (D-126). The ways out of the run are the original's three `QUIT = False`
exits (pause screen quit `game.bb:957-959`, death screen quit `5527`, end of the credits `4352`): the run sets `quitRequested`, the host
reports it (`RenderTest::TakeQuitToMenu`), the app calls `EndPlay` (`Run::EndRun`: the entities are freed and the five channels stopped, as a
new run does first; the run is idle until the next `StartRun`) and enters `main_menu`. **Suspend and resume** (PS button, sleep): the lifecycle
in `main.cpp` stops the ticks and restarts the tick clock, no state has a timer of its own (the menu's repeat and the loading steps count
ticks), and `AppFlow::OnResume` resets the touch state. The one stretch that does not poll the system is the map generation after Play.

### Threads and the frame

The toolkit and the state machine live on the **simulation thread** (core 1). Each loop pass `AppFlow::Publish` writes an `AppView` (state,
loading fraction, language, and in the menu the `ui::DrawList` of the screen stack) into a triple buffer; the **render thread** (core 0) takes
the newest one at the start of `RenderTest::Frame` through the layer hook (`debug::ScreenLayer`), **before** it reads the run's snapshot (the
simulation thread publishes in the opposite order). If the view says the display belongs to the app (`main_menu`, `loading`, `boot`) the host
calls `SceneRenderer::DrawOverlayFrame` (clear the display to black, the overlay hook, swap: no scene pass, no MSAA, the way the boot's loading
screen has always been presented) and the hook draws the menu with `ui::Renderer` (the menu font through the painter) or the loading screen; otherwise the world and the run's own 2D screens are drawn as before. The layer is drawn after `post_final`, so
display gamma does not touch it (D-137 item 4). Nothing allocates per frame: the draw list has room for 200 commands and 6 KiB of text and drops
(and counts) what does not fit.

### The toolkit (`src/engine/ui/`)

- **`Page`** (`page.h`): title, subtitle (wrapped), a list of items, a hint line, the button-prompt row. **Items:** `Label`, `Button`, `Toggle`,
  `Slider`, `Choice`. Texts are **string-table keys** (a text that is no key is drawn as it is: the developer pages use that). A toggle, slider
  or choice is built with a **getter and a setter** (or a pointer), never a stored value: the one copy of a setting stays where it lives, and
  the widget reads it again each tick. `enabledIf` is evaluated every tick: a disabled item is grey, **focusable but inert**, and shows its `hint`
  (the Multiplayer item; plan 15.3's disabled language row).
- **Input** (`input.h`): the app maps pad and touch into a `UiInput` once per tick (`AppFlow::BuildInput`): the four directions from the D-pad
  **or the left stick** (one direction at a time, past the movement keys' press threshold), `confirm` and `cancel` from the **system's enter
  button** (Cross/Circle, D-105; no screen knows which), `start`, and the touch. The `Repeater` turns held directions into steps: at once, then
  after 24 ticks every 6; opposite directions cancel. A press that changes the stack is not seen again by the new top screen.
- **Touch** (`platform/touch.*`, D-113, D-148 item 4): optional, menus only, read once per tick while a menu is up. A tap focuses an item and
  activates it when the finger comes up on the same item; a finger on a slider's track sets the value and follows the finger; a tap on a prompt does
  what its button does (a tap on Back goes back); the arrows at the right edge scroll a list that is longer than the screen. Every touch
  action has a button action. No touch in the run, none on the rear panel.
- **`Screen`, `ScreenStack`** (`screen.h`): a screen owns a `Page` and may override `OnPush` (build the page), `OnResume`, `Tick`, `Draw`,
  `OnCancel` (default: go back) and `Opaque` (false: the screen below is drawn too). Push, Pop, Replace and Clear are **requests applied after the
  running screen's tick**, so a callback may pop its own screen. `ui::PushConfirm(stack, ConfirmSpec)` opens the yes/no dialog (default
  focus No; cancel is No).
- **Fonts**: `FontSet` measures text with the baked fonts' glyph tables (CPU, immutable), so layout is exact on the simulation thread.

### How to add a screen (steps 6.3 to 6.6)

1. **Write the screen** in its own file, `src/app/screens/<name>_screen.cpp` (a header only if two files share a class):

   ```cpp
   #include "app/screen_registry.h"

   namespace {

   class MyScreen : public ui::Screen {
     public:
       explicit MyScreen(app::Services &services) : services_(services) {}
       void OnPush(ui::Context &ctx) override {
           stack_ = &ctx.stack;
           page_.SetTitle("ui.my.title");                                    // string-table keys
           page_.AddToggle("ui.my.flag", [this]() { return Flag(); }, [this](bool v) { SetFlag(v); });
           page_.AddSlider("ui.my.volume", 0, 100, 5, [this]() { return Volume(); }, [this](float v) { SetVolume(v); }, "%.0f%%");
           page_.AddButton("ui.my.open", [this]() { stack_->Push("another_screen"); });
           page_.AddButton("ui.back", [this]() { stack_->Pop(); });
           page_.UseDefaultPrompts(true);                                     // navigate, select, back
       }
     private:
       app::Services &services_;
       ui::ScreenStack *stack_ = nullptr;
   };

   std::unique_ptr<ui::Screen> Make(app::Services &services) { return std::make_unique<MyScreen>(services); }
   const app::ScreenRegistrar kRegister("my_screen", &Make);                  // the id

   } // namespace
   ```
2. **List the file** in `GAME_SOURCES` in `CMakeLists.txt` (the only shared file the wave's steps all touch).
3. **Add the texts** to `assets/strings/en.txt` and `ru.txt`, in both, at the end of the file under a comment with your step number; keys of menu
   pages start with `ui.`. `tools/check_strings.py` (run by the build and by `tools/ci/check.sh`) stops on a key missing in either language, on
   different placeholders, and on a character the menu font does not bake.
4. **Open it** from another screen with `stack_->Push("my_screen")`, or from the app with `Services` (add a method to `app/services.h` and
   implement it in `AppFlow::Impl` for anything only the app can do, such as starting a run).
5. **Replacing a placeholder**: delete its file and its line in `CMakeLists.txt` and register the same id (`main_menu`, `credits` and `manual` were replaced by step 6.4; `settings` is
   still the toolkit's test page until 6.5). The id `main_menu` is the root the app opens whenever it enters the menu. Two registrations of one id stop the app at boot (and
   `tests/test_ui_screens.py` at build time).
6. **Values** come from outside: take a getter and a setter (or a pointer) for each, never keep a copy. A language switch needs nothing: keys are looked up each frame.
7. **Draw over the world** (the pause menu of step 6.5): override `Opaque()` to return false; the host calls the layer's draw hook after the world's
   overlay in every frame. The state change that makes the layer hide the world is `AppView`/`ShowsWorld` (app/app_state.h): add the state there.
8. **Check**: `tools/ci/check.sh`, then the Vita: every item, with buttons and with a tap, in both languages.

### The main menu screens (step 6.4, D-151)

`src/app/screens/`: `main_menu_screen.cpp` (id `main_menu`: Play, Multiplayer disabled, Settings, Credits, Manual; no Quit), `section_select_screen.cpp` (id `section_select`, pushed by Play: three rows,
available from `core::Save().Progress()` or `Settings().unlockAllSections`; a row calls `Services::RequestPlay`), `credits_screen.cpp` (id `credits`: a custom `ui::Screen` over a title-and-prompts `Page` with no items, drawing wrapped text lines
itself and scrolling by line with the repeated D-pad / stick steps and a finger drag) and `manual_screen.cpp` (id `manual`: text only, no system call; none is documented). The files own nothing but their screens: no state in the app flow.

### The main menu background and music (M7, D-159 Proposed)

`AppDraw::InitMenuBackground` finds `gfx/menu_background.png.img` in the menu set (menu.pak, loaded at boot); `AppFlow::DrawLayer`
draws it over the whole screen, under the menu's DrawList, whenever the app is in `MainMenu` (so behind every screen of the main
menu's stack, never behind the pause menu). Its brightness is `MenuFlicker::Sample(MonotonicMicros())` (`src/app/menu_flicker.h`,
plain C++, time-based, never below 0.70), applied as the 2D program's tint; the text is drawn afterwards and does not flicker.

The music: `main.cpp` calls `Engine::LoadMenuMusic` once after the audio engine starts (menu.pak's raw entry
`music/menu_endless_staircase.ogg.stream`; `Mixer::MusicLoad` gives SoLoud's WavStream a `SoLoud::File` over its read-ahead
(D-187, above), so the track is streamed, never held in RAM, and the mixer thread never reads the card). Each tick `AppFlow`
sets `SetMusic(MusicWanted())` (Menu in the main menu, not leaving for Play; Credits during the ending-2 credits; Off otherwise); the
audio control thread's `MaintainMusic` plays the track pass by pass on two voices (the entry opened twice), starts the next pass
1.5 s before the end and crossfades (0.75 s in, 1.5 s out), fades in and out of silence over 1 s and applies the Music group volume. Play waits in the menu (no input, at most
1.25 s) until `MenuMusicSilent()`, then shows the loading screen.

### Save data and the app flow (step 6.2, D-149)

The app keeps no settings of its own: the language of the menus is `core::Save().Settings().language` (`Auto` follows the system language, `platform::SystemLanguageIsRussian`),
Play reads `skipIntro` from it, leaving a run for the menu and leaving the placeholder Settings page call `core::Save().Commit()` (the commit moments of `core/save_data.h`: written only if
something changed, off the simulation thread). The app flow does not move 6.2's boot (the load before the first clock change, the damaged-save notice, the `powerMode` commit, `Commit()` +
`Flush()` at quit): `AppFlow::Init` runs after them. A screen that edits a setting takes a getter and a setter on `core::Save()` (never a copy) and commits when it is left.

### Settings, the pause menu and the intro skip (M6 step 6.5, D-152 accepted)

Built and compiled; **not run on the Vita yet**. The decision entry: [D-152](DECISIONS.md#d-152-settings-the-pause-menu-and-the-intro-skip-m6-step-65).

```
settings_screen.cpp  --writes-->  core::Save().Settings()  <--reads every tick--  AppFlow::ApplySettings (simulation thread)
                                                                                   |- RenderTest::SetDisplayGamma  -> render thread -> post_final
                                                                                   |- audio::Engine::SetMasterVolume / SetGroupVolume(Music|Effects)
                                                                                   |- game::Run::SetPlayerSettings (Brightness, Sensitivity, Invert)
                                                                                   `- RenderTest::RequestProfile  -> main.cpp TakeClockRequest -> clocks, vsync, MSAA
pause_menu_screen.cpp -> Services::ResumeGame / QuitToMenu -> Run::RequestResume / RequestQuit -> read by the pause loop's next pass
AppFlow::OnResume -> Run::OpenPauseIfAllowed (the Esc rule of game.bb:963-984, no "Can't pause" text)
Run::Impl::IntroTick -> IntroSkip (game/intro_skip.h) -> Run::Impl::SkipIntro (intro.pc = 99)
```

| Piece | File | Role |
|---|---|---|
| Settings | `src/app/screens/settings_screen.cpp` | id `settings`: one page for the main menu and the pause menu; keeps no value; commits when left; over the world (`Services::InGame`) it dims a panel and shows Language disabled |
| Pause menu | `src/app/screens/pause_menu_screen.cpp` | id `pause_menu` (`app::kPauseMenuScreen`): the root of the stack in the `Pause` state, not opaque; Start / back resume |
| Controls | `src/app/screens/controls_screen.cpp` | id `controls`: the D-105 map, read only |
| Applying | `AppFlow::Impl::ApplySettings` (`src/app/app_flow.cpp`) | every tick; level-triggered for the Mode row |
| Volume groups | `src/engine/audio/sound_group.h`, `Engine::SetGroupVolume` | Music = pack entries under `sfx/music/` or `music/`; Effects = the rest; Master = SoLoud's global volume |
| Run | `Run::RequestResume`, `RequestQuit`, `OpenPauseIfAllowed`, `SetPauseTitleShown`, `SetPlayerSettings` (`src/game/run.h`) | the app's way into the run, between ticks |
| Intro skip | `src/game/intro_skip.h`, `Run::Impl::SkipIntro`, `RunOverlay::DrawIntroSkip` | hold 1 s or press three times; the prompt and bar are the run's 2D layer (HUD font, `intro.skip.1/2`) |

**Drawing the pause menu.** The host draws the frozen world and the run's overlay ("PAUSED" in Pretext, the grey ramp), then the app's layer hook draws the screen stack after `post_final`. The pause menu is not opaque, so it is drawn alone; Settings and Controls are opaque and are drawn instead of it (the world stays behind them; a dark panel keeps the rows readable and leaves the picture and its gamma visible around it). `Run::SetPauseTitleShown(false)` hides "PAUSED" while they are open.

**Mode.** `RenderTest::RequestProfile` returns true when the profile is in force and false while a switch is started or running; `ApplySettings` calls it every tick, so a request refused during a switch is repeated. The clocks, vsync interval and MSAA target follow the debug scene's existing path; `ClocksApplied` also gives the run its `UpdateWorld` rate (every Nth tick).

### Menu font and button symbols (D-148 items 2 and 3)

`gfx/menu.ttf.f30` and `gfx/menu.ttf.f24` of `menu.pak`: Liberation Mono (D-103), Latin, Cyrillic, a few typographic characters and ten generated symbols
(`tools/assets/fonts.py`, `MENU_ICON_CODES`; the table is in [ASSETS.md](ASSETS.md#fonts-m2-step-6) under "Menu font"). `ResourceSet::Load` opens
`menu.pak` as well as `game.pak` and the language pack. The string table's placeholders put the symbols into texts (`core/string_table.h`).

## Mapping from the original

See [SOURCE_MAP.md](SOURCE_MAP.md) for line-level detail.

| Original | Proposed home |
|---|---|
| `game.bb` 1–52, 359–393, INI functions | `platform/` init, `core/config` |
| Launcher `game.bb:54–358` | `game/menu` (Vita-native, D-104) |
| Asset loading `game.bb:496–656`, `CreateMap` mesh loads | `game/resources` over `engine/` loaders |
| Main loop `game.bb:852–1865` | `main.cpp` simulation and `core/fixed_tick` scheduler. Future `game/` updates retain the original order. |
| `CreateMap`, `CreateFloor` | `game/generation` |
| `UpdateFloors` and `ACT_*` | `game/events/` |
| Movement, stamina, `MouseLook` | `game/player` |
| `UpdateEnemies`, `CreateEnemy` | `game/enemies` (`Animate2`: `game/animate2.h`, M4 step 4.2) |
| Glimpses | `game/glimpses` |
| `Kill`, `RestartGame` | `game/death` |
| `dreamfilter.bb`, vignette | `engine/fx` |
| `server.bb` networking | not ported (D-104) |

Keep the original update order inside a tick (input → pause → music → stamina → movement →
enemies → gravity/collision → ambient → events → glimpses → death → render → blur). Several
behaviours depend on it.

## PS Vita constraints to design for

- Display 960×544. CPU: quad-core ARM Cortex-A9 (default 333 MHz, up to 444 MHz with
  `scePowerSetArmClockFrequency`). GPU: PowerVR SGX543MP4+ driven through GXM.
  512 MB main RAM, 128 MB video RAM (CDRAM). Measure real limits on hardware; record in D-108.
- `app0:` (the installed package) is read-only. Settings and progress go through the system save data API (D-148);
  logs and developer files go to `ux0:data/DAVG00087/`.
- File systems are case-insensitive, but keep all runtime paths lowercase and space-free anyway.
- No system TTF rendering, no mouse/keyboard on a stock console.
- Shaders: precompiled binaries baked by `tools/shader_baker/` and loaded with
  `glProgramBinary`; no runtime compilation, so players need no `libshacccg.suprx` (D-101).
- Keep heavy work out of the frame: load and convert assets before gameplay; avoid per-frame
  allocation; stream long music.
- Rendering guidance for this scene: baked/vertex lighting, persistent vertex/index buffers,
  draw only rooms near the player (far plane is 10 units), cheap forward rendering. Avoid SSAO
  and other heavy post-processing.

## Testing strategy

| Level | What | Where |
|---|---|---|
| Tool tests | `tools/` (deployer, asset inventory, asset pipeline and its cache) | `python3 -m unittest discover -s tests` |
| Reader rules | `src/engine/assets/pack.cpp` has no host build (D-110): `tests/pack_reader_port.py` repeats its rules in Python and is run on the real packs and on damaged ones | same command |
| Build | `./build.sh` must succeed with zero warnings in project code | WSL + VitaSDK |
| Package | `unzip -l build/vita/game.vpk` lists the expected files | WSL |
| In-game checks | Debug overlays/logs comparing values with the original (e.g. generated `FloorActions`, RNG sequence for a fixed seed) | Vita3K |
| Emulator | Day-to-day behaviour | Vita3K (D-111) |
| Hardware | Performance, audio, controls; side by side with the original Windows build | Owner, console |

No PC build exists (D-110). Never report a hardware result that was not observed on a console,
and label Vita3K-only observations as such.
