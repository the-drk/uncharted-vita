/*
 * F1 bridge: implements audio_open() / audio_output() expected by src/gfx/display.c.
 * Converts Vita S16 mono/stereo PCM (any sample rate) into 48 kHz interleaved stereo
 * float blocks of UV_AUDIO_FRAMES (256) frames for uv_audio_ps4_push().
 */
#ifndef UV_PS4_VITA_AUDIO_H
#define UV_PS4_VITA_AUDIO_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Pure PCM converter/resampler (host-testable without OpenOrbis).
 * Reads in_frames of signed 16-bit PCM (channels == 1 or 2) at in_rate Hz,
 * linearly resamples to 48000 Hz stereo float, and invokes emit_cb once per
 * full 256-frame (512-float) block. Returns number of blocks emitted. */
typedef void (*UvAudioBlockFn)(const float *block_512, void *user);

typedef struct UvAudioConv {
    uint32_t in_rate;
    uint32_t channels;
    double   phase;       /* fractional input frame cursor */
    float    last_l;
    float    last_r;
    float    out_buf[512]; /* 256 stereo float frames */
    size_t   out_frames;
} UvAudioConv;

void uv_audio_conv_init(UvAudioConv *conv, uint32_t in_rate, uint32_t channels);
size_t uv_audio_conv_push_s16(UvAudioConv *conv, const int16_t *pcm, size_t in_frames,
                              UvAudioBlockFn emit_cb, void *user);

/* Runtime hooks expected by src/gfx/display.c. */
int  audio_open(uint32_t freq, uint32_t channels, uint32_t samples);
void audio_output(int dev, const void *buf, uint32_t bytes);

#ifdef __cplusplus
}
#endif
#endif
