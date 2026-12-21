# Uncharted: Golden Abyss — PS4

<p align="center">
  <img src="assets/uncharted-vita-icon.svg" alt="Golden compass over a jungle temple" width="192">
</p>

<p align="center">
  <strong>A native PS4 homebrew port of Uncharted: Golden Abyss (PS Vita)</strong><br>
  Ahead-of-time ARM recompilation · Orbis runtime · Vulkan graphics
</p>

<p align="center">
  <a href="https://github.com/the-drk/uncharted-vita/actions/workflows/ps4-compile.yml"><img src="https://github.com/the-drk/uncharted-vita/actions/workflows/ps4-compile.yml/badge.svg?branch=b2-fault-handling" alt="PS4 compile"></a>
  <a href="https://github.com/the-drk/uncharted-vita/actions/workflows/no-game-files.yml"><img src="https://github.com/the-drk/uncharted-vita/actions/workflows/hygiene.yml/badge.svg?branch=b2-fault-handling" alt="Repository hygiene"></a>
  <img src="https://img.shields.io/badge/status-early%20bring--up-orange" alt="Early bring-up">
  <img src="https://img.shields.io/badge/platform-PS4-blue" alt="PS4">
</p>

> **Experimental work in progress.** The project currently has a compiling PS4 runtime and an asset-free fault-handling probe. It has **not** booted the game or rendered gameplay on a PS4 yet. This repository is not a playable release.

## What this project is

This project aims to run **Uncharted: Golden Abyss**, originally released for PS Vita, as a native PS4 homebrew application.

It is based on [abyssport](https://github.com/SickSartori/abyssport), which recompiles the game's ARM code ahead of time into C and provides a runtime for the Vita's system and graphics interfaces. The generated C is then compiled for the PS4's x86-64 CPU (AMD Jaguar). This is **not** a Vita emulator and does not rely on a runtime ARM JIT.

The port brings the abyssport runtime to Orbis using the PS4 platform, memory, signal, audio, input and graphics facilities provided by our other work and the projects listed below.

## Current progress

The active development branch is [`b2-fault-handling`](https://github.com/the-drk/uncharted-vita/tree/b2-fault-handling).

| Area | Current state |
|---|---|
| Upstream import and pinned dependencies | In place |
| PS4 CMake/toolchain integration | In place |
| Runtime compile check | **Passing** against pinned OpenOrbis headers |
| B1 platform memory layer | Implemented; console validation remains |
| B2 signal dispatch and lazy guest-memory backing | Implemented; compile-tested, **not yet console-validated** |
| Synthetic Orbis signal ABI test | Passing on host |
| Asset-free B2 probe | Compiles in CI; needs a real PS4 run |
| B3 diagnostics, thread metadata and complete platform services | In progress / remaining |
| PS4 frontend and game boot | Not yet implemented |
| First rendered frame / gameplay | Not yet achieved |

### Latest verified checks

- [PS4 compile workflow](https://github.com/the-drk/uncharted-vita/actions/runs/50595325281) — passed. It compiles the runtime and B2 probe objects with the pinned OpenOrbis toolchain and runs the host-side signal ABI test.
- [Repository hygiene workflow](https://github.com/the-drk/uncharted-vita/actions/runs/50595325263) — passed. It checks that game/firmware/generated files are not tracked and that repository file-size and pin rules are respected.

These are compile and repository checks, **not** evidence of successful signal delivery or gameplay on hardware.

### Immediate next milestone

Run the standalone, asset-free `uv_b2_fault_probe` on a jailbroken PS4/PS4 Pro. It tests lazy first-touch allocation, zero-filled memory, concurrent access to one 64 KiB chunk, and recovery from a write-protection fault. A separate controlled test must verify that an unrelated fatal fault still reaches ps4-kit's crash logger.

See [B2 status and test instructions](docs/B2-STATUS.md).

## How it is put together

| Upstream | Role |
|---|---|
| [abyssport](https://github.com/SickSartori/abyssport) | Golden Abyss recompiler and portable runtime: HLE, GXM/USSE shader translation, audio and media |
| [ps4-kit](https://github.com/the-drk/ps4-kit) | OpenOrbis toolchain, PS4 runtime, Vulkan/Mesa, VideoOut and packaging |
| [HENkaku-PS4](https://github.com/iHaiDeeZ/HENkaku-PS4) | Reference for hosting a Vita workload on PS4, guest memory and platform integration |
| [mw3-recomp](https://github.com/the-drk/mw3-recomp) | Our console-tested reference for PS4 guest memory, fault handling and native platform services |

Exact source revisions are recorded in [UPSTREAMS.md](UPSTREAMS.md). Adapted upstream files retain provenance headers.

## Build and development

The CI workflow is an **asset-free compile check**. It fetches pinned upstreams, imports the portable runtime, configures the OpenOrbis toolchain, compiles the runtime and B2 probe objects, and runs the synthetic signal ABI test.

A local development environment needs the pinned OpenOrbis SDK and ps4-kit checkout. Start with:

```sh
scripts/fetch-upstreams.sh
scripts/import-abyssport.sh

cmake -S . -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DUV_COMPILE_B2_PROBE=ON

cmake --build build --target uv_runtime uv_b2_probe_objects
```

The standalone B2 probe app is opt-in:

```sh
cmake -S . -B build -G Ninja \
  -DCMAKE_BUILD_TYPE=Release \
  -DUV_BUILD_B2_PROBE_APP=ON

cmake --build build --target uv_b2_fault_probe
```

The exact toolchain and sysroot environment must match the pinned ps4-kit setup. Building the probe is not the same as running it on hardware. See [docs/B2-STATUS.md](docs/B2-STATUS.md) before interpreting results.\n\nThe editable artwork master is `assets/uncharted-vita-icon.svg`. A finished 512×512 RGB `icon0.png` can be used directly as the PS4 application icon. To stage it beside the generated eboot, configure with `-DUV_ICON_PNG=/absolute/path/to/icon0.png`; CMake copies it to `<target>_eboot/sce_sys/icon0.png` after the eboot target is built. The staging step is optional. ps4-kit currently creates `eboot.bin` but does not create a final PKG, so this is package-ready metadata staging rather than a completed installable package.

## Bring-up roadmap

1. **Platform foundation:** validate reservation, page protection, signal delivery and fault recovery on real hardware.
2. **Runtime services:** complete threads, clocks, random, diagnostics and remaining platform interfaces.
3. **Game code:** compile the player's locally generated C and link it into a private PS4 executable.
4. **Frontend:** boot the runtime, establish storage paths, logging and VideoOut.
5. **First pixels:** bring up the software-renderer path, then the Vulkan/GXM path.
6. **Playable prologue:** integrate audio, controller/touch/motion input and cutscene video.
7. **Performance and compatibility:** frame pacing, memory budget, profiling and further chapter testing.

The roadmap is test-gated; a milestone is not complete merely because its code compiles. Details and dependencies: [ROADMAP.md](docs/ROADMAP.md) and [WORK_PLAN.md](docs/WORK_PLAN.md).

## Repository map

| Path | Purpose |
|---|---|
| `assets/uncharted-vita-icon.svg` | Project/game icon master artwork |
| `ps4/` | Native Orbis platform implementation and signal ABI |
| `tests/ps4/` | Asset-free PS4 probes and host ABI tests |
| `src/` | Imported/adapted abyssport runtime |
| `scripts/` | Upstream fetch and runtime import scripts |
| `docs/ARCHITECTURE.md` | Architecture, design decisions and technical risks |
| `docs/ROADMAP.md` | Milestones and console pass criteria |
| `docs/WORK_PLAN.md` | Detailed tasks, dependencies and test packages |
| `docs/B2-STATUS.md` | B2 implementation and validation status |
| `docs/LEGAL.md` | Asset, firmware and licensing boundaries |
| `UPSTREAMS.md` | Pinned upstream revisions |

## Game data and legal boundary

**Bring your own legally dumped game.** This repository does not contain game data, firmware, generated game code, decrypted assets or a playable package.

The intended local build uses the player's own dump of version 1.00 (US `PCSA00029` or EU `PCSF00012`) and the required Vita firmware files. Recompiler output and game-derived assets stay on the player's machine and are not uploaded to this repository or CI. Do not request or submit game files in issues or pull requests.

See [docs/LEGAL.md](docs/LEGAL.md) for the complete boundary and licensing notes.

## Licensing

Our original code is **GPL-2.0-or-later**. Some adapted upstream components carry additional licence obligations; in particular, code derived from `mw3-recomp` is GPL-3.0-only. Review [docs/LEGAL.md](docs/LEGAL.md) before redistributing a combined build.
