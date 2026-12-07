# assets/video

`davilkus_intro.mp4`: the Davilkus Games intro (owner's own work, supplied 2026-12-06), played at boot by the PS Vita's
hardware decoder through `sceAvPlayer` (M6 step 6.6). Encoded by `tools/video/encode_intro.sh` from
`tools/video/davilkus_intro_source.webm`: H.264 Main@3.1, 960x544 (16:9 picture with 2 black lines top and bottom),
24 fps, AAC-LC 48 kHz stereo, 6.0 s, about 0.55 MB. Re-run the script to change the encoding; do not edit the MP4.

Playback (D-154): `platform::VideoPlayer` (sceAvPlayer, hardware decoder) with the sound through the engine's mixer; the encode contract
the code relies on is 960x544 H.264 and AAC **48 kHz stereo**. The colour tags say BT.709 (limited range) because the game samples the
frames with the GXM BT.709 conversion.
