/* Asset-free PS4 console probe for B2 fault handling.
 *
 * Build with -DUV_BUILD_B2_PROBE_APP=ON and run on a jailbroken PS4.
 * The 17 MiB reservation is deliberately above the 16 MiB eager-backing
 * threshold, so its first access exercises the SIGSEGV lazy-commit path.
 */
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../src/platform/platform.h"
#include "ps4_kit.h"
#include "ps4_kit_diag.h"

PS4_DIAG_DATA_DIR("/data/uncharted-ps4");

#define PROBE_BYTES (17u * 1024u * 1024u)
#define THREADS 8

static volatile unsigned g_hook_calls;
static volatile unsigned g_ready;
static volatile unsigned g_go;
static void *g_probe_base;

void ps4_kit_configure_heap(ps4_kit_heap_options *o) {
    o->log_tag = "uncharted-b2";
}

static int make_writable(void *address) {
    uintptr_t p = (uintptr_t)address;
    uintptr_t start = (uintptr_t)g_probe_base;
    if (!g_probe_base || p < start || p - start >= PROBE_BYTES) return 0;
    uintptr_t page = p & ~(uintptr_t)(plat_page_size() - 1);
    if (plat_protect((void *)page, plat_page_size(), 1) != 0) return 0;
    __atomic_add_fetch(&g_hook_calls, 1u, __ATOMIC_RELAXED);
    return 1;
}

static void *touch_same_chunk(void *arg) {
    uintptr_t index = (uintptr_t)arg;
    __atomic_add_fetch(&g_ready, 1u, __ATOMIC_RELEASE);
    while (!__atomic_load_n(&g_go, __ATOMIC_ACQUIRE)) {
        plat_sleep_ns(1000ull);
    }
    volatile uint8_t *p = (volatile uint8_t *)g_probe_base + 0x20000u + index;
    *p = (uint8_t)(0x40u + index);
    return NULL;
}

static int check(int ok, const char *what) {
    printf("%s: %s\n", ok ? "PASS" : "FAIL", what);
    ps4_boot_tracef("b2: %s: %s", ok ? "PASS" : "FAIL", what);
    return ok ? 0 : 1;
}

int main(void) {
    int failures = 0;
    ps4_boot_trace("b2: fault probe entered");
    /* ps4-kit installs its crash handler during process startup. Preserve it
     * before installing the runtime's dispatcher. */
    plat_set_crash_handler(NULL);

    ps4_boot_trace("b2: testing plat_backtrace");
    plat_backtrace(stderr);

    g_probe_base = plat_reserve(PROBE_BYTES);
    failures += check(g_probe_base != NULL, "reserve 17 MiB lazy guest range");
    if (!g_probe_base) {
        ps4_boot_trace("b2: exiting early (reserve failed)");
        ps4_kit_exit(1);
    }

    volatile uint8_t *bytes = (volatile uint8_t *)g_probe_base;
    failures += check(bytes[0x10000u] == 0, "first-touch read returns zero");
    bytes[0x10001u] = 0x5A;
    failures += check(bytes[0x10001u] == 0x5A, "first-touch write succeeds");

    ps4_boot_tracef("b2: spawning %d concurrent workers", THREADS);
    pthread_t workers[THREADS];
    int created = 0;
    for (uintptr_t i = 0; i < THREADS; ++i) {
        if (pthread_create(&workers[i], NULL, touch_same_chunk, (void *)i) != 0) {
            failures += check(0, "create concurrent first-touch worker");
            break;
        }
        ++created;
    }
    ps4_boot_tracef("b2: created %d workers, waiting for ready", created);
    while (__atomic_load_n(&g_ready, __ATOMIC_ACQUIRE) != (unsigned)created) {
        plat_sleep_ns(1000ull);
    }
    ps4_boot_trace("b2: all workers ready, releasing barrier");
    __atomic_store_n(&g_go, 1u, __ATOMIC_RELEASE);
    for (int i = 0; i < created; ++i) pthread_join(workers[i], NULL);
    ps4_boot_trace("b2: all workers joined");
    int concurrent_ok = created == THREADS;
    for (uintptr_t i = 0; i < THREADS; ++i)
        concurrent_ok = concurrent_ok && bytes[0x20000u + i] == (uint8_t)(0x40u + i);
    failures += check(concurrent_ok, "concurrent first touches share one 64 KiB chunk safely");

    /* Map this chunk before protecting one 16 KiB page. */
    bytes[0x30000u] = 1;
    uintptr_t page = ((uintptr_t)((uint8_t *)g_probe_base + 0x30000u)) &
                     ~(uintptr_t)(plat_page_size() - 1);
    failures += check(plat_protect((void *)page, plat_page_size(), 0) == 0,
                      "make guest page read-only");
    plat_add_fault_hook(make_writable);
    bytes[0x30000u] = 0xA5;
    failures += check(bytes[0x30000u] == 0xA5 && g_hook_calls == 1,
                      "write-protection fault reaches hook and retries");

    printf("B2 probe: %d failure(s)\n", failures);
    ps4_boot_tracef("b2: done (%d failure(s))", failures);
    ps4_kit_exit(failures ? 1 : 0);
}
