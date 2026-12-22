# assets/sfx

Sounds of the port that replace an original in the asset packs (`tools/assets/port_sounds.py`). The VPK does not carry them a second time
(`CMakeLists.txt` leaves this folder out).

`radio_music.ogg`: the song of the broken-room radio, in `game.pak` as `sfx/radio/radiomusic.ogg.3d` (D-190).

- Track: **"Your Call"** by **Kevin MacLeod** (incompetech.com), ISRC USUAN1500010, licensed under **Creative Commons: By Attribution 4.0**
  (https://creativecommons.org/licenses/by/4.0/), as the licence page of the site states (read 2026-12-22:
  https://incompetech.com/music/royalty-free/licenses/).
- **Edited:** played 0.25 % slower, compressed, softly clipped, band-limited like a small radio; generated static before and after it and a noise
  burst at its end. Nothing in it comes from the original game's file.
- Made by `python3 tools/make_radio_song.py "Your Call.mp3"`; the script names the download and checks its SHA-256.
- Ogg Vorbis, 22.05 kHz stereo, 250.07 s, 1,591,871 bytes.
