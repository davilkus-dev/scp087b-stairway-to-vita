"""Offline asset pipeline (D-013, D-107, D-121): reference/original -> packs for the VPK.

Entry point: ``python3 tools/assets`` (see ``cli.py``). Standard library plus Pillow (JPG/PNG
decoding only, D-121) and the ``ffmpeg`` / ``ffprobe`` commands (decoding Ogg Vorbis, D-121).
Format documentation: docs/ASSETS.md.
"""

# Bump when the pack/manifest layout or any conversion changes output bytes. It is recorded in
# the manifest and is part of the build cache key (step 7).
PIPELINE_VERSION = 8   # 2: texture converter (M2 step 2); 3: audio converter, glimpse4 512x512 (step 3);
                       # 4: mesh converter (step 4); 5: mesh version 2, skinned mesh (step 5);
                       # 6: font converter, entry type 5 (step 6);
                       # 7: shared logo, the scp.jpg label covered, one logo in game.pak (M4 step 4.2, D-140)
                       # 8: the two normal maps with mips that stay centred on zero slope (D-188)
