# nds-sdk

[![built with clang-retro](https://clang-retro.github.io/assets/brand/badges/built-with.svg)](https://clang-retro.github.io/)

The DS SDK lets you make Nintendo DS programs with clang from
[clang-retro/llvm](https://github.com/clang-retro/llvm). A program has
two parts: ARM9 code (ARM946E-S) and ARM7 code (ARM7TDMI). The SDK has
libnds, start code and linker scripts from
[BlocksDS](https://github.com/blocksds) (zlib and MPL-2.0), a C library
([picolibc](https://github.com/clang-retro/picolibc)), C++26 with
libc++, a default ARM7 program, and a tool that makes the `.nds` ROM.
The tests run in DeSmuME. You can redistribute all of the files. The SDK
has no Nintendo files: the ROM tool reads the header logo from a file
that you supply.

## Quick start

Build the sysroots ([Building the sysroots](docs/building.md)), put the
two files of `cfg/` next to clang, then:

```sh
clang --config=nds-arm9.cfg -std=gnu23 -O2 hello.c -o hello.elf
python3 armv5te-nds/share/nds-sdk/ndspack.py hello.elf -o hello.nds -t HELLO
```

To start a CMake project, use the [CMake template](https://github.com/clang-retro/cmake-template):

```sh
cmake -B build -DCLANG_RETRO_TARGET=nds-arm9
cmake --build build
```

Refer to [Start a CMake project](docs/cmake.md).

## Documentation

- [Using the SDK](docs/using.md)
- [Memory and sections](docs/memory.md)
- [Making a ROM](docs/rom.md)
- [Tests and DeSmuME](docs/testing.md)
- [Building the sysroots](docs/building.md)
- [Not there yet](docs/status.md)
- [Contributing](CONTRIBUTING.md)

## License

The SDK is under the Apache License v2.0 with LLVM Exceptions, the
license of the LLVM Project. The parts from BlocksDS keep their
licenses. Refer to [LICENSE](LICENSE) and [docs/license.md](docs/license.md).
