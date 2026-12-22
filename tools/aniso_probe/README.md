# Anisotropy Probe

A small developer-only app (Title ID `DAVG00092`, never shipped to players) that answers in **one run on the Vita** whether the
console's texture unit can filter anisotropically. Why it exists and what is already known:
[docs/research/ANISOTROPIC_FILTERING.md](../../docs/research/ANISOTROPIC_FILTERING.md).

It is normal user-mode homebrew: no kernel plugin, no unsafe permissions, no clock change, no register access. It writes a few
bits into the texture description of its own textures and draws. Nothing of the game is touched.

## Run it (owner)

1. Close the game and any probe, switch VitaShell USB mode on, then in the repository:
   ```bash
   ./deploy.sh --target aniso_probe --drive E:
   ```
   On Windows: `.\deploy.cmd --target aniso_probe --drive E:`. The first time it copies `E:\data\DAVG00092.vpk`: leave USB mode and
   install it with **X** in VitaShell.
2. Start **Anisotropy Probe** and wait. It works through 19 steps by itself and shows which one is running. Nothing to press.
3. Then a corridor appears, split in two: **left plain trilinear, right the variant**, starting with *HARDWARE 2X*.
   Go through the variants with **Left / Right** and give each one a verdict:

   | Button | Meaning |
   |---|---|
   | **Left / Right** | previous / next variant |
   | hold **L** | show the reference instead of the variant (quick comparison) |
   | **R** | split picture / full picture |
   | **Triangle** | sharper in the distance and clean |
   | **Square** | no difference |
   | **Circle** | blocky, shimmering or broken |
   | **Start** | exit |

   The four that matter most: *HARDWARE 2X, 4X, 8X, 16X*. The line at the top shows what the app measured itself.
4. Send back **one file**: `E:\data\DAVG00087\aniso_probe.log`. No photos are needed.

**If the app closes by itself or the screen freezes:** that is a possible result (a value the GPU does not accept). Close it, start it
again: it skips the step that failed and goes on. If the console hangs, hold the power button to restart. Please send
`aniso_probe.log` afterwards all the same. To try the skipped steps again, delete `E:\data\DAVG00087\aniso_probe.skip`.

The last four variants (*GRADIENTS*, *SHADER, 2 / 4 TAPS*) are compiled on the console and need `ur0:data/libshacccg.suprx`, like Shader
Baker. Without it they are skipped and the hardware answer is still complete: that part runs on the game's own baked
`world_ffp.bin` and `ui_2d.bin`, before anything is compiled.

## What the log says

Each variant has the four raw control words, what `sceGxmTextureValidate` says to them (only noted, not obeyed), the mip level
the unit chose for footprints of 1:1 to 16:1, the shape of the unit's filter, GPU times and a verdict:

| Verdict | Meaning |
|---|---|
| `REAL ANISOTROPIC` | a finer level only for stretched footprints, **and** several taps along the long axis |
| `FINER LEVEL, ONE TAP` | sharper but not filtered: it will shimmer |
| `ONLY A LOD BIAS` | finer for square footprints too: what D-173 already does |
| `POINT SAMPLING` | nearest-neighbour: crisp and blocky (this is what fooled earlier tests) |
| `SAME AS TRILINEAR` | the setting does nothing |
| `UNCLEAR` | none of these; the raw numbers decide |

**How it measures.** `analysis.h` draws 8 x 8 pixel cells, each with an exact footprint, and reads one pixel of each. With a texture whose
levels have different colours the pixel names the level. With a texture that is black but for one line, moving the sample point in
quarter texels draws the filter of the unit itself (the `|...|` curves in the log): one tap is one triangle, two taps are two.
`tests/test_aniso_probe.py` runs the same file on a PC against simulated texture units and checks that the look-alikes are told apart.

`SHADER` variants and the times: 12 blended full-screen layers per footprint, the middle of 7 runs, at whatever clocks the system gives a
new app (noted at the top of the log). Compare them with each other, not with the game's frame times.
