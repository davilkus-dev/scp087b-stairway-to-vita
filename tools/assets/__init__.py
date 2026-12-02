"""Offline asset pipeline (D-013, D-107, D-121): reference/original -> packs for the VPK.

Entry point: ``python3 tools/assets`` (see ``cli.py``). Standard library plus Pillow (JPG/PNG
decoding only, D-121); ``ffmpeg`` is used by the later audio step. Format documentation:
docs/ASSETS.md.
"""

# Bump when the pack/manifest layout or any conversion changes output bytes. It is recorded in
# the manifest and is part of the build cache key (step 7).
PIPELINE_VERSION = 2   # 2: texture converter (M2 step 2)
