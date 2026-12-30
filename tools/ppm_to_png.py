#!/usr/bin/env python3
"""Turn binary .ppm pictures into .png files beside them: python3 -I tools/ppm_to_png.py a.ppm ... Standard library only."""
import struct
import sys
import zlib


def chunk(kind, body):
    return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))


for path in sys.argv[1:]:
    with open(path, "rb") as handle:
        head, pixels = handle.read().split(b"\n255\n", 1)
    wide, tall = (int(word) for word in head.split()[1:3])
    rows = b"".join(b"\0" + pixels[y * wide * 3:(y + 1) * wide * 3] for y in range(tall))
    with open(path[:-4] + ".png", "wb") as handle:
        handle.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", wide, tall, 8, 2, 0, 0, 0))
                     + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))
    print(path[:-4] + ".png")
