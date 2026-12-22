# Anisotropy Probe

A small developer-only app (Title ID `DAVG00092`, never shipped to players) that looks for a way to filter textures anisotropically on
the Vita. This is **round 2**. Round 1 showed that the plain setting does nothing for the texture kind the game uses. Why there is a second
round, and what is known: [docs/research/ANISOTROPIC_FILTERING.md](../../docs/research/ANISOTROPIC_FILTERING.md).

It is normal user-mode homebrew: no kernel plugin, no unsafe permissions, no clock change, no register access. It only changes the
descriptions of its own textures and draws. It writes to `ux0:data/DAVG00087/` and nowhere else. Nothing of the game is touched.

## Run it (owner)

1. Close the game and any probe, switch VitaShell USB mode on, then in the repository:
   ```bash
   ./deploy.sh --target aniso_probe --drive E:
   ```
   On Windows: `.\deploy.cmd --target aniso_probe --drive E:`. If the probe is not installed any more, this copies
   `E:\data\DAVG00092.vpk`: leave USB mode and install it with **X** in VitaShell.
2. Start **Anisotropy Probe** and leave it alone. It shows what it is working on. A few minutes is my estimate; it has not run on a
   console yet.
3. **If it closes by itself or freezes: close it and start it again.** It leaves out the one setting that did it and goes on where it was.
   This can happen a few times, because it tries settings nobody has documented; after four such settings it stops trying new ones.
   If the console itself hangs, hold the power button to restart it.
4. At the end there are two possibilities:
   - **"FINISHED, NOTHING FILTERS ANISOTROPICALLY"**: press **Start**.
   - **A corridor, split in two:** left ordinary filtering, right the best thing it found. Look through the variants and rate them:

   | Button | Meaning |
   |---|---|
   | **Left / Right** | previous / next variant |
   | hold **L** | show the reference instead of the variant (quick comparison) |
   | **R** | split picture / full picture |
   | **Triangle** | sharper in the distance and clean |
   | **Square** | no difference |
   | **Circle** | blocky, shimmering or broken |
   | **Start** | exit |

5. Send back **one file**: `E:\data\DAVG00087\aniso_probe.log`. No photos are needed. Please do not start the probe again before you have
   copied it: after a complete run a new start begins from zero (the old log is then kept once, as `aniso_probe.previous.log`).

The *GAME SHADER* variants are compiled on the console and need `ur0:data/libshacccg.suprx`, like Shader Baker. Without it they are left out.

## What it tries, in this order

| Part | Question | Lines in the log |
|---|---|---|
| 1 | Does the setting work for another texture kind? Eleven kinds: DXT, PVRTC, PVRTC-II, ETC1 and uncompressed, in the memory layouts "type 0", 5, tiled and linear | `KIND` |
| 2 | Does the setting reach the data the GPU reads? | `READ-BACK` |
| 3 | The same measured in full and timed, on the game's own baked shader | `VARIANT 0` to `9` |
| 4 | What do 2 and 4 lookups in the game's world shader cost (D-174)? | `VARIANT 10` to `15` |
| 5 | Only if part 1 found nothing: does any unknown bit, alone or in pairs, switch it on? About 1300 settings | `SWEEP` |

Anything that works is marked `<<<<< WORKS`.

| Verdict | Meaning |
|---|---|
| `REAL ANISOTROPIC` | a finer level only for stretched footprints, **and** several taps along the long axis |
| `FINER LEVEL, ONE TAP` | sharper but not filtered: it will shimmer |
| `ONLY A LOD BIAS` | finer for square footprints too: what D-173 already does |
| `POINT SAMPLING` | nearest-neighbour: crisp and blocky |
| `SAME AS TRILINEAR` | the setting does nothing |
| `UNCLEAR` | none of these; for ETC1 always, because its test pattern shows the level but not the taps |

## How it measures

It draws 8 x 8 pixel cells, each with an exact footprint, and reads one pixel of each. In `analysis.h` one texture names the mip level by its
colour and another is black but for one line: moving the sample point over the line in quarter texels draws the filter of the unit itself
(the `|...|` curves). `quick.h` puts both into one texture and writes the texels and the four control words itself, for every kind.
`tests/test_aniso_probe.py` runs both files on a PC against simulated texture units.

Times are 12 blended full-screen layers per footprint, the middle of 7 runs, at whatever clocks the system gives a new app. Compare them
with each other, not with the game's frame times.

Files in `ux0:data/DAVG00087/`: `aniso_probe.log`, `aniso_probe.state` (finished steps), `aniso_probe.running` (the running one). To begin from zero,
delete `aniso_probe.state` and `aniso_probe.running`.
