/*
 * D3 / minimal PS4 frontend bridge for abyssport's runtime (src/).
 *
 * Supplies the lightweight window_*, overlay_*, game_text, and save-directory
 * hooks referenced by src/core/, src/gfx/display.c, and src/media/camera.c.
 * Input hooks (window_input, window_input_pad2, window_touch_contacts,
 * window_gamepad_connected) live in ps4/input/uv_vita_input.c.
 */
#include <stdint.h>
#include <stdio.h>

#include "../../src/ui/menunav.h"
#include "ps4_kit_diag.h"

/* D3 paths: src/core/apputil.c owns recomp_savedata_dir() and honors
 * RECOMP_SAVEDATA (/data/uncharted-ps4/saves) and RECOMP_FS (/data/uncharted-ps4/game). */

/* ---------------------------------------------------------------- window hooks */

int window_active(void) {
    return 1;
}

int window_mouse_delta(float *dx, float *dy) {
    if (dx) *dx = 0.0f;
    if (dy) *dy = 0.0f;
    return 0;
}

float window_mouse_sens(void) {
    return 1.0f;
}

int window_mouse_invert(void) {
    return 0;
}

int window_raw_look(void) {
    return 0;
}

/* ---------------------------------------------------------------- overlay hooks (D4 stubs) */

void overlay_toast_titled(const char *title, const char *body, double seconds) {
    (void)seconds;
    ps4_boot_tracef("toast: [%s] %s", title ? title : "", body ? body : "");
}

void overlay_toast(const char *msg, double seconds) {
    overlay_toast_titled(NULL, msg, seconds);
}

int overlay_game_paused(void) {
    return 0;
}

int overlay_dialog_active(void) {
    return 0;
}

int overlay_is_open(void) {
    return 0;
}

int overlay_layout_ask(void) {
    /* Default to PS TV layout (2) when a DualShock 4 is attached. */
    return 2;
}

/* ---------------------------------------------------------------- game_text */

const char *game_text(int id) {
    (void)id;
    return "";
}

/* ---------------------------------------------------------------- remaining hooks */

int overlay_draws_hud(void) {
    return 0;
}

void window_touch_prompt_tick(void) {
}

void window_tilt_tick(int kind) {
    (void)kind;
}

int window_last_touch_key(int port) {
    (void)port;
    return 0;
}

void window_touch_gesture_hint(void) {
}

void *window_gpu_device(void) {
    return NULL;
}

void *window_handle(void) {
    return NULL;
}

void window_present_gpu(void *tex, uint32_t w, uint32_t h, int raw) {
    (void)tex; (void)w; (void)h; (void)raw;
}

float window_aspect_widen(void) {
    return 1.0f; /* native 960:544 aspect */
}

void window_menu_items(const MenuItem *items, int n) {
    (void)items; (void)n;
}

unsigned window_glyph_generation(void) {
    return 0u;
}

int window_glyph_keys(void) {
    return 0; /* always use PlayStation/console button glyphs */
}

int window_glyph(const char *action, char *label, int n) {
    (void)action; (void)label; (void)n;
    return 0;
}

int keycap_draw(const char *label, int mouse, int w, int h, uint8_t *img) {
    (void)label; (void)mouse; (void)w; (void)h; (void)img;
    return 0; /* keep the game's original button glyphs */
}

void window_run(void *(*fn)(void *), void *arg) {
    if (fn) (void)fn(arg);
}

