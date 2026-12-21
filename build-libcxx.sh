#!/bin/sh
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
# Copyright (c) 2026 clang-retro contributors
#
# Build the C++ libraries of the armv5te-nds sysroot (the ARM9): libc++ (C++26 and
# older), libc++abi and libunwind, with exceptions and RTTI, as Thumb
# code for the ARM946E-S.
#
#   BIN=... LLVM_SRC=... ./build-libcxx.sh OUT
#
#   BIN       directory with clang, clang++, llvm-ar and the other tools
#   LLVM_SRC  clang-retro/llvm checkout (runtimes, libcxx, libcxxabi,
#             libunwind)
#   WORK      build directory (default: ./build-nds-cxx)
#
# OUT must already have picolibc and the builtins (build-sysroot.sh). The
# libraries have no threads, no file system and no time zone database. A
# program built with -fno-exceptions links with the same libraries.
set -e
out=${1:?usage: build-libcxx.sh OUT}
: "${BIN:?set BIN}" "${LLVM_SRC:?set LLVM_SRC}"
WORK=${WORK:-$PWD/build-nds-cxx}
mkdir -p "$WORK"
out=$(cd "$out" && pwd) WORK=$(cd "$WORK" && pwd)
target=armv5te-none-eabi
common="-mcpu=arm946e-s -mthumb -mfloat-abi=soft --sysroot=$out -ffunction-sections -fdata-sections"

rm -rf "$WORK/cxx" "$WORK/install"
cmake -G Ninja -S "$LLVM_SRC/runtimes" -B "$WORK/cxx" \
  -DLLVM_ENABLE_RUNTIMES="libunwind;libcxx;libcxxabi" \
  -DCMAKE_SYSTEM_NAME=Generic -DCMAKE_BUILD_TYPE=MinSizeRel \
  -DCMAKE_C_COMPILER="$BIN/clang" -DCMAKE_CXX_COMPILER="$BIN/clang++" \
  -DCMAKE_ASM_COMPILER="$BIN/clang" \
  -DCMAKE_C_COMPILER_TARGET=$target -DCMAKE_CXX_COMPILER_TARGET=$target \
  -DCMAKE_ASM_COMPILER_TARGET=$target \
  -DCMAKE_C_FLAGS="$common -fexceptions" \
  -DCMAKE_CXX_FLAGS="$common -frtti -fexceptions -D_GNU_SOURCE -D__NDS__ -DARM9" \
  -DCMAKE_ASM_FLAGS="-mcpu=arm946e-s -mthumb" \
  -DCMAKE_AR="$BIN/llvm-ar" -DCMAKE_RANLIB="$BIN/llvm-ranlib" \
  -DCMAKE_NM="$BIN/llvm-nm" \
  -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY \
  -DCMAKE_INSTALL_PREFIX="$WORK/install" \
  -DLIBUNWIND_ENABLE_SHARED=OFF -DLIBUNWIND_ENABLE_THREADS=OFF \
  -DLIBUNWIND_IS_BAREMETAL=ON -DLIBUNWIND_INCLUDE_TESTS=OFF \
  -DLIBUNWIND_USE_COMPILER_RT=ON \
  -DLIBCXX_ENABLE_SHARED=OFF -DLIBCXX_ENABLE_EXCEPTIONS=ON \
  -DLIBCXX_ENABLE_RTTI=ON -DLIBCXX_ENABLE_THREADS=OFF \
  -DLIBCXX_ENABLE_MONOTONIC_CLOCK=OFF -DLIBCXX_ENABLE_LOCALIZATION=ON \
  -DLIBCXX_ENABLE_WIDE_CHARACTERS=ON -DLIBCXX_ENABLE_UNICODE=ON \
  -DLIBCXX_ENABLE_FILESYSTEM=OFF -DLIBCXX_ENABLE_RANDOM_DEVICE=OFF \
  -DLIBCXX_ENABLE_TIME_ZONE_DATABASE=OFF -DLIBCXX_INCLUDE_BENCHMARKS=OFF \
  -DLIBCXX_INCLUDE_TESTS=OFF -DLIBCXX_USE_COMPILER_RT=ON \
  -DLIBCXX_CXX_ABI=libcxxabi -DRUNTIMES_USE_LIBC=picolibc \
  -DLIBCXXABI_ENABLE_SHARED=OFF -DLIBCXXABI_ENABLE_EXCEPTIONS=ON \
  -DLIBCXXABI_ENABLE_THREADS=OFF -DLIBCXXABI_BAREMETAL=ON \
  -DLIBCXXABI_NON_DEMANGLING_TERMINATE=ON \
  -DLIBCXXABI_USE_LLVM_UNWINDER=ON -DLIBCXXABI_ENABLE_STATIC_UNWINDER=ON \
  -DLIBCXXABI_USE_COMPILER_RT=ON -DLIBCXXABI_INCLUDE_TESTS=OFF \
  >"$WORK/cxx.log" 2>&1 || { tail -20 "$WORK/cxx.log"; exit 1; }
ninja -C "$WORK/cxx" install-cxx install-cxxabi install-unwind \
  >>"$WORK/cxx.log" 2>&1 ||
  { grep -E 'error|FAILED' "$WORK/cxx.log" | head -20; exit 1; }
mkdir -p "$out/include/c++"
rm -rf "$out/include/c++/v1"
cp -R "$WORK/install/include/c++/v1" "$out/include/c++/v1"
cp "$WORK/install/lib/libc++.a" "$WORK/install/lib/libc++abi.a" \
  "$WORK/install/lib/libunwind.a" "$out/lib/"
mkdir -p "$out/share/licenses"
cp "$LLVM_SRC/libcxx/LICENSE.TXT" "$out/share/licenses/libcxx-LICENSE"
echo "C++ libraries written to $out"
