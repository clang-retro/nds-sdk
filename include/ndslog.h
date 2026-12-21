/*
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 * Copyright (c) 2026 clang-retro contributors
 *
 * ndslog.h: a text log in main RAM that the test runner (tools/nds-run)
 * reads, for programs that run in an emulator without a screen.
 *
 * ndslog_init() sends stdout and stderr to the log, to the debug output
 * of no$gba and melonDS (nocashWrite), and to the libnds console if it
 * was set up before. Link with -Wl,--wrap=_exit to write "[nds-exit N]"
 * at the end of the program: the runner stops with status N.
 */
#ifndef NDSLOG_H
#define NDSLOG_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** The size of the text area of the log. */
#define NDSLOG_SIZE 16384

/** The log. The runner finds it in RAM by its magic text. */
struct NdsLog {
  char magic[8];          /**< "NDSLOG1" */
  volatile uint32_t len;  /**< bytes of text */
  char text[NDSLOG_SIZE]; /**< the text */
};

/** Send stdout and stderr to the log (and to the outputs that they had). */
void ndslog_init(void);

/** Add @p len bytes of @p s to the log. */
void ndslog_write(const char *s, size_t len);

#ifdef __cplusplus
}
#endif

#endif
