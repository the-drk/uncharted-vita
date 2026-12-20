# Work plan

Refines [ROADMAP.md](ROADMAP.md) into workstreams, tasks, dependencies and tests. Sizes are effort, not dates:
**S** under a day, **M** 2 to 4 days, **L** one to two weeks. Part-time, expect months to a playable prologue, and
treat everything after the first on-console test as uncertain until it runs.

## Definition of "working port"

1. **Playable prologue:** a new campaign starts and the prologue plays start to finish with picture, sound, pad
   input, cutscene video and a working save, at a steady 30 fps.
2. **Playable game:** later chapters, as far as abyssport supports them. This is not ours alone to fix: abyssport
   itself has only played the prologue, so later crashes may be in its code. Generic fixes go back upstream.

## Sizes measured in abyssport (`ec31146`)

| Area | Where | Size | What it means for us |
|---|---|---|---|
| Graphics through SDL_GPU | `gfx/gfx_gpu.c` | 6,411 lines, 727 `SDL_` calls | the biggest port item |
| Window, audio, gamepad | `ui/window.c` | 303 `SDL_` calls | replaced by a PS4 frontend |
| Software renderer | `gfx/gfx_soft.c` | 2,435 lines | first-pixels path, no GPU needed |
| Shader translation | `gfx/usse_spirv.c`, `gxm_sony.c` | 2,423 + 832 lines | portable C, runs on the console |
| Kernel, FIOS, HLE | `core/` | about 6,200 lines | mostly portable |
| Audio mixer and AT9 | `audio/ngs.c`, `libatrac9` | 1,246 lines + library | portable C |
| Video | `media/video.c` | 353 lines, the only FFmpeg user | needs a decoder built for PS4 |
| Platform layer | `platform/` | 329 lines | rewrite as `platform_ps4.c` |
| Launcher | `launcher/` | 4,125 lines, Windows and Python | dropped, replaced by a build script |

## Approach: overlay and patch

Keep abyssport's code as close to upstream as possible so its fixes can be merged.

- `scripts/fetch-upstreams.sh` already fetches the pinned upstreams into `upstream/`.
- A new `scripts/import-abyssport.sh` copies the files we use into `src/` and applies `patches/*.patch` (the way
  HENkaku-PS4 handles Vita3K). New PS4 code lives in `src/ps4/`, never inside copied files.
- Files taken from mw3-recomp go in `src/ps4/mw3/` (GPL-3.0-only, see LEGAL.md).
- Every adapted file keeps its upstream header and records the source commit.

## Workstreams

### A. Build system and CI

| # | Task | Size | Needs | Done when |
|---|---|---|---|---|
| A1 | `import-abyssport.sh` plus patch mechanism | S | | running it twice gives an identical tree |
| A2 | `CMakeLists.txt` for the PS4 target on `ps4_kit_app`; remove abyssport's "MinGW only" guard and its FetchContent downloads | M | A1 | configures on a Linux host with ps4-kit |
| A3 | CI job that builds the asset-free targets with the PS4 toolchain (reuse mw3-recomp's `toolchain.yml` and `ps4-kit-test.yml` approach) | M | A2 | green on a push, no game inputs |
| A4 | `scripts/build-local.sh`: dump and firmware in, player's own package out | M | C1, A2 | one command from dump to `.pkg` |
| A5 | Version stamp and release notes per test package | S | | each test package says what to test |

### B. Platform layer

| # | Task | Size | Needs | Done when |
|---|---|---|---|---|
| B1 | `platform_ps4.c`: `plat_reserve` (4 GiB), `plat_protect`, page size | M | A2 | reserves and touches pages on the console |
| B2 | Fault hooks and crash handler on the Orbis signal context (from mw3-recomp `write_watch_fault.h`, `signal_context.h`, `crash_ps4.cpp`) | M | B1 | a write to a read-only page is caught and retried |
| B3 | Threads, names, priorities, CPU count, clocks, sleep, random, backtrace | M | B1 | all `plat_*` functions in `platform.h` implemented |
| B4 | Remove Windows-isms from `core/main.c`, `core/io.c`, `debug/waitstats.c`, `audio/ngs.c` | M | B3 | runtime builds without `win32_compat.h` |
| B5 | Granularity check: abyssport tracks 4 KiB pages, mw3-recomp tests used 16 KiB boundaries | S | B2 | tested on the console, or the tracker adjusted |

### C. Generated game code

| # | Task | Size | Needs | Done when |
|---|---|---|---|---|
| C1 | Run `tools/make_game.py` on a Linux host with the player's dump and firmware | S | a Vita dump | `game*.c`, `mod_*.c`, `.img` produced |
| C2 | Compile the generated C (about 32,000 functions, 425 MB) for `btver2` with clang 21, `-ffp-contract=off` | L | C1, A2 | builds; **record time, peak RAM, object size** |
| C3 | Link into `eboot.bin` and check the package size and load time | M | C2 | `eboot.bin` loads on the console |
| C4 | If C2 or C3 fail on size or memory: split into several objects, trim LTO, or fall back to a run-time loader | M | C2 | decision recorded in ARCHITECTURE.md |

### D. PS4 frontend (replaces `ui/window.c` and the launcher)

| # | Task | Size | Needs | Done when |
|---|---|---|---|---|
| D1 | `ps4_main.cpp`: boot, module loading, VideoOut open, main loop (pattern from ps4-kit and HENkaku `ps4_main.cpp`) | M | B3 | clears the screen to a colour |
| D2 | Boot trace and bounded-run harness so a hung test still produces logs (as in mw3-recomp) | S | D1 | a failed run leaves `boot-trace.log` |
| D3 | Paths: `/data/uncharted-ps4/{game,saves,cache,logs}`; point abyssport's file layer at them | S | B4 | game files read from `/data`, saves written there |
| D4 | Minimal on-screen status (logo, "preparing", errors) drawn by the CPU into VideoOut | S | D1 | readable errors without a log |

### E. Graphics

| # | Task | Size | Needs | Done when |
|---|---|---|---|---|
| E1 | **Software path:** present `gfx_soft` output through VideoOut (CPU into VideoOut buffers, as HENkaku's launcher does) | M | D1, C3 | **title screen draws** |
| E2 | List the distinct SDL_GPU functions and features that `gfx_gpu.c` uses | S | | a table in docs |
| E3 | Audit those features against RADV on Liverpool (GCN 1.1): formats, compute, storage buffers, subgroup and shader features | M | E2 | list of gaps, each with a workaround |
| E4 | **Decision spike:** (a) SDL3 with a minimal PS4 video driver so SDL_GPU's Vulkan backend runs on ps4-kit's WSI, (b) a shim implementing only the SDL_GPU subset we use directly on Vulkan, (c) rewrite `gfx_gpu.c` | M | E2, ps4-kit WSI | one option chosen on evidence |
| E5 | Implement the chosen option; get a triangle, then the game's first frame | L | E4 | first correctly drawn game frame |
| E6 | Shaders: USSE to SPIR-V works on RADV; persistent pipeline cache at `/data/.../cache`; prewarm option (mw3-recomp's prewarming cut hitches) | M | E5 | second visit to a scene has no compile hitches |
| E7 | Correctness pass on the prologue: compare against abyssport on PC, frame by frame, from the same input | L | E5 | no visible differences in the prologue |
| E8 | Post effects (SSAO, FSR) last, behind options, off by default | M | E7 | each can be turned on without a crash |

### F. Audio

| # | Task | Size | Needs | Done when |
|---|---|---|---|---|
| F1 | Output through `sceAudioOut` 48 kHz, reuse mw3-recomp `audio_ps4.cpp`; replace the SDL audio stream in `window.c` | M | D1 | test tone from the runtime's mixer |
| F2 | Game audio: NGS mixer, AT9 (LibAtrac9), HE-VAG | M | F1, C3 | prologue music and effects play |
| F3 | Latency and underrun handling; separate consumer queue as in mw3-recomp | S | F2 | no crackle for 10 minutes |

### G. Input

| # | Task | Size | Needs | Done when |
|---|---|---|---|---|
| G1 | `scePad` in place of SDL gamepad; button and stick map (reuse mw3-recomp `input_ps4.cpp`) | M | D1 | menus navigable |
| G2 | Touch: DS4 touchpad as **front** touch; **rear** touch on a held modifier (the game uses both) | M | G1 | the game's touch prompts can be completed |
| G3 | Motion: DS4 gyro and accelerometer into `input/motion.c` | S | G1 | aiming by motion works |
| G4 | Settings file for remaps, sticks and sensitivity | S | G2 | edited by file, no UI yet |

### H. Video (cutscenes)

| # | Task | Size | Needs | Done when |
|---|---|---|---|---|
| H1 | Build FFmpeg (libavcodec H.264, libavutil, libswresample only) with the PS4 toolchain | L | A2 | static library links |
| H2 | Alternative if H1 fails: check which console decoders homebrew can use | S | | written down |
| H3 | Hook into `media/video.c`; confirm software H.264 at 960x544 keeps up on Jaguar | M | H1 | a film plays in sync |
| H4 | `media/camera.c` (AR features) stubbed cleanly | S | | game does not hang on camera calls |

### I. Quality and performance

| # | Task | Size | Needs | Done when |
|---|---|---|---|---|
| I1 | Use ps4-kit's sampling profiler and hot-function profiler on a prologue run | M | E5 | a ranked list of hot spots |
| I2 | Find lock contention (`gpulock`, kernel waits); thread placement on 8 Jaguar cores | M | I1 | frame-time spikes explained |
| I3 | Frame pacing against VideoOut vblank at 30 fps | S | E5 | no judder |
| I4 | Memory: resident set, shader caches, texture caches against the console's budget | M | E5 | stable for a 1-hour session |
| I5 | Soak tests and chapter-by-chapter play; file bugs upstream with logs | L | E7 | prologue then chapters 1 and up |

## Order and critical path

```
A1 A2 --> B1 B2 B3 B4 --> D1 D2 D3 --> E1 (software frame) --> first pixels
 \                                     /
  C1 --> C2 --> C3 -------------------+
                  F1 G1 can start after D1, independent of graphics
                  E2 E3 E4 start any time (paper work), E5 after E1
                  H1 starts early (long lead), H3 after F2
```

Do the paper tasks (E2, E3) and the long-lead ones (C2, H1) early. Then the order of risk is: C2 (does the game even
build), B2 and B5 (faults), E4 (graphics route), H1 (video).

## Test packages and what to send back

Every on-console test is a versioned package with a stated purpose, as in mw3-recomp. After each run, send the log
files only (`boot-trace.log`, `crash.log`, the runtime log). Never send game data, firmware or generated files.

| Package | Proves | Needs the game? |
|---|---|---|
| 00.01 `kit-test` plus platform self-test | toolchain, 4 GiB reservation, fault catch and retry, thread basics | no |
| 00.02 runtime boot | runtime kernel and file layer start, logs readable | no |
| 00.03 game entry | the generated code loads, first guest thread starts | yes, local build |
| 00.04 first pixels | title screen through the software path | yes |
| 00.05 audio and pad | sound out, menus navigable | yes |
| 00.06 GPU | first frames on Vulkan | yes |
| 00.07 prologue | prologue start to finish with film | yes |

## Needed from you

- A **Linux or WSL build host with plenty of RAM** for the game build (C2). The 425 MB of generated C needs far
  more memory and time than a phone. Tell me what machine you have and I will set the job count and splitting to
  fit it. GitHub Actions can only build the asset-free parts.
- Your **own Vita dump** of Golden Abyss version 1.00 (US `PCSA00029` or EU `PCSF00012`) and the 3.74 firmware
  update file, on that host.
- **Console runs and logs** after each test package.
- Two decisions: whether the project as a whole moves to GPL-3.0-or-later (LEGAL.md), and whether you want the
  stricter "no game-derived code in the package" rule, which brings back the run-time loader and adds work in C4.

## Working rules

- Small steps, each committed and pushed, so a cut-off loses little.
- One workstream task per commit where possible; the commit message names the task number (for example `B2:`).
- Keep patches to abyssport small and listed in `patches/README.md`. Generic fixes go to abyssport upstream.
- No game data, firmware or generated code in git, CI, logs or issues. The CI hygiene check enforces it.
