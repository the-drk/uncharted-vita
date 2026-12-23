/*
 * G1/G2 bridge: maps DualShock 4 UvPadState (uv_pad_ps4.h) to Vita SceCtrl / SceTouch
 * format consumed by abyssport's src/gfx/display.c.
 */
#ifndef UV_PS4_VITA_INPUT_H
#define UV_PS4_VITA_INPUT_H

#include <stdint.h>
#include "uv_pad_ps4.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Vita SceCtrlButtons bitmasks (verified against src/gfx/display.c). */
#define UV_VITA_SELECT   0x0001u
#define UV_VITA_L3       0x0002u
#define UV_VITA_R3       0x0004u
#define UV_VITA_START    0x0008u
#define UV_VITA_UP       0x0010u
#define UV_VITA_RIGHT    0x0020u
#define UV_VITA_DOWN     0x0040u
#define UV_VITA_LEFT     0x0080u
#define UV_VITA_L        0x0100u /* Handheld L / PS TV L2 */
#define UV_VITA_R        0x0200u /* Handheld R / PS TV R2 */
#define UV_VITA_L1       0x0400u /* PS TV L1 */
#define UV_VITA_R1       0x0800u /* PS TV R1 */
#define UV_VITA_TRIANGLE 0x1000u
#define UV_VITA_CIRCLE   0x2000u
#define UV_VITA_CROSS    0x4000u
#define UV_VITA_SQUARE   0x8000u

/* Pure conversion helper (host-testable without OpenOrbis).
 * pad2 == 0 maps DS4 L1/R1 (or L2/R2) to handheld L/R.
 * pad2 != 0 maps DS4 L1/R1 and L2/R2 separately (PS TV layout). */
uint32_t uv_ds4_buttons_to_vita(uint32_t orbis_buttons, int pad2);

/* Converts DS4 touchpad contacts into Vita touch panel coordinates.
 * port 0 = front (0..1919 x 0..1087), port 1 = rear (0..1919 x 108..888).
 * When rear_modifier is nonzero, touchpad contacts are routed to port 1. */
int uv_ds4_touch_to_vita(const UvPadState *pad, int port, int rear_modifier,
                         int *keys, int *xs, int *ys, int max);

/* Runtime hooks expected by src/gfx/display.c. */
void window_input(uint32_t *buttons, uint8_t sticks[4]);
void window_input_pad2(uint32_t *buttons, uint8_t sticks[4]);
int  window_touch_contacts(int port, int *keys, int *xs, int *ys, int max);
int  window_gamepad_connected(void);

#ifdef __cplusplus
}
#endif
#endif
