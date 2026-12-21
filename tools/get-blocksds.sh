#!/bin/sh
# SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
# Copyright (c) 2026 clang-retro contributors
#
# Get the tested versions of the BlocksDS sources that build-sysroot.sh
# uses: libnds with its fatfs submodule, and the BlocksDS sdk (start code,
# linker scripts and the default ARM7 program). These are open-source
# files (zlib, MPL-2.0 and FatFs licenses), not Nintendo files.
#
#   tools/get-blocksds.sh DIR
#
# DIR gets libnds/ and sdk/. Set LIBNDS_SRC=DIR/libnds and
# BLOCKSDS_SRC=DIR/sdk for build-sysroot.sh.
set -e
dir=${1:?usage: get-blocksds.sh DIR}
LIBNDS_COMMIT=db008355cc62716fcdc4412f8762a757982c5821
SDK_COMMIT=600d75dc75d1b98b25a5d39551494809ad06c167

# fetch URL COMMIT DIR: get one commit of a repository, without history.
fetch() {
  rm -rf "$3"
  git init -q "$3"
  git -C "$3" fetch -q --depth 1 "$1" "$2"
  git -C "$3" -c advice.detachedHead=false checkout -q FETCH_HEAD
}

mkdir -p "$dir"
fetch https://github.com/blocksds/libnds "$LIBNDS_COMMIT" "$dir/libnds"
fatfs=$(git -C "$dir/libnds" ls-tree HEAD fatfs | awk '{print $3}')
fetch https://github.com/blocksds/wf-fatfs "$fatfs" "$dir/libnds/fatfs"
fetch https://github.com/blocksds/sdk "$SDK_COMMIT" "$dir/sdk"
