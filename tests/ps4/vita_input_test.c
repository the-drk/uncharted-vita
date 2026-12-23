/*
 * Host unit test for ps4/input/uv_vita_input.{h,c} (G1/G2 pure mapping functions).
 */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../../ps4/input/uv_vita_input.h"

/* Provide a minimal host stub for uv_pad_ps4_poll so we don't link libScePad on host. */
int uv_pad_ps4_poll(UvPadState *out) {
    if (out) memset(out, 0, sizeof(*out));
    return 0;
}

int main(void) {
    /* Handheld layout: L1/L2 both map to Vita L; R1/R2 both map to Vita R. */
    assert(uv_ds4_buttons_to_vita(0x00004000u, 0) == UV_VITA_CROSS);
    assert(uv_ds4_buttons_to_vita(0x00000008u, 0) == UV_VITA_START);
    assert(uv_ds4_buttons_to_vita(0x00100000u, 0) == UV_VITA_SELECT);
    assert(uv_ds4_buttons_to_vita(0x00000400u, 0) == UV_VITA_L);
    assert(uv_ds4_buttons_to_vita(0x00000100u, 0) == UV_VITA_L);
    assert(uv_ds4_buttons_to_vita(0x00000800u, 0) == UV_VITA_R);
    assert(uv_ds4_buttons_to_vita(0x00000200u, 0) == UV_VITA_R);
    assert(uv_ds4_buttons_to_vita(0x00000002u, 0) == 0u); /* L3 unused in handheld mode */

    /* PS TV layout (pad2): L1/R1/L2/R2/L3/R3 are distinct. */
    assert(uv_ds4_buttons_to_vita(0x00000400u, 1) == UV_VITA_L1);
    assert(uv_ds4_buttons_to_vita(0x00000100u, 1) == UV_VITA_L);
    assert(uv_ds4_buttons_to_vita(0x00000800u, 1) == UV_VITA_R1);
    assert(uv_ds4_buttons_to_vita(0x00000200u, 1) == UV_VITA_R);
    assert(uv_ds4_buttons_to_vita(0x00000002u, 1) == UV_VITA_L3);
    assert(uv_ds4_buttons_to_vita(0x00000004u, 1) == UV_VITA_R3);

    /* Touch mapping: front (port 0) vs rear (port 1 with modifier). */
    UvPadState pad;
    memset(&pad, 0, sizeof(pad));
    pad.connected = 1;
    pad.touch[0].active = 1;
    pad.touch[0].id = 7;
    pad.touch[0].x = 960;
    pad.touch[0].y = 941;

    int keys[2], xs[2], ys[2];
    assert(uv_ds4_touch_to_vita(&pad, 0, 0, keys, xs, ys, 2) == 1);
    assert(keys[0] == 2007 && xs[0] == 960 && ys[0] == 1087);
    assert(uv_ds4_touch_to_vita(&pad, 1, 0, keys, xs, ys, 2) == 0);

    assert(uv_ds4_touch_to_vita(&pad, 1, 1, keys, xs, ys, 2) == 1);
    assert(keys[0] == 2007 && xs[0] == 960 && ys[0] == 888);
    assert(uv_ds4_touch_to_vita(&pad, 0, 1, keys, xs, ys, 2) == 0);

    printf("ok: uv_vita_input (handheld, PS TV, front/rear touch)\n");
    return 0;
}
