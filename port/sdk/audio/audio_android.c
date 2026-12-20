#include "audio_host.h"
#include "port_audio.h"

#include <aaudio/AAudio.h>
#include <android/log.h>
#include <linux/futex.h>
#include <pthread.h>
#include <stdint.h>
#include <string.h>
#include <sys/syscall.h>
#include <sys/system_properties.h>
#include <time.h>
#include <unistd.h>

enum {
    k_ring_frames = 8192u,
    k_ring_mask = k_ring_frames - 1u,
    k_max_channels = 8u
};

// The drain thread owns stream open/start/close. Odd generations are audible.
// A callback from an earlier foreground interval stops even after a rapid resume.
static unsigned g_generation;
static unsigned g_stream_generation;
static AAudioStream *g_stream;
static pthread_mutex_t g_playback_lock = PTHREAD_MUTEX_INITIALIZER;
static AAudioStream *g_playing;
static unsigned g_channels;
static float g_ring[k_ring_frames * k_max_channels];
static uint64_t g_read_pos;
static uint64_t g_write_pos;
static uint32_t g_target_frames;
static int g_started;
static int g_closing;
static uint64_t g_underflows;
static unsigned g_report_frames;
static int g_report_enabled;
static uint32_t g_space_seq;
static uint32_t g_space_waiters;

static void aaudio_wake_writer(void)
{
    __atomic_fetch_add(&g_space_seq, 1u, __ATOMIC_RELEASE);
    if (__atomic_load_n(&g_space_waiters, __ATOMIC_ACQUIRE) != 0u)
        syscall(SYS_futex, &g_space_seq, FUTEX_WAKE_PRIVATE, 1, NULL, NULL, 0);
}

void port_android_audio_set_active(int active)
{
    unsigned generation = __atomic_load_n(&g_generation, __ATOMIC_RELAXED);
    if ((generation & 1u) == (unsigned)active) return;
    __atomic_store_n(&g_generation, generation + 1u, __ATOMIC_RELEASE);
    aaudio_wake_writer();
    pthread_mutex_lock(&g_playback_lock);
    if (!active && g_playing) {
        aaudio_result_t result = AAudioStream_requestPause(g_playing);
        __android_log_print(ANDROID_LOG_INFO, "Halo3ODST", "AAudio: requestPause %s, xruns=%d",
                            AAudio_convertResultToText(result), AAudioStream_getXRunCount(g_playing));
    }
    pthread_mutex_unlock(&g_playback_lock);
    __android_log_print(ANDROID_LOG_INFO, "Halo3ODST", "AAudio: %s", active ? "foreground" : "suspended");
}

static int aaudio_open_stream(unsigned channels, unsigned generation);
static void aaudio_close(void);

static int aaudio_start(void)
{
    pthread_mutex_lock(&g_playback_lock);
    aaudio_result_t result = AAUDIO_OK;
    if (g_stream_generation == __atomic_load_n(&g_generation, __ATOMIC_ACQUIRE)) {
        result = AAudioStream_requestStart(g_stream);
        if (result == AAUDIO_OK) {
            g_playing = g_stream;
            g_started = 1;
        }
        __android_log_print(ANDROID_LOG_INFO, "Halo3ODST", "AAudio: requestStart %s",
                            AAudio_convertResultToText(result));
    }
    pthread_mutex_unlock(&g_playback_lock);
    return result == AAUDIO_OK;
}

static aaudio_data_callback_result_t aaudio_data_callback(AAudioStream *stream, void *user_data,
                                                          void *audio_data, int32_t num_frames)
{
    (void)stream;
    if (num_frames <= 0)
        return AAUDIO_CALLBACK_RESULT_CONTINUE;

    const unsigned ch = g_channels;
    float *out = (float *)audio_data;
    if ((unsigned)(uintptr_t)user_data != __atomic_load_n(&g_generation, __ATOMIC_ACQUIRE)) {
        memset(out, 0, (size_t)num_frames * ch * sizeof(float));
        return AAUDIO_CALLBACK_RESULT_STOP;
    }
    const uint64_t w = __atomic_load_n(&g_write_pos, __ATOMIC_ACQUIRE);
    const uint64_t r = __atomic_load_n(&g_read_pos, __ATOMIC_RELAXED);
    const uint64_t avail = w >= r ? (w - r) : 0;
    const uint64_t take = avail < (uint64_t)num_frames ? avail : (uint64_t)num_frames;

    if (take > 0) {
        const uint32_t idx = (uint32_t)(r & k_ring_mask);
        const uint32_t first = (uint32_t)(take < (uint64_t)(k_ring_frames - idx) ? take : (k_ring_frames - idx));
        memcpy(out, g_ring + (size_t)idx * ch, (size_t)first * ch * sizeof(float));
        if (take > first) {
            const uint32_t second = (uint32_t)(take - first);
            memcpy(out + (size_t)first * ch, g_ring, (size_t)second * ch * sizeof(float));
        }
        __atomic_store_n(&g_read_pos, r + take, __ATOMIC_RELEASE);
        aaudio_wake_writer();
    }

    if (take < (uint64_t)num_frames) {
        const uint32_t rem = (uint32_t)((uint64_t)num_frames - take);
        memset(out + (size_t)take * ch, 0, (size_t)rem * ch * sizeof(float));
        if (!__atomic_load_n(&g_closing, __ATOMIC_RELAXED))
            __atomic_fetch_add(&g_underflows, 1, __ATOMIC_RELAXED);
    }
    return AAUDIO_CALLBACK_RESULT_CONTINUE;
}

static int aaudio_write(const float *frames, unsigned count)
{
    const unsigned ch = g_channels;
    while (count != 0) {
        const unsigned generation = __atomic_load_n(&g_generation, __ATOMIC_ACQUIRE);
        if (!(generation & 1u)) return 1;
        if (generation != g_stream_generation) {
            aaudio_close();
            if (!aaudio_open_stream(ch, generation)) return 0;
        }
        const uint32_t limit = g_target_frames;
        if (__atomic_load_n(&g_closing, __ATOMIC_ACQUIRE))
            return 0;
        const uint64_t r = __atomic_load_n(&g_read_pos, __ATOMIC_ACQUIRE);
        const uint64_t w = __atomic_load_n(&g_write_pos, __ATOMIC_RELAXED);
        const uint64_t queued = w >= r ? (w - r) : 0;
        if (queued >= limit) {
            const aaudio_stream_state_t st = AAudioStream_getState(g_stream);
            if (st == AAUDIO_STREAM_STATE_DISCONNECTED || st == AAUDIO_STREAM_STATE_CLOSED)
                return 0;
            // Block on futex signaled by aaudio_data_callback instead of 1 kHz usleep(1000) polling.
            const uint32_t seq = __atomic_load_n(&g_space_seq, __ATOMIC_ACQUIRE);
            __atomic_fetch_add(&g_space_waiters, 1u, __ATOMIC_ACQ_REL);
            const uint64_t r2 = __atomic_load_n(&g_read_pos, __ATOMIC_ACQUIRE);
            if ((w >= r2 ? (w - r2) : 0) >= limit && !__atomic_load_n(&g_closing, __ATOMIC_ACQUIRE)) {
                struct timespec ts = { 0, 10000000L }; // 10 ms safety timeout for disconnect checks
                syscall(SYS_futex, &g_space_seq, FUTEX_WAIT_PRIVATE, seq, &ts, NULL, 0);
            }
            __atomic_fetch_sub(&g_space_waiters, 1u, __ATOMIC_RELEASE);
            continue;
        }
        const uint64_t space = (uint64_t)limit - queued;
        const uint32_t push = (uint32_t)(space < (uint64_t)count ? space : (uint64_t)count);
        const uint32_t idx = (uint32_t)(w & k_ring_mask);
        const uint32_t first = push < (k_ring_frames - idx) ? push : (k_ring_frames - idx);
        memcpy(g_ring + (size_t)idx * ch, frames, (size_t)first * ch * sizeof(float));
        if (push > first) {
            const uint32_t second = push - first;
            memcpy(g_ring, frames + (size_t)first * ch, (size_t)second * ch * sizeof(float));
        }
        __atomic_store_n(&g_write_pos, w + push, __ATOMIC_RELEASE);
        frames += (size_t)push * ch;
        count -= push;
        g_report_frames += push;

        if (!g_started && (queued + push) >= limit && !aaudio_start()) return 0;
    }
    if (g_report_enabled && g_report_frames >= 5 * PORT_AUDIO_RATE) {
        __android_log_print(ANDROID_LOG_INFO, "Halo3ODST", "AAudio: xruns=%d, underflows=%llu, frames written=%llu",
                            AAudioStream_getXRunCount(g_stream),
                            (unsigned long long)__atomic_load_n(&g_underflows, __ATOMIC_RELAXED),
                            (unsigned long long)__atomic_load_n(&g_write_pos, __ATOMIC_RELAXED));
        g_report_frames = 0;
    }
    return 1;
}

static void aaudio_close(void)
{
    __atomic_store_n(&g_closing, 1, __ATOMIC_RELEASE);
    aaudio_wake_writer();
    pthread_mutex_lock(&g_playback_lock);
    g_playing = NULL;
    pthread_mutex_unlock(&g_playback_lock);
    if (g_stream) {
        AAudioStream_requestStop(g_stream);
        AAudioStream_close(g_stream);
        g_stream = 0;
    }
}

static int aaudio_open_stream(unsigned channels, unsigned generation)
{
    g_stream_generation = generation;
    g_channels = channels;
    g_read_pos = 0;
    g_write_pos = 0;
    g_started = 0;
    g_closing = 0;
    g_underflows = 0;
    g_report_frames = 0;

    AAudioStreamBuilder *builder = 0;
    if (AAudio_createStreamBuilder(&builder) != AAUDIO_OK)
        return 0;
    AAudioStreamBuilder_setDirection(builder, AAUDIO_DIRECTION_OUTPUT);
    AAudioStreamBuilder_setUsage(builder, AAUDIO_USAGE_GAME);
    AAudioStreamBuilder_setPerformanceMode(builder, AAUDIO_PERFORMANCE_MODE_LOW_LATENCY);
    AAudioStreamBuilder_setSharingMode(builder, AAUDIO_SHARING_MODE_SHARED);
    AAudioStreamBuilder_setFormat(builder, AAUDIO_FORMAT_PCM_FLOAT);
    AAudioStreamBuilder_setSampleRate(builder, PORT_AUDIO_RATE);
    AAudioStreamBuilder_setChannelCount(builder, (int32_t)channels);
    AAudioStreamBuilder_setDataCallback(builder, aaudio_data_callback, (void *)(uintptr_t)generation);
    aaudio_result_t result = AAudioStreamBuilder_openStream(builder, &g_stream);
    AAudioStreamBuilder_delete(builder);
    if (result != AAUDIO_OK)
        return 0;

    if (AAudioStream_getFormat(g_stream) != AAUDIO_FORMAT_PCM_FLOAT ||
        AAudioStream_getSampleRate(g_stream) != PORT_AUDIO_RATE ||
        AAudioStream_getChannelCount(g_stream) != (int32_t)channels) {
        aaudio_close();
        return 0;
    }

    const int32_t burst = AAudioStream_getFramesPerBurst(g_stream);
    const int32_t capacity = AAudioStream_getBufferCapacityInFrames(g_stream);
    if (burst <= 0 || capacity <= 0) {
        aaudio_close();
        return 0;
    }

    // Keep the AAudio hardware FIFO tight (2 bursts) and hold ~24 ms in our lock-free ring.
    int32_t hw_target = burst * 2;
    if (hw_target > capacity)
        hw_target = capacity;
    int32_t hw_size = AAudioStream_setBufferSizeInFrames(g_stream, hw_target);
    if (hw_size <= 0)
        hw_size = AAudioStream_getBufferSizeInFrames(g_stream);

    uint32_t ring_target = (uint32_t)(PORT_AUDIO_RATE / 40); // 25 ms (1200 frames at 48 kHz)
    if (ring_target < (uint32_t)(burst * 3))
        ring_target = (uint32_t)(burst * 3);
    if (ring_target > k_ring_frames - 256u)
        ring_target = k_ring_frames - 256u;
    g_target_frames = ring_target;

    char property[PROP_VALUE_MAX];
    g_report_enabled = __system_property_get("debug.odst.audio", property) && !strcmp(property, "1");
    __android_log_print(ANDROID_LOG_INFO, "Halo3ODST",
                        "AAudio: callback mode=%d burst=%d capacity=%d hw_buffer=%d ring_target=%u frames",
                        AAudioStream_getPerformanceMode(g_stream), burst, capacity, hw_size, g_target_frames);
    return 1;
}

int port_audio_host_open(const char *forced, unsigned channels, port_audio_sink *sink)
{
    if ((forced && strcmp(forced, "aaudio") != 0) || channels == 0 || channels > k_max_channels)
        return 0;
    unsigned generation = __atomic_load_n(&g_generation, __ATOMIC_ACQUIRE);
    g_channels = channels;
    if ((generation & 1u) && !aaudio_open_stream(channels, generation)) return 0;
    *sink = (port_audio_sink){"aaudio", channels, port_audio_buffered, aaudio_write, aaudio_close};
    return 1;
}
