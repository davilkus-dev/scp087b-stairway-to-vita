# Anisotropic filtering on the PS Vita: second look

Research of 2026-12-22, following D-172 (rejected 2026-12-14), D-173 and D-174; [OPEN_ITEMS.md](../OPEN_ITEMS.md) D5 and D8. The game is
unchanged. Newest on top: what is known now and what run 2 decides, then the result of run 1 on the Vita, then the text from before run 1.

## Second round (2026-12-22): one untested difference is left, and run 2 tests it

**In plain words**

- **It is not hopeless yet.** I read the graphics driver Apple shipped for the iPhone 5, whose chip is of the same generation as the Vita's.
  It switches anisotropic filtering on with exactly the three settings we drew in run 1. So the settings are right.
- **What Apple does differently:** a texture can be described to the chip in several ways ("types"). Apple never uses the type that vitaGL gives to
  all the game's textures (type 5). For the same texture data it uses **type 0**, which exists for sizes like 256, 512 and 1024. Run 1 tested
  type 5 only. It may be that the chip filters anisotropically for type 0 and ignores the setting for type 5. **That is a guess with a good reason,
  not a fact.**
- **If it is right, it costs little:** the same texture files, the same memory, only a different description of each texture. No new assets, no new shaders. And it would
  be 2x: Apple never asks this chip for more. The probe tries 4x to 16x too.
- **Your idea, PVRTC:** it is in the probe, with PVRTC-II, ETC1, DXT5 and uncompressed. Apple's driver treats PVRTC and DXT alike here, so I do not
  expect the format to matter. But if only PVRTC worked, we would see it. The game would then need all its world textures converted again, and
  PVRTC and DXT look different at the same size, so that would be a decision of its own.
- **The crash of run 1 was my mistake,** not the console's: the probe handed its shader to vitaGL as the wrong language. Fixed, with a test. The shader version
  (2 and 4 lookups, D-174) can now be measured.
- **If nothing works in run 2,** I know of no way left that a normal app can use. What remains then is one setting in the chip that only the
  system's driver can write (below). I did not build that; it would need a kernel plugin.

**What run 2 decides**

| The log says | It means | Next |
|---|---|---|
| A `TYPE 0` kind has `<<<<< WORKS`, DXT among them | Anisotropic filtering works on the Vita; run 1 failed because of type 5 | Propose a decision that replaces D-172: describe the 19 world and model textures as type 0 with this setting, choose the ratio by the measured times, look at the bias (D-173) again |
| Only PVRTC, ETC1 or uncompressed works | The block format matters | Weigh new texture files (size, look) against the gain |
| Only the sweep finds something | An unknown bit switches it on | A small follow-up run around that bit |
| No hardware line works, variants 13 to 15 are measured | **Not possible from a normal app,** as far as anything I found can tell | Decide D-174 by the measured price; the kernel question below is the owner's |
| `GPU data` in the read-back differs from `given` | Something changes the setting on the way to the chip | Look there first; the "nothing" of the other parts would then prove less |

How to run it: [tools/aniso_probe/README.md](../../tools/aniso_probe/README.md). It has run in the emulator only (below), not on a Vita.

**The evidence, claim by claim**

| # | Claim | Grade |
|---|---|---|
| 1 | Our setting (min 2, mag 2, ratio 1) is the one the SGX543 generation uses | **Shown in driver code** (Apple, SGX543MP3; [A6](#a6-apples-driver-for-the-sgx543mp3-ios-1034-iphone-5)) |
| 2 | That generation does 2x and no more | **Shown in driver code:** Apple writes ratio 1 for every request above 1 |
| 3 | The format decides (PVRTC yes, DXT no) | **Unlikely:** Apple's driver removes the setting for 32-bit float and depth formats only |
| 4 | The texture type decides (type 5 cannot) | **Open, the best lead.** Apple uses types 0, 2, 4 and 6 only, and no anisotropy for 6 |
| 5 | The sampling instruction needs a special form | **Disproven for that generation:** Apple keeps the setting for plain, biased and gradient lookups; it takes it away only for lookups that name their level |
| 6 | GXM changes the words after `sceGxmSetFragmentTexture` | **Disproven in code** ([A7](#a7-the-way-of-the-words-through-gxm)); run 2 also reads them back from the memory the GPU gets |
| 7 | An unknown bit switches it on | **Open;** the sweep tries it, only if everything else fails |
| 8 | A register of the driver differs | **Possible, weak:** three small differences to iOS, none with a public name that says "filter" ([A8](#a8-the-registers-the-kernel-driver-sets)) |
| 9 | Two or four lookups in the shader | **Works by construction, price open;** run 2 measures it. In run 1 the world shader took 75 ms and a plain lookup 20 ms for the same pixels, so the arithmetic costs the most and extra lookups may be cheaper than feared (an estimate) |

**The remaining step I did not build.** If run 2 finds nothing, the only thing left to try on the hardware is register `0xABC`: Sony's driver writes
`0x40` at start-up, Apple's `0x4c`. Nothing public says what it does; the block it is in is not the texture cache's, so its connection to filtering is a guess.
Trying it would take a small kernel plugin that writes the register while the probe runs.

- **What it would answer:** whether those two bits are the reason. Nothing else.
- **Risk:** a wrong value most likely hangs the graphics, and the console has to be switched off by holding the power button. The register is set again at every
  start, so I see no way for the write itself to do lasting harm; but a faulty plugin that loads at start-up can keep the console from starting normally.
  It would have to be loaded by hand, never at start-up.
- **Use for the game:** none by itself. Hard rule 9 forbids kernel plugins, and players would need one too. **My advice: do not do it.** The owner decides.

## Run 1 on the Vita (2026-12-22): the texture words alone do nothing for type 5 textures

The owner ran the probe on his console. **Setting the three fields in the texture words, through the normal drawing path, changes nothing. The question
stays OPEN (owner, 2026-12-22): the research goes on below that level until it is clear that no way works.** Nothing is built into the game
meanwhile (D-172, D-173 unchanged). Everything below this section was written before the run. Raw log:
[aniso_probe_run1.log](data/aniso_probe_run1.log).

| Variant | Finer level for stretched footprints | Taps | Time of 12 layers, ms (1:1 / 2:1 / 4:1 / 8:1) | Verdict |
|---|---|---|---|---|
| Trilinear, the reference | 0.00 | 1 | 75.06 / 75.02 / 75.03 / 75.02 | |
| Bias -0.5 (the game today) | 0.51, square ones 0.49 | 1 | 75.04 / 75.00 / 75.01 / 75.00 | ONLY A LOD BIAS |
| Min filter 3 alone | 0.00 | 1 | 75.05 / 75.02 / 75.01 / 75.04 | POINT SAMPLING |
| **Hardware 2x** | 0.00 | 1 | 75.06 / 75.26 / 75.02 / 75.02 | SAME AS TRILINEAR |
| **Hardware 4x** | 0.00 | 1 | 75.03 / 74.99 / 75.03 / 75.02 | SAME AS TRILINEAR |
| **Hardware 8x** | 0.00 | 1 | 75.27 / 75.02 / 75.04 / 75.02 | SAME AS TRILINEAR |
| **Hardware 16x** | 0.00 | 1 | 75.24 / 75.01 / 75.06 / 75.02 | SAME AS TRILINEAR |

- **Why this can be trusted:** the same run saw the bias (0.51 levels for -0.5, 1.02 for -1) and min filter 3 as point sampling, so the changed
  words did reach the chip and the measurement sees a difference when there is one. The full settings gave the reference's levels, filter
  shapes and times. A plain lookup (`ui_2d`) at 2x and 4x: the same.
- `sceGxmTextureValidate` refused every anisotropic word (`0x805b0003`), as before; they were drawn all the same.
- Clocks of the run: CPU 333, bus 222, GPU 111 MHz (the system's; the probe sets none).
- **Not measured:** the four shader variants (15 to 18). The app ended in the step `compile-gradient`, at the first of them. Cause, found in
  round 2: the probe created the shaders as `GL_VERTEX_SHADER` / `GL_FRAGMENT_SHADER`, which this vitaGL reads as GLSL; for Cg it wants
  `GL_CG_VERTEX_SHADER_EXT` / `GL_CG_FRAGMENT_SHADER_EXT`, as Shader Baker does. The program stayed empty and GXM was asked for a parameter of
  nothing. So the corridor view never appeared and nothing was judged by eye. The cost of
  D-174 (several taps in the shader) stays an estimate.
- All textures of run 1 were DXT1 and, through vitaGL, of type 5. No other type was drawn.
- The probe of this run is in the history, [commit `888ab79`](https://github.com/davilkus-dev/scp087b-stairway-to-vita/tree/888ab791b1a11c3d6d3388f7530fcddeb5e42e18/tools/aniso_probe).

## In plain words (before the run)

**Is it possible? Probably yes, and we have never really tried it.** The Vita's graphics chip needs three settings at the same time:
"anisotropic" for shrinking, "anisotropic" for enlarging, and a strength (2x, 4x, 8x, 16x). Our tests in December drew pictures with only
the first of the three. Without a strength that setting means "ordinary filtering", which is exactly what you saw ("mode 2 looks the same
as none"). The full combination was only shown to a checking function of Sony's, which said no. That function has a fixed list of
forbidden switches; it never asks the chip, and the drawing function does not call it.

**How sure?** The settings are certain for a close relative of the chip: an Intel driver for the older SGX535 writes them, and an open-source
driver author measured in September 2026 that they work there. The Vita's own generation (SGX543) is certain to filter anisotropically in
the iPad 2, where Apple offers it, and the Vita's texture settings have the same layout as the iPad mini's. **Not proven: that the same
three switches do it on the Vita.** I consider it likely, not certain. Two reasons for doubt: Sony removed its own functions for it after
system software 2.06, and iPads with this chip stop at 2x, so 4x and more may do nothing.

**What would you see?** Floors, stairs and walls that stay sharp further into the distance when you look along them, without the shimmer a
stronger sharpness bias gives. At 2x the gain is visible but modest: about what the -0.5 bias (D-173) gives, but clean.

**What would you pay?** Unknown until measured. On the SGX535 the frame rate fell by under 1 % at 4x (7.53 to 7.47 frames per second in one
game, which may have been limited by something else). The probe measures it on your console.

**What now?** (Done: run 1, above.) One run of the probe, one or two minutes by my estimate plus your look at the corridor, and one log file back. If it says `REAL ANISOTROPIC`, a
small follow-up step can switch it on for the 19 world and model textures; no shader has to be baked again. If it says anything else, the
question is closed with a proof, and the shader version (D-174) is what remains; the same run measures its cost.

## What D-172 missed

| D-172 | What was found now |
|---|---|
| Min filter 2, drawn on the Vita: same as none (item 5) | Expected: 2 selects the anisotropic path, the ratio field was 0 ("none") |
| Min filter 3: pixelated | Expected: 3 is the point-sampled form |
| Min 2 and bit 14 together: refused by `sceGxmTextureValidate` (item 3) | Never drawn. The mag filter was left at 1; both drivers below write 2 |
| "VitaSDK's names are the right ones" (item 2) | Doubtful: PSP2SDK's `ANISO_LINEAR`, `ANISO_POINT` and `ANISO_ENABLED = 0x4000` fit all the evidence below; `0x4000` is ratio code 1, 2x |
| `sceGxmTextureGetAnisoMode`: no NID (item 4) | `0xDE9D5911`, exported like the setter by 1.000.071 to 2.060.011 only |
| galaxy-vita proves mode 3 (items 5, 6) | Its current code asks for `4`, which its own start-up code cuts to 3: point sampling again. The "+8-16 % edge energy" it measured is what blockiness looks like to that measure |

## The setting

Control word 0 of the texture (`SceGxmTexture`; the bits VitaSDK calls `unk1` are the ratio):

| Bits | Field | Trilinear | Anisotropic |
|---|---|---|---|
| 9 | mip filter | 1 | 1 |
| 10-11 | min filter | 1 | **2** |
| 12-13 | mag filter | 1 | **2** |
| 14-16 | ratio | 0 | **1** = 2x, **2** = 4x, **3** = 8x, **4** = 16x |

## Hypotheses

Grades: *proven on hardware by someone* / *shown in documents or driver code* / *only in the emulator* / *disproven* / *open*.

| # | Claim | Grade |
|---|---|---|
| 1 | The SGX family's texture unit filters anisotropically with the setting above | **Proven on hardware by someone (SGX535)** |
| 2 | The SGX543 generation can do it | **Shown in documents** (Apple), at most 2x there |
| 3 | The Vita's texture words have the same layout | **Proven on hardware by someone** (SGX543, except the ratio field) |
| 4 | GXM blocks it in software only, by a check that drawing does not use | **Shown in code**, one part seen on the owner's Vita |
| 5 | The full setting gives anisotropic filtering **on the Vita** | **Disproven for the texture words alone** (owner's Vita, 2026-12-22, 2x to 16x) |
| 6 | One of the fields alone is enough | **Disproven** for the min filter (owner's Vita, D-172); ratio alone does nothing on SGX535 and changed nothing visible on SGX543 |
| 7 | A sampling instruction or shader option switches it on | **No sign of it**; second round: disproven for Apple's driver |
| 8 | It needs the kernel or registers | **No sign of it** then; second round: three small differences, see A8 |
| 9 | A few taps in the shader (D-174) | **Works by construction; compiling and cost open: the probe measures** |

**1. SGX535.** Intel's closed Linux driver for the GMA 500, shipped by Ubuntu in 2010 (`xpsb-glx 0.19-0ubuntu1ppa10.04`, `psb_dri.so`,
SHA-256 `74ca4299…0dd0d8`), was disassembled for this report: for an anisotropy above 1 the code at `0x2d4dc`-`0x2d544` clears bits 10-11, sets
bits 11 and 13 (min = 2, mag = 2), adds `0x4000`, `0x8000`, `0xc000` or `0x10000`, and jumps over the ordinary mag filter code. The
open-source driver [rxrbln/img-sgx](https://github.com/rxrbln/img-sgx) does the same and turned it on by default on 2026-09-26 (commit
`e114477`) after measuring it on a Sony VAIO P: "Anisotropic filtering is the unit's own answer and works on the part: each doubling of the
ratio picks one level finer on the plane". It also notes that the ratio without the filter value does nothing, and one flaw: the leftmost
pixel column of the viewport is darker. It did not measure how many taps the unit takes; the probe does.
Caution about this source: its author also used a leaked PowerVR driver for other parts. The bit layout used here does not depend on that; it
is in the Intel binary.

**2. SGX543.** Apple's
[hardware guide](https://developer.apple.com/library/archive/documentation/OpenGLES/Conceptual/OpenGLESHardwarePlatformGuide_iOS/OpenGLESPlatforms/OpenGLESPlatforms.html)
lists `EXT_texture_filter_anisotropic` for "all SGX Series 5 processors: 535, 543, and 554". The limit of 2x comes from logs already quoted in
D-172 item 8. Imagination's own extension list names the extension only for later chips; Apple wrote its own driver.

**3. The layout.** The open driver for the iPad mini's SGX543MP2 ([rzxvx/Project-Cascadia](https://github.com/rzxvx/Project-Cascadia),
`devices/a5/docs/research/p105-mesa.md`) found word by word that iOS uses "the same words as the PS Vita's". Flipping bits on the real chip,
its author saw for both filter fields: 0 point, "1 (or 2) bilinear", 3 point again. That matches the owner's A/B. They flipped bits 14-16
without the filters and saw nothing; the combination was not tried there either.

**4. GXM.** Read in `libgxm_es4.suprx` of the public system software 3.74 (from Sony's update server, unpacked by Vita3K; the owner's console
has 3.65, and D-172's return codes match). `sceGxmTextureValidate` ends with a fixed test: control word 0 must have no bit of `0x6001e807`.
That is bits 11 and 13 (filter values 2 and 3), 14 to 16 (the ratio), and a few unrelated ones. So it refuses every anisotropic field
separately, whatever the others say; D-172's refusals carry no information about the chip. `sceGxmSetFragmentTexture` does not call it: it
copies the four words and clears only bits 29 and 30. A search of the module for code that strips the ratio later found none (a search by
pattern, not a proof). vitaGL never calls the validator, and its draw path passes the words on unchanged. `sceGxmTextureSetAnisoMode` and
`GetAnisoMode` are not exported.

**7. Shader side.** The sampling instruction (community documentation of the instruction set, and Vita3K's decoder) has fields for dimension,
level mode (none, bias, replace, gradient), result format and gather. Nothing is left that looks like an anisotropy switch, which fits a setting
in the texture word. The probe checks the setting on three kinds of lookup: the game's `world_ffp`, a plain lookup, and one with
explicit gradients.

**9. Plan B, the shader.** Two or four lookups along the long axis with explicit gradients (`tools/aniso_probe/tap_shaders.h` in commit `888ab79`). Counted from
the source: 2 taps are 2 gradient lookups and roughly a dozen arithmetic steps instead of 1 lookup; 4 taps are 4 lookups and a few steps more. On a game that
is limited by the GPU (21 % headroom in Performance, D-108) that is likely too much for every surface: **an estimate**; the probe times both
beside the hardware ratios. These shaders have **never been compiled**: the compiler exists only on the console.

## What was run

- **Host test** (`tests/test_aniso_probe.py` in commit `888ab79`): the probe's measuring code against simulated texture units. It tells trilinear, point sampling, a
  bias, "finer level with one tap" and 2x to 16x anisotropy apart.
- **The probe in Vita3K** (built from source, commit `187b09e`, software Vulkan): all steps ran from start to exit. The read-back levels
  were right to 0.02 at whole steps and 0.04 off at 1.3:1 (0.34 for 0.38). The unmodified emulator gave `SAME AS TRILINEAR` for every ratio, `POINT SAMPLING` for D-172's mode 3 and `ONLY A LOD BIAS` for D-173's
  bias, as it should.
- **A positive control:** the emulator, changed in a scratch copy to act on the full setting, gave `REAL ANISOTROPIC` for hardware 2x to 16x and
  `SAME AS TRILINEAR` for the partial ones. So the probe can see the effect if it is there.
- **The way out of a crash:** with a leftover marker of an ended run, the probe skipped that step and finished the rest. Buttons, notes in the
  log and exit work. Two faults of the probe were found and fixed this way (point sampling missed at 1:1; a crash without the shader
  compiler).
- **Not run anywhere:** the four compiled shader variants (15 to 18).
- **Vita3K proves nothing about the console.** Its source says of these filter values "I don't know what to do with the MIPMAP version of
  SceGxmTextureFilter", and it ignores the ratio bits.
- **On a Vita:** see the result at the top. Not tested anywhere: uncompressed or linear textures (all textures of the game that matter are DXT), cube maps.

Sources left out on purpose: repositories that appear to carry leaked PowerVR driver code, a Vita port of such code, and a leaked game engine
turned up in code search results, with a few lines of each in the result list. They were not opened, and nothing here relies on them. No
emulator, firmware or disassembly file is in this repository.

The raw numbers are in [appendix B](#appendix-b-raw-results), the dead ends in [appendix C](#appendix-c-dead-ends).

## What remained before the run

1. **The owner runs the probe** ([steps](https://github.com/davilkus-dev/scp087b-stairway-to-vita/tree/888ab791b1a11c3d6d3388f7530fcddeb5e42e18/tools/aniso_probe)) and sends `E:\data\DAVG00087\aniso_probe.log`.
2. Read variants 8 to 11 (hardware 2x to 16x):
   - `REAL ANISOTROPIC`: propose a decision that replaces D-172: the ratio that still gains, for the 19 textures of D-173, with the bias
     tested again (it was chosen as a substitute and may now be too much). Small platform code, no new shader bake.
   - `FINER LEVEL, ONE TAP` or `SAME AS TRILINEAR`: close the question for good and decide D-174 with the measured times.
   - The step is listed as skipped: that value ends the app; the others still count.
3. Risk of the run: the values are ones the chip family defines, and the unfinished forms were already drawn on the owner's Vita without harm.
   The worst realistic case is that the app or the console hangs and has to be restarted. Nothing is written outside the log folder.

---

## Appendix A: the evidence in detail

A6 to A8 are from the second round.

**A1. Intel's SGX535 driver, read for this report.** `psb_dri.so`, 2,921,100 bytes, from
`ppa.launchpadcontent.net/gma500/ppa/ubuntu/pool/main/x/xpsb-glx/`. The register holds control word 0 before the branch below:

| Address | Instruction | Effect |
|---|---|---|
| `0x2d4dc`-`0x2d4e4` | compare the texture's maximum anisotropy with 1.0 | not above 1: go to the ordinary mag filter code at `0x2d546` |
| `0x2d4e9` | `and ah, 0xf3` | clears bits 10-11 (min filter) |
| `0x2d4ee` | `or dh, 0x28` | sets bits 11 and 13: min = 2, mag = 2 |
| `0x2d506` | `or ah, 0x40` | up to the first limit: `0x4000` |
| `0x2d51d` | `or ah, 0x80` | up to the second: `0x8000` |
| `0x2d532` | `or ah, 0xc0` | up to the third: `0xc000` |
| `0x2d53c` | `or eax, 0x10000` | above it: `0x10000` |

All four branches jump to `0x2d55e`, past the code that would set the mag filter to linear. The three limits are
2.0, 4.0 and 8.0, read from the file's constants. The open driver's author read the same (`docs/gl-re/textures.md`, section 1.2).

**A2. The open SGX535 driver** (`rxrbln/img-sgx`, head `9d787b1`). `sgx_sampler.c`: "The ratio alone does nothing: the unit only reads ANISOCTL
when the filter field itself names ANISO. [...] which is what this descriptor did until it was measured on hardware." One older comment in
`sgx_pipe.c` still says "nothing here has been seen working on silicon"; the commit `e114477` is newer and reports the measurement, which is
why hypothesis 1 has its grade. The method there was a mip chain coloured by level on a receding plane. That shows a finer level, not several
taps, so real averaging on the SGX535 is likely but was not shown by that test.

**A3. The SGX543 in the iPad mini** (`rzxvx/Project-Cascadia`, `6ea03af`). The author captured a case with anisotropy 4 from Apple's driver
(`m22_aniso4.glsl`), but the captured words are not published. They would show directly what Apple writes for this chip.

**A4. The Vita's GXM library, 3.74.** What the functions do, in words:

| Function | Behaviour |
|---|---|
| `sceGxmTextureSetMinFilter`, `SetMagFilter` | write the two bits; any value 0 to 3 is accepted |
| `sceGxmTextureValidate` | many checks of format, type and size; last, control word 0 AND `0x6001e807` must be 0 (`0x6001e001` for strided textures), else `0x805b0003` |
| `sceGxmSetFragmentTexture` | checks the pointers and the unit number, copies the four words, clears bits 29-30 of word 0 |
| `sceGxmTextureSetAnisoMode` `0xE719CBD4`, `GetAnisoMode` `0xDE9D5911` | not among the exports |

For strided textures the filter bits are not in the mask, because the field at bits 9-11 has another meaning there.

**A5. When Sony removed it.** The NID list of `Princess-of-Sleeping/vita-header-internal` has both functions for system software 1.000.071 to
2.060.011. The [HENkaku wiki](https://wiki.henkaku.xyz/vita/SceGxm) lists both names. Why they were removed is not documented anywhere I found.

### A6. Apple's driver for the SGX543MP3 (iOS 10.3.4, iPhone 5)

`iPhone_4.0_32bit_10.3.4_14G61_Restore.ipsw` from Apple's own update server (`updates.cdn-apple.com`), which is not encrypted. The driver
`IMGSGX543RC2GLDriver` is inside `dyld_shared_cache_armv7s`. Addresses are those of the shared cache; everything was read from the
machine code, no source was used.

| Address | What it does |
|---|---|
| `0x2cc716a4` | builds control word 0. Maximum anisotropy above 1: adds `0x4000` (ratio 1, 2x), never another ratio |
| `0x2cc71876`-`0x2cc71aee` | with that, linear filters become 2 and nearest ones 3, for min and mag; **not** for strided textures |
| `0x2cc718d8` | takes the setting away again for a few formats: 32-bit float types and depth |
| `0x2cc6b022`-`0x2cc6b080` | at every draw: for the textures in a mask of the shader, sets min and mag from 2 to 1 and clears `0x1fc00` |
| `0x2ccb8398` | the compiler fills that mask with the textures read by a lookup that names its level (`texture2DLod`). Plain, biased and gradient lookups are not in it |
| `0x37fbfa70` | table of 46 formats, with the same codes as GXM, among them DXT1/3/5 and PVRTC |

Texture types it writes (word 1, bits 29-31): 0 for swizzled power-of-two textures (the word then holds the two sizes as logarithms), 2 for cubes, 4 for
tiled, 6 for strided. **Type 5, swizzled with free sizes, does not occur.** vitaGL uses type 5 for every DXT texture. For power-of-two
sizes the data in memory is the same for both; the emulator draws them alike.

### A7. The way of the words through GXM

Read in `libgxm_es4.suprx` 3.74. `sceGxmSetFragmentTexture` stores the four words in the context. At a draw they are copied unchanged into the block of data
from which the GPU fetches its texture states (loop at `0x81007f40`), and for lookups whose coordinates are computed in the shader into the shader's
constants (`0x81007a60`, `0x810080ec`). No code on this way touches the filter or ratio bits. The probe finds the words again in the
context and in the memory written for the GPU, and logs both.

### A8. The registers the kernel driver sets

The driver's start-up code (`gpuinit_es4`, inside the system software's boot image, 3.74) writes 49 registers. The open iPad mini driver's documentation
(`Project-Cascadia`, `p105-gpu.md`) lists what iOS writes to the same generation.

| Register | Vita | iOS |
|---|---|---|
| `0x804`, `0x814`, `0x818` (texture cache) | `0x5e0`, `0xffff`, 0 | the same |
| `0xa00`, `0xa7c`, `0xa80`, `0xb30`, `0x414c`, `0x4808` | `0x7c000`, 0, 0, `0x100`, 0, 4 | the same |
| **`0xabc`** | `0x40` | `0x4c` |
| `0xab8` | 0 | not listed |
| `0x630` | not found | 2 |

The published kernel header `sgx543defs.h` names no register for texture filtering, and gives none of the three a name. Values that the drivers compute
at run time could not be compared. A normal app cannot read or write any of these.

## Appendix B: raw results

**B0. Round 2, the probe in Vita3K.** Again: this says that the probe works, nothing about the Vita.

| Run | Result |
|---|---|
| Unmodified emulator | all eleven texture kinds are read with the right levels; no hardware setting works; sweep: 903 settings for DXT1 type 0, 351 for DXT1 type 5, 42 each for PVRTC and RGBA8 type 0, no false find; ends with "NOTHING FILTERS ANISOTROPICALLY" |
| Control: emulator changed to do 2x for type 0 only (the lead above) | found for all type 0 kinds and for no other; no sweep; the corridor starts with "TYPE 0, HARDWARE 2X" |
| Emulator killed in the middle of a step, started again | that step is left out, the rest runs to the end |
| Planted marker of a crash inside the sweep | that bit is left out, also from the pairs; the rest runs to the end |

The emulator has no memory block like the one in A7, so the read-back of the GPU data says `NOT FOUND` there. The shader variants (10 to 15) are
**still uncompiled**: the compiler exists only on the console.

**What the sweep leaves out, on purpose:** address bits, the size and type fields, and format bits; in type 5 textures all of word 1, because
there it holds the sizes. A wrong value in those makes the GPU read outside the probe's own memory.

**Round 1.** All from Vita3K with a software renderer. **They describe the emulator, not the Vita.** Control words 1 to 3 of the floor texture were
`a51ff1ff 62c2b850 80000000` throughout; the emulator's `sceGxmTextureValidate` accepted everything (it only looks at the address).

**B1. Unmodified emulator, all variants.** "Finer" is the largest gain in mip levels over the reference, "square" the same for a 2 x 2
footprint, "taps" the number found in the filter shape.

| # | Variant | Word 0 | Finer | Square | Taps | Verdict |
|---|---|---|---|---|---|---|
| 0 | TRILINEAR (REFERENCE) | `83ee1600` | 0.00 | 0.00 | - | SAME AS TRILINEAR |
| 1 | TRILINEAR, BIAS -0.5 (GAME TODAY) | `836e1600` | 0.51 | 0.49 | 1.00 | ONLY A LOD BIAS |
| 2 | TRILINEAR, BIAS -1 | `82ee1600` | 1.02 | 1.00 | 1.00 | ONLY A LOD BIAS |
| 3 | MIN 2 ALONE (D-172 MODE 2) | `83ee1a00` | 0.00 | 0.00 | - | SAME AS TRILINEAR |
| 4 | MIN 3 ALONE (D-172 MODE 3) | `83ee1e00` | 0.00 | 0.00 | - | POINT SAMPLING |
| 5 | MIN 2 + MAG 2, NO RATIO | `83ee2a00` | 0.00 | 0.00 | - | SAME AS TRILINEAR |
| 6 | RATIO 2X ALONE | `83ee5600` | 0.00 | 0.00 | - | SAME AS TRILINEAR |
| 7 | MIN 2 + RATIO 2X | `83ee5a00` | 0.00 | 0.00 | - | SAME AS TRILINEAR |
| 8 | HARDWARE 2X | `83ee6a00` | 0.00 | 0.00 | - | SAME AS TRILINEAR |
| 9 | HARDWARE 4X | `83eeaa00` | 0.00 | 0.00 | - | SAME AS TRILINEAR |
| 10 | HARDWARE 8X | `83eeea00` | 0.00 | 0.00 | - | SAME AS TRILINEAR |
| 11 | HARDWARE 16X | `83ef2a00` | 0.00 | 0.00 | - | SAME AS TRILINEAR |
| 12 | PLAIN LOOKUP, TRILINEAR | `83ee1600` | 0.00 | 0.00 | - | SAME AS TRILINEAR |
| 13 | PLAIN LOOKUP, HARDWARE 2X | `83ee6a00` | 0.00 | 0.00 | - | SAME AS TRILINEAR |
| 14 | PLAIN LOOKUP, HARDWARE 4X | `83eeaa00` | 0.00 | 0.00 | - | SAME AS TRILINEAR |
| 15-18 | gradients, gradients + 4x, 2 taps, 4 taps | | | | | not measured: no shader compiler |

**B2. The control: emulator changed to act on the full setting.** Only the rows that differ from B1.

| # | Variant | Finer | Taps, at footprint | Verdict |
|---|---|---|---|---|
| 8 | HARDWARE 2X | 1.02 | 1.50 at 2:1 | REAL ANISOTROPIC |
| 9 | HARDWARE 4X | 2.02 | 3.09 at 4:1 | REAL ANISOTROPIC |
| 10 | HARDWARE 8X | 3.01 | 6.65 at 8:1 | REAL ANISOTROPIC |
| 11 | HARDWARE 16X | 4.01 | 14.26 at 16:1 | REAL ANISOTROPIC |
| 13 | PLAIN LOOKUP, HARDWARE 2X | 1.02 | 1.50 at 2:1 | REAL ANISOTROPIC |
| 14 | PLAIN LOOKUP, HARDWARE 4X | 2.02 | 3.09 at 4:1 | REAL ANISOTROPIC |

The software renderer weights its taps, so 2x reads as 1.5 and 4x as 3.1; equal weights would read 2 and 4. The verdict's limits were
widened after this run (anisotropic from 1.3 taps instead of 1.5, "one tap" below 1.15 instead of 1.25), so that 2x does not sit on the edge. A
later run with the final build gave the same verdicts; it left out 4x (9) on purpose, to test the skipping of a step.

**B3. Level chosen by footprint** (long axis along the texture's v; along u the numbers were the same, at 45 degrees within 0.03).

| Variant | 1:1 | 1.3:1 | 2:1 | 4:1 | 8:1 | 16:1 | 2x2 | 4x4 |
|---|---|---|---|---|---|---|---|---|
| Exact, trilinear | 0 | 0.38 | 1 | 2 | 3 | 4 | 1 | 2 |
| Reference | 0.00 | 0.34 | 1.00 | 1.99 | 2.99 | 4.01 | 1.00 | 1.99 |
| Bias -0.5 (D-173) | 0.00 | 0.00 | 0.51 | 1.51 | 2.50 | 3.50 | 0.51 | 1.51 |
| Control, 2x | 0.00 | 0.00 | 0.00 | 1.00 | 1.99 | 2.99 | 1.00 | 1.99 |
| Control, 4x | 0.00 | 0.00 | 0.00 | 0.00 | 1.00 | 1.99 | 1.00 | 1.99 |
| Control, 8x | 0.00 | 0.00 | 0.00 | 0.00 | 0.00 | 1.00 | 1.00 | 1.99 |
| Control, 16x | 0.00 | 0.00 | 0.00 | 0.00 | 0.00 | 0.00 | 1.00 | 1.99 |

This is the pattern to look for in the console's log: the stretched columns drop, the two square columns stay. A bias lowers both.

**B4. Filter shapes** (one character per quarter texel, 0 to 9 for the brightness, `.` for none):

```
one linear tap            1:1     2579752
point sampling (mode 3)   1.3:1   666
control, 2x               2:1     01256665210
control, 4x               4:1     01123333333332110
control, 8x               8:1     0011111111111111111111111111100
```

**B5. Times.** Not given: on a software renderer they mean nothing, and one run shared the processor with a compiler. Only the console's
count.

**B6. Host test.** The simulated units and the verdicts they must get, all passing:

| Simulated unit | Verdict |
|---|---|
| trilinear | same as trilinear |
| point sampling, both filters or min filter only | point sampling |
| bias -0.5, bias -1 | only a LOD bias |
| finer level with one tap, 2x and 4x | finer level, one tap |
| 2x, 4x, 8x, 16x with that many taps | real anisotropic, with the right ratio and taps |
| 4x level with only two taps; 2x with point taps | real anisotropic, two taps |

## Appendix C: dead ends

| Tried | Outcome |
|---|---|
| Kernel driver sources (OpenPVRSGX for Linux, TI's OMAP5 package): `sgxdefs.h`, `sgx543defs.h` | Registers only. The published kernel headers do not define the texture control words |
| Older user-space header `sgxdefs.h` in two Maemo Leste repositories | A search excerpt places the ratio field at bit 14 with the mask `0xFFFE3FFF`. The file is marked "all rights reserved" and was not used further |
| Intel's open driver sources on freedesktop.org | Two guessed repository addresses did not answer; replaced by the shipped binary (A1) |
| TI's OMAP35x manual for a statement on the SGX530 | The one copy tried did not download as a readable file; not pursued |
| galaxy-vita as a proof of "free 4x" | `GXV_ANISO=4` is cut to the range 0-3 at start-up, so it is point sampling. Its patches write only the min filter |
| Golden Balloon's "2x anisotropic filtering" on the Vita | It asks vitaGL through `GL_TEXTURE_MAX_ANISOTROPY_EXT`; the pinned vitaGL reports a maximum of 1, so with a vitaGL like ours nothing happens. Its own vitaGL build was not checked |
| PlayStation Mobile, which has `Texture.SetMaxAnisotropy` | Its documentation says the call does nothing where the device does not support it. No source found says what the Vita answers |
| Importing the removed functions | Not repeated (D-172 item 4). They are not needed: the setting is plain bits in memory |
| Vita3K as an oracle | Useless for this question by design (see above) |
| A switch in the sampling instruction | None visible in the wiki's or Vita3K's decoding. Hand-patched microcode was therefore not tried |
| Sony's own switch in old system software (up to 2.060.011), to read what `sceGxmTextureSetAnisoMode` writes | Those updates are no longer on Sony's server, only on mirrors by third parties. Outside the limits of this research, so not downloaded. It would show directly which types Sony allowed; the owner could permit it |
| A list of textures or formats that Apple excludes | Explains nothing for us: DXT and PVRTC are both allowed |
| Hand-patched sampling instructions | Not tried: Apple's driver needs no special instruction, and a wrong one can hang the GPU |
| Compiling the shader variants without a console | Not possible here: the compiler is Sony's `libshacccg.suprx`, which is not freely available |

## Appendix D: how to repeat it

- Probe: `./build.sh --target aniso_probe`; host test: `python3 -m unittest tests.test_aniso_probe`. Round 1's version: commit `888ab79`.
- Round 2's control is the same change of the emulator, but only for texture type 0 and always 2x.
- Vita3K `187b09edef29b162c7d169c7aa3f30a197e218a0`, built with clang 18, the GCC 14 library and Qt 6.11.0. Two small build fixes were needed
  for that library version. Run with `--frontend sdl -B Vulkan -r DAVG00092`, `disable-surface-sync: false` in its configuration (otherwise the
  read-back is empty and the probe stops with a message), Mesa's llvmpipe as the Vulkan device.
- The control changes one function of the emulator, the creation of the sampler: if min and mag filter are 2 and bits 14-16 hold 1 to 4, it
  asks Vulkan for an anisotropy of 2, 4, 8 or 16. Bits 14-16 also had to join the key of its sampler cache.
- System software: `PSP2UPDAT.PUP` 3.74 from the address in Sony's public update list, SHA-256
  `6ef6dc8da6db026f28647713e473486d770087a605c52a8d751bfca7478386cf`.
