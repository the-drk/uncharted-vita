/*
 * G1/G2/G3 foundation: PS4 DualShock 4 input helper (buttons, sticks, touchpad, motion).
 * Adapted from mw3-recomp's runtime/ps4/input_ps4.cpp (GPL-3.0-only; see docs/LEGAL.md).
 */
#include "uv_pad_ps4.h"

#include <string.h>

#include <orbis/Pad.h>
#include <orbis/UserService.h>

static int g_initialized;
static int g_handle = -1;

int uv_pad_ps4_open(void) {
    if (g_handle >= 0) return 0;
    if (!g_initialized) {
        (void)sceUserServiceInitialize(NULL);
        (void)scePadInit();
        g_initialized = 1;
    }
    int32_t user = ORBIS_USER_SERVICE_USER_ID_INVALID;
    if (sceUserServiceGetInitialUser(&user) < 0) return -1;
    g_handle = scePadOpen(user, ORBIS_PAD_PORT_TYPE_STANDARD, 0, NULL);
    return g_handle >= 0 ? 0 : -1;
}

int uv_pad_ps4_poll(UvPadState *out) {
    if (!out) return 0;
    memset(out, 0, sizeof(*out));
    out->lx = out->ly = out->rx = out->ry = 128u;
    if (g_handle < 0 && uv_pad_ps4_open() != 0) return 0;

    OrbisPadData data;
    memset(&data, 0, sizeof(data));
    if (scePadReadState(g_handle, &data) < 0) {
        (void)scePadClose(g_handle);
        g_handle = -1;
        return 0;
    }
    if (!data.connected) return 0;

    out->connected = 1;
    out->buttons = data.buttons;
    out->lx = data.leftStick.x;
    out->ly = data.leftStick.y;
    out->rx = data.rightStick.x;
    out->ry = data.rightStick.y;
    out->l2 = data.analogButtons.l2;
    out->r2 = data.analogButtons.r2;

    for (unsigned i = 0; i < 2u && i < (unsigned)data.touch.fingers; ++i) {
        out->touch[i].active = 1;
        out->touch[i].id = data.touch.touch[i].finger;
        out->touch[i].x = data.touch.touch[i].x;
        out->touch[i].y = data.touch.touch[i].y;
    }

    out->accel[0] = data.acell.x;
    out->accel[1] = data.acell.y;
    out->accel[2] = data.acell.z;
    out->gyro[0] = data.vel.x;
    out->gyro[1] = data.vel.y;
    out->gyro[2] = data.vel.z;
    return 1;
}

void uv_pad_ps4_close(void) {
    if (g_handle >= 0) {
        (void)scePadClose(g_handle);
        g_handle = -1;
    }
}
