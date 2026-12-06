#!/usr/bin/env bash
# Re-encode the Davilkus Games intro for the PS Vita's hardware decoder (sceAvPlayer, D-154).
# Source: tools/video/davilkus_intro_source.webm (owner's file, VP8 1920x1080 24 fps + Vorbis, 6.0 s).
# Output: assets/video/davilkus_intro.mp4: H.264 Main profile level 3.1, yuv420p, 960x544 (the 16:9 picture
# scaled to 960x540 and centred with 2 black lines top and bottom: width and height multiples of 16),
# 24 fps, closed GOP, AAC-LC 48 kHz stereo 128 kbit/s, MP4 with the index at the front.
set -euo pipefail
cd "$(dirname -- "${BASH_SOURCE[0]}")/../.."
ffmpeg -hide_banner -y -i tools/video/davilkus_intro_source.webm \
  -vf "scale=960:540:flags=lanczos,pad=960:544:0:2:black,format=yuv420p" \
  -c:v libx264 -profile:v main -level:v 3.1 -preset slow -crf 18 -r 24 -g 48 -bf 2 \
  -x264-params "open-gop=0" -movflags +faststart \
  -c:a aac -b:a 128k -ar 48000 -ac 2 \
  -map_metadata -1 assets/video/davilkus_intro.mp4
