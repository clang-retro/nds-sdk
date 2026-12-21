/*
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 * Copyright (c) 2026 clang-retro contributors
 *
 * The RAM log of ndslog.h. The build adds this file to libnds9.a only.
 */
#include <ndslog.h>
#include <nds.h>
#include <stdio.h>
#include <string.h>

/** The log: in the uncached mirror of main RAM it does not need a cache
 * flush, but the variable is in normal RAM; ndslog_write() flushes. */
struct NdsLog __ndslog __attribute__((aligned(32)));

/** The outputs of stdout and stderr before ndslog_init(). */
extern ConsoleOutFn libnds_stdout_write, libnds_stderr_write;
static ConsoleOutFn old_out, old_err;

/** Add text to the log and write the log to RAM. */
void ndslog_write(const char *s, size_t len)
{
  if (__ndslog.len + len > NDSLOG_SIZE)
    len = NDSLOG_SIZE - __ndslog.len;
  memcpy(__ndslog.text + __ndslog.len, s, len);
  __ndslog.len += len;
  DC_FlushRange(&__ndslog, sizeof __ndslog);
}

/** Write stdout text to the log, the debugger and the old output. */
static ssize_t log_out(const char *s, size_t len)
{
  ndslog_write(s, len);
  nocashWrite(s, (int)len);
  if (old_out)
    old_out(s, len);
  return (ssize_t)len;
}

/** Write stderr text to the log, the debugger and the old output. */
static ssize_t log_err(const char *s, size_t len)
{
  ndslog_write(s, len);
  nocashWrite(s, (int)len);
  if (old_err)
    old_err(s, len);
  return (ssize_t)len;
}

/** Set up the log and send stdout and stderr to it. */
void ndslog_init(void)
{
  memcpy(__ndslog.magic, "NDSLOG1", 8);
  __ndslog.len = 0;
  DC_FlushRange(&__ndslog, sizeof __ndslog);
  old_out = libnds_stdout_write;
  old_err = libnds_stderr_write;
  consoleSetCustomStdout(log_out);
  consoleSetCustomStderr(log_err);
}

void __real__exit(int code) __attribute__((noreturn));
void __wrap__exit(int code) __attribute__((noreturn));

/** With -Wl,--wrap=_exit: write the exit marker, then exit. */
void __wrap__exit(int code)
{
  fflush(stdout);
  fflush(stderr);
  char marker[32];
  int n = snprintf(marker, sizeof marker, "[nds-exit %d]\n", code);
  ndslog_write(marker, (size_t)n);
  for (;;)
    swiWaitForVBlank();
}
