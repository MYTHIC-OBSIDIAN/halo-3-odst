#ifndef PORT_PLATFORM_ANDROID_H
#define PORT_PLATFORM_ANDROID_H

#include <android/input.h>
#include <android/native_window.h>

#ifdef __cplusplus
extern "C" {
#endif

const char *port_android_files_directory(void);
const char *port_android_content_directory(void);
void port_android_window_set(ANativeWindow *window);
void port_android_window_terminate(void);
void port_android_window_resize(void);
void port_android_window_resumed(int resumed);
void port_android_window_end(void);
void port_android_window_wait(int presenter);
ANativeWindow *port_android_render_window(void);
int port_android_surface_retiring(void);
void port_android_surface_released(void);
void port_android_gpu_retire_surface(void);
void port_android_gpu_request_retirement(void);
void port_android_audio_set_active(int active);
void port_android_window_focus(int focused);
void port_window_input_lock(void);
void port_window_input_unlock(void);
int32_t port_android_input(AInputEvent *event);
void port_android_adpf_register_thread(void);
void port_android_frame_hint(int64_t work_duration_ns, unsigned long fps_cap);

#ifdef __cplusplus
}
#endif

#endif
