/*
 * G3: DualShock 4 motion (accel/gyro) bridge into src/input/motion.c.
 *
 * DS4 OrbisPadData reports acceleration in g and angular velocity in rad/s.
 * abyssport's motion_feed_accel() expects specific force in m/s^2 (like SDL3),
 * and motion_feed_gyro() expects rad/s.
 */
#ifndef UV_PS4_VITA_MOTION_H
#define UV_PS4_VITA_MOTION_H

#include <stdint.h>
#include "uv_pad_ps4.h"

#ifdef __cplusplus
extern "C" {
#endif

#define UV_GRAVITY_MS2 9.80665f

/* Pure unit conversion helper (host-testable without motion.c). */
void uv_ds4_accel_g_to_ms2(const float in_g[3], float out_ms2[3]);

/* Feeds connected DS4 accelerometer and gyroscope samples into motion.c. */
void uv_vita_motion_update(const UvPadState *pad, uint64_t timestamp_ns);

#ifdef __cplusplus
}
#endif
#endif
