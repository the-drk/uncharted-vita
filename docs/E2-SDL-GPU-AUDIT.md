# E2: SDL_GPU API and feature audit (`src/gfx/`)

Generated from the imported abyssport runtime (`ec31146fd26e80fe64ef45a4052eb360b631d2ae`).
Task E2 from [WORK_PLAN.md](WORK_PLAN.md); input for E3 (RADV/Liverpool compatibility) and E4 (Vulkan backend decision).

## Key findings

- **`src/gfx/gfx_gpu.c` uses zero compute passes.** All compute calls live exclusively in `src/gfx/fsr/fsr.c` (optional post-processing, deferred per roadmap).
- **`SDL_GenerateMipmapsForGPUTexture` is only in `src/gfx/post.c`** (also optional, deferred).
- **No MSAA:** only `SDL_GPU_SAMPLECOUNT_1` is referenced (23 times).
- **No indirect draws:** only `SDL_DrawGPUPrimitives` (6) and `SDL_DrawGPUIndexedPrimitives` (2).
- **No vertex-attribute input buffers:** vertex shaders pull data from storage buffers (`SDL_BindGPUVertexStorageBuffers`, 2) alongside `SDL_BindGPUIndexBuffer` (2).
- **No swapchain calls inside `gfx_gpu.c`:** presentation is owned by the frontend (`ui/window.c` on desktop; VideoOut/ps4-kit WSI on PS4).
- **Total surface for the base path (`gfx_gpu.c` + `gpulock.c`):** 49 distinct `SDL_*GPU*` functions, 11 non-GPU `SDL_*` helpers, and 17 distinct texture formats (11 color, 2 depth/stencil, 4 BC compressed).

## `SDL_*` functions called in `src/gfx/gfx_gpu.c`

60 distinct identifiers, 416 call sites:

| Category | Function | Calls |
|---|---|---:|
| Device & drivers | `SDL_CreateGPUDevice` | 2 |
| | `SDL_CreateGPUDeviceWithProperties` | 1 |
| | `SDL_GetGPUDeviceDriver` | 4 |
| | `SDL_GetGPUDeviceProperties` | 2 |
| | `SDL_GetGPUShaderFormats` | 11 |
| | `SDL_GPUTextureSupportsFormat` | 5 |
| Command buffers & fences | `SDL_AcquireGPUCommandBuffer` | 22 |
| | `SDL_SubmitGPUCommandBuffer` | 12 |
| | `SDL_SubmitGPUCommandBufferAndAcquireFence` | 12 |
| | `SDL_QueryGPUFence` | 6 |
| | `SDL_WaitForGPUFences` | 14 |
| | `SDL_ReleaseGPUFence` | 17 |
| Render passes & state | `SDL_BeginGPURenderPass` | 6 |
| | `SDL_EndGPURenderPass` | 6 |
| | `SDL_BindGPUGraphicsPipeline` | 6 |
| | `SDL_BindGPUIndexBuffer` | 2 |
| | `SDL_BindGPUVertexSamplers` | 2 |
| | `SDL_BindGPUVertexStorageBuffers` | 2 |
| | `SDL_BindGPUFragmentSamplers` | 5 |
| | `SDL_BindGPUFragmentStorageBuffers` | 1 |
| | `SDL_PushGPUVertexUniformData` | 3 |
| | `SDL_PushGPUFragmentUniformData` | 4 |
| | `SDL_SetGPUViewport` | 4 |
| | `SDL_SetGPUScissor` | 4 |
| | `SDL_SetGPUStencilReference` | 2 |
| | `SDL_DrawGPUPrimitives` | 6 |
| | `SDL_DrawGPUIndexedPrimitives` | 2 |
| Copy & blit passes | `SDL_BeginGPUCopyPass` | 18 |
| | `SDL_EndGPUCopyPass` | 18 |
| | `SDL_UploadToGPUBuffer` | 5 |
| | `SDL_UploadToGPUTexture` | 7 |
| | `SDL_DownloadFromGPUBuffer` | 1 |
| | `SDL_DownloadFromGPUTexture` | 5 |
| | `SDL_CopyGPUTextureToTexture` | 4 |
| | `SDL_BlitGPUTexture` | 5 |
| Resources & pipelines | `SDL_CreateGPUBuffer` | 4 |
| | `SDL_CreateGPUTexture` | 19 |
| | `SDL_ReleaseGPUTexture` | 22 |
| | `SDL_CreateGPUSampler` | 3 |
| | `SDL_ReleaseGPUSampler` | 5 |
| | `SDL_CreateGPUShader` | 10 |
| | `SDL_ReleaseGPUShader` | 4 |
| | `SDL_CreateGPUGraphicsPipeline` | 5 |
| | `SDL_ReleaseGPUGraphicsPipeline` | 4 |
| | `SDL_CreateGPUTransferBuffer` | 17 |
| | `SDL_ReleaseGPUTransferBuffer` | 14 |
| | `SDL_MapGPUTransferBuffer` | 19 |
| | `SDL_UnmapGPUTransferBuffer` | 18 |
| Flag macro / misc | `SDL_GPUColorComponentFlags` | 1 |
| Non-GPU SDL helpers | `SDL_GetError` | 23 |
| | `SDL_GetTicksNS` | 8 |
| | `SDL_GetStringProperty` | 4 |
| | `SDL_SetBooleanProperty` | 3 |
| | `SDL_CreateProperties` / `SDL_DestroyProperties` | 1 / 1 |
| | `SDL_SetPointerProperty` / `SDL_SetStringProperty` | 1 / 1 |
| | `SDL_CreateSurfaceFrom` / `SDL_DestroySurface` / `SDL_SavePNG` | 1 / 1 / 1 |

## Texture formats used in `src/gfx/gfx_gpu.c`

| Kind | `SDL_GPU_TEXTUREFORMAT_*` | Refs |
|---|---|---:|
| Color (uncompressed) | `R8G8B8A8_UNORM` | 6 |
| | `R8G8B8A8_UNORM_SRGB` | 2 |
| | `R8G8B8A8_SNORM` | 2 |
| | `R8_UNORM` | 1 |
| | `R11G11B10_UFLOAT` | 4 |
| | `R16G16_FLOAT` | 2 |
| | `R16G16B16A16_FLOAT` | 2 |
| | `R32_FLOAT` | 1 |
| | `R32G32_FLOAT` | 3 |
| | `R32G32B32A32_FLOAT` | 7 |
| Depth / stencil | `D24_UNORM_S8_UINT` | 2 |
| | `D32_FLOAT_S8_UINT` | 1 |
| Compressed (BC) | `BC1_RGBA_UNORM`, `BC2_RGBA_UNORM`, `BC3_RGBA_UNORM`, `BC4_R_UNORM` | 1 each |
| Sentinel | `INVALID` | 4 |

All textures are `2D` (22 refs) or `2D_ARRAY` (3 refs) with `SAMPLECOUNT_1`. Usage flags: `SAMPLER` (19), `COLOR_TARGET` (13), `DEPTH_STENCIL_TARGET` (4).

## Features used in `src/gfx/gfx_gpu.c`

- **Shaders:** `SPIRV` (7 refs; `MSL`/`METALLIB` are macOS/iOS paths), `VERTEX` and `FRAGMENT` stages only.
- **Buffers:** `INDEX` (`16BIT` and `32BIT`), `GRAPHICS_STORAGE_READ` (3 refs), transfer `UPLOAD` (11) and `DOWNLOAD` (6).
- **Rasterizer:** `FILLMODE_FILL` only; `CULLMODE_{NONE,FRONT,BACK}`; `FRONTFACE_COUNTER_CLOCKWISE`.
- **Blend:** all standard ops (`ADD`, `SUBTRACT`, `REVERSE_SUBTRACT`, `MIN`, `MAX`) and factors (`ZERO`, `ONE`, `SRC/DST_COLOR`, `SRC/DST_ALPHA`, `ONE_MINUS_*`).
- **Depth/stencil:** all 8 compare ops; all 8 stencil ops (`KEEP`, `ZERO`, `REPLACE`, `INC/DEC_AND_{CLAMP,WRAP}`, `INVERT`).
- **Samplers:** `NEAREST`/`LINEAR` filter, `NEAREST`/`LINEAR` mipmap mode, `REPEAT`/`CLAMP_TO_EDGE`/`MIRRORED_REPEAT`.
- **Load/store ops:** `LOAD`, `CLEAR`, `DONT_CARE`; `STORE` (12 refs).

## Other `src/gfx/*.c` files

| File | Distinct `SDL_*` | Notes |
|---|---:|---|
| `gpulock.c` | 5 | Subset already in `gfx_gpu.c` (cmdbuf + fence submit/query/release) |
| `ssao.c` | 18 | Graphics pass only; subset already in `gfx_gpu.c` (optional post effect) |
| `post.c` | 18 | Adds `SDL_GenerateMipmapsForGPUTexture` (optional post effect) |
| `fsr/fsr.c` | 32 | **Only** user of compute (`SDL_BeginGPUComputePass`, `SDL_CreateGPUComputePipeline`, `SDL_BindGPUCompute*`, `SDL_PushGPUComputeUniformData`, `SDL_DispatchGPUCompute`); deferred per roadmap |

## Implication for E3/E4

Because the base rendering path (`gfx_gpu.c` + `gpulock.c`) has no compute, no MSAA, no mipmap generation, no vertex-attribute layouts, and no swapchain ownership, **option (b) (a minimal `SDL_GPU` shim directly on Vulkan/RADV)** is a bounded ~45-function surface. E3 should verify the 17 texture formats above (especially `D24_UNORM_S8_UINT` vs `D32_FLOAT_S8_UINT`, `R11G11B10_UFLOAT`, and `BC1..4`) and vertex/fragment storage buffer limits on Liverpool (GCN 1.1) under RADV.
