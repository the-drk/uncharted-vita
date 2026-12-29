# H2 status: cutscene video (H.264) on PS4

## Current behavior (`RECOMP_AVCODEC` off)

Per `src/media/video.c` (lines 11–14, 81–96):
- `sceVideodecInitLibrary()` and `sceVideodecQueryMemSize()` return `SCE_VIDEODEC_ERROR_INITIALIZE` (`0x8062080B`) when `RECOMP_AVCODEC` is not defined.
- This intentionally mirrors a console codec init failure rather than returning a fake `0` (which would deadlock waiting for decoded frames).
- Result: **Uncharted: Golden Abyss cleanly skips its intro movie and proceeds to the menu** during M2–M4 bring-up without needing FFmpeg yet.
- `SceCodecEngineUser` unmapped-memory block allocation (`h_ce_open` / `h_ce_alloc` / `h_ce_free` / `h_ce_close`) is already active and portable C.

## M5 plan (H1 / H3)

When cutscene playback is needed (after M4 renders the prologue):
1. Cross-compile FFmpeg (`libavcodec` H.264 decoder only + `libavutil`) statically for `x86_64-pc-freebsd12-elf`, `-march=btver2` using OpenOrbis clang 21 into `$PS4_SYSROOT`.
2. Enable `-DRECOMP_AVCODEC=1` and link `libavcodec.a` + `libavutil.a`.
3. Verify software H.264 decode at 960×544 keeps up at 30 fps on AMD Jaguar (multi-threaded slice/frame decode across idle cores).
4. Keep `RECOMP_SKIP_MOVIES=1` working as a runtime fallback.
