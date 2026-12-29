/*
 * M1 no-game link stubs for generated-code symbols normally emitted by
 * abyssport's tools/make_game.py (game.c / mod_*.c). Used only by the
 * asset-free M1 runtime link target (uv_m1_runtime), never when real
 * generated game code is linked.
 */
#include <stddef.h>
#include <stdint.h>
#include "../../src/recomp/rt.h"

GuestFn recomp_lookup(uint32_t addr) {
    (void)addr;
    return NULL;
}

const char *recomp_import_name(uint32_t addr) {
    (void)addr;
    return NULL;
}

int recomp_is_arm(uint32_t addr) {
    (void)addr;
    return 0;
}
