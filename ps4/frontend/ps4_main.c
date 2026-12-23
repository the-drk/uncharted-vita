/*
 * Minimal D1 PS4 frontend (asset-free bring-up executable).
 *
 * Proves on hardware:
 *   1. ps4-kit startup, heap configuration, and /data/uncharted-ps4/{game,saves,cache,logs} creation.
 *   2. boot-trace.log writing via ps4-kit's diagnostics (ps4_kit_diag.h).
 *   3. B1/B2/B3 platform calls (crash dispatcher hook, clock, CPU time, thread name, entropy).
 *   4. VideoOut open, 2 MiB-aligned WC_GARLIC direct-memory double buffer registration (slots 12-13,
 *      keeping 0-11 reserved for Vulkan swapchains per ps4_vk_wsi.h), CPU clear to a solid color,
 *      and vsync flip with flipArg >= 0x4c000000.
 *
 * VideoOut direct-memory constants (WC_GARLIC = 3, PROT_CPU_GPU_RW = 0x33, FLIP_ARG_BASE = 0x4c000000)
 * match HENkaku-PS4's console-tested launcher (see UPSTREAMS.md).
 */
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

#include <orbis/VideoOut.h>

#include "../../src/platform/platform.h"
#include "../sce_kernel.h"
#include "ps4_kit.h"
#include "ps4_kit_diag.h"

/* Configure ps4-kit's diagnostics directory before main() runs. */
PS4_DIAG_DATA_DIR("/data/uncharted-ps4");

#define UV_DATA_ROOT    "/data/uncharted-ps4"
#define UV_SCREEN_W     1920u
#define UV_SCREEN_H     1080u
#define UV_ALIGN_2M     (2u * 1024u * 1024u)
#define UV_BUF_BYTES    (((UV_SCREEN_W * UV_SCREEN_H * 4u) + UV_ALIGN_2M - 1u) & ~(UV_ALIGN_2M - 1u))
#define UV_BUF_FIRST    12      /* ps4kit::kAppFirstBuffer: leaves 0-11 free for Vulkan swapchains */
#define UV_BUF_COUNT    2
#define UV_WC_GARLIC    3       /* write-combined direct memory, display-readable */
#define UV_PROT_CPUGPU  0x33    /* CPU + GPU read/write */
#define UV_FLIP_BASE    0x4c000000ll
#define UV_CLEAR_ABGR   0xFF2B3A4Au /* dark slate-blue (ABGR8888): unmistakable D1 bring-up screen */

void ps4_kit_configure_heap(ps4_kit_heap_options *o) {
    /* Runs before static constructors: only assign fields (no allocation or syscalls). */
    o->log_tag = "uncharted";
}

static void uv_mkdir_p(const char *path) {
    if (mkdir(path, 0777) == 0 || errno == EEXIST) {
        ps4_boot_tracef("d1: dir ok: %s", path);
    } else {
        ps4_boot_tracef("d1: mkdir failed: %s (errno=%d)", path, errno);
    }
}

static void uv_init_data_dirs(void) {
    uv_mkdir_p(UV_DATA_ROOT);
    uv_mkdir_p(UV_DATA_ROOT "/game");
    uv_mkdir_p(UV_DATA_ROOT "/saves");
    uv_mkdir_p(UV_DATA_ROOT "/cache");
    uv_mkdir_p(UV_DATA_ROOT "/logs");
}

static void uv_fill_buffer(uint32_t *pixels, uint32_t color) {
    const size_t count = (size_t)UV_SCREEN_W * (size_t)UV_SCREEN_H;
    for (size_t i = 0; i < count; ++i) {
        pixels[i] = color;
    }
}

static int uv_videoout_clear_once(void) {
    const int video = sceVideoOutOpen(0xFF, 0, 0, NULL);
    ps4_boot_tracef("d1: sceVideoOutOpen = 0x%x", (unsigned)video);
    if (video < 0) return -1;

    off_t phys = 0;
    const size_t total = (size_t)UV_BUF_COUNT * (size_t)UV_BUF_BYTES;
    const size_t direct_size = sceKernelGetDirectMemorySize();
    int32_t rc = sceKernelAllocateDirectMemory(0, (off_t)direct_size, total, UV_ALIGN_2M,
                                               UV_WC_GARLIC, &phys);
    ps4_boot_tracef("d1: alloc direct %zu bytes = 0x%x (phys=0x%llx)",
                    total, (unsigned)rc, (unsigned long long)phys);
    if (rc != 0) return -1;

    void *base = NULL;
    rc = sceKernelMapDirectMemory(&base, total, UV_PROT_CPUGPU, 0, phys, UV_ALIGN_2M);
    ps4_boot_tracef("d1: map direct = 0x%x (base=%p)", (unsigned)rc, base);
    if (rc != 0 || !base) {
        (void)sceKernelReleaseDirectMemory(phys, total);
        return -1;
    }

    uint8_t *b0 = (uint8_t *)base;
    uint8_t *b1 = b0 + UV_BUF_BYTES;
    void *addresses[UV_BUF_COUNT] = { b0, b1 };

    OrbisVideoOutBufferAttribute attr;
    memset(&attr, 0, sizeof(attr));
    sceVideoOutSetBufferAttribute(&attr,
                                  ORBIS_VIDEO_OUT_PIXEL_FORMAT_A8B8G8R8_SRGB,
                                  ORBIS_VIDEO_OUT_TILING_MODE_LINEAR,
                                  0, UV_SCREEN_W, UV_SCREEN_H, UV_SCREEN_W);

    const int set = sceVideoOutRegisterBuffers(video, UV_BUF_FIRST, addresses, UV_BUF_COUNT, &attr);
    ps4_boot_tracef("d1: sceVideoOutRegisterBuffers(%d..%d) = 0x%x",
                    UV_BUF_FIRST, UV_BUF_FIRST + UV_BUF_COUNT - 1, (unsigned)set);
    if (set < 0) {
        (void)sceKernelReleaseDirectMemory(phys, total);
        return -1;
    }

    uv_fill_buffer((uint32_t *)b0, UV_CLEAR_ABGR);
    const int flip = sceVideoOutSubmitFlip(video, UV_BUF_FIRST,
                                           ORBIS_VIDEO_OUT_FLIP_VSYNC, UV_FLIP_BASE + 1);
    ps4_boot_tracef("d1: sceVideoOutSubmitFlip = 0x%x", (unsigned)flip);
    return flip < 0 ? -1 : 0;
}

static void uv_log_platform_smoke(void) {
    char tname[40];
    memset(tname, 0, sizeof(tname));
    plat_thread_name(tname, sizeof(tname));

    uint8_t rnd[8];
    memset(rnd, 0, sizeof(rnd));
    plat_random(rnd, sizeof(rnd));

    ps4_boot_tracef("d1: plat cpus=%d page=%zu now_us=%llu cpu_s=%.6f thread='%s'",
                    plat_cpu_count(), plat_page_size(),
                    (unsigned long long)plat_now_us(),
                    plat_cpu_seconds(),
                    tname[0] ? tname : "(unnamed)");
    ps4_boot_tracef("d1: plat_random=%02x%02x%02x%02x%02x%02x%02x%02x",
                    rnd[0], rnd[1], rnd[2], rnd[3], rnd[4], rnd[5], rnd[6], rnd[7]);
}

int main(void) {
    ps4_boot_trace("d1: main entered");
    plat_set_crash_handler(NULL);
    uv_init_data_dirs();
    uv_log_platform_smoke();

#ifdef UV_ENABLE_E5_VK_PROBE
    extern int uv_vk_probe_run(void);
    const int vk_ok = uv_vk_probe_run() == 0;
    ps4_boot_tracef("d1: e5 vulkan probe %s", vk_ok ? "OK" : "FAILED");
#else
    const int vk_ok = 1;
#endif

    const int video_ok = uv_videoout_clear_once() == 0;
    ps4_boot_tracef("d1: videoout clear %s", video_ok ? "OK" : "FAILED");

    /* Keep the clear color visible for 5 seconds on real hardware before exiting cleanly. */
    plat_sleep_ns(5000000000ull);
    ps4_boot_trace("d1: exiting cleanly");
    ps4_kit_exit((video_ok && vk_ok) ? 0 : 1);
}
