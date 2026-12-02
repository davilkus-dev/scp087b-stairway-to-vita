"""Run as ``python3 tools/assets ...`` or ``python3 -m assets ...`` (with tools/ on sys.path)."""
import os
import sys

if not __package__:
    # Started as a directory: tools/assets is sys.path[0]; replace it by tools/ so the package
    # imports work and our module names cannot shadow the standard library.
    here = os.path.dirname(os.path.abspath(__file__))
    sys.path[0] = os.path.dirname(here)

try:
    from assets.cli import main  # noqa: E402
except ModuleNotFoundError as exc:
    if exc.name != 'PIL':
        raise
    # No fallback (D-015): the converters need Pillow to decode JPG/PNG and rasterise glyphs.
    sys.exit('[ERROR] Pillow is required by the asset pipeline and was not found. '
             'Ubuntu/WSL: sudo apt install python3-pil')

# The guard matters: converter worker processes may import this module again.
if __name__ == '__main__':
    sys.exit(main())
