# Open items: the owner's overview

A short, plain list of what is still open. The notes needed to build an item are in [TODO.md](TODO.md). Updated 2026-12-22: everything finished
was taken out (the old list with every fixed item: `git show 6378b6f:docs/OPEN_ITEMS.md`; other files name its items as "A1", "C3" and so on).

## Where we are

- **Released:** 1.1.0, Extended Edition+ (tag `v1.1.0`, 2026-12-22, everything merged to `main` until then); before it 1.0.0.
- **No known bug is open** in the port. The original's bugs are repaired ([ORIGINAL_BUGS.md](ORIGINAL_BUGS.md)); the rebalance is in (D-195).

## Under way

1. **Subtitles** (next version): you check the voice lines by ear, then a worker builds them.
2. **Optional:** run `docs/research/blitz_text_numbers/probe.bb` once in Blitz3D 1.108 on Windows; it only matters for Containment Breach.

## Later, when you say so

1. **Paused, continue on "resume":** saving between floors (turning 3D SCP emblem as the icon, D-205); the audit with the optimisation pass;
   multiplayer with two modes, original and co-op (D-204).
2. Statistics screen.
3. Turning CI for pull requests on again.

## Ideas for after this game

- SCP - Containment Breach needs audio that can start at a given second: five options in TODO.md, nothing decided.
- Anisotropic filtering with a kernel plugin, as a separate project: [the starting prompt](research/ANISO_KERNEL_PLUGIN_PROMPT.md).

## Closed by you on 2026-12-22

Rare hitches, the 60 Hz logic under load, the 2 s first frame, launch error C1-2755-9, `deploy.cmd` / `build.cmd` from a network folder, the
Extended Edition's licence statement and the 56 files of unknown source (accepted risk, D-196), the full playthroughs of M8, and every entry of
[PENDING_REVIEW.md](PENDING_REVIEW.md). The reasons are at the end of TODO.md.
