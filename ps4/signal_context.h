/*
 * Orbis signal ABI helpers, adapted from mw3-recomp/runtime/ps4/signal_context.h
 * at the pinned upstream commit in UPSTREAMS.md (GPL-3.0-only).
 *
 * OpenOrbis' signal headers describe a Linux layout; the PS4 kernel uses the
 * FreeBSD/Orbis action layout. Keep the offsets explicit and covered by the
 * synthetic host test. Real signal delivery still requires a console test.
 */
#ifndef UV_PS4_SIGNAL_CONTEXT_H
#define UV_PS4_SIGNAL_CONTEXT_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef struct UvOrbisSignalAction {
    void (*handler)(int, void *, void *);
    int flags;
    uint32_t mask[4];
} UvOrbisSignalAction;

_Static_assert(offsetof(UvOrbisSignalAction, flags) == 8, "Orbis sigaction flags offset");
_Static_assert(offsetof(UvOrbisSignalAction, mask) == 12, "Orbis sigaction mask offset");

enum {
    UV_SIGBUS = 10,
    UV_SIGSEGV = 11,
    UV_SA_ONSTACK = 0x1,
    UV_SA_SIGINFO = 0x40,
    UV_SEGV_MAPERR = 1,
    UV_SEGV_ACCERR = 2
};

static inline int32_t uv_orbis_signal_code(const void *info) {
    int32_t value = 0;
    if (info) memcpy(&value, (const uint8_t *)info + 8, sizeof(value));
    return value;
}

static inline uint64_t uv_orbis_signal_address(const void *info) {
    uint64_t value = 0;
    if (info) memcpy(&value, (const uint8_t *)info + 24, sizeof(value));
    return value;
}

extern int uv_orbis_sigaction(int, const UvOrbisSignalAction *, UvOrbisSignalAction *)
    __asm__("sigaction");

#endif
