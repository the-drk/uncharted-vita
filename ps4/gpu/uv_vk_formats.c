/*
 * E5 foundation: SDL_GPU -> Vulkan/RADV (Liverpool, gfx7) format and state mapping.
 *
 * Numeric values match the Vulkan 1.0/1.1 specification (vulkan_core.h).
 * All 17 texture formats audited in docs/E2-SDL-GPU-AUDIT.md are covered here.
 */
#include "uv_vk_formats.h"

/* VkFormat values (from vulkan_core.h) */
enum {
    UV_VK_FORMAT_UNDEFINED             = 0,
    UV_VK_FORMAT_R8_UNORM              = 9,
    UV_VK_FORMAT_R8G8B8A8_UNORM        = 37,
    UV_VK_FORMAT_R8G8B8A8_SNORM        = 38,
    UV_VK_FORMAT_R8G8B8A8_SRGB         = 43,
    UV_VK_FORMAT_R16G16_SFLOAT         = 83,
    UV_VK_FORMAT_R16G16B16A16_SFLOAT   = 97,
    UV_VK_FORMAT_R32_SFLOAT            = 100,
    UV_VK_FORMAT_R32G32_SFLOAT         = 103,
    UV_VK_FORMAT_R32G32B32A32_SFLOAT   = 109,
    UV_VK_FORMAT_B10G11R11_UFLOAT_PACK = 122,
    UV_VK_FORMAT_D24_UNORM_S8_UINT     = 129,
    UV_VK_FORMAT_D32_SFLOAT_S8_UINT    = 130,
    UV_VK_FORMAT_BC1_RGBA_UNORM_BLOCK  = 133,
    UV_VK_FORMAT_BC2_UNORM_BLOCK       = 135,
    UV_VK_FORMAT_BC3_UNORM_BLOCK       = 137,
    UV_VK_FORMAT_BC4_UNORM_BLOCK       = 139,
};

static const UvVkFormatInfo k_unknown = {
    UV_VK_FORMAT_UNDEFINED, 0, 0, 0, 0, UV_VK_FORMAT_UNDEFINED, "UNDEFINED"
};

const UvVkFormatInfo *uv_vk_format_info(SDL_GPUTextureFormat fmt) {
    static const UvVkFormatInfo k_r8_unorm = {
        UV_VK_FORMAT_R8_UNORM, 1, 0, 0, 1, UV_VK_FORMAT_R8_UNORM, "R8_UNORM"
    };
    static const UvVkFormatInfo k_rgba8_unorm = {
        UV_VK_FORMAT_R8G8B8A8_UNORM, 1, 0, 0, 4, UV_VK_FORMAT_R8G8B8A8_UNORM, "R8G8B8A8_UNORM"
    };
    static const UvVkFormatInfo k_rgba8_snorm = {
        UV_VK_FORMAT_R8G8B8A8_SNORM, 1, 0, 0, 4, UV_VK_FORMAT_R8G8B8A8_SNORM, "R8G8B8A8_SNORM"
    };
    static const UvVkFormatInfo k_rgba8_srgb = {
        UV_VK_FORMAT_R8G8B8A8_SRGB, 1, 0, 0, 4, UV_VK_FORMAT_R8G8B8A8_SRGB, "R8G8B8A8_UNORM_SRGB"
    };
    static const UvVkFormatInfo k_rg16f = {
        UV_VK_FORMAT_R16G16_SFLOAT, 1, 0, 0, 4, UV_VK_FORMAT_R16G16_SFLOAT, "R16G16_FLOAT"
    };
    static const UvVkFormatInfo k_rgba16f = {
        UV_VK_FORMAT_R16G16B16A16_SFLOAT, 1, 0, 0, 8, UV_VK_FORMAT_R16G16B16A16_SFLOAT, "R16G16B16A16_FLOAT"
    };
    static const UvVkFormatInfo k_r32f = {
        UV_VK_FORMAT_R32_SFLOAT, 1, 0, 0, 4, UV_VK_FORMAT_R32_SFLOAT, "R32_FLOAT"
    };
    static const UvVkFormatInfo k_rg32f = {
        UV_VK_FORMAT_R32G32_SFLOAT, 1, 0, 0, 8, UV_VK_FORMAT_R32G32_SFLOAT, "R32G32_FLOAT"
    };
    static const UvVkFormatInfo k_rgba32f = {
        UV_VK_FORMAT_R32G32B32A32_SFLOAT, 1, 0, 0, 16, UV_VK_FORMAT_R32G32B32A32_SFLOAT, "R32G32B32A32_FLOAT"
    };
    static const UvVkFormatInfo k_r11g11b10f = {
        UV_VK_FORMAT_B10G11R11_UFLOAT_PACK, 1, 0, 0, 4, UV_VK_FORMAT_B10G11R11_UFLOAT_PACK, "R11G11B10_UFLOAT"
    };
    /* AMD GCN / RADV does not expose D24_UNORM_S8_UINT; fall back to D32_SFLOAT_S8_UINT. */
    static const UvVkFormatInfo k_d24s8 = {
        UV_VK_FORMAT_D24_UNORM_S8_UINT, 0, 1, 0, 4, UV_VK_FORMAT_D32_SFLOAT_S8_UINT, "D24_UNORM_S8_UINT"
    };
    static const UvVkFormatInfo k_d32s8 = {
        UV_VK_FORMAT_D32_SFLOAT_S8_UINT, 1, 1, 0, 8, UV_VK_FORMAT_D32_SFLOAT_S8_UINT, "D32_FLOAT_S8_UINT"
    };
    static const UvVkFormatInfo k_bc1 = {
        UV_VK_FORMAT_BC1_RGBA_UNORM_BLOCK, 1, 0, 1, 8, UV_VK_FORMAT_BC1_RGBA_UNORM_BLOCK, "BC1_RGBA_UNORM"
    };
    static const UvVkFormatInfo k_bc2 = {
        UV_VK_FORMAT_BC2_UNORM_BLOCK, 1, 0, 1, 16, UV_VK_FORMAT_BC2_UNORM_BLOCK, "BC2_RGBA_UNORM"
    };
    static const UvVkFormatInfo k_bc3 = {
        UV_VK_FORMAT_BC3_UNORM_BLOCK, 1, 0, 1, 16, UV_VK_FORMAT_BC3_UNORM_BLOCK, "BC3_RGBA_UNORM"
    };
    static const UvVkFormatInfo k_bc4 = {
        UV_VK_FORMAT_BC4_UNORM_BLOCK, 1, 0, 1, 8, UV_VK_FORMAT_BC4_UNORM_BLOCK, "BC4_R_UNORM"
    };

    switch (fmt) {
        case SDL_GPU_TEXTUREFORMAT_R8_UNORM:               return &k_r8_unorm;
        case SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM:         return &k_rgba8_unorm;
        case SDL_GPU_TEXTUREFORMAT_R8G8B8A8_SNORM:         return &k_rgba8_snorm;
        case SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB:    return &k_rgba8_srgb;
        case SDL_GPU_TEXTUREFORMAT_R16G16_FLOAT:           return &k_rg16f;
        case SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT:     return &k_rgba16f;
        case SDL_GPU_TEXTUREFORMAT_R32_FLOAT:              return &k_r32f;
        case SDL_GPU_TEXTUREFORMAT_R32G32_FLOAT:           return &k_rg32f;
        case SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT:     return &k_rgba32f;
        case SDL_GPU_TEXTUREFORMAT_R11G11B10_UFLOAT:       return &k_r11g11b10f;
        case SDL_GPU_TEXTUREFORMAT_D24_UNORM_S8_UINT:      return &k_d24s8;
        case SDL_GPU_TEXTUREFORMAT_D32_FLOAT_S8_UINT:      return &k_d32s8;
        case SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM:         return &k_bc1;
        case SDL_GPU_TEXTUREFORMAT_BC2_RGBA_UNORM:         return &k_bc2;
        case SDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM:         return &k_bc3;
        case SDL_GPU_TEXTUREFORMAT_BC4_R_UNORM:            return &k_bc4;
        default:                                           return &k_unknown;
    }
}

uint32_t uv_vk_resolve_texture_format(SDL_GPUTextureFormat fmt) {
    const UvVkFormatInfo *info = uv_vk_format_info(fmt);
    if (info->supported_radv) return info->vk_format;
    return info->fallback_vk_format;
}

int uv_vk_format_supports_usage(SDL_GPUTextureFormat fmt, SDL_GPUTextureUsageFlags usage) {
    const UvVkFormatInfo *info = uv_vk_format_info(fmt);
    if (!info->supported_radv || info->vk_format == UV_VK_FORMAT_UNDEFINED) return 0;
    if (info->is_compressed) {
        /* BC formats are sampled-only on GCN/RADV. */
        if (usage & (SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET))
            return 0;
    }
    if (info->is_depth_stencil) {
        if (usage & SDL_GPU_TEXTUREUSAGE_COLOR_TARGET) return 0;
    } else {
        if (usage & SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET) return 0;
    }
    return 1;
}

uint32_t uv_vk_compare_op(SDL_GPUCompareOp op) {
    switch (op) {
        case SDL_GPU_COMPAREOP_NEVER:            return 0; /* VK_COMPARE_OP_NEVER */
        case SDL_GPU_COMPAREOP_LESS:             return 1;
        case SDL_GPU_COMPAREOP_EQUAL:            return 2;
        case SDL_GPU_COMPAREOP_LESS_OR_EQUAL:    return 3;
        case SDL_GPU_COMPAREOP_GREATER:          return 4;
        case SDL_GPU_COMPAREOP_NOT_EQUAL:        return 5;
        case SDL_GPU_COMPAREOP_GREATER_OR_EQUAL: return 6;
        case SDL_GPU_COMPAREOP_ALWAYS:           return 7;
        default:                                 return 7;
    }
}

uint32_t uv_vk_stencil_op(SDL_GPUStencilOp op) {
    switch (op) {
        case SDL_GPU_STENCILOP_KEEP:                return 0; /* VK_STENCIL_OP_KEEP */
        case SDL_GPU_STENCILOP_ZERO:                return 1;
        case SDL_GPU_STENCILOP_REPLACE:             return 2;
        case SDL_GPU_STENCILOP_INCREMENT_AND_CLAMP: return 3;
        case SDL_GPU_STENCILOP_DECREMENT_AND_CLAMP: return 4;
        case SDL_GPU_STENCILOP_INVERT:              return 5;
        case SDL_GPU_STENCILOP_INCREMENT_AND_WRAP:  return 6;
        case SDL_GPU_STENCILOP_DECREMENT_AND_WRAP:  return 7;
        default:                                    return 0;
    }
}

uint32_t uv_vk_blend_factor(SDL_GPUBlendFactor f) {
    switch (f) {
        case SDL_GPU_BLENDFACTOR_ZERO:                     return 0;
        case SDL_GPU_BLENDFACTOR_ONE:                      return 1;
        case SDL_GPU_BLENDFACTOR_SRC_COLOR:                return 2;
        case SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_COLOR:      return 3;
        case SDL_GPU_BLENDFACTOR_DST_COLOR:                return 4;
        case SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_COLOR:      return 5;
        case SDL_GPU_BLENDFACTOR_SRC_ALPHA:                return 6;
        case SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA:      return 7;
        case SDL_GPU_BLENDFACTOR_DST_ALPHA:                return 8;
        case SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_ALPHA:      return 9;
        case SDL_GPU_BLENDFACTOR_CONSTANT_COLOR:           return 10;
        case SDL_GPU_BLENDFACTOR_ONE_MINUS_CONSTANT_COLOR: return 11;
        case SDL_GPU_BLENDFACTOR_SRC_ALPHA_SATURATE:       return 14;
        default:                                           return 1;
    }
}

uint32_t uv_vk_blend_op(SDL_GPUBlendOp op) {
    switch (op) {
        case SDL_GPU_BLENDOP_ADD:              return 0;
        case SDL_GPU_BLENDOP_SUBTRACT:         return 1;
        case SDL_GPU_BLENDOP_REVERSE_SUBTRACT: return 2;
        case SDL_GPU_BLENDOP_MIN:              return 3;
        case SDL_GPU_BLENDOP_MAX:              return 4;
        default:                               return 0;
    }
}

uint32_t uv_vk_cull_mode(SDL_GPUCullMode mode) {
    switch (mode) {
        case SDL_GPU_CULLMODE_NONE:  return 0; /* VK_CULL_MODE_NONE */
        case SDL_GPU_CULLMODE_FRONT: return 1; /* VK_CULL_MODE_FRONT_BIT */
        case SDL_GPU_CULLMODE_BACK:  return 2; /* VK_CULL_MODE_BACK_BIT */
        default:                     return 0;
    }
}

uint32_t uv_vk_filter(SDL_GPUFilter filter) {
    return filter == SDL_GPU_FILTER_LINEAR ? 1u : 0u; /* VK_FILTER_LINEAR : NEAREST */
}

uint32_t uv_vk_mipmap_mode(SDL_GPUSamplerMipmapMode mode) {
    return mode == SDL_GPU_SAMPLERMIPMAPMODE_LINEAR ? 1u : 0u;
}

uint32_t uv_vk_address_mode(SDL_GPUSamplerAddressMode mode) {
    switch (mode) {
        case SDL_GPU_SAMPLERADDRESSMODE_REPEAT:          return 0;
        case SDL_GPU_SAMPLERADDRESSMODE_MIRRORED_REPEAT: return 1;
        case SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE:   return 2;
        default:                                         return 2;
    }
}

uint32_t uv_vk_load_op(SDL_GPULoadOp op) {
    switch (op) {
        case SDL_GPU_LOADOP_LOAD:      return 0;
        case SDL_GPU_LOADOP_CLEAR:     return 1;
        case SDL_GPU_LOADOP_DONT_CARE: return 2;
        default:                       return 2;
    }
}

uint32_t uv_vk_store_op(SDL_GPUStoreOp op) {
    return op == SDL_GPU_STOREOP_STORE ? 0u : 1u; /* STORE : DONT_CARE */
}

uint32_t uv_vk_index_type(SDL_GPUIndexElementSize size) {
    return size == SDL_GPU_INDEXELEMENTSIZE_32BIT ? 1u : 0u; /* UINT32 : UINT16 */
}
