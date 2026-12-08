# assets/music

`menu_endless_staircase.ogg`: the music of the main menu and of the ending-2 credits, looped (owner, 2026-12-08; D-159).

- Track: **"SCP-087-B song (Endless Staircase) (extended version)"** by **Glenn Leroi** (https://www.youtube.com/@GlennLeroi),
  licensed **Creative Commons Attribution-ShareAlike 3.0** (CC BY-SA 3.0), as stated by the owner.
- Supplied by the owner as a 128 kbit/s MP3 (48 kHz stereo, 279.3 s). Re-encoded by the maintainer to match the game's music:
  Ogg Vorbis, 44.1 kHz stereo, quality 4 (about 121 kbit/s; the original game's music is Ogg Vorbis 44.1 kHz stereo at 128-192 kbit/s).
  The source's last 9.7 s were silence: trimmed to 270.6 s with a 1 s fade-out at the end.
  Command: `ffmpeg -i <source.mp3> -t 270.6 -af "afade=t=out:st=269.6:d=1.0" -ar 44100 -ac 2 -c:a libvorbis -q:a 4 -map_metadata -1 full.ogg`
- **Cut at 38.0 s** (owner, 2026-12-08): the first ~38 s of that file were a quiet hum (measured, EBU R128: short-term loudness
  about -25 LUFS from 0 to 38 s; the music rises at 38.5 s, -19.6 LUFS momentary, -20 at 40 s, -16 at 46 s, about -13 LUFS from
  56 s on). The Vorbis packets from 38.0 s on were copied into this file without re-encoding (the same audio bits; ffmpeg rebases
  the granule positions so a decoder starts at the exact sample): 232.6 s, 10,257,660 samples, 3,629,841 bytes.
  Command: `ffmpeg -ss 38.000 -i full.ogg -c:a copy -map_metadata -1 -fflags +bitexact menu_endless_staircase.ogg`
- The end keeps the 1 s fade-out; the engine crossfades each loop into the next pass (D-159), so the file is not changed for that.
