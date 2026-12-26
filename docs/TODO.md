# To-do

What is still planned, with the notes needed to build it. The owner's one-page overview is [OPEN_ITEMS.md](OPEN_ITEMS.md); the decisions are in
[DECISIONS.md](DECISIONS.md). Cleaned 2026-12-22 (owner): finished work was taken out. The full old text, which some decisions name by section
("Stick dead zone", "SCP sign artifacts", "M5 hook-up", ...), is in git: `git show 6378b6f:docs/TODO.md`.

## Later, each on the owner's word

1. **Full audit of the port against the original**, with the optimisation pass (in work, paused: branch `claude/audit-and-optimise`, state in its
   `docs/research/audit_2026/STATE.md`). One Ultracode run over all of `game.bb`, every finding checked by a second agent; report only.
   Known deliberate differences are the entries of DECISIONS.md, the repaired bugs (ORIGINAL_BUGS.md) and the rebalance (D-195).
2. **Saving between floors** (section below): in work, paused: branch `claude/saving-between-floors`, state in its `docs/research/SAVING_BETWEEN_FLOORS.md`. The icon is
   the turning 3D SCP emblem of D-205, not the one drawn first.
3. **Statistics screen.** The save already counts runs, deaths, the deepest floor and the endings seen (`core::SaveProgress`).
4. **Multiplayer**, two modes: original and co-op (D-204). In work, paused: branch `claude/multiplayer`, state in its `docs/research/multiplayer/STATE.md`;
   its first design knows only the original mode, so the co-op mode has to be added. The original's bugs in it (OB-008 to OB-010) are written down as repaired lines in ORIGINAL_BUGS.md.
5. **Subtitles**, EN and RU, from [VOICE_LINES.md](VOICE_LINES.md): the owner checks the lines by ear first, then one worker builds them.
6. **Logic speed-ups with identical results** (D-126): only if a slowdown is ever noticed.
7. **Shader anisotropic filtering** (D-174, Proposed): a cheap version cost 73 % more and looked bad.

## Post-port improvements over the original (owner, 2026-12-03; decide later)

**Saving progress between floors.** The original has no saves during a run (plan section 19). The owner's design:
- Save after a floor is completed (peacefully or after its encounters), in the stretch where no encounter can happen any more: the floor, the
  needed game state and the generated staircase (the whole map, so the same map comes back).
- While saving, show a save icon in a corner; at launch show a notice not to turn off the console while the icon is shown.
- Two save files written in turn, each with a sequence number, so a failed write never breaks the previous save (system save data, D-114).
- On death, delete the save at once, so closing the game during a jumpscare cannot dodge a death.
- On the next launch, load the save (Continue), then remove it.

To decide in the plan: what "no encounter can happen any more" means per floor, exactly which state is saved (random numbers, timers, enemies,
events, the balance column of D-195), where Continue appears in the menu, and that the random sequence after loading matches (D-126).

## SCP – Containment Breach: audio that starts or jumps to a given second (owner, 2026-12-08; NOT decided)

The later Containment Breach port plays some sounds and music from a given position and changes the position while they play.
Our SoLoud build (the VitaSDK package, `SOLOUD_VERSION 111`) cannot seek a streamed Ogg cheaply: `WavStream` has no Ogg seek, the
generic seek decodes from the start under the mixer lock (found in the menu-music work, D-159), and it loops only at the end.
**The audio engine may have to change for Containment Breach; nothing is decided.** Alternatives that can work on the Vita, from the
least to the most change (each needs its own decision and a console test; hard rule 6 / D-015 still allow only one audio library):
1. **Keep SoLoud, newer upstream.** Build our own SoLoud from a pinned newer upstream commit (as we do with vitaGL) and check whether its
   `WavStream` seeks Ogg through `stb_vorbis_seek` (to verify in the source; not confirmed). Smallest change if it does.
2. **Keep SoLoud, our own seekable source.** A small custom `SoLoud::AudioSource` that decodes Ogg with `stb_vorbis` (already inside
   SoLoud) using `stb_vorbis_seek_frame` / `stb_vorbis_seek`, or with libvorbisfile (`ov_pcm_seek`, VitaSDK package `libvorbis`:
   would need to be added to STACK.md), reading from the pack. Same engine, same 3D and mixing; only the streamed source is ours.
3. **Seekable formats for those sounds only.** Store the sounds that need positioning as PCM (`Wav`, exact seek, costs RAM) or split them
   at the cue points offline, if Containment Breach only jumps to a few known positions.
4. **Replace SoLoud with miniaudio** (single-file C library, Ogg via stb_vorbis, `ma_sound_seek_to_pcm_frame`, its own mixer, 3D,
   streaming). It has no Vita backend: we would write a small one on `sceAudioOut` (the same thing SoLoud's homebrew backend does).
5. **Our own mixer** on `sceAudioOut` + a Vorbis decoder with seek (stb_vorbis or libvorbisfile): full control, the most work
   (3D panning and attenuation as D-141, voices, streaming, threading of our own).
Not usable: OpenAL Soft (hard rule 6), FMOD (the original's engine; its Vita build is licensed developers only, not homebrew),
the Vita's hardware decoder `sceAudiodec` (MP3 / AAC / ATRAC9, no Vorbis: only with re-encoded assets, and still no mixer).
Recommendation when the time comes: try 1, then 2; they keep everything D-141 measured and tested.

## SCP – Containment Breach: Blitz text and number functions made 1:1 (before that port)
All differences, their size and tested replacement code: [research/BLITZ_TEXT_NUMBERS.md](research/BLITZ_TEXT_NUMBERS.md). This game reaches none with a
visible effect, so nothing changes here. First the owner runs `docs/research/blitz_text_numbers/probe.bb` once with the official Blitz3D 1.108 on Windows; then
one step corrects four functions and adds the missing ones.

## Maintenance reminders

- Each released `APP_VER` gets an entry in `sce_sys/changeinfo/changeinfo.xml` and `changeinfo_08.xml`.
- The manual's controls page (`tools/manual/en.txt`, `ru.txt`) follows D-105: update it and run `python3 tools/make_manual.py` when controls change.
- A changed picture of the walls or the sign font: `tools/render_wall_relief.py`, `tools/make_screenshots.py`, `tools/make_icon.py`.
- `reference/original` stays as it is, also the files replaced in the port (D-190, D-193).

## Closed without a change (owner, 2026-12-22)

| Item | Why |
|---|---|
| Rare 38-46 ms hitches | None noticed in dozens of tests. `boot.log` would name one (`SLOWFRAME:`, D-194) |
| 60 Hz logic under heavy load | The heaviest encounters played in both modes: never a noticeable drop |
| First boot frame at about 2 s | Accepted |
| Launch error C1-2755-9 | A deploy over the running app sometimes corrupts it; a restart of the Vita always helps. Players install cleanly |
| `deploy.cmd` / `build.cmd` from a `\\wsl.localhost\...` folder | Not worth it |
| Extended Edition's licence statement, 56 files of unknown source | Risk accepted by the owner (D-196) |
| Full playthroughs before the release (M8) | Replaced by the owner's tests of every event and both endings with the debug menu, and the simulated runs of D-195 |
