/*
 * SPDX-License-Identifier: Apache-2.0 WITH LLVM-exception
 * Copyright (c) 2026 clang-retro contributors
 *
 * nds-run: run a Nintendo DS ROM in the DeSmuME libretro core without a
 * window, for tests. The tool is a small libretro front end: it loads
 * the core with dlopen, runs frames, and reads the RAM log of ndslog.h.
 * DeSmuME uses its own replacement BIOS and firmware, so no Nintendo
 * file is needed.
 *
 *   cc -O2 tools/nds-run.c -o nds-run -ldl -lz
 *
 *   nds-run [-c CORE.so] [-f FRAMES] [-s SHOT.png] [-k FRAME:KEYS]... ROM
 *
 *   -c CORE.so    the core (default: the desmume_libretro.so of the
 *                 libretro-desmume package)
 *   -f FRAMES     stop after this many frames (default 900, 15 seconds)
 *   -s SHOT.png   write a screenshot (both screens) when the program stops
 *   -k FRAME:KEYS from FRAME on, hold the keys of the bit mask KEYS
 *                 (bit 0 A, 1 B, 2 Select, 3 Start, 4 Right, 5 Left, 6 Up,
 *                 7 Down, 8 R, 9 L, 10 X, 11 Y)
 *   -v            show the log messages of the core
 *
 * The tool prints the text of the RAM log on stdout. When the log gets
 * "[nds-exit N]", the tool stops with status N. When the frames run out
 * first, it stops with status 124.
 */
#include <dlfcn.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <zlib.h>

/* The parts of the libretro API (libretro.h, MIT license) that the tool
 * uses, written out here. */
#define RETRO_ENVIRONMENT_GET_CAN_DUPE 3
#define RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY 9
#define RETRO_ENVIRONMENT_SET_PIXEL_FORMAT 10
#define RETRO_ENVIRONMENT_GET_VARIABLE 15
#define RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE 17
#define RETRO_ENVIRONMENT_GET_LOG_INTERFACE 27
#define RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY 31
#define RETRO_PIXEL_FORMAT_0RGB1555 0
#define RETRO_PIXEL_FORMAT_XRGB8888 1
#define RETRO_PIXEL_FORMAT_RGB565 2
#define RETRO_DEVICE_JOYPAD 1
#define RETRO_MEMORY_SYSTEM_RAM 2

struct retro_game_info {
  const char *path;
  const void *data;
  size_t size;
  const char *meta;
};
struct retro_variable {
  const char *key;
  const char *value;
};
typedef void (*retro_log_printf_t)(int level, const char *fmt, ...);
struct retro_log_callback {
  retro_log_printf_t log;
};

/** The functions of the core. */
static struct {
  void (*init)(void);
  void (*deinit)(void);
  void (*set_environment)(bool (*)(unsigned, void *));
  void (*set_video_refresh)(void (*)(const void *, unsigned, unsigned, size_t));
  void (*set_audio_sample)(void (*)(int16_t, int16_t));
  void (*set_audio_sample_batch)(size_t (*)(const int16_t *, size_t));
  void (*set_input_poll)(void (*)(void));
  void (*set_input_state)(int16_t (*)(unsigned, unsigned, unsigned, unsigned));
  bool (*load_game)(const struct retro_game_info *);
  void (*run)(void);
  void *(*get_memory_data)(unsigned);
  size_t (*get_memory_size)(unsigned);
  size_t (*serialize_size)(void);
  bool (*serialize)(void *, size_t);
} core;

static bool verbose;
static int pixel_format = RETRO_PIXEL_FORMAT_0RGB1555;
static uint32_t *frame;
static unsigned frame_w, frame_h;
static unsigned held_keys;
static char sysdir[] = "/tmp";

/** Print the messages of the core with -v. */
static void core_log(int level, const char *fmt, ...)
{
  (void)level;
  if (!verbose)
    return;
  va_list ap;
  va_start(ap, fmt);
  fputs("core: ", stderr);
  vfprintf(stderr, fmt, ap);
  va_end(ap);
}

/** The stream for the text of the log: the first stdout of the tool. */
static FILE *log_out;

/**
 * Keep the core from writing on stdout. The core writes its own messages
 * there; the tool sends them to stderr with -v, and else drops them.
 */
static void quiet_core(void)
{
  int out = dup(STDOUT_FILENO);
  int sink = verbose ? dup(STDERR_FILENO) : open("/dev/null", O_WRONLY);
  if (out < 0 || sink < 0 || !(log_out = fdopen(out, "w"))) {
    perror("nds-run");
    exit(2);
  }
  fflush(stdout);
  dup2(sink, STDOUT_FILENO);
  close(sink);
}

/** Give the value of the core option @p key, or NULL for the default. */
static const char *option(const char *key)
{
  static const char *const options[][2] = {
    /* The JIT does not stop the ARM9 on a CP15 wait for interrupt. */
    {"desmume_cpu_mode", "interpreter"},
    {"desmume_screens_layout", "top/bottom"},
    {"desmume_frameskip", "0"},
  };
  for (size_t i = 0; i < sizeof options / sizeof options[0]; i++)
    if (!strcmp(key, options[i][0]))
      return options[i][1];
  return NULL;
}

/** Answer the environment calls of the core. */
static bool environment(unsigned cmd, void *data)
{
  switch (cmd) {
  case RETRO_ENVIRONMENT_GET_CAN_DUPE:
    *(bool *)data = true;
    return true;
  case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
  case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
    *(const char **)data = sysdir;
    return true;
  case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
    pixel_format = *(const int *)data;
    return true;
  case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:
    ((struct retro_log_callback *)data)->log = core_log;
    return true;
  case RETRO_ENVIRONMENT_GET_VARIABLE: {
    struct retro_variable *var = data;
    var->value = option(var->key);
    return var->value != NULL;
  }
  case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:
    *(bool *)data = false;
    return true;
  default:
    return false;
  }
}

/** Keep a copy of each frame as 0xRRGGBB pixels. */
static void video_refresh(const void *data, unsigned w, unsigned h, size_t pitch)
{
  if (!data)
    return;
  if (w != frame_w || h != frame_h) {
    free(frame);
    frame = malloc((size_t)w * h * 4);
    frame_w = w;
    frame_h = h;
  }
  for (unsigned y = 0; y < h; y++) {
    const uint8_t *row = (const uint8_t *)data + y * pitch;
    for (unsigned x = 0; x < w; x++) {
      uint32_t c;
      if (pixel_format == RETRO_PIXEL_FORMAT_XRGB8888) {
        c = ((const uint32_t *)row)[x] & 0xFFFFFF;
      } else {
        uint16_t p = ((const uint16_t *)row)[x];
        unsigned r, g, b;
        if (pixel_format == RETRO_PIXEL_FORMAT_RGB565) {
          r = (p >> 11) & 31;
          g = ((p >> 5) & 63) >> 1;
          b = p & 31;
        } else {
          r = (p >> 10) & 31;
          g = (p >> 5) & 31;
          b = p & 31;
        }
        c = (r << 19 | r << 14) & 0xFF0000;
        c |= (g << 11 | g << 6) & 0xFF00;
        c |= (b << 3 | b >> 2) & 0xFF;
      }
      frame[y * w + x] = c;
    }
  }
}

/** Ignore one audio sample. */
static void audio_sample(int16_t l, int16_t r)
{
  (void)l;
  (void)r;
}

/** Ignore a batch of audio samples. */
static size_t audio_batch(const int16_t *data, size_t frames)
{
  (void)data;
  return frames;
}

/** Nothing to poll: the keys come from the -k options. */
static void input_poll(void) {}

/** Give the state of one button. The libretro button numbers: B 0,
 * Y 1, Select 2, Start 3, Up 4, Down 5, Left 6, Right 7, A 8, X 9,
 * L 10, R 11. */
static int16_t input_state(unsigned port, unsigned device, unsigned index, unsigned id)
{
  static const signed char map[12] = {1, 11, 2, 3, 6, 7, 5, 4, 0, 10, 9, 8};
  (void)index;
  if (port != 0 || device != RETRO_DEVICE_JOYPAD || id >= 12)
    return 0;
  return (held_keys >> map[id]) & 1;
}

/** Write the last frame to an RGB PNG file. */
static bool write_png(const char *path)
{
  if (!frame)
    return false;
  unsigned w = frame_w, h = frame_h;
  size_t raw_len = (size_t)(w * 3 + 1) * h;
  unsigned char *raw = malloc(raw_len), *p = raw;
  uLongf z_len = compressBound(raw_len);
  unsigned char *z = malloc(z_len);
  FILE *f = fopen(path, "wb");
  if (!raw || !z || !f) {
    free(raw);
    free(z);
    if (f)
      fclose(f);
    return false;
  }
  for (unsigned y = 0; y < h; y++) {
    *p++ = 0;
    for (unsigned x = 0; x < w; x++) {
      uint32_t c = frame[y * w + x];
      *p++ = c >> 16;
      *p++ = c >> 8;
      *p++ = c;
    }
  }
  compress2(z, &z_len, raw, raw_len, 6);
  unsigned char hdr[13] = {w >> 24, w >> 16, w >> 8, w, h >> 24, h >> 16, h >> 8, h,
                           8, 2, 0, 0, 0};
  static const unsigned char sig[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
  fwrite(sig, 1, 8, f);
  const char *types[3] = {"IHDR", "IDAT", "IEND"};
  const unsigned char *bodies[3] = {hdr, z, NULL};
  unsigned lens[3] = {13, (unsigned)z_len, 0};
  for (int i = 0; i < 3; i++) {
    unsigned char head[8] = {lens[i] >> 24, lens[i] >> 16, lens[i] >> 8, lens[i],
                             types[i][0], types[i][1], types[i][2], types[i][3]};
    fwrite(head, 1, 8, f);
    if (lens[i])
      fwrite(bodies[i], 1, lens[i], f);
    unsigned long crc = crc32(0, head + 4, 4);
    if (lens[i])
      crc = crc32(crc, bodies[i], lens[i]);
    unsigned char c[4] = {crc >> 24, crc >> 16, crc >> 8, crc};
    fwrite(c, 1, 4, f);
  }
  fclose(f);
  free(raw);
  free(z);
  return true;
}

/** Find the log in @p mem (@p len bytes); give its start or NULL. */
static const unsigned char *find_log(const unsigned char *mem, size_t len)
{
  static const char magic[8] = "NDSLOG1";
  for (size_t i = 0; i + 12 <= len; i += 4)
    if (!memcmp(mem + i, magic, 8))
      return mem + i;
  return NULL;
}

/** Print the new text of the log; give the exit code, or -1. */
static int read_log(size_t *printed)
{
  const unsigned char *mem = NULL;
  size_t len = 0;
  static unsigned char *state;
  static size_t state_len;
  if (core.get_memory_data) {
    mem = core.get_memory_data(RETRO_MEMORY_SYSTEM_RAM);
    len = core.get_memory_size(RETRO_MEMORY_SYSTEM_RAM);
  }
  if (!mem || !len) {
    /* The core does not show its RAM: look in a saved state. */
    size_t n = core.serialize_size();
    if (n > state_len) {
      free(state);
      state = malloc(n);
      state_len = n;
    }
    if (!core.serialize(state, n))
      return -1;
    mem = state;
    len = n;
  }
  const unsigned char *log = find_log(mem, len);
  if (!log)
    return -1;
  uint32_t n;
  memcpy(&n, log + 8, 4);
  if (n > 16384)
    return -1;
  const char *text = (const char *)log + 12;
  if (n > *printed) {
    fwrite(text + *printed, 1, n - *printed, log_out);
    fflush(log_out);
    *printed = n;
  }
  const char *mark = memmem(text, n, "[nds-exit ", 10);
  return mark ? atoi(mark + 10) & 0xFF : -1;
}

/** Load the function @p name of the core, or stop. */
static void *sym(void *lib, const char *name)
{
  void *p = dlsym(lib, name);
  if (!p) {
    fprintf(stderr, "nds-run: the core has no %s\n", name);
    exit(2);
  }
  return p;
}

/** Print the usage text and stop with status 2. */
static void usage(void)
{
  fprintf(stderr, "usage: nds-run [-c CORE.so] [-f FRAMES] [-s SHOT.png] [-k FRAME:KEYS]... [-v] ROM\n");
  exit(2);
}

/** Parse the options, run the ROM and give the exit status. */
int main(int argc, char **argv)
{
  const char *core_path = "/usr/lib/x86_64-linux-gnu/libretro/desmume_libretro.so";
  const char *shot = NULL, *rom = NULL;
  unsigned frames = 900;
  struct {
    unsigned frame, keys;
  } keys[64];
  int nkeys = 0;
  for (int i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "-c") && i + 1 < argc)
      core_path = argv[++i];
    else if (!strcmp(argv[i], "-f") && i + 1 < argc)
      frames = strtoul(argv[++i], NULL, 0);
    else if (!strcmp(argv[i], "-s") && i + 1 < argc)
      shot = argv[++i];
    else if (!strcmp(argv[i], "-k") && i + 1 < argc && nkeys < 64) {
      char *colon;
      keys[nkeys].frame = strtoul(argv[++i], &colon, 0);
      if (*colon != ':')
        usage();
      keys[nkeys++].keys = strtoul(colon + 1, NULL, 0);
    } else if (!strcmp(argv[i], "-v"))
      verbose = true;
    else if (argv[i][0] == '-' || rom)
      usage();
    else
      rom = argv[i];
  }
  if (!rom)
    usage();
  quiet_core();

  void *lib = dlopen(core_path, RTLD_NOW | RTLD_LOCAL);
  if (!lib) {
    fprintf(stderr, "nds-run: %s\n", dlerror());
    return 2;
  }
  core.init = sym(lib, "retro_init");
  core.deinit = sym(lib, "retro_deinit");
  core.set_environment = sym(lib, "retro_set_environment");
  core.set_video_refresh = sym(lib, "retro_set_video_refresh");
  core.set_audio_sample = sym(lib, "retro_set_audio_sample");
  core.set_audio_sample_batch = sym(lib, "retro_set_audio_sample_batch");
  core.set_input_poll = sym(lib, "retro_set_input_poll");
  core.set_input_state = sym(lib, "retro_set_input_state");
  core.load_game = sym(lib, "retro_load_game");
  core.run = sym(lib, "retro_run");
  core.get_memory_data = dlsym(lib, "retro_get_memory_data");
  core.get_memory_size = dlsym(lib, "retro_get_memory_size");
  core.serialize_size = sym(lib, "retro_serialize_size");
  core.serialize = sym(lib, "retro_serialize");

  core.set_environment(environment);
  core.init();
  core.set_video_refresh(video_refresh);
  core.set_audio_sample(audio_sample);
  core.set_audio_sample_batch(audio_batch);
  core.set_input_poll(input_poll);
  core.set_input_state(input_state);
  struct retro_game_info info = {rom, NULL, 0, NULL};
  if (!core.load_game(&info)) {
    fprintf(stderr, "nds-run: the core cannot load %s\n", rom);
    return 2;
  }

  size_t printed = 0;
  int code = -1;
  for (unsigned f = 0; f < frames && code < 0; f++) {
    for (int k = 0; k < nkeys; k++)
      if (keys[k].frame == f)
        held_keys = keys[k].keys;
    core.run();
    code = read_log(&printed);
  }
  if (code >= 0)
    core.run();
  if (shot && !write_png(shot))
    fprintf(stderr, "nds-run: cannot write %s\n", shot);
  core.deinit();
  if (code < 0) {
    fprintf(stderr, "nds-run: no exit after %u frames\n", frames);
    return 124;
  }
  return code;
}
