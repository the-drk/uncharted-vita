/*
 * Host unit test for ps4/input/uv_vita_motion.{h,c} (G3).
 */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../../ps4/input/uv_vita_motion.h"

static float g_acc[3], g_gyr[3];
static int g_acc_calls, g_gyr_calls;

void motion_feed_accel(const float s[3], uint64_t t_ns) {
    (void)t_ns;
    memcpy(g_acc, s, sizeof(g_acc));
    ++g_acc_calls;
}

void motion_feed_gyro(const float s[3], uint64_t t_ns) {
    (void)t_ns;
    memcpy(g_gyr, s, sizeof(g_gyr));
    ++g_gyr_calls;
}

int main(void) {
    UvPadState pad;
    memset(&pad, 0, sizeof(pad));

    /* Disconnected pad must not feed samples. */
    uv_vita_motion_update(&pad, 1000ull);
    assert(g_acc_calls == 0 && g_gyr_calls == 0);

    /* Connected pad converts accel from g to m/s^2 and forwards gyro in rad/s. */
    pad.connected = 1;
    pad.accel[0] = 0.0f;
    pad.accel[1] = 1.0f;
    pad.accel[2] = -0.5f;
    pad.gyro[0] = 0.25f;
    pad.gyro[1] = -0.5f;
    pad.gyro[2] = 1.0f;

    uv_vita_motion_update(&pad, 2000ull);
    assert(g_acc_calls == 1 && g_gyr_calls == 1);
    assert(fabsf(g_acc[0]) < 1e-4f);
    assert(fabsf(g_acc[1] - UV_GRAVITY_MS2) < 1e-4f);
    assert(fabsf(g_acc[2] + 0.5f * UV_GRAVITY_MS2) < 1e-4f);
    assert(fabsf(g_gyr[0] - 0.25f) < 1e-4f);
    assert(fabsf(g_gyr[1] + 0.5f) < 1e-4f);
    assert(fabsf(g_gyr[2] - 1.0f) < 1e-4f);

    printf("ok: uv_vita_motion (g->m/s^2 conversion and gyro forwarding)\n");
    return 0;
}
