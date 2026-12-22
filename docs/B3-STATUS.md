# B3 status: diagnostics, thread metadata, CPU time, and random

Implementation branch: `b3-platform-complete` (builds on `main` after PR #1).

## Implemented in `ps4/platform_ps4.c`

| `platform.h` function | PS4 implementation | Status |
|---|---|---|
| `plat_reserve` | `sceKernelEnableDmemAliasing` + `sceKernelReserveVirtualRange` (4 GiB demand-backed, ≤16 MiB eager) | Compiled in CI (B1/B2); console validation pending |
| `plat_protect` | `sceKernelMprotect` | Compiled in CI (B1/B2); console validation pending |
| `plat_page_size` | `16384` (16 KiB Orbis page) | Implemented (B1) |
| `plat_add_fault_hook` | Newest-first dispatch in `uv_fault_dispatch` | Compiled in CI (B2); console validation pending |
| `plat_set_crash_handler` | Installs dispatcher preserving ps4-kit's earlier handler | Compiled in CI (B2); console validation pending |
| `plat_cpu_count` | `8` (AMD Jaguar) | Implemented |
| `plat_now_us` | `sceKernelGetProcessTimeCounter` / `sceKernelGetProcessTimeCounterFrequency` | Compiled in CI (B1); console validation pending |
| `plat_sleep_ns` | `sceKernelUsleep` in `0xFFFFFFFF` µs chunks | Compiled in CI (B1); console validation pending |
| `plat_random` | `getentropy()` (256 B chunks) with non-secure fallback | Merged in PR #1 (`b3-random`); console validation pending |
| `plat_thread_name` | `scePthreadSelf()` + `scePthreadGetname()` (same libkernel entry points as `ps4-kit/runtime/ps4_profile.cpp`) | Implemented in this branch; **needs CI + console check** |
| `plat_cpu_seconds` | `clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts)` (`15` on FreeBSD/Orbis, matching `ps4-kit/toolchain/prepare-sysroot.sh`) | Implemented in this branch; **needs CI + console check** |
| `plat_backtrace` | Prints immediate caller via `__builtin_return_address(0)` (`noinline`) and calls weak `ps4_trace_callers("uv_backtrace")` if linked with `ps4-kit` | Implemented in this branch; **needs CI + console check** |
| `plat_pass_foreground` | No-op (PS4 has no desktop window focus) | Implemented |

Every function declared in `src/platform/platform.h` now has a PS4 implementation.

## Design note on `plat_backtrace`

Frame pointers are omitted at `-O2` in `ps4-kit` builds (see `ps4-kit/docs/merge-notes/diagnostics.md`). A raw `rbp` frame-pointer walk can dereference invalid addresses and fault inside a diagnostic path. Instead:

- `plat_backtrace` prints the immediate return address (`__builtin_return_address(0)`) to `FILE *f`, which is always valid on x86-64.
- When linked into a `ps4_kit_app`, it invokes the weak hook `ps4_trace_callers("uv_backtrace")`, which writes call-checked return addresses to `boot-trace.log` without requiring frame pointers.

## Remaining to close B3

- Verify this branch compiles cleanly in `ps4-compile.yml` with the pinned OpenOrbis toolchain (clang 21, `-nostdinc`).
- Validate `plat_thread_name`, `plat_cpu_seconds`, `plat_random`, and `plat_backtrace` on a real PS4 alongside the B2 probe.
- `patches/0002-ps4-no-thread-name-query-in-waitstats.patch` still guards `pthread_getname_np` on `__PS4__`; once B3 is console-validated, `waitstats.c` can optionally switch to `plat_thread_name`.
