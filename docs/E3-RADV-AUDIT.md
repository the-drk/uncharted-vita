# E3: RADV / Liverpool (GCN 1.1) compatibility audit

Task E3 from [WORK_PLAN.md](WORK_PLAN.md), grounded in:
- [E2-SDL-GPU-AUDIT.md](E2-SDL-GPU-AUDIT.md) (exact `SDL_GPU` surface from `src/gfx/`)
- Pinned `ps4-kit` (`9c4db0d98797`): `gpu/ps4_vk_wsi.h`, `gpu/ps4_vk_wsi.cpp`, `docs/merge-notes/wsi.md`, and `gpu/mesa-patches/0001..0035`.

## Hardware & driver baseline (`ps4-kit` RADV)

| Property | Value (from `ps4-kit` `ac_ps4_info.h` / `wsi.md`) | Implication for our shim |
|---|---|---|
| GPU identity | `FAMILY_CI`, `CHIP_BONAIRE` (`gfx7`, GCN 1.1), 18 CUs (`9 CU/SH`) | Standard RADV gfx7 backend; no ray tracing / mesh / fp16-packed assumptions |
| Memory model | Unified 256-bit GDDR5 (`cpu_accessible_vram == vram`, 4 KiB GART page) | Transfer buffers map directly without PCIe staging copies |
| Queues | Single in-order graphics queue; `ps4_vk_wsi.cpp` drops binary semaphores | Do not rely on async compute or binary semaphore ordering; use fences / timeline semaphores |
| WSI / swapchain | `VK_EXT_headless_surface` + `VK_KHR_swapchain`, 1920×1080, `R8G8B8A8_UNORM` or `B8G8R8A8_UNORM`, slots `0..11` | Leave VideoOut slots `12..15` for D1/boot/overlay UI |
| Presentation | GPU-side flip via `ac_ps4_submit_flip` (weak fallback to CPU wait + `sceVideoOutSubmitFlip`) | Keep `ps4_vk_wsi.cpp` as the presenter; never call `sceVideoOutSubmitFlip` on slots `0..11` directly |
| Pipeline cache | RADV disk cache index kept in memory on PS4 (patch `0024`), path read via `getenv` (patch `0025`) | Point cache env var at `/data/uncharted-ps4/cache` before `vkCreateDevice` |

## Texture format audit (all 17 formats from E2)

| `SDL_GPU_TEXTUREFORMAT_*` | Vulkan equivalent | RADV / gfx7 status | Shim note / workaround |
|---|---|---|---|
| `R8G8B8A8_UNORM` | `VK_FORMAT_R8G8B8A8_UNORM` | Native (color + sampled + linear WSI) | Direct |
| `R8G8B8A8_UNORM_SRGB` | `VK_FORMAT_R8G8B8A8_SRGB` | Native (color + sampled) | Direct |
| `R8G8B8A8_SNORM` | `VK_FORMAT_R8G8B8A8_SNORM` | Native (color + sampled) | Direct |
| `R8_UNORM` | `VK_FORMAT_R8_UNORM` | Native (color + sampled) | Direct |
| `R11G11B10_UFLOAT` | `VK_FORMAT_B10G11R11_UFLOAT_PACK32` | Native (color + sampled) | Direct (note Vulkan channel order is `B10G11R11`) |
| `R16G16_FLOAT` | `VK_FORMAT_R16G16_SFLOAT` | Native (color + sampled) | Direct |
| `R16G16B16A16_FLOAT` | `VK_FORMAT_R16G16B16A16_SFLOAT` | Native (color + sampled) | Direct |
| `R32_FLOAT` | `VK_FORMAT_R32_SFLOAT` | Native (color + sampled) | Direct |
| `R32G32_FLOAT` | `VK_FORMAT_R32G32_SFLOAT` | Native (color + sampled) | Direct |
| `R32G32B32A32_FLOAT` | `VK_FORMAT_R32G32B32A32_SFLOAT` | Native (color + sampled) | Direct |
| **`D24_UNORM_S8_UINT`** | `VK_FORMAT_D24_UNORM_S8_UINT` | **Unsupported on AMD GCN/RADV** | **Map to `VK_FORMAT_D32_SFLOAT_S8_UINT`** in `SDL_GPUTextureSupportsFormat` (return false for D24S8 so `gfx_gpu.c` picks D32S8, or emulate via D32S8 if requested directly) |
| `D32_FLOAT_S8_UINT` | `VK_FORMAT_D32_SFLOAT_S8_UINT` | Native (depth/stencil + sampled) | Preferred depth/stencil format |
| `BC1_RGBA_UNORM` | `VK_FORMAT_BC1_RGBA_UNORM_BLOCK` | Native (sampled) | Direct (`textureCompressionBC`) |
| `BC2_RGBA_UNORM` | `VK_FORMAT_BC2_UNORM_BLOCK` | Native (sampled) | Direct (`textureCompressionBC`) |
| `BC3_RGBA_UNORM` | `VK_FORMAT_BC3_UNORM_BLOCK` | Native (sampled) | Direct (`textureCompressionBC`) |
| `BC4_R_UNORM` | `VK_FORMAT_BC4_UNORM_BLOCK` | Native (sampled) | Direct (`textureCompressionBC`) |

Action item for `E5`: confirm via `vkGetPhysicalDeviceFormatProperties` on console for `R8G8B8A8_SNORM` and `R32G32B32A32_FLOAT` linear filtering (if unfilterable, clamp sampler filter or report via `SDL_GPUTextureSupportsFormat`).

## Feature & driver-quirk audit

| Feature used by `gfx_gpu.c` | RADV / Liverpool status | Mitigation |
|---|---|---|
| Storage buffers (`VERTEX` + `FRAGMENT`, read-only) | Supported on gfx7; RADV handles pull-based vertex SSBOs natively | Respect descriptor set layout matching SPIR-V bindings from `usse_spirv.c`; keep vertex/fragment SSBO descriptors in a cached pool |
| Push uniform data (`PushGPU{Vertex,Fragment}UniformData`) | Supported; gfx7 has standard 128-byte+ push constants | Check `maxPushConstantsSize` (typically 256 B on RADV); if `usse_spirv.c` emits UBOs instead of push constants, route push data through a dynamic/ring uniform buffer |
| `SPIRV` shaders (`VERTEX` + `FRAGMENT` only) | Native | Validate `usse_spirv.c` output does not require unsupported Vulkan 1.3/subgroup/fp16 extensions |
| Compute passes (`fsr.c`) | Deferred | Keep `fsr.c` off in base path; `gfx_gpu.c` uses zero compute passes |
| Mipmap generation (`post.c`) | Deferred | Keep `post.c` off in base path |
| MSAA | Not used (`SAMPLECOUNT_1` only) | No MSAA resolve paths needed |
| Predication / conditional rendering | Disabled in `ps4-kit` patch `0009` (CP firmware hangs on BOOL64) | Not used by `SDL_GPU` |
| Predicated fast-clear eliminate | Disabled in `ps4-kit` patch `0011` | Handled by RADV |
| Typed vertex fetch alignment | Patch `0016`/`0017` handles gfx6/Liverpool alignment | Pull-based SSBOs avoid most vertex-fetch quirks; still keep patch `0016` active |
| Cache coherency between draws | Patch `0018` exposes `ac_ps4_flush_all_draws` for debugging | Keep off by default for speed; toggle on only when diagnosing rendering glitches |
| Pipeline switch overhead | Optimized in `ps4-kit` patches `0028` and `0032` | Group draws by shader/pipeline where convenient |

## E4 decision input (recommendation)

Combining [E2-SDL-GPU-AUDIT.md](E2-SDL-GPU-AUDIT.md) and this audit:

- **Option (b) — a thin `SDL_GPU` shim directly on Vulkan (`ps4kit::vk_get_instance_proc_addr()`)** is the recommended path:
  - Bounded surface: ~49 `SDL_*GPU*` functions for `gfx_gpu.c` + `gpulock.c`.
  - No need to port SDL3's video/WSI driver stack to PS4.
  - Direct control over the `D24_UNORM_S8_UINT` → `D32_SFLOAT_S8_UINT` policy, unified-memory transfer buffers, single-queue synchronization, and `/data/uncharted-ps4/cache` pipeline caching.
  - Reuses `ps4-kit`'s already-tested `ps4_vk_wsi.cpp` and `libvulkan_radeon.a` build.

## Hardware-verified E5 probe (`UVIT00003`, Dec 29 2026)

From real PS4 `boot-trace.log` (`ps4kit/wsi: vkCreateInstance = 0`, 66 ms init):
- **Device:** `AMD Liverpool (PS4) (RADV BONAIRE)`, `vendor=0x1002`, `device=0x9920`, `api=1.3.335`, `driver=0x6800008` (Mesa 26.0.8)
- **Limits:** `maxPushConstantsSize=256`, `maxStorageBufferRange=8388606`, `maxSampledImages=8388606`, `maxImageDimension2D=16384`, `minStorageBufferOffsetAlignment=4`
- **Threads / memory:** 7 cores (`0x7f`), 2048 KiB default stack, `421 MiB` flexible memory available (`dlmalloc` placed 256 MiB at `0x1000004000`); RADV used `2 MiB` direct memory at `phys=0x0`, VideoOut mapped at `phys=0x200000` (`0x200200000`), exited cleanly with `exit(0)`.
- **Confirmed format properties (`optimalTilingFeatures`):**
  - `D24_UNORM_S8_UINT` (`vk=129`): `0x00000000` — **unsupported**, confirming the D24S8 → D32S8 redirect.
  - `D32_FLOAT_S8_UINT` (`vk=130`): `0x0000d601` — sampled, linear filter, depth/stencil attachment, `BLIT_SRC`, `TRANSFER_SRC`, `TRANSFER_DST`. Note: `BLIT_DST` (`0x0800`) is **not** set; use `vkCmdCopyImage` rather than `vkCmdBlitImage` when writing into a depth/stencil texture.
  - `R8G8B8A8_SNORM` (`vk=38`), `R32G32B32A32_FLOAT` (`vk=109`), and all other color formats: `0x0000dd83`+ (`R8_UNORM` `0x0001dd83`, `R32_FLOAT` `0x0001dd87`, `R8G8B8A8_SRGB` `0x0000dd81`) — linear filtering, color attachment, blend, and blit src/dst all supported.
  - `BC1..BC4` (`vk=133,135,137,139`): `0x0001d401` — sampled, linear filter, `BLIT_SRC`, `TRANSFER_SRC`, `TRANSFER_DST`, minmax filter.
