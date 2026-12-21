# Tests and DeSmuME

`tests/run-tests.sh` builds the examples and the tests and runs them in
DeSmuME. DeSmuME uses its own replacement BIOS and firmware, so the tests
need no Nintendo file.

## The RAM log

A program on the DS has no standard output that an emulator shows.
`ndslog.h` gives a text log in main RAM:

```c
#include <ndslog.h>

int main(void)
{
    consoleDemoInit();   /* optional: also show the text on the screen */
    ndslog_init();       /* stdout and stderr go to the log */
    printf("PASS\n");
    return 0;
}
```

Link the test with `-Wl,--wrap=_exit`. Then `exit()` and the return from
`main()` write `[nds-exit N]` to the log, and the runner stops with
status N. `ndslog_init()` also sends the text to the debug output of
no$gba and melonDS.

## nds-run

`tools/nds-run.c` is a small libretro front end. It runs a ROM in the
DeSmuME libretro core without a window. Build it, and install the core
(Ubuntu: `libretro-desmume`):

```sh
cc -O2 tools/nds-run.c -o nds-run -ldl -lz
./nds-run -f 600 -s shot.png game.nds
```

| Option | What it does |
| --- | --- |
| `-c CORE.so` | The libretro core (default: the core of `libretro-desmume`). |
| `-f FRAMES` | Stop after this many frames (default 900). |
| `-s SHOT.png` | Write a screenshot of the two screens (256 x 384) when the program stops. |
| `-k FRAME:KEYS` | From FRAME on, hold the keys of the bit mask KEYS (bit 0 is A). |
| `-v` | Also show the messages of the core. |

The tool prints the text of the log on standard output. When the frames
run out, the status is 124. The tool runs the core with its interpreter,
because the JIT of DeSmuME 0.9.11 does not stop the ARM9 at a wait for
an interrupt (`swiWaitForVBlank()`).

## What the tests check

| Test | What it checks |
| --- | --- |
| `tests/abitest.c` | The start code, the ITCM and DTCM sections, ARM and Thumb interworking, 64-bit and soft-float helpers, `malloc`, `setjmp`, threads with `thread_local` data, atomic operations, the divide and square root hardware, timer interrupts, DMA, `memcpy` and `memset`, a FIFO request to the ARM7. |
| `examples/hello.c` | The libnds console, `printf` and the frame buffer; the test checks pixels of the screenshot. |
| `examples/keys.c` | The keys (the runner presses A) and the frame buffer; the test checks pixels. |
| `tests/cxx26.cpp` | C++26 with libc++: ranges, `std::format`, coroutines, exceptions, RTTI. |
| `ndspack.py` | The header fields, the logo from a file, the two CRCs. |

The `check` workflow runs the tests for each pull request and each push
to `main`.
