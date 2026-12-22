# Blitz3D runtime audit — the port against the real Blitz3D source (2026-12-14)

A **report only**: what differs between the Blitz3D runtime and maths that SCP-087-B uses and what the port re-implements
(`src/core/`, `src/engine/scene`, `src/engine/collision`, `src/engine/anim`, `src/engine/audio`, the Blitz-equivalents called
from `src/game/`). It lists differences and facts. It makes no proposal and changes no code. Nothing was run on a PS Vita
or on the original Windows game; every "port" result below comes from the port's own C++ compiled on the host, or (for the
C library) from the Vita toolchain's own `libm.a` run in a CPU emulator; every "Blitz" result comes from the Blitz sources of `reference/` compiled on the host
(unmodified, or as the text of the routine where the file needs DirectX) or, where the source calls the C runtime, from a stated model of it.

Sources of truth read: `reference/blitz3d/` (`bbruntime/`, `blitz3d/`, `gxruntime/`, `compiler/`, `stdutil/`) and
`reference/original/scp087b-ee-v4.1/source/game.bb` (the solo path; the launcher, the multiplayer code, `Download`,
`bumpmapping.bb` and the dead functions of `docs/SOURCE_MAP.md` are not reached by the port).

## How to read this

**Severity for THIS game** (does any code path of the solo game reach the difference, and what could it change):

| Mark | Meaning |
|---|---|
| **A** | Reached by the running game; could change game logic or its timing. |
| **B** | Reached by the running game; changes only the last bit of a float (≤ 1 ulp). |
| **C** | Reached by the running game; presentation only (sound, text, UI). |
| **N** | Not reached: no path of the solo `game.bb` calls it (cited), or the port has no such function. |

**How verified**: *read* = both sources read, no run; *host test* = both sides compiled and run on the host and compared;
*both*; *Vita libm* = the VitaSDK `libm.a` that the game links, run in an emulated Cortex-A9 (appendix A); *unverified* =
a claim about something that is not in the repository (the MSVC C runtime, FMOD, the original executable) or was not run.

**Platform facts the comparisons rest on** (stated once):

* The Blitz3D runtime is built with Visual C++ 6.0 projects (`/MT`, `/O2`; `reference/blitz3d/**/*.dsp`, `README.TXT`) and sets
  the x87 control word to round-to-nearest, 24-bit precision, all exceptions masked when a program starts
  (`bbruntime_dll/bbruntime_dll.cpp:103`; the compiler does the same around constant folding, `compiler/exprnode.cpp:240-245`).
  With 24-bit precision every add, subtract, multiply, divide and square root is rounded to a float, which is what SSE or
  ARM VFP single-precision arithmetic does. The host comparisons below therefore use SSE floats (`-ffp-contract=off`).
  Nothing in `reference/` resets the control word afterwards (`grep _control87|_controlfp|_fpreset|FPU` finds only these
  four lines). *Unverified:* that DirectDraw/Direct3D 7 and FMOD left it so.
* `int(float)` in the runtime's C++ (e.g. `gxScene::setAmbient`) is a truncation (`_ftol`); no `/QIfist` anywhere. The compiler's
  float→int conversion of Blitz code is `fistp` with round-to-nearest (`codegen_x86.cpp:393-397`).
* The port is built for ARMv7-A, Cortex-A9, VFP/NEON hard float (`arm-vita-eabi-gcc -v`: `--with-arch=armv7-a
  --with-fpu=neon --with-float=hard --with-mode=thumb`) with newlib (`~/vitasdk/version_info.txt`: newlib `64aa7aa3…`).
  The game's maths functions are newlib's, not MSVC's.

## Summary of differences

| ID | Area | Function | Difference (one line) | Severity (this game) | Verified |
|---|---|---|---|---|---|
| BA-01 | Timing | `CreateTimer(60)` / `WaitTimer` | Blitz's timer period is `1000/60` = 16 ms (62.5 events/s), the port ticks at exactly 60 Hz; Blitz has no catch-up, the port runs up to 4 ticks at once | **A** (every per-tick quantity; `game.bb:844, 1271-1282`) | read |
| BA-02 | Collision | `Collision::triangleCollide` | Port tests `!(n·d < 0)` where Blitz tests `n·d >= 0` (a NaN plane normal of a zero-area triangle): on an SSE host Blitz then makes a NaN hit, the port skips the triangle | **A** (about 10 % of room triangles are zero-area, D-139; `UpdateWorld` 5 calls with the table of `game.bb:644-652`, `EntityVisible` 13 calls) | both (the one difference; control run) |
| BA-03 | Maths | `sinf`, `cosf` (`b3d_geom.h`: every rotation matrix and quaternion) | Vita newlib differs by 1 ulp from a correctly rounded float in 1.3 % of inputs; the original computes `(float)sin((double))` on x87 | **B** (`RotateEntity` 43 and `TurnEntity` 16 calls; `PointEntity` 1; enemy animation) | Vita libm; original not run |
| BA-04 | Maths | `atan2f` (`Vec3::yaw/pitch`, `matrixRoll`: `PointEntity`, `EntityPitch/Yaw/Roll`) | Vita newlib differs by 1 ulp from a correctly rounded float in 16.1-16.3 % of inputs | **B** (`EntityYaw` 13, `EntityRoll` 3, `PointEntity` 1) | Vita libm; original not run |
| BA-05 | Maths | `acosf` (`SlerpTo`, animation) | Vita newlib differs by 1 ulp in 7.8 % of inputs | **B** (enemy animation pose; rendering only) | Vita libm; original not run |
| BA-06 | Camera | `EntityInView` frustum | The logic frustum is fixed at the viewport 800 × 600 (D-117, OB-012); Blitz uses the size of the graphics mode the player picked | **A** if the player's mode was not 4:3 (`EntityInView` 22 calls); equal for the shipped `options.ini` | read + host test |
| BA-07 | Audio | `SoundVolume`, `ChannelVolume`, `ChannelPan` | FMOD takes integer volume and pan (`volume*255.0f` truncated); the port keeps floats | **C** (`ChannelVolume` 29, `SoundVolume` 2) | read; FMOD unverified |
| BA-08 | Audio | `EmitSound` / `ChannelPlaying` / listener | Emitter positions follow `RenderWorld`, FMOD attenuation, pan and doppler are modelled or left off (D-141); end of a sound is noticed up to 16 ms late | **C** (`EmitSound` 38, `ChannelPlaying` 14) | read; FMOD unverified |
| BA-09 | Maths | `Abs(float)` | Blitz `n>=0 ? n : -n` returns `-0.0` for `-0.0`; the port's `fabs` returns `+0.0` | **C** in effect none: every use squares or compares (`game.bb:1203-1205, 4750, 4793, 5342-5344`) | both |
| BA-10 | Text | `Str(float)` of the sensitivity | `"Sensitivity: " + Int(s*100)/100.0` prints `ftoa` text (`0.75`, `1.0`); the Settings row prints `%.2f` (`0.75`, `1.00`) | **C** (`game.bb:917, 919, 1384, 1386`) | read |
| BA-11 | Timing | `MilliSecs`, `Delay` | `MilliSecs` is `timeGetTime()` (ms since Windows start, wraps); `Delay` is `Sleep` in ≤ 100 ms slices; the port derives both from its own clocks and sequence constants (D-145 item 4) | **C** (`SeedRnd MilliSecs()` 402; `Delay` 16 calls in the intro/ending) | read |
| BA-12 | Strings | `StringToFloat` | `strtod` accepts `inf`, `nan`, hex floats; Blitz `atof` of the VC6 CRT does not (known, HANDOVER) | **N** (INI parsing 5564-5597 is replaced by the save data) | host test (model) + Vita libm |
| BA-13 | Strings | `StringToInt` | `strtol` clamps to ±2^31; the VC6 `atoi` wraps (known, HANDOVER) | **N** | host test (model) + Vita libm |
| BA-14 | Strings | `Left Right Mid Instr` with a bad argument | Blitz `throw bbEx(...)` (runtime error, program ends with a message); the port throws `std::out_of_range` (known, HANDOVER) | **N** | both |
| BA-15 | RNG | `Rand(from, to)` with `to - from + 1` ≥ 2^31 | Blitz int arithmetic wraps; the port widens to 64 bits: `Rand(-2147483648,-1)` is 1492926464 in Blitz, -1492926464 in the port | **N** (largest ranges in the game: `Rand(15600,30000)` 847, `Rand(26000,60000)` 1118) | host test |
| BA-16 | Colour | `AmbientLight` packing (`PackRgb`) | Out-of-range `float→int` saturates (INT_MAX) in the port, gives INT_MIN (`_ftol`) in Blitz | **N** (`AmbientLight Brightness+34` ≤ 289/255) | read |
| BA-17 | Entity | `EntityParent(e, p, global=0)` | Blitz calls `reset()` on the entity (clears collisions, velocity, old position); the port does not | **N** (the only `EntityParent`, `game.bb:2215`, is in the dead `GetMentalRoomMesh`) | read |
| BA-18 | Commands | not in the port | `TFormPoint/Vector/Normal`, `DeltaYaw/Pitch`, `AlignToVector`, `EntityDistance`, `VectorYaw/Pitch`, `CameraProject/Pick`, `EntityPick`, collision method 3 (box) and responses 0/1, `Animate/AddAnimSeq/ExtractAnimSeq`, `Replace LSet RSet String Chr Hex Bin Asc Len`, `Sgn`, `Tan ASin ACos ATan Exp Log Log10`, `^`, `Shl Shr Sar`, file, stream, bank, `Data/Read`, `Handle/Object/First/Last/Before/After/Insert` | **N** (none called by the solo path; `EntityDistance` only at `game.bb:2874` in dead `CheckHit`) | read + `grep` |
| BA-19 | Entity | invalid handles and debug checks | Blitz (debug builds only) raises runtime errors for bad entities, types > 999 and so on; the port ignores them and returns 0 | **N** | read |
| BA-20 | Limits | pools | Blitz has none; the port has 1024 entities, 64 textures, 16 animated entities (= 16 live enemies), 93 glimpses, 128 objects, 32 collision rules, 512 collision records per update | **N** in normal play (D-135, ARCHITECTURE "Enemies") | read |
| BA-21 | Integers | `/`, `Mod`, `+ - *` overflow | Blitz int overflow wraps and a zero divisor or `INT_MIN / -1` stops on a hardware exception; the C++ build has no `-fwrapv` and divides in libgcc | **N** (no zero divisor; counters far from 2^31) | read |

Documented deviations that touch a Blitz-equivalent and were **not** re-verified here beyond what each says: D-010 (60 Hz, BA-01),
D-117 (viewport, BA-06), D-139 item 6 (picks also test floors hidden by the floor window: the World test does not use that option),
D-139 item 11 and M5 step 5.4 (the port's own pruning of mesh queries: exercised by the World and MeshCollider tests above, bit-equal), D-140 item 7 (render cull box), D-141 (audio model, BA-07/08), D-145 item 4 (sequence clock), D-163 (an
`EntityVisible(enemy, camera)` farther than 40 units answers "not visible" at `game.bb:1975, 1981, 1985`).

Totals: **21 differences**: A = 3 (BA-01, BA-02, BA-06; BA-06 only for non-4:3 modes), B = 3, C = 5, N = 10.

## Checked and found IDENTICAL

Run: `python3 tests/blitz_audit/run_audit.py`, `python3 tests/blitz_audit/run_collision_audit.py`
(`--nan-skip` for the control run), `python3 tests/blitz_audit/check_vector_generator.py`; appendix A for the Vita libm.

| What | Result | How |
|---|---|---|
| `Rand`, `Rnd`, `SeedRnd`, `RndSeed` (algorithm, the 16-bit midpoint draw, reversed/equal bounds, seeds 0, -1, INT_MIN, 0x7fffffff, interleaved) | 1,800,000 draws, state and value bit-equal (`rnd`, `bbRnd`, `bbRand`, `bbSeedRnd` of `bbmath.cpp:28-47` on the host) | host test |
| Float→int, nearest-even, out-of-range → INT_MIN | 8,001,823 inputs equal to the **real x87 `fistp`** run on the host (random bit patterns, ties, `±2^31`, inf, NaN) | host test |
| `Left Right Mid Instr Trim Upper Lower` for legal arguments, bytes 0-255 | 400,000 random strings each, equal | host test (the C runtime's `toupper`, `tolower`, `isgraph` are models, *unverified* for bytes ≥ 0x80) |
| `FloatToString` against `ftoa` (`stdutil.cpp:187-247`) with a model of the legacy CRT `_ecvt/_gcvt` | 7,010,217 floats equal, including the thresholds `dec <= -3` and `dec > 8`, `e±XXX` exponents, `-0.0`, NaN, ±inf | host test (CRT is a model) |
| `tools/generate_blitz_vectors.py float_to_string` against the C++ `ftoa` model | 300,012 floats equal | host test |
| `min#`, `max#`, `even`, `Sqr` (`(float)sqrt(double)` against `sqrtf`) | 4,200,001 checks equal; Vita `sqrtf` equals the correctly rounded float on 300,000 inputs | host test, Vita libm |
| `floorf`, `ceilf` | 100,000 inputs each equal on the Vita libm | Vita libm |
| `core::blitz::Sin/Cos/Atan2` (the double route `(float)sin((double)(x*dtor))`; used for `ATan2` at `game.bb:3033, 3081, 3530, 3659`) | newlib's double `sin`, `cos`, `atan2`, rounded to float: 0 differences from the host's double functions in 200,000 inputs each | Vita libm |
| `rtod = 1/dtor` (`bbblitz3d.cpp:46`) and the literal `rtod` of `bbmath.cpp:12` | both are the float 0x42652ee1 | computed |
| `geom.h`: `Vector Line Plane Quat Matrix Box Transform`, `rotationQuat`, `matrixQuat`, `slerpTo` | the real `geom.h` (unmodified) and `core/b3d_geom.h` agree on every readout below | host test |
| Entity commands `PositionEntity TranslateEntity MoveEntity TurnEntity RotateEntity ScaleEntity PointEntity EntityParent(global/local)` and readouts `EntityX/Y/Z`, `EntityPitch/Yaw/Roll` (local and global), world transforms | the unmodified `entity.cpp`, `object.cpp`, `bbblitz3d.cpp` text against `scene::Scene`: 4,000 random trees × 40 commands: 1,429,600 position readouts, 1,429,600 angle readouts, 714,800 world transforms, all bit-equal | host test (libm is the host's on both sides) |
| `Collision::triangleCollide`, `sphereCollide` | the unmodified `collision.cpp` against `collision::Collision`: 400,000 random cases each, bit-equal (time, normal, result) | host test |
| `MeshCollider::collide` (tree build order, tie rule, box tests) | the unmodified `meshcollider.cpp` against `collision::MeshCollider` with its pruning: 180,000 sweeps over 120 meshes (random soups and rooms with steps), bit-equal incl. the triangle index | host test |
| `World::update`, `collide` (ellipsoid scaling, slide, slide-xz, `MAX_HITS`, "squished", panic), `CountCollisions`, `CollisionX/Y/Z/NX/NY/NZ/Time`, `CollisionEntity`, `LinePick`/`traceRay` (radius 0 and > 0), `EntityVisible`/`checkLOS` | the unmodified text of `world.cpp:13-302` and `466-` (to the render section) on the real `Entity`/`Object` against `collision::World` + `Scene`, with the game's 8 `Collisions` calls (`game.bb:644-652`), movers (player 0.2/0.72, enemies 0.2/0.5, types 6, 2, 3, 4), map objects turned 0°, 180° or at random and moved between ticks: 150 scenes × 50 ticks = 57,400 object-ticks of position, collision records (count, coords, normal, time, partner), 22,500 picks, 22,500 line-of-sight tests, all bit-equal when no triangle has zero area | host test |
| `EntityInView` (rest-pose box through `-camera * entity`, 8 corners, frustum `cull`), frustum construction `camera.cpp:58-67`, `frustum.cpp` | the real `frustum.cpp` and the formula of `bbEntityInView` against `World::EntityInView`: 724 cases equal | host test |
| `Animation::getPosition/getScale/getRotation` (`(int)time` upper bound, linear and slerp), `Animator::setAnimTime` (`fmod`, `+= seq_len` below 0), `AnimTime` | read side by side: same operations in the same order (the `acosf/sinf` calls differ, BA-05) | read |
| `CreateCube` vertex data (`meshutil.cpp:4-33`) vs `core/blitz_cube.h` | same normals, texture coordinates, corner order, triangle order | read |
| Collision table (`World::addCollision`: the first rule of a pair of types stays), `UpdateWorld` order, `endUpdate` velocity, `beginUpdate` clearing | same | read + the World test above |
| `Type` lists (`New` appends, `Each` skips deleted objects, a deleted object compares equal to `Null`, creating inside a loop is visited) | `basic.cpp:239-381` against `game/entities.h` `HandlePool`/`FixedList`: same | read |
| `And`/`Or`/`Xor`: bitwise, both sides evaluated; `Not` takes the rest of the expression; `For` bound re-evaluated at every check (`stmtnode.cpp:329-355`); `Select` no fall-through | read (`exprnode.cpp:336-369`, `stmtnode.cpp:329-355`); `grep` of `src/game`, `src/engine`, `src/core` for a `&&` or `\|\|` on a line with `Rand(` or `Rnd(`: no hit | read + grep |

## Per-finding detail

### BA-01 `CreateTimer(60)` period and catch-up — **A**, read

* Blitz: `gxruntime/gxtimer.cpp:6-10` `timeSetEvent( 1000/hertz,0,timerCallback,(DWORD)this,TIME_PERIODIC )`, an `int` division:
  `1000/60 = 16` ms. The callback does `++ticks_put; SetEvent` (`:17-21`); `wait()` blocks until the event, returns
  `ticks_put - ticks_get` and sets `ticks_get += n` (`:23-30`). `timeBeginPeriod(tc.wPeriodMin)` runs at start
  (`gxruntime.cpp:128-129`), so the 16 ms period is honoured at the finest resolution. `bbWaitTimer` returns `n`
  (`bbruntime.cpp:70-74`); the game ignores it (`game.bb:1271-1282`, `WaitTimer(FrameTimer)` as a statement). One loop
  iteration (`game.bb:852-1865`) is one simulation tick, with or without the timer having fired several times.
  `Flip` (default `vwait=1`) waits for the vertical blank (`gxruntime.cpp:288-314`) but runs only on iterations that render (`If DoRender Then … Flip`, `game.bb:1855-1864`;
  the frame limit of 45 or 30 skips renders, `game.bb:986-995`).
* Port: `core/fixed_tick.cpp:12-26`, exactly 60 ticks per second by phase accumulation; `kMaxCatchUp = 4`
  (`fixed_tick.h:16`): a late frame runs up to 4 ticks, the rest of the delay is dropped. D-010 states "60 loops/s
  (`CreateTimer(60)`)".
* Difference: a timer-bound original runs at 62.5 ticks/s (3750 per minute against the port's 3600); a display-bound original
  runs at the refresh rate of the player's mode (a 60 Hz mode: 3600). Which of the two limited the original is not known;
  nothing in `reference/` measures it. A late iteration of the original is lost time (it slows down); the port catches up.
* **Settled (owner, 2026-12-22): the port stays at 60 ticks/s** (D-010). No code change.
* Reached: every `FloorTimer`, `KillTimer`, `BlurTimer`, `StaminaTimer`, event timer and every per-tick constant
  (`game.bb:852-1865`).

### BA-02 `triangleCollide` and a NaN normal — **A**, both

* Blitz: `blitz3d/collision.cpp:281-307` (the code that runs; the older copy at `:110-` is inside a comment):
  `Plane p( v0,v1,v2 ); if( p.n.dot( line.d )>=0 ) return false;` (`:285`; the same test for boxes at `:331`). For two equal
  or collinear vertices `n = (v1-v0).cross(v2-v0).normalized()` is `0/0 = NaN` (`geom.h:102-104`, `:154-155`).
* Port: `engine/collision/collision.cpp:117-125`, `if (!(p.n.dot(line.d) < 0)) return false;`, a recorded
  `DEVIATION(D-139)`.
* Difference, measured: with the host's SSE compare, Blitz's `NaN >= 0` is false, so the triangle goes on and `Collision::update`
  accepts a hit with time NaN and normal NaN (`collision.cpp:198-209`); the port skips it. 61,700 object-ticks in scenes with
  15 % zero-area triangles: 9,640 positions, 8,345 collision records, 2,587 picks and 1,556 line-of-sight results differ
  (first: `LinePick … Blitz obj 1 t=nan, port none`). **Control:** `run_collision_audit.py --nan-skip` changes only that one comparison in
  the temporary *copy* of `collision.cpp` to the port's form: then all 61,700 object-ticks, all picks and all line-of-sight
  results are bit-equal. So this comparison is the only difference in the collision, pick and visibility code.
* What the original executable does with `NaN >= 0` was not run. The D-139 comment says the x87 build answers true there.
  *Unverified:* an unordered x87 compare sets C0, C2 and C3 together, so which way `>=` goes depends on which of those flags the compiler's generated `test ah,…` reads; the later
  `if( !a ) return false;` of `edgeTest` (`collision.cpp:250`) is a second place where an x87 build can end such a triangle.
* Reached: the rooms' triangles (D-139 counts 3020 zero-area of 30046); every sweep of `UpdateWorld` and every `EntityVisible` test them.
  (`LinePick`, `game.bb:5467`, sits in the multiplayer branch of `Kill`; the port uses it for the debug floor jumps and the respawn, `run.cpp:1340`.)

### BA-03 / BA-04 / BA-05 `sinf`, `cosf`, `atan2f`, `acosf` — **B**, Vita libm

* Blitz: `geom.h` calls `cosf`, `sinf` (`:451-459`, `:487-495`, `:274`), `atan2f` (`:109`, `:112`, `:473`) and `acosf`, `sinf` (`:226-229`). The C
  runtime of the original is not in `reference/`; the model used here is the correctly rounded float of the exact function, which is what an x87
  `fsin`, `fcos` or `fpatan` (accurate far beyond a float) followed by a store to a float gives. *Unverified:* the original's own routine was not run.
* Port: `core/b3d_geom.h:300-327` and `engine/anim/anim_instance.cpp:64-67` call the same names; on the Vita they are newlib's
  float functions (`lib_a-sinf.o`, `lib_a-cosf.o`, `wf_atan2.o`, acosf).
* Measured by running those functions of the toolchain's `libm.a` (newlib `64aa7aa3…`, GCC 15.2) in an emulated Cortex-A9 (appendix A)
  against the correctly rounded float of the exact function:

  | Function | Inputs | Different results | Worst |
  |---|---|---|---|
  | `sinf` | 300,000 in [-π, π]; 200,000 `degrees·dtor` | 1.316 %; 1.301 % | 1 ulp |
  | `cosf` | same | 1.288 %; 1.290 % | 1 ulp |
  | `acosf` | 300,000 in [-1, 1] | 7.775 % | 1 ulp |
  | `atan2f` | 300,000 in [-10,10]²; 300,000 in [-1,1]² | 16.275 %; 16.118 % (12.7 % on 300,000 log-uniform magnitudes 1e-6..1e6, an earlier run of the same method) | 1 ulp |

  Example: `sinf(2.881861448287964)` is 0.25682079792022705 on the Vita libm and 0.25682076811790466 correctly rounded (one float step).
  The `double` functions that `core::blitz::Sin/Cos/Atan2` use give no difference (identical list above).
* Reached: every `RotateEntity`, `TurnEntity`, `PointEntity` builds `rotationQuat` from `cosf/sinf` (`b3d_geom.h:321-330`, `rotationQuat` at `geom.cpp:8-10`); `Vec3::yaw/pitch`
  use `atan2f` (`:61-62`) and `matrixRoll` (`:317`) for `PointEntity` (`game.bb` 1 call), `EntityYaw` (13), `EntityRoll` (3); `SlerpTo` uses `acosf/sinf` for every
  enemy pose (`anim_instance.cpp:64-67`, rendering only: `EntityInView` uses the rest box).

### BA-06 Logic frustum and the player's mode — **A** only for non-4:3 modes, read + host test

* Blitz: `bbCreateCamera` takes the viewport of the current canvas (`bbblitz3d.cpp:859-865`); `Camera::getFrustum` makes
  `ar = vp_h/vp_w; w = nr*2/zoom; h = w*ar` (`camera.cpp:58-67`). The game's mode comes from `options.ini` (`width = 800`, `height = 600`
  as shipped) or the launcher's list.
* Port: `scene/camera.cpp:5-9` fixes the viewport at 800 × 600 for the height; since D-182 (OB-012) `EntityInView` uses
  that height widened to the screen's 960 × 544. Host test (`run_collision_audit.py`): 724 cases equal to the real `frustum.cpp`
  with that width.
* Difference: deliberate at the sides of the screen (D-182); vertically none for the shipped 800 × 600.
* Reached: `EntityInView` (22 calls).

### BA-07 / BA-08 Audio commands — **C**, read (FMOD is not in the repository)

* Blitz: `gxaudio.cpp:24-29` `FSOUND_SetVolume( channel,volume*255.0f )` and `FSOUND_SetPan( channel,(pan+1)*127.5f )`, both with `int`
  parameters (truncation); `gxsound.cpp:41-44` `def_vol = volume*255.0f` is an `int` (`FSOUND_Sample_GetDefaults(..., &def_vol, ...)`, `:8`). `gxaudio.cpp:200-207` `play3d` starts paused, sets the
  3D attributes, unpauses. An emitter follows its entity only when `RenderWorld` runs: `Object::beginRender` calls `updateSounds()`
  (`object.cpp:87-89, 155-162`). `Load3DSound` loads mono (`FSOUND_FORCEMONO`, `gxaudio.cpp:217`). Blitz never calls
  `FSOUND_Sample_SetMinMaxDistance`.
* Port: `engine/audio/model3d.h` (float gains, A1-A9 assumptions listed there), channel table with serial numbers
  (D-141 item 3: a finished sound is noticed within 16 ms, "Blitz asks FMOD at once"), doppler left off (A5), constant-power pan (A3).
* Differences: volume steps of 1/255 against exact floats; emitter positions updated every tick against only on rendered ticks
  (the frame limit of 45 or 30 skips renders, `game.bb:986-995`); attenuation and pan are the model's, not FMOD's (the repository
  does not hold FMOD; D-141 says what is documented and what is assumed).

### BA-09 `Abs(float)` — **C**, both

`basic.cpp:490-492` `n>=0 ? n : -n`; port `std::fabs` (`player_loop.h:315,319`, `enemy_loop.h:143`, `act_cell.h:42`, `blitz_math.h:31-33`).
`Abs(-0.0)`: Blitz `-0.0`, port `+0.0`. Every use squares the value or compares it (`game.bb:1203-1205, 4750, 4793, 5342-5344`).

### BA-10 `Str(float)` of the sensitivity — **C**, read

`game.bb:917, 919, 1384, 1386`: `"Sensitivity: " + Int(sensitivity*100)/100.0` → `ftoa` (`0.75`, `1.0`, `0.7`) and the value is
cut to two decimals first. The port's row is `"%.2f"` of the stored float (`app/screens/settings_screen.cpp:83-84`: `0.75`, `1.00`, `0.70`).
`core::blitz::FloatToString` has no caller in the game.

### BA-11 `MilliSecs`, `Delay` — **C**, read

`gxruntime.cpp:648-650` `timeGetTime()` (an `int` that wraps); `:526-535` `Delay` polls the message loop and `Sleep`s in slices of ≤ 100 ms
(granularity of the Windows timer). Port: `Run::MilliSecs` is `MonotonicMicros()/1000` cut to 32 bits (`run.cpp:1047`); the intro and ending
`Delay`s are constants of the sequence clock, "chosen, not measured" (D-145 item 4, `sequence_clock.h`). The value matters for
`SeedRnd MilliSecs()` (`game.bb:402`) only, where any seed is valid.

### BA-12 `StringToFloat` — **N**, host test + Vita libm

`StringToFloat` (`blitz_primitives.cpp:181-184`) is `strtod`; Blitz's `_bbStrToFloat` is `(float)atof(s)` (`basic.cpp:157-161`; `atof` of the C
runtime). Host examples (port / model of the VC6 `atof`): `"inf"` → inf / 0, `"-inf"` → -inf / 0, `"nan"` → NaN / 0, `"0x10"` → 16 / 0,
`"0x1p3"` → 8 / 0. newlib's `strtod` accepting these is the ISO C99 behaviour; it was **not executed** on the Vita libc (its `strtod`
reaches into newlib's reentrancy block, which the emulation did not provide). `"1d3"` (a `d` exponent) is not covered; *unverified*
whether the VC6 runtime reads it. Not reached: the INI reader (`game.bb:5564-5597`) is replaced by the save data.

### BA-13 `StringToInt` — **N**, host test + Vita libm

`blitz_primitives.cpp:175-179` is `strtol` clamped to `int32`; Blitz `_bbStrToInt` is `atoi(s)` (`basic.cpp:145-148`). On the Vita libc
(executed) `strtol` and `atoi` both clamp: `"2147483648"` → 2147483647, `"-2147483649"` → -2147483648, `"99999999999"` → 2147483647.
The model of the VC6 `atoi` (`(int)atol`, a 32-bit accumulator `10*total + digit` that wraps — *unverified*, the CRT source is not in
`reference/`) gives -2147483648, 2147483647, 1215752191. `tests/bb_interp.py` follows the wrapping model (`wrap32`). Not reached.

### BA-14 Argument errors — **N**, both

`bbstring.cpp:5-6` `CHKPOS(x)` (`x < 0`) and `CHKOFF(x)` (`x <= 0`) are unconditional and `RTEX` is `throw bbEx(msg)` (`bbsys.h:18`),
caught in `bbruntime_run` (`bbruntime.cpp:253-258`): the program stops and reports the text. The port throws `std::out_of_range`
(`blitz_primitives.cpp:17-28`) from `Left`, `Right`, `Mid`, `Instr`. The conditions are the same (host test: `Left(s,-1)`, `Right(s,-1)`,
`Mid(s,0)`, `Mid(s,-5,2)`, `Instr(s,t,0)` all raise on both sides); the reaction differs. `core::blitz` string functions have no caller in the game.

### BA-15 `Rand` with a range of 2^31 or more — **N**, host test

`bbmath.cpp:39-42` `int(rnd()*(to-from+1))+from` in `int`; the port computes the width in `int64` (`blitz_primitives.cpp:55-62`).
Host: `Rand(-2147483648,-1)` → Blitz 1492926464 (width wraps to -2^31), port -1492926464. 18 of 49 edge pairs differ. For every range below 2^31 the
streams are identical (1.8 million draws).

### BA-16 `PackRgb` saturation — **N**, read

`gxscene.cpp:307-310` `int(rgb[0]*255.0f)<<16 | …`: a float beyond ±2^31 gives 0x80000000 under `_ftol`. `brush.cpp:70-78 TruncToInt` returns INT_MAX
above 2^31 and INT_MIN below. The game's largest ambient value is `Brightness+34` ≤ 289 (`game.bb:486`).

### BA-17 `EntityParent` without `global` — **N**, read

`bbblitz3d.cpp:1393-1396`: `e->setParent( p ); e->getObject()->reset();`. Port `scene.cpp:304-324` (`Scene::EntityParent`): `SetParent(e, parent)` only. The global path (the
default) is identical. The only `EntityParent` in `game.bb` is line 2215, in `GetMentalRoomMesh` (dead, `docs/SOURCE_MAP.md`).

### BA-18 Not in the port — **N**, read + grep

Commands named in the table row. `game.bb` calls, from the inventory of its `rtSym` names: the transform, entity, collision, camera, sprite,
texture, mesh, sound, 2D, input and file commands listed in `bbblitz3d.cpp`, `bbaudio.cpp`, `bbgraphics.cpp`, `bbinput.cpp`, `bbmath.cpp` (`ATan2`, `Ceil`, `Floor`,
`Rand`, `Rnd`, `SeedRnd`, `Sqr` only), `bbstring.cpp` (`Chr` at `game.bb:2094`, the floor-sign text, which the port builds in `generation.cpp:93-97`; `Instr` at 2201 in dead code; `Left`, `Len`, `Lower`, `Mid`, `Right`, `Trim`,
`Upper` only in the INI reader 5564-5597 and the launcher/multiplayer code), `bbbank.cpp`/`bbfilesystem.cpp`/`bbstream.cpp`/`bbsockets.cpp` (INI `5564-5744`, multiplayer `1501-1502`, `Download` `5828-5942`,
banks `5880-5915`). Language features: no `Data`, `Read`, `Restore`, `Handle`, `Object.`, `First`, `Last`, `Before`, `After`, `Insert`, `Sgn`, `^`, `Shl`,
`Sar` in the solo path (`Shr` only in the dead `WordWrap`, `5617, 5628`); `Mod` only on ints (`987, 989, 1213, 1879, 2475, 2502, 4228, 4365, 4546, 4559, 4768, 4804`).

### BA-19 Debug-only checks — **N**, read

`bbblitz3d.cpp:60-141` `debugEntity`, `debugObject`, `debugParent`… raise `RTEX` only `if( debug )`; the port returns 0 or does nothing for an invalid
`EntityId` (`Scene::Get`, `scene.cpp:27-33`), for `EntityType` outside 0..999 (`EntityType` returns), for an entity that parents itself (`EntityParent` returns).

### BA-20 Pool sizes — **N**, read

`scene.h:39-45` 1024 entities (the game uses about 400 live), 64 textures; `entities.h:166-168` enemies 16 (the animator pool), glimpses 93, objects 128;
`world.h` 32 rules (the game registers 7-8), 512 collision records per update. A full pool returns "no entity" / null and the game logs it.

### BA-21 Integer arithmetic — **N**, read

Blitz int `+ - *` is x86 two's complement; `/` and `Mod` are `idiv` (a zero divisor or `INT_MIN / -1` raises a hardware exception).
`CMakeLists.txt` passes no `-fwrapv`; for the Vita's Cortex-A9 `arm-vita-eabi-gcc -O2` compiles `a/b` and `a%b` to calls of `__aeabi_idiv` and `__aeabi_idivmod` (checked). `core/blitz_math.h` `Even` and the
game's counters stay far from 2^31; no divisor in the solo path is zero.

## Fidelity of `tests/bb_interp.py` (the reference interpreter)

Read against the compiler sources. Same as Blitz: float→int `fistp` (`to_int`, ties to even, out of range INT_MIN), int `wrap32`, `/` truncating, `Mod` with the
dividend's sign, every float op rounded to float (`f32(a op b)` through a double is exact for `+ - * / sqrt`), `And/Or/Xor/Shl/Shr/Sar` bitwise and
unshortcut, `Not` over the rest of the expression, `For` bound re-evaluated at every check, `Select` first match, `Str(float)` as `ftoa`
(300,012 floats equal to the C++ model), `Str`/`Int` of strings with a wrapping `atoi`, the untyped variable and field rules (`varnode.cpp`),
`Chr` as `(char)n`. Not covered or not checked here:

* the x86 evaluation-order model (`eval_order="x86"`, a Python port of `codegen_x86/tile.cpp:92-135`) was not re-derived or compared with the
  compiler; this audit did not run the Blitz compiler;
* builtins are registered one by one: `Sqr`, `ATan2`, `Sin`, string functions and the like do not exist in the interpreter unless a test registers them;
* `_idiv(INT_MIN, -1)` returns `INT_MIN` where x86 `idiv` raises an exception; `_fmod` and `_fpow` use the host's libm through a double
  (`bbmath` of the original: the CRT's `fmod`, `pow`); the CRT's `atof` is a model (`string_to_float`: decimal digits, fraction, `e` exponent, no `inf`, `nan`, hex);
* constants fold in Python floats rounded to float after each step; the Blitz compiler folds in C++ float arithmetic of the compiler's own process (x87 with the
  default 53-bit control word, `+ - * /` rounded once more to float: the same result for these four operations).

## Unverified claims and what is not in the repository

1. The Visual C++ 6.0 C runtime (`atoi`, `atof`, `_ecvt`, `_gcvt`, `toupper`, `isgraph`, `sinf` family): modelled from its documented behaviour, nothing in
   `reference/` runs it. Specifically: whether `_gcvt` prints a one-digit mantissa as `1e+008` (the model, the port) or `1.e+008`; `_ecvt(0.0)` giving `dec = 0`;
   `isgraph`/`toupper` of bytes ≥ 0x80 (C locale assumed).
2. FMOD 3.75 (BA-07/08), DirectDraw/Direct3D 7 side effects on the FPU control word.
3. The compiled original: its tick rate on a given display (BA-01), its answer to `NaN >= 0` (BA-02), its evaluation order (the interpreter's model).
4. The Vita libc's `strtod`, `snprintf("%.16e")` (used by `FloatToString`), denormal handling: not executed; the emulation ran with FPSCR = 0 (round to nearest,
   no flush to zero) and does not reproduce the Vita kernel's default FPSCR.
5. Line citations: comments in `src/engine/collision/collision.cpp` cite `collision.cpp:146-156`, `:162-180`, `:187-232`, `:259-292`; the same functions are at
   `collision.cpp:198-209`, `:217-240`, `:242-279`, `:281-307` in the current `reference/` file (`world.cpp` citations match).

## Appendix A — running the Vita toolchain's libm (needs `pip install unicorn`; not part of the stdlib-only scripts)

Method: `libm_probe.c` below is compiled and linked with `arm-vita-eabi-gcc -O2 -ffp-contract=off -fno-tree-loop-distribute-patterns -c`, then
`-nostartfiles -static -Wl,-Ttext=0x10000 -Wl,--gc-sections -Wl,-e,_start … -Wl,--start-group -lm -lc -lgcc -Wl,--end-group` and
`arm-vita-eabi-objcopy -O binary`. `run_libm.py elf bin nm` loads the binary at 0x10000 in Unicorn's Cortex-A9 model (VFP enabled, FPSCR 0), writes inputs at
0x20000000, calls the probe function in Thumb state, reads results at 0x24000000. Output of the run in this report:

```
probe_sinf     n= 300000 mismatches=  3949 ( 1.316%) worst_ulp=1     probe_cosf   n= 300000 mismatches=  3864 ( 1.288%) worst_ulp=1
probe_sinf     n= 200000 mismatches=  2602 ( 1.301%) worst_ulp=1     probe_cosf   n= 200000 mismatches=  2579 ( 1.290%) worst_ulp=1
probe_acosf    n= 300000 mismatches= 23326 ( 7.775%) worst_ulp=1     probe_sqrtf  n= 300000 mismatches=     0
probe_floorf   n= 100000 mismatches=     0                         probe_ceilf  n= 100000 mismatches=     0
atan2f [-10,10]^2 n=300000 mismatches=48826 (16.275%) worst_ulp=1   atan2f [-1,1]^2 n=300000 mismatches=48353 (16.118%) worst_ulp=1
probe_sin / probe_cos / probe_atan2: double route n=200000 float mismatches=0
probe_strtol, probe_atoi: "2147483648" -> 2147483647, "-2147483649" -> -2147483648, "4294967296" -> 2147483647, "99999999999" -> 2147483647, "0x10" -> 0
```

The two files below are exactly what was run (they are not under `tests/`: they need a third-party package and stand-ins for the Vita system calls
that newlib's lock and TLS code reaches; `strtod` and `snprintf("%.16e")` were not made to run, see "Unverified"). Compile: `arm-vita-eabi-gcc -O2 -ffp-contract=off -fno-tree-loop-distribute-patterns -c libm_probe.c`,
link and convert as above; run: `python3 run_libm.py libm_probe.elf libm_probe.bin arm-vita-eabi-nm`.

`libm_probe.c`:

```c
/* Calls the VitaSDK newlib libm (the same libm.a the game links) on inputs read from memory. */
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#define IN  ((volatile uint32_t *)0x20000000)
#define OUT ((volatile uint32_t *)0x24000000)
static float f(uint32_t w) { float x; memcpy(&x, &w, 4); return x; }
static uint32_t b(float x) { uint32_t w; memcpy(&w, &x, 4); return w; }
static double d(uint32_t lo, uint32_t hi) { uint64_t q = ((uint64_t)hi << 32) | lo; double x; memcpy(&x, &q, 8); return x; }
static void put(uint32_t i, double r) { uint64_t q; memcpy(&q, &r, 8); OUT[2*i] = (uint32_t)q; OUT[2*i+1] = (uint32_t)(q >> 32); }
#define F1(name, call) void name(void) { uint32_t n = IN[0]; for (uint32_t i = 0; i < n; ++i) OUT[i] = b(call(f(IN[1+i]))); }
F1(probe_sinf, sinf) F1(probe_cosf, cosf) F1(probe_acosf, acosf) F1(probe_sqrtf, sqrtf) F1(probe_floorf, floorf) F1(probe_ceilf, ceilf)
void probe_atan2f(void) { uint32_t n = IN[0]; for (uint32_t i = 0; i < n; ++i) OUT[i] = b(atan2f(f(IN[1+2*i]), f(IN[2+2*i]))); }
void probe_sin(void) { uint32_t n = IN[0]; for (uint32_t i = 0; i < n; ++i) put(i, sin(d(IN[1+2*i], IN[2+2*i]))); }
void probe_cos(void) { uint32_t n = IN[0]; for (uint32_t i = 0; i < n; ++i) put(i, cos(d(IN[1+2*i], IN[2+2*i]))); }
void probe_atan2(void) { uint32_t n = IN[0]; for (uint32_t i = 0; i < n; ++i) put(i, atan2(d(IN[1+4*i], IN[2+4*i]), d(IN[3+4*i], IN[4+4*i]))); }
void probe_strtol(void) { const char *s = (const char *)0x22000000; uint32_t n = IN[0]; for (uint32_t i = 0; i < n; ++i) { OUT[i] = (uint32_t)strtol(s, 0, 10); s += strlen(s) + 1; } }
void probe_atoi(void) { const char *s = (const char *)0x22000000; uint32_t n = IN[0]; for (uint32_t i = 0; i < n; ++i) { OUT[i] = (uint32_t)atoi(s); s += strlen(s) + 1; } }
void _start(void) {}
/* The Vita libc reaches for system calls; give it inert ones and a reentrancy block. */
#include <reent.h>
void _free_vita_newlib(void) {}
struct _reent *__getreent(void) { return _impure_ptr; }
static char arena[1 << 20]; static size_t used;
void *_sbrk(int inc) { if (used + inc > sizeof arena) return (void *)-1; void *p = arena + used; used += inc; return p; }
void *sceClibMemcpy(void *dst, const void *src, uint32_t n) { unsigned char *a = dst; const unsigned char *s = src; while (n--) *a++ = *s++; return dst; }
void *sceClibMemmove(void *dst, const void *src, uint32_t n) { unsigned char *a = dst; const unsigned char *s = src; if (a < s) while (n--) *a++ = *s++; else { a += n; s += n; while (n--) *--a = *--s; } return dst; }
void *sceClibMemset(void *dst, int c, uint32_t n) { unsigned char *a = dst; while (n--) *a++ = (unsigned char)c; return dst; }
int sceKernelLockLwMutex(void *m, int c, unsigned *t) { return 0; }
int sceKernelUnlockLwMutex(void *m, int c) { return 0; }
int sceKernelLockMutex(int m, int c, unsigned *t) { return 0; }
int sceKernelUnlockMutex(int m, int c) { return 0; }
int sceKernelGetThreadId(void) { return 1; }
int sceKernelGetProcessId(void) { return 1; }
void *sceKernelGetTLSAddr(int key) { static unsigned char tls[16384]; return tls; }
void *sceKernelGetThreadTLSAddr(int th, int key) { static unsigned char tls[16384]; return tls; }
```

`run_libm.py`:

```python
"""Runs probe functions of libm_probe.elf on an emulated Cortex-A9 (python -m pip install unicorn) and compares them with
the correctly rounded float of the exact function (Python's math module, a double: the original's x87 libm results are
float roundings of values that are accurate far beyond a float)."""
import math, random, struct, subprocess, sys
from unicorn import Uc, UC_ARCH_ARM, UC_MODE_THUMB
from unicorn.arm_const import *  # also UC_CPU_ARM_CORTEX_A9


ELF, BIN = sys.argv[1], sys.argv[2]
NM = sys.argv[3] if len(sys.argv) > 3 else "arm-vita-eabi-nm"
SYM = {l.split()[2]: int(l.split()[0], 16) for l in subprocess.run([NM, ELF], capture_output=True, text=True).stdout.splitlines()
       if len(l.split()) == 3 and l.split()[1] in "TtDdBb"}
f2b = lambda x: struct.unpack("<I", struct.pack("<f", x))[0]
b2f = lambda w: struct.unpack("<f", struct.pack("<I", w & 0xffffffff))[0]
f32 = lambda x: b2f(f2b(x))
d2b = lambda x: struct.unpack("<Q", struct.pack("<d", x))[0]
b2d = lambda q: struct.unpack("<d", struct.pack("<Q", q))[0]

mu = Uc(UC_ARCH_ARM, UC_MODE_THUMB)
mu.ctl_set_cpu_model(UC_CPU_ARM_CORTEX_A9)
mu.mem_map(0x10000, 4 << 20); mu.mem_write(0x10000, open(BIN, "rb").read())
mu.mem_map(0x600000, 0x100000); mu.mem_map(0x20000000, 0x6000000); mu.mem_map(0x30000000, 0x1000)
mu.reg_write(UC_ARM_REG_C1_C0_2, 0xF00000); mu.reg_write(UC_ARM_REG_FPEXC, 0x40000000); mu.reg_write(UC_ARM_REG_FPSCR, 0)

def call(name, words, out_words, strings=None):
    mu.mem_write(0x20000000, struct.pack("<%dI" % len(words), *words))
    if strings: mu.mem_write(0x22000000, b"".join(s + b"\0" for s in strings))
    mu.reg_write(UC_ARM_REG_SP, 0x6ff000); mu.reg_write(UC_ARM_REG_LR, 0x30000001)
    mu.emu_start(SYM[name] | 1, 0x30000000)
    return struct.unpack("<%dI" % out_words, bytes(mu.mem_read(0x24000000, 4 * out_words)))

def ulps(a, b):
    if a != a or b != b: return 0 if (a != a and b != b) else 99
    s = lambda w: w if w < 0x80000000 else -(w & 0x7fffffff)
    return abs(s(f2b(a)) - s(f2b(b)))

def unary(name, xs, ref):
    bad = worst = 0; first = None
    for i in range(0, len(xs), 100000):
        chunk = xs[i:i + 100000]
        for x, o in zip(chunk, call(name, [len(chunk)] + [f2b(x) for x in chunk], len(chunk))):
            d = ulps(b2f(o), ref(x))
            if d:
                bad += 1; worst = max(worst, d); first = first or (x, b2f(o), ref(x))
    print(f"{name:14s} n={len(xs):7d} mismatches={bad:6d} ({100.0 * bad / len(xs):6.3f}%) worst_ulp={worst} first={first}")

random.seed(12345)
U = lambda lo, hi, n: [f32(random.uniform(lo, hi)) for _ in range(n)]
dtor = f32(0.0174532925199432957692369076848861)
unary("probe_sinf", U(-math.pi, math.pi, 300000), lambda x: f32(math.sin(x)))
unary("probe_cosf", U(-math.pi, math.pi, 300000), lambda x: f32(math.cos(x)))
unary("probe_sinf", [f32(f32(random.uniform(-180, 180)) * dtor) for _ in range(200000)], lambda x: f32(math.sin(x)))
unary("probe_cosf", [f32(f32(random.uniform(-180, 180)) * dtor) for _ in range(200000)], lambda x: f32(math.cos(x)))
unary("probe_acosf", U(-1, 1, 300000), lambda x: f32(math.acos(x)))
unary("probe_sqrtf", U(0, 1000, 300000), lambda x: f32(math.sqrt(x)))
unary("probe_floorf", U(-1e6, 1e6, 100000), lambda x: f32(math.floor(x)))
unary("probe_ceilf", U(-1e6, 1e6, 100000), lambda x: f32(math.ceil(x)))
for label, lo, hi in (("atan2f [-10,10]^2", -10, 10), ("atan2f [-1,1]^2", -1, 1)):
    pairs = [(f32(random.uniform(lo, hi)), f32(random.uniform(lo, hi))) for _ in range(300000)]
    bad = worst = 0
    for i in range(0, len(pairs), 50000):
        chunk = pairs[i:i + 50000]
        words = [len(chunk)] + [f2b(v) for p in chunk for v in p]
        for (y, x), o in zip(chunk, call("probe_atan2f", words, len(chunk))):
            d = ulps(b2f(o), f32(math.atan2(y, x)))
            if d: bad += 1; worst = max(worst, d)
    print(f"{label:14s} n={len(pairs)} mismatches={bad} ({100.0 * bad / len(pairs):.3f}%) worst_ulp={worst}")
# the double route of core::blitz::Sin / Cos / Atan2: newlib's double functions, then rounded to float
def double_route(name, args, ref):
    bad = 0
    for i in range(0, len(args), 50000):
        chunk = args[i:i + 50000]
        words = [len(chunk)] + [w for a in chunk for q in (d2b(a[0]),) + ((d2b(a[1]),) if len(a) > 1 else ()) for w in (q & 0xffffffff, q >> 32)]
        out = call(name, words, 2 * len(chunk))
        for a, lo, hi in zip(chunk, out[0::2], out[1::2]):
            if f32(b2d((hi << 32) | lo)) != f32(ref(*a)): bad += 1
    print(f"{name:14s} double route n={len(args)} float mismatches={bad}")
degs = [f32(random.uniform(-720, 720)) for _ in range(200000)]
angles = [(f32(d * dtor),) for d in degs]
double_route("probe_sin", angles, math.sin); double_route("probe_cos", angles, math.cos)
double_route("probe_atan2", [(f32(random.uniform(-10, 10)), f32(random.uniform(-10, 10))) for _ in range(200000)], math.atan2)
strs = [b"2147483647", b"2147483648", b"-2147483648", b"-2147483649", b"4294967296", b"99999999999", b"0x10", b"12abc", b" 7", b"+5", b""]
for fn in ("probe_strtol", "probe_atoi"):
    print(fn, [(s.decode(), struct.unpack("<i", struct.pack("<I", o))[0]) for s, o in zip(strs, call(fn, [len(strs)], len(strs), strs))])
```
