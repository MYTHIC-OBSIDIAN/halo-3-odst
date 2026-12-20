// Four-byte addresses in runtime tag/cache records. The physical and cached Xbox
// windows retain their retail addresses. The band above the game heap names
// registered host storage, including private copies produced by the tag walker.
#ifndef PORT_TAG_ADDRESS_H
#define PORT_TAG_ADDRESS_H

#include "../runtime/port_abi.h"

#define PORT_TAG_VIEW_START 0xf8000000u
#define PORT_TAG_VIEW_END   0xffff0000u
#define PORT_TAG_PAGE_SHIFT 16u
#define PORT_TAG_PAGE_SIZE  (1u << PORT_TAG_PAGE_SHIFT)
#define PORT_TAG_PAGE_COUNT (1u << (32u - PORT_TAG_PAGE_SHIFT))

#ifdef HALO3_64BIT
#ifdef __cplusplus
extern "C" {
#endif
extern __UINTPTR_TYPE__ port_tag_pages[PORT_TAG_PAGE_COUNT];
extern __UINTPTR_TYPE__ port_tag_deltas[PORT_TAG_PAGE_COUNT];
extern unsigned int port_tag_map_seq;
unsigned int PORT_MS_ABI port_tag_address_of(const void *pointer);
unsigned int port_tag_map(const void *base, __SIZE_TYPE__ size);
unsigned int port_guest_map(const void *base, __SIZE_TYPE__ size, unsigned int guest, unsigned int alignment);
unsigned int port_guest_lookup(const void *pointer);
unsigned int port_guest_next_range(unsigned int from, __UINTPTR_TYPE__ *host, unsigned int *length);
void port_tag_unmap(unsigned int address, __SIZE_TYPE__ size);
#ifdef __cplusplus
}
#endif

static __inline__
#if defined(__GNUC__) || defined(__clang__)
__attribute__((always_inline))
#endif
void *port_tag_decode(unsigned int value)
{
    __UINTPTR_TYPE__ delta = __atomic_load_n(&port_tag_deltas[value >> PORT_TAG_PAGE_SHIFT], __ATOMIC_RELAXED);
    return (void *)(delta + (__UINTPTR_TYPE__)value);
}

static inline unsigned int port_tag_encode(const void *pointer)
{
    if (!pointer)
        return 0;
    return port_tag_address_of(pointer);
}
#else
static inline void *port_tag_decode(unsigned int value) { return (void *)(__UINTPTR_TYPE__)value; }
static inline unsigned int port_tag_encode(const void *pointer) { return (unsigned int)(__UINTPTR_TYPE__)pointer; }
#endif
#endif
