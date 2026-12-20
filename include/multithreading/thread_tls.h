#ifndef MULTITHREADING_THREAD_TLS_H
#define MULTITHREADING_THREAD_TLS_H

#include "memory/tls_data_arrays.h"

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

static __forceinline long get_current_thread_index()
{
#if defined(__ANDROID__) && defined(__aarch64__)
    unsigned long long tp;
    __asm__ volatile("mrs %0, tpidr_el0" : "=r"(tp));
    const unsigned int idx = (unsigned int)((tp >> 6) & 63u);
    if (__builtin_expect(__atomic_load_n(&g_port_fast_thread_index[idx].tp, __ATOMIC_ACQUIRE) == tp, 1))
        return (long)__atomic_load_n(&g_port_fast_thread_index[idx].index, __ATOMIC_RELAXED);
#endif
    return g_registered_thread_index;
}

#endif // MULTITHREADING_THREAD_TLS_H
