# E4: Graphics backend decision

Task E4 from [WORK_PLAN.md](WORK_PLAN.md), based on:
- [E2-SDL-GPU-AUDIT.md](E2-SDL-GPU-AUDIT.md)
- [E3-RADV-AUDIT.md](E3-RADV-AUDIT.md)
- Pinned `ps4-kit` (`9c4db0d98797`): `gpu/ps4_vk_wsi.h`, `gpu/ps4_vk_wsi.cpp`, `libvulkan_radeon.a`

## Decision

**Chosen option: (b) — a thin `SDL_GPU` shim directly on Vulkan (`ps4kit::vk_get_instance_proc_addr()` / RADV).**

## Rationale

| Option | Effort | Risk | Verdict |
|---|---|---|---|
| (a) Port SDL3 video/WSI driver so SDL_GPU's Vulkan backend runs on `ps4-kit` | High | Must maintain a full SDL3 video backend, event/window model, and patch SDL3 for PS4's single-queue binary-semaphore drop | Rejected |
| **(b) Minimal `SDL_GPU` shim directly on `ps4-kit`'s RADV + WSI** | **Bounded (~49 functions)** | **Low — direct control over Liverpool quirks** | **Selected** |
| (c) Rewrite `gfx_gpu.c` directly against Vulkan | Very high (6,411 lines) | Breaks upstream abyssport mergeability | Rejected |

Why (b) fits cleanly:
- The base rendering path (`gfx_gpu.c` + `gpulock.c`) uses **zero compute**, **zero MSAA**, **zero mipmap generation**, **zero indirect draws**, **zero vertex-attribute layouts**, and **zero swapchain ownership**.
- Optional passes (`fsr.c` compute, `post.c` mipmaps, `ssao.c`) remain deferred behind options until the base path renders cleanly.
- The shim enforces `D24_UNORM_S8_UINT` → `D32_FLOAT_S8_UINT` directly in format selection, maps unified-memory transfer buffers without staging copies, keeps VideoOut slots `0..11` strictly under `ps4_vk_wsi.cpp` (leaving `12..15` for D1/overlay), and points RADV's disk cache at `/data/uncharted-ps4/cache`.

## Bring-up sequence (E5)

1. Format, sampler, blend, stencil, and depth mapping tables (`ps4/gpu/uv_vk_formats.{h,c}`, host-tested).
2. `vkInstance` / `vkPhysicalDevice` / `vkDevice` bring-up via `ps4kit::vk_get_instance_proc_addr()`, dumping Liverpool `VkPhysicalDeviceLimits` and `vkGetPhysicalDeviceFormatProperties` to `/data/uncharted-ps4/boot-trace.log`.
3. Command buffer pool, unified-memory transfer buffers, fences, textures, buffers, shaders (`SPIR-V`), graphics pipelines.
4. Render pass, copy pass, blit, push constants/UBO ring, and draw calls.
5. First triangle on `ps4_vk_wsi`, then first rendered game frame once C1–C3 game code links.
