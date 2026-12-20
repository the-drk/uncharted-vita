/*
 * The PS4 implementation of abyssport's platform.h (src/platform/platform.h, imported unchanged).
 *
 * Task B1 (WORK_PLAN.md): guest memory reservation, page protection, page size, clocks, sleep, CPU count.
 * Stubs, filled in later: B2 fault dispatch (plat_add_fault_hook, plat_set_crash_handler, the Orbis signal
 * context), B3 thread names, backtraces, CPU time and random bytes.
 *
 * Guest memory: plat_reserve reserves the range only; nothing is backed until a page is committed. Committing
 * on first touch is B2 (the Windows version does it in its exception handler, which is also not yet ported).
 * Until B2, a touch of an unbacked page faults and the process stops with the platform's default crash.
 *
 * Page size: 16 KiB, the granularity of the PS4's direct memory as MW3's tests used it. Abyssport's write
 * watching takes its granularity from plat_page_size, so B5 checks it against 4 KiB behaviour on the console.
 */
#include "../src/platform/platform.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "sce_kernel.h"

/* Protection bits as the kernel takes them. */
#define UV_PROT_NONE 0x00
#define UV_PROT_READ 0x01
#define UV_PROT_WRITE 0x02

#define UV_PAGE 16384u

/* ---------------------------------------------------------------- memory (B1) */

void *plat_reserve(size_t bytes) {
    if (bytes == 0) return NULL;
    void *base = NULL;
    /* An address hint, as MW3 uses (0x1000000000); the kernel may choose another. */
    void *hint = (void *)0x1000000000ull;
    base = hint;
    int32_t r = sceKernelReserveVirtualRange(&base, bytes, 0, UV_PAGE);
    if (r != 0) {
        fprintf(stderr, "ps4: could not reserve %zu bytes of guest address space (0x%x)\n", bytes, (unsigned)r);
        return NULL;
    }
    /* Reserved, not backed: see the file comment. */
    return base;
}

int plat_protect(void *p, size_t bytes, int writable) {
    int prot = writable < 0 ? UV_PROT_NONE : writable ? (UV_PROT_READ | UV_PROT_WRITE) : UV_PROT_READ;
    return sceKernelMprotect(p, bytes, prot) == 0 ? 0 : -1;
}

size_t plat_page_size(void) { return UV_PAGE; }

/* ---------------------------------------------------------------- faults (B2 stubs) */

#define UV_MAX_HOOKS 4
static PlatFaultHook g_hooks[UV_MAX_HOOKS];
static int g_nhooks;
static PlatCrashFn g_crash;

/* Registered, not yet dispatched: B2 calls these from the Orbis signal handler. */
void plat_add_fault_hook(PlatFaultHook hook) {
    if (hook && g_nhooks < UV_MAX_HOOKS) g_hooks[g_nhooks++] = hook;
}

void plat_set_crash_handler(PlatCrashFn fn) { g_crash = fn; }

/* ---------------------------------------------------------------- diagnostics (B3 stubs) */

void plat_thread_name(char *buf, size_t n) {
    if (n) buf[0] = 0; /* names are set through ps4-kit; reading them back is B3 */
}

void plat_backtrace(FILE *f) {
    fprintf(f, "    (no native backtrace on the PS4 yet; task B3)\n");
}

/* ---------------------------------------------------------------- time and processors */

int plat_cpu_count(void) {
    /* AMD Jaguar: eight cores on both the PS4 and the PS4 Pro. */
    return 8;
}

double plat_cpu_seconds(void) {
    /* B3: per-process CPU time is not yet available from the kernel calls in use. */
    return 0.0;
}

uint64_t plat_now_us(void) {
    uint64_t counter = sceKernelGetProcessTimeCounter();
    uint64_t freq = sceKernelGetProcessTimeCounterFrequency();
    if (!freq) return 0;
    /* Split the multiply so the counter's range does not overflow 64 bits. */
    uint64_t secs = counter / freq;
    uint64_t rest = counter % freq;
    return secs * 1000000u + rest * 1000000u / freq;
}

void plat_random(void *buf, size_t n) {
    /* B3: replace with a kernel random source. This fallback is not secure, and it is only used for the
     * install's own identifiers. Seeded from the monotonic clock. */
    uint64_t s = plat_now_us() ^ 0x9E3779B97F4A7C15ull;
    unsigned char *out = buf;
    for (size_t i = 0; i < n; i++) {
        s ^= s << 13; s ^= s >> 7; s ^= s << 17;
        out[i] = (unsigned char)s;
    }
}

void plat_pass_foreground(void) { /* the PS4 foreground is managed by the system; nothing to hand back */ }

void plat_sleep_ns(uint64_t ns) {
    uint64_t us = ns / 1000u;
    /* sceKernelUsleep takes 32 bits; cap long sleeps and loop. */
    while (us > 0) {
        uint32_t chunk = us > 0xFFFFFFFFull ? 0xFFFFFFFFu : (uint32_t)us;
        sceKernelUsleep(chunk);
        us -= chunk;
    }
}
