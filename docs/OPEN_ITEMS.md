# Open items: the owner's overview

A short, plain list of what is still open. The notes needed to build an item are in [TODO.md](TODO.md). Updated 2026-12-22: everything finished
was taken out (the old list with every fixed item: `git show 6378b6f:docs/OPEN_ITEMS.md`; other files name its items as "A1", "C3" and so on).

## Where we are

- **Released:** 1.0.0 (tag `v1.0.0`). **Next release:** in preparation, everything merged to `main` since then.
- **No known bug is open** in the port. The original's bugs are repaired ([ORIGINAL_BUGS.md](ORIGINAL_BUGS.md)); the rebalance is in (D-195).

## Under way

1. **Release work:** version number, changelog, release notes, final VPK. Install the new VPK once over the old version and check that the
   progress survives. For the notes: "Install the new version over the old one. Deleting the game's bubble deletes your progress."
2. **Blitz string and number functions:** research into every difference and how to make them 1:1.
3. **Small code cleanup:** the unused sensitivity input and texts.
4. **Subtitles:** you check the voice lines by ear, then a worker builds them.

## Later, when you say so

1. Full audit of the port against the original (report only).
2. Saving between floors, with a save icon; deleted when you die.
3. Statistics screen.
4. Multiplayer.
5. Turning CI for pull requests on again.

## Ideas for after this game

- SCP - Containment Breach needs audio that can start at a given second: five options in TODO.md, nothing decided.
- Anisotropic filtering with a kernel plugin, as a separate project: [the starting prompt](research/ANISO_KERNEL_PLUGIN_PROMPT.md).

## Closed by you on 2026-12-22

Rare hitches, the 60 Hz logic under load, the 2 s first frame, launch error C1-2755-9, `deploy.cmd` / `build.cmd` from a network folder, the
Extended Edition's licence statement and the 56 files of unknown source (accepted risk, D-196), the full playthroughs of M8, and every entry of
[PENDING_REVIEW.md](PENDING_REVIEW.md). The reasons are at the end of TODO.md.
