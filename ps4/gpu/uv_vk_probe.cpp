/*
 * E5 bring-up probe: initializes Vulkan 1.1 via ps4-kit's statically linked RADV
 * (ps4kit::vk_get_instance_proc_addr) and logs Liverpool (gfx7) device limits and
 * VkFormatProperties for every texture format audited in docs/E2-SDL-GPU-AUDIT.md.
 */
#include "uv_vk_probe.h"
#include "uv_vk_formats.h"

#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>

#include <cstdint>
#include <cstdio>

#include "ps4_kit_diag.h"
#include "ps4_vk_wsi.h"

namespace {

template <typename Fn>
Fn load_instance_fn(PFN_vkGetInstanceProcAddr gipa, VkInstance inst, const char* name) {
    return reinterpret_cast<Fn>(gipa(inst, name));
}

}  // namespace

extern "C" int uv_vk_probe_run(void) {
    auto gipa = ps4kit::vk_get_instance_proc_addr_fn();
    if (!gipa) {
        ps4_boot_trace("e5: vk_get_instance_proc_addr returned null");
        return -1;
    }

    auto create_instance = load_instance_fn<PFN_vkCreateInstance>(gipa, VK_NULL_HANDLE, "vkCreateInstance");
    if (!create_instance) {
        ps4_boot_trace("e5: vkCreateInstance missing");
        return -2;
    }

    VkApplicationInfo app{};
    app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
    app.pApplicationName = "uncharted-vita";
    app.applicationVersion = VK_MAKE_VERSION(0, 1, 0);
    app.pEngineName = "abyssport-ps4";
    app.engineVersion = VK_MAKE_VERSION(0, 1, 0);
    app.apiVersion = VK_API_VERSION_1_1;

    VkInstanceCreateInfo ici{};
    ici.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
    ici.pApplicationInfo = &app;

    VkInstance instance = VK_NULL_HANDLE;
    VkResult res = create_instance(&ici, nullptr, &instance);
    if (res != VK_SUCCESS || instance == VK_NULL_HANDLE) {
        ps4_boot_tracef("e5: vkCreateInstance failed (%d)", static_cast<int>(res));
        return -3;
    }

    auto destroy_instance = load_instance_fn<PFN_vkDestroyInstance>(gipa, instance, "vkDestroyInstance");
    auto enum_phys = load_instance_fn<PFN_vkEnumeratePhysicalDevices>(gipa, instance, "vkEnumeratePhysicalDevices");
    auto get_props = load_instance_fn<PFN_vkGetPhysicalDeviceProperties>(gipa, instance, "vkGetPhysicalDeviceProperties");
    auto get_fmt = load_instance_fn<PFN_vkGetPhysicalDeviceFormatProperties>(gipa, instance, "vkGetPhysicalDeviceFormatProperties");

    if (!enum_phys || !get_props || !get_fmt) {
        ps4_boot_trace("e5: required Vulkan instance functions missing");
        if (destroy_instance) destroy_instance(instance, nullptr);
        return -4;
    }

    uint32_t count = 0;
    res = enum_phys(instance, &count, nullptr);
    if (res != VK_SUCCESS || count == 0) {
        ps4_boot_tracef("e5: vkEnumeratePhysicalDevices found %u device(s) (res=%d)", count, static_cast<int>(res));
        if (destroy_instance) destroy_instance(instance, nullptr);
        return -5;
    }

    VkPhysicalDevice phys = VK_NULL_HANDLE;
    count = 1;
    res = enum_phys(instance, &count, &phys);
    if (res != VK_SUCCESS && res != VK_INCOMPLETE) {
        ps4_boot_tracef("e5: vkEnumeratePhysicalDevices fetch failed (%d)", static_cast<int>(res));
        if (destroy_instance) destroy_instance(instance, nullptr);
        return -6;
    }

    VkPhysicalDeviceProperties props{};
    get_props(phys, &props);
    ps4_boot_tracef("e5: gpu='%s' vendor=0x%04x device=0x%04x api=%u.%u.%u driver=0x%x",
                    props.deviceName, props.vendorID, props.deviceID,
                    VK_VERSION_MAJOR(props.apiVersion),
                    VK_VERSION_MINOR(props.apiVersion),
                    VK_VERSION_PATCH(props.apiVersion),
                    props.driverVersion);
    ps4_boot_tracef("e5: limits maxPush=%u maxSSBO=%u maxSampled=%u maxTex2D=%u ssboAlign=%llu",
                    props.limits.maxPushConstantsSize,
                    props.limits.maxPerStageDescriptorStorageBuffers,
                    props.limits.maxPerStageDescriptorSampledImages,
                    props.limits.maxImageDimension2D,
                    static_cast<unsigned long long>(props.limits.minStorageBufferOffsetAlignment));

    static const SDL_GPUTextureFormat k_formats[] = {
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

    for (SDL_GPUTextureFormat sdl_fmt : k_formats) {
        const UvVkFormatInfo* info = uv_vk_format_info(sdl_fmt);
        VkFormatProperties fp{};
        get_fmt(phys, static_cast<VkFormat>(info->vk_format), &fp);
        ps4_boot_tracef("e5: fmt %-20s vk=%3u opt=0x%08x lin=0x%08x buf=0x%08x",
                        info->name, info->vk_format,
                        static_cast<unsigned>(fp.optimalTilingFeatures),
                        static_cast<unsigned>(fp.linearTilingFeatures),
                        static_cast<unsigned>(fp.bufferFeatures));
    }

    if (destroy_instance) destroy_instance(instance, nullptr);
    ps4_boot_trace("e5: vulkan probe complete");
    return 0;
}
