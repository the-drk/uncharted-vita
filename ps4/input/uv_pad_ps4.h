/*
 * G1/G2/G3 foundation: PS4 DualShock 4 input helper (buttons, sticks, touchpad, motion).
 * Adapted from mw3-recomp's runtime/ps4/input_ps4.cpp (GPL-3.0-only; see docs/LEGAL.md).
 */
#ifndef UV_PS4_PAD_H
#define UV_PS4_PAD_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct UvPadTouch {
    int      active;
    uint16_t id;
    uint16_t x; /* DS4 touchpad: 0..1919 */
    uint16_t y; /* DS4 touchpad: 0..941  */
} UvPadTouch;

typedef struct UvPadState {
    int        connected;
    uint32_t   buttons;      /* raw ORBIS_PAD_BUTTON_* mask */
    uint8_t    lx, ly;       /* 0..255, 128 center */
    uint8_t    rx, ry;       /* 0..255, 128 center */
    uint8_t    l2, r2;       /* 0..255 analog triggers */
    UvPadTouch touch[2];     /* up to 2 simultaneous DS4 touchpad points */
    float      accel[3];     /* G3: linear acceleration */
    float      gyro[3];      /* G3: angular velocity */
} UvPadState;

/* Opens player 1's DualShock 4 (initializing UserService/Pad once).
 * Returns 0 on success, -1 if unavailable. */
int uv_pad_ps4_open(void);

/* Polls player 1's controller state. Returns 1 when connected, 0 otherwise. */
int uv_pad_ps4_poll(UvPadState *out);

void uv_pad_ps4_close(void);

#ifdef __cplusplus
}
#endif
#endif
