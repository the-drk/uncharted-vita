/*
 * F1 foundation: PS4 AudioOut 48 kHz stereo float ring-buffer sink.
 * Adapted from mw3-recomp's runtime/ps4/audio_ps4.cpp (GPL-3.0-only; see docs/LEGAL.md).
 */
#include "uv_audio_ps4.h"

#include <pthread.h>
#include <string.h>

#include <orbis/AudioOut.h>
#include <orbis/UserService.h>

#define UV_AUDIO_RING_BLOCKS 24u

static float g_ring[UV_AUDIO_RING_BLOCKS][UV_AUDIO_SAMPLES] __attribute__((aligned(16)));
static pthread_mutex_t g_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_t g_thread;
static unsigned g_read, g_write, g_held;
static uint64_t g_dropped, g_underruns;
static int g_handle = -1;
static volatile int g_running;

static void *uv_audio_thread(void *arg) {
    (void)arg;
    float block[UV_AUDIO_SAMPLES] __attribute__((aligned(16)));
    while (__atomic_load_n(&g_running, __ATOMIC_ACQUIRE)) {
        pthread_mutex_lock(&g_lock);
        if (g_held > 0) {
            memcpy(block, g_ring[g_read], sizeof(block));
            g_read = (g_read + 1u) % UV_AUDIO_RING_BLOCKS;
            --g_held;
        } else {
            memset(block, 0, sizeof(block));
            __atomic_add_fetch(&g_underruns, 1u, __ATOMIC_RELAXED);
        }
        pthread_mutex_unlock(&g_lock);

        if (sceAudioOutOutput(g_handle, block) < 0) {
            __atomic_store_n(&g_running, 0, __ATOMIC_RELEASE);
            break;
        }
    }
    return NULL;
}

int uv_audio_ps4_open(void) {
    if (g_handle >= 0) return 0;
    (void)sceAudioOutInit();

    int port = sceAudioOutOpen(ORBIS_USER_SERVICE_USER_ID_SYSTEM,
                               ORBIS_AUDIO_OUT_PORT_TYPE_MAIN, 0,
                               UV_AUDIO_FRAMES, UV_AUDIO_RATE,
                               ORBIS_AUDIO_OUT_PARAM_FORMAT_FLOAT_STEREO);
    if (port < 0) {
        int32_t user = ORBIS_USER_SERVICE_USER_ID_INVALID;
        (void)sceUserServiceInitialize(NULL);
        if (sceUserServiceGetInitialUser(&user) < 0) return -1;
        port = sceAudioOutOpen(user,
                               ORBIS_AUDIO_OUT_PORT_TYPE_MAIN, 0,
                               UV_AUDIO_FRAMES, UV_AUDIO_RATE,
                               ORBIS_AUDIO_OUT_PARAM_FORMAT_FLOAT_STEREO);
        if (port < 0) return -1;
    }

    pthread_mutex_lock(&g_lock);
    g_handle = port;
    g_read = g_write = g_held = 0;
    g_dropped = g_underruns = 0;
    __atomic_store_n(&g_running, 1, __ATOMIC_RELEASE);
    pthread_mutex_unlock(&g_lock);

    if (pthread_create(&g_thread, NULL, uv_audio_thread, NULL) != 0) {
        __atomic_store_n(&g_running, 0, __ATOMIC_RELEASE);
        (void)sceAudioOutClose(g_handle);
        g_handle = -1;
        return -1;
    }
    return 0;
}

int uv_audio_ps4_push(const float *samples, size_t count) {
    if (!samples || count != UV_AUDIO_SAMPLES || g_handle < 0) return -1;
    pthread_mutex_lock(&g_lock);
    if (g_held >= UV_AUDIO_RING_BLOCKS) {
        __atomic_add_fetch(&g_dropped, 1u, __ATOMIC_RELAXED);
        pthread_mutex_unlock(&g_lock);
        return -1;
    }
    memcpy(g_ring[g_write], samples, UV_AUDIO_SAMPLES * sizeof(float));
    g_write = (g_write + 1u) % UV_AUDIO_RING_BLOCKS;
    ++g_held;
    pthread_mutex_unlock(&g_lock);
    return 0;
}

void uv_audio_ps4_close(void) {
    if (g_handle < 0) return;
    __atomic_store_n(&g_running, 0, __ATOMIC_RELEASE);
    (void)pthread_join(g_thread, NULL);
    pthread_mutex_lock(&g_lock);
    (void)sceAudioOutClose(g_handle);
    g_handle = -1;
    g_held = 0;
    pthread_mutex_unlock(&g_lock);
}

uint64_t uv_audio_ps4_dropped(void) {
    return __atomic_load_n(&g_dropped, __ATOMIC_RELAXED);
}

uint64_t uv_audio_ps4_underruns(void) {
    return __atomic_load_n(&g_underruns, __ATOMIC_RELAXED);
}
