// port/sdk/audio (Windows host): audio devices for audio_output.c (interface: audio_host.h).
//
// Backends, in order (ODST_AUDIO_BACKEND forces one):
//   wasapi  WASAPI shared-mode (IMMDeviceEnumerator + IAudioClient + IAudioRenderClient, loaded via ole32.dll at run
//           time so odst_probe.exe keeps no extra DLL imports), event-driven buffer feeding, requesting 48 kHz float
//           with AUTOCONVERTPCM and falling back to device mix-format conversion on older Windows / Wine;
//   winmm   winmm's waveOut, loaded at run time (winmm.dll): the wave mapper, 32-bit float (WAVE_FORMAT_EXTENSIBLE,
//           then WAVE_FORMAT_IEEE_FLOAT), else 16-bit PCM. Six 512-frame buffers circulate (64 ms queued).
// Win32 itself is reached through host_ imports (port/sdk/kernel/win32_host.h): the plain names are the Xbox API the
// port defines.
#include "port_audio.h"
#include "audio_host.h"
#include "../kernel/win32_host.h"
#include "../runtime/port_runtime.h"

PORT_HOST_IMPORT(void *, LoadLibraryA, 4, (const char *name));
PORT_HOST_IMPORT(void *, GetProcAddress, 8, (void *module, const char *name));
PORT_HOST_IMPORT(void *, CreateThread, 24, (void *security, __SIZE_TYPE__ stack, unsigned long(__stdcall *start)(void *),
    void *parameter, unsigned long flags, unsigned long *id));
PORT_HOST_IMPORT(unsigned long, WaitForSingleObject, 8, (void *handle, unsigned long milliseconds));
PORT_HOST_IMPORT(int, CloseHandle, 4, (void *handle));
PORT_HOST_IMPORT(void, Sleep, 4, (unsigned long milliseconds));
PORT_HOST_IMPORT(void *, CreateEventA, 16, (void *security, int manual_reset, int initial_state, const char *name));
PORT_HOST_IMPORT(int, SetEvent, 4, (void *handle));
PORT_HOST_IMPORT(void *, GetCurrentThread, 0, (void));
PORT_HOST_IMPORT(int, SetThreadPriority, 8, (void *thread, int priority));
PORT_HOST_IMPORT(int, InitOnceExecuteOnce, 16, (void **once, int(__stdcall *callback)(void **, void *, void **),
    void *parameter, void **context));
PORT_HOST_IMPORT(int, QueryPerformanceCounter, 4, (long long *count));
PORT_HOST_IMPORT(int, QueryPerformanceFrequency, 4, (long long *frequency));
PORT_HOST_IMPORT(void *, CreateFileA, 28, (const char *name, unsigned long access, unsigned long share, void *security,
    unsigned long disposition, unsigned long flags, void *template_file));
PORT_HOST_IMPORT(int, WriteFile, 20, (void *file, const void *data, unsigned long bytes, unsigned long *written,
    void *overlapped));
PORT_HOST_IMPORT(unsigned long, SetFilePointer, 16, (void *file, long distance, long *distance_high, unsigned long method));

__declspec(dllimport) char *__cdecl getenv(const char *name);

int port_audio_getenv(const char *name, char *value, unsigned capacity)
{
    const char *v = getenv(name);
    if (v == 0 || capacity == 0)
        return 0;
    unsigned i = 0;
    for (; v[i] != 0 && i + 1 < capacity; i++)
        value[i] = v[i];
    value[i] = 0;
    return 1;
}

void port_audio_log(const char *text) { port_write_error(text); }

// ---- threads, time, files ----

static void *g_drain_thread;
static void (*g_drain_main)(void);

static struct {
    void *once;
    void *library;
    void *(__stdcall *set_mm)(const char *task_name, unsigned long *task_index);
    int(__stdcall *revert_mm)(void *handle);
} g_avrt;

static int __stdcall avrt_init_once(void **once, void *parameter, void **context)
{
    (void)once;
    (void)parameter;
    (void)context;
    void *lib = host_LoadLibraryA("avrt.dll");
    if (lib != 0) {
        g_avrt.library = lib;
        *(void **)&g_avrt.set_mm = host_GetProcAddress(lib, "AvSetMmThreadCharacteristicsA");
        *(void **)&g_avrt.revert_mm = host_GetProcAddress(lib, "AvRevertMmThreadCharacteristics");
    }
    return 1;
}

void * PORT_MS_ABI port_audio_thread_boost(void)
{
    host_SetThreadPriority(host_GetCurrentThread(), 15 /* THREAD_PRIORITY_TIME_CRITICAL */);
    host_InitOnceExecuteOnce(&g_avrt.once, avrt_init_once, 0, 0);
    if (g_avrt.set_mm != 0) {
        unsigned long task_index = 0;
        return g_avrt.set_mm("Pro Audio", &task_index);
    }
    return 0;
}

void PORT_MS_ABI port_audio_thread_unboost(void *token)
{
    if (token != 0 && g_avrt.revert_mm != 0)
        g_avrt.revert_mm(token);
}

typedef struct {
    unsigned long data1;
    unsigned short data2;
    unsigned short data3;
    unsigned char data4[8];
} com_guid;
typedef char com_guid_size[sizeof(com_guid) == 16 ? 1 : -1];

static struct {
    void *once;
    void *library;
    long (__stdcall *co_init)(void *reserved, unsigned long co_init);
    void (__stdcall *co_uninit)(void);
    long (__stdcall *co_create)(const com_guid *clsid, void *outer, unsigned long clsctx, const com_guid *iid,
        void **ppv);
    void (__stdcall *co_task_mem_free)(void *pv);
} g_ole32;

static int __stdcall ole32_init_once(void **once, void *parameter, void **context)
{
    (void)once;
    (void)parameter;
    (void)context;
    void *lib = host_LoadLibraryA("ole32.dll");
    if (lib != 0) {
        g_ole32.library = lib;
        *(void **)&g_ole32.co_init = host_GetProcAddress(lib, "CoInitializeEx");
        *(void **)&g_ole32.co_uninit = host_GetProcAddress(lib, "CoUninitialize");
        *(void **)&g_ole32.co_create = host_GetProcAddress(lib, "CoCreateInstance");
        *(void **)&g_ole32.co_task_mem_free = host_GetProcAddress(lib, "CoTaskMemFree");
    }
    return 1;
}

static int ole32_ensure(void)
{
    host_InitOnceExecuteOnce(&g_ole32.once, ole32_init_once, 0, 0);
    return g_ole32.co_init != 0 && g_ole32.co_uninit != 0 && g_ole32.co_create != 0 && g_ole32.co_task_mem_free != 0;
}

static void *g_wake_event;
static unsigned g_wake_seq;

void port_audio_host_wake_init(void)
{
    __atomic_store_n(&g_wake_seq, 0u, __ATOMIC_RELEASE);
    if (g_wake_event == 0)
        g_wake_event = host_CreateEventA(0, 0, 0, 0);
}

void port_audio_host_wake_close(void)
{
    if (g_wake_event != 0) {
        host_CloseHandle(g_wake_event);
        g_wake_event = 0;
    }
}

unsigned port_audio_host_wake_seq(void) { return __atomic_load_n(&g_wake_seq, __ATOMIC_ACQUIRE); }

void port_audio_host_wake_signal(void)
{
    __atomic_add_fetch(&g_wake_seq, 1u, __ATOMIC_SEQ_CST);
    if (g_wake_event != 0)
        host_SetEvent(g_wake_event);
}

void port_audio_host_wake_wait(unsigned seq, unsigned timeout_ms)
{
    if (g_wake_event == 0) {
        if (__atomic_load_n(&g_wake_seq, __ATOMIC_ACQUIRE) == seq)
            host_Sleep(timeout_ms > 0 ? 1u : 0u);
        return;
    }
    unsigned long long deadline = port_audio_host_time_us() + (unsigned long long)timeout_ms * 1000ull;
    while (__atomic_load_n(&g_wake_seq, __ATOMIC_ACQUIRE) == seq) {
        unsigned long long now = port_audio_host_time_us();
        if (now >= deadline)
            break;
        unsigned long rem_ms = (unsigned long)((deadline - now + 999ull) / 1000ull);
        if (rem_ms == 0)
            rem_ms = 1;
        if (host_WaitForSingleObject(g_wake_event, rem_ms) != 0)
            break;
    }
}

static unsigned long __stdcall drain_entry(void *parameter)
{
    (void)parameter;
    int com_init = 0;
    if (g_ole32.co_init != 0) {
        long hr = g_ole32.co_init(0, 0 /* COINIT_MULTITHREADED */);
        com_init = (hr == 0 || hr == 1);
    }
    g_drain_main();
    if (com_init && g_ole32.co_uninit != 0)
        g_ole32.co_uninit();
    return 0;
}

void port_audio_host_thread_start(void (*main)(void))
{
    g_drain_main = main;
    g_drain_thread = host_CreateThread(0, 0, drain_entry, 0, 0, 0);
}

void port_audio_host_thread_join(void)
{
    host_WaitForSingleObject(g_drain_thread, 0xffffffffu);
    host_CloseHandle(g_drain_thread);
    g_drain_thread = 0;
}

void port_audio_host_sleep_us(unsigned microseconds) { host_Sleep(microseconds < 1000 ? 1 : microseconds / 1000); }

unsigned long long port_audio_host_time_us(void)
{
    long long count, frequency;
    host_QueryPerformanceCounter(&count);
    host_QueryPerformanceFrequency(&frequency);
    return (unsigned long long)(count / frequency) * 1000000ull +
           (unsigned long long)(count % frequency) * 1000000ull / (unsigned long long)frequency;
}

#define HOST_INVALID_HANDLE ((void *)(__INTPTR_TYPE__)-1)

void *port_audio_host_file_create(const char *path)
{
    void *file = host_CreateFileA(path, 0x40000000ul /* GENERIC_WRITE */, 0, 0, 2 /* CREATE_ALWAYS */, 0x80, 0);
    return file == HOST_INVALID_HANDLE ? 0 : file;
}

int port_audio_host_file_write(void *file, const void *data, unsigned bytes)
{
    unsigned long written = 0;
    return host_WriteFile(file, data, bytes, &written, 0) && written == bytes;
}

void port_audio_host_file_update_header(void *file, const void *header, unsigned bytes)
{
    host_SetFilePointer(file, 0, 0, 0 /* FILE_BEGIN */);
    port_audio_host_file_write(file, header, bytes);
    host_SetFilePointer(file, 0, 0, 2 /* FILE_END */);
}

void port_audio_host_file_close(void *file) { host_CloseHandle(file); }

// ---- shared wave formats ----

#pragma pack(push, 1)
typedef struct {
    unsigned short format_tag, channels;
    unsigned long samples_per_second, average_bytes_per_second;
    unsigned short block_align, bits_per_sample, extra_size;
} wave_format_ex;
typedef struct {
    wave_format_ex format;
    unsigned short valid_bits_per_sample;
    unsigned long channel_mask;
    unsigned char sub_format[16];
} wave_format_extensible;
#pragma pack(pop)
typedef char wave_format_ex_size[sizeof(wave_format_ex) == 18 ? 1 : -1];
typedef char wave_format_extensible_size[sizeof(wave_format_extensible) == 40 ? 1 : -1];

// KSDATAFORMAT_SUBTYPE_PCM and _IEEE_FLOAT: {0000000x-0000-0010-8000-00aa00389b71}
static const unsigned char k_subtype_pcm[16] = {1, 0, 0, 0, 0, 0, 0x10, 0, 0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71};
static const unsigned char k_subtype_float[16] = {3, 0, 0, 0, 0, 0, 0x10, 0, 0x80, 0, 0, 0xaa, 0, 0x38, 0x9b, 0x71};

static void fill_extensible_float(wave_format_extensible *f, unsigned channels)
{
    __builtin_memset(f, 0, sizeof(*f));
    f->format.format_tag = 0xfffe;
    f->format.channels = (unsigned short)channels;
    f->format.samples_per_second = PORT_AUDIO_RATE;
    f->format.bits_per_sample = 32;
    f->format.block_align = (unsigned short)(channels * 4u);
    f->format.average_bytes_per_second = PORT_AUDIO_RATE * f->format.block_align;
    f->format.extra_size = 22;
    f->valid_bits_per_sample = 32;
    f->channel_mask = channels == 6 ? 0x3ful : 0x3ul; // FL FR FC LFE BL BR / FL FR
    __builtin_memcpy(f->sub_format, k_subtype_float, 16);
}

static int str_eq(const char *a, const char *b)
{
    if (a == 0 || b == 0)
        return a == b;
    while (*a != 0 && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

static int bytes_eq(const unsigned char *a, const unsigned char *b, unsigned count)
{
    for (unsigned i = 0; i < count; i++)
        if (a[i] != b[i])
            return 0;
    return 1;
}

// ---- WASAPI (shared mode, event-driven) ----

typedef struct com_mm_device_enumerator com_mm_device_enumerator;
typedef struct {
    long (__stdcall *QueryInterface)(com_mm_device_enumerator *, const com_guid *, void **);
    unsigned long (__stdcall *AddRef)(com_mm_device_enumerator *);
    unsigned long (__stdcall *Release)(com_mm_device_enumerator *);
    long (__stdcall *EnumAudioEndpoints)(com_mm_device_enumerator *, unsigned, unsigned long, void **);
    long (__stdcall *GetDefaultAudioEndpoint)(com_mm_device_enumerator *, unsigned, unsigned, void **);
    long (__stdcall *GetDevice)(com_mm_device_enumerator *, const unsigned short *, void **);
    long (__stdcall *RegisterEndpointNotificationCallback)(com_mm_device_enumerator *, void *);
    long (__stdcall *UnregisterEndpointNotificationCallback)(com_mm_device_enumerator *, void *);
} com_mm_device_enumerator_vtbl;
struct com_mm_device_enumerator {
    const com_mm_device_enumerator_vtbl *vtbl;
};

typedef struct com_mm_device com_mm_device;
typedef struct {
    long (__stdcall *QueryInterface)(com_mm_device *, const com_guid *, void **);
    unsigned long (__stdcall *AddRef)(com_mm_device *);
    unsigned long (__stdcall *Release)(com_mm_device *);
    long (__stdcall *Activate)(com_mm_device *, const com_guid *, unsigned long, void *, void **);
    long (__stdcall *OpenPropertyStore)(com_mm_device *, unsigned long, void **);
    long (__stdcall *GetId)(com_mm_device *, unsigned short **);
    long (__stdcall *GetState)(com_mm_device *, unsigned long *);
} com_mm_device_vtbl;
struct com_mm_device {
    const com_mm_device_vtbl *vtbl;
};

typedef struct com_audio_client com_audio_client;
typedef struct {
    long (__stdcall *QueryInterface)(com_audio_client *, const com_guid *, void **);
    unsigned long (__stdcall *AddRef)(com_audio_client *);
    unsigned long (__stdcall *Release)(com_audio_client *);
    long (__stdcall *Initialize)(com_audio_client *, unsigned, unsigned long, long long, long long,
        const wave_format_ex *, const com_guid *);
    long (__stdcall *GetBufferSize)(com_audio_client *, unsigned int *);
    long (__stdcall *GetStreamLatency)(com_audio_client *, long long *);
    long (__stdcall *GetCurrentPadding)(com_audio_client *, unsigned int *);
    long (__stdcall *IsFormatSupported)(com_audio_client *, unsigned, const wave_format_ex *, wave_format_ex **);
    long (__stdcall *GetMixFormat)(com_audio_client *, wave_format_ex **);
    long (__stdcall *GetDevicePeriod)(com_audio_client *, long long *, long long *);
    long (__stdcall *Start)(com_audio_client *);
    long (__stdcall *Stop)(com_audio_client *);
    long (__stdcall *Reset)(com_audio_client *);
    long (__stdcall *SetEventHandle)(com_audio_client *, void *);
    long (__stdcall *GetService)(com_audio_client *, const com_guid *, void **);
} com_audio_client_vtbl;
struct com_audio_client {
    const com_audio_client_vtbl *vtbl;
};

typedef struct com_audio_render_client com_audio_render_client;
typedef struct {
    long (__stdcall *QueryInterface)(com_audio_render_client *, const com_guid *, void **);
    unsigned long (__stdcall *AddRef)(com_audio_render_client *);
    unsigned long (__stdcall *Release)(com_audio_render_client *);
    long (__stdcall *GetBuffer)(com_audio_render_client *, unsigned int, unsigned char **);
    long (__stdcall *ReleaseBuffer)(com_audio_render_client *, unsigned int, unsigned long);
} com_audio_render_client_vtbl;
struct com_audio_render_client {
    const com_audio_render_client_vtbl *vtbl;
};

static const com_guid k_clsid_mmdevice_enumerator = {
    0xbcde0395ul, 0xe52fu, 0x467cu, {0x8e, 0x3d, 0xc4, 0x57, 0x92, 0x91, 0x69, 0x2e}};
static const com_guid k_iid_immdevice_enumerator = {
    0xa95664d2ul, 0x9614u, 0x4f35u, {0xa7, 0x46, 0xde, 0x8d, 0xb6, 0x36, 0x17, 0xe6}};
static const com_guid k_iid_iaudioclient = {
    0x1cb9ad4cul, 0xdbfau, 0x4c32u, {0xb1, 0x78, 0xc2, 0xf5, 0x68, 0xa7, 0x03, 0xb2}};
static const com_guid k_iid_iaudiorenderclient = {
    0xf294acfcul, 0x3146u, 0x4483u, {0xa7, 0xbf, 0xad, 0xdc, 0xa7, 0xc2, 0x60, 0xe2}};

#define WASAPI_MAX_CHANNELS 16u
#define WASAPI_STAGE_FRAMES 256u
#define WASAPI_STREAM_FLAGS_EVENT 0x00040000ul
#define WASAPI_STREAM_FLAGS_AUTOCONVERT (0x80000000ul | 0x08000000ul | WASAPI_STREAM_FLAGS_EVENT)
#define WASAPI_BUFFER_SILENT 0x2ul

enum {
    WASAPI_FMT_UNKNOWN = 0,
    WASAPI_FMT_FLOAT32 = 1,
    WASAPI_FMT_PCM16 = 2,
    WASAPI_FMT_PCM24 = 3,
    WASAPI_FMT_PCM32 = 4,
};

static struct {
    void *com_thread;
    void *ready_event;
    void *stop_event;
    void *event;
    com_audio_client *audio_client;
    com_audio_render_client *render_client;
    unsigned in_channels;
    unsigned device_channels;
    unsigned device_rate;
    unsigned sample_fmt;
    unsigned valid_bits;
    unsigned buffer_frames;
    unsigned target_frames;
    unsigned req_channels;
    int open_ok;
    double phase;
    float prev_frame[6];
} g_wasapi;

static unsigned wasapi_classify_format(const wave_format_ex *fmt, unsigned *valid_bits_out)
{
    unsigned short tag = fmt->format_tag;
    unsigned short bits = fmt->bits_per_sample;
    if (tag == 3 && bits == 32) {
        *valid_bits_out = 32;
        return WASAPI_FMT_FLOAT32;
    }
    if (tag == 1) {
        *valid_bits_out = bits;
        if (bits == 16)
            return WASAPI_FMT_PCM16;
        if (bits == 24)
            return WASAPI_FMT_PCM24;
        if (bits == 32)
            return WASAPI_FMT_PCM32;
        return WASAPI_FMT_UNKNOWN;
    }
    if (tag == 0xfffe && fmt->extra_size >= 22) {
        const wave_format_extensible *ext = (const wave_format_extensible *)fmt;
        if (bytes_eq(ext->sub_format, k_subtype_float, 16) && bits == 32) {
            *valid_bits_out = 32;
            return WASAPI_FMT_FLOAT32;
        }
        if (bytes_eq(ext->sub_format, k_subtype_pcm, 16)) {
            unsigned valid = ext->valid_bits_per_sample != 0 ? ext->valid_bits_per_sample : bits;
            *valid_bits_out = valid;
            if (bits == 16)
                return WASAPI_FMT_PCM16;
            if (bits == 24)
                return WASAPI_FMT_PCM24;
            if (bits == 32)
                return WASAPI_FMT_PCM32;
        }
    }
    return WASAPI_FMT_UNKNOWN;
}

static void wasapi_encode_samples(const float *src, unsigned char *dst, unsigned sample_count)
{
    switch (g_wasapi.sample_fmt) {
    case WASAPI_FMT_FLOAT32:
        __builtin_memcpy(dst, src, (unsigned long)sample_count * 4ul);
        break;
    case WASAPI_FMT_PCM16: {
        short *out = (short *)dst;
        for (unsigned i = 0; i < sample_count; i++) {
            float v = src[i] * 32767.0f;
            out[i] = (short)(v > 32767.0f ? 32767 : v < -32768.0f ? -32768 : (int)v);
        }
        break;
    }
    case WASAPI_FMT_PCM24: {
        for (unsigned i = 0; i < sample_count; i++) {
            double v = (double)src[i] * 8388607.0;
            int s = v > 8388607.0 ? 8388607 : v < -8388608.0 ? -8388608 : (int)v;
            unsigned int u = (unsigned int)s;
            dst[i * 3u + 0u] = (unsigned char)(u & 0xffu);
            dst[i * 3u + 1u] = (unsigned char)((u >> 8) & 0xffu);
            dst[i * 3u + 2u] = (unsigned char)((u >> 16) & 0xffu);
        }
        break;
    }
    case WASAPI_FMT_PCM32: {
        int *out = (int *)dst;
        unsigned mask = g_wasapi.valid_bits == 24 ? ~0xffu : ~0u;
        for (unsigned i = 0; i < sample_count; i++) {
            double v = (double)src[i] * 2147483647.0;
            int s = v > 2147483647.0 ? 2147483647 : v < -2147483648.0 ? (-2147483647 - 1) : (int)v;
            out[i] = (int)((unsigned int)s & mask);
        }
        break;
    }
    default:
        break;
    }
}

static void wasapi_map_frame(const float *in, unsigned in_ch, float *out, unsigned out_ch)
{
    if (in_ch == out_ch) {
        for (unsigned c = 0; c < out_ch; c++)
            out[c] = in[c];
        return;
    }
    if (in_ch == 2u) {
        if (out_ch == 1u) {
            out[0] = 0.5f * (in[0] + in[1]);
        } else {
            out[0] = in[0];
            out[1] = in[1];
            for (unsigned c = 2u; c < out_ch; c++)
                out[c] = 0.0f;
        }
        return;
    }
    unsigned copy = in_ch < out_ch ? in_ch : out_ch;
    for (unsigned c = 0; c < copy; c++)
        out[c] = in[c];
    for (unsigned c = copy; c < out_ch; c++)
        out[c] = 0.0f;
}

static int wasapi_write_device_float(const float *frames, unsigned count)
{
    unsigned long long wait_start_us = 0;
    while (count != 0) {
        unsigned int padding = 0;
        long hr = g_wasapi.audio_client->vtbl->GetCurrentPadding(g_wasapi.audio_client, &padding);
        if (hr < 0)
            return 0; // AUDCLNT_E_DEVICE_INVALIDATED / AUDCLNT_E_SERVICE_NOT_RUNNING / fatal error
        unsigned avail_buf = padding < g_wasapi.buffer_frames ? g_wasapi.buffer_frames - padding : 0u;
        unsigned avail_cap = padding < g_wasapi.target_frames ? g_wasapi.target_frames - padding : 0u;
        unsigned avail = avail_buf < avail_cap ? avail_buf : avail_cap;
        if (avail == 0u) {
            unsigned long long now_us = port_audio_host_time_us();
            if (wait_start_us == 0)
                wait_start_us = now_us;
            else if (now_us - wait_start_us >= 500000ull)
                return 0; // driver stalled / stopped consuming buffers
            unsigned long wait_rc = host_WaitForSingleObject(g_wasapi.event, 500);
            if (wait_rc != 0u) {
                hr = g_wasapi.audio_client->vtbl->GetCurrentPadding(g_wasapi.audio_client, &padding);
                if (hr < 0 || padding >= g_wasapi.target_frames)
                    return 0;
            }
            continue;
        }
        wait_start_us = 0;
        unsigned take = count < avail ? count : avail;
        unsigned char *dst = 0;
        hr = g_wasapi.render_client->vtbl->GetBuffer(g_wasapi.render_client, take, &dst);
        if (hr < 0 || dst == 0)
            return 0;
        wasapi_encode_samples(frames, dst, take * g_wasapi.device_channels);
        hr = g_wasapi.render_client->vtbl->ReleaseBuffer(g_wasapi.render_client, take, 0);
        if (hr < 0)
            return 0;
        frames += take * g_wasapi.device_channels;
        count -= take;
    }
    return 1;
}

static int wasapi_write(const float *frames, unsigned count)
{
    if (count == 0)
        return 1;
    const unsigned in_ch = g_wasapi.in_channels;
    const unsigned dev_ch = g_wasapi.device_channels;
    if (g_wasapi.device_rate == PORT_AUDIO_RATE && dev_ch == in_ch)
        return wasapi_write_device_float(frames, count);

    float stage[WASAPI_STAGE_FRAMES * WASAPI_MAX_CHANNELS];
    if (g_wasapi.device_rate == PORT_AUDIO_RATE) {
        while (count != 0) {
            unsigned batch = count < WASAPI_STAGE_FRAMES ? count : WASAPI_STAGE_FRAMES;
            for (unsigned i = 0; i < batch; i++)
                wasapi_map_frame(&frames[i * in_ch], in_ch, &stage[i * dev_ch], dev_ch);
            if (!wasapi_write_device_float(stage, batch))
                return 0;
            frames += batch * in_ch;
            count -= batch;
        }
        return 1;
    }

    const double step = (double)PORT_AUDIO_RATE / (double)g_wasapi.device_rate;
    unsigned stage_n = 0;
    while (g_wasapi.phase < (double)(count - 1u)) {
        float interp[6];
        if (g_wasapi.phase < 0.0) {
            float frac = (float)(g_wasapi.phase + 1.0);
            for (unsigned c = 0; c < in_ch; c++)
                interp[c] = g_wasapi.prev_frame[c] + (frames[c] - g_wasapi.prev_frame[c]) * frac;
        } else {
            unsigned idx = (unsigned)g_wasapi.phase;
            if (idx + 1u >= count)
                idx = count >= 2u ? count - 2u : 0u;
            float frac = (float)(g_wasapi.phase - (double)idx);
            const float *f0 = &frames[idx * in_ch];
            const float *f1 = &frames[(idx + 1u < count ? idx + 1u : idx) * in_ch];
            for (unsigned c = 0; c < in_ch; c++)
                interp[c] = f0[c] + (f1[c] - f0[c]) * frac;
        }
        wasapi_map_frame(interp, in_ch, &stage[stage_n * dev_ch], dev_ch);
        stage_n++;
        if (stage_n == WASAPI_STAGE_FRAMES) {
            if (!wasapi_write_device_float(stage, stage_n))
                return 0;
            stage_n = 0;
        }
        g_wasapi.phase += step;
    }
    g_wasapi.phase -= (double)count;
    for (unsigned c = 0; c < in_ch; c++)
        g_wasapi.prev_frame[c] = frames[(count - 1u) * in_ch + c];
    if (stage_n > 0 && !wasapi_write_device_float(stage, stage_n))
        return 0;
    return 1;
}

static int wasapi_try_init(com_mm_device *device, com_audio_client **client_out, unsigned long flags,
    long long duration, const wave_format_ex *fmt)
{
    com_audio_client *client = 0;
    long hr = device->vtbl->Activate(device, &k_iid_iaudioclient, 0x17ul /* CLSCTX_ALL */, 0, (void **)&client);
    if (hr < 0 || client == 0)
        return 0;
    hr = client->vtbl->Initialize(client, 0 /* AUDCLNT_SHAREMODE_SHARED */, flags, duration, 0, fmt, 0);
    if (hr < 0) {
        client->vtbl->Release(client);
        return 0;
    }
    *client_out = client;
    return 1;
}

static int wasapi_open_internal(unsigned channels)
{
    com_mm_device_enumerator *enumerator = 0;
    long hr = g_ole32.co_create(&k_clsid_mmdevice_enumerator, 0, 0x17ul /* CLSCTX_ALL */,
        &k_iid_immdevice_enumerator, (void **)&enumerator);
    if (hr < 0 || enumerator == 0)
        return 0;

    com_mm_device *device = 0;
    hr = enumerator->vtbl->GetDefaultAudioEndpoint(enumerator, 0 /* eRender */, 0 /* eConsole */, (void **)&device);
    enumerator->vtbl->Release(enumerator);
    if (hr < 0 || device == 0)
        return 0;

    com_audio_client *client = 0;
    hr = device->vtbl->Activate(device, &k_iid_iaudioclient, 0x17ul /* CLSCTX_ALL */, 0, (void **)&client);
    if (hr < 0 || client == 0) {
        device->vtbl->Release(device);
        return 0;
    }

    wave_format_ex *mix_fmt = 0;
    if (client->vtbl->GetMixFormat(client, &mix_fmt) < 0)
        mix_fmt = 0;
    if (channels == 6u && mix_fmt != 0 && mix_fmt->channels < 6u) {
        g_ole32.co_task_mem_free(mix_fmt);
        client->vtbl->Release(client);
        device->vtbl->Release(device);
        return 0;
    }

    long long default_period = 0, min_period = 0;
    if (client->vtbl->GetDevicePeriod(client, &default_period, &min_period) < 0)
        default_period = 0;
    long long buf_duration = 500000LL; // 50 ms
    if (default_period > 0 && default_period * 3LL > buf_duration && default_period * 3LL <= 2000000LL)
        buf_duration = default_period * 3LL;

    wave_format_extensible req_fmt;
    fill_extensible_float(&req_fmt, channels);

    unsigned dev_channels = channels;
    unsigned dev_rate = PORT_AUDIO_RATE;
    unsigned sample_fmt = WASAPI_FMT_FLOAT32;
    unsigned valid_bits = 32u;
    int initialized = (client->vtbl->Initialize(client, 0, WASAPI_STREAM_FLAGS_AUTOCONVERT, buf_duration, 0,
        &req_fmt.format, 0) >= 0);

    if (!initialized) {
        client->vtbl->Release(client);
        client = 0;
        if (wasapi_try_init(device, &client, WASAPI_STREAM_FLAGS_EVENT, buf_duration, &req_fmt.format)) {
            initialized = 1;
        } else if (mix_fmt != 0) {
            unsigned mix_valid = 0;
            unsigned mix_class = wasapi_classify_format(mix_fmt, &mix_valid);
            if (mix_class != WASAPI_FMT_UNKNOWN && mix_fmt->channels >= 1u &&
                mix_fmt->channels <= WASAPI_MAX_CHANNELS && mix_fmt->samples_per_second >= 8000ul &&
                mix_fmt->samples_per_second <= 384000ul && !(channels == 6u && mix_fmt->channels < 6u)) {
                if (wasapi_try_init(device, &client, WASAPI_STREAM_FLAGS_EVENT, buf_duration, mix_fmt) ||
                    wasapi_try_init(device, &client, WASAPI_STREAM_FLAGS_EVENT, 0, mix_fmt)) {
                    initialized = 1;
                    dev_channels = mix_fmt->channels;
                    dev_rate = (unsigned)mix_fmt->samples_per_second;
                    sample_fmt = mix_class;
                    valid_bits = mix_valid;
                }
            }
        }
    }

    if (mix_fmt != 0)
        g_ole32.co_task_mem_free(mix_fmt);
    device->vtbl->Release(device);
    device = 0;

    if (!initialized || client == 0) {
        if (client != 0)
            client->vtbl->Release(client);
        return 0;
    }

    unsigned int buffer_frames = 0;
    if (client->vtbl->GetBufferSize(client, &buffer_frames) < 0 || buffer_frames == 0u) {
        client->vtbl->Release(client);
        return 0;
    }

    void *event = host_CreateEventA(0, 0, 0, 0);
    if (event == 0 || client->vtbl->SetEventHandle(client, event) < 0) {
        if (event != 0)
            host_CloseHandle(event);
        client->vtbl->Release(client);
        return 0;
    }

    com_audio_render_client *render_client = 0;
    if (client->vtbl->GetService(client, &k_iid_iaudiorenderclient, (void **)&render_client) < 0 ||
        render_client == 0) {
        host_CloseHandle(event);
        client->vtbl->Release(client);
        return 0;
    }

    unsigned period_frames = default_period > 0
                                 ? (unsigned)(((unsigned long long)default_period * dev_rate + 9999999ull) / 10000000ull)
                                 : dev_rate / 100u;
    if (period_frames == 0u)
        period_frames = dev_rate / 100u;
    unsigned target_frames = buffer_frames;
    unsigned max_target = dev_rate * 80u / 1000u;
    if (buffer_frames > max_target) {
        unsigned desired = dev_rate * 50u / 1000u;
        target_frames = desired < period_frames * 2u ? period_frames * 2u : desired;
        if (target_frames > buffer_frames)
            target_frames = buffer_frames;
    }

    unsigned char *silence = 0;
    if (target_frames > 0u && render_client->vtbl->GetBuffer(render_client, target_frames, &silence) >= 0)
        render_client->vtbl->ReleaseBuffer(render_client, target_frames, WASAPI_BUFFER_SILENT);

    if (client->vtbl->Start(client) < 0) {
        render_client->vtbl->Release(render_client);
        host_CloseHandle(event);
        client->vtbl->Release(client);
        return 0;
    }

    g_wasapi.event = event;
    g_wasapi.audio_client = client;
    g_wasapi.render_client = render_client;
    g_wasapi.in_channels = channels;
    g_wasapi.device_channels = dev_channels;
    g_wasapi.device_rate = dev_rate;
    g_wasapi.sample_fmt = sample_fmt;
    g_wasapi.valid_bits = valid_bits;
    g_wasapi.buffer_frames = buffer_frames;
    g_wasapi.target_frames = target_frames;
    g_wasapi.phase = 0.0;
    for (unsigned c = 0; c < 6u; c++)
        g_wasapi.prev_frame[c] = 0.0f;
    return 1;
}

static unsigned long __stdcall wasapi_com_thread_proc(void *parameter)
{
    (void)parameter;
    long co_hr = g_ole32.co_init(0, 0 /* COINIT_MULTITHREADED */);
    int com_active = (co_hr == 0 || co_hr == 1);
    int ok = wasapi_open_internal(g_wasapi.req_channels);
    g_wasapi.open_ok = ok;
    host_SetEvent(g_wasapi.ready_event);
    if (ok) {
        host_WaitForSingleObject(g_wasapi.stop_event, 0xffffffffu);
        if (g_wasapi.audio_client != 0)
            g_wasapi.audio_client->vtbl->Stop(g_wasapi.audio_client);
        if (g_wasapi.render_client != 0) {
            g_wasapi.render_client->vtbl->Release(g_wasapi.render_client);
            g_wasapi.render_client = 0;
        }
        if (g_wasapi.audio_client != 0) {
            g_wasapi.audio_client->vtbl->Release(g_wasapi.audio_client);
            g_wasapi.audio_client = 0;
        }
        if (g_wasapi.event != 0) {
            host_CloseHandle(g_wasapi.event);
            g_wasapi.event = 0;
        }
    }
    if (com_active)
        g_ole32.co_uninit();
    return 0;
}

static void wasapi_close(void)
{
    if (g_wasapi.com_thread != 0) {
        if (g_wasapi.stop_event != 0)
            host_SetEvent(g_wasapi.stop_event);
        host_WaitForSingleObject(g_wasapi.com_thread, 0xffffffffu);
        host_CloseHandle(g_wasapi.com_thread);
        g_wasapi.com_thread = 0;
    }
    if (g_wasapi.stop_event != 0) {
        host_CloseHandle(g_wasapi.stop_event);
        g_wasapi.stop_event = 0;
    }
}

static int open_wasapi(unsigned channels, port_audio_sink *sink)
{
    if (!ole32_ensure())
        return 0;
    g_wasapi.ready_event = host_CreateEventA(0, 0, 0, 0);
    g_wasapi.stop_event = host_CreateEventA(0, 0, 0, 0);
    if (g_wasapi.ready_event == 0 || g_wasapi.stop_event == 0) {
        if (g_wasapi.ready_event != 0) {
            host_CloseHandle(g_wasapi.ready_event);
            g_wasapi.ready_event = 0;
        }
        if (g_wasapi.stop_event != 0) {
            host_CloseHandle(g_wasapi.stop_event);
            g_wasapi.stop_event = 0;
        }
        return 0;
    }
    g_wasapi.req_channels = channels;
    g_wasapi.open_ok = 0;
    g_wasapi.com_thread = host_CreateThread(0, 0, wasapi_com_thread_proc, 0, 0, 0);
    if (g_wasapi.com_thread == 0) {
        host_CloseHandle(g_wasapi.ready_event);
        host_CloseHandle(g_wasapi.stop_event);
        g_wasapi.ready_event = 0;
        g_wasapi.stop_event = 0;
        return 0;
    }
    host_WaitForSingleObject(g_wasapi.ready_event, 0xffffffffu);
    host_CloseHandle(g_wasapi.ready_event);
    g_wasapi.ready_event = 0;
    if (!g_wasapi.open_ok) {
        host_WaitForSingleObject(g_wasapi.com_thread, 0xffffffffu);
        host_CloseHandle(g_wasapi.com_thread);
        host_CloseHandle(g_wasapi.stop_event);
        g_wasapi.com_thread = 0;
        g_wasapi.stop_event = 0;
        return 0;
    }
    sink->name = "wasapi";
    sink->channels = channels;
    sink->feed = port_audio_padded;
    sink->write = wasapi_write;
    sink->close = wasapi_close;
    return 1;
}

// ---- waveOut ----

typedef struct wave_header {
    char *data;
    unsigned long buffer_length, bytes_recorded;
    __UINTPTR_TYPE__ user;
    unsigned long flags, loops;
    struct wave_header *next;
    __UINTPTR_TYPE__ reserved;
} wave_header;
typedef char wave_header_size[sizeof(wave_header) == (sizeof(void *) == 8 ? 48 : 32) ? 1 : -1];

#define WAVE_MAPPER 0xffffffffu
#define CALLBACK_EVENT 0x00050000ul
#define WHDR_DONE 0x00000001ul
#define BUFFER_COUNT 6
#define BUFFER_FRAMES 512

static struct {
    void *library;
    void *device;
    void *event;
    unsigned (__stdcall *out_open)(void **, unsigned, const wave_format_ex *, __UINTPTR_TYPE__, __UINTPTR_TYPE__, unsigned long);
    unsigned (__stdcall *out_prepare)(void *, wave_header *, unsigned);
    unsigned (__stdcall *out_unprepare)(void *, wave_header *, unsigned);
    unsigned (__stdcall *out_write)(void *, wave_header *, unsigned);
    unsigned (__stdcall *out_reset)(void *);
    unsigned (__stdcall *out_close)(void *);
    unsigned channels;
    int pcm16;
    wave_header headers[BUFFER_COUNT];
    int queued[BUFFER_COUNT];
    float pending[BUFFER_FRAMES * 6];
    unsigned pending_frames;
    unsigned next;
} g_wave;
static unsigned char g_wave_memory[BUFFER_COUNT][BUFFER_FRAMES * 6 * 4];

// Queues g_wave.pending into the next free buffer, waiting for one to come back if all are queued.
static int wave_submit(void)
{
    wave_header *h = &g_wave.headers[g_wave.next];
    volatile unsigned long *flags = &h->flags;
    while (g_wave.queued[g_wave.next] && !(*flags & WHDR_DONE)) {
        if (host_WaitForSingleObject(g_wave.event, 500) != 0 && !(*flags & WHDR_DONE))
            return 0; // the driver stopped returning buffers
    }
    if (g_wave.queued[g_wave.next]) {
        g_wave.out_unprepare(g_wave.device, h, sizeof(*h));
        g_wave.queued[g_wave.next] = 0;
    }
    unsigned samples = BUFFER_FRAMES * g_wave.channels;
    if (g_wave.pcm16) {
        short *out = (short *)g_wave_memory[g_wave.next];
        for (unsigned i = 0; i < samples; i++) {
            float v = g_wave.pending[i] * 32767.0f;
            out[i] = (short)(v > 32767.0f ? 32767 : v < -32768.0f ? -32768 : (int)v);
        }
    } else {
        __builtin_memcpy(g_wave_memory[g_wave.next], g_wave.pending, samples * 4);
    }
    __builtin_memset(h, 0, sizeof(*h));
    h->data = (char *)g_wave_memory[g_wave.next];
    h->buffer_length = samples * (g_wave.pcm16 ? 2u : 4u);
    if (g_wave.out_prepare(g_wave.device, h, sizeof(*h)) != 0)
        return 0;
    if (g_wave.out_write(g_wave.device, h, sizeof(*h)) != 0) {
        g_wave.out_unprepare(g_wave.device, h, sizeof(*h));
        return 0;
    }
    g_wave.queued[g_wave.next] = 1;
    g_wave.next = (g_wave.next + 1) % BUFFER_COUNT;
    return 1;
}

static int wave_write(const float *frames, unsigned count)
{
    while (count != 0) {
        unsigned take = BUFFER_FRAMES - g_wave.pending_frames;
        if (take > count)
            take = count;
        __builtin_memcpy(&g_wave.pending[g_wave.pending_frames * g_wave.channels], frames, take * g_wave.channels * 4);
        g_wave.pending_frames += take;
        frames += take * g_wave.channels;
        count -= take;
        if (g_wave.pending_frames == BUFFER_FRAMES) {
            g_wave.pending_frames = 0;
            if (!wave_submit())
                return 0;
        }
    }
    return 1;
}

static void wave_close(void)
{
    if (g_wave.device != 0) {
        g_wave.out_reset(g_wave.device);
        for (int i = 0; i < BUFFER_COUNT; i++) {
            if (g_wave.queued[i]) {
                g_wave.out_unprepare(g_wave.device, &g_wave.headers[i], sizeof(wave_header));
                g_wave.queued[i] = 0;
            }
        }
        g_wave.out_close(g_wave.device);
        g_wave.device = 0;
    }
    if (g_wave.event != 0) {
        host_CloseHandle(g_wave.event);
        g_wave.event = 0;
    }
}

static int wave_try(unsigned channels, int extensible, int pcm16)
{
    wave_format_extensible f;
    if (extensible) {
        fill_extensible_float(&f, channels);
    } else {
        __builtin_memset(&f, 0, sizeof(f));
        f.format.format_tag = pcm16 ? 1 : 3;
        f.format.channels = (unsigned short)channels;
        f.format.samples_per_second = PORT_AUDIO_RATE;
        f.format.bits_per_sample = pcm16 ? 16 : 32;
        f.format.block_align = (unsigned short)(channels * f.format.bits_per_sample / 8);
        f.format.average_bytes_per_second = PORT_AUDIO_RATE * f.format.block_align;
    }
    g_wave.device = 0;
    if (g_wave.out_open(&g_wave.device, WAVE_MAPPER, &f.format, (__UINTPTR_TYPE__)g_wave.event, 0, CALLBACK_EVENT) != 0) {
        g_wave.device = 0;
        return 0;
    }
    return 1;
}

static int open_winmm(unsigned channels, port_audio_sink *sink)
{
    if (g_wave.library == 0)
        g_wave.library = host_LoadLibraryA("winmm.dll");
    if (g_wave.library == 0)
        return 0;
    *(void **)&g_wave.out_open = host_GetProcAddress(g_wave.library, "waveOutOpen");
    *(void **)&g_wave.out_prepare = host_GetProcAddress(g_wave.library, "waveOutPrepareHeader");
    *(void **)&g_wave.out_unprepare = host_GetProcAddress(g_wave.library, "waveOutUnprepareHeader");
    *(void **)&g_wave.out_write = host_GetProcAddress(g_wave.library, "waveOutWrite");
    *(void **)&g_wave.out_reset = host_GetProcAddress(g_wave.library, "waveOutReset");
    *(void **)&g_wave.out_close = host_GetProcAddress(g_wave.library, "waveOutClose");
    if (!g_wave.out_open || !g_wave.out_prepare || !g_wave.out_unprepare || !g_wave.out_write || !g_wave.out_reset ||
        !g_wave.out_close)
        return 0;
    g_wave.event = host_CreateEventA(0, 0, 0, 0);
    if (g_wave.event == 0)
        return 0;
    g_wave.pcm16 = 0;
    int opened = wave_try(channels, 1, 0) || (channels == 2 && wave_try(2, 0, 0));
    if (!opened && channels == 2) {
        g_wave.pcm16 = 1;
        opened = wave_try(2, 0, 1);
    }
    if (!opened) {
        host_CloseHandle(g_wave.event);
        g_wave.event = 0;
        return 0;
    }
    g_wave.channels = channels;
    g_wave.next = 0;
    g_wave.pending_frames = 0;
    for (int i = 0; i < BUFFER_COUNT; i++)
        g_wave.queued[i] = 0;
    sink->name = "winmm";
    sink->channels = channels;
    sink->feed = port_audio_padded;
    sink->write = wave_write;
    sink->close = wave_close;
    return 1;
}

static int try_wasapi(unsigned channels, port_audio_sink *sink)
{
    if (open_wasapi(channels, sink))
        return 1;
    // a 5.1 request on a device that refuses it: stereo, folded down
    return channels == 6 && open_wasapi(2, sink);
}

static int try_winmm(unsigned channels, port_audio_sink *sink)
{
    if (open_winmm(channels, sink))
        return 1;
    // a 5.1 request on a device that refuses it: stereo, folded down
    return channels == 6 && open_winmm(2, sink);
}

int port_audio_host_open(const char *forced, unsigned channels, port_audio_sink *sink)
{
    if (forced != 0 && forced[0] != 0) {
        if (str_eq(forced, "wasapi"))
            return try_wasapi(channels, sink);
        if (str_eq(forced, "winmm"))
            return try_winmm(channels, sink);
        if (!str_eq(forced, "auto"))
            port_audio_log("port: audio: unknown ODST_AUDIO_BACKEND; trying wasapi then winmm\n");
    }
    return try_wasapi(channels, sink) || try_winmm(channels, sink);
}
