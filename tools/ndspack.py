#!/usr/bin/env python3
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
# Copyright (c) 2026 clang-retro contributors
"""Pack an ARM9 program and an ARM7 program into a Nintendo DS ROM (.nds).

    ndspack.py ARM9.elf [-7 ARM7.elf] -o GAME.nds [-t TITLE] [-c CODE]
               [-m MAKER] [-r VERSION] [-b "LINE1;LINE2;LINE3"] [--logo FILE]

The inputs are the ELF files of the two links. Without -7 the tool uses
the default ARM7 program of the SDK (default_arm7.elf in the ARM7
sysroot). The tool writes the header, the two binaries, an empty file
system, and a banner with the title text and an empty icon. The ROM runs
in DS mode, also on a DSi; the DSi parts of the programs (the twl
segments) are not packed.

The header must hold the Nintendo logo, or the DS firmware does not start
a cartridge. The SDK does not have the logo. Give --logo with a file of
the 156 logo bytes, or with a DS ROM that you own (the tool copies the
bytes at offset 0xC0). Without --logo the logo area stays zero.
Emulators that boot the ROM directly do not check it; flash cards do not
need it either.
"""
import argparse
import os
import struct
import sys

HEADER_SIZE = 0x4000
LOGO_OFF, LOGO_LEN = 0xC0, 156
TWL_FLAG = 0x100000  # p_flags bit of the DSi segments in the BlocksDS scripts


def crc16(data, crc=0xFFFF):
    """Give the CRC-16 (polynomial 0xA001, reflected) of the DS BIOS."""
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = (crc >> 1) ^ 0xA001 if crc & 1 else crc >> 1
    return crc


def elf_image(path):
    """Give (entry, load address, binary) of an ELF program: the loadable
    segments at their load addresses, without the DSi segments."""
    with open(path, "rb") as f:
        data = f.read()
    if data[:4] != b"\x7fELF" or data[4] != 1 or data[5] != 1:
        sys.exit("ndspack: %s is not a 32-bit little-endian ELF file" % path)
    entry, phoff = struct.unpack_from("<II", data, 0x18)
    phentsize, phnum = struct.unpack_from("<HH", data, 0x2A)
    segs = []
    for i in range(phnum):
        p_type, off, _, paddr, filesz, _, flags = struct.unpack_from(
            "<IIIIIII", data, phoff + i * phentsize)
        if p_type == 1 and filesz and not flags & TWL_FLAG:
            segs.append((paddr, data[off:off + filesz]))
    if not segs:
        sys.exit("ndspack: %s has no loadable segment" % path)
    base = min(p for p, _ in segs)
    end = max(p + len(b) for p, b in segs)
    image = bytearray(end - base)
    for p, b in segs:
        image[p - base:p - base + len(b)] = b
    return entry, base, bytes(image)


def default_arm7():
    """Find default_arm7.elf of the SDK, next to this tool or in the ARM7
    sysroot next to the ARM9 one."""
    here = os.path.dirname(os.path.abspath(__file__))
    for p in (os.path.join(here, "default_arm7.elf"),
              os.path.join(here, "..", "..", "..", "armv4t-nds", "share", "nds-sdk",
                           "default_arm7.elf")):
        if os.path.exists(p):
            return p
    sys.exit("ndspack: give -7: default_arm7.elf is not found")


def banner(lines):
    """Give a version 1 banner: an empty 32x32 icon, its palette, and the
    title in the six languages."""
    b = bytearray(0x840)
    b[0:2] = struct.pack("<H", 1)
    text = "\n".join(lines[:3]).encode("utf-16-le")[:0xFE]
    for lang in range(6):
        off = 0x240 + 0x100 * lang
        b[off:off + len(text)] = text
    struct.pack_into("<H", b, 2, crc16(b[0x20:0x840]))
    return bytes(b)


def align(buf, n, fill=b"\0"):
    """Pad @p buf to a multiple of @p n bytes."""
    buf.extend(fill * (-len(buf) % n))


def put_text(hdr, off, length, text, what):
    """Write ASCII @p text, padded with zeros, in a header field."""
    raw = text.encode("ascii")
    if len(raw) > length:
        sys.exit("ndspack: the %s has more than %d characters" % (what, length))
    hdr[off:off + length] = raw.ljust(length, b"\0")


def main():
    """Parse the arguments and write the ROM."""
    ap = argparse.ArgumentParser(description="Pack a Nintendo DS ROM.")
    ap.add_argument("arm9", help="ELF file of the ARM9 program")
    ap.add_argument("-7", "--arm7", help="ELF file of the ARM7 program")
    ap.add_argument("-o", "--output", required=True, help="the .nds file")
    ap.add_argument("-t", "--title", default="CLANGRETRO", help="title, up to 12 characters")
    ap.add_argument("-c", "--code", default="####", help="game code, 4 characters")
    ap.add_argument("-m", "--maker", default="00", help="maker code, 2 characters")
    ap.add_argument("-r", "--version", type=int, default=0, help="ROM version, 0 to 255")
    ap.add_argument("-b", "--banner", help="banner text: up to 3 lines, with ';' between them")
    ap.add_argument("--logo", help="file with the logo bytes, or a DS ROM to copy them from")
    args = ap.parse_args()

    e9, a9, bin9 = elf_image(args.arm9)
    e7, a7, bin7 = elf_image(args.arm7 or default_arm7())

    rom = bytearray(HEADER_SIZE)
    off9 = len(rom)
    rom += bin9
    align(rom, 0x200, b"\xff")
    off7 = len(rom)
    rom += bin7
    align(rom, 0x200, b"\xff")
    # An empty file system: the root directory with no entries.
    fnt_off = len(rom)
    rom += struct.pack("<IHH", 8, 0, 1) + b"\0"
    fnt_size = len(rom) - fnt_off
    align(rom, 0x200, b"\xff")
    fat_off = len(rom)
    lines = (args.banner or args.title).split(";")
    banner_off = len(rom)
    rom += banner(lines)
    used = len(rom)

    hdr = rom
    put_text(hdr, 0x00, 12, args.title.upper(), "title")
    put_text(hdr, 0x0C, 4, args.code.upper(), "game code")
    put_text(hdr, 0x10, 2, args.maker.upper(), "maker code")
    cap = 0
    while (0x20000 << cap) < used:
        cap += 1
    hdr[0x14] = cap
    hdr[0x1E] = args.version & 0xFF
    struct.pack_into("<IIII", hdr, 0x20, off9, e9, a9, len(bin9))
    struct.pack_into("<IIII", hdr, 0x30, off7, e7, a7, len(bin7))
    struct.pack_into("<IIII", hdr, 0x40, fnt_off, fnt_size, fat_off, 0)
    struct.pack_into("<II", hdr, 0x60, 0x00586000, 0x001808F8)
    struct.pack_into("<I", hdr, 0x68, banner_off)
    struct.pack_into("<H", hdr, 0x6E, 0x051E)
    struct.pack_into("<II", hdr, 0x80, used, HEADER_SIZE)
    if args.logo:
        with open(args.logo, "rb") as f:
            logo = f.read()
        if len(logo) >= LOGO_OFF + LOGO_LEN:
            logo = logo[LOGO_OFF:LOGO_OFF + LOGO_LEN]
        if len(logo) != LOGO_LEN:
            sys.exit("ndspack: %s is not a logo file (156 bytes) or a DS ROM" % args.logo)
        hdr[LOGO_OFF:LOGO_OFF + LOGO_LEN] = logo
    struct.pack_into("<H", hdr, 0x15C, crc16(hdr[LOGO_OFF:LOGO_OFF + LOGO_LEN]))
    struct.pack_into("<H", hdr, 0x15E, crc16(hdr[0:0x15E]))

    with open(args.output, "wb") as f:
        f.write(rom)


if __name__ == "__main__":
    main()
