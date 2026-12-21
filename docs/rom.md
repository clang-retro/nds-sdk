# Making a ROM

`ndspack.py` packs the ARM9 and ARM7 programs into a `.nds` ROM. The
sysroot has it in `armv5te-nds/share/nds-sdk/ndspack.py`.

```sh
python3 ndspack.py game.elf -o game.nds -t "MY GAME" -c ABCD -m 01 \
  -b "My game;by me"
python3 ndspack.py game.elf -7 arm7.elf -o game.nds
```

| Option | What it does |
| --- | --- |
| `-7 ARM7.elf` | The ARM7 program. Without it, the tool uses `default_arm7.elf` of the SDK. |
| `-o GAME.nds` | The output file. |
| `-t TITLE` | The title in the header, up to 12 characters. |
| `-c CODE` | The game code, 4 characters (default `####`). |
| `-m MAKER` | The maker code, 2 characters (default `00`). |
| `-r VERSION` | The ROM version, 0 to 255. |
| `-b TEXT` | The banner text, up to 3 lines with `;` between them. |
| `--logo FILE` | The logo bytes: a file of 156 bytes, or a DS ROM that you own. |

## What the tool writes

- The header (`0x0000` to `0x3FFF`), with the entry points, the load
  addresses and the sizes of the two programs, and the two CRCs.
- The ARM9 binary at `0x4000`, then the ARM7 binary.
- An empty file system (FNT and FAT), so the ROM has no NitroFS files.
- A banner with the title text and an empty icon.

The tool reads the `PT_LOAD` segments of the ELF files. It does not pack
the DSi segments (the ROM runs in DS mode, also on a DSi).

## The logo

The DS firmware starts a game card only when the header has the Nintendo
logo. The SDK does not have the logo, because it cannot be
redistributed. Give `--logo` to put it in the header. Without `--logo`,
the logo area is zero. Emulators that start the ROM directly and flash
cards do not need the logo.
