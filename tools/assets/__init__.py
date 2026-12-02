"""Offline asset pipeline (D-013, D-107, D-121): reference/original -> packs for the VPK.

Entry point: ``python3 tools/assets`` (see ``cli.py``). Standard library only; Pillow and
``ffmpeg`` are used by the later converter steps. Format documentation: docs/ASSETS.md.
"""

# Bump when the pack/manifest layout or any conversion changes output bytes. It is recorded in
# the manifest and is part of the build cache key (step 7).
PIPELINE_VERSION = 1
