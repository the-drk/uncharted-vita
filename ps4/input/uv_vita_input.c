/*
 * G1/G2 bridge: maps DualShock 4 UvPadState to Vita SceCtrl / SceTouch format.
 */
#include "uv_vita_input.h"

#ifdef __PS4__
#include <orbis/Pad.h>
#define UV_ORB_L3       ORBIS_PAD_BUTTON_L3
#define UV_ORB_R3       ORBIS_PAD_BUTTON_R3
#define UV_ORB_OPTIONS  ORBIS_PAD_BUTTON_OPTIONS
#define UV_ORB_UP       ORBIS_PAD_BUTTON_UP
#define UV_ORB_RIGHT    ORBIS_PAD_BUTTON_RIGHT
#define UV_ORB_DOWN     ORBIS_PAD_BUTTON_DOWN
#define UV_ORB_LEFT     ORBIS_PAD_BUTTON_LEFT
#define UV_ORB_L2       ORBIS_PAD_BUTTON_L2
#define UV_ORB_R2       ORBIS_PAD_BUTTON_R2
#define UV_ORB_L1       ORBIS_PAD_BUTTON_L1
#define UV_ORB_R1       ORBIS_PAD_BUTTON_R1
#define UV_ORB_TRIANGLE ORBIS_PAD_BUTTON_TRIANGLE
#define UV_ORB_CIRCLE   ORBIS_PAD_BUTTON_CIRCLE
#define UV_ORB_CROSS    ORBIS_PAD_BUTTON_CROSS
#define UV_ORB_SQUARE   ORBIS_PAD_BUTTON_SQUARE
#define UV_ORB_TOUCH    ORBIS_PAD_BUTTON_TOUCH_PAD
#else
/* Host test fallback matching standard OrbisPadButton values. */
#define UV_ORB_L3       0x00000002u
#define UV_ORB_R3       0x00000004u
#define UV_ORB_OPTIONS  0x00000008u
#define UV_ORB_UP       0x00000010u
#define UV_ORB_RIGHT    0x00000020u
#define UV_ORB_DOWN     0x00000040u
#define UV_ORB_LEFT     0x00000080u
#define UV_ORB_L2       0x00000100u
#define UV_ORB_R2       0x00000200u
#define UV_ORB_L1       0x00000400u
#define UV_ORB_R1       0x00000800u
#define UV_ORB_TRIANGLE 0x00001000u
#define UV_ORB_CIRCLE   0x00002000u
#define UV_ORB_CROSS    0x00004000u
#define UV_ORB_SQUARE   0x00008000u
#define UV_ORB_TOUCH    0x00100000u
#endif

static UvPadState g_last_pad;

uint32_t uv_ds4_buttons_to_vita(uint32_t b, int pad2) {
    uint32_t v = 0;
    if (b & UV_ORB_OPTIONS)  v |= UV_VITA_START;
    if (b & UV_ORB_TOUCH)    v |= UV_VITA_SELECT;
    if (b & UV_ORB_UP)       v |= UV_VITA_UP;
    if (b & UV_ORB_RIGHT)    v |= UV_VITA_RIGHT;
    if (b & UV_ORB_DOWN)     v |= UV_VITA_DOWN;
    if (b & UV_ORB_LEFT)     v |= UV_VITA_LEFT;
    if (b & UV_ORB_TRIANGLE) v |= UV_VITA_TRIANGLE;
    if (b & UV_ORB_CIRCLE)   v |= UV_VITA_CIRCLE;
    if (b & UV_ORB_CROSS)    v |= UV_VITA_CROSS;
    if (b & UV_ORB_SQUARE)   v |= UV_VITA_SQUARE;

    if (pad2) {
        if (b & UV_ORB_L3) v |= UV_VITA_L3;
        if (b & UV_ORB_R3) v |= UV_VITA_R3;
        if (b & UV_ORB_L1) v |= UV_VITA_L1;
        if (b & UV_ORB_R1) v |= UV_VITA_R1;
        if (b & UV_ORB_L2) v |= UV_VITA_L;
        if (b & UV_ORB_R2) v |= UV_VITA_R;
    } else {
        if (b & (UV_ORB_L1 | UV_ORB_L2)) v |= UV_VITA_L;
        if (b & (UV_ORB_R1 | UV_ORB_R2)) v |= UV_VITA_R;
    }
    return v;
}

int uv_ds4_touch_to_vita(const UvPadState *pad, int port, int rear_modifier,
                         int *keys, int *xs, int *ys, int max) {
    if (!pad || !pad->connected || !keys || !xs || !ys || max <= 0) return 0;
    const int target_port = rear_modifier ? 1 : 0;
    if (port != target_port) return 0;

    int out = 0;
    for (int i = 0; i < 2 && out < max; ++i) {
        if (!pad->touch[i].active) continue;
        /* DS4 touchpad is 1920x942; clamp before scaling. */
        int x = (int)pad->touch[i].x;
        int y = (int)pad->touch[i].y;
        if (x < 0) x = 0;
        if (x > 1919) x = 1919;
        if (y < 0) y = 0;
        if (y > 941) y = 941;

        keys[out] = 2000 + (int)pad->touch[i].id;
        xs[out] = x;
        if (port == 0) {
            /* Front panel: 0..1087 */
            ys[out] = (y * 1087) / 941;
        } else {
            /* Rear panel active band: 108..888 */
            ys[out] = 108 + (y * 780) / 941;
        }
        ++out;
    }
    return out;
}

static void uv_fill_input(uint32_t *buttons, uint8_t sticks[4], int pad2) {
    if (uv_pad_ps4_poll(&g_last_pad)) {
        if (buttons) *buttons = uv_ds4_buttons_to_vita(g_last_pad.buttons, pad2);
        if (sticks) {
            sticks[0] = g_last_pad.lx;
            sticks[1] = g_last_pad.ly;
            sticks[2] = g_last_pad.rx;
            sticks[3] = g_last_pad.ry;
        }
    } else {
        if (buttons) *buttons = 0;
        if (sticks) sticks[0] = sticks[1] = sticks[2] = sticks[3] = 128u;
    }
}

void window_input(uint32_t *buttons, uint8_t sticks[4]) {
    uv_fill_input(buttons, sticks, 0);
}

void window_input_pad2(uint32_t *buttons, uint8_t sticks[4]) {
    uv_fill_input(buttons, sticks, 1);
}

int window_touch_contacts(int port, int *keys, int *xs, int *ys, int max) {
    const int rear_mod = (g_last_pad.connected && (g_last_pad.buttons & UV_ORB_L2)) ? 1 : 0;
    return uv_ds4_touch_to_vita(&g_last_pad, port, rear_mod, keys, xs, ys, max);
}

int window_gamepad_connected(void) {
    return g_last_pad.connected ? 1 : 0;
}
