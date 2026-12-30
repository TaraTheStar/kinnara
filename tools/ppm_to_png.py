#!/usr/bin/env python3
"""Turn binary .ppm pictures into .png files beside them: python3 -I tools/ppm_to_png.py a.ppm ... Standard library only.

With `--scale N` first, each pixel becomes N by N: the page is small, and a page that shows it scales it softly."""
import struct
import sys
import zlib


def chunk(kind, body):
    return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))


paths, scale = sys.argv[1:], 1
if paths[:1] == ["--scale"]:
    scale, paths = int(paths[1]), paths[2:]

for path in paths:
    with open(path, "rb") as handle:
        head, pixels = handle.read().split(b"\n255\n", 1)
    wide, tall = (int(word) for word in head.split()[1:3])
    lines = [pixels[y * wide * 3:(y + 1) * wide * 3] for y in range(tall)]
    if scale > 1:
        lines = [b"".join(line[x:x + 3] * scale for x in range(0, wide * 3, 3)) for line in lines for _ in range(scale)]
        wide, tall = wide * scale, tall * scale
    rows = b"".join(b"\0" + line for line in lines)
    with open(path[:-4] + ".png", "wb") as handle:
        handle.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", wide, tall, 8, 2, 0, 0, 0))
                     + chunk(b"IDAT", zlib.compress(rows)) + chunk(b"IEND", b""))
    print(path[:-4] + ".png")
