/*
 * Minimal D1/D4 PS4 frontend (asset-free bring-up executable).
 *
 * Proves on hardware:
 *   1. ps4-kit startup, heap configuration, and /data/uncharted-ps4/{game,saves,cache,logs} creation.
 *   2. boot-trace.log writing via ps4-kit's diagnostics (ps4_kit_diag.h).
 *   3. B1/B2/B3 platform calls (crash dispatcher hook, clock, CPU time, thread name, entropy).
 *   4. VideoOut double-buffered clear + readable bitmap status text via uv_videoout (slots 12-13,
 *      keeping 0-11 reserved for Vulkan swapchains per ps4_vk_wsi.h).
 *   5. When UV_ENABLE_E5_VK_PROBE is set, runs the RADV/Liverpool Vulkan 1.1 probe and displays status.
 */
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

#include "../../src/platform/platform.h"
#include "ps4_kit.h"
#include "ps4_kit_diag.h"
#include "uv_videoout.h"

/* Configure ps4-kit's diagnostics directory before main() runs. */
PS4_DIAG_DATA_DIR("/data/uncharted-ps4");

#define UV_DATA_ROOT  "/data/uncharted-ps4"
#define UV_BG_ABGR    0xFF2B3A4Au /* dark slate-blue */
#define UV_FG_GOLD    0xFF4AC2F0u /* gold highlight (ABGR8888) */
#define UV_FG_WHITE   0xFFF0F4F8u
#define UV_FG_OK      0xFF7CE07Au
#define UV_FG_FAIL    0xFF6060F0u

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
    setenv("RECOMP_FS", UV_DATA_ROOT "/game", 0);
    setenv("RECOMP_SAVEDATA", UV_DATA_ROOT "/saves", 0);
}

static void uv_log_platform_smoke(char *summary_out, size_t summary_n) {
    char tname[40];
    memset(tname, 0, sizeof(tname));
    plat_thread_name(tname, sizeof(tname));

    uint8_t rnd[8];
    memset(rnd, 0, sizeof(rnd));
    plat_random(rnd, sizeof(rnd));

    const int cpus = plat_cpu_count();
    const size_t page = plat_page_size();
    const uint64_t now_us = plat_now_us();
    const double cpu_s = plat_cpu_seconds();

    ps4_boot_tracef("d1: plat cpus=%d page=%zu now_us=%llu cpu_s=%.6f thread='%s'",
                    cpus, page, (unsigned long long)now_us, cpu_s,
                    tname[0] ? tname : "(unnamed)");
    ps4_boot_tracef("d1: plat_random=%02x%02x%02x%02x%02x%02x%02x%02x",
                    rnd[0], rnd[1], rnd[2], rnd[3], rnd[4], rnd[5], rnd[6], rnd[7]);

    if (summary_out && summary_n) {
        snprintf(summary_out, summary_n, "CPUS: %d   PAGE: %zu   TIME: %llu US",
                 cpus, page, (unsigned long long)now_us);
    }
}

int main(void) {
    ps4_boot_trace("d1: main entered");
    plat_set_crash_handler(NULL);
    uv_init_data_dirs();

    char plat_line[128];
    uv_log_platform_smoke(plat_line, sizeof(plat_line));

#ifdef UV_ENABLE_E5_VK_PROBE
    extern int uv_vk_probe_run(void);
    const int vk_ok = uv_vk_probe_run() == 0;
    ps4_boot_tracef("d1: e5 vulkan probe %s", vk_ok ? "OK" : "FAILED");
#else
    const int vk_ok = 1;
#endif

    int video_ok = 0;
    if (uv_videoout_open() == 0) {
        uv_videoout_clear(UV_BG_ABGR);
        uv_videoout_draw_text(96u, 96u, 5u, UV_FG_GOLD, "UNCHARTED: GOLDEN ABYSS PS4");
        uv_videoout_draw_text(96u, 168u, 3u, UV_FG_WHITE, "D1/D4 BRING-UP STATUS");
        uv_videoout_draw_text(96u, 224u, 3u, UV_FG_WHITE, plat_line);
        uv_videoout_draw_text(96u, 272u, 3u, UV_FG_WHITE, "LOG: /DATA/UNCHARTED-PS4/BOOT-TRACE.LOG");
#ifdef UV_ENABLE_E5_VK_PROBE
        uv_videoout_draw_text(96u, 328u, 3u, vk_ok ? UV_FG_OK : UV_FG_FAIL,
                              vk_ok ? "E5 VULKAN RADV PROBE: OK" : "E5 VULKAN RADV PROBE: FAILED");
#else
        uv_videoout_draw_text(96u, 328u, 3u, UV_FG_OK, "VIDEOOUT DOUBLE BUFFER: OK");
#endif
        video_ok = uv_videoout_flip() == 0;
    }
    ps4_boot_tracef("d1: videoout clear/text %s", video_ok ? "OK" : "FAILED");

    /* Keep the status screen visible for 5 seconds on hardware before exiting cleanly. */
    plat_sleep_ns(5000000000ull);
    ps4_boot_trace("d1: exiting cleanly");
    ps4_kit_exit((video_ok && vk_ok) ? 0 : 1);
}
