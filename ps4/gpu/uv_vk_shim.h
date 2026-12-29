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
const char *uv_vk_device_name(const UvVkDevice *dev);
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
typedef struct UvVkGraphicsPipeline UvVkGraphicsPipeline;
typedef struct UvVkRenderPass UvVkRenderPass;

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

/* Graphics pipelines */
UvVkGraphicsPipeline *uv_vk_create_graphics_pipeline(UvVkDevice *dev,
                                                     const SDL_GPUGraphicsPipelineCreateInfo *info);
void                  uv_vk_release_graphics_pipeline(UvVkDevice *dev, UvVkGraphicsPipeline *pipe);

/* Copy helpers (recorded into an active command buffer) */
void uv_vk_cmd_upload_buffer(UvVkCommandBuffer *cmd,
                             UvVkTransferBuffer *src, uint32_t src_offset,
                             UvVkBuffer *dst, uint32_t dst_offset,
                             uint32_t size);
void uv_vk_cmd_download_buffer(UvVkCommandBuffer *cmd,
                               UvVkBuffer *src, uint32_t src_offset,
                               UvVkTransferBuffer *dst, uint32_t dst_offset,
                               uint32_t size);
void uv_vk_cmd_upload_texture(UvVkCommandBuffer *cmd,
                              const SDL_GPUTextureTransferInfo *src,
                              const SDL_GPUTextureRegion *dst,
                              bool cycle);
void uv_vk_cmd_download_texture(UvVkCommandBuffer *cmd,
                                const SDL_GPUTextureRegion *src,
                                const SDL_GPUTextureTransferInfo *dst);
void uv_vk_cmd_copy_texture(UvVkCommandBuffer *cmd,
                            const SDL_GPUTextureLocation *src,
                            const SDL_GPUTextureLocation *dst,
                            uint32_t w, uint32_t h, uint32_t d,
                            bool cycle);
void uv_vk_cmd_blit_texture(UvVkCommandBuffer *cmd, const SDL_GPUBlitInfo *info);

/* Uniform ring buffer push (Set 1 for vertex, Set 3 for fragment; matches usse_spirv.c) */
void uv_vk_push_vertex_uniform(UvVkCommandBuffer *cmd, uint32_t slot,
                               const void *data, uint32_t length);
void uv_vk_push_fragment_uniform(UvVkCommandBuffer *cmd, uint32_t slot,
                                 const void *data, uint32_t length);
void uv_vk_reset_descriptor_pools(UvVkDevice *dev);

/* Render pass, dynamic state, binding, and draws */
UvVkRenderPass *uv_vk_begin_render_pass(UvVkCommandBuffer *cmd,
                                        const SDL_GPUColorTargetInfo *color_targets,
                                        uint32_t num_color_targets,
                                        const SDL_GPUDepthStencilTargetInfo *depth_stencil_target);
void uv_vk_end_render_pass(UvVkRenderPass *pass);
void uv_vk_bind_graphics_pipeline(UvVkRenderPass *pass, UvVkGraphicsPipeline *pipe);
void uv_vk_bind_index_buffer(UvVkRenderPass *pass, const SDL_GPUBufferBinding *binding,
                             SDL_GPUIndexElementSize index_element_size);
void uv_vk_bind_vertex_samplers(UvVkRenderPass *pass, uint32_t first_slot,
                                const SDL_GPUTextureSamplerBinding *bindings, uint32_t count);
void uv_vk_bind_vertex_storage_buffers(UvVkRenderPass *pass, uint32_t first_slot,
                                       UvVkBuffer *const *buffers, uint32_t count);
void uv_vk_bind_fragment_samplers(UvVkRenderPass *pass, uint32_t first_slot,
                                  const SDL_GPUTextureSamplerBinding *bindings, uint32_t count);
void uv_vk_bind_fragment_storage_buffers(UvVkRenderPass *pass, uint32_t first_slot,
                                         UvVkBuffer *const *buffers, uint32_t count);
void uv_vk_set_viewport(UvVkRenderPass *pass, const SDL_GPUViewport *viewport);
void uv_vk_set_scissor(UvVkRenderPass *pass, const SDL_Rect *scissor);
void uv_vk_set_stencil_reference(UvVkRenderPass *pass, uint8_t reference);
void uv_vk_draw_primitives(UvVkRenderPass *pass, uint32_t num_vertices, uint32_t num_instances,
                           uint32_t first_vertex, uint32_t first_instance);
void uv_vk_draw_indexed_primitives(UvVkRenderPass *pass, uint32_t num_indices,
                                   uint32_t num_instances, uint32_t first_index,
                                   int32_t vertex_offset, uint32_t first_instance);

#ifdef __cplusplus
}
#endif
#endif
