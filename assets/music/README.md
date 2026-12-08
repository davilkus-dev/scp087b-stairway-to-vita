# assets/music

`menu_endless_staircase.ogg`: the main menu music, looped (owner, 2026-12-08).

- Track: **"SCP-087-B song (Endless Staircase) (extended version)"** by **Glenn Leroi** (https://www.youtube.com/@GlennLeroi),
  licensed **Creative Commons Attribution-ShareAlike 3.0** (CC BY-SA 3.0), as stated by the owner.
- Supplied by the owner as a 128 kbit/s MP3 (48 kHz stereo, 279.3 s). Re-encoded by the maintainer to match the game's music:
  Ogg Vorbis, 44.1 kHz stereo, quality 4 (about 121 kbit/s; the original game's music is Ogg Vorbis 44.1 kHz stereo at 128-192 kbit/s).
  The source's last 9.7 s were silence: trimmed to 270.6 s with a 1 s fade-out at the end so the loop does not sit in silence.
- Command: `ffmpeg -i <source.mp3> -t 270.6 -af "afade=t=out:st=269.6:d=1.0" -ar 44100 -ac 2 -c:a libvorbis -q:a 4 -map_metadata -1 menu_endless_staircase.ogg`
