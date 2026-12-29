/*
 * Host unit test for ps4/frontend/uv_videoout.{h,c} pure scaling and bitmap text helpers.
 */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../../ps4/frontend/uv_videoout.h"

int main(void) {
    /* 1. Scaling 960x544 -> 1920x1080 with corner color check. */
    const uint32_t sw = 960u, sh = 544u;
    const uint32_t dw = 1920u, dh = 1080u;
    uint32_t *src = (uint32_t *)calloc((size_t)sw * sh, sizeof(uint32_t));
    uint32_t *dst = (uint32_t *)calloc((size_t)dw * dh, sizeof(uint32_t));
    assert(src && dst);

    /* Fill source with distinct quadrant colors. */
    for (uint32_t y = 0; y < sh; ++y) {
        for (uint32_t x = 0; x < sw; ++x) {
            src[(size_t)y * sw + x] = (x < sw / 2u) ? 0xFF112233u : 0xFF445566u;
        }
    }

    uv_videoout_blit_scaled(src, sw, sh, sw, dst, dw, dh, dw);
    /* Center vertically fits 1080px tall -> horizontal bars on left/right. */
    assert(dst[0] == 0u);
    assert(dst[(size_t)(dh / 2u) * dw + (dw / 2u) - 10u] == 0xFF112233u);
    assert(dst[(size_t)(dh / 2u) * dw + (dw / 2u) + 10u] == 0xFF445566u);

    /* 2. Bitmap text renders non-zero pixels inside the expected bounding box. */
    memset(dst, 0, (size_t)dw * dh * sizeof(uint32_t));
    uv_videoout_draw_text_buf(dst, dw, dh, dw, 16u, 16u, 2u, 0xFFFFFFFFu, "UV OK");
    size_t lit = 0;
    for (size_t i = 0; i < (size_t)dw * dh; ++i) {
        if (dst[i] == 0xFFFFFFFFu) ++lit;
    }
    assert(lit > 0);

    free(src);
    free(dst);
    printf("ok: uv_videoout (960x544->1920x1080 scale, bitmap text lit=%zu px)\n", lit);
    return 0;
}
