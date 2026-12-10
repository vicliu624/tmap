"""Exercise the public reader on independent raw/LZ4 v1/v2 fixtures."""
from pathlib import Path
import hashlib
import random
import struct
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / 'tools'))
from tmap_pack import crc32c


def page(kind, offset, count=0, size=0):
    result = bytearray(4096)
    struct.pack_into('<IHHQI', result, 0, 0x31475054, kind, 0, offset, count)
    struct.pack_into('<H', result, 20, size)
    return result


def checksum_page(data):
    struct.pack_into('<I', data, 48, 0)
    struct.pack_into('<I', data, 48, crc32c(data))
    return data


def extension(value):
    return bytes([255]) * (value // 255) + bytes([value % 255])


def lz4_block(data, period=None):
    if period is None:
        return bytes([0xf0]) + extension(len(data) - 15) + data
    # One literal period, an overlapping match, then the required last literals.
    literals = period
    match = len(data) - literals - 5
    token = (min(literals, 15) << 4) | min(match - 4, 15)
    result = bytes([token])
    if literals >= 15:
        result += extension(literals - 15)
    result += data[:literals] + struct.pack('<H', period)
    if match - 4 >= 15:
        result += extension(match - 19)
    return result + bytes([0x50]) + data[-5:]


def build(major, compressed):
    pattern = bytes(range(256)) * 512
    noise = random.Random(7919).randbytes(131072)
    layers = [(1, [(0, pattern, 256), (1, pattern, 256), (2, noise, None)], 1),
              (2, [(0, bytes(131072), 1)], 1),
              (100, [(0, bytes(262144), 1)], 2)]
    sections = [(kind, kind, 0, b'', 0, 0, False)
                for kind in (1, 20, 21, 22, 23, 24, 30, 31, 32, 40, 41, 42)]
    descriptors = bytearray()
    for semantic, tiles, codec in layers:
        identity = 1000 + semantic * 2
        payload = bytearray()
        shared = {}
        entries = []
        for x, raw, period in tiles:
            encoded = lz4_block(raw, period) if compressed else raw
            if raw not in shared:
                shared[raw] = len(payload)
                payload.extend(encoded)
            key = (2 << 58) | ((x & 1) | ((x & 2) << 1))
            entries.append(struct.pack('<QQIIHHI', key, shared[raw], len(encoded), len(raw),
                                       codec + (2 if compressed else 0), 0, crc32c(raw)))
        descriptor = page(1, 0)
        struct.pack_into('<HHH', descriptor, 64, 1, 3, 8)
        struct.pack_into('<QQI', descriptor, 72, len(tiles), 4096, 1)
        leaf = page(3, 4096, len(tiles), 32)
        struct.pack_into('<QQ', leaf, 32, struct.unpack_from('<Q', entries[0])[0], struct.unpack_from('<Q', entries[-1])[0])
        leaf[64:64 + len(entries) * 32] = b''.join(entries)
        sections.extend([(10, identity, semantic, bytes(checksum_page(descriptor) + checksum_page(leaf)), len(tiles), 4096, True),
                         (11, identity + 1, semantic, bytes(payload), len(tiles), 0, False)])
        row = bytearray(96)
        struct.pack_into('<IHHIHHIII', row, 0, semantic, semantic, 256, 4, 1, 0, identity, identity + 1, 40)
        descriptors.extend(row)
    sections.insert(1, (2, 2, 0, bytes(descriptors), len(layers), 0, False))
    output = bytearray(8192)
    directory = bytearray()
    for kind, identity, owner, data, count, root, paged in sections:
        offset = len(output)
        output.extend(data)
        output.extend(bytes(-len(output) % 4096))
        directory.extend(struct.pack('<IHHII6Q', kind, 1, 3 if paged else 1, identity, owner, offset, len(data), count, root, 0, 0))
    header = bytearray(256)
    header[:8] = b'TMAP\r\n\x1a\n'
    struct.pack_into('<HHIIIQQQII', header, 8, major, 0, 256, 0x01020304, 4096,
                     (8 if major == 2 else 0) | (16 if compressed else 0), len(output), 4096, len(sections), 64)
    header[56:72] = hashlib.sha256(b'storage-fixture').digest()[:16]
    raw_build = hashlib.sha256(f'raw-v{major}'.encode()).digest()[:16]
    header[72:88] = hashlib.sha256(f'lz4-v{major}'.encode()).digest()[:16] if compressed else raw_build
    header[88:104] = hashlib.sha256(b'storage-series').digest()[:16]
    struct.pack_into('<Q', header, 104, 1)
    struct.pack_into('<4iIIQQ', header, 120, -1800000000, -850000000, 1800000000, 850000000,
                     4, 16 if major == 2 else 1, 8192, 0)
    struct.pack_into('<III', header, 168, 1, 2, 1 if major == 2 else 0)
    if compressed:
        struct.pack_into('<I', header, 180, 1)
        header[184:200] = raw_build
    struct.pack_into('<I', header, 164, crc32c(directory))
    struct.pack_into('<I', header, 160, crc32c(header))
    output[:256] = header
    output[4096:4096 + len(directory)] = directory
    return output


if __name__ == '__main__':
    probe, root, enabled = sys.argv[1:]
    for major in (1, 2):
        directory = Path(root) / f'raster-storage-v{major}'
        directory.mkdir(parents=True, exist_ok=True)
        for compressed, name in ((False, 'raw.tmap'), (True, 'lz4.tmap')):
            (directory / name).write_bytes(build(major, compressed))
        subprocess.run([probe, str(directory)] + ([] if enabled == 'ON' else ['--disabled']), check=True)
