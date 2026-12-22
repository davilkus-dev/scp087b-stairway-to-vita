"""Python twin of ``src/engine/draw2d/layout.h`` and ``src/core/string_table.cpp`` (M3 step 3.5).

The two sides are written from the Blitz3D runtime source (``reference/blitz3d/bbruntime/bbgraphics.cpp``), not from
each other: ``tests/test_draw2d.py`` checks this module against hand values worked out from ``game.bb``, and a
throwaway C++ harness (not committed, D-110) compares the real header with it.
"""
GRAPHICS_WIDTH = 960
GRAPHICS_HEIGHT = 544


def text_origin(width, height, x, y, centre_x, centre_y):
    """bbText (bbgraphics.cpp:596-601): C++ int division."""
    if centre_x:
        x -= width // 2
    if centre_y:
        y -= height // 2
    return x, y


def image_origin(x, y, handle_x=0, handle_y=0):
    """bbDrawImage -> gxCanvas::blit: the handle lands on (x, y)."""
    return x - handle_x, y - handle_y


def mid_handle(width, height):
    """bbMidHandle (bbgraphics.cpp:877-881)."""
    return width // 2, height // 2


def centred_image(width, height):
    """The game's idiom, game.bb:385: (GraphicsWidth()/2)-(ImageWidth/2), (GraphicsHeight()/2)-(ImageHeight/2)."""
    return GRAPHICS_WIDTH // 2 - width // 2, GRAPHICS_HEIGHT // 2 - height // 2


def pack_color(r, g, b):
    """bbColor: (r << 16) | (g << 8) | b on 32-bit ints (no range check)."""
    return (((r & 0xFFFFFFFF) << 16) | ((g & 0xFFFFFFFF) << 8) | (b & 0xFFFFFFFF)) & 0xFFFFFFFF


def unpack_color(packed):
    return (packed >> 16) & 0xFF, (packed >> 8) & 0xFF, packed & 0xFF


GAMMA_MIN, GAMMA_MAX = 0.5, 2.5


def inverse_gamma(gamma):
    g = min(max(gamma, GAMMA_MIN), GAMMA_MAX)
    return 1.0 / g


def blur_shader_power(power):
    """EntityAlpha clamp seen by the blur sprite: 1 or more is opaque, 0 or less is skipped."""
    return min(max(power, 0.0), 1.0)


def vignette_scale(graphics_width=GRAPHICS_WIDTH, graphics_height=GRAPHICS_HEIGHT):
    """game.bb:664 on the screen's size (OB-003 repaired, D-184): Max(w / 1240.0, 1.0), Max(h / 960.0 * 0.8, 0.8). The
    original's two undeclared variables are vignette_scale(0, 0)."""
    return max(graphics_width / 1240.0, 1.0), max(graphics_height / 960.0 * 0.8, 0.8)


VIGNETTE_WIDEN = (960.0 / 544.0) / (800.0 / 600.0)


# --- the string table (src/core/string_table.cpp) ---------------------------------------------------------------
KEY_CHARS = set('abcdefghijklmnopqrstuvwxyz0123456789_.')
SYMBOL_CROSS = '\ue000'
SYMBOL_CIRCLE = '\ue001'
SYMBOL_START = '\ue002'
SYMBOL_TRIANGLE = '\ue003'
SYMBOL_SQUARE = '\ue004'
SYMBOL_SELECT = '\ue005'
SYMBOL_L = '\ue006'
SYMBOL_R = '\ue007'
SYMBOL_DPAD = '\ue008'
SYMBOL_STICK = '\ue009'
# The placeholders of src/core/string_table.cpp (M6 step 6.1). {enter} and {back} follow the system's enter button.
FIXED_PLACEHOLDERS = {'{cross}': SYMBOL_CROSS, '{circle}': SYMBOL_CIRCLE, '{start}': SYMBOL_START,
                      '{triangle}': SYMBOL_TRIANGLE, '{square}': SYMBOL_SQUARE, '{select}': SYMBOL_SELECT,
                      '{l}': SYMBOL_L, '{r}': SYMBOL_R, '{dpad}': SYMBOL_DPAD, '{stick}': SYMBOL_STICK}
PLACEHOLDERS = ('{enter}', '{back}') + tuple(FIXED_PLACEHOLDERS)


class StringTableError(Exception):
    def __init__(self, status, line):
        super().__init__(f'{status} at line {line}')
        self.status = status
        self.line = line


def parse_table(data, enter=SYMBOL_CROSS, start=SYMBOL_START):
    """Returns {key: text} with the placeholders replaced ({enter} by ``enter``, {back} by the other button of the Cross /
    Circle pair, {start} by ``start``, the others by their symbols); raises StringTableError with the status names of
    the C++ enum."""
    if data.startswith(b'\xef\xbb\xbf'):
        data = data[3:]
    entries = {}
    lines = {}
    for number, raw in enumerate(data.split(b'\n'), 1):
        if number == len(data.split(b'\n')) and raw == b'':
            break                                      # nothing after the last newline
        text_bytes = raw.strip(b' \t\r')
        if not text_bytes or text_bytes.startswith(b'#'):
            continue
        if b'=' not in text_bytes:
            raise StringTableError('MissingEquals', number)
        key, _, value = text_bytes.partition(b'=')
        key = key.strip(b' \t\r').decode('ascii', 'replace')
        if not key or any(c not in KEY_CHARS for c in key):
            raise StringTableError('BadKey', number)
        try:
            value = value.strip(b' \t\r').decode('utf-8')
        except UnicodeDecodeError:
            raise StringTableError('NotUtf8', number) from None
        i = 0
        while True:
            i = value.find('{', i)
            if i < 0:
                break
            for name in PLACEHOLDERS:
                if value.startswith(name, i):
                    i += len(name)
                    break
            else:
                raise StringTableError('BadPlaceholder', number)
        if key in entries:
            raise StringTableError('DuplicateKey', max(number, lines[key]))
        entries[key] = value
        lines[key] = number
    back = SYMBOL_CROSS if enter == SYMBOL_CIRCLE else SYMBOL_CIRCLE
    out = {}
    for k, v in entries.items():
        v = v.replace('{enter}', enter).replace('{back}', back).replace('{start}', start)
        for name, symbol in FIXED_PLACEHOLDERS.items():
            if name != '{start}':
                v = v.replace(name, symbol)
        out[k] = v
    return out
