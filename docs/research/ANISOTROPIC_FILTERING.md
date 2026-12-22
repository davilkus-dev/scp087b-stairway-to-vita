# Anisotropic filtering on the PS Vita: second look

Research of 2026-12-22, following D-172 (rejected 2026-12-14), D-173 and D-174; [OPEN_ITEMS.md](../OPEN_ITEMS.md) D5 and D8. The game is
unchanged. Nothing here was run on a Vita: that is what the [Anisotropy Probe](../../tools/aniso_probe/README.md) is for.

## In plain words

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

**What now?** One run of the probe, one or two minutes by my estimate plus your look at the corridor, and one log file back. If it says `REAL ANISOTROPIC`, a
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
| 5 | The full setting gives anisotropic filtering **on the Vita** | **Open: the probe decides** |
| 6 | One of the fields alone is enough | **Disproven** for the min filter (owner's Vita, D-172); ratio alone does nothing on SGX535 and changed nothing visible on SGX543 |
| 7 | A sampling instruction or shader option switches it on | **No sign of it**; not needed if 5 holds |
| 8 | It needs the kernel or registers | **No sign of it**; nothing built |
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

**9. Plan B, the shader.** Two or four lookups along the long axis with explicit gradients (`tools/aniso_probe/tap_shaders.h`). Counted from
the source: 2 taps are 2 gradient lookups and roughly a dozen arithmetic steps instead of 1 lookup; 4 taps are 4 lookups and a few steps more. On a game that
is limited by the GPU (21 % headroom in Performance, D-108) that is likely too much for every surface: **an estimate**; the probe times both
beside the hardware ratios. These shaders have **never been compiled**: the compiler exists only on the console.

## What was run

- **Host test** (`tests/test_aniso_probe.py`): the probe's measuring code against simulated texture units. It tells trilinear, point sampling, a
  bias, "finer level with one tap" and 2x to 16x anisotropy apart.
- **The probe in Vita3K** (built from source, commit `187b09e`, software Vulkan): all steps ran from start to exit, with the read-back levels exact
  to 0.02. The unmodified emulator gave `SAME AS TRILINEAR` for every ratio, `POINT SAMPLING` for D-172's mode 3 and `ONLY A LOD BIAS` for D-173's
  bias, as it should.
- **A positive control:** the emulator, changed in a scratch copy to act on the full setting, gave `REAL ANISOTROPIC` for hardware 2x to 16x and
  `SAME AS TRILINEAR` for the partial ones. So the probe can see the effect if it is there.
- **The way out of a crash:** with a leftover marker of an ended run, the probe skipped that step and finished the rest. Buttons, notes in the
  log and exit work. Two faults of the probe were found and fixed this way (point sampling missed at 1:1; a crash without the shader
  compiler).
- **Not run anywhere:** the four compiled shader variants (15 to 18).
- **Vita3K proves nothing about the console.** Its source says of these filter values "I don't know what to do with the MIPMAP version of
  SceGxmTextureFilter", and it ignores the ratio bits.
- **On a Vita: nothing yet.** Not tested anywhere: uncompressed or linear textures (all textures of the game that matter are DXT), cube maps.

Sources left out on purpose: repositories that carry leaked PowerVR driver code, a Vita port built on it, and a leaked game engine turned up in
code search results. They were not opened, and nothing here relies on them. No emulator, firmware or disassembly file is in this repository.

## What remains

1. **The owner runs the probe** ([steps](../../tools/aniso_probe/README.md)) and sends `E:\data\DAVG00087\aniso_probe.log`.
2. Read variants 8 to 11 (hardware 2x to 16x):
   - `REAL ANISOTROPIC`: propose a decision that replaces D-172: the ratio that still gains, for the 19 textures of D-173, with the bias
     tested again (it was chosen as a substitute and may now be too much). Small platform code, no new shader bake.
   - `FINER LEVEL, ONE TAP` or `SAME AS TRILINEAR`: close the question for good and decide D-174 with the measured times.
   - The step is listed as skipped: that value ends the app; the others still count.
3. Risk of the run: the values are ones the chip family defines, and the unfinished forms were already drawn on the owner's Vita without harm.
   The worst realistic case is that the app or the console hangs and has to be restarted. Nothing is written outside the log folder.
