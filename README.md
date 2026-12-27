# nds-sdk

[![built with clang-retro](https://clang-retro.github.io/assets/brand/badges/built-with.svg)](https://clang-retro.github.io/)

The DS SDK lets you make Nintendo DS programs with clang from
[clang-retro/llvm](https://github.com/clang-retro/llvm). It has libnds,
start code and linker scripts from [BlocksDS](https://github.com/blocksds),
a C library, the C++ library, a default ARM7 program and a tool that
makes the ROM. The tests run in DeSmuME. You can redistribute all of
the files. The SDK does not include Nintendo files.

## Get started

- [Quick start](docs/quick-start.md)
- [Start a CMake project](docs/cmake.md).
- [Build the sysroots](docs/building.md)

## Documentation

- [Using the SDK](docs/using.md)
- [Memory and sections](docs/memory.md)
- [Making a ROM](docs/rom.md)
- [Tests and DeSmuME](docs/testing.md)
- [Not done yet](docs/status.md)
- [Contributing](CONTRIBUTING.md)

## License

The SDK is under the Apache License v2.0 with LLVM Exceptions, the
license of the LLVM Project. The parts from BlocksDS keep their licenses (zlib and MPL-2.0).
Refer to [LICENSE](LICENSE) and [docs/license.md](docs/license.md).
