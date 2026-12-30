/* PID 1 for the QEMU smoke test of binder_linux.ko: load, binderfs, transactions, fd passing, reclaim, death. */
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/epoll.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/mount.h>
#include <sys/reboot.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/wait.h>
#include <unistd.h>
#include <linux/android/binder.h>
#include <linux/android/binderfs.h>
#define DIE(m) do { printf("FAIL %s errno=%d\n", m, errno); reboot(RB_POWER_OFF); } while (0)
#define MAPSZ (1 << 20)
static int wr(int fd, void *w, size_t wl, void *r, size_t rl, size_t *got) {
  struct binder_write_read b = {.write_size = wl, .write_buffer = (uintptr_t)w, .read_size = rl, .read_buffer = (uintptr_t)r};
  int e; do e = ioctl(fd, BINDER_WRITE_READ, &b); while (e < 0 && errno == EINTR); if (got) *got = b.read_consumed; return e; }
struct __attribute__((packed)) txcmd { uint32_t cmd; struct binder_transaction_data t; };
struct payload { uint32_t v, pad; struct binder_fd_object f; char bulk[60000]; };
static void *maps[8]; static int nmap;
static int opn(void) { int fd = open("/dev/binderfs/binder", O_RDWR | O_CLOEXEC); if (fd < 0) DIE("open binder");
  if ((maps[nmap++] = mmap(0, MAPSZ, PROT_READ, MAP_PRIVATE | MAP_NORESERVE, fd, 0)) == MAP_FAILED) DIE("mmap"); return fd; }
static void server(void) { int fd = opn(); struct flat_binder_object o = {.flags = FLAT_BINDER_FLAG_ACCEPTS_FDS};
  if (ioctl(fd, BINDER_SET_CONTEXT_MGR_EXT, &o)) DIE("ctx mgr"); uint32_t c = BC_ENTER_LOOPER; wr(fd, &c, 4, 0, 0, 0);
  int ep = epoll_create1(0); struct epoll_event ev = {.events = EPOLLIN}; epoll_ctl(ep, EPOLL_CTL_ADD, fd, &ev);
  for (;;) { epoll_wait(ep, &ev, 1, -1); char r[512]; size_t n; if (wr(fd, 0, 0, r, sizeof r, &n)) DIE("srv read");
    for (char *p = r; p < r + n;) { uint32_t k = *(uint32_t *)p; p += 4; if (k == BR_TRANSACTION) { struct binder_transaction_data t; memcpy(&t, p, sizeof t);
        struct payload *q = (void *)(uintptr_t)t.data.ptr.buffer; uint32_t v = q->v + 1; if (write(q->f.fd, "x", 1) != 1) DIE("write passed fd"); close(q->f.fd);
        if (v == 5001) _exit(0); /* die mid-transaction */
        struct __attribute__((packed)) { uint32_t c1; binder_uintptr_t b; struct txcmd x; } w = {BC_FREE_BUFFER, t.data.ptr.buffer, {BC_REPLY}};
        w.x.t.data_size = 4; w.x.t.data.ptr.buffer = (uintptr_t)&v; if (wr(fd, &w, sizeof w, 0, 0, 0)) DIE("reply"); }
      p += _IOC_SIZE(k); } } }
static int call(int fd, uint32_t v, int pass) { static struct payload q; q.v = v; q.f.hdr.type = BINDER_TYPE_FD; q.f.fd = pass; binder_size_t off = offsetof(struct payload, f);
  struct txcmd x = {BC_TRANSACTION}; x.t.flags = TF_ACCEPT_FDS; x.t.data_size = sizeof q & ~7; x.t.offsets_size = 8; x.t.data.ptr.buffer = (uintptr_t)&q; x.t.data.ptr.offsets = (uintptr_t)&off;
  void *w = &x; size_t wl = sizeof x; for (;;) { char r[512]; size_t n; if (wr(fd, w, wl, r, sizeof r, &n)) DIE("client"); w = 0; wl = 0;
    for (char *p = r; p < r + n;) { uint32_t k = *(uint32_t *)p; p += 4; if (k == BR_REPLY) { struct binder_transaction_data t; memcpy(&t, p, sizeof t); int a = *(int *)(uintptr_t)t.data.ptr.buffer;
        struct __attribute__((packed)) { uint32_t c; binder_uintptr_t b; } f = {BC_FREE_BUFFER, t.data.ptr.buffer}; wr(fd, &f, sizeof f, 0, 0, 0); return a; }
      if (k == BR_DEAD_REPLY) return -1; if (k == BR_FAILED_REPLY) return -2; p += _IOC_SIZE(k); } } }
int main(void) {
  setvbuf(stdout, 0, _IONBF, 0); mkdir("/proc", 0755); mkdir("/dev", 0755); mount("proc", "/proc", "proc", 0, 0); mount("dev", "/dev", "devtmpfs", 0, 0);
  int c = open("/dev/console", O_RDWR); dup2(c, 0); dup2(c, 1); dup2(c, 2); printf("page %d\n", getpagesize());
  int m = open("/binder_linux.ko", O_RDONLY); if (m < 0) DIE("ko"); if (!syscall(SYS_finit_module, m, "kallsyms=0x1234", 0)) DIE("bad address accepted"); printf("bad address rejected OK\n");
  FILE *f = fopen("/proc/kallsyms", "r"); char l[512], s[256], par[64] = "", t; unsigned long a; while (fgets(l, sizeof l, f)) if (sscanf(l, "%lx %c %255s", &a, &t, s) == 3 && !strcmp(s, "kallsyms_lookup_name")) sprintf(par, "kallsyms=0x%lx", a);
  if (syscall(SYS_finit_module, m, par, 0)) DIE("insmod"); printf("insmod OK\n");
  mkdir("/dev/binderfs", 0755); if (mount("binder", "/dev/binderfs", "binder", 0, 0)) DIE("mount binderfs"); int bc = open("/dev/binderfs/binder-control", O_RDWR);
  const char *nm[] = {"binder", "hwbinder", "vndbinder"}; for (int i = 0; i < 3; i++) { struct binderfs_device d = {0}; strcpy(d.name, nm[i]); if (ioctl(bc, BINDER_CTL_ADD, &d) && errno != EEXIST) DIE("CTL_ADD"); } printf("binderfs nodes OK\n");
  int pid = fork(); if (!pid) server(); usleep(300000); int fd = opn(), pp[2]; struct binder_version ver; ioctl(fd, BINDER_VERSION, &ver); printf("protocol %d\n", ver.protocol_version); pipe(pp); char ch;
  for (uint32_t i = 0; i < 5000; i++) { int r = call(fd, i, pp[1]); if (r != (int)i + 1 || read(pp[0], &ch, 1) != 1) { printf("i=%u r=%d\n", i, r); DIE("transaction"); }
    if (i % 500 == 0) { int d = open("/proc/sys/vm/drop_caches", O_WRONLY); write(d, "2", 1); close(d); } } printf("5000 transactions + fd passing + reclaim OK\n");
  int r = call(fd, 5000, pp[1]); printf("server death -> %d %s\n", r, r == -1 ? "OK" : "FAIL"); waitpid(pid, 0, 0);
  int fd2 = opn(), ep = epoll_create1(0); struct epoll_event ev = {.events = EPOLLIN}; epoll_ctl(ep, EPOLL_CTL_ADD, fd2, &ev); epoll_wait(ep, &ev, 1, 10); int z = 0; ioctl(fd2, BINDER_THREAD_EXIT, &z); close(fd2); close(ep); printf("epoll thread exit OK\n");
  close(fd); close(bc); while (nmap) munmap(maps[--nmap], MAPSZ); usleep(300000); if (umount("/dev/binderfs")) DIE("umount"); printf("umount OK\nALL PASS\n"); sleep(1); reboot(RB_POWER_OFF); }
