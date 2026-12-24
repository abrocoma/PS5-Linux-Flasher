/* m2linux: download the starter from the PS5-CachyOS release to the PS5 internal
 * storage (/data/ps5-linux), so Linux boots from the M.2 with no USB attached.
 * This is the "Set up USB-less boot" button; it replaces the m2linux-installer payload. */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "net.h"
#include "m2linux.h"

#define M2_BASE "https://github.com/abrocoma/PS5-CachyOS/releases/download/m2linux-starter-pc8fe5"
#define M2_DIR  "/data/ps5-linux"

/* download one URL to a file (via a .part + rename, so a cut connection can't leave a half file) */
static int m2_fetch(const char *url, const char *path, char *err, size_t el) {
  hc_t h;
  hc_init(&h);
  int st = 0, known = 0;
  uint64_t len = 0;
  if (hc_get(&h, url, 0, &st, &len, &known, err, el) != 0) { hc_close(&h); return -1; }
  if (st != 200) { snprintf(err, el, "server answered HTTP %d", st); hc_close(&h); return -1; }

  char tmp[1200];
  snprintf(tmp, sizeof(tmp), "%s.part", path);
  int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
  if (fd < 0) { snprintf(err, el, "cannot write %s: %s", tmp, strerror(errno)); hc_close(&h); return -1; }

  static char buf[1 << 18];
  off_t off = 0;
  for (;;) {
    int k = hc_read(&h, buf, sizeof(buf));
    if (k < 0) { snprintf(err, el, "connection lost (0x%08x)", (unsigned)k); close(fd); unlink(tmp); hc_close(&h); return -1; }
    if (k == 0) break;
    if (pwrite(fd, buf, (size_t)k, off) != k) { snprintf(err, el, "saving failed: %s", strerror(errno)); close(fd); unlink(tmp); hc_close(&h); return -1; }
    off += k;
  }
  fsync(fd);
  close(fd);
  hc_close(&h);
  if (off == 0) { snprintf(err, el, "empty download"); unlink(tmp); return -1; }
  if (rename(tmp, path) != 0) { snprintf(err, el, "rename failed: %s", strerror(errno)); unlink(tmp); return -1; }
  return 0;
}

int m2_setup(char *msg, size_t ml) {
  static const char *files[] = { "bzImage", "initrd.img", "cmdline.txt" };
  char err[256];

  mkdir("/data", 0755);
  if (mkdir(M2_DIR, 0755) != 0 && errno != EEXIST) {
    snprintf(msg, ml, "Could not create %s (errno %d).", M2_DIR, errno);
    return -1;
  }
  for (int i = 0; i < 3; i++) {
    char url[1024], path[256];
    snprintf(url, sizeof(url), "%s/%s", M2_BASE, files[i]);
    snprintf(path, sizeof(path), "%s/%s", M2_DIR, files[i]);
    if (m2_fetch(url, path, err, sizeof(err)) != 0) {
      snprintf(msg, ml, "Failed on %s: %s", files[i], err);
      return -1;
    }
  }
  snprintf(msg, ml, "m2linux starter installed to %s. Unplug the USB drive and run m2loader to boot from the M.2.", M2_DIR);
  return 0;
}

/* Write /data/ps5-linux/vram.txt = VRAM size in bytes (hex). The m2loader reads it from there
 * before booting, so this sets the GPU VRAM for USB-less boots. mb = size in MB. */
int m2_setvram(int mb, char *msg, size_t ml) {
  if (mb < 256 || mb > 12288) { snprintf(msg, ml, "VRAM %d MB out of range (256-12288).", mb); return -1; }
  mkdir("/data", 0755);
  if (mkdir(M2_DIR, 0755) != 0 && errno != EEXIST) { snprintf(msg, ml, "Could not create %s.", M2_DIR); return -1; }
  char path[256];
  snprintf(path, sizeof(path), "%s/vram.txt", M2_DIR);
  int fd = open(path, O_WRONLY | O_CREAT | O_TRUNC, 0644);
  if (fd < 0) { snprintf(msg, ml, "Could not write %s.", path); return -1; }
  char line[32];
  int n = snprintf(line, sizeof(line), "0x%llx\n", (unsigned long long)mb * 1024ULL * 1024ULL);
  if (write(fd, line, (size_t)n) != n) { close(fd); snprintf(msg, ml, "Write to %s failed.", path); return -1; }
  fsync(fd); close(fd);
  snprintf(msg, ml, "VRAM set to %d MB for USB-less boot (applies next m2loader boot).", mb);
  return 0;
}
