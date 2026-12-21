# Building the sysroots

`build-sysroot.sh` makes the `armv5te-nds` (ARM9) and `armv4t-nds`
(ARM7) sysroots. `build-libcxx.sh` adds the C++ libraries to
`armv5te-nds`.

## What you need

- The clang-retro toolchain (clang, lld, `llvm-ar`).
- A checkout of [clang-retro/picolibc](https://github.com/clang-retro/picolibc).
- A checkout of [clang-retro/llvm](https://github.com/clang-retro/llvm).
  The scripts use its `compiler-rt`, `runtimes`, `libcxx`, `libcxxabi`,
  `libunwind` and `cmake` directories.
- The BlocksDS sources. `tools/get-blocksds.sh DIR` gets the tested
  versions of libnds (with its `fatfs` submodule) and of the BlocksDS
  `sdk` repository.
- meson, ninja, CMake 3.31 or later, and Pillow.

## Build

```sh
tools/get-blocksds.sh /path/to/blocksds
BIN=/path/to/toolchain/bin LLVM_SRC=/path/to/llvm \
PICOLIBC_SRC=/path/to/picolibc LIBNDS_SRC=/path/to/blocksds/libnds \
BLOCKSDS_SRC=/path/to/blocksds/sdk ./build-sysroot.sh /path/to/toolchain
BIN=/path/to/toolchain/bin LLVM_SRC=/path/to/llvm \
./build-libcxx.sh /path/to/toolchain/armv5te-nds
cp cfg/nds-arm9.cfg cfg/nds-arm7.cfg /path/to/toolchain/bin/
```

`build-sysroot.sh` writes the two sysroots into its output directory.
`WORK` sets the build directory (default: `./build-nds` and
`./build-nds-cxx`). Run `build-libcxx.sh` after `build-sysroot.sh`.

## What the script does

1. It copies libnds and applies `patches/libnds/`. The patches change
   assembly syntax that only GNU as accepts, and they make
   `sys/dirent.h` agree with picolibc.
2. It copies the BlocksDS start code, linker scripts and ARM7 program,
   and applies `patches/blocksds/`. The patches change the linker
   scripts for lld (a `PT_TLS` program header and explicit memory
   regions) and assembly syntax.
3. It makes the two pictures of libnds into C with `tools/nds-gfx.py`,
   in place of grit.
4. For each CPU, it builds picolibc (with thread-local storage and
   locks), the compiler-rt builtins (ARM code), and libnds with the SDK
   files of `lib/`.
5. It links the default ARM7 program.

## What the sysroots have

| Path | What it is |
| --- | --- |
| `include/` | The picolibc headers, the libnds headers, `ndslog.h` (ARM9) and (after `build-libcxx.sh`) `c++/v1/`. |
| `lib/libc.a`, `lib/libm.a` | picolibc, Thumb code. |
| `lib/libclang_rt.builtins.a` | The compiler-rt builtins, ARM code. |
| `lib/libnds9.a`, `lib/libnds7.a` | libnds, FatFs (ARM9) and the SDK files. |
| `lib/crt0.o`, `lib/*.ld`, `lib/*.mem` | The BlocksDS start code and linker scripts. |
| `lib/libc++.a`, `lib/libc++abi.a`, `lib/libunwind.a` | The C++ libraries (ARM9 only). |
| `share/nds-sdk/ndspack.py` | The ROM tool (ARM9 sysroot). |
| `share/nds-sdk/default_arm7.elf` | The default ARM7 program (ARM7 sysroot). |
| `share/licenses/` | The licenses of all of the parts. |

All of the files can be redistributed.
