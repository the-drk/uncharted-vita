/*
 * Full PS4 game executable entry point (UV_BUILD_APP=ON).
 *
 * Configures ps4-kit diagnostics and heap, prepares /data/uncharted-ps4/, sets
 * RECOMP_FS/RECOMP_SAVEDATA/RECOMP_SETTINGS, reads the recompiled image entry
 * address from /data/uncharted-ps4/game/entry.txt (or argv), and hands control
 * to src/core/main.c (compiled with -Dmain=uv_runtime_main).
 */
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "../../src/platform/platform.h"
#include "../audio/uv_audio_ps4.h"
#include "../input/uv_pad_ps4.h"
#include "ps4_kit.h"
#include "ps4_kit_diag.h"
#include "uv_videoout.h"

PS4_DIAG_DATA_DIR("/data/uncharted-ps4");

extern int uv_runtime_main(int argc, char **argv);

#define UV_DATA_ROOT  "/data/uncharted-ps4"
#define UV_IMAGE_PATH UV_DATA_ROOT "/game/eboot.img"
#define UV_ENTRY_PATH UV_DATA_ROOT "/game/entry.txt"

#define UV_BG_ABGR    0xFF2B3A4Au
#define UV_FG_GOLD    0xFF4AC2F0u
#define UV_FG_WHITE   0xFFF0F4F8u
#define UV_FG_FAIL    0xFF6060F0u

void ps4_kit_configure_heap(ps4_kit_heap_options *o) {
    o->log_tag = "uncharted";
}

static void uv_mkdir_p(const char *path) {
    (void)(mkdir(path, 0777) == 0 || errno == EEXIST);
}

static void uv_show_missing_files_screen(const char *msg) {
    ps4_boot_tracef("app: %s", msg);
    if (uv_videoout_open() == 0) {
        uv_videoout_clear(UV_BG_ABGR);
        uv_videoout_draw_text(96u, 96u, 5u, UV_FG_GOLD, "UNCHARTED: GOLDEN ABYSS PS4");
        uv_videoout_draw_text(96u, 176u, 3u, UV_FG_FAIL, "GAME DATA NOT FOUND");
        uv_videoout_draw_text(96u, 232u, 3u, UV_FG_WHITE, msg);
        uv_videoout_draw_text(96u, 288u, 3u, UV_FG_WHITE, "EXPECTED: /DATA/UNCHARTED-PS4/GAME/EBOOT.IMG");
        uv_videoout_draw_text(96u, 336u, 3u, UV_FG_WHITE, "AND /DATA/UNCHARTED-PS4/GAME/ENTRY.TXT");
        (void)uv_videoout_flip();
    }
    plat_sleep_ns(5000000000ull);
}

static int uv_file_exists(const char *path) {
    struct stat st;
    return stat(path, &st) == 0;
}

static int uv_read_entry_hex(const char *path, char *out, size_t out_n) {
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    if (!fgets(out, (int)out_n, f)) {
        fclose(f);
        return -1;
    }
    fclose(f);
    size_t len = strlen(out);
    while (len > 0 && (out[len - 1] == '\n' || out[len - 1] == '\r' ||
                       out[len - 1] == ' ' || out[len - 1] == '\t')) {
        out[--len] = '\0';
    }
    return len > 0 ? 0 : -1;
}

int main(int argc, char **argv) {
    ps4_boot_trace("app: uncharted-vita starting");
    plat_set_crash_handler(NULL);

    uv_mkdir_p(UV_DATA_ROOT);
    uv_mkdir_p(UV_DATA_ROOT "/game");
    uv_mkdir_p(UV_DATA_ROOT "/saves");
    uv_mkdir_p(UV_DATA_ROOT "/cache");
    uv_mkdir_p(UV_DATA_ROOT "/logs");

    setenv("RECOMP_FS", UV_DATA_ROOT "/game", 0);
    setenv("RECOMP_SAVEDATA", UV_DATA_ROOT "/saves", 0);
    setenv("RECOMP_SETTINGS", UV_DATA_ROOT "/settings.ini", 0);

    int rc = 1;
    if (argc >= 3) {
        rc = uv_runtime_main(argc, argv);
    } else {
        char entry_hex[64];
        memset(entry_hex, 0, sizeof(entry_hex));
        if (!uv_file_exists(UV_IMAGE_PATH)) {
            uv_show_missing_files_screen("MISSING EBOOT.IMG IN /DATA/UNCHARTED-PS4/GAME/");
        } else if (uv_read_entry_hex(UV_ENTRY_PATH, entry_hex, sizeof(entry_hex)) != 0) {
            uv_show_missing_files_screen("MISSING ENTRY.TXT IN /DATA/UNCHARTED-PS4/GAME/");
        } else {
            char *rt_argv[4];
            rt_argv[0] = (char *)"uncharted_vita";
            rt_argv[1] = (char *)UV_IMAGE_PATH;
            rt_argv[2] = entry_hex;
            rt_argv[3] = NULL;
            ps4_boot_tracef("app: launching image=%s entry=%s", UV_IMAGE_PATH, entry_hex);
            rc = uv_runtime_main(3, rt_argv);
        }
    }

    uv_pad_ps4_close();
    uv_audio_ps4_close();
    ps4_boot_tracef("app: exiting rc=%d", rc);
    ps4_kit_exit(rc);
}
