/*
 * D4/E1: PS4 VideoOut double-buffered CPU presenter (slots 12-13, leaving 0-11
 * reserved for Vulkan swapchains per ps4_vk_wsi.h) plus 8x8 bitmap status text
 * and software-renderer scaling (960x544 Vita -> 1920x1080 PS4).
 */
#ifndef UV_PS4_VIDEOOUT_H
#define UV_PS4_VIDEOOUT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define UV_VO_WIDTH  1920u
#define UV_VO_HEIGHT 1080u

/* Pure scaling helper (host-testable without OpenOrbis).
 * Scales an ABGR8888 source buffer (src_w x src_h, stride src_pitch pixels)
 * into a dst_w x dst_h destination buffer (stride dst_pitch pixels),
 * letterboxing when aspect ratios differ. Uses a fast exact 2x path for
 * 960x544 -> 1920x1080 (centered at y = 0..1087 cropped to 1080, or full fit). */
void uv_videoout_blit_scaled(const uint32_t *src, uint32_t src_w, uint32_t src_h, uint32_t src_pitch,
                             uint32_t *dst, uint32_t dst_w, uint32_t dst_h, uint32_t dst_pitch);

/* Pure 8x8 ASCII bitmap text renderer (host-testable).
 * Draws text into an ABGR8888 pixel buffer at integer pixel scale. */
void uv_videoout_draw_text_buf(uint32_t *dst, uint32_t dst_w, uint32_t dst_h, uint32_t dst_pitch,
                               uint32_t x, uint32_t y, uint32_t scale, uint32_t color,
                               const char *text);

/* Opens VideoOut and maps two 2 MiB-aligned WC_GARLIC buffers on slots 12-13.
 * Safe to call repeatedly. Returns 0 on success, -1 on failure. */
int uv_videoout_open(void);

/* Clears the back buffer to an ABGR8888 color. */
void uv_videoout_clear(uint32_t abgr);

/* Draws scaled ASCII text onto the current back buffer. */
void uv_videoout_draw_text(uint32_t x, uint32_t y, uint32_t scale, uint32_t abgr, const char *text);

/* Presents the back buffer via vsync flip and swaps to the other buffer. */
int uv_videoout_flip(void);

/* Sets guest address-space base (recomp_mem) used by window_present(). */
void uv_videoout_set_guest_mem(uint8_t *mem);

/* Runtime hook expected by src/gfx/gfx_soft.c (A8B8G8R8 guest framebuffer). */
void window_present(uint32_t base, uint32_t w, uint32_t h, uint32_t pitch);

#ifdef __cplusplus
}
#endif
#endif
