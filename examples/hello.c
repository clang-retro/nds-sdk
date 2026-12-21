/*
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 * Copyright (c) 2026 clang-retro contributors
 *
 * Hello world on the two screens of the DS, with the libnds console.
 */
#include <nds.h>
#include <stdio.h>

#include <ndslog.h>

/** Print on the bottom screen, draw on the top screen, then wait. */
int main(void)
{
  consoleDemoInit();
  ndslog_init();
  videoSetMode(MODE_FB0);
  vramSetBankA(VRAM_A_LCD);
  for (int y = 0; y < 192; y++)
    for (int x = 0; x < 256; x++)
      VRAM_A[y * 256 + x] = RGB15(x >> 3, y * 31 / 191, 16);

  printf("Hello from clang on the DS!\n\n");
  printf("ARM9: ARM946E-S, %s code\n", __thumb__ ? "Thumb" : "ARM");
  printf("DSi mode: %s\n", isDSiMode() ? "yes" : "no");
  printf("printf: %d %x %.3f\n", 42, 0xbeefu, 3.14159);
  for (int i = 0; i < 10; i++)
    swiWaitForVBlank();
  puts("hello done");
  return 0;
}
