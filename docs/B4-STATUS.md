# B4 status: the runtime compiles for the PS4

**Checked in CI** (`.github/workflows/ps4-compile.yml`, green on `main`): every runtime C file, as imported from
abyssport at the pinned commit, compiles with the OpenOrbis toolchain (clang 21, `x86_64-pc-freebsd12-elf`, `btver2`)
with zero errors. The compile uses only PS4 headers: `-nostdinc` with the libc overlay, OpenOrbis, and clang's own.
SDL 3.4.20 and zlib 1.3.1 headers come from their pinned tarballs, checked by SHA-256.

**Not yet checked**
- Linking. The app needs the PS4 sysroot (libc++, Mesa) and the frontend. `UV_BUILD_APP` is off.
- C++. The project is C and assembly for now: CMake's C++ test links libc++, which the check does not build.
- Behaviour. Compiling proves the headers and types, not that the code runs on the console.

**Patches in `patches/`** (kept outside `src/`, applied on import):
- `0001`: guards `dlfcn`, `execinfo`, `dladdr` and `backtrace` on `__PS4__`. These are only used for a diagnostic note
  in the sound engine. Left out on the PS4.
- `0002`: guards `pthread_getname_np` on `__PS4__`. The thread-name lookup is B3's job.

**Left in the import on purpose**
- `src/ui/*.h` and `src/launcher/game_texts.h`: headers the runtime includes for declarations. Their implementations
  are excluded (`scripts/import-exclude.txt`) and must be provided by the PS4 frontend (D1/D4).
- `windows.h` in `src/debug/waitstats.c` is behind `#ifdef _WIN32`: never compiled on the PS4.

**Found and fixed on the way**
- The Linux driver searched the host's `/usr/include` after the OpenOrbis sysroot. That gave glibc's `execinfo.h`
  to the runtime. Fixed with `-nostdinc` and an explicit C include list.
- CMake merged separate `-isystem` arguments and left bare paths. Fixed with joined `-isystem<dir>` forms.
- The SDK's C++ check linked libc++, which is not built yet. The project is C only for now.

**Next**
- B2: fault dispatch and commit-on-touch in `ps4/platform_ps4.c`, then the console test.
- Link: the PS4 sysroot (libc++ and Mesa, as mw3-recomp's CI builds them), then turn on `UV_BUILD_APP`.
