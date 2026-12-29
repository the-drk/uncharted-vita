/*
 * D4/E1: PS4 VideoOut double-buffered CPU presenter (slots 12-13) with a compact
 * 5x7 ASCII bitmap font (rendered in 6x8 cells) and aspect-preserving scaler.
 *
 * VideoOut direct-memory constants (WC_GARLIC = 3, PROT_CPU_GPU_RW = 0x33,
 * FLIP_ARG_BASE = 0x4c000000) match HENkaku-PS4's console-tested launcher.
 */
#include "uv_videoout.h"

#include <stddef.h>
#include <string.h>

#ifdef __PS4__
#include <orbis/VideoOut.h>
#include "../sce_kernel.h"
#include "ps4_kit_diag.h"

#define UV_ALIGN_2M     (2u * 1024u * 1024u)
#define UV_BUF_BYTES    (((UV_VO_WIDTH * UV_VO_HEIGHT * 4u) + UV_ALIGN_2M - 1u) & ~(UV_ALIGN_2M - 1u))
#define UV_BUF_FIRST    12      /* ps4kit::kAppFirstBuffer: leaves 0-11 free for Vulkan swapchains */
#define UV_BUF_COUNT    2
#define UV_WC_GARLIC    3       /* write-combined direct memory, display-readable */
#define UV_PROT_CPUGPU  0x33    /* CPU + GPU read/write */
#define UV_FLIP_BASE    0x4c000000ll

static uint8_t *g_guest_mem;
static int g_vo_handle = -1;
static uint32_t *g_vo_bufs[UV_BUF_COUNT];
static int g_vo_back;
static int64_t g_vo_flips;
#else
static uint8_t *g_guest_mem;
#endif

/* Minimal uppercase + digit + punctuation 5x7 font (each byte is one 5-bit row, MSB at left). */
typedef struct UvGlyph {
    char ch;
    uint8_t rows[7];
} UvGlyph;

static const UvGlyph k_font[] = {
    {' ', {0x00,0x00,0x00,0x00,0x00,0x00,0x00}},
    {'-', {0x00,0x00,0x00,0x1F,0x00,0x00,0x00}},
    {'.', {0x00,0x00,0x00,0x00,0x00,0x0C,0x0C}},
    {':', {0x00,0x0C,0x0C,0x00,0x0C,0x0C,0x00}},
    {'/', {0x01,0x02,0x04,0x04,0x08,0x10,0x00}},
    {'_', {0x00,0x00,0x00,0x00,0x00,0x00,0x1F}},
    {'=', {0x00,0x00,0x1F,0x00,0x1F,0x00,0x00}},
    {'(', {0x02,0x04,0x08,0x08,0x08,0x04,0x02}},
    {')', {0x08,0x04,0x02,0x02,0x02,0x04,0x08}},
    {'0', {0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}},
    {'1', {0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}},
    {'2', {0x0E,0x11,0x01,0x02,0x04,0x08,0x1F}},
    {'3', {0x1F,0x02,0x04,0x02,0x01,0x11,0x0E}},
    {'4', {0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}},
    {'5', {0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}},
    {'6', {0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}},
    {'7', {0x1F,0x01,0x02,0x04,0x08,0x08,0x08}},
    {'8', {0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}},
    {'9', {0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}},
    {'A', {0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}},
    {'B', {0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}},
    {'C', {0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}},
    {'D', {0x1C,0x12,0x11,0x11,0x11,0x12,0x1C}},
    {'E', {0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}},
    {'F', {0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}},
    {'G', {0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}},
    {'H', {0x11,0x11,0x11,0x1F,0x11,0x11,0x11}},
    {'I', {0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}},
    {'J', {0x07,0x02,0x02,0x02,0x02,0x12,0x0C}},
    {'K', {0x11,0x12,0x14,0x18,0x14,0x12,0x11}},
    {'L', {0x10,0x10,0x10,0x10,0x10,0x10,0x1F}},
    {'M', {0x11,0x1B,0x15,0x15,0x11,0x11,0x11}},
    {'N', {0x11,0x19,0x15,0x13,0x11,0x11,0x11}},
    {'O', {0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}},
    {'P', {0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}},
    {'Q', {0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}},
    {'R', {0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}},
    {'S', {0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}},
    {'T', {0x1F,0x04,0x04,0x04,0x04,0x04,0x04}},
    {'U', {0x11,0x11,0x11,0x11,0x11,0x11,0x0E}},
    {'V', {0x11,0x11,0x11,0x11,0x11,0x0A,0x04}},
    {'W', {0x11,0x11,0x11,0x15,0x15,0x1B,0x11}},
    {'X', {0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}},
    {'Y', {0x11,0x11,0x0A,0x04,0x04,0x04,0x04}},
    {'Z', {0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}},
};

static const UvGlyph *find_glyph(char c) {
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    const size_t n = sizeof(k_font) / sizeof(k_font[0]);
    for (size_t i = 0; i < n; ++i) {
        if (k_font[i].ch == c) return &k_font[i];
    }
    return &k_font[0];
}

void uv_videoout_blit_scaled(const uint32_t *src, uint32_t src_w, uint32_t src_h, uint32_t src_pitch,
                             uint32_t *dst, uint32_t dst_w, uint32_t dst_h, uint32_t dst_pitch) {
    if (!src || !dst || src_w == 0 || src_h == 0 || dst_w == 0 || dst_h == 0) return;
    if (src_pitch < src_w) src_pitch = src_w;
    if (dst_pitch < dst_w) dst_pitch = dst_w;

    /* Compute aspect-preserving target box. */
    uint32_t out_w = dst_w;
    uint32_t out_h = (uint32_t)(((uint64_t)src_h * dst_w) / src_w);
    if (out_h > dst_h) {
        out_h = dst_h;
        out_w = (uint32_t)(((uint64_t)src_w * dst_h) / src_h);
    }
    const uint32_t off_x = (dst_w - out_w) / 2u;
    const uint32_t off_y = (dst_h - out_h) / 2u;

    /* Clear letterbox bars only when present. */
    if (off_x > 0 || off_y > 0) {
        for (uint32_t y = 0; y < dst_h; ++y) {
            memset(dst + (size_t)y * dst_pitch, 0, (size_t)dst_w * sizeof(uint32_t));
        }
    }

    for (uint32_t dy = 0; dy < out_h; ++dy) {
        const uint32_t sy = (uint32_t)(((uint64_t)dy * src_h) / out_h);
        const uint32_t *srow = src + (size_t)sy * src_pitch;
        uint32_t *drow = dst + (size_t)(off_y + dy) * dst_pitch + off_x;
        for (uint32_t dx = 0; dx < out_w; ++dx) {
            const uint32_t sx = (uint32_t)(((uint64_t)dx * src_w) / out_w);
            drow[dx] = srow[sx];
        }
    }
}

void uv_videoout_draw_text_buf(uint32_t *dst, uint32_t dst_w, uint32_t dst_h, uint32_t dst_pitch,
                               uint32_t x, uint32_t y, uint32_t scale, uint32_t color,
                               const char *text) {
    if (!dst || !text || scale == 0) return;
    if (dst_pitch < dst_w) dst_pitch = dst_w;

    uint32_t cx = x;
    uint32_t cy = y;
    for (const char *p = text; *p; ++p) {
        if (*p == '\n') {
            cx = x;
            cy += 9u * scale;
            continue;
        }
        const UvGlyph *g = find_glyph(*p);
        for (uint32_t ry = 0; ry < 7u; ++ry) {
            const uint8_t bits = g->rows[ry];
            if (!bits) continue;
            for (uint32_t rx = 0; rx < 5u; ++rx) {
                if (!(bits & (0x10u >> rx))) continue;
                for (uint32_t sy = 0; sy < scale; ++sy) {
                    const uint32_t py = cy + ry * scale + sy;
                    if (py >= dst_h) continue;
                    uint32_t *row = dst + (size_t)py * dst_pitch;
                    for (uint32_t sx = 0; sx < scale; ++sx) {
                        const uint32_t px = cx + rx * scale + sx;
                        if (px < dst_w) row[px] = color;
                    }
                }
            }
        }
        cx += 6u * scale;
    }
}

#ifdef __PS4__

int uv_videoout_open(void) {
    if (g_vo_handle >= 0) return 0;

    const int video = sceVideoOutOpen(0xFF, 0, 0, NULL);
    ps4_boot_tracef("vo: sceVideoOutOpen = 0x%x", (unsigned)video);
    if (video < 0) return -1;

    off_t phys = 0;
    const size_t total = (size_t)UV_BUF_COUNT * (size_t)UV_BUF_BYTES;
    const size_t direct_size = sceKernelGetDirectMemorySize();
    int32_t rc = sceKernelAllocateDirectMemory(0, (off_t)direct_size, total, UV_ALIGN_2M,
                                               UV_WC_GARLIC, &phys);
    ps4_boot_tracef("vo: alloc direct %zu bytes = 0x%x (phys=0x%llx)",
                    total, (unsigned)rc, (unsigned long long)phys);
    if (rc != 0) return -1;

    void *base = NULL;
    rc = sceKernelMapDirectMemory(&base, total, UV_PROT_CPUGPU, 0, phys, UV_ALIGN_2M);
    ps4_boot_tracef("vo: map direct = 0x%x (base=%p)", (unsigned)rc, base);
    if (rc != 0 || !base) {
        (void)sceKernelReleaseDirectMemory(phys, total);
        return -1;
    }

    uint8_t *b0 = (uint8_t *)base;
    uint8_t *b1 = b0 + UV_BUF_BYTES;
    void *addresses[UV_BUF_COUNT] = { b0, b1 };

    OrbisVideoOutBufferAttribute attr;
    memset(&attr, 0, sizeof(attr));
    sceVideoOutSetBufferAttribute(&attr,
                                  ORBIS_VIDEO_OUT_PIXEL_FORMAT_A8B8G8R8_SRGB,
                                  ORBIS_VIDEO_OUT_TILING_MODE_LINEAR,
                                  0, UV_VO_WIDTH, UV_VO_HEIGHT, UV_VO_WIDTH);

    const int set = sceVideoOutRegisterBuffers(video, UV_BUF_FIRST, addresses, UV_BUF_COUNT, &attr);
    ps4_boot_tracef("vo: sceVideoOutRegisterBuffers(%d..%d) = 0x%x",
                    UV_BUF_FIRST, UV_BUF_FIRST + UV_BUF_COUNT - 1, (unsigned)set);
    if (set < 0) {
        (void)sceKernelReleaseDirectMemory(phys, total);
        return -1;
    }

    g_vo_handle = video;
    g_vo_bufs[0] = (uint32_t *)b0;
    g_vo_bufs[1] = (uint32_t *)b1;
    g_vo_back = 0;
    g_vo_flips = 0;
    return 0;
}

void uv_videoout_clear(uint32_t abgr) {
    if (g_vo_handle < 0 || !g_vo_bufs[g_vo_back]) return;
    uint32_t *dst = g_vo_bufs[g_vo_back];
    const size_t count = (size_t)UV_VO_WIDTH * (size_t)UV_VO_HEIGHT;
    for (size_t i = 0; i < count; ++i) dst[i] = abgr;
}

void uv_videoout_draw_text(uint32_t x, uint32_t y, uint32_t scale, uint32_t abgr, const char *text) {
    if (g_vo_handle < 0 || !g_vo_bufs[g_vo_back]) return;
    uv_videoout_draw_text_buf(g_vo_bufs[g_vo_back], UV_VO_WIDTH, UV_VO_HEIGHT, UV_VO_WIDTH,
                              x, y, scale, abgr, text);
}

int uv_videoout_flip(void) {
    if (g_vo_handle < 0) return -1;
    const int slot = UV_BUF_FIRST + g_vo_back;
    const int flip = sceVideoOutSubmitFlip(g_vo_handle, slot,
                                           ORBIS_VIDEO_OUT_FLIP_VSYNC,
                                           UV_FLIP_BASE + ++g_vo_flips);
    g_vo_back = (g_vo_back + 1) % UV_BUF_COUNT;
    return flip < 0 ? -1 : 0;
}

void uv_videoout_set_guest_mem(uint8_t *mem) {
    g_guest_mem = mem;
}

void window_present(uint32_t base, uint32_t w, uint32_t h, uint32_t pitch) {
    if (!g_guest_mem || uv_videoout_open() != 0) return;
    const uint32_t *src = (const uint32_t *)(g_guest_mem + base);
    uv_videoout_blit_scaled(src, w, h, pitch,
                            g_vo_bufs[g_vo_back], UV_VO_WIDTH, UV_VO_HEIGHT, UV_VO_WIDTH);
    (void)uv_videoout_flip();
}

#else

int uv_videoout_open(void) { return -1; }
void uv_videoout_clear(uint32_t abgr) { (void)abgr; }
void uv_videoout_draw_text(uint32_t x, uint32_t y, uint32_t scale, uint32_t abgr, const char *text) {
    (void)x; (void)y; (void)scale; (void)abgr; (void)text;
}
int uv_videoout_flip(void) { return -1; }
void uv_videoout_set_guest_mem(uint8_t *mem) { g_guest_mem = mem; }
void window_present(uint32_t base, uint32_t w, uint32_t h, uint32_t pitch) {
    (void)base; (void)w; (void)h; (void)pitch;
}

#endif
