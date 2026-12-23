/*
 * E5 core: thin SDL_GPU-shaped Vulkan/RADV shim targeting ps4-kit's statically
 * linked RADV (ps4kit::vk_get_instance_proc_addr).
 *
 * Implements device lifecycle, Liverpool format-capability queries, single-queue
 * command buffers, fences, and unified-memory transfer buffers.
 * See docs/E2-SDL-GPU-AUDIT.md, docs/E3-RADV-AUDIT.md, and docs/E4-GRAPHICS-DECISION.md.
 */
#ifndef UV_PS4_VK_SHIM_H
#define UV_PS4_VK_SHIM_H

#include <stdbool.h>
#include <stdint.h>
#include <SDL3/SDL_gpu.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct UvVkDevice UvVkDevice;
typedef struct UvVkCommandBuffer UvVkCommandBuffer;
typedef struct UvVkFence UvVkFence;
typedef struct UvVkTransferBuffer UvVkTransferBuffer;

/* Device lifecycle & queries */
UvVkDevice *uv_vk_create_device(SDL_GPUShaderFormat formats, bool debug_mode);
void        uv_vk_destroy_device(UvVkDevice *dev);
const char *uv_vk_device_driver(const UvVkDevice *dev);
SDL_GPUShaderFormat uv_vk_shader_formats(const UvVkDevice *dev);
bool        uv_vk_texture_supports_format(UvVkDevice *dev,
                                          SDL_GPUTextureFormat format,
                                          SDL_GPUTextureUsageFlags usage);

/* Command buffers & fences (single in-order graphics queue) */
UvVkCommandBuffer *uv_vk_acquire_command_buffer(UvVkDevice *dev);
bool               uv_vk_submit_command_buffer(UvVkCommandBuffer *cmd);
UvVkFence         *uv_vk_submit_command_buffer_and_acquire_fence(UvVkCommandBuffer *cmd);
bool               uv_vk_query_fence(UvVkDevice *dev, UvVkFence *fence);
bool               uv_vk_wait_for_fences(UvVkDevice *dev, bool wait_all,
                                         UvVkFence *const *fences, uint32_t count);
void               uv_vk_release_fence(UvVkDevice *dev, UvVkFence *fence);

typedef struct UvVkBuffer UvVkBuffer;
typedef struct UvVkTexture UvVkTexture;
typedef struct UvVkSampler UvVkSampler;
typedef struct UvVkShader UvVkShader;

/* Transfer buffers (host-visible unified GDDR5 memory on PS4) */
UvVkTransferBuffer *uv_vk_create_transfer_buffer(UvVkDevice *dev,
                                                 const SDL_GPUTransferBufferCreateInfo *info);
void               *uv_vk_map_transfer_buffer(UvVkDevice *dev, UvVkTransferBuffer *tb, bool cycle);
void                uv_vk_unmap_transfer_buffer(UvVkDevice *dev, UvVkTransferBuffer *tb);
void                uv_vk_release_transfer_buffer(UvVkDevice *dev, UvVkTransferBuffer *tb);

/* GPU buffers (index + read-only graphics storage) */
UvVkBuffer *uv_vk_create_buffer(UvVkDevice *dev, const SDL_GPUBufferCreateInfo *info);
void        uv_vk_release_buffer(UvVkDevice *dev, UvVkBuffer *buf);

/* GPU textures (2D / 2D_ARRAY, color, depth/stencil, BC1..4) */
UvVkTexture *uv_vk_create_texture(UvVkDevice *dev, const SDL_GPUTextureCreateInfo *info);
void         uv_vk_release_texture(UvVkDevice *dev, UvVkTexture *tex);

/* Samplers & SPIR-V shaders */
UvVkSampler *uv_vk_create_sampler(UvVkDevice *dev, const SDL_GPUSamplerCreateInfo *info);
void         uv_vk_release_sampler(UvVkDevice *dev, UvVkSampler *smp);
UvVkShader  *uv_vk_create_shader(UvVkDevice *dev, const SDL_GPUShaderCreateInfo *info);
void         uv_vk_release_shader(UvVkDevice *dev, UvVkShader *sh);

/* Copy helpers (recorded into an active command buffer) */
void uv_vk_cmd_upload_buffer(UvVkCommandBuffer *cmd,
                             UvVkTransferBuffer *src, uint32_t src_offset,
                             UvVkBuffer *dst, uint32_t dst_offset,
                             uint32_t size);
void uv_vk_cmd_download_buffer(UvVkCommandBuffer *cmd,
                               UvVkBuffer *src, uint32_t src_offset,
                               UvVkTransferBuffer *dst, uint32_t dst_offset,
                               uint32_t size);

#ifdef __cplusplus
}
#endif
#endif
