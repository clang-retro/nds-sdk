# Using the SDK

## The two processors

A DS program has two parts, and you link each part separately:

| Part | CPU | Config file | Sysroot | Library |
| --- | --- | --- | --- | --- |
| ARM9 | ARM946E-S (ARMv5TE) | `nds-arm9.cfg` | `armv5te-nds` | `libnds9.a` |
| ARM7 | ARM7TDMI (ARMv4T) | `nds-arm7.cfg` | `armv4t-nds` | `libnds7.a` |

Most programs have ARM9 code only. The ARM7 part then is the default
ARM7 program of the SDK (`armv4t-nds/share/nds-sdk/default_arm7.elf`,
the `main_core` program of BlocksDS). It controls sound, the touch
screen, the real-time clock, the power and Wi-Fi, and it answers the
FIFO requests of libnds on the ARM9.

## Compile and link

```sh
clang --config=nds-arm9.cfg -std=gnu23 -O2 game.c -o game.elf
clang++ --config=nds-arm9.cfg -std=c++26 -O2 game.cpp -o game.elf
clang --config=nds-arm7.cfg -std=gnu23 -Os arm7.c -o arm7.elf
```

The config files select the CPU, Thumb code, soft floating point, the
sysroot, the BlocksDS start code and linker scripts, and libnds. They
also define `__NDS__`, `__BLOCKSDS__` and `ARM9` or `ARM7`, as the
BlocksDS makefiles do.

Use `-std=gnu23` (or `-std=c23`) for C. The libnds headers use C23
features. Use `-std=c++26` or an older standard for C++.

`#include <nds.h>` gives all of libnds. The
[libnds documentation](https://blocksds.skylyrac.net/libnds/) of
BlocksDS applies, because the SDK compiles the same sources.

## Code in ARM or Thumb

The config files make Thumb code. For a function that must be fast, use
`ARM_CODE`, and put it in ITCM with `ITCM_CODE`:

```c
ITCM_CODE ARM_CODE void mix(int *dst, const int *src, int n);
```

lld adds the interworking code for calls between ARM and Thumb.

## Atomic operations and threads

The two CPUs have no atomic instructions. The SDK has the
`__atomic_*` and `__sync_*` functions: each one disables interrupts
during the operation. Thus `<stdatomic.h>` and `std::atomic` work, for
sizes up to 8 bytes. The config files turn off the `-Watomic-alignment`
warning, because these calls are correct.

libnds has cooperative threads (`cothread_create()`,
`cothread_yield()`). picolibc in the sysroots has thread-local storage
and locks for these threads, so `thread_local` data and `malloc()` are
safe in each thread.

## C++

`armv5te-nds` has libc++, libc++abi and libunwind with exceptions and
RTTI. These parts of the library are not there: `std::thread`,
`std::filesystem`, the clocks and `std::random_device`. The ARM7 sysroot
has no C++ library.

## Make the ROM

`ndspack.py` makes the `.nds` file from the ELF files of the two parts.
Refer to [Making a ROM](rom.md).
