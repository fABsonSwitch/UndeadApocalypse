"""Build a standalone original public mark without any third-party images."""
import math
import struct
import zlib


def public_mark():
    def chunk(name, data):
        return struct.pack('>I', len(data)) + name + data + struct.pack('>I', zlib.crc32(name + data))

    drops = [(11, 14, 2), (15, 18, 1), (46, 9, 1), (50, 12, 2), (19, 49, 3),
             (10, 37, 1), (7, 39, 2), (50, 44, 3), (55, 49, 1), (40, 54, 2),
             (38, 59, 1), (56, 25, 2), (27, 9, 2), (19, 25, 4), (38, 18, 3)]
    rows = bytearray()
    for y in range(64):
        rows.append(0)
        for x in range(64):
            dx, dy = x - 32, y - 32
            angle = math.atan2(dy, dx)
            radius = 15 + 3 * math.cos(5 * angle) + 4 * math.sin(11 * angle) + 2 * math.cos(19 * angle)
            solid = math.hypot(dx, dy) <= radius or any((x-a)**2+(y-b)**2 <= r*r for a,b,r in drops)
            rows.extend((142, 4, 9, 255 if solid else 0))
    header = struct.pack('>IIBBBBB', 64, 64, 8, 6, 0, 0, 0)
    return (b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', header) +
            chunk(b'IDAT', zlib.compress(rows, 9)) + chunk(b'IEND', b''))
