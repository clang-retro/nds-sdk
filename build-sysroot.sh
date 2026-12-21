#!/bin/sh
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
# Copyright (c) 2026 clang-retro contributors
#
# Build the two sysroots of the Nintendo DS SDK:
#
#   OUT/armv5te-nds  the ARM9 (ARM946E-S): picolibc, compiler-rt, libnds9
#   OUT/armv4t-nds   the ARM7 (ARM7TDMI): picolibc, compiler-rt, libnds7,
#                    and the default ARM7 program
#
# libnds, its start code and linker scripts, and the default ARM7 program
# come from BlocksDS (zlib and MPL-2.0 licenses). patches/libnds/ makes
# libnds build with clang. All of the files can be redistributed.
#
#   BIN=... LLVM_SRC=... PICOLIBC_SRC=... LIBNDS_SRC=... BLOCKSDS_SRC=... \
#     ./build-sysroot.sh OUT
#
#   BIN           directory with clang, llvm-ar and the other LLVM tools
#   LLVM_SRC      clang-retro/llvm checkout (compiler-rt)
#   PICOLIBC_SRC  clang-retro/picolibc checkout
#   LIBNDS_SRC    BlocksDS libnds checkout, with its fatfs submodule
#                 (tools/get-blocksds.sh gets the tested versions)
#   BLOCKSDS_SRC  BlocksDS sdk checkout (sys/crts and sys/arm7)
#   WORK          build directory (default: ./build-nds)
#
# The script needs Pillow (python3 -m pip install pillow) for the two
# pictures of libnds.
set -e
out=${1:?usage: build-sysroot.sh OUT}
: "${BIN:?set BIN}" "${LLVM_SRC:?set LLVM_SRC}" "${PICOLIBC_SRC:?set PICOLIBC_SRC}"
: "${LIBNDS_SRC:?set LIBNDS_SRC}" "${BLOCKSDS_SRC:?set BLOCKSDS_SRC}"
here=$(cd "$(dirname "$0")" && pwd)
WORK=${WORK:-$PWD/build-nds}
mkdir -p "$out" "$WORK"
out=$(cd "$out" && pwd) WORK=$(cd "$WORK" && pwd)
PATH=$BIN:$PATH
export PATH

# run LOG CMD...: run CMD with its output in $WORK/LOG; show the errors
# and stop if it fails.
run() {
  log=$WORK/$1
  shift
  "$@" >>"$log" 2>&1 || { grep -E 'error:|FAILED' "$log" | tail -20; exit 1; }
}

# A copy of libnds with the clang patches.
rm -rf "$WORK/libnds"
cp -R "$LIBNDS_SRC" "$WORK/libnds"
rm -rf "$WORK/libnds/.git"
for p in "$here"/patches/libnds/*.patch; do
  patch -d "$WORK/libnds" -p1 --quiet <"$p"
done
# A copy of the BlocksDS start code and linker scripts, patched the same way.
rm -rf "$WORK/blocksds"
mkdir -p "$WORK/blocksds/sys"
cp -R "$BLOCKSDS_SRC/sys/crts" "$BLOCKSDS_SRC/sys/arm7" "$WORK/blocksds/sys/"
for p in "$here"/patches/blocksds/*.patch; do
  patch -d "$WORK/blocksds" -p1 --quiet <"$p"
done
gen=$WORK/libnds-gfx
python3 "$here/tools/nds-gfx.py" font "$WORK/libnds/graphics/default_font.png" default_font "$gen"
python3 "$here/tools/nds-gfx.py" tilemap "$WORK/libnds/graphics/keyboardGfx.png" keyboardGfx "$gen"

# build_cpu ARCH CPU NAME DEFINE: build the sysroot OUT/ARCH-nds.
build_cpu() {
  arch=$1 cpu=$2 name=$3 define=$4
  sys=$out/$arch-nds
  w=$WORK/$arch
  target=$arch-none-eabi
  cflags="--target=$target -mcpu=$cpu -mthumb -mfloat-abi=soft"
  rm -rf "$w" "$sys"
  mkdir -p "$w" "$sys/include" "$sys/lib"
  : >"$WORK/$arch.log"

  # picolibc: thread-local storage and locks for the cothreads of libnds;
  # libnds has the standard streams and the system calls.
  run "$arch.log" meson setup "$w/picolibc" "$PICOLIBC_SRC" \
    --cross-file "$here/cross/thumb$arch-nds.txt" --buildtype=release \
    -Dc_std=c11 -Dmultilib=false -Dpicocrt=false -Dsemihost=false \
    -Dtests=false -Dposix-console=false -Dthread-local-storage=true \
    -Dspecsdir=none -Dmb-capable=true -Dio-long-long=true -Dio-pos-args=true \
    --prefix="$w/picolibc-install"
  run "$arch.log" ninja -C "$w/picolibc" install
  cp -R "$w/picolibc-install/include/." "$sys/include/"
  cp "$w/picolibc-install/lib/libc.a" "$w/picolibc-install/lib/libm.a" "$sys/lib/"

  # compiler-rt builtins, ARM code (the assembly files need conditional
  # instructions).
  run "$arch.log" cmake -G Ninja -S "$LLVM_SRC/compiler-rt/lib/builtins" -B "$w/builtins" \
    -DCMAKE_SYSTEM_NAME=Generic -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_C_COMPILER="$BIN/clang" -DCMAKE_ASM_COMPILER="$BIN/clang" \
    -DCMAKE_C_COMPILER_TARGET=$target -DCMAKE_ASM_COMPILER_TARGET=$target \
    -DCMAKE_C_FLAGS="--target=$target -mcpu=$cpu -marm -mfloat-abi=soft --sysroot=$sys -ffunction-sections" \
    -DCMAKE_ASM_FLAGS="--target=$target -mcpu=$cpu -marm -mfloat-abi=soft" \
    -DCMAKE_AR="$BIN/llvm-ar" -DCMAKE_RANLIB="$BIN/llvm-ranlib" -DCMAKE_NM="$BIN/llvm-nm" \
    -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY \
    -DCOMPILER_RT_DEFAULT_TARGET_ONLY=ON -DCOMPILER_RT_OS_DIR=nds \
    -DCOMPILER_RT_BAREMETAL_BUILD=ON
  run "$arch.log" ninja -C "$w/builtins"
  cp "$(find "$w/builtins/lib" -name 'libclang_rt.builtins*.a' | head -n 1)" \
    "$sys/lib/libclang_rt.builtins.a"

  # libnds, with the build options of its own makefiles.
  src=$WORK/libnds
  case $define in
  ARM9)
    dirs="source/arm9 source/common fatfs/source"
    inc="-Ifatfs/source -Isource/arm9/libc/fatfs -I$gen"
    extra="$gen/default_font.c $gen/keyboardGfx.c"
    opt=-O2 ;;
  *)
    dirs="source/arm7 source/common"
    inc= extra= opt=-Os ;;
  esac
  mkdir -p "$w/libnds"
  objs=
  for f in $(cd "$src" && find $dirs -name '*.c' -o -name '*.s' -o -name '*.cpp' | sort) $extra; do
    case $f in
    *.s) lang="-x assembler-with-cpp" ;;
    *.cpp) lang="-std=gnu++23 -fno-exceptions -fno-rtti" ;;
    *) lang=-std=gnu23 ;;
    esac
    o=$w/libnds/$(echo "$f" | tr / _).o
    (cd "$src" && run "$arch.log" clang $cflags --sysroot="$sys" $lang \
      -D__NDS__ -D__BLOCKSDS__ -D$define -DNDEBUG -DSTRUCT_MALLINFO_DECLARED=1 \
      -Iinclude -Isource -Isource/common/ndsabi $inc $opt -g \
      -fwrapv -fno-strict-aliasing -ffunction-sections -fdata-sections \
      -fomit-frame-pointer -c "$f" -o "$o")
    objs="$objs $o"
  done
  # The atomic functions that clang calls on these CPUs.
  # The SDK's own files: lib/common for both CPUs, lib/arm9 for the ARM9.
  sdkdirs=$here/lib/common
  [ "$define" = ARM9 ] && sdkdirs="$sdkdirs $here/lib/arm9"
  for f in $(find $sdkdirs -name '*.c' | sort); do
    o=$w/libnds/sdk_$(basename "$f").o
    run "$arch.log" clang $cflags --sysroot="$sys" -std=gnu23 -D__NDS__ -D$define -Os \
      -I"$here/include" -I"$src/include" -Wall -Wextra -Werror \
      -ffunction-sections -c "$f" -o "$o"
    objs="$objs $o"
  done
  rm -f "$sys/lib/$name.a"
  run "$arch.log" llvm-ar rcs "$sys/lib/$name.a" $objs
  cp -R "$src/include/." "$sys/include/"
  [ "$define" = ARM9 ] && cp "$here/include/ndslog.h" "$sys/include/"

  # The start code and the linker scripts of BlocksDS.
  crts=$WORK/blocksds/sys/crts
  case $define in
  ARM9)
    run "$arch.log" clang $cflags -marm -x assembler-with-cpp -D__NDS__ -DARM9 \
      -I"$src/include" -c "$crts/ds_arm9_crt0.s" -o "$sys/lib/crt0.o"
    cp "$crts/ds_arm9.ld" "$crts/ds_arm9.mem" "$crts/dsi_arm9.mem" "$sys/lib/" ;;
  *)
    run "$arch.log" clang $cflags -marm -x assembler-with-cpp -D__NDS__ -DARM7 \
      -I"$src/include" -c "$crts/ds_arm7_crt0.s" -o "$sys/lib/crt0.o"
    cp "$crts/ds_arm7.ld" "$sys/lib/" ;;
  esac

  mkdir -p "$sys/share/licenses"
  cp "$here/LICENSE" "$sys/share/licenses/nds-sdk-LICENSE"
  cp "$PICOLIBC_SRC/COPYING.picolibc" "$sys/share/licenses/picolibc-COPYING"
  cp "$LLVM_SRC/compiler-rt/LICENSE.TXT" "$sys/share/licenses/compiler-rt-LICENSE"
  cp "$src/licenses/LICENSE" "$sys/share/licenses/libnds-LICENSE"
  cp "$src/licenses/LICENSE.FatFs" "$sys/share/licenses/fatfs-LICENSE"
  cp "$crts/COPYING.mpl2" "$sys/share/licenses/blocksds-crts-MPL-2.0"
}

build_cpu armv5te arm946e-s libnds9 ARM9
build_cpu armv4t arm7tdmi libnds7 ARM7

# The default ARM7 program: BlocksDS main_core, with libnds only.
core=$WORK/blocksds/sys/arm7/main_core
mkdir -p "$out/armv4t-nds/share/nds-sdk"
sys7=$out/armv4t-nds
run armv4t.log clang --target=armv4t-none-eabi -mcpu=arm7tdmi -mthumb \
  -mfloat-abi=soft --sysroot="$sys7" -D__NDS__ -D__BLOCKSDS__ -DARM7 -Os \
  -DPICOLIBC_LONG_LONG_PRINTF_SCANF -fuse-ld=lld -nostartfiles \
  -ffunction-sections -fdata-sections "$sys7/lib/crt0.o" "$core/source/main.c" \
  -Wl,-T,ds_arm7.ld -Wl,--gc-sections \
  -lnds7 \
  -o "$sys7/share/nds-sdk/default_arm7.elf"
cp "$core/COPYING" "$out/armv4t-nds/share/licenses/arm7-main-core-COPYING"

# The tools.
mkdir -p "$out/armv5te-nds/share/nds-sdk"
cp "$here/tools/ndspack.py" "$out/armv5te-nds/share/nds-sdk/"
echo "Sysroots written to $out/armv5te-nds and $out/armv4t-nds"
