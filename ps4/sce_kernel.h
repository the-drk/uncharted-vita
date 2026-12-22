/*
 * The PS4 kernel calls the platform layer uses. Declarations only, taken from the names mw3-recomp's
 * runtime/ps4/guest_memory_ps4.cpp and platform_ps4.cpp call (MW3, GPL-3.0-only), plus the timing and
 * sleep calls this layer needs. Each one is marked with whether it has been run on a console yet.
 *
 * The OpenOrbis toolchain provides the real symbols. Nothing here is linked by the host compile check.
 */
#ifndef UV_PS4_SCE_KERNEL_H
#define UV_PS4_SCE_KERNEL_H
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Memory. Used by MW3's guest memory on the console (MW3 "guest test 2 passed"). */
int32_t sceKernelReserveVirtualRange(void **addr, size_t len, int flags, size_t align); /* console-tested */
int32_t sceKernelEnableDmemAliasing(void);                                            /* console-tested */
size_t sceKernelGetDirectMemorySize(void);                                            /* console-tested */
int32_t sceKernelAllocateDirectMemory(off_t start, off_t end, size_t len, size_t align, int type, off_t *out); /* console-tested */
int32_t sceKernelReleaseDirectMemory(off_t start, size_t len);                        /* console-tested */
int32_t sceKernelMapDirectMemory(void **addr, size_t len, int prot, int flags, off_t phys, size_t align); /* console-tested */
/* Not yet run on a console: changes the protection of mapped pages. Needed for write watching (B2, B5). */
int32_t sceKernelMprotect(void *addr, size_t len, int prot);

/* Timing and sleep. Not yet run on a console (task B1 test). */
uint64_t sceKernelGetProcessTimeCounter(void);
uint64_t sceKernelGetProcessTimeCounterFrequency(void);
int32_t sceKernelUsleep(uint32_t microseconds);

/* Thread metadata (B3). Same libkernel entry points ps4-kit calls directly. */
void *scePthreadSelf(void);
int32_t scePthreadGetname(void *thread, char *name);

#ifdef __cplusplus
}
#endif
#endif
