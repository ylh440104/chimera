#define _GNU_SOURCE
#include "chm_session.h"

#include <dlfcn.h>
#include <errno.h>
#include <setjmp.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <ucontext.h>
#include <unistd.h>
#ifdef __ANDROID__
#include <android/log.h>
#endif

#ifndef MAP_FIXED_NOREPLACE
#define MAP_FIXED_NOREPLACE 0x100000
#endif

#include "guest_gate.inc"

#define CHM_ALTSTACK 65536

static _Thread_local sigjmp_buf g_jump;
static _Thread_local sigjmp_buf g_probe_jump;
static _Thread_local volatile sig_atomic_t g_probing;
static _Thread_local volatile sig_atomic_t g_armed;
static _Thread_local char g_altstack[CHM_ALTSTACK];
static _Thread_local char g_fault[512];
static _Thread_local uint64_t g_pc;
static _Thread_local uint64_t g_fp;
static _Thread_local uint64_t g_lr;
static _Thread_local uint64_t g_sp;
static _Thread_local uint64_t g_far;
static _Thread_local int g_signal;
static _Thread_local int g_code;
static _Thread_local chm_session *g_guest_session;
static _Thread_local uint64_t g_regs[31];
static _Thread_local int g_installed;

static int guest_pc_mapped(chm_session *s, uint64_t pc)
{
    int i;

    if (!s || !pc)
        return 0;
    for (i = 0; i < s->image_count; i++) {
        uint64_t lo = s->images[i].vm_min + s->images[i].slide;
        uint64_t hi = s->images[i].vm_max + s->images[i].slide;
        if (pc >= lo && pc < hi)
            return 1;
    }
    return 0;
}

static int emulate_guest_tls(ucontext_t *uc, uint32_t word, uint64_t far);
static int probe_read32(uint64_t addr, uint32_t *out);

static int darwin_tls_page(uint64_t address)
{
    return address >= UINT64_C(0x3d400000000) && address < UINT64_C(0x3d500000000);
}

static int darwin_tls_fill(uint64_t address)
{
    uintptr_t page = (uintptr_t)address & ~(uintptr_t)0xfff;
    if (!mprotect((void *)page, 4096, PROT_READ | PROT_WRITE))
        return 0;
    uint64_t base = address & ~(uint64_t)0xffff;
    void *area = mmap((void *)(uintptr_t)base, 65536, PROT_READ | PROT_WRITE,
                      MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);
    if (area == MAP_FAILED)
        return errno ? errno : 1;
    return 0;
}

static void handler(int sig, siginfo_t *info, void *ctx)
{
    ucontext_t *uc = ctx;
    if (g_probing)
        siglongjmp(g_probe_jump, 1);
    if (g_armed && info && darwin_tls_page((uint64_t)(uintptr_t)info->si_addr)) {
        if (!darwin_tls_fill((uint64_t)(uintptr_t)info->si_addr))
            return;
    }
    if (g_armed && uc && guest_pc_mapped(g_guest_session, (uint64_t)uc->uc_mcontext.pc)) {
        uint32_t word = 0;
        if (probe_read32((uint64_t)uc->uc_mcontext.pc, &word) &&
            emulate_guest_tls(uc, word, info ? (uint64_t)(uintptr_t)info->si_addr : 0))
            return;
    }
    if (!g_armed) {
        Dl_info fault_info;
        Dl_info return_info;
        uint64_t pc = uc ? (uint64_t)uc->uc_mcontext.pc : 0;
        uint64_t lr = uc ? (uint64_t)uc->uc_mcontext.regs[30] : 0;
        memset(&fault_info, 0, sizeof(fault_info));
        memset(&return_info, 0, sizeof(return_info));
        dladdr((void *)(uintptr_t)pc, &fault_info);
        dladdr((void *)(uintptr_t)lr, &return_info);
        FILE *maps = fopen("/proc/self/maps", "re");
        if (maps) {
            char row[512];
            while (fgets(row, sizeof(row), maps)) {
                unsigned long long lo = 0, hi = 0;
                char perms[8] = {0};
                if (sscanf(row, "%llx-%llx %7s", &lo, &hi, perms) == 3 &&
                    pc >= lo && pc < hi) {
                    dprintf(2, "[chimera] pc page %s\n", row);
                    break;
                }
            }
            fclose(maps);
        }
        dprintf(2, "[chimera] fault outside guard sig=%d addr=0x%llx pc=0x%llx %s+0x%llx %s lr=0x%llx %s+0x%llx %s\n", sig,
                (unsigned long long)(info ? (uintptr_t)info->si_addr : 0), (unsigned long long)pc,
                fault_info.dli_fname ? fault_info.dli_fname : "?",
                fault_info.dli_fbase ? (unsigned long long)(pc - (uintptr_t)fault_info.dli_fbase) : 0,
                fault_info.dli_sname ? fault_info.dli_sname : "?", (unsigned long long)lr,
                return_info.dli_fname ? return_info.dli_fname : "?",
                return_info.dli_fbase ? (unsigned long long)(lr - (uintptr_t)return_info.dli_fbase) : 0,
                return_info.dli_sname ? return_info.dli_sname : "?");
        _exit(9);
    }
    g_signal = sig;
    g_far = info ? (uint64_t)(uintptr_t)info->si_addr : 0;
    if (uc) {
        int i;

        g_pc = (uint64_t)uc->uc_mcontext.pc;
        g_lr = (uint64_t)uc->uc_mcontext.regs[30];
        g_sp = (uint64_t)uc->uc_mcontext.sp;
        g_fp = (uint64_t)uc->uc_mcontext.regs[29];
        for (i = 0; i < 31; i++)
            g_regs[i] = (uint64_t)uc->uc_mcontext.regs[i];
    }
    g_code = info ? info->si_code : 0;
    g_armed = 0;
    siglongjmp(g_jump, 1);
}

void chm_trap_install(void)
{
    struct sigaction sa;
    stack_t ss;

    if (g_installed)
        return;
    memset(&sa, 0, sizeof(sa));
    sa.sa_sigaction = handler;
    sa.sa_flags = SA_SIGINFO | SA_ONSTACK;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGSEGV, &sa, NULL);
    sigaction(SIGBUS, &sa, NULL);
    sigaction(SIGILL, &sa, NULL);
    sigaction(SIGFPE, &sa, NULL);
    sigaction(SIGABRT, &sa, NULL);
    sigaction(SIGTRAP, &sa, NULL);
    ss.ss_sp = g_altstack;
    ss.ss_size = sizeof(g_altstack);
    ss.ss_flags = 0;
    sigaltstack(&ss, NULL);
    g_installed = 1;
}

typedef struct {
    chm_image *img;
    int argc;
    char **argv;
} run_args;

static int run_body(void *p)
{
    run_args *a = p;
    return chm_run(a->img, a->argc, a->argv);
}


#define CHM_GUEST_TLS_BLOCK (1024u * 1024u)

static _Thread_local uint8_t *g_tls_block;

static uint8_t *guest_tls_block(void)
{
    if (!g_tls_block)
        g_tls_block = calloc(1, CHM_GUEST_TLS_BLOCK);
    return g_tls_block;
}

/*
 * Darwin code compiled for the local-exec TLS model reads TPIDRRO_EL0 and
 * indexes it directly. Linux owns that register, so the guest can only observe
 * zero. Emulate the resulting access against a per-thread block instead of
 * failing the whole session: the frame layout and zero-initialised contents
 * match Darwin's thread-local storage closely enough for Unity's accessors.
 */
static int emulate_guest_tls(ucontext_t *uc, uint32_t word, uint64_t far)
{
    unsigned long long *regs;
    unsigned size, opc, rt, rn, rm, option, scaled;
    uint64_t index, offset;
    uint8_t *block;

    if (!uc || (word & 0x3B000C00u) != 0x38000800u)
        return 0;
    size = word >> 30;
    opc = (word >> 22) & 3u;
    rm = (word >> 16) & 31u;
    option = (word >> 13) & 7u;
    scaled = (word >> 12) & 1u;
    rn = (word >> 5) & 31u;
    rt = word & 31u;
    if (opc > 1 || rn == 31 || rm == 31 || !scaled || option != 3)
        return 0;
    regs = (unsigned long long *)uc->uc_mcontext.regs;
    if (regs[rn])
        return 0;
    index = regs[rm];
    offset = index << size;
    if (!index || offset != far || offset + (1u << size) > CHM_GUEST_TLS_BLOCK)
        return 0;
    block = guest_tls_block();
    if (!block)
        return 0;
    if (opc == 1) {
        uint64_t value = 0;
        memcpy(&value, block + offset, 1u << size);
        regs[rt] = value;
    } else {
        uint64_t value = regs[rt];
        memcpy(block + offset, &value, 1u << size);
    }
    uc->uc_mcontext.pc += 4;
    return 1;
}

static int probe_read32(uint64_t addr, uint32_t *out)
{
    volatile int ok = 0;

    if (!addr || (addr & 3))
        return 0;
    g_probing = 1;
    if (sigsetjmp(g_probe_jump, 1) == 0) {
        *out = *(volatile uint32_t *)(uintptr_t)addr;
        ok = 1;
    }
    g_probing = 0;
    return (int)ok;
}

static void dump_registers(chm_session *s)
{
    int i;

    if (!s)
        return;
    chm_session_log(s, "si_code %d pc 0x%llx lr 0x%llx sp 0x%llx fp 0x%llx far 0x%llx",
                    g_code, (unsigned long long)g_pc, (unsigned long long)g_lr,
                    (unsigned long long)g_sp, (unsigned long long)g_fp,
                    (unsigned long long)g_far);
    for (i = 0; i < 31; i++) {
        uint32_t word = 0;
        uint64_t addr = g_pc + (uint64_t)((int64_t)i * 4 - 16);
        if (!probe_read32(addr, &word))
            break;
        chm_session_log(s, "  insn%s 0x%llx %08x", addr == g_pc ? "*" : " ",
                        (unsigned long long)addr, word);
    }
    for (i = 0; i < 31; i++) {
        if (!g_regs[i])
            continue;
        chm_session_log(s, "  x%d 0x%llx", i, (unsigned long long)g_regs[i]);
    }
}

static int probe_read(uint64_t addr, uint64_t *out)
{
    volatile int ok = 0;

    if (!addr || (addr & 7))
        return 0;
    g_probing = 1;
    if (sigsetjmp(g_probe_jump, 1) == 0) {
        *out = *(volatile uint64_t *)(uintptr_t)addr;
        ok = 1;
    }
    g_probing = 0;
    return (int)ok;
}

static void describe_value(chm_session *s, int slot, uint64_t v)
{
    int k;

    for (k = 0; k < s->image_count; k++) {
        chm_image *img = &s->images[k];
        uint32_t q;

        for (q = 0; q < img->nsegs; q++) {
            chm_segment *sg = &img->segs[q];
            uint64_t start = sg->vmaddr + img->slide;
            int j;

            if (!sg->vmsize || v < start || v >= start + sg->vmsize)
                continue;
            for (j = 0; j < (int)sg->nsects; j++) {
                uint64_t ss = sg->sects[j].addr + img->slide;

                if (v >= ss && v < ss + sg->sects[j].size) {
                    chm_session_log(s, "  slot %d 0x%llx img%d %s+0x%llx", slot,
                                    (unsigned long long)v, k, sg->sects[j].sect,
                                    (unsigned long long)(v - ss));
                    return;
                }
            }
            chm_session_log(s, "  slot %d 0x%llx img%d %s+0x%llx", slot,
                            (unsigned long long)v, k, sg->name,
                            (unsigned long long)(v - start));
            return;
        }
    }
}

static int guest_text_address(chm_session *s, uint64_t v, char *text, size_t size)
{
    int k;

    for (k = 0; s && k < s->image_count; ++k) {
        chm_image *img = &s->images[k];
        uint32_t q;
        for (q = 0; q < img->nsegs; ++q) {
            chm_segment *sg = &img->segs[q];
            uint64_t start = sg->vmaddr + img->slide;
            int j;
            if (!(sg->initprot & 4) || v < start || v >= start + sg->vmsize)
                continue;
            for (j = 0; j < (int)sg->nsects; ++j) {
                uint64_t ss = sg->sects[j].addr + img->slide;
                if (v >= ss && v < ss + sg->sects[j].size) {
                    snprintf(text, size, "img%d %s+0x%llx", k, sg->sects[j].sect,
                             (unsigned long long)(v - ss));
                    return 1;
                }
            }
            snprintf(text, size, "img%d %s+0x%llx", k, sg->name,
                     (unsigned long long)(v - start));
            return 1;
        }
    }
    return 0;
}

static void dump_stack(chm_session *s, uint64_t sp)
{
    int i;

    if (!s || !sp)
        return;
    chm_session_log(s, "stack base 0x%llx", (unsigned long long)sp);
    for (i = 0; i < 256; i++) {
        uint64_t v = 0;
        char text[160];

        if (!probe_read(sp + (uint64_t)i * 8, &v))
            break;
        if (!v || !guest_text_address(s, v, text, sizeof(text)))
            continue;
        chm_session_log(s, "  ret[%d] 0x%llx %s", i, (unsigned long long)v, text);
    }
    for (i = 0; i < 64; i++) {
        uint64_t v = 0;

        if (!probe_read(sp + (uint64_t)i * 8, &v))
            break;
        if (!v)
            continue;
        describe_value(s, i, v);
    }
    {
        uint64_t fp = g_fp;
        int n;
        for (n = 0; n < 16 && fp; n++) {
            uint64_t next = 0;
            uint64_t ret = 0;
            char text[256];
            if (!probe_read(fp, &next) || !probe_read(fp + 8, &ret))
                break;
            if (chm_session_symbolize(s, ret, text, sizeof(text)))
                chm_session_log(s, "  frame %d ret 0x%llx %s", n, (unsigned long long)ret, text);
            else
                chm_session_log(s, "  frame %d ret 0x%llx", n, (unsigned long long)ret);
            if (!ret || next <= fp)
                break;
            fp = next;
        }
    }
}

static void describe_pc(chm_session *s, uint64_t pc)
{
    int i;
    char text[256];
    if (!s)
        return;
    if (chm_session_symbolize(s, pc, text, sizeof(text))) {
        chm_session_log(s, "fault at guest address %s", text);
        return;
    }
    for (i = 0; i < s->image_count; i++) {
        chm_image *img = &s->images[i];

        if (pc < img->vm_min + img->slide || pc >= img->vm_max + img->slide)
            continue;
        chm_session_log(s, "fault inside image[%d] %s offset 0x%llx", i, s->image_paths[i],
                        (unsigned long long)(pc - img->vm_min - img->slide));
        return;
    }
    chm_session_log(s, "fault pc outside loaded images");
    for (i = 0; i < s->image_count; i++)
        chm_session_log(s, "image[%d] %s range 0x%llx-0x%llx", i, s->image_paths[i],
                        (unsigned long long)(s->images[i].vm_min + s->images[i].slide),
                        (unsigned long long)(s->images[i].vm_max + s->images[i].slide));
}

int chm_session_execute(chm_session *s, chm_image *img, int argc, char **argv)
{
    run_args a = {img, argc, argv};
    return chm_session_callback(s, run_body, &a);
}

int chm_session_callback(chm_session *s, int (*body)(void *), void *context)
{
    if (!s || !body) return -1;
    chm_trap_install();
    g_guest_session = s;
    if (g_armed) return body(context);
    unsigned depth = guest_depth;
    chm_guest_lock();
    g_pc = g_lr = g_sp = g_far = g_fp = 0;
    g_signal = 0;
    if (sigsetjmp(g_jump, 1) == 0) {
        g_armed = 1;
        int rc = body(context);
        g_armed = 0;
        guest_restore_depth(depth);
        return rc;
    }
    g_armed = 0;
    {
        Dl_info dp;
        Dl_info dl;
        const char *pnm = "?";
        const char *lnm = "?";
        uint64_t poff = 0;
        uint64_t loff = 0;

        memset(&dp, 0, sizeof(dp));
        memset(&dl, 0, sizeof(dl));
        if (dladdr((void *)(uintptr_t)g_pc, &dp)) {
            if (dp.dli_sname)
                pnm = dp.dli_sname;
            poff = g_pc - (uint64_t)(uintptr_t)dp.dli_fbase;
        }
        if (dladdr((void *)(uintptr_t)g_lr, &dl)) {
            if (dl.dli_sname)
                lnm = dl.dli_sname;
            loff = g_lr - (uint64_t)(uintptr_t)dl.dli_fbase;
        }
        snprintf(g_fault, sizeof(g_fault),
                 "signal %d fault 0x%llx at %s+0x%llx(%s) from %s+0x%llx(%s)",
                 g_signal, (unsigned long long)g_far,
                 dp.dli_fname ? dp.dli_fname : "?", (unsigned long long)poff, pnm,
                 dl.dli_fname ? dl.dli_fname : "?", (unsigned long long)loff, lnm);
    }
    snprintf(s->fault, sizeof(s->fault), "%s", g_fault);
    chm_session_log(s, "%s", g_fault);
    describe_pc(s, g_pc);
    dump_registers(s);
    dump_stack(s, g_sp);
    chm_objc_dump_trace(s);
    guest_restore_depth(depth);
    return -2;
}

uint64_t chm_trap_reg(int index)
{
    return index >= 0 && index < 31 ? g_regs[index] : 0;
}

int chm_trap_code(void)
{
    return g_code;
}

uint64_t chm_trap_pc(void)
{
    return g_pc;
}

uint64_t chm_trap_lr(void)
{
    return g_lr;
}

int chm_trap_signal(void)
{
    return g_signal;
}

uint64_t chm_trap_fault_addr(void)
{
    return g_far;
}