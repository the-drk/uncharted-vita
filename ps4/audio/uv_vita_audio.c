/*
 * F1 bridge: converts Vita S16 mono/stereo PCM to 48 kHz stereo float blocks
 * for PS4 AudioOut (uv_audio_ps4.h).
 */
#include "uv_vita_audio.h"
#include "uv_audio_ps4.h"

#include <string.h>

#define UV_MAX_AUDIO_PORTS 8
#define UV_S16_SCALE       (1.0f / 32768.0f)

static UvAudioConv g_ports[UV_MAX_AUDIO_PORTS];
static uint8_t g_port_used[UV_MAX_AUDIO_PORTS];

void uv_audio_conv_init(UvAudioConv *conv, uint32_t in_rate, uint32_t channels) {
    if (!conv) return;
    memset(conv, 0, sizeof(*conv));
    conv->in_rate = in_rate ? in_rate : UV_AUDIO_RATE;
    conv->channels = (channels == 1u) ? 1u : 2u;
}

static void read_stereo(const int16_t *pcm, uint32_t channels, size_t idx, float *l, float *r) {
    if (channels == 1u) {
        const float v = (float)pcm[idx] * UV_S16_SCALE;
        *l = v;
        *r = v;
    } else {
        *l = (float)pcm[idx * 2u] * UV_S16_SCALE;
        *r = (float)pcm[idx * 2u + 1u] * UV_S16_SCALE;
    }
}

size_t uv_audio_conv_push_s16(UvAudioConv *conv, const int16_t *pcm, size_t in_frames,
                              UvAudioBlockFn emit_cb, void *user) {
    if (!conv || !pcm || in_frames == 0) return 0;
    const double step = (double)conv->in_rate / (double)UV_AUDIO_RATE;
    size_t emitted = 0;

    /* Fast path when already 48 kHz and phase is aligned. */
    if (conv->in_rate == UV_AUDIO_RATE && conv->phase == 0.0) {
        for (size_t i = 0; i < in_frames; ++i) {
            float l, r;
            read_stereo(pcm, conv->channels, i, &l, &r);
            conv->out_buf[conv->out_frames * 2u] = l;
            conv->out_buf[conv->out_frames * 2u + 1u] = r;
            if (++conv->out_frames == UV_AUDIO_FRAMES) {
                if (emit_cb) emit_cb(conv->out_buf, user);
                conv->out_frames = 0;
                ++emitted;
            }
        }
        read_stereo(pcm, conv->channels, in_frames - 1u, &conv->last_l, &conv->last_r);
        return emitted;
    }

    while (conv->phase < (double)in_frames) {
        const size_t i0 = (size_t)conv->phase;
        const float frac = (float)(conv->phase - (double)i0);
        float l0, r0, l1, r1;
        read_stereo(pcm, conv->channels, i0, &l0, &r0);
        if (i0 + 1u < in_frames) {
            read_stereo(pcm, conv->channels, i0 + 1u, &l1, &r1);
        } else {
            l1 = l0;
            r1 = r0;
        }
        conv->out_buf[conv->out_frames * 2u] = l0 + (l1 - l0) * frac;
        conv->out_buf[conv->out_frames * 2u + 1u] = r0 + (r1 - r0) * frac;
        if (++conv->out_frames == UV_AUDIO_FRAMES) {
            if (emit_cb) emit_cb(conv->out_buf, user);
            conv->out_frames = 0;
            ++emitted;
        }
        conv->phase += step;
    }
    conv->phase -= (double)in_frames;
    read_stereo(pcm, conv->channels, in_frames - 1u, &conv->last_l, &conv->last_r);
    return emitted;
}

static void emit_to_ps4(const float *block_512, void *user) {
    (void)user;
    (void)uv_audio_ps4_push(block_512, UV_AUDIO_SAMPLES);
}

int audio_open(uint32_t freq, uint32_t channels, uint32_t samples) {
    (void)samples;
    if (uv_audio_ps4_open() != 0) return 0;
    for (int i = 0; i < UV_MAX_AUDIO_PORTS; ++i) {
        if (!g_port_used[i]) {
            g_port_used[i] = 1u;
            uv_audio_conv_init(&g_ports[i], freq, channels);
            return i + 1; /* display.c treats 0 as disabled/no device */
        }
    }
    return 0;
}

void audio_output(int dev, const void *buf, uint32_t bytes) {
    const int idx = dev - 1;
    if (idx < 0 || idx >= UV_MAX_AUDIO_PORTS || !g_port_used[idx] || !buf || bytes == 0) return;
    const uint32_t frame_bytes = g_ports[idx].channels * (uint32_t)sizeof(int16_t);
    const size_t frames = bytes / frame_bytes;
    if (frames == 0) return;
    (void)uv_audio_conv_push_s16(&g_ports[idx], (const int16_t *)buf, frames, emit_to_ps4, NULL);
}
