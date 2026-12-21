# License

Copyright (C) clang-retro contributors.

The files that clang-retro wrote are free software under the Apache
License v2.0 with LLVM Exceptions (`Apache-2.0 WITH LLVM-exception`), the
license of the LLVM Project. The full text is in [LICENSE](../LICENSE).

The sysroots also have parts with other licenses. Each sysroot keeps the
license texts in `share/licenses/`:

| Part | License | File |
| --- | --- | --- |
| libnds (BlocksDS) | zlib | `libnds-LICENSE` |
| FatFs (in libnds9) | FatFs license (BSD style) | `fatfs-LICENSE` |
| Start code and linker scripts (BlocksDS) | MPL-2.0; the linker scripts are also FSFAP | `blocksds-crts-MPL-2.0` |
| Default ARM7 program (BlocksDS) | zlib | `arm7-main-core-COPYING` |
| picolibc | BSD licenses | `picolibc-COPYING` |
| compiler-rt and libc++ | Apache-2.0 WITH LLVM-exception | `compiler-rt-LICENSE`, `libcxx-LICENSE` |

The repository has the patches to the BlocksDS files, not the files. The
patches have the licenses of the files that they change.

The SDK has no files from the Nintendo SDK, from the DS BIOS or
firmware, or from game cards. It does not have the Nintendo logo of the
ROM header: `ndspack.py` reads it from a file that the user supplies.
