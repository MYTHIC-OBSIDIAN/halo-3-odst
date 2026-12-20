// port/sdk/audio (both hosts): the output ring, the drain thread and the sinks every host has (null, WAV file); the
// device backends are audio_linux.c and audio_windows.c (interface: port_audio.h, host side: audio_host.h).
//
// The engine writes the mastering voice's 6-channel frames (FL FR FC LFE BL BR). The drain converts them for the
// sink: 6 channels as they are, or the 5.1 to stereo fold-down XAudio2 and X3DAudio use for a stereo endpoint
// (L = FL + 0.7071 FC + 0.7071 BL, R = FR + 0.7071 FC + 0.7071 BR; LFE is not folded in), then a safety peak limiter
// (instant attack, 150 ms release, ceiling -0.2 dBFS). The game's own master limiter, the Waves L360 on its master
// submix (waves_bypass.c), already holds each channel at -1 dBFS; this one only catches what the fold-down adds.
// NaNs and infinities never reach the device (they become silence).
#include "port_audio.h"
#include "audio_host.h"
#include "../kernel/storage_host.h"

#define RING_FRAMES PORT_AUDIO_RING_FRAMES
#define MASTER_CHANNELS 6
#define CHUNK_FRAMES 256
#define UNDERRUN_FADE_FRAMES 32u
#define REOPEN_MAX_ATTEMPTS 40u

static float g_ring[RING_FRAMES * MASTER_CHANNELS];
static unsigned g_ring_head; // frames written (monotonic; the engine thread only)
static unsigned g_ring_tail; // frames read (monotonic; the drain thread only)
static volatile int g_state; // 0 closed, 1 opening, 2 open
static volatile int g_stop;
static port_audio_sink g_sink;
static const char *g_sink_name = "closed";
static char g_forced_backend[512];
static unsigned g_requested_channels;
static int g_allow_reopen;
static unsigned g_underruns;
static float g_limiter_envelope = 0.0f;
static float g_last_out[MASTER_CHANNELS];
static float g_fade_start[MASTER_CHANNELS];
static float g_recover_from[MASTER_CHANNELS];
static unsigned g_fade_out_pos;
static unsigned g_fade_in_pos = UNDERRUN_FADE_FRAMES;
static int g_in_underrun;

int PORT_MS_ABI port_audio_disabled(void)
{
    char value[8];
    return port_audio_getenv("ODST_NO_AUDIO", value, sizeof(value)) && value[0] == '1';
}

unsigned PORT_MS_ABI port_audio_writable(void)
{
    unsigned head = __atomic_load_n(&g_ring_head, __ATOMIC_RELAXED);
    unsigned tail = __atomic_load_n(&g_ring_tail, __ATOMIC_ACQUIRE);
    return RING_FRAMES - (head - tail);
}

int PORT_MS_ABI port_audio_wait_writable(unsigned min_frames, unsigned timeout_ms)
{
    if (__atomic_load_n(&g_state, __ATOMIC_ACQUIRE) != 2)
        return 0;
    if (port_audio_writable() >= min_frames)
        return 1;
    unsigned seq = port_audio_host_wake_seq();
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    if (port_audio_writable() >= min_frames)
        return 1;
    port_audio_host_wake_wait(seq, timeout_ms);
    return port_audio_writable() >= min_frames;
}

void PORT_MS_ABI port_audio_wake_writer(void)
{
    if (__atomic_load_n(&g_state, __ATOMIC_ACQUIRE) == 2)
        port_audio_host_wake_signal();
}

// ---- the overlay: a sound of the port's own over the game's mix (bin/media/achievement.wav, the achievement toast's) ----
// Loaded once (port_audio_open), converted to 48 kHz stereo floats; port_audio_overlay_play asks for it from the start,
// and port_audio_write adds it to the front left and right channels of the frames it writes, so it plays in step with
// the game's audio.
#define OVERLAY_FRAMES_MAX (PORT_AUDIO_RATE * 8u)
#define OVERLAY_FILE_MAX (4u << 20)
static float g_overlay[OVERLAY_FRAMES_MAX * 2];
static unsigned char g_overlay_file[OVERLAY_FILE_MAX];
static unsigned g_overlay_frames;
static volatile int g_overlay_state; // 0 not loaded, 1 loaded, -1 none
static volatile int g_overlay_request;
static unsigned g_overlay_position = 0xffffffffu; // the engine thread's

static unsigned overlay_u16(const unsigned char *p) { return (unsigned)p[0] | (unsigned)p[1] << 8; }
static unsigned overlay_u32(const unsigned char *p) { return overlay_u16(p) | overlay_u16(p + 2) << 16; }

// A RIFF WAVE file: 8-, 16-, 24- or 32-bit PCM or 32-bit float, mono or stereo, any rate (linearly resampled).
static int overlay_parse(const unsigned char *file, unsigned size)
{
    if (size < 12 || overlay_u32(file) != 0x46464952u || overlay_u32(file + 8) != 0x45564157u) // "RIFF" "WAVE"
        return 0;
    unsigned format = 0, channels = 0, rate = 0, bits = 0, data = 0, data_size = 0;
    for (unsigned at = 12; at + 8 <= size;) {
        const unsigned id = overlay_u32(file + at), length = overlay_u32(file + at + 4);
        const unsigned body = at + 8;
        if (length > size - body)
            break;
        if (id == 0x20746d66u && length >= 16) { // "fmt "
            format = overlay_u16(file + body);
            channels = overlay_u16(file + body + 2);
            rate = overlay_u32(file + body + 4);
            bits = overlay_u16(file + body + 14);
            if (format == 0xfffeu && length >= 26) // WAVE_FORMAT_EXTENSIBLE: the subformat's tag
                format = overlay_u16(file + body + 24);
        } else if (id == 0x61746164u) { // "data"
            data = body;
            data_size = length;
        }
        at = body + length + (length & 1);
    }
    const unsigned bytes = bits / 8;
    if (data == 0 || (channels != 1 && channels != 2) || rate < 8000 || rate > 192000 ||
        !((format == 1 && bytes >= 1 && bytes <= 4) || (format == 3 && bytes == 4)))
        return 0;
    const unsigned source_frames = data_size / (bytes * channels);
    if (source_frames < 2)
        return 0;
    unsigned frames = (unsigned)((unsigned long long)source_frames * PORT_AUDIO_RATE / rate);
    if (frames > OVERLAY_FRAMES_MAX)
        frames = OVERLAY_FRAMES_MAX;
    for (unsigned i = 0; i < frames; i++) {
        const unsigned long long position = (unsigned long long)i * rate; // in source frames, scaled by PORT_AUDIO_RATE
        unsigned index = (unsigned)(position / PORT_AUDIO_RATE);
        const float fraction = (float)(position % PORT_AUDIO_RATE) / (float)PORT_AUDIO_RATE;
        if (index >= source_frames - 1)
            index = source_frames - 2;
        for (unsigned c = 0; c < 2; c++) {
            float v[2];
            for (unsigned k = 0; k < 2; k++) {
                const unsigned char *p = file + data + ((index + k) * channels + (c < channels ? c : 0)) * bytes;
                if (format == 3) {
                    union { unsigned u; float f; } bitsf;
                    bitsf.u = overlay_u32(p);
                    v[k] = bitsf.f;
                } else if (bytes == 1) {
                    v[k] = ((float)p[0] - 128.0f) / 128.0f;
                } else {
                    unsigned sample = 0;
                    for (unsigned b = 0; b < bytes; b++)
                        sample |= (unsigned)p[b] << (8 * b + 8 * (4 - bytes));
                    v[k] = (float)(int)sample / 2147483648.0f;
                }
            }
            g_overlay[i * 2 + c] = v[0] + (v[1] - v[0]) * fraction;
        }
    }
    g_overlay_frames = frames;
    return 1;
}

static void overlay_load(void)
{
    if (g_overlay_state != 0)
        return;
    g_overlay_state = -1;
    char path[1024];
    if (!port_host_executable_directory(path, sizeof(path) - 32))
        return;
    unsigned n = 0;
    while (path[n] != 0)
        n++;
#ifdef _WIN32
    const char tail[] = "\\media\\achievement.wav";
#else
    const char tail[] = "/media/achievement.wav";
#endif
    for (unsigned i = 0; i < sizeof(tail); i++)
        path[n + i] = tail[i];
    void *file = 0;
    unsigned long long size = 0;
    if (port_host_open_read(path, &file, &size) != 0)
        return;
    const int fits = size > 0 && size <= OVERLAY_FILE_MAX;
    const int read = fits && port_host_read_at(file, 0, g_overlay_file, (unsigned long)size) == 0;
    port_host_close(file, 0);
    if (read && overlay_parse(g_overlay_file, (unsigned)size)) {
        g_overlay_state = 1;
        port_audio_log("port: audio: achievement sound: media\\achievement.wav\n");
    } else if (fits) {
        port_audio_log("port: audio: media\\achievement.wav is not a WAV file this port plays; the game's sound stays\n");
    }
}

int PORT_MS_ABI port_audio_overlay_play(void)
{
    if (g_overlay_state != 1)
        return 0;
    __atomic_store_n(&g_overlay_request, 1, __ATOMIC_RELEASE);
    return 1;
}

unsigned PORT_MS_ABI port_audio_write(const float *frames, unsigned count)
{
    unsigned room = port_audio_writable();
    if (count > room)
        count = room;
    if (__atomic_exchange_n(&g_overlay_request, 0, __ATOMIC_ACQUIRE))
        g_overlay_position = 0;
    unsigned head = __atomic_load_n(&g_ring_head, __ATOMIC_RELAXED);
    for (unsigned i = 0; i < count; i++) {
        float *slot = &g_ring[((head + i) % RING_FRAMES) * MASTER_CHANNELS];
        for (unsigned c = 0; c < MASTER_CHANNELS; c++)
            slot[c] = frames[i * MASTER_CHANNELS + c];
        if (g_overlay_position < g_overlay_frames) {
            slot[0] += g_overlay[g_overlay_position * 2];
            slot[1] += g_overlay[g_overlay_position * 2 + 1];
            g_overlay_position++;
        }
    }
    __atomic_store_n(&g_ring_head, head + count, __ATOMIC_RELEASE);
    if (count > 0)
        port_audio_host_wake_signal();
    return count;
}

static unsigned ring_available(void)
{
    unsigned head = __atomic_load_n(&g_ring_head, __ATOMIC_ACQUIRE);
    unsigned tail = __atomic_load_n(&g_ring_tail, __ATOMIC_RELAXED);
    return head - tail;
}

static int finite(float x) { return x == x && x <= 3.0e38f && x >= -3.0e38f; }

// Up to `count` ring frames converted for the sink into `out` (sink channels, interleaved). With `pad`, missing
// frames fade smoothly to silence (and are counted as an underrun) so a device waiting for data gets `count` frames.
static unsigned ring_read(float *out, unsigned count, int pad)
{
    unsigned available = ring_available();
    unsigned take = available < count ? available : count;
    unsigned tail = __atomic_load_n(&g_ring_tail, __ATOMIC_RELAXED);
    const unsigned channels = g_sink.channels;
    // release coefficient for 150 ms at 48 kHz: exp(-1 / (0.15 * 48000))
    const float release = 0.999861f, ceiling = 0.977f;
    unsigned produced = pad ? count : take;
    for (unsigned i = 0; i < produced; i++) {
        if (i < take) {
            float m[MASTER_CHANNELS];
            const float *slot = &g_ring[((tail + i) % RING_FRAMES) * MASTER_CHANNELS];
            for (unsigned c = 0; c < MASTER_CHANNELS; c++)
                m[c] = finite(slot[c]) ? slot[c] : 0.0f;
            float o[MASTER_CHANNELS];
            if (channels == 2) {
                o[0] = m[0] + 0.70710678f * (m[2] + m[4]);
                o[1] = m[1] + 0.70710678f * (m[2] + m[5]);
            } else {
                for (unsigned c = 0; c < MASTER_CHANNELS; c++)
                    o[c] = m[c];
            }
            float peak = 0.0f;
            for (unsigned c = 0; c < channels; c++) {
                float a = o[c] < 0 ? -o[c] : o[c];
                if (a > peak)
                    peak = a;
            }
            g_limiter_envelope = peak > g_limiter_envelope ? peak : g_limiter_envelope * release;
            float gain = g_limiter_envelope > ceiling ? ceiling / g_limiter_envelope : 1.0f;
            if (g_in_underrun) {
                g_in_underrun = 0;
                g_fade_in_pos = 0;
                for (unsigned c = 0; c < channels; c++)
                    g_recover_from[c] = g_last_out[c];
            }
            float alpha = 1.0f;
            int fading_in = g_fade_in_pos < UNDERRUN_FADE_FRAMES;
            if (fading_in) {
                alpha = (float)(g_fade_in_pos + 1u) / (float)UNDERRUN_FADE_FRAMES;
                g_fade_in_pos++;
            }
            for (unsigned c = 0; c < channels; c++) {
                float v = o[c] * gain;
                v = v > 1.0f ? 1.0f : v < -1.0f ? -1.0f : v;
                if (fading_in)
                    v = g_recover_from[c] * (1.0f - alpha) + v * alpha;
                out[i * channels + c] = v;
                g_last_out[c] = v;
            }
        } else {
            g_limiter_envelope *= release;
            if (!g_in_underrun) {
                g_in_underrun = 1;
                g_fade_out_pos = 0;
                for (unsigned c = 0; c < channels; c++)
                    g_fade_start[c] = g_last_out[c];
            }
            float frac = 0.0f;
            if (g_fade_out_pos < UNDERRUN_FADE_FRAMES) {
                frac = 1.0f - (float)(g_fade_out_pos + 1u) / (float)UNDERRUN_FADE_FRAMES;
                g_fade_out_pos++;
            }
            for (unsigned c = 0; c < channels; c++) {
                float v = g_fade_start[c] * frac;
                out[i * channels + c] = v;
                g_last_out[c] = v;
            }
        }
    }
    __atomic_store_n(&g_ring_tail, tail + take, __ATOMIC_RELEASE);
    if (take > 0)
        port_audio_host_wake_signal();
    if (pad && take < count)
        __atomic_add_fetch(&g_underruns, 1u, __ATOMIC_RELAXED);
    return produced;
}

// ---- the wall clock: paces the sinks that stand in for a device (null, wavrt) ----

static unsigned long long g_clock_start_us, g_clock_frames;

static void clock_reset(void) { g_clock_frames = 0; }

static void clock_take(unsigned count)
{
    if (g_clock_frames == 0)
        g_clock_start_us = port_audio_host_time_us();
    g_clock_frames += count;
    unsigned long long due = g_clock_start_us + g_clock_frames * 1000000ull / PORT_AUDIO_RATE;
    unsigned long long now = port_audio_host_time_us();
    if (due > now)
        port_audio_host_sleep_us((unsigned)(due - now));
}

// ---- null sink: the wall clock takes the frames ----

static int null_write(const float *frames, unsigned count)
{
    (void)frames;
    clock_take(count);
    return 1;
}

static void null_close(void) {}

static void open_null(port_audio_sink *sink, unsigned channels)
{
    sink->name = "null";
    sink->channels = channels;
    sink->feed = port_audio_padded;
    sink->write = null_write;
    sink->close = null_close;
    clock_reset();
}

// ---- WAV sinks: float WAV. wav: takes exactly what the engine renders, as fast as it renders it (tests);
// wavrt: is paced by the wall clock like a device, silence where the engine fell behind (captures of a run) ----

static void *g_wav_file;
static unsigned g_wav_data_bytes;

static void put_u32(unsigned char *p, unsigned v)
{
    p[0] = (unsigned char)v;
    p[1] = (unsigned char)(v >> 8);
    p[2] = (unsigned char)(v >> 16);
    p[3] = (unsigned char)(v >> 24);
}

static void wav_header(unsigned char *h, unsigned channels, unsigned data_bytes)
{
    static const unsigned char k_template[44] = {'R', 'I', 'F', 'F', 0, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0,
        0, 0, 3, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 32, 0, 'd', 'a', 't', 'a', 0, 0, 0, 0};
    for (int i = 0; i < 44; i++)
        h[i] = k_template[i];
    put_u32(h + 4, 36 + data_bytes);
    h[22] = (unsigned char)channels;
    put_u32(h + 24, PORT_AUDIO_RATE);
    put_u32(h + 28, PORT_AUDIO_RATE * channels * 4);
    h[32] = (unsigned char)(channels * 4);
    put_u32(h + 40, data_bytes);
}

static int wav_write(const float *frames, unsigned count)
{
    unsigned bytes = count * g_sink.channels * 4;
    if (!port_audio_host_file_write(g_wav_file, frames, bytes))
        return 0;
    g_wav_data_bytes += bytes;
    // once a second of audio the header catches up, so a capture of a run that is killed stays a valid WAV
    unsigned second = PORT_AUDIO_RATE * g_sink.channels * 4;
    if (g_wav_data_bytes / second != (g_wav_data_bytes - bytes) / second) {
        unsigned char header[44];
        wav_header(header, g_sink.channels, g_wav_data_bytes);
        port_audio_host_file_update_header(g_wav_file, header, sizeof(header));
    }
    return 1;
}

static void wav_close(void)
{
    unsigned char header[44];
    wav_header(header, g_sink.channels, g_wav_data_bytes);
    port_audio_host_file_update_header(g_wav_file, header, sizeof(header));
    port_audio_host_file_close(g_wav_file);
    g_wav_file = 0;
}

static int wavrt_write(const float *frames, unsigned count)
{
    if (!wav_write(frames, count))
        return 0;
    clock_take(count);
    return 1;
}

static int open_wav(port_audio_sink *sink, const char *path, unsigned channels, int realtime)
{
    g_wav_file = port_audio_host_file_create(path);
    if (g_wav_file == 0)
        return 0;
    unsigned char header[44];
    wav_header(header, channels, 0);
    if (!port_audio_host_file_write(g_wav_file, header, sizeof(header))) {
        port_audio_host_file_close(g_wav_file);
        g_wav_file = 0;
        return 0;
    }
    g_wav_data_bytes = 0;
    sink->name = realtime ? "wavrt" : "wav";
    sink->channels = channels;
    sink->feed = realtime ? port_audio_padded : port_audio_file;
    sink->write = realtime ? wavrt_write : wav_write;
    clock_reset();
    sink->close = wav_close;
    return 1;
}

// ---- the drain ----

static void drain_main(void)
{
    static float buffer[CHUNK_FRAMES * MASTER_CHANNELS];
    void *boost = g_sink.feed == port_audio_file ? 0 : port_audio_thread_boost();
    int recovering = 0;
    unsigned reopen_attempts = 0;
    unsigned long long next_reopen_us = 0;
    while (!__atomic_load_n(&g_stop, __ATOMIC_ACQUIRE)) {
        // Buffered devices can accept more than one mixer ring in a burst. Give the
        // mixer time to refill it instead of queuing silence behind playable audio.
        unsigned n = ring_read(buffer, CHUNK_FRAMES, g_sink.feed == port_audio_padded);
        if (!n) {
            // Wait for ring_write / port_audio_close instead of 2 kHz 500 us polling.
            unsigned seq = port_audio_host_wake_seq();
            if (ring_available() == 0 && !__atomic_load_n(&g_stop, __ATOMIC_ACQUIRE))
                port_audio_host_wake_wait(seq, 10u);
            continue;
        }
        if (!g_sink.write(buffer, n)) {
            if (g_sink.feed == port_audio_file)
                break;
            g_sink.close();
            open_null(&g_sink, g_sink.channels);
            __atomic_store_n(&g_sink_name, g_sink.name, __ATOMIC_RELEASE);
            if (g_allow_reopen) {
                port_audio_log("port: audio: the device stopped taking audio; attempting recovery\n");
                recovering = 1;
                reopen_attempts = 0;
                next_reopen_us = port_audio_host_time_us() + 150000ull;
            } else {
                port_audio_log("port: audio: the device stopped taking audio; continuing without sound\n");
            }
        } else if (recovering && port_audio_host_time_us() >= next_reopen_us) {
            port_audio_sink recovered;
            if (port_audio_host_open(g_forced_backend[0] ? g_forced_backend : 0, g_requested_channels, &recovered)) {
                g_sink.close();
                g_sink = recovered;
                __atomic_store_n(&g_sink_name, g_sink.name, __ATOMIC_RELEASE);
                recovering = 0;
                reopen_attempts = 0;
                port_audio_log("port: audio: output recovered (");
                port_audio_log(g_sink.name);
                port_audio_log(")\n");
            } else {
                clock_reset();
                reopen_attempts++;
                if (reopen_attempts >= REOPEN_MAX_ATTEMPTS) {
                    recovering = 0;
                    port_audio_log("port: audio: recovery timed out; continuing without sound\n");
                } else {
                    unsigned long long backoff_us = reopen_attempts < 8u ? 150000ull : 250000ull;
                    next_reopen_us = port_audio_host_time_us() + backoff_us;
                }
            }
        }
    }
    if (g_sink.feed == port_audio_file) {
        // flush what the engine rendered before the close
        unsigned n;
        while ((n = ring_read(buffer, CHUNK_FRAMES, 0)) != 0)
            if (!g_sink.write(buffer, n))
                break;
    }
    if (g_sink.feed != port_audio_file)
        port_audio_thread_unboost(boost);
}

unsigned PORT_MS_ABI port_audio_open(void)
{
    if (__atomic_load_n(&g_state, __ATOMIC_ACQUIRE) == 2)
        return g_sink.channels == 6 ? 6u : 2u;
    int expected = 0;
    if (!__atomic_compare_exchange_n(&g_state, &expected, 1, 0, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE)) {
        while (__atomic_load_n(&g_state, __ATOMIC_ACQUIRE) != 2)
            port_audio_host_sleep_us(1000);
        return g_sink.channels == 6 ? 6u : 2u;
    }
    char text[512];
    unsigned channels = 2;
    if (port_audio_getenv("ODST_AUDIO_CHANNELS", text, sizeof(text)) && text[0] == '6' && text[1] == 0)
        channels = 6;
    char backend[512];
    if (!port_audio_getenv("ODST_AUDIO_BACKEND", backend, sizeof(backend)))
        backend[0] = 0;
    g_forced_backend[0] = 0;
    g_requested_channels = channels;
    g_allow_reopen = 0;
    int opened = 0;
    if (port_audio_disabled()) {
        // ODST_NO_AUDIO=1: no device; the clock still takes the frames of the voices the engine runs anyway
    } else if (backend[0] == 'w' && backend[1] == 'a' && backend[2] == 'v' && (backend[3] == ':' ||
                   (backend[3] == 'r' && backend[4] == 't' && backend[5] == ':'))) {
        int realtime = backend[3] == 'r';
        opened = open_wav(&g_sink, backend + (realtime ? 6 : 4), channels, realtime);
        if (!opened)
            port_audio_log("port: audio: cannot create the WAV file; using the null sink\n");
    } else if (!(backend[0] == 'n' && backend[1] == 'u' && backend[2] == 'l' && backend[3] == 'l' && backend[4] == 0)) {
        int is_auto = backend[0] == 'a' && backend[1] == 'u' && backend[2] == 't' && backend[3] == 'o' &&
                      backend[4] == 0;
        if (!is_auto) {
            for (unsigned i = 0; backend[i] != 0 && i + 1 < sizeof(g_forced_backend); i++) {
                g_forced_backend[i] = backend[i];
                g_forced_backend[i + 1] = 0;
            }
        }
        opened = port_audio_host_open((backend[0] && !is_auto) ? backend : 0, channels, &g_sink);
        if (opened)
            g_allow_reopen = 1;
        else
            port_audio_log("port: audio: no audio device; continuing without sound\n");
    }
    if (!opened)
        open_null(&g_sink, channels);
    __atomic_store_n(&g_sink_name, g_sink.name, __ATOMIC_RELEASE);
    g_ring_head = g_ring_tail = 0;
    __atomic_store_n(&g_underruns, 0u, __ATOMIC_RELAXED);
    g_limiter_envelope = 0.0f;
    for (unsigned c = 0; c < MASTER_CHANNELS; c++) {
        g_last_out[c] = 0.0f;
        g_fade_start[c] = 0.0f;
        g_recover_from[c] = 0.0f;
    }
    g_fade_out_pos = 0;
    g_fade_in_pos = UNDERRUN_FADE_FRAMES;
    g_in_underrun = 0;
    g_stop = 0;
    port_audio_host_wake_init();
    port_audio_log("port: audio: output ");
    port_audio_log(g_sink.name);
    port_audio_log(g_sink.channels == 6 ? ", 5.1 at 48000 Hz\n" : ", stereo at 48000 Hz\n");
    overlay_load();
    port_audio_host_thread_start(drain_main);
    __atomic_store_n(&g_state, 2, __ATOMIC_RELEASE);
    return g_sink.channels == 6 ? 6u : 2u;
}

void PORT_MS_ABI port_audio_close(void)
{
    if (__atomic_load_n(&g_state, __ATOMIC_ACQUIRE) != 2)
        return;
    __atomic_store_n(&g_stop, 1, __ATOMIC_RELEASE);
    port_audio_host_wake_signal();
    port_audio_host_thread_join();
    g_sink.close();
    __atomic_store_n(&g_sink_name, "closed", __ATOMIC_RELEASE);
    __atomic_store_n(&g_state, 0, __ATOMIC_RELEASE);
    port_audio_host_wake_close();
}

const char * PORT_MS_ABI port_audio_backend(void)
{
    return __atomic_load_n(&g_state, __ATOMIC_ACQUIRE) == 2 ? __atomic_load_n(&g_sink_name, __ATOMIC_ACQUIRE) : "closed";
}

unsigned PORT_MS_ABI port_audio_underruns(void) { return __atomic_load_n(&g_underruns, __ATOMIC_RELAXED); }
