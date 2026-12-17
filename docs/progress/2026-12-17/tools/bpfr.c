// eBPF arbitrary kernel memory reader for aarch64 Android (static)
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/syscall.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/mount.h>
#include <sys/stat.h>
#include <linux/perf_event.h>

typedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32; typedef uint64_t u64;
typedef int32_t s32;

/* minimal BPF definitions (avoid sysroot header differences) */
#define BPF_MAP_CREATE 0
#define BPF_MAP_LOOKUP_ELEM 1
#define BPF_MAP_UPDATE_ELEM 2
#define BPF_PROG_LOAD 5
#define BPF_OBJ_PIN 6

#define BPF_MAP_TYPE_ARRAY 2
#define BPF_PROG_TYPE_KPROBE 2

struct bpf_insn { u8 code; u8 dst_reg:4; u8 src_reg:4; int16_t off; int32_t imm; };

union bpf_attr_min {
    struct {
        u32 map_type; u32 key_size; u32 value_size; u32 max_entries; u32 map_flags;
        u32 inner_map_fd; u32 numa_node; char map_name[16]; u32 map_ifindex; u32 btf_fd;
        u32 btf_key_type_id; u32 btf_value_type_id; u32 btf_vmlinux_value_type_id;
        u64 map_extra;
    } map_create;
    struct { u32 map_fd; u64 key; union { u64 value; u64 next_key; }; u64 flags; } elem;
    struct {
        u32 prog_type; u32 insn_cnt; u64 insns; u64 license; u32 log_level; u32 log_size;
        u64 log_buf; u32 kern_version; u32 prog_flags; char prog_name[16]; u32 prog_ifindex;
        u32 expected_attach_type; u32 prog_btf_fd; u32 func_info_rec_size; u64 func_info;
        u32 func_info_cnt; u32 line_info_rec_size; u64 line_info; u32 line_info_cnt;
        u32 attach_btf_id; u32 attach_prog_fd;
    } prog_load;
    char raw[128];
};

static int bpf_sys(int cmd, union bpf_attr_min *attr) {
    return (int)syscall(__NR_bpf, cmd, attr, sizeof(*attr));
}

/* instruction macros */
#define INSN(C,D,S,O,I) ((struct bpf_insn){.code=(C),.dst_reg=(D),.src_reg=(S),.off=(O),.imm=(I)})
#define BPF_ALU64 0x07
#define BPF_ALU 0x04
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
#define BPF_JEQ 0x10
#define BPF_PSEUDO_MAP_FD 1

#define MOV64_REG(D,S) INSN(BPF_ALU64|BPF_MOV|BPF_X,D,S,0,0)
#define MOV64_IMM(D,I) INSN(BPF_ALU64|BPF_MOV|BPF_K,D,0,0,I)
#define ALU64_IMM(OP,D,I) INSN(BPF_ALU64|(OP)|BPF_K,D,0,0,I)
#define ST_MEM(SZ,D,O,I) INSN(BPF_MEM|(SZ)|0x02,D,0,O,I) /* BPF_ST=0x02 */
#define STX_MEM(SZ,D,S,O) INSN(BPF_MEM|(SZ)|0x03,D,S,O,0) /* BPF_STX=0x03 */
#define LDX_MEM(SZ,D,S,O) INSN(BPF_LDX|(SZ)|BPF_MEM,D,S,O,0)
#define JMP_IMM(OP,D,I,O) INSN(BPF_JMP|(OP)|BPF_K,D,0,O,I)
#define CALL(F) INSN(BPF_JMP|BPF_CALL,0,0,0,F)
#define EXIT() INSN(BPF_JMP|BPF_EXIT,0,0,0,0)

static int make_map(void) {
    union bpf_attr_min a; memset(&a, 0, sizeof(a));
    a.map_create.map_type = BPF_MAP_TYPE_ARRAY;
    a.map_create.key_size = 4;
    a.map_create.value_size = 8;
    a.map_create.max_entries = 1;
    return bpf_sys(BPF_MAP_CREATE, &a);
}

static int load_prog(int map_fd, u64 addr, char *logbuf, int logsz) {
    struct bpf_insn ins[32]; int n = 0;
    ins[n++] = ST_MEM(BPF_W, 10, -4, 0);          /* key = 0 */
    ins[n++] = ST_MEM(BPF_DW, 10, -16, 0);        /* val = 0 */
    ins[n++] = MOV64_REG(1, 10);
    ins[n++] = ALU64_IMM(BPF_ADD, 1, -16);
    ins[n++] = MOV64_IMM(2, 8);
    ins[n++] = INSN(BPF_LD|BPF_DW|BPF_IMM, 3, 0, 0, (s32)(addr & 0xffffffff));
    ins[n++] = INSN(0, 0, 0, 0, (s32)(addr >> 32));
    ins[n++] = CALL(113);                          /* bpf_probe_read_kernel */
    /* r1 = map */
    ins[n++] = INSN(BPF_LD|BPF_DW|BPF_IMM, 1, BPF_PSEUDO_MAP_FD, 0, map_fd);
    ins[n++] = INSN(0, 0, 0, 0, 0);
    ins[n++] = MOV64_REG(2, 10);
    ins[n++] = ALU64_IMM(BPF_ADD, 2, -4);
    ins[n++] = CALL(1);                            /* map_lookup_elem */
    ins[n++] = JMP_IMM(BPF_JEQ, 0, 0, 2);
    ins[n++] = LDX_MEM(BPF_DW, 1, 10, -16);
    ins[n++] = STX_MEM(BPF_DW, 0, 1, 0);
    ins[n++] = MOV64_IMM(0, 0);
    ins[n++] = EXIT();

    union bpf_attr_min a; memset(&a, 0, sizeof(a));
    a.prog_load.prog_type = BPF_PROG_TYPE_KPROBE;
    a.prog_load.insn_cnt = n;
    a.prog_load.insns = (u64)(uintptr_t)ins;
    a.prog_load.license = (u64)(uintptr_t)"GPL";
    a.prog_load.log_buf = (u64)(uintptr_t)logbuf;
    a.prog_load.log_size = logsz;
    a.prog_load.log_level = 1;
    return bpf_sys(BPF_PROG_LOAD, &a);
}

static int read_file(const char *p, char *buf, int sz) {
    int fd = open(p, O_RDONLY);
    if (fd < 0) return -1;
    int n = read(fd, buf, sz - 1); close(fd);
    if (n < 0) n = 0; buf[n] = 0; return n;
}

static int attach_kprobe_pmu(int prog_fd, const char *func) {
    char b[64]; int n = read_file("/sys/bus/event_source/devices/kprobe/type", b, sizeof(b));
    if (n <= 0) return -1;
    int type = atoi(b);
    struct perf_event_attr pe; memset(&pe, 0, sizeof(pe));
    pe.type = type;
    pe.size = sizeof(pe);
    pe.config = 0; /* kprobe */
    pe.config1 = (u64)(uintptr_t)func;
    pe.config2 = 0;
    pe.sample_period = 1;
    pe.wakeup_events = 1;
    pe.disabled = 1;
    int fd = syscall(__NR_perf_event_open, &pe, -1, 0, -1, 8 /* CLOEXEC */);
    if (fd < 0) { perror("perf_event_open(kprobe)"); return -1; }
    if (ioctl(fd, 0x40042408 /* SET_BPF */, prog_fd) < 0) { perror("PERF_EVENT_IOC_SET_BPF"); close(fd); return -1; }
    if (ioctl(fd, 0x2400 /* ENABLE */, 0) < 0) { perror("PERF_EVENT_IOC_ENABLE"); close(fd); return -1; }
    return fd;
}

static int tracefs_dir(char *out, int sz) {
    if (read_file("/sys/kernel/tracing/kprobe_events", out, sz) > 0) return 0;
    mkdir("/sys/kernel/tracing", 0755);
    mount("tracefs", "/sys/kernel/tracing", "tracefs", 0, NULL);
    if (read_file("/sys/kernel/tracing/kprobe_events", out, sz) > 0) return 0;
    mkdir("/sys/kernel/debug/tracing", 0755);
    mount("tracefs", "/sys/kernel/debug/tracing", "tracefs", 0, NULL);
    if (read_file("/sys/kernel/debug/tracing/kprobe_events", out, sz) > 0) return 0;
    return -1;
}

static int attach_kprobe_tracefs(int prog_fd, const char *func) {
    char b[64];
    if (tracefs_dir(b, sizeof(b)) < 0) return -1;
    const char *dir = (access("/sys/kernel/tracing/kprobe_events", F_OK) == 0) ? "/sys/kernel/tracing" : "/sys/kernel/debug/tracing";
    char p[256]; snprintf(p, sizeof(p), "%s/kprobe_events", dir);
    int fd = open(p, O_WRONLY | O_APPEND);
    if (fd < 0) { perror("open kprobe_events"); return -1; }
    char cmd[128]; snprintf(cmd, sizeof(cmd), "p:bcprobe %s\n", func);
    if (write(fd, cmd, strlen(cmd)) < 0) { perror("write kprobe_events"); }
    close(fd);
    snprintf(p, sizeof(p), "%s/events/kprobes/bcprobe/id", dir);
    int n = read_file(p, b, sizeof(b));
    if (n <= 0) { fprintf(stderr, "cannot read probe id\n"); return -1; }
    int id = atoi(b);
    struct perf_event_attr pe; memset(&pe, 0, sizeof(pe));
    pe.type = PERF_TYPE_TRACEPOINT;
    pe.size = sizeof(pe);
    pe.config = id;
    pe.sample_period = 1;
    pe.wakeup_events = 1;
    pe.disabled = 1;
    int pfd = syscall(__NR_perf_event_open, &pe, -1, 0, -1, 8);
    if (pfd < 0) { perror("perf_event_open(tracepoint)"); return -1; }
    if (ioctl(pfd, 0x40042408, prog_fd) < 0) { perror("SET_BPF"); close(pfd); return -1; }
    if (ioctl(pfd, 0x2400, 0) < 0) { perror("ENABLE"); close(pfd); return -1; }
    return pfd;
}

static u64 lookup(int map_fd) {
    u32 key = 0; u64 val = 0;
    union bpf_attr_min a; memset(&a, 0, sizeof(a));
    a.elem.map_fd = map_fd;
    a.elem.key = (u64)(uintptr_t)&key;
    a.elem.value = (u64)(uintptr_t)&val;
    if (bpf_sys(BPF_MAP_LOOKUP_ELEM, &a) < 0) return 0xdeadbeefdeadbeefULL;
    return val;
}

static u64 read_mem(u64 addr, const char *func) {
    static char logbuf[65536];
    int map_fd = make_map();
    if (map_fd < 0) { perror("map_create"); return 0; }
    int prog = load_prog(map_fd, addr, logbuf, sizeof(logbuf));
    if (prog < 0) { perror("prog_load"); fprintf(stderr, "verifier: %s\n", logbuf); close(map_fd); return 0; }
    int pfd = attach_kprobe_pmu(prog, func);
    if (pfd < 0) pfd = attach_kprobe_tracefs(prog, func);
    if (pfd < 0) { fprintf(stderr, "attach failed\n"); close(prog); close(map_fd); return 0; }
    usleep(100000);
    syscall(__NR_getpid);
    syscall(__NR_gettid);
    usleep(100000);
    u64 v = lookup(map_fd);
    close(pfd); close(prog); close(map_fd);
    return v;
}

int main(int argc, char **argv) {
    setvbuf(stdout, NULL, _IONBF, 0); setvbuf(stderr, NULL, _IONBF, 0); write(2, "BPFR_START\n", 11);
    const char *func = (argc > 2) ? argv[2] : "__arm64_sys_getpid";
    if (argc > 2 && strcmp(argv[1], "-f") == 0) {
        /* read 8 bytes at each address arg */
        for (int i = 2; i < argc; i++) {
            u64 a = strtoull(argv[i], NULL, 0);
            u64 v = read_mem(a, func);
            printf("0x%016llx = 0x%016llx\n", (unsigned long long)a, (unsigned long long)v);
        }
        return 0;
    }
    if (argc > 3 && strcmp(argv[1], "-n") == 0) {
        int cnt = atoi(argv[2]);
        u64 a = strtoull(argv[3], NULL, 0);
        const char *fn = (argc > 4) ? argv[4] : "__arm64_sys_getpid";
        for (int i = 0; i < cnt; i++) {
            u64 v = read_mem(a + (u64)i * 8, fn);
            printf("0x%016llx = 0x%016llx\n", (unsigned long long)(a + (u64)i * 8), (unsigned long long)v);
        }
        return 0;
    }
    if (argc < 2) { fprintf(stderr, "usage: %s <addr> [func]  |  %s -n count addr [func]\n", argv[0], argv[0]); return 1; }
    u64 addr = strtoull(argv[1], NULL, 0);
    u64 v = read_mem(addr, func);
    printf("0x%016llx = 0x%016llx\n", (unsigned long long)addr, (unsigned long long)v);
    return 0;
}



