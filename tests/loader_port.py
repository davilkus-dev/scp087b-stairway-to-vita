"""Python port of the M3 step 3.2 entry decoders and GPU size rules (no PC build, D-110).

It repeats, rule for rule and in the same order, src/engine/assets/{texture,mesh,font}_entry.cpp and
src/engine/render/gpu_sizes.h. The C++ is never run on a host; tests/test_loader_port.py runs this
port over the real packs and over damaged entries, and checks that the names, constants and texts
here match the C++ files, so a change in one without the other fails a test.

``parse_*`` return ``(status, info)``: ``status`` is a name of ``STATUS`` (the order of
src/engine/assets/entry_status.h), ``info`` a dict (None unless status is 'Ok').
"""
import struct
from collections import namedtuple

STATUS = ['Ok', 'TooShort', 'BadMagic', 'BadVersion', 'BadFormat', 'BadReserved', 'BadFlags',
          'BadDimensions', 'BadMipCount', 'BadSize', 'BadHeader', 'BadTable', 'BadBlock',
          'BadReference']

Entry = namedtuple('Entry', 'meta0 meta1')   # the TOC fields the decoders need

# --- texture ---------------------------------------------------------------------------------------
TEXTURE_HEADER = 16
MAX_TEXTURE_SIZE = 4096
MAX_MIP_LEVELS = 13
FLAG_COLOR, FLAG_ALPHA, FLAG_MASK, FLAG_MIPS, FLAG_CLAMP_U, FLAG_CLAMP_V, FLAG_IMAGE2D = (
    1, 2, 4, 8, 16, 32, 0x8000)
FORMAT_DXT1, FORMAT_DXT1_ALPHA, FORMAT_DXT5 = 0, 1, 2


def block_bytes(fmt):
    return 16 if fmt == FORMAT_DXT5 else 8


def level_bytes(fmt, w, h):
    return ((w + 3) // 4) * ((h + 3) // 4) * block_bytes(fmt)


def mip_chain_length(w, h):
    n = 1
    while w > 1 or h > 1:
        w, h = max(1, w // 2), max(1, h // 2)
        n += 1
    return n


def is_pot(v):
    return v != 0 and (v & (v - 1)) == 0


def parse_texture(entry, data):
    if len(data) < TEXTURE_HEADER:
        return 'TooShort', None
    fmt, mips, flags = data[0], data[1], struct.unpack_from('<H', data, 2)[0]
    if fmt > FORMAT_DXT5:
        return 'BadFormat', None
    if any(data[8:TEXTURE_HEADER]):
        return 'BadReserved', None
    known = FLAG_COLOR | FLAG_ALPHA | FLAG_MASK | FLAG_MIPS | FLAG_CLAMP_U | FLAG_CLAMP_V | FLAG_IMAGE2D
    if flags & ~known:
        return 'BadFlags', None
    image2d = bool(flags & FLAG_IMAGE2D)
    if image2d and flags & FLAG_MIPS:
        return 'BadFlags', None
    w, h = entry.meta0, entry.meta1
    if w == 0 or h == 0 or w > MAX_TEXTURE_SIZE or h > MAX_TEXTURE_SIZE:
        return 'BadDimensions', None
    if mips == 0 or mips > mip_chain_length(w, h) or (image2d and mips != 1):
        return 'BadMipCount', None
    if mips > 1 and (not is_pot(w) or not is_pot(h)):
        return 'BadDimensions', None
    src_w, src_h = struct.unpack_from('<HH', data, 4)
    levels, offset, lw, lh = [], TEXTURE_HEADER, w, h
    for _ in range(mips):
        size = level_bytes(fmt, lw, lh)
        levels.append({'width': lw, 'height': lh, 'offset': offset, 'size': size})
        offset += size
        lw, lh = max(1, lw // 2), max(1, lh // 2)
    if offset != len(data):
        return 'BadSize', None
    return 'Ok', {'format': fmt, 'mips': mips, 'flags': flags, 'width': w, 'height': h,
                  'source_width': src_w, 'source_height': src_h, 'levels': levels,
                  'image2d': image2d}


# --- GPU sizes (render/gpu_sizes.h) ----------------------------------------------------------------
def nearest_po2(v):
    r = 1
    while r < v:
        r <<= 1
    return r


def dxt_texture_gpu_bytes(width, height, block, levels):
    w, h, total = nearest_po2(width), nearest_po2(height), 0
    for _ in range(levels):
        total += ((w + 3) // 4) * ((h + 3) // 4) * block
        w, h = max(1, w // 2), max(1, h // 2)
    return total


def a8_texture_gpu_bytes(width, height, levels):
    total = 0
    for _ in range(levels):
        total += ((width + 7) // 8 * 8) * height
        width, height = max(1, width // 2), max(1, height // 2)
    return total


# --- mesh --------------------------------------------------------------------------------------------
MESH_HEADER, MESH_NODE, MESH_SURFACE, SKIN_HEADER, SKIN_OBJECT = 48, 52, 56, 32, 76
MESH_MAX_TEXTURES, MESH_MAX_SURFACE_VERTICES = 2, 65535
V_COLORS, V_UV1, V_SKIN = 1, 2, 4
TEX_UV1 = 1
MAX_BRUSH_BLEND = 5


def vertex_stride(flags):
    return 20 + (4 if flags & V_COLORS else 0) + (8 if flags & V_UV1 else 0) + (8 if flags & V_SKIN else 0)


def _pad4(v):
    return (v + 3) & ~3


def parse_mesh(entry, data):
    size = len(data)
    if size < MESH_HEADER:
        return 'TooShort', None
    if data[:4] != b'VMSH':
        return 'BadMagic', None
    if struct.unpack_from('<H', data, 4)[0] != 2:
        return 'BadVersion', None
    (load_kind, node_count, surface_count, vertex_count, triangle_count, node_off, surface_off,
     string_off, string_size, data_off, total, skin_off) = struct.unpack_from('<HHHIIIIIIIII', data, 6)
    if load_kind > 1 or node_count < 1 or (load_kind == 0 and node_count != 1):
        return 'BadHeader', None
    if total != size:
        return 'BadSize', None
    surface_table_end = surface_off + surface_count * MESH_SURFACE
    if (node_off != MESH_HEADER or surface_off != MESH_HEADER + node_count * MESH_NODE
            or string_off != surface_table_end):
        return 'BadTable', None
    if string_off + string_size > size:
        return 'BadTable', None
    skin_at = string_off + _pad4(string_size)
    if (skin_off != 0 and skin_off != skin_at) or (skin_off != 0 and load_kind != 1) or data_off > total:
        return 'BadHeader', None
    skin = None
    if skin_off != 0:
        if skin_off + SKIN_HEADER > size:
            return 'BadBlock', None
        objects, frames = struct.unpack_from('<II', data, skin_off)
        pos_keys, scale_keys, rot_keys = struct.unpack_from('<III', data, skin_off + 16)
        skin_size = SKIN_HEADER + objects * SKIN_OBJECT + pos_keys * 16 + scale_keys * 16 + rot_keys * 20
        if skin_off + skin_size != data_off:
            return 'BadBlock', None
        skin = {'offset': skin_off, 'size': skin_size, 'objects': objects, 'frames': frames,
                'position_keys': pos_keys, 'scale_keys': scale_keys, 'rotation_keys': rot_keys}
    elif data_off != skin_at:
        return 'BadHeader', None
    if entry.meta0 != vertex_count or entry.meta1 != triangle_count:
        return 'BadHeader', None

    nodes, covered = [], 0
    for i in range(node_count):
        parent, first, count, name_len, name_off = struct.unpack_from('<hHHHI', data, node_off + i * MESH_NODE)
        if (i == 0 and parent != -1) or parent < -1 or parent >= i:
            return 'BadTable', None
        if first != covered:
            return 'BadTable', None
        covered += count
        if name_off + name_len > string_size:
            return 'BadReference', None
        nodes.append({'parent': parent, 'first': first, 'count': count,
                      'name': data[string_off + name_off:string_off + name_off + name_len].decode('latin-1')})
    if covered != surface_count:
        return 'BadTable', None

    cursor, vsum, tsum, surfaces = data_off, 0, 0, []
    for i in range(surface_count):
        base = surface_off + i * MESH_SURFACE
        v_count, t_count, v_off, i_off = struct.unpack_from('<IIII', data, base)
        color = tuple(data[base + 16:base + 20])
        blend, vflags, fx, tex_count = data[base + 20], data[base + 21], struct.unpack_from('<H', data, base + 22)[0], data[base + 24]
        textures = []
        for t in range(MESH_MAX_TEXTURES):
            tb = base + 28 + 12 * t
            name_off, name_len, slot, tblend, tflags = struct.unpack_from('<IHBBH', data, tb)
            textures.append((name_off, name_len, slot, tblend, tflags))
        stride = vertex_stride(vflags)
        failure = None
        if vflags & ~(V_COLORS | V_UV1 | V_SKIN) or (bool(vflags & V_SKIN) != (skin_off != 0)):
            failure = 'BadFlags'
        elif tex_count > MESH_MAX_TEXTURES or blend > MAX_BRUSH_BLEND:
            failure = 'BadTable'
        elif v_count > MESH_MAX_SURFACE_VERTICES:
            failure = 'BadBlock'
        elif v_off != cursor or i_off != cursor + stride * v_count:
            failure = 'BadBlock'
        if failure is None:
            index_bytes = t_count * 6
            cursor = i_off + index_bytes + ((4 - (index_bytes & 3)) & 3)
            if cursor > total:
                failure = 'BadBlock'
        if failure is None:
            for t in range(tex_count):
                name_off, name_len, slot, tblend, tflags = textures[t]
                if name_off + name_len > string_size:
                    failure = 'BadReference'
                    break
                if slot >= MESH_MAX_TEXTURES or (tflags & TEX_UV1 and not vflags & V_UV1):
                    failure = 'BadFlags'
                    break
        if failure is not None:
            return failure, None
        vsum += v_count
        tsum += t_count
        surfaces.append({'vertices': v_count, 'triangles': t_count, 'stride': stride, 'flags': vflags,
                         'textures': [data[string_off + n:string_off + n + l].decode('latin-1')
                                      for n, l, *_ in textures[:tex_count]],
                         'vertex_offset': v_off, 'index_offset': i_off, 'color': color,
                         'blend': blend, 'fx': fx})
    if cursor != total or vsum != vertex_count or tsum != triangle_count:
        return ('BadBlock' if cursor != total else 'BadHeader'), None
    return 'Ok', {'load_kind': load_kind, 'nodes': nodes, 'surfaces': surfaces, 'vertices': vertex_count,
                  'triangles': triangle_count, 'skin': skin}


def mesh_gpu_bytes(info):
    """render/mesh.cpp: the stored vertex and index blocks of every surface that has triangles."""
    return sum(s['stride'] * s['vertices'] + s['triangles'] * 6 for s in info['surfaces']
               if s['vertices'] and s['triangles'])


def mesh_cpu_bytes(info):
    """render/mesh.cpp: positions (12 bytes per vertex), u16 indices, and the skin section."""
    return (sum(s['vertices'] * 12 + s['triangles'] * 6 for s in info['surfaces'])
            + (info['skin']['size'] if info['skin'] else 0))


# --- font ----------------------------------------------------------------------------------------------
FONT_HEADER, FONT_GLYPH, MAX_FONT_ATLAS = 48, 16, 1024


def parse_font(entry, data):
    size = len(data)
    if size < FONT_HEADER:
        return 'TooShort', None
    if data[0] != 1:
        return 'BadVersion', None
    flags, mips, bleed = data[1], data[2], data[3]
    (atlas_w, atlas_h, count, ppem, cell, ascent, descent, internal, external, default_char, first,
     last, rec_size, reserved0, glyph_off, atlas_off, atlas_size, reserved1) = struct.unpack_from(
        '<HHHHhhhhhHHHHHIIII', data, 4)
    if flags & ~1:
        return 'BadFlags', None
    if rec_size != FONT_GLYPH or reserved0 or reserved1:
        return 'BadReserved', None
    table_end = glyph_off + count * FONT_GLYPH
    if glyph_off != FONT_HEADER or atlas_off % 16 or atlas_off < table_end or atlas_off - table_end >= 16:
        return 'BadTable', None
    for n in (atlas_w, atlas_h):
        if not (1 <= n <= MAX_FONT_ATLAS and is_pot(n)):
            return 'BadDimensions', None
    if entry.meta0 != atlas_w or entry.meta1 != atlas_h:
        return 'BadDimensions', None
    if mips not in (1, mip_chain_length(atlas_w, atlas_h)):
        return 'BadMipCount', None
    expected, lw, lh = 0, atlas_w, atlas_h
    for _ in range(mips):
        expected += lw * lh
        lw, lh = max(1, lw // 2), max(1, lh // 2)
    if atlas_size != expected or atlas_off + atlas_size != size:
        return 'BadSize', None
    if ascent <= 0 or descent < 0 or cell != ascent + descent or internal != cell - ppem:
        return 'BadHeader', None
    if bleed != 0 and not (mips > 1 and bleed < mips):
        return 'BadHeader', None
    if count == 0:
        return 'BadTable', None
    glyphs, previous, have_default = [], -1, False
    for i in range(count):
        code, x, y, w, h, xoff, yoff, advance = struct.unpack_from('<HHHHHhhH', data, glyph_off + i * FONT_GLYPH)
        if code <= previous:
            return 'BadTable', None
        previous = code
        if (w == 0) != (h == 0) or (w == 0 and (x != 0 or y != 0)):
            return 'BadTable', None
        if x + w > atlas_w or y + h > atlas_h:
            return 'BadBlock', None
        if h != 0 and (yoff < 0 or yoff + h > cell):
            return 'BadTable', None
        if advance == 0 or advance > 255:
            return 'BadTable', None
        have_default = have_default or code == default_char
        glyphs.append((code, x, y, w, h, xoff, yoff, advance))
    if first != glyphs[0][0] or last != glyphs[-1][0] or not have_default:
        return 'BadTable', None
    return 'Ok', {'antialiased': bool(flags & 1), 'mips': mips, 'bleed_free_mips': bleed,
                  'atlas_width': atlas_w, 'atlas_height': atlas_h, 'glyphs': glyphs,
                  'default_char': default_char, 'cell_height': cell, 'ascent': ascent,
                  'descent': descent, 'atlas_offset': atlas_off, 'atlas_size': atlas_size,
                  'table_bytes': atlas_off}


def font_find(info, code):
    """FontView::Find: the glyph for `code`, the default character if the font has none."""
    table = {g[0]: g for g in info['glyphs']}
    return table.get(code) or table[info['default_char']]


def decode_utf8(text):
    """core::DecodeUtf8 over a bytes object: the list of character codes. A byte that does not start a valid
    UTF-8 sequence (lone 0x80..0xFF, truncated, overlong, surrogate, above U+10FFFF) is one character with the byte
    value as its code."""
    codes = []
    i = 0
    n = len(text)
    while i < n:
        b0 = text[i]
        if b0 < 0x80:
            codes.append(b0)
            i += 1
            continue
        if 0xC2 <= b0 <= 0xDF:
            extra, code, minimum = 1, b0 & 0x1F, 0x80
        elif 0xE0 <= b0 <= 0xEF:
            extra, code, minimum = 2, b0 & 0x0F, 0x800
        elif 0xF0 <= b0 <= 0xF4:
            extra, code, minimum = 3, b0 & 0x07, 0x10000
        else:
            codes.append(b0)
            i += 1
            continue
        ok = i + extra < n
        if ok:
            for k in range(1, extra + 1):
                b = text[i + k]
                if b & 0xC0 != 0x80:
                    ok = False
                    break
                code = (code << 6) | (b & 0x3F)
        if not ok or code < minimum or code > 0x10FFFF or 0xD800 <= code <= 0xDFFF:
            codes.append(b0)
            i += 1
            continue
        codes.append(code)
        i += extra + 1
    return codes


def font_string_width(info, text):
    """FontView::StringWidth: the sum of the advances, one per UTF-8 character (core/utf8.h)."""
    return sum(font_find(info, 0xFFFFFFFF if c > 0xFFFF else c)[7] for c in decode_utf8(text))
