/* Synthetic ABI test for the Orbis signal structures. This validates byte layout
 * and address extraction only; it does not simulate kernel signal delivery. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../../ps4/signal_context.h"

int main(void) {
    _Alignas(8) uint8_t info[64] = {0};
    const int32_t code = UV_SEGV_MAPERR;
    const uint64_t fault = UINT64_C(0x123456789ABC);
    memcpy(info + 8, &code, sizeof(code));
    memcpy(info + 24, &fault, sizeof(fault));

    if (offsetof(UvOrbisSignalAction, flags) != 8 ||
        offsetof(UvOrbisSignalAction, mask) != 12 ||
        sizeof(((UvOrbisSignalAction *)0)->mask) != 16 ||
        UV_SIGBUS != 10 || UV_SIGSEGV != 11 ||
        UV_SA_ONSTACK != 1 || UV_SA_SIGINFO != 0x40 ||
        uv_orbis_signal_code(info) != UV_SEGV_MAPERR ||
        uv_orbis_signal_address(info) != fault) {
        fputs("FAIL: Orbis signal ABI layout/address extraction\n", stderr);
        return 1;
    }

    puts("ok: synthetic Orbis signal ABI layout, code, and fault address");
    return 0;
}
