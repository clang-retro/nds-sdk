#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
# Copyright (c) 2026 clang-retro contributors
"""Convert the two pictures of libnds to C, in place of grit.

    nds-gfx.py font PNG NAME OUTDIR
    nds-gfx.py tilemap PNG NAME OUTDIR

"font" makes NAMETiles: 1-bit 8x8 tiles, left pixel in bit 0, with the
black pixels clear (libnds graphics/default_font.png, grit -gB1 -g -m!
-p! -gT000000).

"tilemap" makes NAMETiles, NAMEMap and NAMEPal: 4-bit tiles without
repeats (flipped repeats too), a map of screen entries with the flip
bits, a palette of 16 colors with black as color 0, and the tiles
compressed with the LZ77 format of the BIOS (libnds
graphics/keyboardGfx.png, grit -gB4 -m -gzl -pe16 -gT000000).

The tool writes OUTDIR/NAME.h and OUTDIR/NAME.c with the array names
and the *Len sizes (in bytes) that grit gives. It needs Pillow."""
import os
import sys

from PIL import Image


def tiles_of(width, height):
    """Give the (x, y) of each 8x8 tile, in rows."""
    for ty in range(0, height, 8):
        for tx in range(0, width, 8):
            yield tx, ty


def lz77(data):
    """Compress @p data with the LZ77 format of the GBA and DS BIOS
    (type 0x10). The search is greedy, with copies of 3 to 18 bytes up
    to 4096 bytes back. A copy never starts 1 byte back, so the result
    works with the VRAM version of the BIOS function."""
    out = bytearray([0x10, len(data) & 0xFF, (len(data) >> 8) & 0xFF,
                     (len(data) >> 16) & 0xFF])
    pos = 0
    while pos < len(data):
        flag_at = len(out)
        out.append(0)
        for bit in range(8):
            if pos >= len(data):
                break
            best_len, best_off = 0, 0
            start = max(0, pos - 4096)
            for cand in range(pos - 2, start - 1, -1):
                n = 0
                while (n < 18 and pos + n < len(data)
                       and data[cand + n] == data[pos + n]):
                    n += 1
                if n > best_len:
                    best_len, best_off = n, pos - cand
                    if n == 18:
                        break
            if best_len >= 3:
                d = best_off - 1
                out.append(((best_len - 3) << 4) | (d >> 8))
                out.append(d & 0xFF)
                out[flag_at] |= 0x80 >> bit
                pos += best_len
            else:
                out.append(data[pos])
                pos += 1
    while len(out) & 3:
        out.append(0)
    return bytes(out)


def c_array(ctype, name, values, width):
    """Give the C text of an array of @p values, @p width hex digits each."""
    lines = []
    for i in range(0, len(values), 8):
        lines.append("    " + ", ".join("0x%0*X" % (width, v) for v in values[i:i + 8]) + ",")
    return "const %s %s[%d] __attribute__((aligned(4))) = {\n%s\n};\n" % (
        ctype, name, len(values), "\n".join(lines))


def words(data):
    """Give the little-endian 32-bit words of @p data (padded)."""
    data = data + b"\0" * (-len(data) % 4)
    return [int.from_bytes(data[i:i + 4], "little") for i in range(0, len(data), 4)]


def font(img):
    """Give the 1-bit tiles of a font picture."""
    rgb = img.convert("RGB")
    out = bytearray()
    for tx, ty in tiles_of(*rgb.size):
        for y in range(8):
            row = 0
            for x in range(8):
                if rgb.getpixel((tx + x, ty + y)) != (0, 0, 0):
                    row |= 1 << x
            out.append(row)
    return {"Tiles": (words(bytes(out)), len(out))}


def tilemap(img):
    """Give the compressed 4-bit tiles, the map and the palette of a
    picture with at most 16 colors."""
    rgba = img.convert("RGBA")
    width, height = rgba.size
    palette = [(0, 0, 0)]
    pixels = {}
    for y in range(height):
        for x in range(width):
            r, g, b, a = rgba.getpixel((x, y))
            c = (0, 0, 0) if a == 0 else (r, g, b)
            if c not in palette:
                palette.append(c)
            pixels[x, y] = palette.index(c)
    if len(palette) > 16:
        sys.exit("nds-gfx: the picture has more than 16 colors")

    def tile_bytes(tx, ty, hflip, vflip):
        """Give the 32 bytes of one 4-bit tile, flipped as asked."""
        out = bytearray()
        for y in range(8):
            sy = 7 - y if vflip else y
            for x in range(0, 8, 2):
                x0, x1 = (7 - x, 6 - x) if hflip else (x, x + 1)
                out.append(pixels[tx + x0, ty + sy] | pixels[tx + x1, ty + sy] << 4)
        return bytes(out)

    tiles = [bytes(32)]
    index = {bytes(32): (0, 0)}
    entries = []
    for tx, ty in tiles_of(width, height):
        plain = tile_bytes(tx, ty, False, False)
        if plain not in index:
            n = len(tiles)
            tiles.append(plain)
            for hf in (False, True):
                for vf in (False, True):
                    variant = tile_bytes(tx, ty, hf, vf)
                    index.setdefault(variant, (n, hf << 10 | vf << 11))
        n, flips = index[plain]
        entries.append(n | flips)
    raw = b"".join(tiles)
    packed = lz77(raw)
    pal = [(r >> 3) | (g >> 3) << 5 | (b >> 3) << 10 for r, g, b in palette]
    pal += [0] * (16 - len(pal))
    return {
        "Tiles": (words(packed), len(packed)),
        "Map": (entries, 2 * len(entries)),
        "Pal": (pal, 2 * len(pal)),
    }


def main():
    """Read the picture and write NAME.h and NAME.c."""
    if len(sys.argv) != 5 or sys.argv[1] not in ("font", "tilemap"):
        sys.exit(__doc__)
    mode, path, name, outdir = sys.argv[1:]
    parts = (font if mode == "font" else tilemap)(Image.open(path))
    header = ["/* Made by nds-gfx.py from %s. Do not edit. */" % os.path.basename(path),
              "#ifndef GRIT_%s_H" % name.upper(), "#define GRIT_%s_H" % name.upper(), ""]
    body = ['#include "%s.h"' % name, ""]
    for part, (values, length) in parts.items():
        ctype, width = ("unsigned short", 4) if part in ("Map", "Pal") else ("unsigned int", 8)
        header.append("#define %s%sLen %d" % (name, part, length))
        header.append("extern const %s %s%s[%d];" % (ctype, name, part, len(values)))
        body.append(c_array(ctype, name + part, values, width))
    header += ["", "#endif", ""]
    os.makedirs(outdir, exist_ok=True)
    with open(os.path.join(outdir, name + ".h"), "w") as f:
        f.write("\n".join(header))
    with open(os.path.join(outdir, name + ".c"), "w") as f:
        f.write("\n".join(body))


if __name__ == "__main__":
    main()
