"""Run as ``python3 tools/assets ...`` or ``python3 -m assets ...`` (with tools/ on sys.path)."""
import os
import sys

if not __package__:
    # Started as a directory: tools/assets is sys.path[0]; replace it by tools/ so the package
    # imports work and our module names cannot shadow the standard library.
    here = os.path.dirname(os.path.abspath(__file__))
    sys.path[0] = os.path.dirname(here)

from assets.cli import main  # noqa: E402

sys.exit(main())
