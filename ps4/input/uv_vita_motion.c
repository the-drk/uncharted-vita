/*
 * G3: DualShock 4 motion (accel/gyro) bridge into src/input/motion.c.
 */
#include "uv_vita_motion.h"

extern void motion_feed_accel(const float s[3], uint64_t t_ns);
extern void motion_feed_gyro(const float s[3], uint64_t t_ns);

void uv_ds4_accel_g_to_ms2(const float in_g[3], float out_ms2[3]) {
    if (!in_g || !out_ms2) return;
    out_ms2[0] = in_g[0] * UV_GRAVITY_MS2;
    out_ms2[1] = in_g[1] * UV_GRAVITY_MS2;
    out_ms2[2] = in_g[2] * UV_GRAVITY_MS2;
}

void uv_vita_motion_update(const UvPadState *pad, uint64_t timestamp_ns) {
    if (!pad || !pad->connected) return;
    float acc_ms2[3];
    uv_ds4_accel_g_to_ms2(pad->accel, acc_ms2);
    motion_feed_accel(acc_ms2, timestamp_ns);
    motion_feed_gyro(pad->gyro, timestamp_ns);
}
