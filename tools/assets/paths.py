"""Path normalisation: Blitz path (any case, backslashes, spaces) -> packed path."""
import re

_ALLOWED = re.compile(r'^[a-z0-9_.\-]+(/[a-z0-9_.\-]+)*$')


def normalise(path):
    """Lowercase, '/' separators, spaces to '_'. Raises ValueError for unshippable names.

    The same function is applied to the names the ported game code uses (``"GFX\\pretext.ttf"``
    -> ``gfx/pretext.ttf``), so lookups are case-insensitive exactly like Windows file access.
    """
    p = path.replace('\\', '/').lower().replace(' ', '_')
    while p.startswith('./'):
        p = p[2:]
    if not _ALLOWED.match(p) or '..' in p.split('/'):
        raise ValueError(f'unshippable asset path: {path!r}')
    return p


def blitz_path(posix_path):
    """Original on-disk path ('GFX/npc/173.jpg') -> Blitz spelling ('GFX\\npc\\173.jpg')."""
    return posix_path.replace('/', '\\')


# Pack order used for sorting and reporting.
PACK_ORDER = {'menu': 0, 'game': 1, 'en': 2, 'ru': 3}
