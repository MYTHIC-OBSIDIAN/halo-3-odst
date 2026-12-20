#include "platform_android.h"
#include "config_host.h"
#include "../online/live_android.h"
#include "../kernel/storage_host.h"
#include "port_config.h"
#include "port_runtime.h"
#include "port_window.h"

#include <android/asset_manager.h>
#include <android/asset_manager_jni.h>
#include <stdbool.h>
#include <android/log.h>
#include <android/window.h>
#include <android_native_app_glue.h>
#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/system_properties.h>
#include <unistd.h>
#include <unwind.h>

int PORT_MS_ABI main(void);

const port_poisoned_datum port_poison_table[1] = { { 0, 0, 0 } };
const __SIZE_TYPE__ port_poison_count = 0;

static const char *g_files_directory;
static const char *g_content_directory;
static AAssetManager *g_assets;
static int g_started;

const char *port_android_files_directory(void) { return g_files_directory; }
const char *port_android_content_directory(void) { return g_content_directory; }

unsigned int port_android_read_asset(const char *name, void *buffer, unsigned int capacity)
{
    AAsset *asset = AAssetManager_open(g_assets, name, AASSET_MODE_BUFFER);
    if (!asset)
        return 0;
    const off64_t length = AAsset_getLength64(asset);
    const int read = length > 0 && length <= capacity ? AAsset_read(asset, buffer, (size_t)length) : 0;
    AAsset_close(asset);
    return read > 0 && read == length ? (unsigned int)read : 0;
}

int port_gpu_prewarm_pack(const char *pack, const char *cache_file, uint64_t stamp,
                                   bool (*progress)(void *, unsigned, unsigned), void *context);
int port_gpu_prewarm_pack_chunk(const char *pack, const char *cache_file, uint64_t stamp,
                                uint32_t chunk_begin, uint32_t chunk_size,
                                uint32_t prior_built, uint32_t prior_failures,
                                uint32_t *out_next, uint32_t *out_total,
                                uint32_t *out_built, uint32_t *out_failures,
                                bool (*progress)(void *, unsigned, unsigned), void *context);
const char *port_gpu_prewarm_last_error(void);

struct launcher_callback {
    JNIEnv *env;
    jobject listener;
    jmethodID method;
    bool canceled;
};

static bool launcher_progress(void *context, unsigned done, unsigned total)
{
    struct launcher_callback *cb = context;
    bool keep_going = (*cb->env)->CallBooleanMethod(cb->env, cb->listener, cb->method, (jint)done, (jint)total) &&
                      !(*cb->env)->ExceptionCheck(cb->env);
    if (!keep_going) cb->canceled = true;
    return keep_going;
}

// Called on the launcher's single file worker. The game owns separate globals in its :game process.
JNIEXPORT jint JNICALL Java_io_github_summers_1aaron_halo3odst_PipelinePrewarm_compile(
    JNIEnv *env, jclass type, jobject assets, jstring pack, jstring data, jstring content, jlong stamp, jobject listener)
{
    (void)type;
    jclass cls = (*env)->GetObjectClass(env, listener);
    struct launcher_callback cb = { env, listener, cls ? (*env)->GetMethodID(env, cls, "progress", "(II)Z") : NULL, false };
    if (!cb.method) return 0;
    const char *path = (*env)->GetStringUTFChars(env, pack, NULL);
    if (!path) return 0;
    g_files_directory = (*env)->GetStringUTFChars(env, data, NULL);
    if (g_files_directory) g_content_directory = (*env)->GetStringUTFChars(env, content, NULL);
    int result = 0;
    if (g_content_directory) {
        g_assets = AAssetManager_fromJava(env, assets);
        if (g_assets) result = port_gpu_prewarm_pack(path, NULL, (uint64_t)stamp, launcher_progress, &cb);
        g_assets = NULL;
        (*env)->ReleaseStringUTFChars(env, content, g_content_directory);
        g_content_directory = NULL;
    }
    if (g_files_directory) (*env)->ReleaseStringUTFChars(env, data, g_files_directory);
    g_files_directory = NULL;
    (*env)->ReleaseStringUTFChars(env, pack, path);
    if (result == 0 && !cb.canceled && !(*env)->ExceptionCheck(env)) {
        const char *detail = port_gpu_prewarm_last_error();
        if (detail && *detail)
            (*env)->ThrowNew(env, (*env)->FindClass(env, "java/io/IOException"), detail);
    }
    return result;
}

// Single-chunk prewarm called inside the isolated :prewarm process.
// out[0]=nextBegin, out[1]=total, out[2]=built, out[3]=failures.
// Returns: 0=error/canceled, 1=finished, 2=empty, 3=more chunks remain.
JNIEXPORT jint JNICALL Java_io_github_summers_1aaron_halo3odst_PipelinePrewarm_compileChunk(
    JNIEnv *env, jclass type, jobject assets, jstring pack, jstring data, jstring content, jlong stamp,
    jint chunk_begin, jint chunk_size, jint prior_built, jint prior_failures, jintArray out, jobject listener)
{
    (void)type;
    jclass cls = (*env)->GetObjectClass(env, listener);
    struct launcher_callback cb = { env, listener, cls ? (*env)->GetMethodID(env, cls, "progress", "(II)Z") : NULL, false };
    if (!cb.method) return 0;
    const char *path = (*env)->GetStringUTFChars(env, pack, NULL);
    if (!path) return 0;
    g_files_directory = (*env)->GetStringUTFChars(env, data, NULL);
    if (g_files_directory) g_content_directory = (*env)->GetStringUTFChars(env, content, NULL);
    int result = 0;
    uint32_t next_begin = (uint32_t)chunk_begin, total = 0, built = 0, failures = 0;
    if (g_content_directory) {
        g_assets = AAssetManager_fromJava(env, assets);
        if (g_assets)
            result = port_gpu_prewarm_pack_chunk(
                path, NULL, (uint64_t)stamp,
                (uint32_t)chunk_begin, (uint32_t)chunk_size,
                (uint32_t)prior_built, (uint32_t)prior_failures,
                &next_begin, &total, &built, &failures,
                launcher_progress, &cb);
        g_assets = NULL;
        (*env)->ReleaseStringUTFChars(env, content, g_content_directory);
        g_content_directory = NULL;
    }
    if (g_files_directory) (*env)->ReleaseStringUTFChars(env, data, g_files_directory);
    g_files_directory = NULL;
    (*env)->ReleaseStringUTFChars(env, pack, path);
    if (out && (*env)->GetArrayLength(env, out) >= 4) {
        jint vals[4] = { (jint)next_begin, (jint)total, (jint)built, (jint)failures };
        (*env)->SetIntArrayRegion(env, out, 0, 4, vals);
    }
    if (result == 0 && !cb.canceled && !(*env)->ExceptionCheck(env)) {
        const char *detail = port_gpu_prewarm_last_error();
        if (detail && *detail)
            (*env)->ThrowNew(env, (*env)->FindClass(env, "java/io/IOException"), detail);
    }
    return result;
}

void PORT_MS_ABI port_write_error(const char *text)
{
    __android_log_write(ANDROID_LOG_INFO, "Halo3ODST", text);
}

struct bt_state {
    uintptr_t frames[24];
    int count;
};

static _Unwind_Reason_Code bt_step(struct _Unwind_Context *ctx, void *arg)
{
    struct bt_state *s = (struct bt_state *)arg;
    uintptr_t pc = _Unwind_GetIP(ctx);
    if (pc && s->count < 24) s->frames[s->count++] = pc;
    return s->count < 24 ? _URC_NO_REASON : _URC_END_OF_STACK;
}

void PORT_MS_ABI port_log_backtrace(void)
{
    struct bt_state s = { { 0 }, 0 };
    _Unwind_Backtrace(bt_step, &s);
    for (int i = 0; i < s.count; ++i) {
        Dl_info info;
        char line[256];
        if (dladdr((void *)s.frames[i], &info) && info.dli_fbase) {
            unsigned long off = (unsigned long)(s.frames[i] - (uintptr_t)info.dli_fbase);
            snprintf(line, sizeof(line), "port: bt #%02d: %s+0x%lx (%s)\n",
                     i, info.dli_fname ? info.dli_fname : "?", off,
                     info.dli_sname ? info.dli_sname : "?");
        } else {
            snprintf(line, sizeof(line), "port: bt #%02d: 0x%lx\n", i, (unsigned long)s.frames[i]);
        }
        __android_log_write(ANDROID_LOG_INFO, "Halo3ODST", line);
    }
}

void PORT_MS_ABI port_exit(int code)
{
    if (code == 0) port_android_window_end();
    _exit(code);
}

void PORT_MS_ABI port_run_atexit(void) {}

static void import_debug_property(const char *property, const char *variable)
{
    char value[PROP_VALUE_MAX];
    if (__system_property_get(property, value) > 0)
        setenv(variable, value, 0);
}

static void *run_game(void *unused)
{
    (void)unused;
    import_debug_property("debug.odst.frame_stats", "ODST_FRAME_STATS");
    import_debug_property("debug.odst.frame_trace", "ODST_FRAME_TRACE");
    import_debug_property("debug.odst.gpu_pass_trace", "ODST_GPU_PASS_TRACE");
    import_debug_property("debug.odst.no_bc", "ODST_VULKAN_NO_BC");
    import_debug_property("debug.odst.live_log", "ODST_LIVE_LOG");
    import_debug_property("debug.odst.debug_output", "PORT_DEBUG_OUTPUT");
    import_debug_property("debug.odst.bink_trace", "ODST_BINK_TRACE");
    import_debug_property("debug.odst.skip_intro", "ODST_SKIP_INTRO");
    port_config_init();
    port_write_error("port: entering Android game main\n");
    const int result = main();
    port_android_window_end();
    port_exit_flush();
    exit(result);
}

static int32_t input_event(struct android_app *app, AInputEvent *event)
{
    (void)app;
    return port_android_input(event);
}

static void read_display_mode(ANativeActivity *activity);

static void app_command(struct android_app *app, int32_t command)
{
    switch (command) {
    case APP_CMD_INIT_WINDOW:
        // Storage may be unmounted between the launcher's readiness check and the first window.
        if (!g_content_directory || access(g_content_directory, R_OK) != 0) {
            port_write_error("port: Android game storage is unavailable\n");
            ANativeActivity_finish(app->activity);
            break;
        }
        read_display_mode(app->activity);
        port_android_window_set(app->window);
        if (!g_started) {
            pthread_t thread;
            if (pthread_create(&thread, 0, run_game, 0) != 0) {
                port_write_error("port: cannot start Android game thread\n");
                port_window_close();
                ANativeActivity_finish(app->activity);
                break;
            }
            pthread_detach(thread);
            g_started = 1;
        }
        break;
    case APP_CMD_CONFIG_CHANGED:
        read_display_mode(app->activity);
        port_android_window_resize();
        break;
    case APP_CMD_WINDOW_RESIZED:
    case APP_CMD_CONTENT_RECT_CHANGED:
        port_android_window_resize();
        break;
    case APP_CMD_GAINED_FOCUS:
        port_android_window_focus(1);
        break;
    case APP_CMD_RESUME:
        port_android_window_resumed(1);
        break;
    case APP_CMD_PAUSE:
        port_android_window_resumed(0);
        break;
    case APP_CMD_LOST_FOCUS:
        port_android_window_focus(0);
        break;
    case APP_CMD_TERM_WINDOW:
        port_android_window_terminate();
        break;
    case APP_CMD_DESTROY:
        port_android_window_end();
        break;
    default:
        break;
    }
}

static uint64_t g_physical_mode;
static pthread_mutex_t g_activity_lock = PTHREAD_MUTEX_INITIALIZER;
static ANativeActivity *g_native_activity;

void port_android_update_display_fps(unsigned long fps_cap)
{
    pthread_mutex_lock(&g_activity_lock);
    ANativeActivity *activity = g_native_activity;
    if (!activity || !activity->vm || !activity->clazz) {
        pthread_mutex_unlock(&g_activity_lock);
        return;
    }
    JNIEnv *env = NULL;
    jint status = (*activity->vm)->GetEnv(activity->vm, (void **)&env, JNI_VERSION_1_6);
    if (status == JNI_EDETACHED) {
        if ((*activity->vm)->AttachCurrentThread(activity->vm, &env, NULL) != JNI_OK) {
            pthread_mutex_unlock(&g_activity_lock);
            return;
        }
    } else if (status != JNI_OK) {
        pthread_mutex_unlock(&g_activity_lock);
        return;
    }
    jclass cls = (*env)->GetObjectClass(env, activity->clazz);
    jmethodID method = cls ? (*env)->GetMethodID(env, cls, "updateTargetFpsCap", "(I)V") : NULL;
    if (method)
        (*env)->CallVoidMethod(env, activity->clazz, method, (jint)fps_cap);
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    if (cls) (*env)->DeleteLocalRef(env, cls);
    if (status == JNI_EDETACHED) (*activity->vm)->DetachCurrentThread(activity->vm);
    pthread_mutex_unlock(&g_activity_lock);
}

static void read_display_mode(ANativeActivity *activity)
{
    JNIEnv *env = NULL;
    jint status = (*activity->vm)->GetEnv(activity->vm, (void **)&env, JNI_VERSION_1_6);
    if (status == JNI_EDETACHED) {
        if ((*activity->vm)->AttachCurrentThread(activity->vm, &env, NULL) != JNI_OK) return;
    } else if (status != JNI_OK) return;
    jclass cls = (*env)->GetObjectClass(env, activity->clazz);
    jmethodID method = cls ? (*env)->GetMethodID(env, cls, "physicalDisplaySize", "()J") : NULL;
    jlong size = method ? (*env)->CallLongMethod(env, activity->clazz, method) : 0;
    if ((*env)->ExceptionCheck(env)) (*env)->ExceptionClear(env);
    else __atomic_store_n(&g_physical_mode, (uint64_t)size, __ATOMIC_RELEASE);
    if (cls) (*env)->DeleteLocalRef(env, cls);
    if (status == JNI_EDETACHED) (*activity->vm)->DetachCurrentThread(activity->vm);
}

void port_config_host_display_mode(port_display_mode *mode)
{
    uint64_t size = __atomic_load_n(&g_physical_mode, __ATOMIC_ACQUIRE);
    mode->width = (unsigned)(size >> 32);
    mode->height = (unsigned)size;
    mode->hz = 0;
    if (!mode->width || !mode->height) port_window_extent(&mode->width, &mode->height, 0);
}

void android_main(struct android_app *app)
{
    port_install_crash_handler();
    port_protect_poisoned_data();
    ANativeActivity_setWindowFlags(app->activity, AWINDOW_FLAG_KEEP_SCREEN_ON, 0);
    g_files_directory = app->activity->internalDataPath;
    g_content_directory = app->activity->externalDataPath;
    g_assets = app->activity->assetManager;
    pthread_mutex_lock(&g_activity_lock);
    g_native_activity = app->activity;
    pthread_mutex_unlock(&g_activity_lock);
    live_android_init(app->activity);
    app->onAppCmd = app_command;
    app->onInputEvent = input_event;
    while (!app->destroyRequested) {
        struct android_poll_source *source = 0;
        int result = ALooper_pollOnce(-1, 0, 0, (void **)&source);
        if (source)
            source->process(app, source);
        if (result == ALOOPER_POLL_ERROR)
            break;
    }
    pthread_mutex_lock(&g_activity_lock);
    g_native_activity = NULL;
    pthread_mutex_unlock(&g_activity_lock);
    if (!app->destroyRequested) port_android_window_end();
    if (g_started) {
        // The frame pump flushes game state and shuts the device down on quit.
        // Bound the framework's destroy callback if the title is stalled in I/O.
        sleep(2);
        _exit(0);
    }
}
