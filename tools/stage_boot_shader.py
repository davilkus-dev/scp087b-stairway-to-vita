"""Validate the Shader Baker envelope before packaging a game build."""
import hashlib
import json
from pathlib import Path
import struct
import sys


def stage(source, output, record=None, vitagl_commit=None):
    with source.open('rb') as stream:
        data = stream.read(12 + 1024 * 1024 + 1)
    if not 12 < len(data) <= 12 + 1024 * 1024:
        raise ValueError('invalid baked shader size')
    magic, size, expected = struct.unpack_from('<4sII', data)
    if magic != b'VBP1' or size != len(data) - 12:
        raise ValueError('invalid baked shader header')
    checksum = 2166136261
    for byte in memoryview(data)[12:]:
        checksum = ((checksum ^ byte) * 16777619) & 0xffffffff
    if checksum != expected:
        raise ValueError('baked shader checksum mismatch')
    if record is not None:
        provenance = json.loads(record.read_text(encoding='utf-8'))
        if provenance['vitagl_commit'] != vitagl_commit:
            raise ValueError('baked shader vitaGL pin mismatch; re-bake and update probe.json')
        if provenance['sha256'] != hashlib.sha256(data).hexdigest():
            raise ValueError('baked shader SHA-256 mismatch; check the export and probe.json')
    output.write_bytes(data)


if __name__ == '__main__':
    try:
        record, commit = (Path(sys.argv[3]), sys.argv[4]) if len(sys.argv) == 5 else (None, None)
        stage(Path(sys.argv[1]), Path(sys.argv[2]), record, commit)
    except (OSError, ValueError, KeyError, TypeError) as error:
        sys.exit(f'{sys.argv[1]}: {error}')
