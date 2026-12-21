# Not there yet

These parts are not in the SDK at this time:

- **DSi mode.** `ndspack.py` makes DS-mode ROMs only. A DSi-mode ROM
  needs the extended header and the DSi segments.
- **NitroFS.** The ROM has an empty file system. The NitroFS functions
  of libnds find no files.
- **Sound and graphics tools.** The SDK has no Maxmod, no grit and no
  sound converter. `tools/nds-gfx.py` converts only the two pictures of
  libnds.
- **C++ on the ARM7.** The ARM7 sysroot has no libc++.
- **Other emulators and hardware.** The tests run in DeSmuME 0.9.11
  only. melonDS and tests on hardware are next.
- **The toolchain release.** The sysroots are not yet in the clang-retro
  release packages and `install.sh`. Build them with `build-sysroot.sh`.
