# Roadmap

Each milestone ends with something that is checked on a real PS4, not just built.

## M0: toolchain and the two riskiest spikes

- [ ] Build ps4-kit's `kit-test` sample from a clean checkout and run it on the console.
- [ ] CI builds the same package from the pinned upstreams (no game files involved).
- [ ] **Spike A, loading generated code:** compile a few thousand lines of generated-style C into a loadable
      image, load it on the console at run time from `/data`, call into it. Decide module versus custom loader.
- [ ] **Spike B, guest-memory faults:** reserve 4 GiB, back part of it with direct memory, make a page read-only,
      write to it, catch and retry the fault.
- Pass: both spikes work on the console, or the fallback for each is chosen and written down in ARCHITECTURE.md.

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
- [ ] Release `.pkg` through CI, runtime only.

## Not planned

- Support for game versions other than 1.00, or other titles (abyssport does not support them either).
- Anything that ships or downloads the game, the firmware, or code generated from them.
