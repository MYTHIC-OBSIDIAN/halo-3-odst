// port/sdk/runtime/port_thread_policy.h: Centralized host threading, power/spin, and fast
// thread-identity policy (C & C++ compatible). Keeps mobile/ABI specifics out of kernel and
// renderer hot paths, mirroring port/sdk/d3d/vulkan_policy.h.
#ifndef PORT_THREAD_POLICY_H
#define PORT_THREAD_POLICY_H

// Mobile SoCs pay a steep thermal/battery penalty for user-mode busy-spinning (especially on
// ARM64 where YIELD is a NOP on most cores). Centralize all spin and worker-count defaults here.
#if defined(__ANDROID__)
#define PORT_THREAD_CONSERVE_POWER 1
#else
#define PORT_THREAD_CONSERVE_POWER 0
#endif

#if PORT_THREAD_CONSERVE_POWER
#define PORT_LOCK_ALLOW_USER_SPIN       0
#define PORT_RECORD_DRAW_SPINS          0u
#define PORT_RECORD_WORKER_SPINS        0u
#define PORT_MIRROR_COPY_WORKER_SPINS   0
#define PORT_MIRROR_COPY_CALLER_SPINS   0
#define PORT_MIRROR_COPY_DEFAULT_THREADS 2
#else
#define PORT_LOCK_ALLOW_USER_SPIN       1
#define PORT_RECORD_DRAW_SPINS          256u
#define PORT_RECORD_WORKER_SPINS        2048u
#define PORT_MIRROR_COPY_WORKER_SPINS   256
#define PORT_MIRROR_COPY_CALLER_SPINS   64
#define PORT_MIRROR_COPY_DEFAULT_THREADS 4
#endif

// Android API 28 compiles with -femulated-tls, turning every __thread / thread_local access into
// __emutls_get_address() -> pthread_getspecific(). On ARM64, TPIDR_EL0 is a 1-cycle non-zero
// per-thread hardware register available on every API level.
#if defined(__ANDROID__) && defined(__aarch64__)
#define PORT_EMULATED_TLS          1
#define PORT_HAS_FAST_THREAD_TOKEN 1
#else
#define PORT_EMULATED_TLS          0
#define PORT_HAS_FAST_THREAD_TOKEN 0
#endif

#if PORT_HAS_FAST_THREAD_TOKEN
#include <stdint.h>
static inline uintptr_t port_fast_thread_token(void)
{
    uintptr_t tp;
    __asm__ volatile("mrs %0, tpidr_el0" : "=r"(tp));
    return tp;
}
#endif

#endif /* PORT_THREAD_POLICY_H */
