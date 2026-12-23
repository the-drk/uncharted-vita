/*
 * E5 core: thin SDL_GPU-shaped Vulkan/RADV shim targeting ps4-kit's statically
 * linked RADV (ps4kit::vk_get_instance_proc_addr).
 *
 * Liverpool notes (docs/E3-RADV-AUDIT.md):
 *   - Single in-order graphics queue; no binary semaphore ordering assumptions.
 *   - Unified 256-bit GDDR5 memory (cpu_accessible_vram == vram), so transfer
 *     buffers are host-visible and mapped directly.
 *   - D24_UNORM_S8_UINT is rejected by uv_vk_texture_supports_format() so the
 *     runtime selects D32_SFLOAT_S8_UINT.
 */
#include "uv_vk_shim.h"
#include "uv_vk_formats.h"

#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>

#include <cstdlib>
#include <cstring>
#include <new>

#include "ps4_kit_diag.h"
#include "ps4_vk_wsi.h"

struct UvVkDevice {
    PFN_vkGetInstanceProcAddr gipa = nullptr;
    VkInstance instance = VK_NULL_HANDLE;
    VkPhysicalDevice phys = VK_NULL_HANDLE;
    VkDevice device = VK_NULL_HANDLE;
    uint32_t queue_family = 0;
    VkQueue queue = VK_NULL_HANDLE;
    VkCommandPool cmd_pool = VK_NULL_HANDLE;
    VkPhysicalDeviceMemoryProperties mem_props{};
    VkPhysicalDeviceProperties dev_props{};

    /* Instance functions */
    PFN_vkDestroyInstance vkDestroyInstance = nullptr;
    PFN_vkEnumeratePhysicalDevices vkEnumeratePhysicalDevices = nullptr;
    PFN_vkGetPhysicalDeviceProperties vkGetPhysicalDeviceProperties = nullptr;
    PFN_vkGetPhysicalDeviceMemoryProperties vkGetPhysicalDeviceMemoryProperties = nullptr;
    PFN_vkGetPhysicalDeviceQueueFamilyProperties vkGetPhysicalDeviceQueueFamilyProperties = nullptr;
    PFN_vkGetPhysicalDeviceFormatProperties vkGetPhysicalDeviceFormatProperties = nullptr;
    PFN_vkCreateDevice vkCreateDevice = nullptr;
    PFN_vkGetDeviceProcAddr vkGetDeviceProcAddr = nullptr;

    /* Device functions */
    PFN_vkDestroyDevice vkDestroyDevice = nullptr;
    PFN_vkGetDeviceQueue vkGetDeviceQueue = nullptr;
    PFN_vkDeviceWaitIdle vkDeviceWaitIdle = nullptr;
    PFN_vkCreateCommandPool vkCreateCommandPool = nullptr;
    PFN_vkDestroyCommandPool vkDestroyCommandPool = nullptr;
    PFN_vkAllocateCommandBuffers vkAllocateCommandBuffers = nullptr;
    PFN_vkFreeCommandBuffers vkFreeCommandBuffers = nullptr;
    PFN_vkBeginCommandBuffer vkBeginCommandBuffer = nullptr;
    PFN_vkEndCommandBuffer vkEndCommandBuffer = nullptr;
    PFN_vkQueueSubmit vkQueueSubmit = nullptr;
    PFN_vkCreateFence vkCreateFence = nullptr;
    PFN_vkDestroyFence vkDestroyFence = nullptr;
    PFN_vkGetFenceStatus vkGetFenceStatus = nullptr;
    PFN_vkWaitForFences vkWaitForFences = nullptr;
    PFN_vkCreateBuffer vkCreateBuffer = nullptr;
    PFN_vkDestroyBuffer vkDestroyBuffer = nullptr;
    PFN_vkGetBufferMemoryRequirements vkGetBufferMemoryRequirements = nullptr;
    PFN_vkAllocateMemory vkAllocateMemory = nullptr;
    PFN_vkFreeMemory vkFreeMemory = nullptr;
    PFN_vkBindBufferMemory vkBindBufferMemory = nullptr;
    PFN_vkMapMemory vkMapMemory = nullptr;
    PFN_vkUnmapMemory vkUnmapMemory = nullptr;
    PFN_vkCreateImage vkCreateImage = nullptr;
    PFN_vkDestroyImage vkDestroyImage = nullptr;
    PFN_vkGetImageMemoryRequirements vkGetImageMemoryRequirements = nullptr;
    PFN_vkBindImageMemory vkBindImageMemory = nullptr;
    PFN_vkCreateImageView vkCreateImageView = nullptr;
    PFN_vkDestroyImageView vkDestroyImageView = nullptr;
    PFN_vkCreateSampler vkCreateSampler = nullptr;
    PFN_vkDestroySampler vkDestroySampler = nullptr;
    PFN_vkCreateShaderModule vkCreateShaderModule = nullptr;
    PFN_vkDestroyShaderModule vkDestroyShaderModule = nullptr;
    PFN_vkCmdCopyBuffer vkCmdCopyBuffer = nullptr;
};

struct UvVkCommandBuffer {
    UvVkDevice *dev = nullptr;
    VkCommandBuffer handle = VK_NULL_HANDLE;
    bool recording = false;
};

struct UvVkFence {
    VkFence handle = VK_NULL_HANDLE;
};

struct UvVkTransferBuffer {
    VkBuffer buffer = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    uint32_t size = 0;
    void *mapped = nullptr;
};

struct UvVkBuffer {
    VkBuffer buffer = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    uint32_t size = 0;
    SDL_GPUBufferUsageFlags usage = 0;
};

struct UvVkTexture {
    VkImage image = VK_NULL_HANDLE;
    VkImageView view = VK_NULL_HANDLE;
    VkDeviceMemory memory = VK_NULL_HANDLE;
    uint32_t vk_format = 0;
    uint32_t width = 0;
    uint32_t height = 0;
    uint32_t layers = 1;
    uint32_t mip_levels = 1;
};

struct UvVkSampler {
    VkSampler handle = VK_NULL_HANDLE;
};

struct UvVkShader {
    VkShaderModule module = VK_NULL_HANDLE;
    SDL_GPUShaderStage stage = SDL_GPU_SHADERSTAGE_VERTEX;
    const char *entry = "main";
};

namespace {

template <typename Fn>
bool load_inst(UvVkDevice *d, const char *name, Fn &out) {
    out = reinterpret_cast<Fn>(d->gipa(d->instance, name));
    return out != nullptr;
}

template <typename Fn>
bool load_dev(UvVkDevice *d, const char *name, Fn &out) {
    out = reinterpret_cast<Fn>(d->vkGetDeviceProcAddr(d->device, name));
    return out != nullptr;
}

uint32_t find_memory_type(const VkPhysicalDeviceMemoryProperties &props,
                          uint32_t type_bits,
                          VkMemoryPropertyFlags required) {
    for (uint32_t i = 0; i < props.memoryTypeCount; ++i) {
        if ((type_bits & (1u << i)) &&
            (props.memoryTypes[i].propertyFlags & required) == required) {
            return i;
        }
    }
    return UINT32_MAX;
}

}  // namespace

extern "C" UvVkDevice *uv_vk_create_device(SDL_GPUShaderFormat formats, bool debug_mode) {
    (void)debug_mode;
    if (!(formats & SDL_GPU_SHADERFORMAT_SPIRV)) {
        ps4_boot_trace("e5-shim: requested shader format does not include SPIR-V");
        return nullptr;
    }

    auto *dev = new (std::nothrow) UvVkDevice();
    if (!dev) return nullptr;

    dev->gipa = ps4kit::vk_get_instance_proc_addr_fn();
    if (!dev->gipa) {
        ps4_boot_trace("e5-shim: vk_get_instance_proc_addr returned null");
        delete dev;
        return nullptr;
    }

    auto create_inst = reinterpret_cast<PFN_vkCreateInstance>(
        dev->gipa(VK_NULL_HANDLE, "vkCreateInstance"));
    if (!create_inst) {
        ps4_boot_trace("e5-shim: vkCreateInstance unavailable");
        delete dev;
        return nullptr;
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

    if (create_inst(&ici, nullptr, &dev->instance) != VK_SUCCESS || !dev->instance) {
        ps4_boot_trace("e5-shim: vkCreateInstance failed");
        delete dev;
        return nullptr;
    }

    bool ok =
        load_inst(dev, "vkDestroyInstance", dev->vkDestroyInstance) &&
        load_inst(dev, "vkEnumeratePhysicalDevices", dev->vkEnumeratePhysicalDevices) &&
        load_inst(dev, "vkGetPhysicalDeviceProperties", dev->vkGetPhysicalDeviceProperties) &&
        load_inst(dev, "vkGetPhysicalDeviceMemoryProperties", dev->vkGetPhysicalDeviceMemoryProperties) &&
        load_inst(dev, "vkGetPhysicalDeviceQueueFamilyProperties", dev->vkGetPhysicalDeviceQueueFamilyProperties) &&
        load_inst(dev, "vkGetPhysicalDeviceFormatProperties", dev->vkGetPhysicalDeviceFormatProperties) &&
        load_inst(dev, "vkCreateDevice", dev->vkCreateDevice) &&
        load_inst(dev, "vkGetDeviceProcAddr", dev->vkGetDeviceProcAddr);
    if (!ok) {
        ps4_boot_trace("e5-shim: missing instance entry point");
        uv_vk_destroy_device(dev);
        return nullptr;
    }

    uint32_t phys_count = 1;
    if (dev->vkEnumeratePhysicalDevices(dev->instance, &phys_count, &dev->phys) != VK_SUCCESS ||
        phys_count == 0 || !dev->phys) {
        ps4_boot_trace("e5-shim: no physical device found");
        uv_vk_destroy_device(dev);
        return nullptr;
    }

    dev->vkGetPhysicalDeviceProperties(dev->phys, &dev->dev_props);
    dev->vkGetPhysicalDeviceMemoryProperties(dev->phys, &dev->mem_props);

    uint32_t qf_count = 0;
    dev->vkGetPhysicalDeviceQueueFamilyProperties(dev->phys, &qf_count, nullptr);
    dev->queue_family = 0;
    if (qf_count > 0) {
        VkQueueFamilyProperties qprops[8];
        if (qf_count > 8) qf_count = 8;
        dev->vkGetPhysicalDeviceQueueFamilyProperties(dev->phys, &qf_count, qprops);
        for (uint32_t i = 0; i < qf_count; ++i) {
            if (qprops[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) {
                dev->queue_family = i;
                break;
            }
        }
    }

    float priority = 1.0f;
    VkDeviceQueueCreateInfo qci{};
    qci.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
    qci.queueFamilyIndex = dev->queue_family;
    qci.queueCount = 1;
    qci.pQueuePriorities = &priority;

    VkDeviceCreateInfo dci{};
    dci.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
    dci.queueCreateInfoCount = 1;
    dci.pQueueCreateInfos = &qci;

    if (dev->vkCreateDevice(dev->phys, &dci, nullptr, &dev->device) != VK_SUCCESS || !dev->device) {
        ps4_boot_trace("e5-shim: vkCreateDevice failed");
        uv_vk_destroy_device(dev);
        return nullptr;
    }

    ok =
        load_dev(dev, "vkDestroyDevice", dev->vkDestroyDevice) &&
        load_dev(dev, "vkGetDeviceQueue", dev->vkGetDeviceQueue) &&
        load_dev(dev, "vkDeviceWaitIdle", dev->vkDeviceWaitIdle) &&
        load_dev(dev, "vkCreateCommandPool", dev->vkCreateCommandPool) &&
        load_dev(dev, "vkDestroyCommandPool", dev->vkDestroyCommandPool) &&
        load_dev(dev, "vkAllocateCommandBuffers", dev->vkAllocateCommandBuffers) &&
        load_dev(dev, "vkFreeCommandBuffers", dev->vkFreeCommandBuffers) &&
        load_dev(dev, "vkBeginCommandBuffer", dev->vkBeginCommandBuffer) &&
        load_dev(dev, "vkEndCommandBuffer", dev->vkEndCommandBuffer) &&
        load_dev(dev, "vkQueueSubmit", dev->vkQueueSubmit) &&
        load_dev(dev, "vkCreateFence", dev->vkCreateFence) &&
        load_dev(dev, "vkDestroyFence", dev->vkDestroyFence) &&
        load_dev(dev, "vkGetFenceStatus", dev->vkGetFenceStatus) &&
        load_dev(dev, "vkWaitForFences", dev->vkWaitForFences) &&
        load_dev(dev, "vkCreateBuffer", dev->vkCreateBuffer) &&
        load_dev(dev, "vkDestroyBuffer", dev->vkDestroyBuffer) &&
        load_dev(dev, "vkGetBufferMemoryRequirements", dev->vkGetBufferMemoryRequirements) &&
        load_dev(dev, "vkAllocateMemory", dev->vkAllocateMemory) &&
        load_dev(dev, "vkFreeMemory", dev->vkFreeMemory) &&
        load_dev(dev, "vkBindBufferMemory", dev->vkBindBufferMemory) &&
        load_dev(dev, "vkMapMemory", dev->vkMapMemory) &&
        load_dev(dev, "vkUnmapMemory", dev->vkUnmapMemory) &&
        load_dev(dev, "vkCreateImage", dev->vkCreateImage) &&
        load_dev(dev, "vkDestroyImage", dev->vkDestroyImage) &&
        load_dev(dev, "vkGetImageMemoryRequirements", dev->vkGetImageMemoryRequirements) &&
        load_dev(dev, "vkBindImageMemory", dev->vkBindImageMemory) &&
        load_dev(dev, "vkCreateImageView", dev->vkCreateImageView) &&
        load_dev(dev, "vkDestroyImageView", dev->vkDestroyImageView) &&
        load_dev(dev, "vkCreateSampler", dev->vkCreateSampler) &&
        load_dev(dev, "vkDestroySampler", dev->vkDestroySampler) &&
        load_dev(dev, "vkCreateShaderModule", dev->vkCreateShaderModule) &&
        load_dev(dev, "vkDestroyShaderModule", dev->vkDestroyShaderModule) &&
        load_dev(dev, "vkCmdCopyBuffer", dev->vkCmdCopyBuffer);
    if (!ok) {
        ps4_boot_trace("e5-shim: missing device entry point");
        uv_vk_destroy_device(dev);
        return nullptr;
    }

    dev->vkGetDeviceQueue(dev->device, dev->queue_family, 0, &dev->queue);

    VkCommandPoolCreateInfo cpci{};
    cpci.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
    cpci.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    cpci.queueFamilyIndex = dev->queue_family;
    if (dev->vkCreateCommandPool(dev->device, &cpci, nullptr, &dev->cmd_pool) != VK_SUCCESS) {
        ps4_boot_trace("e5-shim: vkCreateCommandPool failed");
        uv_vk_destroy_device(dev);
        return nullptr;
    }

    ps4_boot_tracef("e5-shim: ready on '%s' (queueFamily=%u)", dev->dev_props.deviceName, dev->queue_family);
    return dev;
}

extern "C" void uv_vk_destroy_device(UvVkDevice *dev) {
    if (!dev) return;
    if (dev->device && dev->vkDeviceWaitIdle) dev->vkDeviceWaitIdle(dev->device);
    if (dev->cmd_pool && dev->vkDestroyCommandPool)
        dev->vkDestroyCommandPool(dev->device, dev->cmd_pool, nullptr);
    if (dev->device && dev->vkDestroyDevice)
        dev->vkDestroyDevice(dev->device, nullptr);
    if (dev->instance && dev->vkDestroyInstance)
        dev->vkDestroyInstance(dev->instance, nullptr);
    delete dev;
}

extern "C" const char *uv_vk_device_driver(const UvVkDevice *dev) {
    return dev ? "vulkan" : "";
}

extern "C" SDL_GPUShaderFormat uv_vk_shader_formats(const UvVkDevice *dev) {
    return dev ? SDL_GPU_SHADERFORMAT_SPIRV : 0;
}

extern "C" bool uv_vk_texture_supports_format(UvVkDevice *dev,
                                              SDL_GPUTextureFormat format,
                                              SDL_GPUTextureUsageFlags usage) {
    if (!dev || !uv_vk_format_supports_usage(format, usage)) return false;
    const UvVkFormatInfo *info = uv_vk_format_info(format);
    VkFormatProperties fp{};
    dev->vkGetPhysicalDeviceFormatProperties(dev->phys, static_cast<VkFormat>(info->vk_format), &fp);
    VkFormatFeatureFlags need = 0;
    if (usage & SDL_GPU_TEXTUREUSAGE_SAMPLER)
        need |= VK_FORMAT_FEATURE_SAMPLED_IMAGE_BIT;
    if (usage & SDL_GPU_TEXTUREUSAGE_COLOR_TARGET)
        need |= VK_FORMAT_FEATURE_COLOR_ATTACHMENT_BIT;
    if (usage & SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET)
        need |= VK_FORMAT_FEATURE_DEPTH_STENCIL_ATTACHMENT_BIT;
    return (fp.optimalTilingFeatures & need) == need;
}

extern "C" UvVkCommandBuffer *uv_vk_acquire_command_buffer(UvVkDevice *dev) {
    if (!dev || !dev->cmd_pool) return nullptr;
    auto *cmd = new (std::nothrow) UvVkCommandBuffer();
    if (!cmd) return nullptr;
    cmd->dev = dev;

    VkCommandBufferAllocateInfo ai{};
    ai.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
    ai.commandPool = dev->cmd_pool;
    ai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    ai.commandBufferCount = 1;
    if (dev->vkAllocateCommandBuffers(dev->device, &ai, &cmd->handle) != VK_SUCCESS) {
        delete cmd;
        return nullptr;
    }

    VkCommandBufferBeginInfo bi{};
    bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    if (dev->vkBeginCommandBuffer(cmd->handle, &bi) != VK_SUCCESS) {
        dev->vkFreeCommandBuffers(dev->device, dev->cmd_pool, 1, &cmd->handle);
        delete cmd;
        return nullptr;
    }
    cmd->recording = true;
    return cmd;
}

static UvVkFence *uv_vk_submit_internal(UvVkCommandBuffer *cmd, bool want_fence) {
    if (!cmd || !cmd->dev || !cmd->handle) return nullptr;
    UvVkDevice *dev = cmd->dev;
    if (cmd->recording) {
        dev->vkEndCommandBuffer(cmd->handle);
        cmd->recording = false;
    }

    UvVkFence *fence = nullptr;
    VkFence vk_fence = VK_NULL_HANDLE;
    if (want_fence) {
        fence = new (std::nothrow) UvVkFence();
        VkFenceCreateInfo fci{};
        fci.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
        if (!fence || dev->vkCreateFence(dev->device, &fci, nullptr, &fence->handle) != VK_SUCCESS) {
            delete fence;
            fence = nullptr;
        } else {
            vk_fence = fence->handle;
        }
    }

    VkSubmitInfo si{};
    si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
    si.commandBufferCount = 1;
    si.pCommandBuffers = &cmd->handle;
    (void)dev->vkQueueSubmit(dev->queue, 1, &si, vk_fence);

    dev->vkFreeCommandBuffers(dev->device, dev->cmd_pool, 1, &cmd->handle);
    delete cmd;
    return fence;
}

extern "C" bool uv_vk_submit_command_buffer(UvVkCommandBuffer *cmd) {
    if (!cmd) return false;
    (void)uv_vk_submit_internal(cmd, false);
    return true;
}

extern "C" UvVkFence *uv_vk_submit_command_buffer_and_acquire_fence(UvVkCommandBuffer *cmd) {
    return uv_vk_submit_internal(cmd, true);
}

extern "C" bool uv_vk_query_fence(UvVkDevice *dev, UvVkFence *fence) {
    if (!dev || !fence || !fence->handle) return false;
    return dev->vkGetFenceStatus(dev->device, fence->handle) == VK_SUCCESS;
}

extern "C" bool uv_vk_wait_for_fences(UvVkDevice *dev, bool wait_all,
                                      UvVkFence *const *fences, uint32_t count) {
    if (!dev || !fences || count == 0) return true;
    VkFence stack[16];
    VkFence *list = count <= 16 ? stack : new (std::nothrow) VkFence[count];
    if (!list) return false;
    for (uint32_t i = 0; i < count; ++i) list[i] = fences[i] ? fences[i]->handle : VK_NULL_HANDLE;
    VkResult r = dev->vkWaitForFences(dev->device, count, list, wait_all ? VK_TRUE : VK_FALSE, UINT64_MAX);
    if (list != stack) delete[] list;
    return r == VK_SUCCESS;
}

extern "C" void uv_vk_release_fence(UvVkDevice *dev, UvVkFence *fence) {
    if (!dev || !fence) return;
    if (fence->handle) dev->vkDestroyFence(dev->device, fence->handle, nullptr);
    delete fence;
}

extern "C" UvVkTransferBuffer *uv_vk_create_transfer_buffer(UvVkDevice *dev,
                                                            const SDL_GPUTransferBufferCreateInfo *info) {
    if (!dev || !info || info->size == 0) return nullptr;
    auto *tb = new (std::nothrow) UvVkTransferBuffer();
    if (!tb) return nullptr;
    tb->size = info->size;

    VkBufferCreateInfo bci{};
    bci.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bci.size = info->size;
    bci.usage = (info->usage == SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD)
                    ? VK_BUFFER_USAGE_TRANSFER_DST_BIT
                    : VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
    bci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    if (dev->vkCreateBuffer(dev->device, &bci, nullptr, &tb->buffer) != VK_SUCCESS) {
        delete tb;
        return nullptr;
    }

    VkMemoryRequirements req{};
    dev->vkGetBufferMemoryRequirements(dev->device, tb->buffer, &req);
    uint32_t type = find_memory_type(dev->mem_props, req.memoryTypeBits,
                                     VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                         VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    if (type == UINT32_MAX) {
        type = find_memory_type(dev->mem_props, req.memoryTypeBits,
                                VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT);
    }
    if (type == UINT32_MAX) {
        dev->vkDestroyBuffer(dev->device, tb->buffer, nullptr);
        delete tb;
        return nullptr;
    }

    VkMemoryAllocateInfo mai{};
    mai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    mai.allocationSize = req.size;
    mai.memoryTypeIndex = type;
    if (dev->vkAllocateMemory(dev->device, &mai, nullptr, &tb->memory) != VK_SUCCESS ||
        dev->vkBindBufferMemory(dev->device, tb->buffer, tb->memory, 0) != VK_SUCCESS) {
        if (tb->memory) dev->vkFreeMemory(dev->device, tb->memory, nullptr);
        dev->vkDestroyBuffer(dev->device, tb->buffer, nullptr);
        delete tb;
        return nullptr;
    }
    return tb;
}

extern "C" void *uv_vk_map_transfer_buffer(UvVkDevice *dev, UvVkTransferBuffer *tb, bool cycle) {
    (void)cycle;
    if (!dev || !tb || !tb->memory) return nullptr;
    if (!tb->mapped) {
        if (dev->vkMapMemory(dev->device, tb->memory, 0, tb->size, 0, &tb->mapped) != VK_SUCCESS) {
            tb->mapped = nullptr;
        }
    }
    return tb->mapped;
}

extern "C" void uv_vk_unmap_transfer_buffer(UvVkDevice *dev, UvVkTransferBuffer *tb) {
    if (!dev || !tb || !tb->mapped) return;
    dev->vkUnmapMemory(dev->device, tb->memory);
    tb->mapped = nullptr;
}

extern "C" void uv_vk_release_transfer_buffer(UvVkDevice *dev, UvVkTransferBuffer *tb) {
    if (!dev || !tb) return;
    if (tb->mapped) dev->vkUnmapMemory(dev->device, tb->memory);
    if (tb->buffer) dev->vkDestroyBuffer(dev->device, tb->buffer, nullptr);
    if (tb->memory) dev->vkFreeMemory(dev->device, tb->memory, nullptr);
    delete tb;
}

extern "C" UvVkBuffer *uv_vk_create_buffer(UvVkDevice *dev, const SDL_GPUBufferCreateInfo *info) {
    if (!dev || !info || info->size == 0) return nullptr;
    auto *buf = new (std::nothrow) UvVkBuffer();
    if (!buf) return nullptr;
    buf->size = info->size;
    buf->usage = info->usage;

    VkBufferUsageFlags usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    if (info->usage & SDL_GPU_BUFFERUSAGE_INDEX)
        usage |= VK_BUFFER_USAGE_INDEX_BUFFER_BIT;
    if (info->usage & SDL_GPU_BUFFERUSAGE_VERTEX)
        usage |= VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
    if (info->usage & SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ)
        usage |= VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;

    VkBufferCreateInfo bci{};
    bci.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bci.size = info->size;
    bci.usage = usage;
    bci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;

    if (dev->vkCreateBuffer(dev->device, &bci, nullptr, &buf->buffer) != VK_SUCCESS) {
        delete buf;
        return nullptr;
    }

    VkMemoryRequirements req{};
    dev->vkGetBufferMemoryRequirements(dev->device, buf->buffer, &req);
    uint32_t type = find_memory_type(dev->mem_props, req.memoryTypeBits,
                                     VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (type == UINT32_MAX) {
        type = find_memory_type(dev->mem_props, req.memoryTypeBits, 0);
    }
    if (type == UINT32_MAX) {
        dev->vkDestroyBuffer(dev->device, buf->buffer, nullptr);
        delete buf;
        return nullptr;
    }

    VkMemoryAllocateInfo mai{};
    mai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    mai.allocationSize = req.size;
    mai.memoryTypeIndex = type;
    if (dev->vkAllocateMemory(dev->device, &mai, nullptr, &buf->memory) != VK_SUCCESS ||
        dev->vkBindBufferMemory(dev->device, buf->buffer, buf->memory, 0) != VK_SUCCESS) {
        if (buf->memory) dev->vkFreeMemory(dev->device, buf->memory, nullptr);
        dev->vkDestroyBuffer(dev->device, buf->buffer, nullptr);
        delete buf;
        return nullptr;
    }
    return buf;
}

extern "C" void uv_vk_release_buffer(UvVkDevice *dev, UvVkBuffer *buf) {
    if (!dev || !buf) return;
    if (buf->buffer) dev->vkDestroyBuffer(dev->device, buf->buffer, nullptr);
    if (buf->memory) dev->vkFreeMemory(dev->device, buf->memory, nullptr);
    delete buf;
}

extern "C" UvVkTexture *uv_vk_create_texture(UvVkDevice *dev, const SDL_GPUTextureCreateInfo *info) {
    if (!dev || !info || info->width == 0 || info->height == 0) return nullptr;
    const uint32_t vk_fmt = uv_vk_resolve_texture_format(info->format);
    if (vk_fmt == 0) return nullptr;
    const UvVkFormatInfo *finfo = uv_vk_format_info(info->format);

    auto *tex = new (std::nothrow) UvVkTexture();
    if (!tex) return nullptr;
    tex->vk_format = vk_fmt;
    tex->width = info->width;
    tex->height = info->height;
    tex->layers = info->layer_count_or_depth ? info->layer_count_or_depth : 1u;
    tex->mip_levels = info->num_levels ? info->num_levels : 1u;

    VkImageUsageFlags usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    if (info->usage & SDL_GPU_TEXTUREUSAGE_SAMPLER)
        usage |= VK_IMAGE_USAGE_SAMPLED_BIT;
    if (info->usage & SDL_GPU_TEXTUREUSAGE_COLOR_TARGET)
        usage |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    if (info->usage & SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET)
        usage |= VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;

    VkImageCreateInfo ici{};
    ici.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    ici.imageType = VK_IMAGE_TYPE_2D;
    ici.format = static_cast<VkFormat>(vk_fmt);
    ici.extent = {tex->width, tex->height, 1u};
    ici.mipLevels = tex->mip_levels;
    ici.arrayLayers = tex->layers;
    ici.samples = VK_SAMPLE_COUNT_1_BIT;
    ici.tiling = VK_IMAGE_TILING_OPTIMAL;
    ici.usage = usage;
    ici.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    ici.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;

    if (dev->vkCreateImage(dev->device, &ici, nullptr, &tex->image) != VK_SUCCESS) {
        delete tex;
        return nullptr;
    }

    VkMemoryRequirements req{};
    dev->vkGetImageMemoryRequirements(dev->device, tex->image, &req);
    uint32_t type = find_memory_type(dev->mem_props, req.memoryTypeBits,
                                     VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (type == UINT32_MAX) {
        type = find_memory_type(dev->mem_props, req.memoryTypeBits, 0);
    }
    if (type == UINT32_MAX) {
        dev->vkDestroyImage(dev->device, tex->image, nullptr);
        delete tex;
        return nullptr;
    }

    VkMemoryAllocateInfo mai{};
    mai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    mai.allocationSize = req.size;
    mai.memoryTypeIndex = type;
    if (dev->vkAllocateMemory(dev->device, &mai, nullptr, &tex->memory) != VK_SUCCESS ||
        dev->vkBindImageMemory(dev->device, tex->image, tex->memory, 0) != VK_SUCCESS) {
        if (tex->memory) dev->vkFreeMemory(dev->device, tex->memory, nullptr);
        dev->vkDestroyImage(dev->device, tex->image, nullptr);
        delete tex;
        return nullptr;
    }

    VkImageViewCreateInfo vci{};
    vci.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    vci.image = tex->image;
    vci.viewType = (info->type == SDL_GPU_TEXTURETYPE_2D_ARRAY || tex->layers > 1u)
                       ? VK_IMAGE_VIEW_TYPE_2D_ARRAY
                       : VK_IMAGE_VIEW_TYPE_2D;
    vci.format = static_cast<VkFormat>(vk_fmt);
    vci.subresourceRange.aspectMask = finfo->is_depth_stencil
                                          ? (VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT)
                                          : VK_IMAGE_ASPECT_COLOR_BIT;
    vci.subresourceRange.baseMipLevel = 0;
    vci.subresourceRange.levelCount = tex->mip_levels;
    vci.subresourceRange.baseArrayLayer = 0;
    vci.subresourceRange.layerCount = tex->layers;
    if (dev->vkCreateImageView(dev->device, &vci, nullptr, &tex->view) != VK_SUCCESS) {
        dev->vkFreeMemory(dev->device, tex->memory, nullptr);
        dev->vkDestroyImage(dev->device, tex->image, nullptr);
        delete tex;
        return nullptr;
    }
    return tex;
}

extern "C" void uv_vk_release_texture(UvVkDevice *dev, UvVkTexture *tex) {
    if (!dev || !tex) return;
    if (tex->view) dev->vkDestroyImageView(dev->device, tex->view, nullptr);
    if (tex->image) dev->vkDestroyImage(dev->device, tex->image, nullptr);
    if (tex->memory) dev->vkFreeMemory(dev->device, tex->memory, nullptr);
    delete tex;
}

extern "C" UvVkSampler *uv_vk_create_sampler(UvVkDevice *dev, const SDL_GPUSamplerCreateInfo *info) {
    if (!dev || !info) return nullptr;
    auto *smp = new (std::nothrow) UvVkSampler();
    if (!smp) return nullptr;

    VkSamplerCreateInfo sci{};
    sci.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    sci.magFilter = static_cast<VkFilter>(uv_vk_filter(info->mag_filter));
    sci.minFilter = static_cast<VkFilter>(uv_vk_filter(info->min_filter));
    sci.mipmapMode = static_cast<VkSamplerMipmapMode>(uv_vk_mipmap_mode(info->mipmap_mode));
    sci.addressModeU = static_cast<VkSamplerAddressMode>(uv_vk_address_mode(info->address_mode_u));
    sci.addressModeV = static_cast<VkSamplerAddressMode>(uv_vk_address_mode(info->address_mode_v));
    sci.addressModeW = static_cast<VkSamplerAddressMode>(uv_vk_address_mode(info->address_mode_w));
    sci.mipLodBias = info->mip_lod_bias;
    sci.anisotropyEnable = info->enable_anisotropy ? VK_TRUE : VK_FALSE;
    sci.maxAnisotropy = info->max_anisotropy;
    sci.compareEnable = info->enable_compare ? VK_TRUE : VK_FALSE;
    sci.compareOp = static_cast<VkCompareOp>(uv_vk_compare_op(info->compare_op));
    sci.minLod = info->min_lod;
    sci.maxLod = info->max_lod;
    sci.borderColor = VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK;

    if (dev->vkCreateSampler(dev->device, &sci, nullptr, &smp->handle) != VK_SUCCESS) {
        delete smp;
        return nullptr;
    }
    return smp;
}

extern "C" void uv_vk_release_sampler(UvVkDevice *dev, UvVkSampler *smp) {
    if (!dev || !smp) return;
    if (smp->handle) dev->vkDestroySampler(dev->device, smp->handle, nullptr);
    delete smp;
}

extern "C" UvVkShader *uv_vk_create_shader(UvVkDevice *dev, const SDL_GPUShaderCreateInfo *info) {
    if (!dev || !info || !info->code || info->code_size == 0 || (info->code_size & 3u) != 0)
        return nullptr;
    if (!(info->format & SDL_GPU_SHADERFORMAT_SPIRV))
        return nullptr;

    auto *sh = new (std::nothrow) UvVkShader();
    if (!sh) return nullptr;
    sh->stage = info->stage;
    sh->entry = info->entrypoint ? info->entrypoint : "main";

    VkShaderModuleCreateInfo smci{};
    smci.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
    smci.codeSize = info->code_size;
    smci.pCode = reinterpret_cast<const uint32_t *>(info->code);

    if (dev->vkCreateShaderModule(dev->device, &smci, nullptr, &sh->module) != VK_SUCCESS) {
        delete sh;
        return nullptr;
    }
    return sh;
}

extern "C" void uv_vk_release_shader(UvVkDevice *dev, UvVkShader *sh) {
    if (!dev || !sh) return;
    if (sh->module) dev->vkDestroyShaderModule(dev->device, sh->module, nullptr);
    delete sh;
}

extern "C" void uv_vk_cmd_upload_buffer(UvVkCommandBuffer *cmd,
                                        UvVkTransferBuffer *src, uint32_t src_offset,
                                        UvVkBuffer *dst, uint32_t dst_offset,
                                        uint32_t size) {
    if (!cmd || !cmd->recording || !src || !dst || size == 0) return;
    VkBufferCopy region{};
    region.srcOffset = src_offset;
    region.dstOffset = dst_offset;
    region.size = size;
    cmd->dev->vkCmdCopyBuffer(cmd->handle, src->buffer, dst->buffer, 1, &region);
}

extern "C" void uv_vk_cmd_download_buffer(UvVkCommandBuffer *cmd,
                                          UvVkBuffer *src, uint32_t src_offset,
                                          UvVkTransferBuffer *dst, uint32_t dst_offset,
                                          uint32_t size) {
    if (!cmd || !cmd->recording || !src || !dst || size == 0) return;
    VkBufferCopy region{};
    region.srcOffset = src_offset;
    region.dstOffset = dst_offset;
    region.size = size;
    cmd->dev->vkCmdCopyBuffer(cmd->handle, src->buffer, dst->buffer, 1, &region);
}
