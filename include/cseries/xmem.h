#ifndef CSERIES_XMEM_H
#define CSERIES_XMEM_H
#include <stddef.h>
extern "C" {
void *XMemCpy(void *destination, const void *source, size_t size);
void *XMemSet(void *destination, int value, size_t size);
}
#if defined(HALO3_64BIT) && !defined(PORT_XMEM_IMPL)
#define XMemCpy(dst, src, sz) __builtin_memcpy((dst), (src), (sz))
#define XMemSet(dst, val, sz) __builtin_memset((dst), (val), (sz))
#endif
#endif
