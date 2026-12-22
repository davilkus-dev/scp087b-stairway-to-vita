# Prompt: anisotropic filtering on the PS Vita with a kernel plugin

Give this whole file to a new Claude session, in a new, empty repository. It is written so that nothing else is needed to start. It comes from the
research of 2026-12-22 for the SCP-087-B Vita port; the numbers and sources are in the
[final report](https://github.com/davilkus-dev/scp087b-stairway-to-vita/blob/main/docs/research/ANISOTROPIC_FILTERING.md) ("the report" below).

---

## Your task

Find out whether the PS Vita's graphics chip (SGX543MP4+) can filter textures anisotropically when something in the kernel is changed. If it can, make a
small, safe kernel plugin that any homebrew game can use. If it cannot, prove it as well as possible and publish that.

You work for one person, "the owner". They have one Vita, and it is their own. **Breaking it is worse than any result is worth.** You
prepare; only the owner runs things on the console.

**Be honest about the odds: success is unlikely.** Everything a normal app can do has been tried and did nothing. What is left are guesses. A clear, documented
"no" is a good result here, because others keep trying.

### Why it matters

Floors, roads and walls seen at a flat angle go blurry with the filtering the Vita offers. Anisotropic filtering fixes that. Imitating it in the shader is expensive: the
cheap version with two lookups made our test scene 73 % slower. If the chip does it itself, every 3D homebrew game and port could look sharper, perhaps for little cost.

### What success and failure look like

- **Success:** the probe (below) reports `REAL ANISOTROPIC` with the plugin's change active, in two separate runs, and `SAME AS TRILINEAR` again after the
  change is taken back. The time cost is measured. No crash or graphics error in an hour of normal use.
- **Failure:** every candidate from the plan was tested with the change confirmed by reading it back, the probe's controls worked in the same
  run, and nothing filtered. Then write "not possible as far as we can find out", list what was tried, and stop.
- **Not success:** a picture that "looks sharper". Point sampling and a negative LOD bias look sharper too. Only the measurement counts.

---

## What is already known. Do not repeat it

### Facts (measured on a retail Vita, system software 3.65, 2026-12-22)

1. **The setting in the texture words does nothing by itself.** Tried at 2x, 4x, 8x and 16x with DXT1, DXT5, PVRTC, PVRTC-II and RGBA8, in the texture types 0, 3, 4 and 5
   (not every format in every type), with plain lookups, computed coordinates and explicit gradients.
2. **The words reach the GPU unchanged.** They were read back from the memory written for it.
3. **No unknown bit helps.** 1,338 settings, single bits and pairs, on top of the 2x setting. Left out on purpose: address, size, type and format bits.
4. **The measurement works.** In the same runs it saw a LOD bias, point sampling, gamma, limits of the mip levels, and two lookups in a shader.
5. Times for 12 full-screen layers at a GPU clock of 111 MHz: the game's world shader 75 ms, with two cheap lookups 130 ms, a minimal shader 20.5 ms, the same with gradients 40 to 43 ms.
   With the anisotropic setting every time stayed the same.

Not answered: ETC1 (the test picture was not read correctly), cube maps, strided textures.

### The setting

`SceGxmTexture` is four 32-bit words. In word 0:

| Bits | Field | Trilinear | Anisotropic 2x |
|---|---|---|---|
| 9 | mip filter | 1 | 1 |
| 10-11 | min filter | 1 | 2 |
| 12-13 | mag filter | 1 | 2 |
| 14-16 | ratio (VitaSDK: `unk1`) | 0 | 1 (2 = 4x, 3 = 8x, 4 = 16x) |
| 21-26 | LOD bias in 1/8 levels, 31 = none | 31 | 31 |

Example: `83ec1600` becomes `83ec6a00`. Write the bits into the words directly. `sceGxmTextureValidate` then answers `0x805b0003`; that is only a software check, and drawing works.
Texture type is bits 29-31 of word 1 (0 swizzled with power-of-two sizes, 3 linear, 4 tiled, 5 swizzled with free sizes). Use type 0, as Apple does.

### Facts from other people's drivers (read in the machine code or published source)

- **Apple's driver for the SGX543MP3** (iPhone 5, iOS 10.3.4) writes exactly this setting, always 2x, for DXT and PVRTC alike. So the chip generation can do it.
- **Intel's driver for the SGX535** writes the same fields up to 16x; the author of an open driver measured that it works there.
- **Sony's GXM library had `sceGxmTextureSetAnisoMode`** (`0xE719CBD4`) and `GetAnisoMode` (`0xDE9D5911`) in system software 1.000.071 to 2.060.011. Later versions do not have them.
  Nobody has documented why.

### Guesses. Treat them as such

- **G1. A register that the kernel driver sets differs from iOS** and keeps the filter off.
- **G2. Sony's version of the chip (the "+") does not have the filter.** This fits everything we saw, and Sony's removal of the function. If it is true, no
  plugin can help, and it cannot be proven from outside, only made likely.
- **G3. Something is set later than start-up,** for example with every scene or by the small program (microkernel) that runs on the GPU.

---

## The leads, strongest first

None is strong.

1. **The registers nobody has compared yet.** Sony's start-up code (3.74) writes 49 registers. About twenty of its values are computed at run time, and so are some of Apple's. Everything the two
   drivers write later was not looked at either. This is reading on a PC plus one register dump: cheap, safe, and it may turn up a better lead than the ones below.
2. **Register `0xABC`: Vita `0x40`, iOS `0x4c`.** A published header for the older SGX535 calls it `EUR_CR_PDS` and bit 6 (`0x40`) "DOUT timeout disable". The PDS hands
   data, texture states among them, to the shader units. So the difference is in bits 2 and 3, which have no public name. *Fact:* the two values and the SGX535 name. *Guess:* that the name holds for the SGX543. *Weak guess:* that
   it has anything to do with filtering.
3. **Register `0x630`: iOS writes 2; the Vita's start-up code was not seen writing it.** No public name.
4. **Chip identity.** The core ID and revision registers (`EUR_CR_CORE_ID` and `EUR_CR_CORE_REVISION` in the published headers) could show whether Sony's core is a different one. That would speak for G2. Reading only.
5. **Old system software.** A library from 1.000.071 to 2.060.011 would show what Sony's own function wrote, and a kernel driver of that time what it set. Sony's
   server no longer offers those updates; mirrors by third parties do. **Ask the owner first** whether such a source is acceptable.

**Not a lead: `0xAB8`** (Vita 0, not in the iOS list). It is `EUR_CR_PDS_EXEC_BASE`, an address, on six other chips of the family. A wrong address there makes the GPU run foreign memory. Never write it.

The same on both systems, so not worth changing: `0x804` = `0x5e0`, `0x814` = `0xffff`, `0x818` = 0 (texture cache), `0xa00` = `0x7c000`, `0xa7c` = `0xa80` = 0, `0xb30` = `0x100`, `0x414c` = 0, `0x4808` = 4.

### Read these first

- The report, sections "Every hypothesis" and appendices A6 to A8.
- [Project-Cascadia](https://github.com/rzxvx/Project-Cascadia), `devices/a5/docs/research/p105-gpu.md`: the registers of the SGX543MP2 as iOS sets them. It says that bank 0 (bare offsets) writes to
  every core at once, and that **reading bank 0 before the GPU is initialised hangs the bus**. Expect the Vita to be alike until you know better.
- `hwdefs/sgx543defs.h`, `sgxmpdefs.h`, `sgxfeaturedefs.h`, `sgxerrata.h` in [linux_openpvrsgx](https://github.com/openpvrsgx-devgroup/linux_openpvrsgx) (MIT / GPL), and the older `1.5.15.3226/.../sgx535defs.h` there, which names more registers.
- The HENkaku wiki: [SceGpuEs4](https://wiki.henkaku.xyz/vita/SceGpuEs4), [Physical Memory](https://wiki.henkaku.xyz/vita/Physical_Memory) (lists the GPU's registers at `0xE8400000`; check it yourself), [SceGxm](https://wiki.henkaku.xyz/vita/SceGxm).
- VitaSDK's header `psp2kern/gpu_es4.h`: **`ksceGpuGetRegisterDump(void *dst, SceSize size)`** (`0x14ECCFCD`).

---

## How to measure: the probe exists

[Anisotropy Probe, commit `16701ce`](https://github.com/davilkus-dev/scp087b-stairway-to-vita/tree/16701ce/tools/aniso_probe). If the link does not open for you, ask the owner to attach that repository. It is a normal app that runs by itself, writes a log and survives crashes.
Reuse `analysis.h` and `quick.h` (the measuring and the texture words, plain C++) and `tests/test_aniso_probe.py` (the test on a PC). Copying the code needs the owner's yes; it is their project.

The method, in case you must rebuild it:

- **Cells.** Draw cells of 8 x 8 pixels, each a flat piece of texture whose footprint per pixel is exactly known: 1:1, 1.3:1, 2:1, 4:1, 8:1 and 16:1, and square ones of 2x2 and 4x4. Read one pixel of each.
- **Level.** A texture whose mip levels each have their own colour shows which level was used. Trilinear gives 0, 0.3, 1, 2, 3, 4 for those footprints.
- **Taps.** A texture that is black except for one bright line. Move the sample point over the line in steps of a quarter texel; the brightness draws the shape of the filter. Its area
  divided by its peak is the number of taps.
- **Verdict.** Real 2x filtering: at 2:1 the level drops from 1 to 0, **the square 2x2 footprint stays at 1**, and there are at least 1.3 taps along the long axis. A finer level for square ones too is only a bias. A finer level with one tap is
  sharper but will shimmer.
- **Controls, in every run:** plain trilinear (nothing), bias -0.5 (must read about 0.5 finer, square too), min filter 3 (must read as point sampling). If a control fails, the run counts for nothing.
- **Time.** 12 blended full-screen layers, the middle of 7 runs, the clocks written into the log. Compare only within one run.

---

## The plan

Each step ends with a report to the owner. **Do not start the next one without their yes.**

**Step 0: on the PC, no console.**
Compare all register writes of both drivers: Sony's `gpuinit_es4` and the driver itself, and Apple's kernel driver. Include the values computed at run time, what is written at every scene, and what the microkernel sets. Make one table: register, name
if public, Vita, iOS, when it is written. Mark what has any link to textures.
*Stop here if* nothing differs except values that are clearly addresses, sizes or clocks: then only G2 is left, and you say so.

**Step 1: read only.**
A kernel plugin with one function: call `ksceGpuGetRegisterDump` while the probe is drawing, and give the copy to a small app that saves it. No writes at all. In 3.74 that function takes a lock
in the driver, checks that `size` equals the driver's own value (else `0x804c0000`) and copies the whole register block with the CPU. VitaSDK lists it for 3.60; **check that it exists on the owner's version.**
- Risk: some registers may react to being read. Sony's own code reads them all this way, but nobody has documented when it is safe. This is the first real risk; tell the owner so.
- Take two dumps in two runs. Compare them with each other, with Step 0 and with the values above. Read the core ID.
- *Stop here if* the dump cannot be taken safely. Do not map the registers yourself just to get around that without asking.

**Step 2: one write at a time.**
Order: `0xABC` = `0x44`, then `0x48`, then `0x4c`; then whatever Step 0 and 1 found; `0x630` = 2 last, after reading its old value. For each:
1. Read the old value. If it is not the expected one, do not write; report it.
2. Wait until the GPU is idle (`sceGxmFinish` in the app), write, and read back.
3. Run the probe's short check: trilinear, 2x setting, the controls.
4. Read the register again. The driver sets its registers anew when the GPU has been switched off and on, so a change can vanish. A result counts only if the value was there before and after.
5. Write the old value back and read it back. End the app.

One value per start of the app, chosen before. The app writes to its log what it is going to do **before** it does it, so that a crash is not repeated.

**Step 3: only if something worked.** Find the smallest change that does it, measure the cost, check other textures and other games, then build the plugin for users (below).

**When to declare it impossible:** the candidates of Step 0 and Step 2 are done, each confirmed by reading back, with working controls, and none filters. **Do not go on by trying random registers.** That is where consoles get hurt, and the chance is tiny.

---

## Safety rules. Hard limits

**Never touch:**
- the internal flash, `os0:`, `vs0:`, `sa0:`, `tm0:`, system files, boot files, anything of the hacked boot (Ensō), the registry (`vd0:`);
- clocks, voltage, power management, battery or charging;
- the GPU's memory management (`EUR_CR_BIF_*`, the block at `0xC00` and its copies per core): it decides which memory the GPU may write;
- code base, entry point and other address registers (`EUR_CR_USE_CODE_BASE_*`, `0xAB8`, `0xba0` per core), the reset and event registers;
- any other device's registers.

**The plugin:**
- is loaded **by hand** by a small app (`taiLoadStartKernelModule`) and unloaded by it (`taiStopUnloadKernelModule`). **It never goes into `config.txt`,** neither in `ur0:tai/` nor in `ux0:tai/`. So a restart always removes it;
- writes only registers from a fixed list in its code, only values from that list. It never offers "write any register" to apps; that would be a security hole;
- refuses to work if the system software is not one it was tested on, or an old value is unexpected;
- puts the old values back when the app ends, when it crashes, before standby and when it is unloaded;
- writes files only to its own folder under `ux0:data/`.

**Before every run the owner is told, in plain words:** what is read or written, what could happen, and how to get out. Never say "safe"; say what you know and what you do not.

**If something goes wrong:**
- *The picture freezes or is garbage:* hold the power button until the console is off, then start it. Registers do not survive that. The plugin was only loaded by hand, so it is gone.
- *The console seems not to start:* first check that nothing was added to the plugin configuration. Know the documented ways out **before the first run** (starting without plugins, Safe Mode) and write them down for the owner, checked against the official pages and not from memory.
- Backups before the first run: the memory card, and saves the owner cares about. No game or other app open, other plugins off, battery charged.

**A warning that must be in the README for users:** "This plugin changes settings of the graphics chip that Sony never documented. It was tested on few consoles. It can freeze the console. Use it at your own risk, do not use it on a console you cannot replace, and do not add it to the
plugin configuration unless the instructions say so."

---

## Tools and sources

- VitaSDK with its kernel headers (`psp2kern/`), its `kernel_sample`, and taiHEN (`taihen.h`, [tai.henkaku.xyz](https://tai.henkaku.xyz)). Loading a kernel module needs an app with extended permissions ("unsafe homebrew" must be allowed on the console).
- [vitaGL](https://github.com/Rinnegatamante/vitaGL) for the probe; plain GXM works too.
- Vita3K to check that the app runs. It proves nothing about the chip, and it cannot run this plugin's register access in any meaningful way.
- System software for reading: the current update from Sony's own public server. Read it, never publish it.

**Only publicly and legally available material.** No leaked Sony SDK or documents, no leaked firmware sources, no leaked PowerVR driver code. Such repositories exist on GitHub and show up in searches; do not open them, and
say so if a search result showed lines of them. Check the licence header of every file: some published PowerVR headers say "all rights reserved"; the MIT / GPL ones are enough. Reverse engineering for interoperability is fine: describe what code does, do not copy it.

Write down for every claim whether it was measured on the console, read in code, or guessed. Never claim a result on the console that the owner has not reported.

---

## If it works: what a game would see

- **A small user-mode library** next to the plugin, for example `anisoGetSupport()` (none / plugin missing / wrong system software / 2x) and `anisoEnable(on)`.
- **Off by default.** Games ask for it, and offer it as an option. The change affects the whole chip, so the plugin switches it on only while an app that asked is running.
- **A game must start and run without the plugin.** The check for it gives a clean answer: no crash, no missing-import error (weak import, or look for the module first). Without it the game uses plain trilinear filtering or a small negative LOD bias.
- **The game still sets the bits in its texture words.** The plugin only makes the chip obey them. Test what happens to other programs that have such bits set by accident.
- **vitaGL** could then report `GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT` = 2 when the plugin answers, and write the three fields when a game asks for anisotropy (`a226645` accepts only 1 and does nothing). Whether that belongs into vitaGL is its author's decision: offer a small patch, explain the plugin, accept a no.
- A game that must work for everyone, like the port this came from, cannot depend on it.

## If it does not work

Publish the result just as carefully: the table of registers, what was tried, the logs, and what stays unknown. Offer it to the HENkaku wiki if the owner agrees.

---

## Ask the owner before you start

1. Is it acceptable to load a self-written kernel plugin on your only Vita, knowing that a freeze is likely at some point and that nobody can promise more? Is there a second console, or a volunteer with one?
2. How far may it go: PC work only, reading registers, or writing them? Each needs its own yes.
3. Which system software and model do you have, and which should the plugin support?
4. May old system software (up to 2.060.011) from a third-party mirror be used for reading?
5. May the probe's code be copied from the SCP-087-B port, and under which licence will the new project be published?
6. When is it enough? Suggestion: stop after Step 2 without a hit, or after three freezes that nobody can explain.
