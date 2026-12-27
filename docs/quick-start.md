# Quick start

1. Build the sysroots. Refer to [Building the sysroots](building.md).
2. Put the two files of `cfg/` in the directory of clang.
3. Compile the program and make the ROM:

```sh
clang --config=nds-arm9.cfg -std=gnu23 -O2 hello.c -o hello.elf
python3 armv5te-nds/share/nds-sdk/ndspack.py hello.elf -o hello.nds -t HELLO
```

The ROM tool reads the header logo from a file that you supply. The SDK
does not include Nintendo files. Refer to [Making a ROM](rom.md).

To start a CMake project, use the
[CMake template](https://github.com/clang-retro/cmake-template):

```sh
cmake -B build -DCLANG_RETRO_TARGET=nds-arm9
cmake --build build
```

Refer to [Start a CMake project](cmake.md).
