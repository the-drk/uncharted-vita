/*
 * E5 SDL_GPU C API shim: implements the base SDL_*GPU* surface audited in
 * docs/E2-SDL-GPU-AUDIT.md directly on top of ps4/gpu/uv_vk_shim.h (RADV).
 *
 * All SDL_GPU* opaque pointers alias their corresponding UvVk* handles directly
 * (no wrapper allocations or double indirection).
 */
#include <SDL3/SDL.h>
#include <string.h>

#include "uv_vk_shim.h"

/* ---------------------------------------------------------------- device */

SDL_GPUDevice *SDL_CreateGPUDevice(SDL_GPUShaderFormat format_flags, bool debug_mode,
                                   const char *name) {
    (void)name;
    return (SDL_GPUDevice *)uv_vk_create_device(format_flags, debug_mode);
}

SDL_GPUDevice *SDL_CreateGPUDeviceWithProperties(SDL_PropertiesID props) {
    (void)props;
    return (SDL_GPUDevice *)uv_vk_create_device(SDL_GPU_SHADERFORMAT_SPIRV, false);
}

void SDL_DestroyGPUDevice(SDL_GPUDevice *device) {
    uv_vk_destroy_device((UvVkDevice *)device);
}

const char *SDL_GetGPUDeviceDriver(SDL_GPUDevice *device) {
    return uv_vk_device_driver((const UvVkDevice *)device);
}

SDL_GPUShaderFormat SDL_GetGPUShaderFormats(SDL_GPUDevice *device) {
    return uv_vk_shader_formats((const UvVkDevice *)device);
}

SDL_PropertiesID SDL_GetGPUDeviceProperties(SDL_GPUDevice *device) {
    (void)device;
    return 1u; /* static device property bag handled in uv_sdl_stubs.c */
}

bool SDL_GPUTextureSupportsFormat(SDL_GPUDevice *device,
                                 SDL_GPUTextureFormat format,
                                 SDL_GPUTextureType type,
                                 SDL_GPUTextureUsageFlags usage) {
    (void)type;
    return uv_vk_texture_supports_format((UvVkDevice *)device, format, usage);
}

/* ---------------------------------------------------------------- cmdbuf & fences */

SDL_GPUCommandBuffer *SDL_AcquireGPUCommandBuffer(SDL_GPUDevice *device) {
    return (SDL_GPUCommandBuffer *)uv_vk_acquire_command_buffer((UvVkDevice *)device);
}

bool SDL_SubmitGPUCommandBuffer(SDL_GPUCommandBuffer *command_buffer) {
    return uv_vk_submit_command_buffer((UvVkCommandBuffer *)command_buffer);
}

SDL_GPUFence *SDL_SubmitGPUCommandBufferAndAcquireFence(SDL_GPUCommandBuffer *command_buffer) {
    return (SDL_GPUFence *)uv_vk_submit_command_buffer_and_acquire_fence(
        (UvVkCommandBuffer *)command_buffer);
}

bool SDL_QueryGPUFence(SDL_GPUDevice *device, SDL_GPUFence *fence) {
    return uv_vk_query_fence((UvVkDevice *)device, (UvVkFence *)fence);
}

bool SDL_WaitForGPUFences(SDL_GPUDevice *device, bool wait_all,
                          SDL_GPUFence *const *fences, Uint32 num_fences) {
    return uv_vk_wait_for_fences((UvVkDevice *)device, wait_all,
                                 (UvVkFence *const *)fences, num_fences);
}

void SDL_ReleaseGPUFence(SDL_GPUDevice *device, SDL_GPUFence *fence) {
    uv_vk_release_fence((UvVkDevice *)device, (UvVkFence *)fence);
}

/* ---------------------------------------------------------------- resources */

SDL_GPUBuffer *SDL_CreateGPUBuffer(SDL_GPUDevice *device,
                                   const SDL_GPUBufferCreateInfo *createinfo) {
    return (SDL_GPUBuffer *)uv_vk_create_buffer((UvVkDevice *)device, createinfo);
}

void SDL_ReleaseGPUBuffer(SDL_GPUDevice *device, SDL_GPUBuffer *buffer) {
    uv_vk_release_buffer((UvVkDevice *)device, (UvVkBuffer *)buffer);
}

SDL_GPUTexture *SDL_CreateGPUTexture(SDL_GPUDevice *device,
                                     const SDL_GPUTextureCreateInfo *createinfo) {
    return (SDL_GPUTexture *)uv_vk_create_texture((UvVkDevice *)device, createinfo);
}

void SDL_ReleaseGPUTexture(SDL_GPUDevice *device, SDL_GPUTexture *texture) {
    uv_vk_release_texture((UvVkDevice *)device, (UvVkTexture *)texture);
}

SDL_GPUSampler *SDL_CreateGPUSampler(SDL_GPUDevice *device,
                                     const SDL_GPUSamplerCreateInfo *createinfo) {
    return (SDL_GPUSampler *)uv_vk_create_sampler((UvVkDevice *)device, createinfo);
}

void SDL_ReleaseGPUSampler(SDL_GPUDevice *device, SDL_GPUSampler *sampler) {
    uv_vk_release_sampler((UvVkDevice *)device, (UvVkSampler *)sampler);
}

SDL_GPUShader *SDL_CreateGPUShader(SDL_GPUDevice *device,
                                   const SDL_GPUShaderCreateInfo *createinfo) {
    return (SDL_GPUShader *)uv_vk_create_shader((UvVkDevice *)device, createinfo);
}

void SDL_ReleaseGPUShader(SDL_GPUDevice *device, SDL_GPUShader *shader) {
    uv_vk_release_shader((UvVkDevice *)device, (UvVkShader *)shader);
}

SDL_GPUGraphicsPipeline *SDL_CreateGPUGraphicsPipeline(
    SDL_GPUDevice *device, const SDL_GPUGraphicsPipelineCreateInfo *createinfo) {
    return (SDL_GPUGraphicsPipeline *)uv_vk_create_graphics_pipeline(
        (UvVkDevice *)device, createinfo);
}

void SDL_ReleaseGPUGraphicsPipeline(SDL_GPUDevice *device,
                                    SDL_GPUGraphicsPipeline *graphics_pipeline) {
    uv_vk_release_graphics_pipeline((UvVkDevice *)device,
                                    (UvVkGraphicsPipeline *)graphics_pipeline);
}

SDL_GPUTransferBuffer *SDL_CreateGPUTransferBuffer(
    SDL_GPUDevice *device, const SDL_GPUTransferBufferCreateInfo *createinfo) {
    return (SDL_GPUTransferBuffer *)uv_vk_create_transfer_buffer(
        (UvVkDevice *)device, createinfo);
}

void *SDL_MapGPUTransferBuffer(SDL_GPUDevice *device,
                               SDL_GPUTransferBuffer *transfer_buffer, bool cycle) {
    return uv_vk_map_transfer_buffer((UvVkDevice *)device,
                                     (UvVkTransferBuffer *)transfer_buffer, cycle);
}

void SDL_UnmapGPUTransferBuffer(SDL_GPUDevice *device,
                                SDL_GPUTransferBuffer *transfer_buffer) {
    uv_vk_unmap_transfer_buffer((UvVkDevice *)device,
                                (UvVkTransferBuffer *)transfer_buffer);
}

void SDL_ReleaseGPUTransferBuffer(SDL_GPUDevice *device,
                                  SDL_GPUTransferBuffer *transfer_buffer) {
    uv_vk_release_transfer_buffer((UvVkDevice *)device,
                                  (UvVkTransferBuffer *)transfer_buffer);
}

/* ---------------------------------------------------------------- copy & blit */

SDL_GPUCopyPass *SDL_BeginGPUCopyPass(SDL_GPUCommandBuffer *command_buffer) {
    /* On Vulkan, copy commands record straight onto the active VkCommandBuffer. */
    return (SDL_GPUCopyPass *)command_buffer;
}

void SDL_EndGPUCopyPass(SDL_GPUCopyPass *copy_pass) {
    (void)copy_pass;
}

void SDL_UploadToGPUBuffer(SDL_GPUCopyPass *copy_pass,
                           const SDL_GPUTransferBufferLocation *source,
                           const SDL_GPUBufferRegion *destination, bool cycle) {
    (void)cycle;
    if (!copy_pass || !source || !destination) return;
    uv_vk_cmd_upload_buffer((UvVkCommandBuffer *)copy_pass,
                            (UvVkTransferBuffer *)source->transfer_buffer, source->offset,
                            (UvVkBuffer *)destination->buffer, destination->offset,
                            destination->size);
}

void SDL_DownloadFromGPUBuffer(SDL_GPUCopyPass *copy_pass,
                               const SDL_GPUBufferRegion *source,
                               const SDL_GPUTransferBufferLocation *destination) {
    if (!copy_pass || !source || !destination) return;
    uv_vk_cmd_download_buffer((UvVkCommandBuffer *)copy_pass,
                              (UvVkBuffer *)source->buffer, source->offset,
                              (UvVkTransferBuffer *)destination->transfer_buffer,
                              destination->offset, source->size);
}

void SDL_UploadToGPUTexture(SDL_GPUCopyPass *copy_pass,
                            const SDL_GPUTextureTransferInfo *source,
                            const SDL_GPUTextureRegion *destination, bool cycle) {
    uv_vk_cmd_upload_texture((UvVkCommandBuffer *)copy_pass, source, destination, cycle);
}

void SDL_DownloadFromGPUTexture(SDL_GPUCopyPass *copy_pass,
                                const SDL_GPUTextureRegion *source,
                                const SDL_GPUTextureTransferInfo *destination) {
    uv_vk_cmd_download_texture((UvVkCommandBuffer *)copy_pass, source, destination);
}

void SDL_CopyGPUTextureToTexture(SDL_GPUCopyPass *copy_pass,
                                 const SDL_GPUTextureLocation *source,
                                 const SDL_GPUTextureLocation *destination,
                                 Uint32 w, Uint32 h, Uint32 d, bool cycle) {
    uv_vk_cmd_copy_texture((UvVkCommandBuffer *)copy_pass, source, destination, w, h, d, cycle);
}

void SDL_BlitGPUTexture(SDL_GPUCommandBuffer *command_buffer, const SDL_GPUBlitInfo *info) {
    uv_vk_cmd_blit_texture((UvVkCommandBuffer *)command_buffer, info);
}

/* ---------------------------------------------------------------- render pass & draws */

SDL_GPURenderPass *SDL_BeginGPURenderPass(
    SDL_GPUCommandBuffer *command_buffer,
    const SDL_GPUColorTargetInfo *color_target_infos,
    Uint32 num_color_targets,
    const SDL_GPUDepthStencilTargetInfo *depth_stencil_target_info) {
    return (SDL_GPURenderPass *)uv_vk_begin_render_pass(
        (UvVkCommandBuffer *)command_buffer,
        color_target_infos, num_color_targets, depth_stencil_target_info);
}

void SDL_EndGPURenderPass(SDL_GPURenderPass *render_pass) {
    uv_vk_end_render_pass((UvVkRenderPass *)render_pass);
}

void SDL_BindGPUGraphicsPipeline(SDL_GPURenderPass *render_pass,
                                 SDL_GPUGraphicsPipeline *graphics_pipeline) {
    uv_vk_bind_graphics_pipeline((UvVkRenderPass *)render_pass,
                                 (UvVkGraphicsPipeline *)graphics_pipeline);
}

void SDL_BindGPUIndexBuffer(SDL_GPURenderPass *render_pass,
                            const SDL_GPUBufferBinding *binding,
                            SDL_GPUIndexElementSize index_element_size) {
    uv_vk_bind_index_buffer((UvVkRenderPass *)render_pass, binding, index_element_size);
}

void SDL_BindGPUVertexSamplers(SDL_GPURenderPass *render_pass, Uint32 first_slot,
                               const SDL_GPUTextureSamplerBinding *texture_sampler_bindings,
                               Uint32 num_bindings) {
    uv_vk_bind_vertex_samplers((UvVkRenderPass *)render_pass, first_slot,
                               texture_sampler_bindings, num_bindings);
}

void SDL_BindGPUVertexStorageBuffers(SDL_GPURenderPass *render_pass, Uint32 first_slot,
                                     SDL_GPUBuffer *const *storage_buffers,
                                     Uint32 num_bindings) {
    uv_vk_bind_vertex_storage_buffers((UvVkRenderPass *)render_pass, first_slot,
                                      (UvVkBuffer *const *)storage_buffers, num_bindings);
}

void SDL_BindGPUFragmentSamplers(SDL_GPURenderPass *render_pass, Uint32 first_slot,
                                 const SDL_GPUTextureSamplerBinding *texture_sampler_bindings,
                                 Uint32 num_bindings) {
    uv_vk_bind_fragment_samplers((UvVkRenderPass *)render_pass, first_slot,
                                 texture_sampler_bindings, num_bindings);
}

void SDL_BindGPUFragmentStorageBuffers(SDL_GPURenderPass *render_pass, Uint32 first_slot,
                                       SDL_GPUBuffer *const *storage_buffers,
                                       Uint32 num_bindings) {
    uv_vk_bind_fragment_storage_buffers((UvVkRenderPass *)render_pass, first_slot,
                                        (UvVkBuffer *const *)storage_buffers, num_bindings);
}

void SDL_PushGPUVertexUniformData(SDL_GPUCommandBuffer *command_buffer, Uint32 slot_index,
                                  const void *data, Uint32 length) {
    uv_vk_push_vertex_uniform((UvVkCommandBuffer *)command_buffer, slot_index, data, length);
}

void SDL_PushGPUFragmentUniformData(SDL_GPUCommandBuffer *command_buffer, Uint32 slot_index,
                                    const void *data, Uint32 length) {
    uv_vk_push_fragment_uniform((UvVkCommandBuffer *)command_buffer, slot_index, data, length);
}

void SDL_SetGPUViewport(SDL_GPURenderPass *render_pass, const SDL_GPUViewport *viewport) {
    uv_vk_set_viewport((UvVkRenderPass *)render_pass, viewport);
}

void SDL_SetGPUScissor(SDL_GPURenderPass *render_pass, const SDL_Rect *scissor) {
    uv_vk_set_scissor((UvVkRenderPass *)render_pass, scissor);
}

void SDL_SetGPUStencilReference(SDL_GPURenderPass *render_pass, Uint8 reference) {
    uv_vk_set_stencil_reference((UvVkRenderPass *)render_pass, reference);
}

void SDL_DrawGPUPrimitives(SDL_GPURenderPass *render_pass, Uint32 num_vertices,
                           Uint32 num_instances, Uint32 first_vertex, Uint32 first_instance) {
    uv_vk_draw_primitives((UvVkRenderPass *)render_pass, num_vertices, num_instances,
                          first_vertex, first_instance);
}

void SDL_DrawGPUIndexedPrimitives(SDL_GPURenderPass *render_pass, Uint32 num_indices,
                                  Uint32 num_instances, Uint32 first_index,
                                  Sint32 vertex_offset, Uint32 first_instance) {
    uv_vk_draw_indexed_primitives((UvVkRenderPass *)render_pass, num_indices, num_instances,
                                  first_index, vertex_offset, first_instance);
}

/* ---------------------------------------------------------------- deferred post/compute stubs */

SDL_GPUComputePass *SDL_BeginGPUComputePass(
    SDL_GPUCommandBuffer *command_buffer,
    const SDL_GPUStorageTextureReadWriteBinding *storage_texture_bindings,
    Uint32 num_storage_texture_bindings,
    const SDL_GPUStorageBufferReadWriteBinding *storage_buffer_bindings,
    Uint32 num_storage_buffer_bindings) {
    (void)command_buffer; (void)storage_texture_bindings; (void)num_storage_texture_bindings;
    (void)storage_buffer_bindings; (void)num_storage_buffer_bindings;
    return NULL;
}

void SDL_EndGPUComputePass(SDL_GPUComputePass *compute_pass) { (void)compute_pass; }
SDL_GPUComputePipeline *SDL_CreateGPUComputePipeline(
    SDL_GPUDevice *device, const SDL_GPUComputePipelineCreateInfo *createinfo) {
    (void)device; (void)createinfo;
    return NULL;
}
void SDL_BindGPUComputePipeline(SDL_GPUComputePass *compute_pass,
                                SDL_GPUComputePipeline *compute_pipeline) {
    (void)compute_pass; (void)compute_pipeline;
}
void SDL_BindGPUComputeSamplers(SDL_GPUComputePass *compute_pass, Uint32 first_slot,
                                const SDL_GPUTextureSamplerBinding *bindings,
                                Uint32 num_bindings) {
    (void)compute_pass; (void)first_slot; (void)bindings; (void)num_bindings;
}
void SDL_BindGPUComputeStorageBuffers(SDL_GPUComputePass *compute_pass, Uint32 first_slot,
                                      SDL_GPUBuffer *const *buffers, Uint32 num_bindings) {
    (void)compute_pass; (void)first_slot; (void)buffers; (void)num_bindings;
}
void SDL_PushGPUComputeUniformData(SDL_GPUCommandBuffer *command_buffer, Uint32 slot_index,
                                     const void *data, Uint32 length) {
    (void)command_buffer; (void)slot_index; (void)data; (void)length;
}
void SDL_DispatchGPUCompute(SDL_GPUComputePass *compute_pass, Uint32 gx, Uint32 gy, Uint32 gz) {
    (void)compute_pass; (void)gx; (void)gy; (void)gz;
}
void SDL_GenerateMipmapsForGPUTexture(SDL_GPUCommandBuffer *command_buffer,
                                      SDL_GPUTexture *texture) {
    (void)command_buffer; (void)texture;
}
