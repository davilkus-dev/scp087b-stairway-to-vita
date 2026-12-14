"""Pack file writer and reader (format version 1; documented in docs/ASSETS.md).

All integers are little-endian. Layout::

    0x000  header (64 bytes)
           magic   'VPAK'
           u16 version (1)          u16 header_size (64)
           u32 pack_id              0 menu, 1 game, 2 en, 3 ru
           u32 entry_count
           u32 toc_offset           entries, sorted by path bytes
           u32 strings_offset       path strings (not NUL terminated)
           u32 strings_size
           u32 data_start           first data byte, multiple of 4096
           u32 file_size            multiple of 4096
           zero padding to 64 bytes
    TOC    entry_count * 32 bytes:
           u32 path_offset (into strings)   u16 path_len   u8 type   u8 flags (0)
           u32 data_offset (multiple of 4096)   u32 data_size   u32 crc32 (of stored bytes)
           u32 source_size                  u32 meta0, u32 meta1 (0 unless the converter
           sets them: textures store width and height of level 0, sounds the frame count and
           the sample rate, meshes the vertex count and the triangle count, fonts the atlas
           width and height)
    strings, zero padding up to data_start, then every entry's bytes at its data_offset,
    zero padding up to the next 4096 boundary after each entry.

Everything is stored uncompressed (plan 12.4) so the engine can read it with large sequential
reads and hand sub-ranges to the decoders directly.
"""
import struct
import zlib

MAGIC = b'VPAK'
VERSION = 1
HEADER_SIZE = 64
ENTRY_SIZE = 32
ALIGN = 4096

PACK_IDS = {'menu': 0, 'game': 1, 'en': 2, 'ru': 3}
PACK_NAMES = ('menu', 'game', 'en', 'ru')

# Entry types. RAW is an unconverted file, OGG Ogg Vorbis bytes (the original file), TEXTURE a
# converted JPG/PNG (header + DXT levels, see textures.py), PCM a short sound decoded offline
# (header + int16 samples, see audio.py), MESH a model (surfaces, see mesh.py), FONT a baked
# bitmap font (header, glyph table, A8 atlas with mips, see fonts.py). The
# converters of later steps add their own types here (values are never reused). OGG_STREAM (D-176) is an
# OGG that the engine reads from the pack while it plays instead of keeping it in RAM: the same bytes, a
# different promise to the loader.
TYPE_RAW = 0
TYPE_TEXTURE = 1
TYPE_PCM = 2
TYPE_OGG = 3
TYPE_MESH = 4
TYPE_FONT = 5
TYPE_OGG_STREAM = 6
TYPE_NAMES = {TYPE_RAW: 'raw', TYPE_TEXTURE: 'texture', TYPE_PCM: 'pcm', TYPE_OGG: 'ogg',
              TYPE_MESH: 'mesh', TYPE_FONT: 'font', TYPE_OGG_STREAM: 'ogg_stream'}

_HEADER = struct.Struct('<4sHHIIIIIII')   # 40 bytes, padded to HEADER_SIZE
_ENTRY = struct.Struct('<IHBBIIIIII')


def align(n, a=ALIGN):
    return (n + a - 1) // a * a


def crc32(data):
    return zlib.crc32(data) & 0xFFFFFFFF


def write_pack(path, pack_name, items):
    """Write ``items`` = iterable of (packed_path, type, data_bytes, source_size[, meta0,
    meta1]); the metas default to 0.

    Entries are sorted by the UTF-8 bytes of their path, so output depends only on content.
    Returns a list of dicts (path, type, offset, size, crc32, source_size, meta0, meta1) in TOC
    order.
    """
    items = sorted((it if len(it) == 6 else tuple(it) + (0, 0) for it in items),
                   key=lambda it: it[0].encode('ascii'))
    paths = [it[0] for it in items]
    if len(set(paths)) != len(paths):
        raise ValueError(f'duplicate path in pack {pack_name}')
    strings = bytearray()
    str_off = []
    for p in paths:
        str_off.append(len(strings))
        strings += p.encode('ascii')
    toc_offset = HEADER_SIZE
    strings_offset = toc_offset + ENTRY_SIZE * len(items)
    data_start = align(strings_offset + len(strings))
    placed, cursor = [], data_start
    for (p, typ, data, src_size, m0, m1), so in zip(items, str_off):
        if len(data) >= 1 << 32 or cursor >= 1 << 32:
            raise ValueError('pack exceeds 4 GiB')
        placed.append({'path': p, 'type': typ, 'offset': cursor, 'size': len(data),
                       'crc32': crc32(data), 'source_size': src_size, 'path_offset': so,
                       'meta0': m0, 'meta1': m1})
        cursor = align(cursor + len(data))
    file_size = max(cursor, data_start)
    out = bytearray()
    out += _HEADER.pack(MAGIC, VERSION, HEADER_SIZE, PACK_IDS[pack_name], len(items),
                        toc_offset, strings_offset, len(strings), data_start, file_size)
    out += b'\0' * (HEADER_SIZE - len(out))
    for e in placed:
        out += _ENTRY.pack(e['path_offset'], len(e['path']), e['type'], 0, e['offset'],
                           e['size'], e['crc32'], e['source_size'], e['meta0'], e['meta1'])
    out += strings
    out += b'\0' * (data_start - len(out))
    with open(path, 'wb') as f:
        f.write(out)
        for (p, typ, data, src_size, m0, m1), e in zip(items, placed):
            assert f.tell() == e['offset']
            f.write(data)
            f.write(b'\0' * (align(f.tell()) - f.tell()))
        assert f.tell() == file_size
    return placed


class PackError(ValueError):
    pass


def read_pack(path):
    """Parse and validate a pack. Returns (pack_name, entries); entries is a list of dicts with
    path, type, offset, size, crc32, source_size, meta0, meta1 and ``data`` (bytes,
    CRC-checked)."""
    with open(path, 'rb') as f:
        blob = f.read()
    if len(blob) < HEADER_SIZE:
        raise PackError('truncated header')
    (magic, version, hsize, pack_id, count, toc_off, str_off, str_size, data_start,
     file_size) = _HEADER.unpack_from(blob, 0)
    if magic != MAGIC or version != VERSION or hsize != HEADER_SIZE:
        raise PackError('bad magic or version')
    if file_size != len(blob) or file_size % ALIGN or data_start % ALIGN:
        raise PackError('bad size or alignment')
    if pack_id >= len(PACK_NAMES):
        raise PackError('bad pack id')
    if toc_off + ENTRY_SIZE * count > str_off or str_off + str_size > data_start:
        raise PackError('bad table layout')
    entries, previous = [], None
    for i in range(count):
        (po, plen, typ, flags, off, size, crc, src, m0, m1) = _ENTRY.unpack_from(
            blob, toc_off + i * ENTRY_SIZE)
        if po + plen > str_size or off % ALIGN or off < data_start or off + size > file_size:
            raise PackError(f'entry {i} out of range')
        name = blob[str_off + po:str_off + po + plen].decode('ascii')
        if previous is not None and name.encode() <= previous.encode():
            raise PackError('entries not sorted')
        previous = name
        data = blob[off:off + size]
        if crc32(data) != crc:
            raise PackError(f'crc mismatch: {name}')
        entries.append({'path': name, 'type': typ, 'offset': off, 'size': size, 'crc32': crc,
                        'source_size': src, 'meta0': m0, 'meta1': m1, 'data': data})
    return PACK_NAMES[pack_id], entries
