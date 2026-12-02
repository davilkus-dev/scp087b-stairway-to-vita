"""How the original game uses every shipped .jpg/.png: 3D texture or 2D image, with which flags.

Nothing here is guessed. The sources are

* ``LoadTexture`` / ``LoadImage`` call sites in ``game.bb`` (the flags argument is read from
  the source line; ``server.bb`` is the multiplayer server and is not ported, D-104);
* textures named by the models the code loads: ``.x`` brush textures use flags 0
  (``loader_x.cpp:138``), ``.b3d`` textures carry their own flags (``loader_b3d.cpp:92-106``,
  read from the ``TEXS`` chunk below);
* ``ScaleImage(img, GraphicsWidth() / W, GraphicsHeight() / H)`` calls: those images are
  scaled to the whole screen at run time, so they are stored at Vita screen size.

``effective_flags`` is what Blitz3D does with the flags before it creates the texture.
"""
import re
import struct
import sys
from collections import namedtuple
from pathlib import Path

from . import paths

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from asset_inventory import strip_comment  # noqa: E402

# Texture flag bits (gxruntime/gxcanvas.h:60-69)
TEX_RGB, TEX_ALPHA, TEX_MASK, TEX_MIPMAP, TEX_CLAMPU, TEX_CLAMPV = 1, 2, 4, 8, 16, 32
SUPPORTED_FLAGS = 0x3F

# Vita screen size used for the images the original scales to the full screen (plan 12.1).
SCREEN_SIZE = (960, 540)

Use = namedtuple('Use', 'kind file flags where')
# kind: 'texture' (LoadTexture or a model brush) or 'image' (LoadImage)
# file: original on-disk spelling, e.g. 'GFX/npc/173.jpg'
# flags: effective Blitz texture flags (textures) or 0 (images)
# where: human readable call site, e.g. 'game.bb:626 LoadTexture'


def effective_flags(flags):
    """Flags Blitz3D really creates a texture with.

    ``blitz3d_open`` installs a texture filter for every file name with RGB|MIPMAP
    (bbblitz3d.cpp:1938) and ``Texture::Texture`` ORs it in (texture.cpp:79-83, filterFile at
    :21-30), so LoadTexture(f), LoadTexture(f, 1) and a model brush (flags 0) are the same
    texture (flags 9). The mask flag implies RGB|ALPHA (texture.cpp:81). Only the flags the game
    uses are supported; anything else raises ValueError so it cannot slip through unnoticed.
    """
    f = (flags & 0xFFFF) | TEX_RGB | TEX_MIPMAP
    if f & TEX_MASK:
        f |= TEX_RGB | TEX_ALPHA
    if f & ~SUPPORTED_FLAGS:
        raise ValueError(f'unsupported texture flags {flags}')
    return f


def entry_path(file, kind, flags):
    """Packed path of a converted entry: ``gfx/npc/173.jpg.t9`` or ``gfx/intro1.jpg.img``."""
    base = paths.normalise(file)
    return f'{base}.t{flags}' if kind == 'texture' else f'{base}.img'


def _split_args(text):
    """Split the argument list that starts right after an opening parenthesis."""
    args, depth, quote, cur = [], 0, False, []
    for ch in text:
        if quote:
            cur.append(ch)
            quote = ch != '"'
        elif ch == '"':
            quote = True
            cur.append(ch)
        elif ch in '(':
            depth += 1
            cur.append(ch)
        elif ch == ')':
            if depth == 0:
                args.append(''.join(cur).strip())
                return args
            depth -= 1
            cur.append(ch)
        elif ch == ',' and depth == 0:
            args.append(''.join(cur).strip())
            cur = []
        else:
            cur.append(ch)
    raise ValueError('unbalanced parentheses')


def _call_args(line, command):
    m = re.search(r'\b' + command + r'\s*\(', line, re.I)
    return _split_args(line[m.end():]) if m else None


def _eval_flags(expr, where):
    expr = expr.strip()
    if not re.fullmatch(r'\d+(\s*\+\s*\d+)*', expr):
        raise ValueError(f'{where}: texture flags {expr!r} are not a constant sum')
    return sum(int(x) for x in expr.split('+'))


def b3d_texture_flags(path):
    """Flags (``flags & 0xffff``, loader_b3d.cpp:103) of every TEXS entry of a .b3d file,
    keyed by lower-case base name."""
    b = Path(path).read_bytes()
    if b[:4] != b'BB3D':
        raise ValueError(f'{path}: not a b3d file')
    out = {}
    end = 8 + struct.unpack_from('<I', b, 4)[0]
    o = 12
    while o + 8 <= end:
        tag, size = b[o:o + 4], struct.unpack_from('<I', b, o + 4)[0]
        if tag == b'TEXS':
            p, stop = o + 8, o + 8 + size
            while p < stop:
                z = b.index(b'\0', p)
                name = b[p:z].decode('cp1252').replace('\\', '/').rsplit('/', 1)[-1]
                flags = struct.unpack_from('<i', b, z + 1)[0]
                p = z + 1 + 8 + 20       # flags, blend, pos[2], scale[2], rotation
                out[name.lower()] = flags & 0xFFFF
        o += 8 + size
    return out


def collect(game_dir, inventory):
    """Return ({file: [Use]}, {file: (w, h)}) for every texture/image the original uses.

    ``inventory`` is the result of ``asset_inventory.analyse``. The second dict lists the
    images the code ScaleImage()s to the screen; their value is the Vita size to store.
    """
    game_dir = Path(game_dir)
    text = (game_dir / 'source/game.bb').read_bytes().decode('cp1252').splitlines()
    uses, screen = {}, {}
    ext = ('.jpg', '.png')
    image_vars = {}                       # variable name -> matched files
    for ref in inventory['references']:
        if ref['source'] != 'game.bb' or ref['loader'] not in (
                'LoadTexture', 'LoadAnimTexture', 'LoadImage', 'LoadAnimImage'):
            continue
        files = [f for f in ref['matches'] if f.lower().endswith(ext)]
        if not files:
            continue
        line = strip_comment(text[ref['line'] - 1])
        where = f"game.bb:{ref['line']}"
        loader = ref['loader']
        if loader.startswith('LoadAnim'):
            raise ValueError(f'{where}: {loader} is not supported by the texture converter')
        args = _call_args(line, loader)
        if loader == 'LoadTexture':
            if len(args) > 2:
                raise ValueError(f'{where}: unexpected LoadTexture arguments')
            flags = effective_flags(_eval_flags(args[1], where) if len(args) == 2 else 1)
            kind = 'texture'
        else:
            if len(args) != 1:
                raise ValueError(f'{where}: unexpected LoadImage arguments')
            flags, kind = 0, 'image'
            m = re.match(r'\s*(?:Global\s+|Local\s+)?(\w+)\s*(?:\([^)]*\))?\s*=', line, re.I)
            if m:
                image_vars.setdefault(m.group(1).lower(), set()).update(files)
        for f in files:
            uses.setdefault(f, []).append(Use(kind, f, flags, f'{where} {loader}'))
    for no, raw in enumerate(text, 1):
        line = strip_comment(raw)
        m = re.search(r'\bScaleImage\s*\(\s*(\w+)\s*(?:\([^)]*\))?\s*,\s*GraphicsWidth\(\)\s*/'
                      r'\s*[\d.]+\s*,\s*GraphicsHeight\(\)\s*/\s*[\d.]+\s*\)', line, re.I)
        if m:
            for f in image_vars.get(m.group(1).lower(), ()):
                screen[f] = SCREEN_SIZE
    # Textures named by the models the code loads.
    b3d_flags = {}
    for mt in inventory['model_textures']:
        if not mt['match'] or not mt['match'].lower().endswith(ext):
            continue
        model = mt['model']
        if model.lower().endswith('.x'):
            raw_flags = 0                                   # loader_x.cpp:138
        elif model.lower().endswith('.b3d'):
            if model not in b3d_flags:
                b3d_flags[model] = b3d_texture_flags(game_dir / model)
            try:
                raw_flags = b3d_flags[model][mt['texture'].lower()]
            except KeyError:
                raise ValueError(f"{model}: no TEXS entry for {mt['texture']}") from None
        else:
            raise ValueError(f'{model}: model format not supported for textures')
        f = mt['match']
        where = ('.x brush texture' if model.lower().endswith('.x')
                 else f"{model.rsplit('/', 1)[-1]} brush texture")
        use = Use('texture', f, effective_flags(raw_flags), where)
        if use not in uses.get(f, ()):
            uses.setdefault(f, []).append(use)
    return uses, screen
