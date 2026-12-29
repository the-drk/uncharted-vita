/*
 * The PS4 implementation of abyssport's platform.h (src/platform/platform.h, imported unchanged).
 *
 * B1: reservation, protection, page size and clocks.
 * B2: Orbis SIGSEGV/SIGBUS dispatch, fault-hook dispatch and lazy 64 KiB backing
 *     for the 4 GiB guest reservation. The signal ABI is kept in signal_context.h.
 *
 * Adapted from mw3-recomp's PS4 guest-memory and signal-context implementation.
 * See UPSTREAMS.md and docs/LEGAL.md for source commits and licence boundaries.
 */
#include "../src/platform/platform.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <time.h>

#include "sce_kernel.h"
#include "signal_context.h"

#ifndef CLOCK_PROCESS_CPUTIME_ID
/* FreeBSD / Orbis value (matches ps4-kit's libc overlay time.h). */
#define CLOCK_PROCESS_CPUTIME_ID 15
#endif

/* Protection bits as the kernel takes them. */
#define UV_PROT_NONE 0x00
#define UV_PROT_READ 0x01
#define UV_PROT_WRITE 0x02

#define UV_PAGE       16384u
#define UV_COMMIT     65536u
#define UV_MAX_RANGES 4
#define UV_MAX_CHUNKS 65536u
#define UV_EAGER_LIMIT (16u * 1024u * 1024u)

typedef struct UvReservation {
    uint8_t *base;
    size_t bytes;
    size_t chunks;
    uint8_t mapped[UV_MAX_CHUNKS];
} UvReservation;

static UvReservation g_reservations[UV_MAX_RANGES];
static unsigned g_reservation_count;
static int g_dmem_aliasing_ready;
static volatile int g_fault_lock;
static int g_fault_installed;

#define UV_MAX_HOOKS 4
static PlatFaultHook g_hooks[UV_MAX_HOOKS];
static unsigned g_nhooks;
static UvOrbisSignalAction g_previous[2];

/* A tiny spin lock: the fault path must not enter pthread or allocate memory. */
static void uv_lock(void) {
    while (__atomic_test_and_set(&g_fault_lock, __ATOMIC_ACQUIRE)) {
        while (__atomic_load_n(&g_fault_lock, __ATOMIC_RELAXED)) {
#if defined(__x86_64__) || defined(_M_X64)
            __asm__ __volatile__("pause" ::: "memory");
#endif
        }
    }
}
static void uv_unlock(void) {
    __atomic_clear(&g_fault_lock, __ATOMIC_RELEASE);
}

static void uv_zero_chunk(uint8_t *p) {
    /* Keep first-touch zeroing local and independent of allocator/stdio locks. */
    volatile uint8_t *v = p;
    for (size_t i = 0; i < UV_COMMIT; ++i) v[i] = 0;
}

/* Called with g_fault_lock held. One physical 64 KiB allocation backs one chunk. */
static int uv_map_chunk(UvReservation *r, size_t index) {
    if (index >= r->chunks) return 0;
    if (r->mapped[index]) return 1;

    off_t phys = 0;
    size_t direct_size = sceKernelGetDirectMemorySize();
    int32_t result = sceKernelAllocateDirectMemory(0, (off_t)direct_size,
                                                    UV_COMMIT, UV_COMMIT, 0, &phys);
    if (result != 0) return 0;

    void *at = r->base + index * UV_COMMIT;
    /* Orbis sceKernelMapDirectMemory uses 0x02 for CPU read/write
     * (confirmed by the console-tested MW3 PS4 guest-memory backend). This
     * is not the POSIX PROT_READ | PROT_WRITE bitmask (0x03). */
    result = sceKernelMapDirectMemory(&at, UV_COMMIT, 0x02,
                                      0x10, phys, UV_COMMIT);
    if (result != 0 || at != r->base + index * UV_COMMIT) {
        (void)sceKernelReleaseDirectMemory(phys, UV_COMMIT);
        return 0;
    }

    uv_zero_chunk((uint8_t *)at);
    r->mapped[index] = 1;
    return 1;
}

/* Lazy commit is only for an address inside one of our reservations. A fault
 * on an already mapped page is a protection fault and belongs to a hook or the
 * fatal handler, unless the kernel reported SEGV_MAPERR (meaning another thread
 * raced and mapped this chunk while we waited on g_fault_lock). */
static int uv_commit_on_touch(void *address, int32_t si_code) {
    uintptr_t a = (uintptr_t)address;
    int handled = 0;
    uv_lock();
    for (unsigned i = 0; i < g_reservation_count; ++i) {
        UvReservation *r = &g_reservations[i];
        uintptr_t lo = (uintptr_t)r->base;
        if (a < lo || a - lo >= r->bytes) continue;
        size_t chunk = (size_t)(a - lo) / UV_COMMIT;
        if (chunk < r->chunks) {
            if (!r->mapped[chunk])
                handled = uv_map_chunk(r, chunk);
            else if (si_code == UV_SEGV_MAPERR)
                handled = 1;
        }
        break;
    }
    uv_unlock();
    return handled;
}

/* The PS4 kernel uses the Orbis/FreeBSD sigaction ABI. The previous handler is
 * restored for faults we do not own; returning then lets ps4-kit's earlier
 * crash handler record the fatal context. Do not log or allocate in this path. */
static void uv_fault_dispatch(int signal_number, void *info, void *context) {
    (void)context;
    void *address = (void *)(uintptr_t)uv_orbis_signal_address(info);
    int32_t si_code = uv_orbis_signal_code(info);

    for (unsigned i = g_nhooks; i > 0; --i) {
        if (g_hooks[i - 1] && g_hooks[i - 1](address)) return;
    }
    if (uv_commit_on_touch(address, si_code)) return;

    unsigned slot = signal_number == UV_SIGBUS ? 1u : 0u;
    UvOrbisSignalAction *previous = &g_previous[slot];

    /* Forward the original signal on this thread with the original context.
     * Merely restoring the action and returning does NOT invoke the previous
     * handler; it just retries the faulting instruction. Restore it after
     * forwarding so a previous handler that returns cannot recurse forever. */
    if (previous->flags & UV_SA_SIGINFO) {
        if (previous->handler)
            previous->handler(signal_number, info, context);
    } else {
        void (*simple_handler)(int) = (void (*)(int))previous->handler;
        if (simple_handler && simple_handler != (void (*)(int))0 &&
            simple_handler != (void (*)(int))1)
            simple_handler(signal_number);
    }
    (void)uv_orbis_sigaction(signal_number, previous, NULL);
}

static int uv_install_fault_dispatch(void) {
    if (g_fault_installed) return 1;

    UvOrbisSignalAction action;
    memset(&action, 0, sizeof(action));
    action.handler = uv_fault_dispatch;
    action.flags = UV_SA_SIGINFO | UV_SA_ONSTACK;

    if (uv_orbis_sigaction(UV_SIGSEGV, &action, &g_previous[0]) != 0) {
        fprintf(stderr, "ps4: could not install SIGSEGV fault dispatch\n");
        return 0;
    }
    if (uv_orbis_sigaction(UV_SIGBUS, &action, &g_previous[1]) != 0) {
        (void)uv_orbis_sigaction(UV_SIGSEGV, &g_previous[0], NULL);
        fprintf(stderr, "ps4: could not install SIGBUS fault dispatch\n");
        return 0;
    }
    g_fault_installed = 1;
    return 1;
}

/* ---------------------------------------------------------------- memory (B1 + B2) */

void *plat_reserve(size_t bytes) {
    if (bytes == 0 || g_reservation_count >= UV_MAX_RANGES) return NULL;
    if (bytes > (size_t)UV_COMMIT * UV_MAX_CHUNKS) return NULL;

    size_t rounded = (bytes + UV_COMMIT - 1) & ~(size_t)(UV_COMMIT - 1);
    if (rounded < bytes) return NULL;

    if (!g_dmem_aliasing_ready) {
        int32_t alias = sceKernelEnableDmemAliasing();
        if (alias != 0) {
            fprintf(stderr, "ps4: sceKernelEnableDmemAliasing failed (0x%x)\n", (unsigned)alias);
            return NULL;
        }
        g_dmem_aliasing_ready = 1;
    }

    void *base = (void *)0x1000000000ull;
    int32_t result = sceKernelReserveVirtualRange(&base, rounded, 0, UV_COMMIT);
    if (result != 0 || !base) {
        fprintf(stderr, "ps4: could not reserve %zu bytes of guest address space (0x%x)\n",
                rounded, (unsigned)result);
        return NULL;
    }

    UvReservation *r = &g_reservations[g_reservation_count++];
    memset(r, 0, sizeof(*r));
    r->base = (uint8_t *)base;
    r->bytes = rounded;
    r->chunks = rounded / UV_COMMIT;

    /* The guest's 4 GiB arena remains demand-backed. Small bookkeeping
     * reservations are eagerly backed so a fault hook never faults while
     * reading its own page-state arrays. */
    if (rounded <= UV_EAGER_LIMIT) {
        uv_lock();
        for (size_t i = 0; i < r->chunks; ++i) {
            if (!uv_map_chunk(r, i)) {
                uv_unlock();
                fprintf(stderr, "ps4: could not back reservation chunk %zu\n", i);
                return NULL;
            }
        }
        uv_unlock();
    }
    return base;
}

int plat_protect(void *p, size_t bytes, int writable) {
    int prot = writable < 0 ? UV_PROT_NONE : writable ? (UV_PROT_READ | UV_PROT_WRITE) : UV_PROT_READ;
    return sceKernelMprotect(p, bytes, prot) == 0 ? 0 : -1;
}

size_t plat_page_size(void) { return UV_PAGE; }

/* ---------------------------------------------------------------- faults (B2) */

void plat_add_fault_hook(PlatFaultHook hook) {
    if (!hook || g_nhooks >= UV_MAX_HOOKS) return;
    g_hooks[g_nhooks++] = hook;
    (void)uv_install_fault_dispatch();
}

void plat_set_crash_handler(PlatCrashFn fn) {
    /* The Windows callback writes stdio and walks other threads. Calling it
     * from an Orbis signal context is not async-signal-safe. On PS4, ps4-kit's
     * fatal handler is installed earlier and receives unhandled faults when
     * this dispatcher restores the previous action. */
    (void)fn;
    (void)uv_install_fault_dispatch();
}

/* ---------------------------------------------------------------- diagnostics (B3) */

/* Optional ps4-kit diagnostic hook (ps4_kit_diag.h). Writes call-checked return addresses to
 * boot-trace.log without relying on frame pointers, which are omitted at -O2. */
extern void ps4_trace_callers(const char *what) __attribute__((weak));

void plat_thread_name(char *buf, size_t n) {
    if (!buf || n == 0) return;
    buf[0] = '\0';
    /* libkernel writes up to 32 bytes (NUL-terminated) into the caller's buffer. */
    char name[40];
    memset(name, 0, sizeof(name));
    void *self = scePthreadSelf();
    if (!self || scePthreadGetname(self, name) != 0) return;
    name[sizeof(name) - 1] = '\0';
    size_t len = strlen(name);
    if (len >= n) len = n - 1;
    memcpy(buf, name, len);
    buf[len] = '\0';
}

__attribute__((noinline)) void plat_backtrace(FILE *f) {
    if (!f) return;
    void *caller = __builtin_return_address(0);
    fprintf(f, "    #0  0x%016llx (immediate caller; frame pointers omitted at -O2)\n",
            (unsigned long long)(uintptr_t)caller);
    if (ps4_trace_callers) {
        ps4_trace_callers("uv_backtrace");
        fprintf(f, "    (full caller scan written to boot-trace.log via ps4-kit)\n");
    }
}

/* ---------------------------------------------------------------- time and processors */

int plat_cpu_count(void) {
    /* AMD Jaguar: eight cores on both the PS4 and the PS4 Pro. */
    return 8;
}

double plat_cpu_seconds(void) {
    struct timespec ts;
    memset(&ts, 0, sizeof(ts));
    if (clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts) != 0) return 0.0;
    return (double)ts.tv_sec + (double)ts.tv_nsec * 1e-9;
}

uint64_t plat_now_us(void) {
    uint64_t counter = sceKernelGetProcessTimeCounter();
    uint64_t freq = sceKernelGetProcessTimeCounterFrequency();
    if (!freq) return 0;
    uint64_t secs = counter / freq;
    uint64_t rest = counter % freq;
    return secs * 1000000u + rest * 1000000u / freq;
}

/* ps4-kit's getentropy() reads the kernel's arandom sysctl (no system module needed) and falls back to
   /dev/urandom; it takes at most 256 bytes per call. */
int getentropy(void *buffer, size_t length);

void plat_random(void *buf, size_t n) {
    unsigned char *out = (unsigned char *)buf;
    size_t done = 0;
    while (done < n) {
        size_t chunk = n - done < 256 ? n - done : 256;
        if (getentropy(out + done, chunk) != 0) break;
        done += chunk;
    }
    if (done == n) return;
    /* Kernel entropy unavailable: fall back to a non-secure generator for the rest. */
    uint64_t s = plat_now_us() ^ 0x9E3779B97F4A7C15ull;
    for (size_t i = done; i < n; i++) {
        s ^= s << 13; s ^= s >> 7; s ^= s << 17;
        out[i] = (unsigned char)s;
    }
}

void plat_pass_foreground(void) { }

void plat_sleep_ns(uint64_t ns) {
    uint64_t us = ns / 1000u;
    while (us > 0) {
        uint32_t chunk = us > 0xFFFFFFFFull ? 0xFFFFFFFFu : (uint32_t)us;
        sceKernelUsleep(chunk);
        us -= chunk;
    }
}
