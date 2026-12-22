/*
 * E5 foundation: SDL_GPU -> Vulkan/RADV (Liverpool, gfx7) format and state mapping.
 *
 * Uses exact numeric VkFormat values from the Vulkan 1.0/1.1 specification so the
 * mapping tables compile and unit-test on any host without requiring Vulkan headers.
 * See docs/E2-SDL-GPU-AUDIT.md, docs/E3-RADV-AUDIT.md, and docs/E4-GRAPHICS-DECISION.md.
 */
#ifndef UV_PS4_VK_FORMATS_H
#define UV_PS4_VK_FORMATS_H

#include <stdint.h>
#include <SDL3/SDL_gpu.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct UvVkFormatInfo {
    uint32_t vk_format;          /* VkFormat numeric value (0 == VK_FORMAT_UNDEFINED) */
    uint8_t  supported_radv;     /* 1 if supported natively on Liverpool (gfx7) RADV */
    uint8_t  is_depth_stencil;   /* 1 if depth/stencil attachment format */
    uint8_t  is_compressed;      /* 1 if BC1..BC4 block-compressed */
    uint8_t  block_bytes;        /* bytes per texel (uncompressed) or per 4x4 block (BC) */
    uint32_t fallback_vk_format; /* preferred fallback when supported_radv == 0 */
    const char *name;
} UvVkFormatInfo;

/* Returns Liverpool/RADV mapping info for an SDL_GPUTextureFormat.
 * Always returns a non-NULL pointer (unknown formats map to VK_FORMAT_UNDEFINED). */
const UvVkFormatInfo *uv_vk_format_info(SDL_GPUTextureFormat fmt);

/* Returns the VkFormat to allocate on RADV, applying documented Liverpool fallbacks
 * (currently D24_UNORM_S8_UINT -> D32_SFLOAT_S8_UINT). */
uint32_t uv_vk_resolve_texture_format(SDL_GPUTextureFormat fmt);

/* Returns 1 if the format is natively supported on Liverpool for the requested usage. */
int uv_vk_format_supports_usage(SDL_GPUTextureFormat fmt, SDL_GPUTextureUsageFlags usage);

/* Enum mappings (return standard Vk* numeric values). */
uint32_t uv_vk_compare_op(SDL_GPUCompareOp op);
uint32_t uv_vk_stencil_op(SDL_GPUStencilOp op);
uint32_t uv_vk_blend_factor(SDL_GPUBlendFactor f);
uint32_t uv_vk_blend_op(SDL_GPUBlendOp op);
uint32_t uv_vk_cull_mode(SDL_GPUCullMode mode);
uint32_t uv_vk_filter(SDL_GPUFilter filter);
uint32_t uv_vk_mipmap_mode(SDL_GPUSamplerMipmapMode mode);
uint32_t uv_vk_address_mode(SDL_GPUSamplerAddressMode mode);
uint32_t uv_vk_load_op(SDL_GPULoadOp op);
uint32_t uv_vk_store_op(SDL_GPUStoreOp op);
uint32_t uv_vk_index_type(SDL_GPUIndexElementSize size);

#ifdef __cplusplus
}
#endif
#endif
