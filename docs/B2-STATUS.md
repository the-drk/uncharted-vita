# B2 status: Orbis fault dispatch and lazy guest backing

Implementation branch: `b2-fault-handling`.

## Implemented in this branch

- `ps4/signal_context.h` describes the Orbis/FreeBSD `sigaction` action layout used by the PS4 kernel. It deliberately does not use the Linux `siginfo_t` / `ucontext_t` layout supplied by the host headers.
- `ps4/platform_ps4.c` installs SIGSEGV and SIGBUS dispatchers and retains the previous handlers.
- Fault hooks run newest-first, matching abyssport's `platform.h` contract.
- A fault inside a reserved but not-yet-backed range commits a 64 KiB direct-memory chunk, maps it at the faulting guest address range, zeroes it, and retries the interrupted access.
- Small reservations (up to 16 MiB, including guestwatch's metadata arrays) are eagerly backed. This prevents the fault hook from recursively faulting while it reads its own page-state metadata.
- Faults not handled by a hook or lazy commit are forwarded on the faulting thread to the previously installed Orbis handler with the original `siginfo` and context; the previous action is then restored so a returning handler does not cause an endless retry through this dispatcher.

## Deliberate boundary

The Windows `PlatCrashFn` callback is not called from the Orbis signal context. abyssport's callback uses stdio and walks thread state; those operations are not async-signal-safe and can deadlock if a fault interrupted a lock holder. On PS4, the dispatcher chains unhandled faults to ps4-kit's crash logger instead.

## Asset-free console probe

`tests/ps4/b2_fault_probe.c` reserves 17 MiB (above the eager-backing threshold) and checks first-touch zero reads, first-touch writes, concurrent first touches to one 64 KiB chunk, and a write-protection fault handled by a registered hook. It contains no game data.

CI compiles the probe objects with the PS4 toolchain. To link a standalone PS4 app in an environment with the pinned OpenOrbis SDK and ps4-kit runtime dependencies, configure with `-DUV_BUILD_B2_PROBE_APP=ON`; the resulting target is `uv_b2_fault_probe`.

## Not yet proven

- CI compiles the runtime and standalone probe objects against the pinned OpenOrbis headers. The latest PS4 compile run (50595325281) passed, including the host-side synthetic test for signal action offsets, constants, and `si_addr` extraction. The hygiene run (50595325263) also passed. These checks do not exercise kernel delivery.
- Previous-handler forwarding and actual kernel delivery must be tested on a real console.
- Run `uv_b2_fault_probe` on a PS4 and capture its PASS/FAIL output. Separately trigger an unrelated fault in a controlled test build and verify that ps4-kit's crash logger receives it.
- B5 still needs to confirm the 16 KiB protection granularity against the console's actual behaviour.

Do not mark B2 complete until the console test passes. Host compilation and synthetic signal-buffer tests are not substitutes for kernel delivery.
