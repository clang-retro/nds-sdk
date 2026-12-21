/*
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 * Copyright (c) 2026 clang-retro contributors
 *
 * Frame buffer graphics and keys: three rectangles and a moving square on
 * the top screen. Press A to stop. The test presses A after some frames
 * and checks pixels of the screenshot.
 */
#include <nds.h>
#include <stdio.h>

#include <ndslog.h>

/** Fill a rectangle of the frame buffer in VRAM bank A. */
static void rect(int x, int y, int w, int h, u16 color)
{
  for (int j = y; j < y + h; j++)
    for (int i = x; i < x + w; i++)
      VRAM_A[j * SCREEN_WIDTH + i] = color;
}

/** Draw the rectangles, then move a square until A is pressed. */
int main(void)
{
  consoleDemoInit();
  ndslog_init();
  videoSetMode(MODE_FB0);
  vramSetBankA(VRAM_A_LCD);
  rect(0, 0, SCREEN_WIDTH, SCREEN_HEIGHT, RGB15(0, 0, 12));
  rect(20, 20, 40, 30, RGB15(31, 0, 0));
  rect(100, 60, 40, 30, RGB15(0, 31, 0));
  rect(180, 100, 40, 30, RGB15(0, 0, 31));
  printf("Press A to stop.\n");

  int x = 10, dx = 2;
  for (;;) {
    swiWaitForVBlank();
    scanKeys();
    if (keysDown() & KEY_A)
      break;
    rect(x, 160, 8, 8, RGB15(0, 0, 12));
    x += dx;
    if (x <= 0 || x >= SCREEN_WIDTH - 8)
      dx = -dx;
    rect(x, 160, 8, 8, RGB15(31, 31, 31));
  }
  puts("keys: A pressed");
  return 0;
}
