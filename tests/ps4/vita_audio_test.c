/*
 * Host unit test for ps4/audio/uv_vita_audio.{h,c}.
 */
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../../ps4/audio/uv_vita_audio.h"

/* Stub PS4 sink for host linking. */
int uv_audio_ps4_open(void) { return -1; }
int uv_audio_ps4_push(const float *samples, size_t count) {
    (void)samples; (void)count; return 0;
}

typedef struct Capture {
    size_t blocks;
    float  first_l;
    float  first_r;
} Capture;

static void on_block(const float *b, void *user) {
    Capture *cap = (Capture *)user;
    if (cap->blocks == 0) {
        cap->first_l = b[0];
        cap->first_r = b[1];
    }
    ++cap->blocks;
}

int main(void) {
    /* 1. 48 kHz stereo exact path: 512 input frames -> 2 output blocks of 256 frames. */
    UvAudioConv conv;
    uv_audio_conv_init(&conv, 48000u, 2u);
    int16_t stereo[512 * 2];
    for (int i = 0; i < 512; ++i) {
        stereo[i * 2] = 16384;      /* +0.5 */
        stereo[i * 2 + 1] = -16384; /* -0.5 */
    }
    Capture c1 = {0, 0.0f, 0.0f};
    size_t n1 = uv_audio_conv_push_s16(&conv, stereo, 512u, on_block, &c1);
    assert(n1 == 2u && c1.blocks == 2u);
    assert(fabsf(c1.first_l - 0.5f) < 1e-4f);
    assert(fabsf(c1.first_r + 0.5f) < 1e-4f);

    /* 2. 24 kHz mono resampled to 48 kHz stereo: 256 mono frames -> ~512 out frames (2 blocks). */
    uv_audio_conv_init(&conv, 24000u, 1u);
    int16_t mono[256];
    for (int i = 0; i < 256; ++i) mono[i] = 8192; /* +0.25 */
    Capture c2 = {0, 0.0f, 0.0f};
    size_t n2 = uv_audio_conv_push_s16(&conv, mono, 256u, on_block, &c2);
    assert(n2 == 2u && c2.blocks == 2u);
    assert(fabsf(c2.first_l - 0.25f) < 1e-4f);
    assert(fabsf(c2.first_r - 0.25f) < 1e-4f);

    printf("ok: uv_vita_audio (48kHz stereo fast path, 24kHz mono->48kHz stereo resample)\n");
    return 0;
}
