/*
 * F1 foundation: PS4 AudioOut 48 kHz stereo float ring-buffer sink.
 * Matches mw3-recomp's console-tested consumer-thread pattern (see UPSTREAMS.md).
 */
#ifndef UV_PS4_AUDIO_H
#define UV_PS4_AUDIO_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define UV_AUDIO_RATE     48000u
#define UV_AUDIO_CHANNELS 2u
#define UV_AUDIO_FRAMES   256u
#define UV_AUDIO_SAMPLES  (UV_AUDIO_FRAMES * UV_AUDIO_CHANNELS)

/* Opens AudioOut main port (48 kHz stereo float, 256-sample blocks) and starts
 * the blocking consumer thread. Returns 0 on success, -1 on failure. */
int uv_audio_ps4_open(void);

/* Enqueues one block of 256 interleaved stereo float frames (512 floats).
 * Drops the block (never blocks the caller) if the ring is full. */
int uv_audio_ps4_push(const float *samples, size_t count);

/* Stops the consumer thread and closes the AudioOut port. */
void uv_audio_ps4_close(void);

/* Diagnostics counters. */
uint64_t uv_audio_ps4_dropped(void);
uint64_t uv_audio_ps4_underruns(void);

#ifdef __cplusplus
}
#endif
#endif
