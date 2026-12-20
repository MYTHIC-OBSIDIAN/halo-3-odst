#ifndef MULTITHREADING_THREADS_EXTERNS_H
#define MULTITHREADING_THREADS_EXTERNS_H
#include "game/player_control_globals.h"

#include <xtl.h>
#include "multithreading/thread_tls.h"
#include "multithreading/synchronized_value.h"
struct s_thread_assert_arguments {
    const char *statement;
    const char *file;
    long line;
    bool fatal;
};

struct s_thread_name_info {
    unsigned long type;
    const char *name;
    unsigned long thread_id;
    unsigned long flags;
};

struct s_thread_exception_record {
    c_synchronized_long state;
    unsigned long thread_id;
    CONTEXT context;
    unsigned long exception_code;
    unsigned long exception_flags;
    void *exception_address;
    unsigned long parameter_count;
    ULONG_PTR parameters[4];
};


extern "C" { extern unsigned long g_first_exception_tick_count; }
extern c_synchronized_long g_first_exception_flag;
extern s_thread_exception_record g_main_crash_data;
extern __declspec(thread) s_thread_assert_arguments g_thread_assert_arguments;
extern __declspec(thread) bool g_thread_assert_triggered;

extern "C" {
void rasterizer_device_prepare_thread_release(D3DDevice *device);
}

#if defined(__ANDROID__) && defined(__aarch64__)
#ifndef PORT_FAST_THREAD_INDEX_SLOT_DEFINED
#define PORT_FAST_THREAD_INDEX_SLOT_DEFINED
struct port_fast_thread_index_slot {
    unsigned long long tp;
    int index;
};
extern "C" port_fast_thread_index_slot g_port_fast_thread_index[64];
#endif
#endif

static __forceinline void set_current_thread_index(long thread_index)
{
    g_registered_thread_index = thread_index;
#if defined(__ANDROID__) && defined(__aarch64__)
    unsigned long long tp;
    __asm__ volatile("mrs %0, tpidr_el0" : "=r"(tp));
    port_fast_thread_index_slot &slot = g_port_fast_thread_index[(tp >> 6) & 63u];
    __atomic_store_n(&slot.index, (int)thread_index, __ATOMIC_RELAXED);
    __atomic_store_n(&slot.tp, tp, __ATOMIC_RELEASE);
#endif
}

#endif // MULTITHREADING_THREADS_EXTERNS_H
