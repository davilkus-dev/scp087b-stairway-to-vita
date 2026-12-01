"""Validate the Shader Baker envelope before packaging a game build."""
from pathlib import Path
import struct
import sys


def stage(source, output):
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
    output.write_bytes(data)


if __name__ == '__main__':
    try:
        stage(Path(sys.argv[1]), Path(sys.argv[2]))
    except (OSError, ValueError) as error:
        sys.exit(f'{sys.argv[1]}: {error}')
