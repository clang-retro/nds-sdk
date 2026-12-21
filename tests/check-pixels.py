#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
# Copyright (c) 2026 clang-retro contributors
"""Check pixels of a screenshot from nds-run.

    check-pixels.py SHOT.png X,Y=RRGGBB ...

Each argument gives a pixel and its expected color (the top 5 bits of
each channel are compared, because the DS has 15-bit color). The tool
reads only the PNG files of nds-run: 8-bit RGB with filter 0 on each
row. It prints each mismatch and exits with 1 if there is one."""
import struct
import sys
import zlib


def read_png(path):
    """Give (width, height, rows) of an nds-run PNG file."""
    with open(path, "rb") as f:
        data = f.read()
    pos, idat, width, height = 8, b"", 0, 0
    while pos < len(data):
        length, kind = struct.unpack_from(">I4s", data, pos)
        body = data[pos + 8:pos + 8 + length]
        if kind == b"IHDR":
            width, height = struct.unpack_from(">II", body)
        elif kind == b"IDAT":
            idat += body
        pos += 12 + length
    raw = zlib.decompress(idat)
    stride = width * 3 + 1
    rows = [raw[y * stride + 1:(y + 1) * stride] for y in range(height)]
    return width, height, rows


def main():
    """Compare the pixels of the arguments and set the exit status."""
    _, _, rows = read_png(sys.argv[1])
    bad = 0
    for spec in sys.argv[2:]:
        pos, color = spec.split("=")
        x, y = (int(v) for v in pos.split(","))
        want = bytes.fromhex(color)
        got = rows[y][x * 3:x * 3 + 3]
        if any((a >> 3) != (b >> 3) for a, b in zip(got, want)):
            print("pixel %d,%d is %s, not %s" % (x, y, got.hex(), color))
            bad = 1
    sys.exit(bad)


if __name__ == "__main__":
    main()
