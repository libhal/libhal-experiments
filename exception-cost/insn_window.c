/*
 * QEMU TCG plugin: counts the guest instructions executed from the first
 * instruction at `start` up to the first instruction at `stop`, once per
 * window, and prints each window's count at exit.
 *
 * Usage: -plugin ./insn_window.dylib,start=0x8000101,stop=0x8000111
 */
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <qemu-plugin.h>

QEMU_PLUGIN_EXPORT int qemu_plugin_version = QEMU_PLUGIN_VERSION;

static uint64_t start_pc;
static uint64_t stop_pc;
static int counting;
static uint64_t count;
static uint64_t windows[4096];
static size_t window_count;
static int window_wanted = -1;
static uint64_t hist[0x10000 / 2];

static void on_insn(unsigned int vcpu_index, void* userdata)
{
  (void)vcpu_index;
  uint64_t const pc = (uint64_t)(uintptr_t)userdata;
  if (pc == start_pc) {
    counting = 1;
    count = 0;
  }
  if (counting) {
    count++;
    if ((int)window_count == window_wanted && pc >= 0x08000000 && pc < 0x08010000) {
      hist[(pc - 0x08000000) / 2]++;
    }
  }
  if (counting && pc == stop_pc) {
    counting = 0;
    if (window_count < sizeof(windows) / sizeof(windows[0])) {
      windows[window_count++] = count;
    }
  }
}

static void on_tb_translate(qemu_plugin_id_t id, struct qemu_plugin_tb* tb)
{
  (void)id;
  size_t const n = qemu_plugin_tb_n_insns(tb);
  for (size_t i = 0; i < n; i++) {
    struct qemu_plugin_insn* insn = qemu_plugin_tb_get_insn(tb, i);
    uint64_t const pc = qemu_plugin_insn_vaddr(insn);
    qemu_plugin_register_vcpu_insn_exec_cb(
      insn, on_insn, QEMU_PLUGIN_CB_NO_REGS, (void*)(uintptr_t)pc);
  }
}

static void on_exit(qemu_plugin_id_t id, void* p)
{
  (void)id;
  (void)p;
  char line[64];
  for (size_t i = 0; i < window_count; i++) {
    snprintf(line, sizeof(line), "window %zu %" PRIu64 "\n", i, windows[i]);
    qemu_plugin_outs(line);
  }
  for (size_t i = 0; i < sizeof(hist) / sizeof(hist[0]); i++) {
    if (hist[i] != 0) {
      snprintf(line, sizeof(line), "pc 0x%08zx %" PRIu64 "\n", 0x08000000 + (i * 2), hist[i]);
      qemu_plugin_outs(line);
    }
  }
}

QEMU_PLUGIN_EXPORT int qemu_plugin_install(qemu_plugin_id_t id,
                                           qemu_info_t const* info,
                                           int argc,
                                           char** argv)
{
  (void)info;
  for (int i = 0; i < argc; i++) {
    if (strncmp(argv[i], "start=", 6) == 0) {
      start_pc = strtoull(argv[i] + 6, NULL, 0) & ~1ULL;
    } else if (strncmp(argv[i], "window=", 7) == 0) {
      window_wanted = atoi(argv[i] + 7);
    } else if (strncmp(argv[i], "stop=", 5) == 0) {
      stop_pc = strtoull(argv[i] + 5, NULL, 0) & ~1ULL;
    }
  }
  if (start_pc == 0 || stop_pc == 0) {
    fprintf(stderr, "insn_window: need start= and stop=\n");
    return -1;
  }
  qemu_plugin_register_vcpu_tb_trans_cb(id, on_tb_translate);
  qemu_plugin_register_atexit_cb(id, on_exit, NULL);
  return 0;
}
