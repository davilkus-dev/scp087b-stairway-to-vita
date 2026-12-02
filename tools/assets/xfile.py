"""Reader for DirectX text ``.x`` files: tokens and an object tree, nothing else.

Blitz3D's ``loader_x.cpp`` does not parse the file itself: it asks Microsoft's DXFile
library (``DirectXFileCreate``, ``RegisterTemplates(D3DRM_XTEMPLATES)``, ``CreateEnumObject``;
``loader_x.cpp:332-370``) for objects and reads their data as one flat binary block
(``GetData``). This module reproduces what the game's files need from that layer and nothing
more:

* the header ``xof 0302txt 0032`` (text format),
* ``template`` definitions (skipped; they only matter for the skinning data of ``radio.x`` and
  ``spider.x`` that ``loader_x.cpp`` never reads),
* ``Type [name] { ... }`` objects with their data members as a flat list of numbers and
  strings, and child objects,
* ``{ name }`` references to an object defined elsewhere (``loader_x.cpp:165-175``),
* ``//`` and ``#`` comments.

Separators (``;`` and ``,``) are not interpreted: each data member of an object is a number or
a string, the layout is known from the template, and the loader code in ``mesh.py`` checks
every count it reads. A DeleD ``;;,`` typo therefore costs nothing here (the web port had to
rewrite it for assimp, ``reference/web-port/tools/legacy_models.py:34``); a file whose counts
do not match is an error.

Numbers keep the text they were written with until a consumer asks for a type.
"""
import re
import struct
from collections import namedtuple


class XError(ValueError):
    pass


# data: list of float|int|str (numbers are Python numbers: ints where written without '.' or
# exponent); children: list of XObject or XRef.
XObject = namedtuple('XObject', 'type name data children line')
XRef = namedtuple('XRef', 'name line')

_TOKEN = re.compile(r'''
    (?P<ws>[ \t\r\n\x1a]+)
  | (?P<comment>//[^\n]*|\#[^\n]*)
  | (?P<string>"[^"]*")
  | (?P<sep>[;,])
  | (?P<open>\{)
  | (?P<close>\})
  | (?P<word>[^\s;,{}"]+)
''', re.X)

_INT = re.compile(r'^[+-]?\d+$')
_FLOAT = re.compile(r'^[+-]?(\d+\.?\d*|\.\d+)([eE][+-]?\d+)?$')


def f32(x):
    """Round a Python float to IEEE single precision (what Blitz3D stores)."""
    try:
        return struct.unpack('<f', struct.pack('<f', x))[0]
    except OverflowError as exc:
        raise XError(f'value {x!r} does not fit a 32-bit float') from exc


def tokenize(text):
    """Yield (kind, value, line) tokens; kinds: string, sep, open, close, word."""
    pos, line = 0, 1
    while pos < len(text):
        m = _TOKEN.match(text, pos)
        if not m:
            raise XError(f'line {line}: unexpected character {text[pos]!r}')
        kind = m.lastgroup
        raw = m.group()
        if kind not in ('ws', 'comment'):
            yield kind, raw, line
        line += raw.count('\n')
        pos = m.end()


def _number(word):
    if _INT.match(word):
        return int(word)
    if _FLOAT.match(word):
        return float(word)
    return None


def parse(data):
    """Parse the bytes of a text .x file. Returns the list of top-level objects and references
    (templates are dropped). Raises XError for anything that is not a text .x file."""
    if len(data) < 16 or data[:4] != b'xof ':
        raise XError('not a DirectX .x file (no "xof " magic)')
    if data[8:12] != b'txt ':
        raise XError(f'only the text format is supported, got {data[8:12]!r}')
    if data[4:8] not in (b'0302', b'0303'):
        raise XError(f'unsupported .x version {data[4:8]!r}')
    text = data[16:].decode('cp1252')
    toks = list(tokenize(text))
    i = 0

    def skip_braces(i):
        """toks[i] is '{': return the index after its matching '}'."""
        depth = 0
        while i < len(toks):
            kind = toks[i][0]
            if kind == 'open':
                depth += 1
            elif kind == 'close':
                depth -= 1
                if depth == 0:
                    return i + 1
            i += 1
        raise XError('unbalanced braces')

    def body(i, owner_line):
        """Parse tokens after '{' up to the matching '}'. Returns (data, children, next i)."""
        out, kids = [], []
        while True:
            if i >= len(toks):
                raise XError(f'line {owner_line}: object is never closed')
            kind, val, line = toks[i]
            if kind == 'close':
                return out, kids, i + 1
            if kind == 'sep':
                i += 1
            elif kind == 'string':
                out.append(val[1:-1])
                i += 1
            elif kind == 'open':               # reference: { name } or { name <guid> }
                j = i + 1
                words = []
                while toks[j][0] != 'close':
                    if toks[j][0] != 'word':
                        raise XError(f'line {line}: malformed reference')
                    words.append(toks[j][1])
                    j += 1
                names = [w for w in words if not w.startswith('<')]
                kids.append(XRef(' '.join(names), line))
                i = j + 1
            else:                               # word: a number, or the type of a child object
                n = _number(val)
                if n is not None:
                    out.append(n)
                    i += 1
                    continue
                j = i + 1
                words = [val]
                while toks[j][0] == 'word' and _number(toks[j][1]) is None:
                    words.append(toks[j][1])
                    j += 1
                if toks[j][0] != 'open':
                    raise XError(f'line {line}: unexpected word {val!r}')
                d, c, i = body(j + 1, line)
                kids.append(XObject(words[0], ' '.join(words[1:]), d, c, line))

    objs = []
    while i < len(toks):
        kind, val, line = toks[i]
        if kind == 'sep':
            i += 1
            continue
        if kind != 'word':
            raise XError(f'line {line}: unexpected token {val!r} at top level')
        j = i + 1
        words = [val]
        while j < len(toks) and toks[j][0] == 'word':
            words.append(toks[j][1])
            j += 1
        if j >= len(toks) or toks[j][0] != 'open':
            raise XError(f'line {line}: unexpected word {val!r} at top level')
        if words[0] == 'template':
            i = skip_braces(j)
            continue
        d, c, i = body(j + 1, line)
        objs.append(XObject(words[0], ' '.join(words[1:]), d, c, line))
    return objs
