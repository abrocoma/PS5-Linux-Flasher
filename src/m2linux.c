/* m2linux: download the starter from the PS5-CachyOS release to the PS5 internal
 * storage (/data/ps5-linux), so Linux boots from the M.2 with no USB attached.
 * This is the "Set up USB-less boot" button; it replaces the m2linux-installer payload. */
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <unistd.h>

#include "net.h"
#include "m2linux.h"
#include "sha256.h"

#define M2_BASE "https://github.com/abrocoma/PS5-CachyOS/releases/download/m2linux-starter-pc8fe5"
#define M2_DIR  "/data/ps5-linux"
#define LOADER_URL "https://github.com/abrocoma/PS5-Linux-Flasher/releases/latest/download/%s.elf%s"
#define LOADER_MAX (4u << 20)
/* Payload Manager (itsPLK): "m2loader.elf" always gets the folder local/m2loader, "usbloader.elf" local/usbloader */
#ifndef PLDMGR_DIR
#define PLDMGR_DIR "/data/pldmgr"
#endif
#ifndef PLDMGR_PORT
#define PLDMGR_PORT 8084
#endif
#define LOADER_SLOTS PLDMGR_DIR "/payloads/local"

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
  snprintf(msg, ml, "m2linux starter installed to %s. Run m2loader to boot from the M.2.", M2_DIR);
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

/* download a small file to memory: returns its size, or -1 */
static int mem_fetch(const char *url, uint8_t *buf, size_t max, char *err, size_t el) {
  hc_t h;
  hc_init(&h);
  int st = 0, known = 0, k = 0;
  uint64_t len = 0;
  size_t n = 0;
  if (hc_get(&h, url, 0, &st, &len, &known, err, el) != 0) { hc_close(&h); return -1; }
  if (st != 200) { snprintf(err, el, "server answered HTTP %d", st); hc_close(&h); return -1; }
  while (n < max && (k = hc_read(&h, buf + n, max - n)) > 0) n += (size_t)k;
  hc_close(&h);
  if (k < 0) { snprintf(err, el, "connection lost (0x%08x)", (unsigned)k); return -1; }
  if (n == 0 || n == max || (known && len != n)) { snprintf(err, el, "incomplete download (%zu bytes)", n); return -1; }
  return (int)n;
}

static int send_all(int s, const void *p, size_t n) {
  const char *c = p;
  while (n) {
    ssize_t k = send(s, c, n, 0);
    if (k <= 0) { if (k < 0 && errno == EINTR) continue; return -1; }
    c += k; n -= (size_t)k;
  }
  return 0;
}

/* Hand the file to the running Payload Manager, so it keeps its own records.
 * 0 = saved, 1 = Payload Manager isn't running, -1 = it refused */
static int pldmgr_upload(const char *name, const uint8_t *buf, size_t n, char *err, size_t el) {
  struct sockaddr_in a;
  memset(&a, 0, sizeof(a));
  a.sin_family = AF_INET;
  a.sin_port = htons(PLDMGR_PORT);
  a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  int s = socket(AF_INET, SOCK_STREAM, 0);
  if (s < 0) return 1;
  struct timeval tv = { 20, 0 };
  setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
  setsockopt(s, SOL_SOCKET, SO_SNDTIMEO, &tv, sizeof(tv));
  if (connect(s, (struct sockaddr *)&a, sizeof(a)) != 0) { close(s); return 1; }
  char h[400];
  int hn = snprintf(h, sizeof(h),
    "POST /manage:upload?filename=%s.elf&mode=replace HTTP/1.1\r\nHost: 127.0.0.1:%d\r\n"
    "X-PLDMGR-Request: 1\r\nContent-Type: application/octet-stream\r\nContent-Length: %zu\r\n"
    "Connection: close\r\n\r\n", name, PLDMGR_PORT, n);
  signal(SIGPIPE, SIG_IGN);
  int sent = send_all(s, h, (size_t)hn) == 0 && send_all(s, buf, n) == 0;
  char ans[64];
  size_t got = 0;
  ssize_t k;
  while (got < 12 && (k = recv(s, ans + got, sizeof(ans) - 1 - got, 0)) > 0) got += (size_t)k;
  ans[got] = 0;
  close(s);
  int code = got >= 12 && !strncmp(ans, "HTTP/1.", 7) ? atoi(ans + 9) : 0;
  if (sent && code == 200) return 0;
  snprintf(err, el, code ? "Payload Manager answered HTTP %d" : "no answer from Payload Manager", code);
  return -1;
}

/* only when Payload Manager isn't running: put the file in its folder ourselves */
static int slot_write(const char *name, const uint8_t *buf, size_t n, char *err, size_t el) {
  char slot[128], path[192], part[200];
  snprintf(slot, sizeof(slot), LOADER_SLOTS "/%s", name);
  snprintf(path, sizeof(path), "%s/%s.elf", slot, name);
  snprintf(part, sizeof(part), "%s.part", path);
  const char *dirs[] = { PLDMGR_DIR "/payloads", LOADER_SLOTS, slot };
  struct stat st;
  if (stat(PLDMGR_DIR, &st) != 0) { snprintf(err, el, "Payload Manager not found (" PLDMGR_DIR ")"); return -1; }
  for (int i = 0; i < 3; i++)
    if (mkdir(dirs[i], 0755) != 0 && errno != EEXIST) { snprintf(err, el, "cannot create %s: %s", dirs[i], strerror(errno)); return -1; }
  int fd = open(part, O_WRONLY | O_CREAT | O_TRUNC, 0644);
  if (fd < 0) { snprintf(err, el, "cannot write %s: %s", slot, strerror(errno)); return -1; }
  int ok = write(fd, buf, n) == (ssize_t)n && fsync(fd) == 0;
  if (close(fd) != 0) ok = 0;
  if (!ok || rename(part, path) != 0) {
    snprintf(err, el, "saving failed: %s", strerror(errno));
    unlink(part);
    return -1;
  }
  return 0;
}

static int same_file(const char *path, const uint8_t *buf, size_t n) {
  static uint8_t b[1 << 16];
  size_t off = 0;
  ssize_t k;
  int fd = open(path, O_RDONLY);
  if (fd < 0) return 0;
  while ((k = read(fd, b, sizeof(b))) > 0) {
    if (off + (size_t)k > n || memcmp(b, buf + off, (size_t)k)) { close(fd); return 0; }
    off += (size_t)k;
  }
  close(fd);
  return k == 0 && off == n;
}

/* Newest <name>.elf from GitHub -> Payload Manager's list. 0 = OK; msg filled either way. */
int m2_getloader(const char *name, char *msg, size_t ml) {
  char url[256], path[192];
  snprintf(path, sizeof(path), LOADER_SLOTS "/%s/%s.elf", name, name);
  char err[256] = "", want[65], sum[65];
  int rc = -1, n;
  uint8_t *buf = malloc(LOADER_MAX);
  if (!buf) { snprintf(msg, ml, "%s: out of memory.", name); return -1; }
  snprintf(url, sizeof(url), LOADER_URL, name, "");
  if ((n = mem_fetch(url, buf, LOADER_MAX, err, sizeof(err))) < 0) {
    snprintf(msg, ml, "%s download failed: %s.", name, err);
    goto out;
  }
  if (n < 4096 || memcmp(buf, "\177ELF", 4)) { snprintf(msg, ml, "The downloaded %s is not a payload file.", name); goto out; }
  uint8_t side[256];
  snprintf(url, sizeof(url), LOADER_URL, name, ".sha256");
  if (mem_fetch(url, side, sizeof(side), err, sizeof(err)) < 64) {
    snprintf(msg, ml, "%s not saved, its checksum could not be downloaded: %s.", name, err);
    goto out;
  }
  memcpy(want, side, 64);
  want[64] = 0;
  sha256_t sh;
  sha256_init(&sh);
  sha256_update(&sh, buf, (size_t)n);
  sha256_hex(&sh, sum);
  if (strcasecmp(want, sum)) { snprintf(msg, ml, "%s not saved: wrong checksum, try again.", name); goto out; }

  int up = pldmgr_upload(name, buf, (size_t)n, err, sizeof(err));
  if (up == 1) up = slot_write(name, buf, (size_t)n, err, sizeof(err));
  if (up != 0) { snprintf(msg, ml, "%s not saved: %s.", name, err); goto out; }
  if (!same_file(path, buf, (size_t)n)) { snprintf(msg, ml, "%s was saved, but reading it back failed.", name); goto out; }
  snprintf(msg, ml, "%s is in Payload Manager (%s).", name, path);
  rc = 0;
out:
  free(buf);
  return rc;
}
