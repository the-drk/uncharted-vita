/*
 * M1 / Package 00.02: asset-free full-runtime PS4 boot test.
 *
 * Links the entire imported abyssport runtime (uv_runtime), all PS4 subsystems
 * (platform, VideoOut, AudioOut, Pad/Motion, E5 Vulkan/SDL_GPU shim), and
 * ps4-kit's RADV/Mesa without requiring generated game code or copyrighted assets.
 */
#include <errno.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "../../src/platform/platform.h"
#include "../audio/uv_audio_ps4.h"
#include "../gpu/uv_vk_shim.h"
#include "../input/uv_pad_ps4.h"
#include "../input/uv_vita_motion.h"
#include "ps4_kit.h"
#include "ps4_kit_diag.h"
#include "uv_videoout.h"

PS4_DIAG_DATA_DIR("/data/uncharted-ps4");

extern uint8_t *recomp_mem;

#define UV_DATA_ROOT "/data/uncharted-ps4"
#define UV_BG_ABGR   0xFF2B3A4Au
#define UV_FG_GOLD   0xFF4AC2F0u
#define UV_FG_WHITE  0xFFF0F4F8u
#define UV_FG_OK     0xFF7CE07Au
#define UV_FG_FAIL   0xFF6060F0u

void ps4_kit_configure_heap(ps4_kit_heap_options *o) {
    o->log_tag = "uncharted-m1";
}

static void uv_mkdir_p(const char *path) {
    (void)(mkdir(path, 0777) == 0 || errno == EEXIST);
}

int main(void) {
    ps4_boot_trace("m1: full-runtime boot entered");
    plat_set_crash_handler(NULL);

    uv_mkdir_p(UV_DATA_ROOT);
    uv_mkdir_p(UV_DATA_ROOT "/game");
    uv_mkdir_p(UV_DATA_ROOT "/saves");
    uv_mkdir_p(UV_DATA_ROOT "/cache");
    uv_mkdir_p(UV_DATA_ROOT "/logs");
    setenv("RECOMP_FS", UV_DATA_ROOT "/game", 0);
    setenv("RECOMP_SAVEDATA", UV_DATA_ROOT "/saves", 0);

    /* Verify 4 GiB guest arena reservation through platform_ps4.c. */
    recomp_mem = (uint8_t *)plat_reserve(1ull << 32);
    const int mem_ok = recomp_mem != NULL;
    uv_videoout_set_guest_mem(recomp_mem);
    ps4_boot_tracef("m1: 4 GiB guest reservation %s (%p)",
                    mem_ok ? "OK" : "FAILED", (void *)recomp_mem);

    /* Smoke-test DS4 pad + motion bridge (non-fatal if no pad is paired). */
    UvPadState pad;
    const int pad_ok = uv_pad_ps4_poll(&pad);
    if (pad_ok) uv_vita_motion_update(&pad, plat_now_us() * 1000ull);
    ps4_boot_tracef("m1: pad connected=%d", pad_ok);

    /* Smoke-test E5 Vulkan/RADV shim device lifecycle. */
    UvVkDevice *dev = uv_vk_create_device(SDL_GPU_SHADERFORMAT_SPIRV, false);
    const int vk_ok = dev != NULL;
    char gpu_line[128];
    snprintf(gpu_line, sizeof(gpu_line), "GPU: %s",
             vk_ok ? uv_vk_device_name(dev) : "UNAVAILABLE");
    ps4_boot_tracef("m1: e5 shim %s (%s)", vk_ok ? "OK" : "FAILED", gpu_line);
    if (dev) uv_vk_destroy_device(dev);

    int vo_ok = 0;
    if (uv_videoout_open() == 0) {
        uv_videoout_clear(UV_BG_ABGR);
        uv_videoout_draw_text(96u, 96u, 5u, UV_FG_GOLD, "UNCHARTED: GOLDEN ABYSS PS4");
        uv_videoout_draw_text(96u, 168u, 3u, UV_FG_WHITE, "M1 FULL-RUNTIME LINK CHECK");
        uv_videoout_draw_text(96u, 224u, 3u, mem_ok ? UV_FG_OK : UV_FG_FAIL,
                              mem_ok ? "4 GIB GUEST ARENA: OK" : "4 GIB GUEST ARENA: FAILED");
        uv_videoout_draw_text(96u, 272u, 3u, vk_ok ? UV_FG_OK : UV_FG_FAIL, gpu_line);
        uv_videoout_draw_text(96u, 320u, 3u, UV_FG_WHITE, "LOG: /DATA/UNCHARTED-PS4/BOOT-TRACE.LOG");
        vo_ok = uv_videoout_flip() == 0;
    }

    plat_sleep_ns(5000000000ull);
    uv_pad_ps4_close();
    uv_audio_ps4_close();
    ps4_boot_trace("m1: exiting cleanly");
    ps4_kit_exit((mem_ok && vk_ok && vo_ok) ? 0 : 1);
}
