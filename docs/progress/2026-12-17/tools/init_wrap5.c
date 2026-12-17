// init wrapper v4: dump kmsg + batch eBPF read of candidate scratch pages to cache
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <dirent.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <sys/mount.h>
#include <sys/ioctl.h>
#include <sys/syscall.h>
#include <linux/perf_event.h>
#include <sched.h>

#ifndef __NR_syslog
#define __NR_syslog 103
#endif
#ifndef __NR_bpf
#define __NR_bpf 280
#endif

typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64; typedef int32_t s32;

#define BPF_MAP_CREATE 0
#define BPF_MAP_LOOKUP_ELEM 1
#define BPF_MAP_UPDATE_ELEM 2
#define BPF_PROG_LOAD 5
#define BPF_MAP_TYPE_ARRAY 2
#define BPF_PROG_TYPE_KPROBE 2
struct bpf_insn { u8 code; u8 dst_reg:4; u8 src_reg:4; int16_t off; int32_t imm; };
union bpf_attr_x {
    struct { u32 map_type; u32 key_size; u32 value_size; u32 max_entries; u32 map_flags; u32 inner_map_fd; u32 numa_node; char map_name[16]; u32 map_ifindex; u32 btf_fd; u32 btf_key_type_id; u32 btf_value_type_id; u32 btf_vmlinux_value_type_id; u64 map_extra; } map_create;
    struct { u32 map_fd; u64 key; union { u64 value; u64 next_key; }; u64 flags; } elem;
    struct { u32 prog_type; u32 insn_cnt; u64 insns; u64 license; u32 log_level; u32 log_size; u64 log_buf; u32 kern_version; u32 prog_flags; char prog_name[16]; u32 prog_ifindex; u32 expected_attach_type; u32 prog_btf_fd; u32 func_info_rec_size; u64 func_info; u32 func_info_cnt; u32 line_info_rec_size; u64 line_info; u32 line_info_cnt; u32 attach_btf_id; u32 attach_prog_fd; } prog_load;
    char raw[128];
};
static int bpf_sys(int cmd, union bpf_attr_x *attr) { return (int)syscall(__NR_bpf, cmd, attr, sizeof(*attr)); }

#define INSN(C,D,S,O,I) ((struct bpf_insn){.code=(C),.dst_reg=(D),.src_reg=(S),.off=(O),.imm=(I)})
#define BPF_ALU64 0x07
#define BPF_MOV 0xb0
#define BPF_ADD 0x00
#define BPF_X 0x08
#define BPF_K 0x00
#define BPF_DW 0x18
#define BPF_W 0x00
#define BPF_MEM 0x60
#define BPF_LDX 0x01
#define BPF_LD 0x00
#define BPF_IMM 0x00
#define BPF_JMP 0x05
#define BPF_CALL 0x80
#define BPF_EXIT 0x90
#define BPF_PSEUDO_MAP_FD 1
#define BPF_ST 0x02
#define MOV64_REG(D,S) INSN(BPF_ALU64|BPF_MOV|BPF_X,D,S,0,0)
#define MOV64_IMM(D,I) INSN(BPF_ALU64|BPF_MOV|BPF_K,D,0,0,I)
#define ALU64_IMM(OP,D,I) INSN(BPF_ALU64|(OP)|BPF_K,D,0,0,I)
#define ST_MEM(SZ,D,O,I) INSN(BPF_MEM|(SZ)|BPF_ST,D,0,O,I)
#define CALL(F) INSN(BPF_JMP|BPF_CALL,0,0,0,F)
#define EXIT() INSN(BPF_JMP|BPF_EXIT,0,0,0,0)

#define PGSZ 504

static int make_map(void) {
    union bpf_attr_x a; memset(&a, 0, sizeof(a));
    a.map_create.map_type = BPF_MAP_TYPE_ARRAY;
    a.map_create.key_size = 4; a.map_create.value_size = PGSZ; a.map_create.max_entries = 1;
    return bpf_sys(BPF_MAP_CREATE, &a);
}
static int load_prog(int map_fd, u64 addr, char *logbuf, int logsz) {
    struct bpf_insn ins[32]; int n = 0;
    ins[n++] = ST_MEM(BPF_W, 10, -4, 0);
    ins[n++] = MOV64_REG(1, 10); ins[n++] = ALU64_IMM(BPF_ADD, 1, -512); /* r1 = fp-512 */
    ins[n++] = MOV64_IMM(2, PGSZ);
    ins[n++] = INSN(BPF_LD|BPF_DW|BPF_IMM, 3, 0, 0, (s32)(addr & 0xffffffff));
    ins[n++] = INSN(0, 0, 0, 0, (s32)(addr >> 32));
    ins[n++] = CALL(113);
    ins[n++] = INSN(BPF_LD|BPF_DW|BPF_IMM, 1, BPF_PSEUDO_MAP_FD, 0, map_fd);
    ins[n++] = INSN(0, 0, 0, 0, 0);
    ins[n++] = MOV64_REG(2, 10); ins[n++] = ALU64_IMM(BPF_ADD, 2, -4);
    ins[n++] = MOV64_REG(3, 10); ins[n++] = ALU64_IMM(BPF_ADD, 3, -512);
    ins[n++] = MOV64_IMM(4, 0);
    ins[n++] = CALL(2);
    ins[n++] = MOV64_IMM(0, 0);
    ins[n++] = EXIT();
    union bpf_attr_x a; memset(&a, 0, sizeof(a));
    a.prog_load.prog_type = BPF_PROG_TYPE_KPROBE; a.prog_load.insn_cnt = n;
    a.prog_load.insns = (u64)(uintptr_t)ins; a.prog_load.license = (u64)(uintptr_t)"GPL";
    a.prog_load.log_buf = 0; a.prog_load.log_size = 0; a.prog_load.log_level = 0;
    int r = bpf_sys(BPF_PROG_LOAD, &a);
    if (r >= 0) return r;
    a.prog_load.log_buf = (u64)(uintptr_t)logbuf; a.prog_load.log_size = logsz; a.prog_load.log_level = 1;
    return bpf_sys(BPF_PROG_LOAD, &a);
}
static int read_int_file2(const char *p) { char b[64]; int fd = open(p, O_RDONLY); if (fd < 0) return -1; int n = read(fd, b, 63); close(fd); if (n <= 0) return -1; b[n] = 0; return atoi(b); }
static int attach_kprobe(long prog_fd, const char *func) {
    int type = read_int_file2("/sys/bus/event_source/devices/kprobe/type");
    if (type <= 0) return -100;
    struct perf_event_attr pe; memset(&pe, 0, sizeof(pe));
    pe.type = type; pe.size = sizeof(pe);
    pe.config1 = (u64)(uintptr_t)func; pe.sample_period = 1; pe.wakeup_events = 1; pe.disabled = 1;
    int fd = syscall(__NR_perf_event_open, &pe, -1, 0, -1, 8);
    if (fd < 0) return -200;
    if (ioctl(fd, 0x40042408UL, prog_fd) < 0) { close(fd); return -300; }
    if (ioctl(fd, 0x2400UL, 0) < 0) { close(fd); return -400; }
    return fd;
}
static int lookup_map(int map_fd, void *val) {
    u32 key = 0;
    union bpf_attr_x a; memset(&a, 0, sizeof(a));
    a.elem.map_fd = map_fd; a.elem.key = (u64)(uintptr_t)&key; a.elem.value = (u64)(uintptr_t)val;
    return bpf_sys(BPF_MAP_LOOKUP_ELEM, &a);
}
static int read_page_bpf(u64 addr, u8 *out, char *err, int errsz) {
    static char logbuf[8192];
    memset(out, 0, PGSZ);
    int map_fd = make_map();
    if (map_fd < 0) { snprintf(err, errsz, "map_create errno=%d", errno); return -1; }
    int prog = load_prog(map_fd, addr, logbuf, sizeof(logbuf));
    if (prog < 0) { snprintf(err, errsz, "prog_load errno=%d log=%.200s", errno, logbuf); close(map_fd); return -2; }
    int pfd = attach_kprobe(prog, "__arm64_sys_getpid");
    if (pfd < 0) { snprintf(err, errsz, "attach=%d errno=%d", pfd, errno); close(prog); close(map_fd); return -3; }
    usleep(40000);
    syscall(__NR_getpid);
    usleep(40000);
    int r = lookup_map(map_fd, out);
    if (r < 0) { snprintf(err, errsz, "lookup errno=%d", errno); }
    close(pfd); close(prog); close(map_fd);
    return r < 0 ? -4 : 0;
}

struct hdr4 { char magic[8]; int version; int log_len; int blen; int dev_maj; int dev_min; int open_errno; int pages; int pad[7]; };

static void write_str(const char *path, const char *s) { int fd = open(path, O_WRONLY); if (fd >= 0) { write(fd, s, strlen(s)); close(fd); } }
static int read_int_file(const char *path) { return read_int_file2(path); }

static const struct { u64 va; const char *name; } targets[] = {
    { 0xffffff8063300000ULL, "dfps0-lin" },
    { 0xffffff8063301000ULL, "dfps1-io" },
    { 0xffffff801e3ff000ULL, "splash-tail-lin" },
    { 0xffffff801e3fe000ULL, "splash-prev-io" },
    { 0xffffff807c7ff000ULL, "ionuc-tail-lin" },
    { 0xffffff807d7ff000ULL, "ionadsp-tail-io" },
};
#define NTARGETS (int)(sizeof(targets)/sizeof(targets[0]))

int main(int argc, char **argv, char **envp) {
    struct hdr4 h; memset(&h, 0, sizeof(h));
    memcpy(h.magic, "INITLOG5", 8); h.version = 5; h.open_errno = -1;
    mkdir("/sys", 0755); mkdir("/proc", 0755);
    mount("sysfs", "/sys", "sysfs", 0, NULL);
    mount("proc", "/proc", "proc", 0, NULL);
    write_str("/proc/sys/kernel/kptr_restrict", "0\n");
    cpu_set_t cpus; CPU_ZERO(&cpus); CPU_SET(0, &cpus); sched_setaffinity(0, sizeof(cpus), &cpus);

    static char bout[64 * 1024];
    int off = 0;
    off += snprintf(bout + off, sizeof(bout) - off, "INITLOG4 page dumps (504 bytes each)\n");
    h.pages = NTARGETS;
    for (int t = 0; t < NTARGETS && off < (int)sizeof(bout) - 1500; t++) {
        u8 page[PGSZ]; char err[256] = "", err2[256] = "";
        int rc = read_page_bpf(targets[t].va, page, err, sizeof(err));
        off += snprintf(bout + off, sizeof(bout) - off, "== %s 0x%llx rc=%d %s ==\n", targets[t].name, (unsigned long long)targets[t].va, rc, err);
        if (rc == 0) {
            for (int i = 0; i < 504 && off < (int)sizeof(bout) - 100; i += 8) {
                u64 v; memcpy(&v, page + i, 8);
                off += snprintf(bout + off, sizeof(bout) - off, "%03x: %016llx\n", i, (unsigned long long)v);
            }
        }
    }
    off += snprintf(bout + off, sizeof(bout) - off, "== end ==\n");
    h.blen = strlen(bout);

    int maj = -1, min = -1;
    DIR *d = opendir("/sys/class/block");
    if (d) {
        struct dirent *de;
        while ((de = readdir(d)) != NULL) {
            if (de->d_name[0] == '.') continue;
            char p[256]; snprintf(p, sizeof(p), "/sys/class/block/%s/size", de->d_name);
            if (read_int_file(p) == 524288) {
                snprintf(p, sizeof(p), "/sys/class/block/%s/dev", de->d_name);
                FILE *f = fopen(p, "r");
                if (f) { int a, b; if (fscanf(f, "%d:%d", &a, &b) == 2) { maj = a; min = b; } fclose(f); }
                if (maj >= 0) break;
            }
        }
        closedir(d);
    }
    h.dev_maj = maj; h.dev_min = min;

    long sz = syscall(__NR_syslog, 10, NULL, 0);
    char *logbuf = NULL; int loglen = -1;
    if (sz > 0) { int cap = (int)sz + 4096; if (cap > 1024 * 1024) cap = 1024 * 1024; logbuf = malloc(cap); if (logbuf) { loglen = (int)syscall(__NR_syslog, 3, logbuf, cap); h.log_len = loglen; } }

    int logfd = -1;
    if (maj >= 0) { unlink("/devcache"); if (mknod("/devcache", S_IFBLK | 0600, makedev(maj, min)) == 0) { logfd = open("/devcache", O_RDWR | O_SYNC); h.open_errno = (logfd >= 0) ? 0 : errno; } }
    if (logfd >= 0) {
        /* preserve previous kernel's dump before overwriting */
        char oldhdr[4096];
        if (pread(logfd, oldhdr, 4096, 0) == 4096 && memcmp(oldhdr, "INITLOG", 7) == 0) {
            int oldver = *(int *)(oldhdr + 8);
            int old_loglen = *(int *)(oldhdr + 12);
            int old_blen = *(int *)(oldhdr + 16);
            if (oldver >= 3 && old_loglen > 0 && old_loglen <= 1024 * 1024) {
                char *ob = malloc(old_loglen);
                if (ob && pread(logfd, ob, old_loglen, 4096) == old_loglen)
                    pwrite(logfd, ob, old_loglen, 0x400000);
                free(ob);
            }
            if (oldver >= 4 && old_blen > 0 && old_blen <= 65536) {
                char *ob = malloc(old_blen);
                if (ob && pread(logfd, ob, old_blen, 0x200000) == old_blen)
                    pwrite(logfd, ob, old_blen, 0x500000);
                free(ob);
            }
            pwrite(logfd, oldhdr, 4096, 0x600000);
        }
        char b[512]; memset(b, 0, sizeof(b)); memcpy(b, &h, sizeof(h)); pwrite(logfd, b, sizeof(b), 0);
        if (logbuf && loglen > 0) pwrite(logfd, logbuf, loglen, 4096);
        if (h.blen > 0) pwrite(logfd, bout, h.blen, 0x200000);
        {
            static unsigned char rawbuf[4608];
            for (int pg = 0; pg < 8; pg++) {
                for (int off = 0; off < 4096; off += 504) {
                    char e[64];
                    read_page_bpf(0xffffff8063300000ULL + (u64)pg * 0x1000ULL + off, &rawbuf[off], e, sizeof(e));
                }
                pwrite(logfd, rawbuf, 4096, 0x300000 + pg * 0x1000);
            }
        }
        close(logfd);
    }
    umount2("/proc", MNT_DETACH); umount2("/sys", MNT_DETACH); unlink("/devcache");
    execve("/init.real", argv, envp);
    for (;;) pause();
    return 0;
}

