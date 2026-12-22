# Anisotropic filtering on the PS Vita: the final report

**Verdict (2026-12-22): a normal app cannot switch on anisotropic filtering on the Vita, as far as we can find out. Closed for this
project.** The chip received the right settings and ignored them. The only things left to try need a kernel plugin, and I expect little from
them. If someone wants to go on, [ANISO_KERNEL_PLUGIN_PROMPT.md](ANISO_KERNEL_PLUGIN_PROMPT.md) is the starting point.

The game is unchanged: it keeps the -0.5 sharpness bias (D-173). D-172 stays rejected, now with measurements. D-174 (several lookups in the
shader) stays the owner's decision; one version of it now has a measured price.

## In plain words

- **What we wanted:** floors and walls that stay sharp into the distance when you look along them.
- **What we tried:** the setting that Apple's own driver writes for the same generation of graphics chip, in every texture kind that matters (the game's
  DXT, your PVRTC, uncompressed and others), at every strength, plus about 1,300 combinations of bits nobody has documented.
- **What happened:** nothing. Same picture, same measurements, same time. The probe did see every other change we made, so it was
  not blind, and it found our setting unchanged in the memory the graphics chip reads.
- **What that means:** either Sony's version of the chip cannot do it, or something that only the system can set keeps it off. We cannot tell which.
- **The replacement in the shader:** the cheap two-lookup version made the test scene 73 % slower, and the owner rated it "blocky, shimmering or broken".

## For other homebrew developers

- **`min = 2, mag = 2` and a ratio in bits 14-16 of control word 0 does nothing on a retail Vita** (3.65, one console). Neither does any part
  of it. You do not need to test it again; the [raw logs](data/aniso_probe_run2.log) are here.
- **Filter value 3 is point sampling, not "free anisotropic filtering".** It looks crisper because it is blocky, and edge-counting measures reward that. Value 2
  behaves like linear.
- `sceGxmTextureValidate` refuses these bits (`0x805b0003`), but drawing never asks it. Its answer says nothing about the chip.
- `GL_TEXTURE_MAX_ANISOTROPY_EXT` in vitaGL (checked at `a226645`) accepts only 1 and does nothing.
- **What works and is free:** a small negative LOD bias. One step is 1/8 of a mip level; -4 (half a level) was the best before shimmering in
  this game. On our test it cost no measurable time.
- **What several lookups cost:** see [the price of D-174](#the-price-of-the-shader-version-d-174).
- Two traps in vitaGL and Sony's shader compiler: Cg source needs `GL_CG_VERTEX_SHADER_EXT` / `GL_CG_FRAGMENT_SHADER_EXT` (the plain types mean GLSL; ours ended the
  app), and `major` is a reserved word. `ddx`, `ddy` and lookups with explicit gradients do compile.
- Vita3K cannot answer such a question: it ignores the ratio bits.
- If you measure filtering yourself: draw small cells with an exact footprint, one texture that names its mip level by colour and one with a single
  bright line. Anisotropic filtering must pick a finer level for stretched footprints, **not** for square ones, **and** take several samples along the
  long axis. Always include a bias and point sampling, to prove that you would see a change. [The probe](https://github.com/davilkus-dev/scp087b-stairway-to-vita/tree/16701ce/tools/aniso_probe) does all that.

## Run 2 on the Vita (2026-12-22)

The owner ran the second probe on his console; it never closed by itself. Clocks: CPU 333, bus 222, GPU 111 MHz (the system's; the probe sets
none). Raw files: [log](data/aniso_probe_run2.log), [state](data/aniso_probe_run2.state.txt).

**1. Texture kinds.** Each at 2x, 4x, 8x and 16x, compared with the same kind without the setting:

| Kind | Type | Result |
|---|---|---|
| DXT1 (the game's) | 5 and 0 | same as trilinear |
| DXT5 | 0 | same as trilinear |
| PVRTC 4 bpp | 0 and 5 | same as trilinear |
| PVRTC-II 4 bpp | 0 | same as trilinear |
| RGBA8 | 0, 5, 4 (tiled), 3 (linear) | same as trilinear |
| ETC1 | 0 | **says nothing:** the probe's ETC1 test picture did not read as expected on the console. The setting changed nothing in it either |

The lead of the second round, type 0 as in Apple's driver, is **disproven**.

**2. Read-back.** The word we set (`83ec6a00`) was in GXM's context and in the data written for the GPU, unchanged, for type 5 and type 0.

**3. Full measurement and times**, 12 full-screen layers, in ms at 1:1 / 2:1 / 4:1 / 8:1:

| Variant | Finer level, stretched / square | Time | Verdict |
|---|---|---|---|
| Trilinear, the reference (`world_ffp`, the game's shader) | | 75.1 / 75.0 / 75.1 / 75.0 | |
| Bias -0.5 (the game today) | 0.51 / 0.49 | 75.1 / 75.0 / 75.1 / 75.0 | ONLY A LOD BIAS |
| Type 5, 2x | 0.00 / 0.00 | 75.1 / 75.0 / 75.0 / 75.0 | SAME AS TRILINEAR |
| Type 0, no setting | 0.00 / 0.00 | 75.0 / 75.0 / 75.1 / 75.0 | SAME AS TRILINEAR |
| Type 0, 2x, 4x, 8x, 16x | 0.00 / 0.00 | 75.0 to 75.1 everywhere | SAME AS TRILINEAR |
| Plain lookup, without and with 2x | 0.00 / 0.00 | 20.5 to 20.6 everywhere | SAME AS TRILINEAR |
| Lookup with gradients, without | 0.00 / 0.00 | 40.5 / 41.4 / 43.3 / 43.0 | SAME AS TRILINEAR |
| Lookup with gradients, 2x | 0.00 / 0.00 | 40.5 / 41.5 / 43.1 / 43.1 | SAME AS TRILINEAR |
| The game's shader, compiled on the console | 0.00 / 0.00 | 75.3 / 75.0 / 75.0 / 75.1 | SAME AS TRILINEAR |
| **Two lookups, cheap version** | 1.02 / 1.00 | **130.3 / 130.2 / 129.9 / 129.9** | ONLY A LOD BIAS, two taps |
| Two and four lookups, correct version | | | not measured: did not compile (`major`) |

**4. The sweep.** 1,338 settings of unknown bits on top of the 2x setting: every single bit and every pair for DXT1 type 0 (903) and type 5 (351), single bits for PVRTC and
RGBA8 type 0 (42 each). None switched the filter on. Only these bits change anything at all, and the same with and without the ratio:

| Bits | What the change looks like |
|---|---|
| word 0, bit 27 | other colours: the gamma setting |
| word 2, bits 0-1; word 3, bits 26-27 | the finest mip level allowed is another one |
| word 3, bit 31 | coordinates counted in texels instead of 0 to 1 |

## Run 1 on the Vita (2026-12-22)

The same result for DXT1 of type 5 at 2x to 16x, with bias and point sampling as working controls. Raw log: [aniso_probe_run1.log](data/aniso_probe_run1.log).
The app ended when it reached its own shaders. That was a fault of the probe, not of the console: it created them with the plain shader types, which this
vitaGL reads as GLSL, and GXM was then asked about an empty program.

## The setting that should have worked

Control word 0 of the texture (`SceGxmTexture`; VitaSDK calls the ratio bits `unk1`):

| Bits | Field | Trilinear | Anisotropic |
|---|---|---|---|
| 9 | mip filter | 1 | 1 |
| 10-11 | min filter | 1 | **2** |
| 12-13 | mag filter | 1 | **2** |
| 14-16 | ratio | 0 | **1** = 2x, 2 = 4x, 3 = 8x, 4 = 16x |

Example, DXT1, 256 x 256, type 0: `83ec1600` becomes `83ec6a00` for 2x.

## Every hypothesis and its final grade

| # | Claim | Final grade |
|---|---|---|
| 1 | The SGX family filters anisotropically with this setting | **True for the SGX535** (Intel's driver; measured by an open driver's author) |
| 2 | The SGX543 generation can do it | **True in Apple's products** (Apple's documents and driver), 2x at most |
| 3 | The Vita's texture words have the same layout | **True** for everything we could check: formats, types, filters, levels, bias; the ratio field could not be confirmed on the Vita |
| 4 | GXM only refuses it in a check that drawing does not use | **True** (code, and the read-back on the Vita) |
| 5 | The full setting works on the Vita | **Disproven**, 2x to 16x |
| 6 | One of its fields alone is enough | **Disproven** for the min filter (D-172); no sign of it for the others |
| 7 | The texture type decides (vitaGL's type 5 against Apple's type 0) | **Disproven** |
| 8 | The format decides (PVRTC, being native) | **Disproven** for PVRTC, PVRTC-II, DXT1, DXT5, RGBA8. ETC1 not answered |
| 9 | Something changes the words on their way | **Disproven** (code, and the read-back on the Vita) |
| 10 | The kind of lookup decides (plain, computed coordinates, gradients) | **Disproven** |
| 11 | An unknown bit in the words switches it on | **Disproven** for the bits we could safely try, alone and in pairs |
| 12 | A special sampling instruction is needed | **Unlikely:** Apple's driver uses none; not tried on the Vita |
| 13 | A register of the kernel's driver keeps it off | **Not answered.** Differences to iOS exist, none that points to filtering ([A8](#a8-the-registers-the-kernel-driver-sets)) |
| 14 | Sony's version of the chip does not have it | **Not answered.** It fits everything we saw, and that Sony removed its own function after 2.060; that is no proof |
| 15 | Several lookups in the shader | **Works** (two taps measured); price below |

## What the evidence proves, and what it does not

**It proves** that on the owner's console the setting used by Apple for this chip generation, and everything near it, has no effect, although it reaches the GPU.
Bias, point sampling, gamma, the limit of the mip levels and the two shader lookups were all seen by the same measurement.

**It does not prove**

- that no Vita can do it: this was one console with one system software;
- that the hardware lacks it: a negative result cannot separate "missing" from "switched off";
- anything about what was left out: ETC1, cube maps, strided textures, three or more unknown bits together, and the bits that hold addresses, sizes, types and
  formats, where a wrong value makes the GPU read foreign memory;
- anything about registers. Nothing here read or wrote one.

**Is a third run worth it?** No. The ETC1 kind and the two shaders that did not compile cannot change the verdict: Apple's driver treats block formats alike, and
the shaders are not hardware filtering.

## The price of the shader version (D-174)

**Measured** (GPU 111 MHz, 12 full-screen layers): one lookup 75.0 ms, two lookups in the cheap version 130 ms: **+73 %, or 4.6 ms for each full screen of pixels.**

The cheap version uses ordinary lookups and a bias of -1. It therefore picks the finer level for surfaces seen head-on too, which shimmers;
the owner rated it "blocky, shimmering or broken". It shows the price, not the look of the correct version.

**Estimates, not measured:**

- At the Performance clock (222 MHz) about 2.4 ms for each full screen, by the scaling measured in D-108 (x1.94). The game's slowest 1 % of frames take 13.1 of
  16.7 ms, so it could just fit there, with little left. In Battery saver it would take a large part of the headroom.
- The correct two-lookup version costs at least as much: it does more arithmetic, and lookups with gradients are dear (40 to 43 ms against 20.5 for the plain
  one, in a minimal shader). Four lookups cost clearly more.

Before the correct version could be built, `major` in the two shaders must be renamed; whether the rest compiles is not known.

## What D-172 had missed

| D-172 | What was found |
|---|---|
| Min filter 2, drawn: same as none (item 5) | Right, but no test of the full setting: the ratio was 0 and mag was 1 |
| Min 2 and bit 14 together: refused by `sceGxmTextureValidate` (item 3) | It was never drawn. Now it was: no effect |
| "VitaSDK's names are the right ones" (item 2) | For what the Vita does, yes: 2 acts as linear, 3 as point. For what the chip family means by the bits, PSP2SDK's `ANISO_` names fit |
| `sceGxmTextureGetAnisoMode`: no NID (item 4) | `0xDE9D5911`; like the setter in 1.000.071 to 2.060.011 only |
| galaxy-vita proves mode 3 (items 5, 6) | Its current code asks for `4`, which its own start-up code cuts to 3: point sampling again |

D-172's conclusion was right.

## What was run

- **On the owner's Vita:** run 1 and run 2, above.
- **In Vita3K** (built from source, software Vulkan), before each run: the unmodified emulator finds nothing; an emulator changed to filter anisotropically is
  recognised, once for all types (round 1), once for type 0 only (round 2). So the probe sees the effect where it exists. Killed steps are skipped at the next start.
- **On a PC:** the measuring code against simulated texture units.
- **Read, not run:** Intel's SGX535 driver, Apple's SGX543MP3 driver, GXM and the GPU driver of the Vita's system software 3.74 (the console has 3.65).

Sources left out on purpose: repositories that appear to carry leaked PowerVR driver code, a Vita port of such code, and a leaked game engine that turned up in
search results. They were not opened, and nothing here relies on them. No emulator, firmware or disassembly file is in this repository.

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
| `0x630` | not found | 2 |
| `0xab8` | 0 | not listed |

The published kernel header for the SGX543 (`sgx543defs.h`) names no register for texture filtering, and none of these three. Headers for older chips of the
family, published under MIT and GPL in [linux_openpvrsgx](https://github.com/openpvrsgx-devgroup/linux_openpvrsgx), name two:

- `0xABC` is **`EUR_CR_PDS`** on the SGX535 (driver 1.5.15.3226), and its bit 6, `0x40`, is "DOUT timeout disable". That is exactly the value the Vita writes; iOS sets the unnamed bits 2 and 3
  too. The PDS is the unit that hands data, texture states among them, to the shader units. **So this is probably no filter switch**, a weaker lead than the second round's draft of this report said.
- `0xAB8` is `EUR_CR_PDS_EXEC_BASE`, an address, on six chips of the family. Not a lead.
- `0x630` has no published name.

If the names hold for the SGX543 is a guess; the fitting value of `0xABC` speaks for it. Not compared: about twenty Vita registers whose values are computed at run time, the
matching ones on iOS, and everything the drivers write later, for example for each scene. A normal app cannot read or write registers. The driver itself has a function that
copies them all, `ksceGpuGetRegisterDump` (kernel only).

## Appendix B: raw results

Everything in this appendix is from Vita3K or a PC. The numbers from the Vita are in the two logs.

**B0. Round 2, the probe in Vita3K.** This says that the probe works, nothing about the Vita.

| Run | Result |
|---|---|
| Unmodified emulator | all eleven texture kinds are read with the right levels; no hardware setting works; sweep: 903 settings for DXT1 type 0, 351 for DXT1 type 5, 42 each for PVRTC and RGBA8 type 0, no false find; ends with "NOTHING FILTERS ANISOTROPICALLY" |
| Control: emulator changed to do 2x for type 0 only (the lead above) | found for all type 0 kinds and for no other; no sweep; the corridor starts with "TYPE 0, HARDWARE 2X" |
| Emulator killed in the middle of a step, started again | that step is left out, the rest runs to the end |
| Planted marker of a crash inside the sweep | that bit is left out, also from the pairs; the rest runs to the end |

The emulator has no memory block like the one in A7, so the read-back of the GPU data said `NOT FOUND` there. The shader variants (10 to 15) could
not be compiled in the emulator; on the Vita four of the six ran.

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
| Texture type 0 instead of vitaGL's type 5, as in Apple's driver (round 2's lead) | No effect on the Vita |
| PVRTC and PVRTC-II, the chip's native formats (the owner's idea) | No effect on the Vita |
| Unknown bits, alone and in pairs | No effect on the Vita beyond gamma, the limit of the mip levels and texel coordinates |
| ETC1 | The probe's test picture was not read as expected on the Vita (it was in the emulator). Not followed up: it cannot change the verdict |
| Register `0xABC` as a filter switch | Probably part of the data sequencer (A8) |
| A list of textures or formats that Apple excludes | Explains nothing for us: DXT and PVRTC are both allowed |
| Hand-patched sampling instructions | Not tried: Apple's driver needs no special instruction, and a wrong one can hang the GPU |
| Compiling the shader variants without a console | Not possible here: the compiler is Sony's `libshacccg.suprx`, which is not freely available |

## Appendix D: how to repeat it

- The probe is no longer in the tree. The last commit that has it is [`16701ce`](https://github.com/davilkus-dev/scp087b-stairway-to-vita/tree/16701ce/tools/aniso_probe): `git checkout 16701ce`, then `./build.sh --target aniso_probe`; its
  README says how to install and run it. Host test: `python3 -m unittest tests.test_aniso_probe`. Round 1's version: commit `888ab79`.
- To measure the correct two and four lookups, rename `major` in `tools/aniso_probe/tap_shaders.h` first.
- Round 2's control is the same change of the emulator, but only for texture type 0 and always 2x.
- Vita3K `187b09edef29b162c7d169c7aa3f30a197e218a0`, built with clang 18, the GCC 14 library and Qt 6.11.0. Two small build fixes were needed
  for that library version. Run with `--frontend sdl -B Vulkan -r DAVG00092`, `disable-surface-sync: false` in its configuration (otherwise the
  read-back is empty and the probe stops with a message), Mesa's llvmpipe as the Vulkan device.
- The control changes one function of the emulator, the creation of the sampler: if min and mag filter are 2 and bits 14-16 hold 1 to 4, it
  asks Vulkan for an anisotropy of 2, 4, 8 or 16. Bits 14-16 also had to join the key of its sampler cache.
- System software: `PSP2UPDAT.PUP` 3.74 from the address in Sony's public update list, SHA-256
  `6ef6dc8da6db026f28647713e473486d770087a605c52a8d751bfca7478386cf`.
