# D1 status: minimal PS4 frontend (asset-free boot app)

Implementation branch: `b3-platform-complete`.

## Implemented

- `ps4/frontend/ps4_main.c`: pure-C minimal PS4 frontend (keeps the CMake project C-only until the full app needs C++).
  - Sets `PS4_DIAG_DATA_DIR("/data/uncharted-ps4")` so `ps4-kit`'s `boot-trace.log` and `crash.log` land under `/data/uncharted-ps4/`.
  - Implements `ps4_kit_configure_heap()` with `log_tag = "uncharted"`.
  - Creates `/data/uncharted-ps4/{game,saves,cache,logs}` (D3 path layout).
  - Logs B1/B2/B3 platform smoke values (`plat_cpu_count`, `plat_page_size`, `plat_now_us`, `plat_cpu_seconds`, `plat_thread_name`, `plat_random`).
  - Opens VideoOut (`sceVideoOutOpen(0xFF, 0, 0, NULL)`), allocates a 2 MiB-aligned `WC_GARLIC` direct-memory double buffer (`PROT_CPU_GPU_RW = 0x33`), registers slots `12..13` (`ps4kit::kAppFirstBuffer`, keeping `0..11` free for Vulkan swapchains), clears buffer 12 to dark slate-blue (`0xFF2B3A4A`), and submits a vsync flip (`flipArg = 0x4c000001`).
  - Waits 5 seconds so the color is visible on a TV, then exits via `ps4_kit_exit()`.
- `CMakeLists.txt`: adds opt-in `UV_COMPILE_D1_FRONTEND` and `UV_BUILD_D1_APP` (`uv_d1_boot` + `uv_d1_boot_eboot`, linked with `-lSceVideoOut` and `ps4_kit_app`).
- `.github/workflows/ps4-compile.yml`: builds `uv_d1_boot` and `uv_d1_boot_eboot` alongside the B2 probe and uploads `eboot.bin` / `.oelf`.

## Not yet proven

- Console run required: copy `uv_d1_boot_eboot/eboot.bin` to a jailbroken PS4, confirm the screen clears to dark slate-blue for 5 seconds, and check `/data/uncharted-ps4/boot-trace.log` for `d1: videoout clear OK` and B3 smoke values.
- Full game frontend (`ui/window.c`, `ui/overlay.h`, `launcher/*.h`) is still separate work once C++ linking / game code (C1–C3) and the graphics backend (E4/E5) are ready.
