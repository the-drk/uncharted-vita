# B1 status: platform layer, memory and timing

Code: `ps4/platform_ps4.c`, declarations in `ps4/sce_kernel.h`.

Done (checked on the development host):
- Every function declared in abyssport's `src/platform/platform.h` is defined (checked against the object file).
- Compiles with `clang -std=c11 -Wall -Wextra -Werror`.
- External references are only the Orbis calls and libc, which the OpenOrbis toolchain resolves on the console.

Not yet checked (needs a PS4 with the test package, task B1 test):
- `plat_reserve` reserves 4 GiB at the hint address (MW3's reservation call, reused).
- `plat_protect` (`sceKernelMprotect`) works on reserved, backed pages. Never run on a console.
- `plat_now_us` and `plat_sleep_ns` (`sceKernelGetProcessTimeCounter`, `sceKernelUsleep`). Never run on a console.

Stubs, with the task that replaces them:
- B2: `plat_add_fault_hook` and `plat_set_crash_handler` register but are not called. Committing on first touch
  of a reserved page is not done, so an unbacked touch crashes until B2.
- B3: thread names, backtrace, per-process CPU time, and `plat_random` (a fallback, not secure).
- B5: page size is 16 KiB, to confirm against abyssport's 4 KiB write watching.
