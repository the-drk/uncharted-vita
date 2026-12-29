# B3 status: diagnostics, thread metadata, CPU time, and random

Implementation branch: `b3-platform-complete` (builds on `main` after PR #1).

## Implemented in `ps4/platform_ps4.c`

| `platform.h` function | PS4 implementation | Status |
|---|---|---|
| `plat_reserve` | `sceKernelEnableDmemAliasing` + `sceKernelReserveVirtualRange` (4 GiB demand-backed, ≤16 MiB eager) | Compiled in CI (B1/B2); console validation pending |
| `plat_protect` | `sceKernelMprotect` | Compiled in CI (B1/B2); console validation pending |
| `plat_page_size` | `16384` (16 KiB Orbis page) | **Verified on PS4** (`page=16384`) |
| `plat_add_fault_hook` | Newest-first dispatch in `uv_fault_dispatch` | Compiled in CI (B2); console validation pending |
| `plat_set_crash_handler` | Installs dispatcher preserving ps4-kit's earlier handler | Called in D1 on PS4 (clean run); fault path pending B2 |
| `plat_cpu_count` | `8` (AMD Jaguar) | **Verified on PS4** (`cpus=8`) |
| `plat_now_us` | `sceKernelGetProcessTimeCounter` / `sceKernelGetProcessTimeCounterFrequency` | **Verified on PS4** (`1090253 us`, 5.001 s sleep delta) |
| `plat_sleep_ns` | `sceKernelUsleep` in `0xFFFFFFFF` µs chunks | **Verified on PS4** (`[0.142] -> [5.143]`, 5.001 s) |
| `plat_random` | `getentropy()` (256 B chunks) with non-secure fallback | **Verified on PS4** (`73cee75d0fd3740a`) |
| `plat_thread_name` | `scePthreadSelf()` + `scePthreadGetname()` (same libkernel entry points as `ps4-kit/runtime/ps4_profile.cpp`) | **Verified on PS4** (`thread='eboot.bin'`) |
| `plat_cpu_seconds` | `clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &ts)` (`15` on FreeBSD/Orbis, matching `ps4-kit/toolchain/prepare-sysroot.sh`) | **Verified on PS4** (`cpu_s=1.090255` vs `now_us=1090253`; note: matches wall time closely) |
| `plat_backtrace` | Prints immediate caller via `__builtin_return_address(0)` (`noinline`) and calls weak `ps4_trace_callers("uv_backtrace")` if linked with `ps4-kit` | Wired into updated B2 probe; console check pending |
| `plat_pass_foreground` | No-op (PS4 has no desktop window focus) | Implemented |

Every function declared in `src/platform/platform.h` now has a PS4 implementation.

## Design note on `plat_backtrace`

Frame pointers are omitted at `-O2` in `ps4-kit` builds (see `ps4-kit/docs/merge-notes/diagnostics.md`). A raw `rbp` frame-pointer walk can dereference invalid addresses and fault inside a diagnostic path. Instead:

- `plat_backtrace` prints the immediate return address (`__builtin_return_address(0)`) to `FILE *f`, which is always valid on x86-64.
- When linked into a `ps4_kit_app`, it invokes the weak hook `ps4_trace_callers("uv_backtrace")`, which writes call-checked return addresses to `boot-trace.log` without requiring frame pointers.

## Console observations (D1 / `UVIT00001`, Dec 29 2026)

From real PS4 `boot-trace.log`:
- Flexible memory available: `443 MiB` (`dlmalloc` placed 256 MiB at `0x1000004000`).
- Kernel pthread objects around `0x880000080`.
- VideoOut direct memory mapped at `0x200200000` (16 MiB, phys `0x0`); buffer slots `12..13` registered and flipped with `0x0`.
- All 5 `/data/uncharted-ps4/{game,saves,cache,logs}` directories created cleanly.
- `exit(0)` returned cleanly after a 5.001 s sleep.

## Remaining to close B3

- Validate `plat_backtrace` (plus B2 fault paths) on PS4 with the updated `UVIT00002` probe (now logging to `/data/uncharted-ps4/boot-trace.log`).
- `patches/0002-ps4-no-thread-name-query-in-waitstats.patch` still guards `pthread_getname_np` on `__PS4__`; `waitstats.c` can now optionally switch to `plat_thread_name`.
