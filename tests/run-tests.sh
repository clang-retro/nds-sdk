#!/bin/sh
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
# Copyright (c) 2026 clang-retro contributors
#
# Build the examples and the tests, and run them in DeSmuME (tools/nds-run)
# with its replacement BIOS and firmware. No Nintendo file is used.
#
#   CC=.../bin/clang NDS_RUN=.../nds-run tests/run-tests.sh [OUT]
#
# clang++ and nds-arm9.cfg must be next to CC, and the ARM7 sysroot must
# have share/nds-sdk/default_arm7.elf. OUT (default ./tests-out) gets the
# ROMs, their output and the screenshots.
set -e
here=$(cd "$(dirname "$0")/.." && pwd)
CC=${CC:-clang}
NDS_RUN=${NDS_RUN:-nds-run}
bindir=$(dirname "$(command -v "$CC")")
ARM7=${ARM7:-$bindir/../armv4t-nds/share/nds-sdk/default_arm7.elf}
out=${1:-$PWD/tests-out}
mkdir -p "$out"
ndspack="python3 $here/tools/ndspack.py"
fail=0

ok() { echo "ok   $*"; }
bad() { echo "FAIL $*"; fail=1; }

# build NAME SOURCE FLAGS...: compile and link SOURCE for the ARM9, then
# make NAME.nds with the default ARM7 program. The tests write their
# output to the RAM log (ndslog.h) and stop with the exit marker.
build() {
  name=$1 src=$2
  shift 2
  case $src in *.cpp) cc="$CC++" std=-std=c++26 ;; *) cc=$CC std=-std=gnu23 ;; esac
  if $cc --config=nds-arm9.cfg $std -Wall -Wextra -Werror "$@" "$src" \
      -Wl,--wrap=_exit -o "$out/$name.elf" >"$out/$name.build.log" 2>&1 &&
    $ndspack "$out/$name.elf" -7 "$ARM7" -o "$out/$name.nds" -t "$name" \
      >>"$out/$name.build.log" 2>&1; then
    ok "build $name"
  else
    bad "build $name"
    cat "$out/$name.build.log"
  fi
}

# run NAME TEXT [nds-run options]: run NAME.nds; it must exit with 0 and
# print TEXT.
run() {
  name=$1 text=$2
  shift 2
  [ -f "$out/$name.nds" ] || { bad "run $name (no ROM)"; return; }
  if "$NDS_RUN" "$@" "$out/$name.nds" >"$out/$name.log" 2>&1 &&
    grep -q "$text" "$out/$name.log"; then
    ok "run $name"
  else
    bad "run $name"
    tail -20 "$out/$name.log"
  fi
}

# pixels NAME X,Y=RRGGBB...: check pixels of the screenshot NAME.png.
pixels() {
  name=$1
  shift
  if python3 "$here/tests/check-pixels.py" "$out/$name.png" "$@"; then
    ok "$name pixels"
  else
    bad "$name pixels"
  fi
}

for opt in O0 O2 Os; do
  build "abitest-$opt" "$here/tests/abitest.c" "-$opt"
  run "abitest-$opt" '^PASS$'
done
build hello "$here/examples/hello.c" -O2
run hello "hello done" -s "$out/hello.png"
# The top screen has the gradient; the bottom screen has the console.
pixels hello 0,0=000084 255,191=f8f884 255,383=000000
build keys "$here/examples/keys.c" -O2
# Press A at frame 60: the program stops and the runner takes the picture.
run keys "A pressed" -k 60:1 -k 62:0 -s "$out/keys.png"
pixels keys 30,30=ff0000 110,70=00ff00 190,110=0000ff 0,0=000063
for opt in O2 Os; do
  build "cxx26-$opt" "$here/tests/cxx26.cpp" "-$opt"
  run "cxx26-$opt" '^PASS$'
done

# ndspack: the logo comes from a file, and the CRCs are right.
head -c 156 /dev/urandom >"$out/logo.bin"
if $ndspack "$out/hello.elf" -7 "$ARM7" -o "$out/hello-logo.nds" -t LOGOTEST \
    -c ABCD -m 01 -r 3 --logo "$out/logo.bin" &&
  python3 - "$out/hello-logo.nds" "$out/logo.bin" <<'PY'
import struct, sys
rom = open(sys.argv[1], "rb").read()
logo = open(sys.argv[2], "rb").read()

def crc16(data, crc=0xFFFF):
    for byte in data:
        crc ^= byte
        for _ in range(8):
            crc = (crc >> 1) ^ (0xA001 if crc & 1 else 0)
    return crc

assert rom[0xC0:0x15C] == logo, "logo"
assert rom[0:0x12] == b"LOGOTEST\0\0\0\0ABCD01", rom[0:0x12]
assert rom[0x1E] == 3, "version"
logo_crc, hdr_crc = struct.unpack_from("<HH", rom, 0x15C)
assert logo_crc == crc16(logo), "logo CRC"
assert hdr_crc == crc16(rom[:0x15E]), "header CRC"
size = struct.unpack_from("<I", rom, 0x80)[0]
assert size <= len(rom), "ROM size"
PY
then
  ok "ndspack header"
else
  bad "ndspack header"
fi
exit $fail
