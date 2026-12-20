/*
 * sys/endian.h for the PS4 (OpenOrbis, FreeBSD-based libc). SDL3's headers include it on __FreeBSD__ targets; the
 * OpenOrbis headers do not ship it. The byte-order macros live in machine/endian.h, which ps4-kit's libc overlay
 * provides, so this forwards to it.
 */
#ifndef UV_PS4_SYS_ENDIAN_H
#define UV_PS4_SYS_ENDIAN_H
#include <machine/endian.h>
#endif
