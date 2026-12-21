# Memory and sections

The linker scripts come from BlocksDS. These are the areas of the ARM9:

| Area | Address | Size | Use |
| --- | --- | --- | --- |
| Main RAM | `0x02000000` | 3.5 MiB (DS; the ARM7 uses the rest) | Code, data, BSS and the heap. |
| ITCM | `0x01FF0000` | 32 KiB | Fast code (`ITCM_CODE`). |
| DTCM | `0x02FF4000` | 16 KiB | Fast data (`DTCM_DATA`, `DTCM_BSS`) and the stacks. |

The start code copies the ITCM and DTCM sections from main RAM and sets
the BSS sections to zero before it calls the constructors and `main()`.

The ARM7 program runs from its 64 KiB of IWRAM and the 32 KiB of shared
WRAM (`0x037F8000` to `0x0380FFFF`). When it is large, it also uses the
end of main RAM (from `0x02380000`).

## Section attributes

| Attribute | Section |
| --- | --- |
| `ITCM_CODE` | Code in ITCM. |
| `ITCM_DATA`, `ITCM_BSS` | Data in ITCM. |
| `DTCM_DATA` | Data with a start value in DTCM. |
| `DTCM_BSS` | Data set to zero in DTCM. |
| `TWL_CODE`, `TWL_DATA`, `TWL_BSS` | DSi-only parts. `ndspack.py` does not pack them yet. |

## The data cache

The ARM9 has a data cache. DMA and the ARM7 do not see the cache. Before
DMA reads from main RAM, call `DC_FlushRange()` on the source. Before
the ARM9 reads data that DMA wrote, call `DC_InvalidateRange()` on it.

## Stacks and the heap

The stacks of the ARM9 are at the top of DTCM. The heap is the main RAM
after the BSS section. `malloc()` comes from picolibc.
