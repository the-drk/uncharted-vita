# uncharted-vita

**Uncharted: Golden Abyss (PS Vita) as a native PS4 homebrew app.** Work in progress: nothing runs yet.

The approach is the one [abyssport](https://github.com/SickSartori/abyssport) uses on Windows: the game's ARM code
is recompiled ahead of time to C, and a runtime stands in for the Vita's system and hardware. It is not an emulator.
This project moves that runtime to the PS4 and builds the recompiled code for the console's CPU (AMD Jaguar, x86-64).

Built from:

| Upstream | Used for | Licence |
|---|---|---|
| [abyssport](https://github.com/SickSartori/abyssport) | recompiler, runtime (HLE, GXM and USSE shader translation, audio, media) | GPL-2.0+ |
| [ps4-kit](https://github.com/the-drk/ps4-kit) | PS4 toolchain, runtime, Vulkan (Mesa RADV), VideoOut presentation, packaging | MIT |
| [HENkaku-PS4](https://github.com/iHaiDeeZ/HENkaku-PS4) | how a Vita workload is hosted on the PS4: 4 GiB guest memory, SDL3, crash logging, packaging | GPL-2.0+ |
| [mw3-recomp](https://github.com/the-drk/mw3-recomp) (our own earlier port) | a recompiled game already running on this console: guest memory, write-fault tracking, threads, audio, pad, Vulkan, the local-build model | GPL-3.0-only |

Our own code is **GPL-2.0-or-later**. A build that includes files from mw3-recomp is GPL-3.0-only as a whole
(see [docs/LEGAL.md](docs/LEGAL.md)).

## You bring your own game

No game data, firmware or generated code is in this repository or its releases. The playable package is built on
your own machine from your own copy of version 1.00 (US `PCSA00029` or EU `PCSF00012`) dumped from your own Vita, plus
the Vita 3.74 firmware update file, and is never uploaded. See [docs/LEGAL.md](docs/LEGAL.md).

## Status

See [docs/ROADMAP.md](docs/ROADMAP.md). Short version: nothing is built yet. The first milestone proves the
toolchain and the riskiest assumptions (loading generated code, guest-memory faults) on a real console.

## Layout

| Path | Contents |
|---|---|
| `docs/ARCHITECTURE.md` | how the pieces fit, what changes from abyssport, open risks |
| `docs/ROADMAP.md` | milestones, each with a test that passes on the console |
| `docs/WORK_PLAN.md` | detailed workstreams, tasks, dependencies and test packages |
| `docs/LEGAL.md` | what is and is not in the repository and the package |
| `UPSTREAMS.md` | the exact upstream commits this work is based on |
| `scripts/fetch-upstreams.sh` | fetches the upstreams at those commits into `upstream/` (git-ignored) |
| `src/` | our code and adapted upstream files (each adapted file keeps a header naming its source) |
