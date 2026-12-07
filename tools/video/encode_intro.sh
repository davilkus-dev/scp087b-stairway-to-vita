#!/usr/bin/env bash
# Re-encode the Davilkus Games intro for the PS Vita's hardware decoder (sceAvPlayer, D-154).
# Source: tools/video/davilkus_intro_source.webm (owner's file, VP8 1920x1080 24 fps + Vorbis, 6.0 s).
# Output: assets/video/davilkus_intro.mp4: H.264 Main profile level 3.1, yuv420p, 960x544 (the 16:9 picture
# scaled to 960x540 and centred with 2 black lines top and bottom: width and height multiples of 16),
# 24 fps, closed GOP, AAC-LC 48 kHz stereo 128 kbit/s, MP4 with the index at the front.
# M6 step 6.6: the colour matrix is now stated. The source is BT.709 (limited range) and the scale filter moves the values unchanged, but
# the first encode left the stream tagged BT.470bg for the matrix. The game shows the decoded frames through the GXM texture format
# YVU420P2_CSC1 (BT.709), so the file now says BT.709 everywhere (matrix, primaries, transfer, range tv). The pixels are the same.
set -euo pipefail
cd "$(dirname -- "${BASH_SOURCE[0]}")/../.."
ffmpeg -hide_banner -y -i tools/video/davilkus_intro_source.webm \
  -vf "scale=960:540:flags=lanczos:in_color_matrix=bt709:out_color_matrix=bt709,pad=960:544:0:2:black,format=yuv420p" \
  -c:v libx264 -profile:v main -level:v 3.1 -preset slow -crf 18 -r 24 -g 48 -bf 2 \
  -colorspace bt709 -color_primaries bt709 -color_trc bt709 -color_range tv -x264-params "open-gop=0" -movflags +faststart \
  -c:a aac -b:a 128k -ar 48000 -ac 2 \
  -map_metadata -1 assets/video/davilkus_intro.mp4
