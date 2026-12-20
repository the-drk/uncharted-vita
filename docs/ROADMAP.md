# Roadmap

Each milestone ends with something that is checked on a real PS4, not just built.
The detailed tasks, sizes and dependencies are in [WORK_PLAN.md](WORK_PLAN.md).

## M0: toolchain and the two riskiest spikes

- [ ] Build ps4-kit's `kit-test` sample from a clean checkout and run it on the console.
- [ ] CI builds the same package from the pinned upstreams (no game files involved).
- [ ] **Spike A, build size:** compile abyssport's generated code for the PS4 target on a Linux host and record
      build time, peak memory and the size of `eboot.bin`. (Generated code is linked into the player's local
      package, as in mw3-recomp; no run-time loader.)
- [ ] **Spike B, guest-memory faults:** reserve 4 GiB with the mw3-recomp backend, make a 4 KiB page read-only,
      write to it, catch and retry the fault. mw3-recomp's tests used 16 KiB boundaries; confirm 4 KiB works or
      change abyssport's tracker granularity.
- Pass: both spikes work on the console, or the fallback for each is written down in ARCHITECTURE.md.

## M1: runtime on the PS4, no game

- [ ] `src/platform/platform_ps4.c` implements every `plat_*` function in abyssport's `platform.h`.
- [ ] The runtime (`core/`, minus graphics, audio and launcher) builds with the PS4 toolchain.
- [ ] A test image boots the runtime's kernel, threads and file layer.
- Pass: the runtime's own self-test runs to the end on the console and its log is readable over FTP.

## M2: the game's code on the console

- [ ] `tools/make_game.py` output builds for the PS4 target on a Linux host.
- [ ] The game module loads (from M0 Spike A) and the first guest thread starts.
- Pass: the game reaches its first HLE call and logs it.

## M3: first pixels

- [ ] Present abyssport's software renderer through VideoOut.
- Pass: the title screen draws, however slowly.

## M4: real graphics

- [ ] GPU path on ps4-kit's Vulkan (resolve risk 3).
- [ ] FSR and post effects left off until the base path is stable.
- Pass: the prologue renders at the correct picture, at any speed.

## M5: the rest of the platform

- [ ] Audio through `sceAudioOut`, including the game's AT9 streams and NGS.
- [ ] DualShock 4 input, touchpad as rear touch, motion sensors.
- [ ] Cutscene video (resolve the H.264 decoder question).
- [ ] Save data location and format kept compatible with abyssport.
- Pass: the prologue plays start to finish with sound, input and film.

## M6: playable

- [ ] Frame pacing and performance work, using ps4-kit's profiler.
- [ ] Chapters beyond the prologue, as far as abyssport supports them. Fix PS4-specific faults here, send
      generic ones to abyssport upstream.
- [ ] A documented local build script (like mw3-recomp's) that makes the player's own package from their dump.
      CI publishes only asset-free targets, never a playable package.

## Not planned

- Support for game versions other than 1.00, or other titles (abyssport does not support them either).
- Anything that ships or downloads the game, the firmware, or code generated from them.
