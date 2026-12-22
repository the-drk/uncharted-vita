/*
 * Host unit test for ps4/gpu/uv_vk_formats.{h,c}.
 * Runs in CI against the pinned SDL 3.4.20 headers (no Vulkan or OpenOrbis required).
 */
#include <assert.h>
#include <stdio.h>
#include "../../ps4/gpu/uv_vk_formats.h"

int main(void) {
    /* Verify all 16 valid formats audited in E2 resolve to non-UNDEFINED VkFormats. */
    const SDL_GPUTextureFormat all[] = {
        SDL_GPU_TEXTUREFORMAT_R8_UNORM,
        SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
        SDL_GPU_TEXTUREFORMAT_R8G8B8A8_SNORM,
        SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB,
        SDL_GPU_TEXTUREFORMAT_R16G16_FLOAT,
        SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT,
        SDL_GPU_TEXTUREFORMAT_R32_FLOAT,
        SDL_GPU_TEXTUREFORMAT_R32G32_FLOAT,
        SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT,
        SDL_GPU_TEXTUREFORMAT_R11G11B10_UFLOAT,
        SDL_GPU_TEXTUREFORMAT_D24_UNORM_S8_UINT,
        SDL_GPU_TEXTUREFORMAT_D32_FLOAT_S8_UINT,
        SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM,
        SDL_GPU_TEXTUREFORMAT_BC2_RGBA_UNORM,
        SDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM,
        SDL_GPU_TEXTUREFORMAT_BC4_R_UNORM,
    };
    const size_t n = sizeof(all) / sizeof(all[0]);
    for (size_t i = 0; i < n; ++i) {
        const UvVkFormatInfo *info = uv_vk_format_info(all[i]);
        assert(info != NULL);
        assert(info->vk_format != 0);
        assert(uv_vk_resolve_texture_format(all[i]) != 0);
    }

    /* D24_UNORM_S8_UINT must be reported unsupported on RADV and resolve to D32_SFLOAT_S8_UINT (130). */
    assert(uv_vk_format_supports_usage(SDL_GPU_TEXTUREFORMAT_D24_UNORM_S8_UINT,
                                       SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET) == 0);
    assert(uv_vk_resolve_texture_format(SDL_GPU_TEXTUREFORMAT_D24_UNORM_S8_UINT) == 130u);

    /* D32_FLOAT_S8_UINT is native for depth/stencil, rejected as color target. */
    assert(uv_vk_format_supports_usage(SDL_GPU_TEXTUREFORMAT_D32_FLOAT_S8_UINT,
                                       SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET) == 1);
    assert(uv_vk_format_supports_usage(SDL_GPU_TEXTUREFORMAT_D32_FLOAT_S8_UINT,
                                       SDL_GPU_TEXTUREUSAGE_COLOR_TARGET) == 0);

    /* BC formats are sampled-only. */
    assert(uv_vk_format_supports_usage(SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM,
                                       SDL_GPU_TEXTUREUSAGE_SAMPLER) == 1);
    assert(uv_vk_format_supports_usage(SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM,
                                       SDL_GPU_TEXTUREUSAGE_COLOR_TARGET) == 0);

    /* Enum sanity checks (exact Vulkan 1.0 numeric values). */
    assert(uv_vk_compare_op(SDL_GPU_COMPAREOP_ALWAYS) == 7u);
    assert(uv_vk_stencil_op(SDL_GPU_STENCILOP_REPLACE) == 2u);
    assert(uv_vk_blend_factor(SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA) == 7u);
    assert(uv_vk_blend_op(SDL_GPU_BLENDOP_MAX) == 4u);
    assert(uv_vk_cull_mode(SDL_GPU_CULLMODE_BACK) == 2u);
    assert(uv_vk_filter(SDL_GPU_FILTER_LINEAR) == 1u);
    assert(uv_vk_address_mode(SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE) == 2u);
    assert(uv_vk_load_op(SDL_GPU_LOADOP_CLEAR) == 1u);
    assert(uv_vk_store_op(SDL_GPU_STOREOP_STORE) == 0u);
    assert(uv_vk_index_type(SDL_GPU_INDEXELEMENTSIZE_32BIT) == 1u);

    /* Unknown / INVALID format. */
    assert(uv_vk_resolve_texture_format(SDL_GPU_TEXTUREFORMAT_INVALID) == 0u);
    assert(uv_vk_format_supports_usage(SDL_GPU_TEXTUREFORMAT_INVALID, SDL_GPU_TEXTUREUSAGE_SAMPLER) == 0);

    printf("ok: uv_vk_formats (%zu formats, fallbacks, usage rules, enums)\n", n);
    return 0;
}
