"""Python port of the C++ pack reader (src/engine/assets/pack.{h,cpp}), rule for rule.

The reader cannot be run on a host (no PC build, D-110), so the rules it applies when it opens a
pack are written down a second time here, in the same order, with the same status names, and
tests/test_pack_reader.py runs this port against the packs the pipeline really produces and
against damaged copies of them. Keep this file and pack.cpp in step: a rule changed in one
changes in the other (tests/test_pack_reader.py compares the status list and texts of both).

It deliberately does not use tools/assets/pack.py (the writer's own reader): it is a separate
implementation of the C++ code's behaviour, working on a ``File`` with seek and read like
``std::FILE``.
"""
import enum
import struct

HEADER_SIZE = 64
ENTRY_SIZE = 32
ALIGN = 4096
VERSION = 1
MAX_FILE_SIZE = 0x7FFFFFFF
TOC_CHUNK = 64
NOT_FOUND = 0xFFFFFFFF
PATH_BYTES = frozenset(b'abcdefghijklmnopqrstuvwxyz0123456789_.-/')


class Status(enum.IntEnum):
    """Same names and order as ``enum class Status`` in pack.h."""
    Ok = 0
    OpenFailed = 1
    IoError = 2
    OutOfMemory = 3
    BadMagic = 4
    BadVersion = 5
    BadHeaderSize = 6
    BadHeaderPadding = 7
    BadPackId = 8
    BadFileSize = 9
    BadAlignment = 10
    BadTableLayout = 11
    BadEntryPath = 12
    BadEntryFlags = 13
    BadEntryAlignment = 14
    BadEntryRange = 15
    NotSorted = 16
    NotOpen = 17
    BadIndex = 18
    BufferTooSmall = 19


STATUS_TEXT = {
    Status.Ok: 'ok', Status.OpenFailed: 'open failed', Status.IoError: 'read error',
    Status.OutOfMemory: 'out of memory', Status.BadMagic: 'bad magic',
    Status.BadVersion: 'bad version', Status.BadHeaderSize: 'bad header size',
    Status.BadHeaderPadding: 'bad header padding', Status.BadPackId: 'bad pack id',
    Status.BadFileSize: 'bad file size', Status.BadAlignment: 'bad alignment',
    Status.BadTableLayout: 'bad table layout', Status.BadEntryPath: 'bad entry path',
    Status.BadEntryFlags: 'bad entry flags', Status.BadEntryAlignment: 'bad entry alignment',
    Status.BadEntryRange: 'bad entry range', Status.NotSorted: 'entries not sorted',
    Status.NotOpen: 'pack not open', Status.BadIndex: 'bad entry index',
    Status.BufferTooSmall: 'buffer too small'}


class File:
    """What the reader needs of ``std::FILE``: size, seek, sequential read. ``fail_after``: the
    number of reads that succeed before every further read fails (fault injection)."""

    def __init__(self, data, fail_after=None):
        self.data, self.pos, self.fail_after = bytes(data), 0, fail_after

    def size(self):
        return len(self.data)

    def seek(self, offset):
        self.pos = offset
        return True

    def read(self, n):
        if self.fail_after is not None:
            if self.fail_after <= 0:
                return b''
            self.fail_after -= 1
        out = self.data[self.pos:self.pos + n]
        self.pos += len(out)
        return out


def compare_names(a, b):
    """-1, 0, 1: byte-wise, a shorter path first when it is a prefix of the other."""
    common = min(len(a), len(b))
    if a[:common] != b[:common]:
        return -1 if a[:common] < b[:common] else 1
    return -1 if len(a) < len(b) else (1 if len(a) > len(b) else 0)


_TABLE = []
for _i in range(256):
    _c = _i
    for _ in range(8):
        _c = (0xEDB88320 ^ (_c >> 1)) if _c & 1 else _c >> 1
    _TABLE.append(_c)


def crc32(data, crc=0):
    """``assets::Crc32``: table driven, zlib polynomial, continues from ``crc``."""
    c = ~crc & 0xFFFFFFFF
    for b in data:
        c = _TABLE[(c ^ b) & 0xFF] ^ (c >> 8)
    return ~c & 0xFFFFFFFF


class Pack:
    """``assets::Pack``. After ``open`` returns Ok: ``entries`` (dicts), ``strings``."""

    def __init__(self):
        self.file = None
        self.entries = None
        self.strings = b''
        self.entry_count = 0
        self.file_size = 0

    def close(self):
        self._release()
        self.entry_count = 0
        self.file_size = 0

    def _release(self):
        self.file = None
        self.entries = None
        self.strings = b''

    def is_open(self):
        return self.file is not None

    def open(self, file, expected_pack_id):
        self.close()
        self.file = file
        status = self._load(expected_pack_id)
        if status != Status.Ok:
            self._release()    # entry_count and file_size stay for the caller's log
        return status

    def _load(self, expected_pack_id):
        f = self.file
        actual = f.size()
        if actual < HEADER_SIZE or actual > MAX_FILE_SIZE:
            return Status.BadFileSize
        self.file_size = actual
        f.seek(0)
        header = f.read(HEADER_SIZE)
        if len(header) != HEADER_SIZE:
            return Status.IoError
        if header[0:4] != b'VPAK':
            return Status.BadMagic
        if struct.unpack_from('<H', header, 4)[0] != VERSION:
            return Status.BadVersion
        if struct.unpack_from('<H', header, 6)[0] != HEADER_SIZE:
            return Status.BadHeaderSize
        if any(header[40:HEADER_SIZE]):
            return Status.BadHeaderPadding
        (pack_id, count, toc_offset, strings_offset, strings_size, data_start,
         file_size) = struct.unpack_from('<7I', header, 8)
        self.entry_count = count
        if pack_id != expected_pack_id:
            return Status.BadPackId
        if file_size != actual:
            return Status.BadFileSize
        if file_size % ALIGN or data_start % ALIGN:
            return Status.BadAlignment
        if (toc_offset < HEADER_SIZE or toc_offset + count * ENTRY_SIZE > strings_offset or
                strings_offset + strings_size > data_start or data_start > file_size):
            return Status.BadTableLayout
        if count * ENTRY_SIZE + strings_size > MAX_FILE_SIZE:   # block size, sizeof(Entry) == 32
            return Status.OutOfMemory
        self.entries = []
        if strings_size:
            f.seek(strings_offset)
            strings = f.read(strings_size)
            if len(strings) != strings_size:
                return Status.IoError
        else:
            strings = b''
        self.strings = strings
        if count:
            f.seek(toc_offset)
        first = 0
        while first < count:
            in_chunk = min(count - first, TOC_CHUNK)
            raw = f.read(in_chunk * ENTRY_SIZE)
            if len(raw) != in_chunk * ENTRY_SIZE:
                return Status.IoError
            for k in range(in_chunk):
                (path_offset, path_length, type_, flags, data_offset, data_size, crc,
                 source_size, meta0, meta1) = struct.unpack_from('<IHBBIIIIII', raw, k * ENTRY_SIZE)
                index = first + k
                entry = {'path_offset': path_offset, 'path_length': path_length, 'type': type_,
                         'data_offset': data_offset, 'data_size': data_size, 'crc32': crc,
                         'source_size': source_size, 'meta0': meta0, 'meta1': meta1}
                self.entries.append(entry)
                if path_length == 0 or path_offset + path_length > strings_size:
                    return Status.BadEntryPath
                name = strings[path_offset:path_offset + path_length]
                if any(c not in PATH_BYTES for c in name):
                    return Status.BadEntryPath
                if flags != 0:
                    return Status.BadEntryFlags
                if data_offset % ALIGN:
                    return Status.BadEntryAlignment
                if data_offset < data_start or data_offset + data_size > file_size:
                    return Status.BadEntryRange
                if index != 0 and compare_names(self.name(index - 1), name) >= 0:
                    return Status.NotSorted
            first += in_chunk
        return Status.Ok

    def name(self, index):
        e = self.entries[index]
        return self.strings[e['path_offset']:e['path_offset'] + e['path_length']]

    def at(self, index):
        if self.entries is None or index >= self.entry_count:
            return None
        return self.entries[index]

    def find(self, path):
        """Binary search; ``path`` is bytes. Returns the index or NOT_FOUND."""
        if self.entries is None or path is None:
            return NOT_FOUND
        low, high = 0, self.entry_count
        while low < high:
            middle = low + (high - low) // 2
            order = compare_names(self.name(middle), path)
            if order == 0:
                return middle
            if order < 0:
                low = middle + 1
            else:
                high = middle
        return NOT_FOUND

    def read(self, index, capacity):
        """(status, bytes)."""
        if self.file is None or self.entries is None:
            return Status.NotOpen, b''
        if index >= self.entry_count:
            return Status.BadIndex, b''
        e = self.entries[index]
        if e['data_size'] > capacity:
            return Status.BufferTooSmall, b''
        if e['data_size'] == 0:
            return Status.Ok, b''
        self.file.seek(e['data_offset'])
        data = self.file.read(e['data_size'])
        if len(data) != e['data_size']:
            return Status.IoError, b''
        return Status.Ok, data
