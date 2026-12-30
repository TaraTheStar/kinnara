#!/usr/bin/env python3
"""A catalog thumbnail out of a picture of the page: python3 -I tools/thumb.py in.ppm out.png x y wide tall scale

open-field's install page wants line art for a light page on a clear ground, and turns its lightness over for a dark
one. The page is the other way round, light on black: so black is made clear and every other pixel's lightness is
turned over, its hue kept. Standard library only."""
import colorsys
import struct
import sys
import zlib


def chunk(kind, body):
    return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))


source, target = sys.argv[1], sys.argv[2]
left, top, wide, tall, scale = (int(word) for word in sys.argv[3:8])
with open(source, "rb") as handle:
    head, pixels = handle.read().split(b"\n255\n", 1)
across = int(head.split()[1])
rows = b""
for y in range(top, top + tall):
    line = b""
    for x in range(left, left + wide):
        r, g, b = pixels[(y * across + x) * 3:(y * across + x) * 3 + 3]
        if r + g + b < 24:
            line += b"\0\0\0\0" * scale
            continue
        h, l, s = colorsys.rgb_to_hls(r / 255, g / 255, b / 255)
        r, g, b = (round(v * 255) for v in colorsys.hls_to_rgb(h, 1 - l, s))
        line += bytes((r, g, b, 255)) * scale
    rows += (b"\0" + line) * scale
with open(target, "wb") as handle:
    handle.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", wide * scale, tall * scale, 8, 6, 0, 0, 0))
                 + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))
print(target)
