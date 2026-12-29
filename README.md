# Uncharted: Golden Abyss — PS4

<p align="center">
  <img src="assets/uncharted-vita-icon.svg" alt="Golden compass over a jungle temple" width="192">
</p>

<p align="center">
  <strong>A native PS4 homebrew port of Uncharted: Golden Abyss (PS Vita)</strong><br>
  Ahead-of-time ARM recompilation · Orbis runtime · Vulkan (RADV) graphics
</p>

<p align="center">
  <a href="https://github.com/the-drk/uncharted-vita/actions/workflows/ps4-compile.yml"><img src="https://github.com/the-drk/uncharted-vita/actions/workflows/ps4-compile.yml/badge.svg?branch=main" alt="PS4 compile"></a>
  <a href="https://github.com/the-drk/uncharted-vita/actions/workflows/ps4-mesa.yml"><img src="https://github.com/the-drk/uncharted-vita/actions/workflows/ps4-mesa.yml/badge.svg?branch=main" alt="PS4 Mesa (RADV)"></a>
  <a href="https://github.com/the-drk/uncharted-vita/actions/workflows/hygiene.yml"><img src="https://github.com/the-drk/uncharted-vita/actions/workflows/hygiene.yml/badge.svg?branch=main" alt="Repository hygiene"></a>
  <img src="https://img.shields.io/badge/status-early%20bring--up-orange" alt="Early bring-up">
  <img src="https://img.shields.io/badge/platform-PS4-blue" alt="PS4">
</p>

> **Experimental work in progress.** The PS4 platform layer, minimal frontend, RADV/Vulkan shim foundation, AudioOut sink, DualShock 4 bridge, and installable probe PKGs all build in CI. The project has **not** booted the game or rendered gameplay on a PS4 yet.

## What this project is

This project aims to run **Uncharted: Golden Abyss**, originally released for PS Vita, as a native PS4 homebrew application.

It is based on [abyssport](https://github.com/SickSartori/abyssport), which recompiles the game's ARM code ahead of time into C and provides a runtime for the Vita's system and graphics interfaces. The generated C is compiled for the PS4's x86-64 CPU (AMD Jaguar). This is **not** a Vita emulator and does not rely on a runtime ARM JIT.

## Current progress (`main`)

| Area | Current state |
|---|---|
| Upstream import and pinned dependencies | In place (`UPSTREAMS.md`) |
| OpenOrbis + `ps4-kit` sysroot (`libc++ 21`) + Mesa/RADV CI | **Passing** (cached `libvulkan_radeon.a`) |
| Runtime compile check (`uv_runtime`) | **Passing** against pinned OpenOrbis headers |
| B1/B2 memory reservation, protection & fault dispatch | Implemented; `UVIT00002` updated to log to `/data/uncharted-ps4/boot-trace.log`; **console validation pending** |
| B3 platform services (threads, CPU time, random, backtrace) | **Verified on PS4** via D1 except `plat_backtrace` ([`docs/B3-STATUS.md`](docs/B3-STATUS.md)) |
| B4 runtime C portability | **Passing** compile check with zero errors |
| D1/D4 minimal PS4 frontend (VideoOut clear, bitmap status text, boot trace) | **Verified on PS4** (`UVIT00001`: dirs, VideoOut slots `12..13`, clean `exit(0)`) |
| D3/D4 `/data/uncharted-ps4/` layout & frontend bridge hooks | Implemented (`ps4/frontend/uv_frontend_bridge.c`) |
| E1 software framebuffer scaling path (`960×544 → 1920×1080`) | Implemented (`window_present` in `uv_videoout.c`), host unit-tested |
| E2/E3/E4 graphics audits & backend decision | **Complete** — thin `SDL_GPU`-on-Vulkan shim selected ([`docs/E4-GRAPHICS-DECISION.md`](docs/E4-GRAPHICS-DECISION.md)) |
| E5 Vulkan shim (format tables, device, cmdbuf, fences, resources, copies, blit, multi-pool 4-set descriptors + UBO ring, render passes, pipelines, draws + `SDL_GPU*` C shim) | **RADV probe verified on PS4** (`UVIT00003`: Mesa 26.0.8 / Liverpool `1.3.335`, all 16 E2 formats confirmed); draw path pending game code |
| F1 AudioOut 48 kHz stereo float sink, Vita S16 PCM converter/resampler & `LibAtrac9` | Implemented (`ps4/audio/uv_audio_ps4.{h,c}`, `uv_vita_audio.{h,c}`, `third_party/libatrac9/`), host unit-tested |
| G1/G2/G3 DualShock 4 pad, front/rear touch & gyro/accel motion bridge | Implemented (`ps4/input/uv_pad_ps4.{h,c}`, `uv_vita_input.{h,c}`, `uv_vita_motion.{h,c}`); **DS4 open/poll verified on PS4** (`pad connected=1`) |
| H2/H4 video decode status, camera & minimal non-GPU SDL3 stubs | Documented ([`docs/H2-VIDEO-STATUS.md`](docs/H2-VIDEO-STATUS.md)); stubs in `ps4/frontend/uv_sdl_stubs.c` |
| Host unit tests (signal ABI, Vulkan format table, DS4→Vita input, DS4 motion, VideoOut scale/text, AudioOut PCM) | **Passing** in CI (`-Wall -Wextra -Werror`) |
| M1 full-runtime link target (`uv_m1_runtime` / `UVIT00004`) | **Verified on PS4** (4 GiB arena `0x1010010000`, `pad=1`, E5 shim `uboAlign=4`, VideoOut slots `12..13`, clean `exit(0)`) |
| A4 local game-data build (`scripts/build-local.sh` + `ps4/frontend/uv_app_entry.c`) | Ready for player-supplied recompiler output (`UV_RECOMP_DIR`) + `eboot.img`/`entry.txt` |
| C1–C3 generated game code & full app link | Blocked on local Vita dump |
| First rendered frame / gameplay | Not yet achieved |

## Installable PS4 test packages (CI artifacts)

A jailbroken PS4 cannot launch a bare `eboot.bin` from USB; CI packages the bring-up apps into fake-PKGs via `scripts/package-probe.sh` and `ps4-kit`'s `scripts/make-pkg.sh`:

| Title ID | Workflow / Artifact | What it tests |
|---|---|---|
| `UVIT00001` | `ps4-compile.yml` → `b2-fault-probe-build` | **D1 Boot:** `/data/uncharted-ps4` dirs, B3 smoke log, VideoOut clear |
| `UVIT00002` | `ps4-compile.yml` → `b2-fault-probe-build` | **B2 Fault Probe:** lazy 17 MiB reserve, concurrent 64 KiB first-touch, write-watch recovery |
| `UVIT00003` | `ps4-mesa.yml` → `e5-vk-probe-pkg` | **E5 VK Probe:** Vulkan 1.1 init on RADV, Liverpool limits & all 16 E2 format properties |
| `UVIT00004` | `ps4-mesa.yml` → `e5-vk-probe-pkg` | **M1 Runtime:** full `uv_runtime` + `LibAtrac9` + PS4 subsystems + RADV link & boot check (no game dump needed) |

### Running on a jailbroken PS4

1. Download the artifact zip from GitHub Actions and extract the `.pkg` file(s).
2. Copy to a USB drive and install via **GoldHEN → Debug Settings → Package Installer** (or Remote Package Installer).
3. Launch the app from the home screen.
4. Retrieve `/data/uncharted-ps4/boot-trace.log` (and `crash.log` if present) over FTP.
5. For fast iteration once installed, you can overwrite `/user/app/<TITLE_ID>/eboot.bin` over FTP without reinstalling the `.pkg`.

## How it is put together

| Upstream | Role |
|---|---|
| [abyssport](https://github.com/SickSartori/abyssport) | Golden Abyss recompiler and portable runtime: HLE, GXM/USSE shader translation, audio and media |
| [ps4-kit](https://github.com/the-drk/ps4-kit) | OpenOrbis toolchain, PS4 runtime, Vulkan/Mesa (RADV), VideoOut and PKG packaging |
| [HENkaku-PS4](https://github.com/iHaiDeeZ/HENkaku-PS4) | Reference for hosting a Vita workload on PS4, guest memory and VideoOut/Pad conventions |
| [mw3-recomp](https://github.com/the-drk/mw3-recomp) | Console-tested reference for PS4 guest memory, fault handling, AudioOut and Pad |

Exact source revisions are recorded in [UPSTREAMS.md](UPSTREAMS.md). Adapted upstream files retain provenance headers.

## Repository map

| Path | Purpose |
|---|---|
| `assets/uncharted-vita-icon.svg` | Project icon master artwork (rendered to 512×512 `icon0.png` for PKGs) |
| `ps4/platform_ps4.c`, `ps4/signal_context.h` | Native Orbis memory, fault dispatch, timing, threads and entropy |
| `ps4/frontend/` | Minimal D1 boot frontend (`ps4_main.c`) and runtime bridge hooks (`uv_frontend_bridge.c`) |
| `ps4/gpu/` | E5 thin Vulkan/RADV shim (`uv_vk_formats`, `uv_vk_shim`, `uv_vk_probe`) |
| `ps4/audio/` | F1 48 kHz stereo float `sceAudioOut` ring-buffer sink |
| `ps4/input/` | G1/G2 DualShock 4 poll helper and Vita button/touch bridge |
| `tests/ps4/` | Asset-free PS4 probe and host unit tests |
| `src/` | Imported/adapted abyssport runtime |
| `scripts/` | Upstream fetch, runtime import and fake-PKG packaging scripts |
| `docs/` | Architecture, roadmap, work plan, and milestone status/audit reports |

## Game data and legal boundary

**Bring your own legally dumped game.** This repository does not contain game data, firmware, generated game code, decrypted assets or a playable package.

The intended local build uses the player's own dump of version 1.00 (US `PCSA00029` or EU `PCSF00012`) and the required Vita firmware files. Recompiler output and game-derived assets stay on the player's machine and are not uploaded to this repository or CI. See [docs/LEGAL.md](docs/LEGAL.md).

## Licensing

Original code is **GPL-2.0-or-later**. Some adapted upstream components carry additional licence obligations; in particular, code derived from `mw3-recomp` is **GPL-3.0-only**. Review [docs/LEGAL.md](docs/LEGAL.md) before redistributing a combined build.
