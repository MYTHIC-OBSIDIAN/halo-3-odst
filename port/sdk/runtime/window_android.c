#include "platform_android.h"
#include "port_runtime.h"
#include "port_window.h"
#include "../input/port_input.h"

#include <dlfcn.h>
#include <pthread.h>
#include <stdint.h>
#include <sys/syscall.h>
#include <time.h>
#include <unistd.h>

static pthread_mutex_t g_window_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t g_window_ready = PTHREAD_COND_INITIALIZER;
static pthread_mutex_t g_input_lock = PTHREAD_MUTEX_INITIALIZER;
static ANativeWindow *g_window;
static unsigned long g_revision;
static unsigned int g_clock_seq;
// The presenter owns a second reference from surface creation through vkDestroySurfaceKHR.
static ANativeWindow *g_render_window;
static int g_retiring;
static int g_resumed;
static int g_ended;
static int g_focused;
static long long g_suspended_at;
static long long g_suspended_ticks;
static int active(void);

// Dynamic Android NDK APIs resolved at runtime via dlsym (works on all API levels >= minSdk).
typedef struct APerformanceHintManager APerformanceHintManager;
typedef struct APerformanceHintSession APerformanceHintSession;
typedef int32_t (*pfn_set_frame_rate)(ANativeWindow *, float, int8_t);
typedef int32_t (*pfn_set_frame_rate_strategy)(ANativeWindow *, float, int8_t, int8_t);
typedef APerformanceHintManager *(*pfn_adpf_get_manager)(void);
typedef APerformanceHintSession *(*pfn_adpf_create_session)(APerformanceHintManager *, const int32_t *, size_t, int64_t);
typedef int (*pfn_adpf_update_target)(APerformanceHintSession *, int64_t);
typedef int (*pfn_adpf_report_actual)(APerformanceHintSession *, int64_t);
typedef int (*pfn_adpf_set_threads)(APerformanceHintSession *, const int32_t *, size_t);
typedef void (*pfn_adpf_close_session)(APerformanceHintSession *);

static pthread_once_t g_android_perf_once = PTHREAD_ONCE_INIT;
static pfn_set_frame_rate g_fn_set_frame_rate;
static pfn_set_frame_rate_strategy g_fn_set_frame_rate_strategy;
__attribute__((weak)) void port_android_update_display_fps(unsigned long fps_cap);
static pfn_adpf_get_manager g_fn_adpf_get_manager;
static pfn_adpf_create_session g_fn_adpf_create_session;
static pfn_adpf_update_target g_fn_adpf_update_target;
static pfn_adpf_report_actual g_fn_adpf_report_actual;
static pfn_adpf_set_threads g_fn_adpf_set_threads;
static pfn_adpf_close_session g_fn_adpf_close_session;
static APerformanceHintManager *g_adpf_manager;

static pthread_mutex_t g_adpf_lock = PTHREAD_MUTEX_INITIALIZER;
static APerformanceHintSession *g_adpf_session;
static int32_t g_adpf_tids[8];
static size_t g_adpf_tid_count;
static int g_adpf_tids_dirty;
static int64_t g_adpf_target_ns;
static int64_t g_adpf_last_present_ns;
static int64_t g_adpf_present_ema_ns;
static ANativeWindow *g_frame_rate_window;
static unsigned long g_frame_rate_fps = (unsigned long)-1;

static void android_perf_init(void)
{
    g_fn_set_frame_rate = (pfn_set_frame_rate)dlsym(RTLD_DEFAULT, "ANativeWindow_setFrameRate");
    g_fn_set_frame_rate_strategy =
        (pfn_set_frame_rate_strategy)dlsym(RTLD_DEFAULT, "ANativeWindow_setFrameRateWithChangeStrategy");
    g_fn_adpf_get_manager = (pfn_adpf_get_manager)dlsym(RTLD_DEFAULT, "APerformanceHint_getManager");
    g_fn_adpf_create_session = (pfn_adpf_create_session)dlsym(RTLD_DEFAULT, "APerformanceHint_createSession");
    g_fn_adpf_update_target = (pfn_adpf_update_target)dlsym(RTLD_DEFAULT, "APerformanceHint_updateTargetWorkDuration");
    g_fn_adpf_report_actual = (pfn_adpf_report_actual)dlsym(RTLD_DEFAULT, "APerformanceHint_reportActualWorkDuration");
    g_fn_adpf_set_threads = (pfn_adpf_set_threads)dlsym(RTLD_DEFAULT, "APerformanceHint_setThreads");
    g_fn_adpf_close_session = (pfn_adpf_close_session)dlsym(RTLD_DEFAULT, "APerformanceHint_closeSession");
    if (g_fn_adpf_get_manager && g_fn_adpf_create_session && g_fn_adpf_report_actual && g_fn_adpf_close_session)
        g_adpf_manager = g_fn_adpf_get_manager();
}

static void adpf_close_locked(void)
{
    if (g_adpf_session && g_fn_adpf_close_session) {
        g_fn_adpf_close_session(g_adpf_session);
        g_adpf_session = NULL;
        g_adpf_target_ns = 0;
    }
}

void port_android_adpf_register_thread(void)
{
    const int32_t tid = (int32_t)syscall(SYS_gettid);
    if (tid <= 0)
        return;
    pthread_mutex_lock(&g_adpf_lock);
    for (size_t i = 0; i < g_adpf_tid_count; i++) {
        if (g_adpf_tids[i] == tid) {
            pthread_mutex_unlock(&g_adpf_lock);
            return;
        }
    }
    if (g_adpf_tid_count < sizeof(g_adpf_tids) / sizeof(g_adpf_tids[0])) {
        g_adpf_tids[g_adpf_tid_count++] = tid;
        g_adpf_tids_dirty = 1;
    }
    pthread_mutex_unlock(&g_adpf_lock);
}

void port_android_frame_hint(int64_t work_duration_ns, unsigned long fps_cap)
{
    pthread_once(&g_android_perf_once, android_perf_init);
    if (g_fn_set_frame_rate || g_fn_set_frame_rate_strategy) {
        ANativeWindow *win = NULL;
        int need_set = 0;
        int rate_changed = 0;
        pthread_mutex_lock(&g_window_lock);
        if (active() && g_window && (g_window != g_frame_rate_window || fps_cap != g_frame_rate_fps)) {
            win = g_window;
            ANativeWindow_acquire(win);
            rate_changed = (fps_cap != g_frame_rate_fps);
            g_frame_rate_window = g_window;
            g_frame_rate_fps = fps_cap;
            need_set = 1;
        }
        pthread_mutex_unlock(&g_window_lock);
        if (need_set && win) {
            // Hint FIXED_SOURCE (1) + ALWAYS (1) for >= 60 Hz caps so SurfaceFlinger locks exact
            // 60/90/120 Hz pacing instead of beating 60 FPS against a 120 Hz VSync; never lock
            // SurfaceFlinger to 30 Hz (drops to 15 FPS on any 1 ms overrun on 30 FPS handhelds).
            const float rate = fps_cap >= 60 ? (float)fps_cap : 0.0f;
            const int8_t compat = fps_cap >= 60 ? 1 : 0;   // FIXED_SOURCE vs DEFAULT
            const int8_t strategy = fps_cap >= 60 ? 1 : 0; // ALWAYS vs ONLY_IF_SEAMLESS
            if (g_fn_set_frame_rate_strategy)
                g_fn_set_frame_rate_strategy(win, rate, compat, strategy);
            else if (g_fn_set_frame_rate)
                g_fn_set_frame_rate(win, rate, compat);
            ANativeWindow_release(win);
            if (rate_changed && port_android_update_display_fps)
                port_android_update_display_fps(fps_cap);
        }
    }
    if (!g_adpf_manager || work_duration_ns <= 0)
        return;
    // Track actual present cadence so if OEM thermal control clamps a 120 Hz display down to
    // 60 Hz while fps_cap > 60, ADPF stops chasing an impossible 8.33 ms deadline (which
    // otherwise creates a thermal runaway loop).
    struct timespec now_ts;
    clock_gettime(CLOCK_MONOTONIC, &now_ts);
    const int64_t now_ns = (int64_t)now_ts.tv_sec * 1000000000LL + (int64_t)now_ts.tv_nsec;
    if (g_adpf_last_present_ns > 0) {
        const int64_t dt_ns = now_ns - g_adpf_last_present_ns;
        if (dt_ns > 1000000LL && dt_ns < 200000000LL) {
            g_adpf_present_ema_ns =
                g_adpf_present_ema_ns > 0 ? ((g_adpf_present_ema_ns * 7LL + dt_ns) / 8LL) : dt_ns;
        }
    }
    g_adpf_last_present_ns = now_ns;
    int64_t target_ns = fps_cap > 0 ? (1000000000LL / (int64_t)fps_cap) : 8333333LL;
    if (target_ns < 16666667LL && g_adpf_present_ema_ns >= 15000000LL && work_duration_ns < 12000000LL)
        target_ns = 16666667LL;
    if (work_duration_ns > 250000000LL)
        work_duration_ns = 250000000LL;
    pthread_mutex_lock(&g_adpf_lock);
    if (g_adpf_tid_count > 0) {
        if (!g_adpf_session) {
            g_adpf_session = g_fn_adpf_create_session(g_adpf_manager, g_adpf_tids, g_adpf_tid_count, target_ns);
            g_adpf_target_ns = target_ns;
            g_adpf_tids_dirty = 0;
        } else if (g_adpf_tids_dirty) {
            if (g_fn_adpf_set_threads) {
                g_fn_adpf_set_threads(g_adpf_session, g_adpf_tids, g_adpf_tid_count);
            } else {
                adpf_close_locked();
                g_adpf_session = g_fn_adpf_create_session(g_adpf_manager, g_adpf_tids, g_adpf_tid_count, target_ns);
                g_adpf_target_ns = target_ns;
            }
            g_adpf_tids_dirty = 0;
        }
        if (g_adpf_session) {
            if (g_adpf_target_ns != target_ns && g_fn_adpf_update_target) {
                g_fn_adpf_update_target(g_adpf_session, target_ns);
                g_adpf_target_ns = target_ns;
            }
            g_fn_adpf_report_actual(g_adpf_session, work_duration_ns);
        }
    }
    pthread_mutex_unlock(&g_adpf_lock);
}

int PORT_MS_ABI QueryPerformanceCounter(long long *count);
void PORT_MS_ABI port_sleep_until_counter(long long counter);

int PORT_MS_ABI port_android_frame_counter(long long *count)
{
    long long raw;
    QueryPerformanceCounter(&raw);
    for (;;) {
        unsigned int s0 = __atomic_load_n(&g_clock_seq, __ATOMIC_ACQUIRE);
        if (s0 & 1u) continue;
        long long sat = __atomic_load_n(&g_suspended_at, __ATOMIC_RELAXED);
        long long stick = __atomic_load_n(&g_suspended_ticks, __ATOMIC_RELAXED);
        __atomic_thread_fence(__ATOMIC_ACQUIRE);
        if (__atomic_load_n(&g_clock_seq, __ATOMIC_RELAXED) == s0) {
            *count = (sat ? sat : raw) - stick;
            return 1;
        }
    }
}

void PORT_MS_ABI port_android_sleep_until_frame_counter(long long counter)
{
    if (counter <= 0)
        return;
    long long raw;
    QueryPerformanceCounter(&raw);
    long long sat = 0, stick = 0;
    for (;;) {
        unsigned int s0 = __atomic_load_n(&g_clock_seq, __ATOMIC_ACQUIRE);
        if (s0 & 1u) continue;
        sat = __atomic_load_n(&g_suspended_at, __ATOMIC_RELAXED);
        stick = __atomic_load_n(&g_suspended_ticks, __ATOMIC_RELAXED);
        __atomic_thread_fence(__ATOMIC_ACQUIRE);
        if (__atomic_load_n(&g_clock_seq, __ATOMIC_RELAXED) == s0)
            break;
    }
    const long long frame_now = (sat ? sat : raw) - stick;
    if (counter <= frame_now)
        return;
    // Translate the suspend-adjusted frame deadline back to raw CLOCK_MONOTONIC space
    // so port_sleep_until_counter() actually sleeps instead of returning immediately
    // whenever g_suspended_ticks > frame_period (which happens on every Android boot).
    port_sleep_until_counter(raw + (counter - frame_now));
}

void port_window_input_lock(void) { pthread_mutex_lock(&g_input_lock); }
void port_window_input_unlock(void) { pthread_mutex_unlock(&g_input_lock); }

static void release_input(void)
{
    port_window_input_lock();
    port_input_release_all();
    port_window_input_unlock();
    port_input_hardware_shutdown();
}

static int active(void)
{
    return g_window && g_focused && g_resumed && !g_ended;
}

static void availability_changed(void)
{
    int foreground = active();
    if (!foreground) {
        pthread_mutex_lock(&g_adpf_lock);
        adpf_close_locked();
        pthread_mutex_unlock(&g_adpf_lock);
        if (!g_suspended_at) {
            long long now;
            QueryPerformanceCounter(&now);
            __atomic_fetch_add(&g_clock_seq, 1u, __ATOMIC_ACQ_REL);
            __atomic_store_n(&g_suspended_at, now, __ATOMIC_RELAXED);
            __atomic_fetch_add(&g_clock_seq, 1u, __ATOMIC_RELEASE);
        }
        if (g_render_window) g_retiring = 1;
    } else if (g_suspended_at) {
        long long now;
        QueryPerformanceCounter(&now);
        __atomic_fetch_add(&g_clock_seq, 1u, __ATOMIC_ACQ_REL);
        __atomic_store_n(&g_suspended_ticks, g_suspended_ticks + (now - g_suspended_at), __ATOMIC_RELAXED);
        __atomic_store_n(&g_suspended_at, 0, __ATOMIC_RELAXED);
        __atomic_fetch_add(&g_clock_seq, 1u, __ATOMIC_RELEASE);
    }
    port_android_audio_set_active(foreground);
    pthread_cond_broadcast(&g_window_ready);
}

void port_android_window_set(ANativeWindow *window)
{
    pthread_mutex_lock(&g_window_lock);
    if (window && !g_ended && g_window != window) {
        ANativeWindow_acquire(window);
        if (g_window) {
            g_retiring = g_render_window != NULL;
            ANativeWindow_release(g_window);
        }
        g_window = window;
        g_revision++;
        availability_changed();
    }
    pthread_mutex_unlock(&g_window_lock);
}

ANativeWindow *port_android_render_window(void)
{
    pthread_mutex_lock(&g_window_lock);
    ANativeWindow *window = active() && !g_retiring ? g_window : NULL;
    if (window && !g_render_window) {
        ANativeWindow_acquire(window);
        g_render_window = window;
    }
    pthread_mutex_unlock(&g_window_lock);
    return window;
}

int port_android_surface_retiring(void)
{
    pthread_mutex_lock(&g_window_lock);
    int retiring = g_retiring;
    pthread_mutex_unlock(&g_window_lock);
    return retiring;
}

void port_android_surface_released(void)
{
    pthread_mutex_lock(&g_window_lock);
    if (g_render_window) ANativeWindow_release(g_render_window);
    g_render_window = NULL;
    g_retiring = 0;
    pthread_cond_broadcast(&g_window_ready);
    pthread_mutex_unlock(&g_window_lock);
}

void port_android_window_terminate(void)
{
    struct timespec deadline;
    clock_gettime(CLOCK_MONOTONIC, &deadline);
    deadline.tv_sec += 2;

    pthread_mutex_lock(&g_window_lock);
    ANativeWindow *old = g_window;
    g_window = NULL;
    g_revision++;
    g_retiring = g_render_window != NULL;
    availability_changed();
    if (g_retiring) {
        pthread_mutex_unlock(&g_window_lock);
        port_android_gpu_request_retirement();
        pthread_mutex_lock(&g_window_lock);
        while (g_retiring) {
            if (pthread_cond_timedwait_monotonic_np(&g_window_ready, &g_window_lock, &deadline) != 0) {
                // A wedged driver cannot block NativeActivity forever. The render reference
                // stays pinned and must be retired before any new surface can be attached.
                port_write_error("port: Android surface retirement timed out\n");
                break;
            }
        }
    }
    if (old) ANativeWindow_release(old);
    pthread_mutex_unlock(&g_window_lock);
}

void port_android_window_resumed(int resumed)
{
    pthread_mutex_lock(&g_window_lock);
    g_resumed = resumed;
    availability_changed();
    pthread_mutex_unlock(&g_window_lock);
    if (!resumed) release_input();
}

void port_android_window_wait(int presenter)
{
    pthread_mutex_lock(&g_window_lock);
    while (!g_ended) {
        if (presenter && g_retiring) {
            pthread_mutex_unlock(&g_window_lock);
            port_android_gpu_retire_surface();
            pthread_mutex_lock(&g_window_lock);
        } else if (active() || (!presenter && g_render_window)) {
            break;
        } else {
            pthread_cond_wait(&g_window_ready, &g_window_lock);
        }
    }
    pthread_mutex_unlock(&g_window_lock);
}

void port_android_window_resize(void)
{
    pthread_mutex_lock(&g_window_lock);
    g_revision++;
    pthread_mutex_unlock(&g_window_lock);
}

void port_android_window_focus(int focused)
{
    pthread_mutex_lock(&g_window_lock);
    g_focused = focused;
    availability_changed();
    pthread_mutex_unlock(&g_window_lock);
    if (!focused) release_input();
}

int port_window_system(void) { return PORT_WINDOW_SYSTEM_ANDROID; }
void *port_window_native_display(void) { return 0; }
int port_window_has_viewporter(void) { return 0; }

int port_window_open(const char *title, unsigned int width, unsigned int height)
{
    (void)title;
    (void)width;
    (void)height;
    pthread_mutex_lock(&g_window_lock);
    while (g_window == 0 && !g_ended)
        pthread_cond_wait(&g_window_ready, &g_window_lock);
    int ok = g_window != 0 && !g_ended;
    pthread_mutex_unlock(&g_window_lock);
    if (!ok)
        return 0;
    port_window_input_lock();
    port_input_keyboard_attach(1);
    port_window_input_unlock();
    return 1;
}

__UINTPTR_TYPE__ port_window_native_window(void)
{
    pthread_mutex_lock(&g_window_lock);
    __UINTPTR_TYPE__ window = (__UINTPTR_TYPE__)g_window;
    pthread_mutex_unlock(&g_window_lock);
    return window;
}

void port_window_extent(unsigned int *width, unsigned int *height, unsigned long *revision)
{
    if (!width && !height) {
        if (revision)
            *revision = __atomic_load_n(&g_revision, __ATOMIC_ACQUIRE);
        return;
    }
    pthread_mutex_lock(&g_window_lock);
    int w = g_window && !g_ended ? ANativeWindow_getWidth(g_window) : 0;
    int h = g_window && !g_ended ? ANativeWindow_getHeight(g_window) : 0;
    if (width)
        *width = w > 0 ? (unsigned int)w : 0;
    if (height)
        *height = h > 0 ? (unsigned int)h : 0;
    if (revision)
        *revision = __atomic_load_n(&g_revision, __ATOMIC_RELAXED);
    pthread_mutex_unlock(&g_window_lock);
}

int port_window_pump(void)
{
    pthread_mutex_lock(&g_window_lock);
    int live = !g_ended;
    pthread_mutex_unlock(&g_window_lock);
    return live;
}

int port_window_key_code(__UINTPTR_TYPE__ host_key, __INTPTR_TYPE__ host_flags)
{
    (void)host_key;
    (void)host_flags;
    return 0;
}

int port_window_is_focused(void)
{
    pthread_mutex_lock(&g_window_lock);
    int focused = g_focused && !g_ended;
    pthread_mutex_unlock(&g_window_lock);
    return focused;
}

void port_android_window_end(void)
{
    pthread_mutex_lock(&g_window_lock);
    g_ended = 1;
    availability_changed();
    pthread_mutex_unlock(&g_window_lock);
}

void port_window_close(void)
{
    port_android_window_end();
    pthread_mutex_lock(&g_window_lock);
    if (g_window) ANativeWindow_release(g_window);
    g_window = NULL;
    pthread_mutex_unlock(&g_window_lock);
    port_window_input_lock();
    port_input_keyboard_attach(0);
    port_window_input_unlock();
}

// The NativeActivity looper dispatches input independently of the game threads.
void port_window_poll_input(void) {}
void port_window_cursor_mode_changed(void) {}
