/*
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 * Copyright (c) 2026 clang-retro contributors
 *
 * The atomic functions that clang calls for the ARM7TDMI (ARMv4T) and
 * the ARM946E-S (ARMv5TE). These CPUs have no LDREX and STREX, so clang
 * calls __atomic_* and __sync_* functions. Each CPU of the DS has one
 * core, so the functions are atomic if they turn off IRQ and FIQ while
 * they run. The functions are ARM code, because MRS and MSR are not
 * Thumb-1 instructions. The build adds this file to libnds9.a and
 * libnds7.a.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define ARM __attribute__((target("arm"), used))

/** Turn off IRQ and FIQ, and give the old CPSR. */
static inline __attribute__((always_inline, target("arm"))) uint32_t lock(void)
{
  uint32_t old, tmp;
  __asm__ volatile("mrs %0, cpsr\n\torr %1, %0, #0xC0\n\tmsr cpsr_c, %1"
                   : "=r"(old), "=r"(tmp)::"memory");
  return old;
}

/** Put back the CPSR from lock(). */
static inline __attribute__((always_inline, target("arm"))) void unlock(uint32_t old)
{
  __asm__ volatile("msr cpsr_c, %0" ::"r"(old) : "memory");
}

/** A full memory barrier. One core and no store buffer: only the
 * compiler must not move accesses across it. */
ARM void sync_synchronize(void) __asm__("__sync_synchronize");
/** A full memory barrier (see above). */
ARM void sync_synchronize(void)
{
  __asm__ volatile("" ::: "memory");
}

/* DEFINE(N, T): the functions for objects of N bytes, type T. */
#define DEFINE(N, T)                                                          \
  /** Read an object atomically. */                                          \
  ARM T __atomic_load_##N(const volatile void *p, int order)                  \
  {                                                                           \
    (void)order;                                                              \
    uint32_t s = lock();                                                      \
    T v = *(const volatile T *)p;                                             \
    unlock(s);                                                                \
    return v;                                                                 \
  }                                                                           \
  /** Write an object atomically. */                                         \
  ARM void __atomic_store_##N(volatile void *p, T v, int order)               \
  {                                                                           \
    (void)order;                                                              \
    uint32_t s = lock();                                                      \
    *(volatile T *)p = v;                                                     \
    unlock(s);                                                                \
  }                                                                           \
  /** Write an object and give its old value. */                             \
  ARM T __atomic_exchange_##N(volatile void *p, T v, int order)               \
  {                                                                           \
    (void)order;                                                              \
    uint32_t s = lock();                                                      \
    T old = *(volatile T *)p;                                                 \
    *(volatile T *)p = v;                                                     \
    unlock(s);                                                                \
    return old;                                                               \
  }                                                                           \
  /** Write @p v if the object holds *@p expected; else give its value in  \
   * *@p expected. */                                                         \
  ARM bool __atomic_compare_exchange_##N(volatile void *p, void *expected,    \
                                         T v, int so, int fo)                 \
  {                                                                           \
    (void)so;                                                                 \
    (void)fo;                                                                 \
    uint32_t s = lock();                                                      \
    T cur = *(volatile T *)p;                                                 \
    bool ok = cur == *(T *)expected;                                          \
    if (ok)                                                                   \
      *(volatile T *)p = v;                                                   \
    else                                                                      \
      *(T *)expected = cur;                                                   \
    unlock(s);                                                                \
    return ok;                                                                \
  }                                                                           \
  /** Compare and swap; give the old value. */                               \
  ARM T sync_val_cas_##N(volatile void *p, T old, T v)                        \
      __asm__("__sync_val_compare_and_swap_" #N);                             \
  ARM T sync_val_cas_##N(volatile void *p, T old, T v)                        \
  {                                                                           \
    uint32_t s = lock();                                                      \
    T cur = *(volatile T *)p;                                                 \
    if (cur == old)                                                           \
      *(volatile T *)p = v;                                                   \
    unlock(s);                                                                \
    return cur;                                                               \
  }                                                                           \
  /** Compare and swap; give true if it wrote. */                            \
  ARM bool sync_bool_cas_##N(volatile void *p, T old, T v)                   \
      __asm__("__sync_bool_compare_and_swap_" #N);                            \
  ARM bool sync_bool_cas_##N(volatile void *p, T old, T v)                    \
  {                                                                           \
    return sync_val_cas_##N(p, old, v) == old;                 \
  }                                                                           \
  /** Write an object and give its old value. */                             \
  ARM T sync_tas_##N(volatile void *p, T v)                                   \
      __asm__("__sync_lock_test_and_set_" #N);                                \
  ARM T sync_tas_##N(volatile void *p, T v)                                   \
  {                                                                           \
    return __atomic_exchange_##N(p, v, 0);                                    \
  }                                                                           \
  OP(N, T, add, +)                                                            \
  OP(N, T, sub, -)                                                            \
  OP(N, T, and, &)                                                            \
  OP(N, T, or, |)                                                             \
  OP(N, T, xor, ^)                                                            \
  NAND(N, T)

/* OP(N, T, name, op): the read-modify-write functions of one operator. */
#define OP(N, T, name, op)                                                    \
  /** Apply the operator; give the old value. */                             \
  ARM T __atomic_fetch_##name##_##N(volatile void *p, T v, int order)         \
  {                                                                           \
    (void)order;                                                              \
    uint32_t s = lock();                                                      \
    T old = *(volatile T *)p;                                                 \
    *(volatile T *)p = old op v;                                              \
    unlock(s);                                                                \
    return old;                                                               \
  }                                                                           \
  /** Apply the operator; give the new value. */                             \
  ARM T __atomic_##name##_fetch_##N(volatile void *p, T v, int order)         \
  {                                                                           \
    return __atomic_fetch_##name##_##N(p, v, order) op v;                     \
  }                                                                           \
  /** Apply the operator; give the old value. */                             \
  ARM T sync_fetch_##name##_##N(volatile void *p, T v)                       \
      __asm__("__sync_fetch_and_" #name "_" #N);                              \
  ARM T sync_fetch_##name##_##N(volatile void *p, T v)                        \
  {                                                                           \
    return __atomic_fetch_##name##_##N(p, v, 5);                              \
  }                                                                           \
  /** Apply the operator; give the new value. */                             \
  ARM T sync_##name##_fetch_##N(volatile void *p, T v)                       \
      __asm__("__sync_" #name "_and_fetch_" #N);                              \
  ARM T sync_##name##_fetch_##N(volatile void *p, T v)                        \
  {                                                                           \
    return __atomic_fetch_##name##_##N(p, v, 5) op v;                         \
  }

/* NAND(N, T): the "not and" functions. */
#define NAND(N, T)                                                            \
  /** Store ~(old & v); give the old value. */                               \
  ARM T __atomic_fetch_nand_##N(volatile void *p, T v, int order)             \
  {                                                                           \
    (void)order;                                                              \
    uint32_t s = lock();                                                      \
    T old = *(volatile T *)p;                                                 \
    *(volatile T *)p = ~(old & v);                                            \
    unlock(s);                                                                \
    return old;                                                               \
  }                                                                           \
  /** Store ~(old & v); give the new value. */                               \
  ARM T __atomic_nand_fetch_##N(volatile void *p, T v, int order)             \
  {                                                                           \
    return ~(__atomic_fetch_nand_##N(p, v, order) & v);                       \
  }

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wmissing-prototypes"
#pragma clang diagnostic ignored "-Wbuiltin-requires-header"
#pragma clang diagnostic ignored "-Wincompatible-library-redeclaration"
DEFINE(1, uint8_t)
DEFINE(2, uint16_t)
DEFINE(4, uint32_t)
DEFINE(8, uint64_t)

/** Read an object of any size atomically. */
ARM void atomic_load_any(size_t n, const volatile void *p, void *ret, int order) __asm__("__atomic_load");
/** See above. */
ARM void atomic_load_any(size_t n, const volatile void *p, void *ret, int order)
{
  (void)order;
  uint32_t s = lock();
  memcpy(ret, (const void *)p, n);
  unlock(s);
}

/** Write an object of any size atomically. */
ARM void atomic_store_any(size_t n, volatile void *p, void *v, int order) __asm__("__atomic_store");
/** See above. */
ARM void atomic_store_any(size_t n, volatile void *p, void *v, int order)
{
  (void)order;
  uint32_t s = lock();
  memcpy((void *)p, v, n);
  unlock(s);
}

/** Exchange an object of any size atomically. */
ARM void atomic_exchange_any(size_t n, volatile void *p, void *v, void *ret, int order) __asm__("__atomic_exchange");
/** See above. */
ARM void atomic_exchange_any(size_t n, volatile void *p, void *v, void *ret, int order)
{
  (void)order;
  uint32_t s = lock();
  memcpy(ret, (const void *)p, n);
  memcpy((void *)p, v, n);
  unlock(s);
}

/** Compare and exchange an object of any size atomically. */
ARM bool atomic_cas_any(size_t n, volatile void *p, void *expected, void *v,
                        int so, int fo) __asm__("__atomic_compare_exchange");
/** See above. */
ARM bool atomic_cas_any(size_t n, volatile void *p, void *expected, void *v,
                        int so, int fo)
{
  (void)so;
  (void)fo;
  uint32_t s = lock();
  bool ok = memcmp((const void *)p, expected, n) == 0;
  if (ok)
    memcpy((void *)p, v, n);
  else
    memcpy(expected, (const void *)p, n);
  unlock(s);
  return ok;
}
#pragma clang diagnostic pop
