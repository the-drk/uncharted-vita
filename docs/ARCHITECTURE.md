# Architecture

## Why abyssport is the base, not HENkaku-PS4

- **HENkaku-PS4** is Vita3K on the PS4: it interprets nothing, but JITs the Vita's ARM code at run time (dynarmic) and
  translates GXM at run time. It already runs Golden Abyss, but CPU-bound games are limited to roughly 30 fps or less.
- **abyssport** recompiles Golden Abyss's ARM code (about 32,000 functions) to C ahead of time, and its runtime
  already translates the game's GXM calls and USSE shaders to SPIR-V. No JIT is needed on the console.

So the work here is a **platform port of abyssport's runtime**, plus a PS4 build of its recompiled output.
HENkaku-PS4 and ps4-kit supply the PS4 half that abyssport lacks.

## Pieces and where each comes from

| Piece | From | What changes |
|---|---|---|
| Recompiler (`tools/recompiler`, `tools/decrypt`, `tools/make_game.py`) | abyssport | Runs on a PC, once, on the player's own copy. Output is compiled for the PS4 target instead of Windows. |
| Runtime: HLE (`core/`), kernel, FIOS, PSARC | abyssport | Mostly portable C. `win32_compat` goes away. |
| `platform/` (329 lines) | abyssport | New `platform_ps4.c` implementing the same `plat_*` interface. |
| Guest memory (4 GiB) | mw3-recomp `runtime/ps4/guest_memory_ps4.cpp`, HENkaku-PS4 `mem` | abyssport reserves 4 GiB with `plat_reserve`. Both PS4 ports back a virtual range with direct memory; mw3-recomp's version has run on this console. |
| Write-fault tracking | mw3-recomp `runtime/ps4/write_watch_fault.h`, `signal_context.h`, `crash_ps4.cpp` | abyssport tracks texture writes by write-protecting guest pages and catching the first write. mw3-recomp's hardware test took recoverable page-write faults and checked PC, SP and address. |
| Threads, priorities, logging | mw3-recomp `runtime/ps4/platform_ps4.cpp`, `log_ps4.cpp` | Detached threads with explicit stack sizes, Orbis priorities (700 background, 767 idle). |
| Audio out, pad | mw3-recomp `audio_ps4.cpp`, `input_ps4.cpp` | `sceAudioOut` 48 kHz and `scePad`, in place of SDL. |
| Graphics | abyssport `gfx/` + ps4-kit | abyssport draws through SDL3's GPU API (Vulkan/SPIR-V). ps4-kit provides Vulkan (Mesa RADV, 35 PS4 patches) and a swapchain on VideoOut. SDL3's GPU and Vulkan backends are switched off in HENkaku's SDL3 build, so a bridge is needed. |
| First-pixels fallback | abyssport `gfx_soft.c` | A software renderer exists. Use it to reach the title screen before the Vulkan path works. |
| Audio | abyssport `audio/` (NGS, AT9 via LibAtrac9) | Output through `sceAudioOut` (HENkaku does this). |
| Video (cutscenes, H.264) | abyssport `media/` | Uses FFmpeg DLLs on Windows. Needs an FFmpeg built with the PS4 toolchain, or a console decoder. |
| Input | abyssport `input/` | DualShock 4 pad via `scePad`. Rear touch maps to the DS4 touchpad, motion to its sensors. |
| Packaging, FTP upload, crash log, profiler | ps4-kit | Used as is. |

## Open risks (each has a spike in the roadmap)

1. **Generated code (decided).** The recompiled game is about 425 MB of C. We follow mw3-recomp: the player builds
   it locally into their own `eboot.bin` with the PS4 toolchain, and that package is never shared (see LEGAL.md).
   This avoids loading code at run time, which on the PS4 would need executable flexible memory and a custom loader.
   Open question: link time and memory of the build host for 425 MB of C (abyssport splits it into `game_part*.c`).
   A run-time loader stays an option later, only if a shareable runtime-only package is wanted.
2. **Write-fault tracking on guest memory (mostly resolved).** mw3-recomp's console tests cover it. What is left
   is wiring abyssport's `guestwatch.c` to that fault path, and checking its 4 KiB page granularity against the
   16 KiB boundaries mw3-recomp's tracker uses.
3. **SDL_GPU on ps4-kit's Vulkan.** SDL3's GPU backend needs a Vulkan loader and a window system. Either add a
   minimal PS4 video driver to SDL3, or replace the SDL_GPU calls in `gfx_gpu.c` with direct Vulkan.
4. **Memory budget.** 4 GiB of guest address space is virtual, but the game's resident set plus the 100 MB-plus
   of generated machine code, shader caches and textures has to fit what the console gives a homebrew app.
5. **Performance.** The game targets 30 fps on the Vita's four Cortex-A9 cores. Recompiled code on Jaguar should
   be competitive, but the 8 Jaguar cores are weak per core and the runtime's locking (`gpulock`) may serialise work.
6. **abyssport is early.** Its own README says only the prologue has been played. Bugs there are inherited here.

## Rules for the codebase

- Code adapted from an upstream keeps a header naming the file and commit it came from.
- Differences from upstream are kept small and localised so upstream fixes can be merged.
- Nothing derived from the player's game is committed, packaged or uploaded by CI.
