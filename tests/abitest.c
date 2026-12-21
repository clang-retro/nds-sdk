/*
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 * Copyright (c) 2026 clang-retro contributors
 *
 * ABI and run-time test of the DS SDK (ARM9): ARM and Thumb interworking,
 * the ITCM and DTCM sections, 64-bit and floating-point helper functions,
 * the heap, setjmp, constructors, thread-local data and cooperative
 * threads, atomic operations, the divide and square root hardware,
 * timers, DMA and the FIFO to the ARM7. Each check prints a line; the
 * program prints "PASS" and returns 0, or "FAIL" and returns 1.
 */
#include <nds.h>
#include <setjmp.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <ndslog.h>

static int failures;

/** Print the result of one check and count the failures. */
static void check(const char *name, bool ok)
{
  printf("%-28s %s\n", name, ok ? "ok" : "WRONG");
  if (!ok)
    failures++;
}

/* Data in each RAM section. */
static int dtcm_value DTCM_DATA = 0x1234;
static int dtcm_bss_value DTCM_BSS;
static int data_value = 0x5678;
static int bss_value[4];
static int ctor_ran;
static thread_local int tls_value = 100;

/** A constructor: the start code must call it before main(). */
__attribute__((constructor)) static void ctor(void)
{
  ctor_ran = 0x600D;
}

/** ARM code in ITCM, called from Thumb code. */
ITCM_CODE ARM_CODE int arm_mul_add(int a, int b, int c)
{
  return a * b + c;
}

/** A Thumb function that ARM code calls through a pointer. */
__attribute__((noinline)) static int thumb_twice(int x)
{
  return 2 * x;
}

/** ARM code in ITCM that calls Thumb code in main RAM through a pointer. */
ITCM_CODE ARM_CODE int arm_call_thumb(int (*fn)(int), int x)
{
  return fn(x) + 1;
}

/** A structure returned in memory. */
struct Big {
  int a, b, c, d;
};

/** Return a structure in memory. */
__attribute__((noinline)) static struct Big make_big(int x)
{
  struct Big r = {x, x + 1, x + 2, x + 3};
  return r;
}

/** Sum @p n int arguments. */
static int sum_ints(int n, ...)
{
  va_list ap;
  va_start(ap, n);
  int s = 0;
  for (int i = 0; i < n; i++)
    s += va_arg(ap, int);
  va_end(ap);
  return s;
}

/** Give a double and long long through varargs. */
static double mix_args(int n, ...)
{
  va_list ap;
  va_start(ap, n);
  double d = va_arg(ap, double);
  long long l = va_arg(ap, long long);
  va_end(ap);
  return d + (double)l + n;
}

static volatile int timer_ticks;

/** The timer 0 interrupt: count it. */
static void timer_isr(void)
{
  timer_ticks++;
}

/** Check memcpy and memset on all alignments and sizes 0 to 80 against
 * a byte loop. */
static bool check_mem(void)
{
  static u8 src[128], dst[128], ref[128];
  for (int i = 0; i < 128; i++)
    src[i] = (u8)(i * 7 + 3);
  for (int so = 0; so < 4; so++)
    for (int dof = 0; dof < 4; dof++)
      for (int n = 0; n <= 80; n++) {
        memset(dst, 0xAA, sizeof dst);
        memset(ref, 0xAA, sizeof ref);
        for (int i = 0; i < n; i++)
          ref[dof + i] = src[so + i];
        if (memcpy(dst + dof, src + so, n) != dst + dof)
          return false;
        if (memcmp(dst, ref, sizeof dst))
          return false;
        memset(ref + dof, 0x5C, n);
        memset(dst + dof, 0x5C, n);
        if (memcmp(dst, ref, sizeof dst))
          return false;
      }
  return true;
}

static jmp_buf jb;

/** Jump back to main() with longjmp. */
__attribute__((noinline)) static void jump_back(int v)
{
  longjmp(jb, v);
}

static atomic_int shared_count;

/**
 * A cooperative thread: change its own copy of tls_value, add to the
 * shared counter and yield between the steps.
 */
static int worker(void *arg)
{
  int id = (int)(intptr_t)arg;
  tls_value = id;
  for (int i = 0; i < 100; i++) {
    atomic_fetch_add(&shared_count, 1);
    cothread_yield();
  }
  return tls_value == id ? id * 10 : -1;
}

/** Run the checks. */
int main(void)
{
  consoleDemoInit();
  ndslog_init();

  check("constructor", ctor_ran == 0x600D);
  check("DTCM data", dtcm_value == 0x1234 &&
                         ((uintptr_t)&dtcm_value & ~0x3FFFu) == 0x02FF4000);
  check("DTCM BSS zero", dtcm_bss_value == 0);
  check("main RAM data", data_value == 0x5678 && (uintptr_t)&data_value >> 24 == 2);
  check("BSS zero", bss_value[0] == 0 && bss_value[3] == 0);
  check("ARM code in ITCM", arm_mul_add(6, 7, 3) == 45 &&
                                ((uintptr_t)arm_mul_add >> 15) == 0x01FF0000 >> 15 &&
                                !((uintptr_t)arm_mul_add & 1));
  check("ARM calls Thumb", arm_call_thumb(thumb_twice, 20) == 41);
  struct Big b = make_big(10);
  check("struct return", b.a == 10 && b.d == 13);
  check("varargs", sum_ints(5, 1, 2, 3, 4, 5) == 15);
  check("varargs double and long long", mix_args(1, 2.5, 40LL) == 43.5);

  volatile long long x = 0x123456789LL, y = 1000;
  check("64-bit division", x / y == 4886718 && x % y == 345);
  volatile unsigned long long ux = 0xFFFFFFFFFFFFFFFFull;
  check("64-bit unsigned", ux / 3 == 0x5555555555555555ull);
  volatile double d = 2.0;
  volatile float f = 3.0f;
  char buf[64];
  double root = __builtin_sqrt(d), huge = d * 1e308;
  snprintf(buf, sizeof buf, "%.6f %.3f %g", root, (double)(f / 4), huge);
  check("soft float", !strcmp(buf, "1.414214 0.750 inf"));
  check("strtod", strtod("6.02214076e23", NULL) == 6.02214076e23);

  void *p = malloc(2 * 1024 * 1024);
  check("malloc 2 MiB", p && (uintptr_t)p >> 24 == 2);
  free(p);
  char *s = strdup("clang-retro");
  check("strdup", s && !strcmp(s, "clang-retro"));
  free(s);

  int jv = setjmp(jb);
  if (jv == 0)
    jump_back(7);
  check("setjmp and longjmp", jv == 7);

  check("hardware divide", div32(-100, 7) == -14 && mod32(-100, 7) == -2);
  check("hardware square root", sqrt32(1000000) == 1000);

  cothread_t t1 = cothread_create(worker, (void *)1, 0, 0);
  cothread_t t2 = cothread_create(worker, (void *)2, 0, 0);
  while (t1 >= 0 && t2 >= 0 && !(cothread_has_joined(t1) && cothread_has_joined(t2)))
    cothread_yield();
  check("threads and thread_local", t1 >= 0 && t2 >= 0 &&
                                        cothread_get_exit_code(t1) == 10 &&
                                        cothread_get_exit_code(t2) == 20 &&
                                        tls_value == 100);
  check("atomic add", atomic_load(&shared_count) == 200);
  _Atomic long long big = 1;
  long long expect = 1;
  bool swapped = atomic_compare_exchange_strong(&big, &expect, 0x100000000LL);
  check("64-bit compare and swap", swapped && atomic_load(&big) == 0x100000000LL);

  timerStart(0, ClockDivider_1, TIMER_FREQ(20000), timer_isr);
  for (int i = 0; i < 4; i++)
    swiWaitForVBlank();
  timerStop(0);
  check("timer interrupts", timer_ticks > 1000);

  static u32 dsrc[64], ddst[64];
  for (int i = 0; i < 64; i++)
    dsrc[i] = i * 0x01010101u;
  DC_FlushRange(dsrc, sizeof dsrc);
  DC_InvalidateRange(ddst, sizeof ddst);
  dmaCopyWords(3, dsrc, ddst, sizeof ddst);
  check("DMA copy", !memcmp(ddst, dsrc, sizeof ddst));
  DC_InvalidateRange(ddst, sizeof ddst);
  dmaFillWords(0xCAFEF00D, ddst, sizeof ddst);
  check("DMA fill", ddst[0] == 0xCAFEF00D && ddst[63] == 0xCAFEF00D);
  check("memcpy and memset", check_mem());
  u32 battery = getBatteryLevel();
  check("FIFO to ARM7", (battery & BATTERY_LEVEL_MASK) <= 15);

  puts(failures ? "FAIL" : "PASS");
  return failures ? 1 : 0;
}
