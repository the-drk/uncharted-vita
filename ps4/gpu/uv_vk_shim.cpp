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
    PFN_vkCmdCopyBufferToImage vkCmdCopyBufferToImage = nullptr;
    PFN_vkCmdCopyImageToBuffer vkCmdCopyImageToBuffer = nullptr;
    PFN_vkCmdCopyImage vkCmdCopyImage = nullptr;
    PFN_vkCmdPipelineBarrier vkCmdPipelineBarrier = nullptr;
    PFN_vkCreateRenderPass vkCreateRenderPass = nullptr;
    PFN_vkDestroyRenderPass vkDestroyRenderPass = nullptr;
    PFN_vkCreateFramebuffer vkCreateFramebuffer = nullptr;
    PFN_vkDestroyFramebuffer vkDestroyFramebuffer = nullptr;
    PFN_vkCmdBeginRenderPass vkCmdBeginRenderPass = nullptr;
    PFN_vkCmdEndRenderPass vkCmdEndRenderPass = nullptr;
    PFN_vkCreatePipelineLayout vkCreatePipelineLayout = nullptr;
    PFN_vkDestroyPipelineLayout vkDestroyPipelineLayout = nullptr;
    PFN_vkCreateGraphicsPipelines vkCreateGraphicsPipelines = nullptr;
    PFN_vkDestroyPipeline vkDestroyPipeline = nullptr;
    PFN_vkCmdBindPipeline vkCmdBindPipeline = nullptr;
    PFN_vkCmdBindIndexBuffer vkCmdBindIndexBuffer = nullptr;
    PFN_vkCmdSetViewport vkCmdSetViewport = nullptr;
    PFN_vkCmdSetScissor vkCmdSetScissor = nullptr;
    PFN_vkCmdSetStencilReference vkCmdSetStencilReference = nullptr;
    PFN_vkCmdDraw vkCmdDraw = nullptr;
    PFN_vkCmdDrawIndexed vkCmdDrawIndexed = nullptr;
    PFN_vkCmdBlitImage vkCmdBlitImage = nullptr;
    PFN_vkCreateDescriptorSetLayout vkCreateDescriptorSetLayout = nullptr;
    PFN_vkDestroyDescriptorSetLayout vkDestroyDescriptorSetLayout = nullptr;
    PFN_vkCreateDescriptorPool vkCreateDescriptorPool = nullptr;
    PFN_vkResetDescriptorPool vkResetDescriptorPool = nullptr;
    PFN_vkDestroyDescriptorPool vkDestroyDescriptorPool = nullptr;
    PFN_vkAllocateDescriptorSets vkAllocateDescriptorSets = nullptr;
    PFN_vkUpdateDescriptorSets vkUpdateDescriptorSets = nullptr;
    PFN_vkCmdBindDescriptorSets vkCmdBindDescriptorSets = nullptr;

    static constexpr uint32_t kMaxDescPools = 16u;
    VkDescriptorPool desc_pools[kMaxDescPools]{};
    uint32_t desc_pool_count = 0;
    uint32_t desc_pool_active = 0;
    VkBuffer ubo_ring = VK_NULL_HANDLE;
    VkDeviceMemory ubo_ring_mem = VK_NULL_HANDLE;
    uint8_t *ubo_ring_ptr = nullptr;
    uint32_t ubo_ring_size = 0;
    uint32_t ubo_ring_cursor = 0;
    uint32_t ubo_align = 256;
};

struct UvVkUniformSlice {
    VkBuffer buffer = VK_NULL_HANDLE;
    uint32_t offset = 0;
    uint32_t size = 0;
};

struct UvVkCommandBuffer {
    UvVkDevice *dev = nullptr;
    VkCommandBuffer handle = VK_NULL_HANDLE;
    bool recording = false;
    UvVkUniformSlice vs_ubo[2]{};
    UvVkUniformSlice fs_ubo[2]{};
    bool vs_ubo_dirty = false;
    bool fs_ubo_dirty = false;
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
    bool is_depth_stencil = false;
    VkImageLayout layout = VK_IMAGE_LAYOUT_UNDEFINED;
};

struct UvVkSampler {
    VkSampler handle = VK_NULL_HANDLE;
};

struct UvVkShader {
    VkShaderModule module = VK_NULL_HANDLE;
    SDL_GPUShaderStage stage = SDL_GPU_SHADERSTAGE_VERTEX;
    const char *entry = "main";
    uint32_t num_samplers = 0;
    uint32_t num_storage_buffers = 0;
    uint32_t num_uniform_buffers = 0;
};

struct UvVkGraphicsPipeline {
    VkDescriptorSetLayout set_layouts[4]{};
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkRenderPass compat_rp = VK_NULL_HANDLE;
    VkPipeline handle = VK_NULL_HANDLE;
    uint32_t vs_samplers = 0;
    uint32_t vs_ssbos = 0;
    uint32_t vs_ubos = 0;
    uint32_t fs_samplers = 0;
    uint32_t fs_ssbos = 0;
    uint32_t fs_ubos = 0;
};

struct UvVkRenderPass {
    UvVkCommandBuffer *cmd = nullptr;
    VkRenderPass rp = VK_NULL_HANDLE;
    VkFramebuffer fb = VK_NULL_HANDLE;
    UvVkGraphicsPipeline *pipe = nullptr;
    SDL_GPUTextureSamplerBinding vs_tsb[16]{};
    uint32_t vs_ntsb = 0;
    UvVkBuffer *vs_sbuf[4]{};
    uint32_t vs_nsbuf = 0;
    SDL_GPUTextureSamplerBinding fs_tsb[16]{};
    uint32_t fs_ntsb = 0;
    UvVkBuffer *fs_sbuf[4]{};
    uint32_t fs_nsbuf = 0;
    bool set0_dirty = false;
    bool set2_dirty = false;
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
        load_dev(dev, "vkCmdCopyBuffer", dev->vkCmdCopyBuffer) &&
        load_dev(dev, "vkCmdCopyBufferToImage", dev->vkCmdCopyBufferToImage) &&
        load_dev(dev, "vkCmdCopyImageToBuffer", dev->vkCmdCopyImageToBuffer) &&
        load_dev(dev, "vkCmdCopyImage", dev->vkCmdCopyImage) &&
        load_dev(dev, "vkCmdPipelineBarrier", dev->vkCmdPipelineBarrier) &&
        load_dev(dev, "vkCreateRenderPass", dev->vkCreateRenderPass) &&
        load_dev(dev, "vkDestroyRenderPass", dev->vkDestroyRenderPass) &&
        load_dev(dev, "vkCreateFramebuffer", dev->vkCreateFramebuffer) &&
        load_dev(dev, "vkDestroyFramebuffer", dev->vkDestroyFramebuffer) &&
        load_dev(dev, "vkCmdBeginRenderPass", dev->vkCmdBeginRenderPass) &&
        load_dev(dev, "vkCmdEndRenderPass", dev->vkCmdEndRenderPass) &&
        load_dev(dev, "vkCreatePipelineLayout", dev->vkCreatePipelineLayout) &&
        load_dev(dev, "vkDestroyPipelineLayout", dev->vkDestroyPipelineLayout) &&
        load_dev(dev, "vkCreateGraphicsPipelines", dev->vkCreateGraphicsPipelines) &&
        load_dev(dev, "vkDestroyPipeline", dev->vkDestroyPipeline) &&
        load_dev(dev, "vkCmdBindPipeline", dev->vkCmdBindPipeline) &&
        load_dev(dev, "vkCmdBindIndexBuffer", dev->vkCmdBindIndexBuffer) &&
        load_dev(dev, "vkCmdSetViewport", dev->vkCmdSetViewport) &&
        load_dev(dev, "vkCmdSetScissor", dev->vkCmdSetScissor) &&
        load_dev(dev, "vkCmdSetStencilReference", dev->vkCmdSetStencilReference) &&
        load_dev(dev, "vkCmdDraw", dev->vkCmdDraw) &&
        load_dev(dev, "vkCmdDrawIndexed", dev->vkCmdDrawIndexed) &&
        load_dev(dev, "vkCmdBlitImage", dev->vkCmdBlitImage) &&
        load_dev(dev, "vkCreateDescriptorSetLayout", dev->vkCreateDescriptorSetLayout) &&
        load_dev(dev, "vkDestroyDescriptorSetLayout", dev->vkDestroyDescriptorSetLayout) &&
        load_dev(dev, "vkCreateDescriptorPool", dev->vkCreateDescriptorPool) &&
        load_dev(dev, "vkResetDescriptorPool", dev->vkResetDescriptorPool) &&
        load_dev(dev, "vkDestroyDescriptorPool", dev->vkDestroyDescriptorPool) &&
        load_dev(dev, "vkAllocateDescriptorSets", dev->vkAllocateDescriptorSets) &&
        load_dev(dev, "vkUpdateDescriptorSets", dev->vkUpdateDescriptorSets) &&
        load_dev(dev, "vkCmdBindDescriptorSets", dev->vkCmdBindDescriptorSets);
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

    /* Multi-pool descriptor allocator (up to 16 pools x 4096 sets = 65536 sets). */
    const VkDescriptorPoolSize pool_sizes[3] = {
        {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 8192u},
        {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 2048u},
        {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 4096u},
    };
    VkDescriptorPoolCreateInfo dpci{};
    dpci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    dpci.maxSets = 4096u;
    dpci.poolSizeCount = 3u;
    dpci.pPoolSizes = pool_sizes;
    if (dev->vkCreateDescriptorPool(dev->device, &dpci, nullptr, &dev->desc_pools[0]) != VK_SUCCESS) {
        ps4_boot_trace("e5-shim: vkCreateDescriptorPool failed");
        uv_vk_destroy_device(dev);
        return nullptr;
    }
    dev->desc_pool_count = 1u;
    dev->desc_pool_active = 0u;

    /* 4 MiB host-visible uniform buffer ring (usse_spirv.c SA blocks are 1520 bytes). */
    dev->ubo_align = static_cast<uint32_t>(dev->dev_props.limits.minUniformBufferOffsetAlignment);
    if (dev->ubo_align == 0) dev->ubo_align = 256u;
    dev->ubo_ring_size = 4u * 1024u * 1024u;
    VkBufferCreateInfo ubci{};
    ubci.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    ubci.size = dev->ubo_ring_size;
    ubci.usage = VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT;
    ubci.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    if (dev->vkCreateBuffer(dev->device, &ubci, nullptr, &dev->ubo_ring) != VK_SUCCESS) {
        ps4_boot_trace("e5-shim: ubo_ring create failed");
        uv_vk_destroy_device(dev);
        return nullptr;
    }
    VkMemoryRequirements ureq{};
    dev->vkGetBufferMemoryRequirements(dev->device, dev->ubo_ring, &ureq);
    uint32_t utype = find_memory_type(dev->mem_props, ureq.memoryTypeBits,
                                      VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT |
                                          VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    if (utype == UINT32_MAX) {
        utype = find_memory_type(dev->mem_props, ureq.memoryTypeBits,
                                 VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT);
    }
    VkMemoryAllocateInfo umai{};
    umai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO;
    umai.allocationSize = ureq.size;
    umai.memoryTypeIndex = utype;
    void *mapped = nullptr;
    if (utype == UINT32_MAX ||
        dev->vkAllocateMemory(dev->device, &umai, nullptr, &dev->ubo_ring_mem) != VK_SUCCESS ||
        dev->vkBindBufferMemory(dev->device, dev->ubo_ring, dev->ubo_ring_mem, 0) != VK_SUCCESS ||
        dev->vkMapMemory(dev->device, dev->ubo_ring_mem, 0, dev->ubo_ring_size, 0, &mapped) != VK_SUCCESS) {
        ps4_boot_trace("e5-shim: ubo_ring alloc/map failed");
        uv_vk_destroy_device(dev);
        return nullptr;
    }
    dev->ubo_ring_ptr = static_cast<uint8_t *>(mapped);

    ps4_boot_tracef("e5-shim: ready on '%s' (queueFamily=%u, uboAlign=%u)",
                    dev->dev_props.deviceName, dev->queue_family, dev->ubo_align);
    return dev;
}

extern "C" void uv_vk_destroy_device(UvVkDevice *dev) {
    if (!dev) return;
    if (dev->device && dev->vkDeviceWaitIdle) dev->vkDeviceWaitIdle(dev->device);
    if (dev->ubo_ring_ptr && dev->ubo_ring_mem && dev->vkUnmapMemory)
        dev->vkUnmapMemory(dev->device, dev->ubo_ring_mem);
    if (dev->ubo_ring && dev->vkDestroyBuffer)
        dev->vkDestroyBuffer(dev->device, dev->ubo_ring, nullptr);
    if (dev->ubo_ring_mem && dev->vkFreeMemory)
        dev->vkFreeMemory(dev->device, dev->ubo_ring_mem, nullptr);
    if (dev->vkDestroyDescriptorPool) {
        for (uint32_t i = 0; i < dev->desc_pool_count; ++i) {
            if (dev->desc_pools[i]) dev->vkDestroyDescriptorPool(dev->device, dev->desc_pools[i], nullptr);
        }
    }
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

extern "C" const char *uv_vk_device_name(const UvVkDevice *dev) {
    return dev ? dev->dev_props.deviceName : "";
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
    tex->is_depth_stencil = finfo->is_depth_stencil != 0;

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
    sh->num_samplers = info->num_samplers;
    sh->num_storage_buffers = info->num_storage_buffers;
    sh->num_uniform_buffers = info->num_uniform_buffers;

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

static void uv_vk_transition_image(UvVkCommandBuffer *cmd, UvVkTexture *tex,
                                   VkImageLayout new_layout) {
    if (!cmd || !tex || tex->layout == new_layout) return;
    VkImageMemoryBarrier barrier{};
    barrier.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    barrier.oldLayout = tex->layout;
    barrier.newLayout = new_layout;
    barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    barrier.image = tex->image;
    barrier.subresourceRange.aspectMask =
        tex->is_depth_stencil ? (VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT)
                              : VK_IMAGE_ASPECT_COLOR_BIT;
    barrier.subresourceRange.baseMipLevel = 0;
    barrier.subresourceRange.levelCount = tex->mip_levels;
    barrier.subresourceRange.baseArrayLayer = 0;
    barrier.subresourceRange.layerCount = tex->layers;
    barrier.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
    cmd->dev->vkCmdPipelineBarrier(cmd->handle,
                                   VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
                                   VK_PIPELINE_STAGE_ALL_COMMANDS_BIT,
                                   0, 0, nullptr, 0, nullptr, 1, &barrier);
    tex->layout = new_layout;
}

extern "C" void uv_vk_cmd_upload_texture(UvVkCommandBuffer *cmd,
                                         const SDL_GPUTextureTransferInfo *src,
                                         const SDL_GPUTextureRegion *dst,
                                         bool cycle) {
    (void)cycle;
    if (!cmd || !cmd->recording || !src || !dst) return;
    auto *tb = reinterpret_cast<UvVkTransferBuffer *>(src->transfer_buffer);
    auto *tex = reinterpret_cast<UvVkTexture *>(dst->texture);
    if (!tb || !tex) return;

    uv_vk_transition_image(cmd, tex, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);

    VkBufferImageCopy region{};
    region.bufferOffset = src->offset;
    region.bufferRowLength = src->pixels_per_row;
    region.bufferImageHeight = src->rows_per_layer;
    region.imageSubresource.aspectMask =
        tex->is_depth_stencil ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;
    region.imageSubresource.mipLevel = dst->mip_level;
    region.imageSubresource.baseArrayLayer = dst->layer;
    region.imageSubresource.layerCount = 1;
    region.imageOffset = {static_cast<int32_t>(dst->x), static_cast<int32_t>(dst->y),
                          static_cast<int32_t>(dst->z)};
    region.imageExtent = {dst->w ? dst->w : tex->width, dst->h ? dst->h : tex->height,
                          dst->d ? dst->d : 1u};
    cmd->dev->vkCmdCopyBufferToImage(cmd->handle, tb->buffer, tex->image,
                                     VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
    uv_vk_transition_image(cmd, tex, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
}

extern "C" void uv_vk_cmd_download_texture(UvVkCommandBuffer *cmd,
                                           const SDL_GPUTextureRegion *src,
                                           const SDL_GPUTextureTransferInfo *dst) {
    if (!cmd || !cmd->recording || !src || !dst) return;
    auto *tex = reinterpret_cast<UvVkTexture *>(src->texture);
    auto *tb = reinterpret_cast<UvVkTransferBuffer *>(dst->transfer_buffer);
    if (!tex || !tb) return;

    uv_vk_transition_image(cmd, tex, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);

    VkBufferImageCopy region{};
    region.bufferOffset = dst->offset;
    region.bufferRowLength = dst->pixels_per_row;
    region.bufferImageHeight = dst->rows_per_layer;
    region.imageSubresource.aspectMask =
        tex->is_depth_stencil ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;
    region.imageSubresource.mipLevel = src->mip_level;
    region.imageSubresource.baseArrayLayer = src->layer;
    region.imageSubresource.layerCount = 1;
    region.imageOffset = {static_cast<int32_t>(src->x), static_cast<int32_t>(src->y),
                          static_cast<int32_t>(src->z)};
    region.imageExtent = {src->w ? src->w : tex->width, src->h ? src->h : tex->height,
                          src->d ? src->d : 1u};
    cmd->dev->vkCmdCopyImageToBuffer(cmd->handle, tex->image,
                                     VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, tb->buffer, 1, &region);
}

extern "C" void uv_vk_cmd_copy_texture(UvVkCommandBuffer *cmd,
                                       const SDL_GPUTextureLocation *src,
                                       const SDL_GPUTextureLocation *dst,
                                       uint32_t w, uint32_t h, uint32_t d,
                                       bool cycle) {
    (void)cycle;
    if (!cmd || !cmd->recording || !src || !dst) return;
    auto *stex = reinterpret_cast<UvVkTexture *>(src->texture);
    auto *dtex = reinterpret_cast<UvVkTexture *>(dst->texture);
    if (!stex || !dtex) return;

    uv_vk_transition_image(cmd, stex, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    uv_vk_transition_image(cmd, dtex, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);

    VkImageCopy region{};
    region.srcSubresource.aspectMask =
        stex->is_depth_stencil ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;
    region.srcSubresource.mipLevel = src->mip_level;
    region.srcSubresource.baseArrayLayer = src->layer;
    region.srcSubresource.layerCount = 1;
    region.srcOffset = {static_cast<int32_t>(src->x), static_cast<int32_t>(src->y),
                        static_cast<int32_t>(src->z)};
    region.dstSubresource.aspectMask =
        dtex->is_depth_stencil ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;
    region.dstSubresource.mipLevel = dst->mip_level;
    region.dstSubresource.baseArrayLayer = dst->layer;
    region.dstSubresource.layerCount = 1;
    region.dstOffset = {static_cast<int32_t>(dst->x), static_cast<int32_t>(dst->y),
                        static_cast<int32_t>(dst->z)};
    region.extent = {w ? w : stex->width, h ? h : stex->height, d ? d : 1u};
    cmd->dev->vkCmdCopyImage(cmd->handle,
                             stex->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                             dtex->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                             1, &region);
}

extern "C" UvVkGraphicsPipeline *uv_vk_create_graphics_pipeline(
    UvVkDevice *dev, const SDL_GPUGraphicsPipelineCreateInfo *info) {
    if (!dev || !info || !info->vertex_shader || !info->fragment_shader) return nullptr;
    auto *vs = reinterpret_cast<UvVkShader *>(info->vertex_shader);
    auto *fs = reinterpret_cast<UvVkShader *>(info->fragment_shader);

    const uint32_t ncolor = info->target_info.num_color_targets;
    const bool has_ds = info->target_info.has_depth_stencil_target;
    if (ncolor > 8) return nullptr;

    VkAttachmentDescription atts[9]{};
    VkAttachmentReference color_refs[8]{};
    VkPipelineColorBlendAttachmentState blend_atts[8]{};

    for (uint32_t i = 0; i < ncolor; ++i) {
        const auto &ct = info->target_info.color_target_descriptions[i];
        atts[i].format = static_cast<VkFormat>(uv_vk_resolve_texture_format(ct.format));
        atts[i].samples = VK_SAMPLE_COUNT_1_BIT;
        atts[i].loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
        atts[i].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        atts[i].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        atts[i].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        atts[i].initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        atts[i].finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        color_refs[i] = {i, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};

        blend_atts[i].blendEnable = ct.blend_state.enable_blend ? VK_TRUE : VK_FALSE;
        blend_atts[i].srcColorBlendFactor =
            static_cast<VkBlendFactor>(uv_vk_blend_factor(ct.blend_state.src_color_blendfactor));
        blend_atts[i].dstColorBlendFactor =
            static_cast<VkBlendFactor>(uv_vk_blend_factor(ct.blend_state.dst_color_blendfactor));
        blend_atts[i].colorBlendOp =
            static_cast<VkBlendOp>(uv_vk_blend_op(ct.blend_state.color_blend_op));
        blend_atts[i].srcAlphaBlendFactor =
            static_cast<VkBlendFactor>(uv_vk_blend_factor(ct.blend_state.src_alpha_blendfactor));
        blend_atts[i].dstAlphaBlendFactor =
            static_cast<VkBlendFactor>(uv_vk_blend_factor(ct.blend_state.dst_alpha_blendfactor));
        blend_atts[i].alphaBlendOp =
            static_cast<VkBlendOp>(uv_vk_blend_op(ct.blend_state.alpha_blend_op));
        blend_atts[i].colorWriteMask =
            ct.blend_state.enable_color_write_mask
                ? static_cast<VkColorComponentFlags>(ct.blend_state.color_write_mask)
                : (VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                   VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT);
    }

    VkAttachmentReference ds_ref{};
    uint32_t att_count = ncolor;
    if (has_ds) {
        atts[att_count].format =
            static_cast<VkFormat>(uv_vk_resolve_texture_format(info->target_info.depth_stencil_format));
        atts[att_count].samples = VK_SAMPLE_COUNT_1_BIT;
        atts[att_count].loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
        atts[att_count].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
        atts[att_count].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
        atts[att_count].stencilStoreOp = VK_ATTACHMENT_STORE_OP_STORE;
        atts[att_count].initialLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        atts[att_count].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        ds_ref = {att_count, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
        ++att_count;
    }

    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = ncolor;
    subpass.pColorAttachments = ncolor ? color_refs : nullptr;
    subpass.pDepthStencilAttachment = has_ds ? &ds_ref : nullptr;

    VkRenderPassCreateInfo rpci{};
    rpci.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    rpci.attachmentCount = att_count;
    rpci.pAttachments = atts;
    rpci.subpassCount = 1;
    rpci.pSubpasses = &subpass;

    auto *pipe = new (std::nothrow) UvVkGraphicsPipeline();
    if (!pipe) return nullptr;

    if (dev->vkCreateRenderPass(dev->device, &rpci, nullptr, &pipe->compat_rp) != VK_SUCCESS) {
        delete pipe;
        return nullptr;
    }

    auto make_res_layout = [&](VkShaderStageFlags stage, uint32_t nsmp, uint32_t nssbo,
                               VkDescriptorSetLayout *out) -> bool {
        VkDescriptorSetLayoutBinding bindings[20]{};
        uint32_t nb = 0;
        for (uint32_t i = 0; i < nsmp && nb < 20; ++i) {
            bindings[nb].binding = i;
            bindings[nb].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            bindings[nb].descriptorCount = 1;
            bindings[nb].stageFlags = stage;
            ++nb;
        }
        for (uint32_t i = 0; i < nssbo && nb < 20; ++i) {
            bindings[nb].binding = nsmp + i;
            bindings[nb].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
            bindings[nb].descriptorCount = 1;
            bindings[nb].stageFlags = stage;
            ++nb;
        }
        VkDescriptorSetLayoutCreateInfo dlci{};
        dlci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        dlci.bindingCount = nb;
        dlci.pBindings = nb ? bindings : nullptr;
        return dev->vkCreateDescriptorSetLayout(dev->device, &dlci, nullptr, out) == VK_SUCCESS;
    };
    auto make_ubo_layout = [&](VkShaderStageFlags stage, uint32_t nubo,
                               VkDescriptorSetLayout *out) -> bool {
        VkDescriptorSetLayoutBinding bindings[4]{};
        uint32_t nb = nubo > 4 ? 4 : nubo;
        for (uint32_t i = 0; i < nb; ++i) {
            bindings[i].binding = i;
            bindings[i].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
            bindings[i].descriptorCount = 1;
            bindings[i].stageFlags = stage;
        }
        VkDescriptorSetLayoutCreateInfo dlci{};
        dlci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
        dlci.bindingCount = nb;
        dlci.pBindings = nb ? bindings : nullptr;
        return dev->vkCreateDescriptorSetLayout(dev->device, &dlci, nullptr, out) == VK_SUCCESS;
    };

    pipe->vs_samplers = vs->num_samplers;
    pipe->vs_ssbos = vs->num_storage_buffers;
    pipe->vs_ubos = vs->num_uniform_buffers;
    pipe->fs_samplers = fs->num_samplers;
    pipe->fs_ssbos = fs->num_storage_buffers;
    pipe->fs_ubos = fs->num_uniform_buffers;

    bool layouts_ok =
        make_res_layout(VK_SHADER_STAGE_VERTEX_BIT, pipe->vs_samplers, pipe->vs_ssbos, &pipe->set_layouts[0]) &&
        make_ubo_layout(VK_SHADER_STAGE_VERTEX_BIT, pipe->vs_ubos, &pipe->set_layouts[1]) &&
        make_res_layout(VK_SHADER_STAGE_FRAGMENT_BIT, pipe->fs_samplers, pipe->fs_ssbos, &pipe->set_layouts[2]) &&
        make_ubo_layout(VK_SHADER_STAGE_FRAGMENT_BIT, pipe->fs_ubos, &pipe->set_layouts[3]);
    if (!layouts_ok) {
        for (int s = 0; s < 4; ++s) {
            if (pipe->set_layouts[s]) dev->vkDestroyDescriptorSetLayout(dev->device, pipe->set_layouts[s], nullptr);
        }
        dev->vkDestroyRenderPass(dev->device, pipe->compat_rp, nullptr);
        delete pipe;
        return nullptr;
    }

    VkPipelineLayoutCreateInfo plci{};
    plci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    plci.setLayoutCount = 4;
    plci.pSetLayouts = pipe->set_layouts;
    if (dev->vkCreatePipelineLayout(dev->device, &plci, nullptr, &pipe->layout) != VK_SUCCESS) {
        for (int s = 0; s < 4; ++s) {
            if (pipe->set_layouts[s]) dev->vkDestroyDescriptorSetLayout(dev->device, pipe->set_layouts[s], nullptr);
        }
        dev->vkDestroyRenderPass(dev->device, pipe->compat_rp, nullptr);
        delete pipe;
        return nullptr;
    }

    VkPipelineShaderStageCreateInfo stages[2]{};
    stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT;
    stages[0].module = vs->module;
    stages[0].pName = vs->entry;
    stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT;
    stages[1].module = fs->module;
    stages[1].pName = fs->entry;

    /* gfx_gpu.c pulls vertices from SSBOs (no vertex-attribute input buffers). */
    VkPipelineVertexInputStateCreateInfo vi{};
    vi.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;

    VkPipelineInputAssemblyStateCreateInfo ia{};
    ia.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    VkPipelineViewportStateCreateInfo vp{};
    vp.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    vp.viewportCount = 1;
    vp.scissorCount = 1;

    VkPipelineRasterizationStateCreateInfo rs{};
    rs.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    rs.polygonMode = VK_POLYGON_MODE_FILL;
    rs.cullMode = static_cast<VkCullModeFlags>(uv_vk_cull_mode(info->rasterizer_state.cull_mode));
    rs.frontFace = (info->rasterizer_state.front_face == SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE)
                       ? VK_FRONT_FACE_COUNTER_CLOCKWISE
                       : VK_FRONT_FACE_CLOCKWISE;
    rs.depthBiasEnable = info->rasterizer_state.enable_depth_bias ? VK_TRUE : VK_FALSE;
    rs.depthBiasConstantFactor = info->rasterizer_state.depth_bias_constant_factor;
    rs.depthBiasClamp = info->rasterizer_state.depth_bias_clamp;
    rs.depthBiasSlopeFactor = info->rasterizer_state.depth_bias_slope_factor;
    rs.lineWidth = 1.0f;

    VkPipelineMultisampleStateCreateInfo ms{};
    ms.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineDepthStencilStateCreateInfo ds{};
    ds.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    ds.depthTestEnable = info->depth_stencil_state.enable_depth_test ? VK_TRUE : VK_FALSE;
    ds.depthWriteEnable = info->depth_stencil_state.enable_depth_write ? VK_TRUE : VK_FALSE;
    ds.depthCompareOp = static_cast<VkCompareOp>(uv_vk_compare_op(info->depth_stencil_state.compare_op));
    ds.stencilTestEnable = info->depth_stencil_state.enable_stencil_test ? VK_TRUE : VK_FALSE;
    ds.front.failOp = static_cast<VkStencilOp>(uv_vk_stencil_op(info->depth_stencil_state.front_stencil_state.fail_op));
    ds.front.passOp = static_cast<VkStencilOp>(uv_vk_stencil_op(info->depth_stencil_state.front_stencil_state.pass_op));
    ds.front.depthFailOp = static_cast<VkStencilOp>(uv_vk_stencil_op(info->depth_stencil_state.front_stencil_state.depth_fail_op));
    ds.front.compareOp = static_cast<VkCompareOp>(uv_vk_compare_op(info->depth_stencil_state.front_stencil_state.compare_op));
    ds.front.compareMask = info->depth_stencil_state.compare_mask;
    ds.front.writeMask = info->depth_stencil_state.write_mask;
    ds.back.failOp = static_cast<VkStencilOp>(uv_vk_stencil_op(info->depth_stencil_state.back_stencil_state.fail_op));
    ds.back.passOp = static_cast<VkStencilOp>(uv_vk_stencil_op(info->depth_stencil_state.back_stencil_state.pass_op));
    ds.back.depthFailOp = static_cast<VkStencilOp>(uv_vk_stencil_op(info->depth_stencil_state.back_stencil_state.depth_fail_op));
    ds.back.compareOp = static_cast<VkCompareOp>(uv_vk_compare_op(info->depth_stencil_state.back_stencil_state.compare_op));
    ds.back.compareMask = info->depth_stencil_state.compare_mask;
    ds.back.writeMask = info->depth_stencil_state.write_mask;

    VkPipelineColorBlendStateCreateInfo cb{};
    cb.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    cb.attachmentCount = ncolor;
    cb.pAttachments = ncolor ? blend_atts : nullptr;

    const VkDynamicState dyn_states[3] = {
        VK_DYNAMIC_STATE_VIEWPORT,
        VK_DYNAMIC_STATE_SCISSOR,
        VK_DYNAMIC_STATE_STENCIL_REFERENCE,
    };
    VkPipelineDynamicStateCreateInfo dyn{};
    dyn.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    dyn.dynamicStateCount = 3;
    dyn.pDynamicStates = dyn_states;

    VkGraphicsPipelineCreateInfo gpci{};
    gpci.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    gpci.stageCount = 2;
    gpci.pStages = stages;
    gpci.pVertexInputState = &vi;
    gpci.pInputAssemblyState = &ia;
    gpci.pViewportState = &vp;
    gpci.pRasterizationState = &rs;
    gpci.pMultisampleState = &ms;
    gpci.pDepthStencilState = &ds;
    gpci.pColorBlendState = &cb;
    gpci.pDynamicState = &dyn;
    gpci.layout = pipe->layout;
    gpci.renderPass = pipe->compat_rp;
    gpci.subpass = 0;

    if (dev->vkCreateGraphicsPipelines(dev->device, VK_NULL_HANDLE, 1, &gpci, nullptr, &pipe->handle) != VK_SUCCESS) {
        dev->vkDestroyPipelineLayout(dev->device, pipe->layout, nullptr);
        for (int s = 0; s < 4; ++s) {
            if (pipe->set_layouts[s])
                dev->vkDestroyDescriptorSetLayout(dev->device, pipe->set_layouts[s], nullptr);
        }
        dev->vkDestroyRenderPass(dev->device, pipe->compat_rp, nullptr);
        delete pipe;
        return nullptr;
    }
    return pipe;
}

extern "C" void uv_vk_release_graphics_pipeline(UvVkDevice *dev, UvVkGraphicsPipeline *pipe) {
    if (!dev || !pipe) return;
    if (pipe->handle) dev->vkDestroyPipeline(dev->device, pipe->handle, nullptr);
    if (pipe->layout) dev->vkDestroyPipelineLayout(dev->device, pipe->layout, nullptr);
    for (int s = 0; s < 4; ++s) {
        if (pipe->set_layouts[s])
            dev->vkDestroyDescriptorSetLayout(dev->device, pipe->set_layouts[s], nullptr);
    }
    if (pipe->compat_rp) dev->vkDestroyRenderPass(dev->device, pipe->compat_rp, nullptr);
    delete pipe;
}

extern "C" UvVkRenderPass *uv_vk_begin_render_pass(
    UvVkCommandBuffer *cmd,
    const SDL_GPUColorTargetInfo *color_targets,
    uint32_t num_color_targets,
    const SDL_GPUDepthStencilTargetInfo *depth_stencil_target) {
    if (!cmd || !cmd->recording || num_color_targets > 8) return nullptr;
    UvVkDevice *dev = cmd->dev;

    VkAttachmentDescription atts[9]{};
    VkAttachmentReference color_refs[8]{};
    VkImageView views[9]{};
    VkClearValue clears[9]{};
    uint32_t att_count = 0;
    uint32_t width = 0, height = 0;

    for (uint32_t i = 0; i < num_color_targets; ++i) {
        auto *tex = reinterpret_cast<UvVkTexture *>(color_targets[i].texture);
        if (!tex) return nullptr;
        uv_vk_transition_image(cmd, tex, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
        if (width == 0) { width = tex->width; height = tex->height; }

        atts[att_count].format = static_cast<VkFormat>(tex->vk_format);
        atts[att_count].samples = VK_SAMPLE_COUNT_1_BIT;
        atts[att_count].loadOp = static_cast<VkAttachmentLoadOp>(uv_vk_load_op(color_targets[i].load_op));
        atts[att_count].storeOp = static_cast<VkAttachmentStoreOp>(uv_vk_store_op(color_targets[i].store_op));
        atts[att_count].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
        atts[att_count].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
        atts[att_count].initialLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        atts[att_count].finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
        color_refs[i] = {att_count, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
        views[att_count] = tex->view;
        clears[att_count].color.float32[0] = color_targets[i].clear_color.r;
        clears[att_count].color.float32[1] = color_targets[i].clear_color.g;
        clears[att_count].color.float32[2] = color_targets[i].clear_color.b;
        clears[att_count].color.float32[3] = color_targets[i].clear_color.a;
        ++att_count;
    }

    VkAttachmentReference ds_ref{};
    bool has_ds = false;
    if (depth_stencil_target && depth_stencil_target->texture) {
        auto *dtex = reinterpret_cast<UvVkTexture *>(depth_stencil_target->texture);
        uv_vk_transition_image(cmd, dtex, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
        if (width == 0) { width = dtex->width; height = dtex->height; }
        atts[att_count].format = static_cast<VkFormat>(dtex->vk_format);
        atts[att_count].samples = VK_SAMPLE_COUNT_1_BIT;
        atts[att_count].loadOp = static_cast<VkAttachmentLoadOp>(uv_vk_load_op(depth_stencil_target->load_op));
        atts[att_count].storeOp = static_cast<VkAttachmentStoreOp>(uv_vk_store_op(depth_stencil_target->store_op));
        atts[att_count].stencilLoadOp = static_cast<VkAttachmentLoadOp>(uv_vk_load_op(depth_stencil_target->stencil_load_op));
        atts[att_count].stencilStoreOp = static_cast<VkAttachmentStoreOp>(uv_vk_store_op(depth_stencil_target->stencil_store_op));
        atts[att_count].initialLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        atts[att_count].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
        ds_ref = {att_count, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
        views[att_count] = dtex->view;
        clears[att_count].depthStencil.depth = depth_stencil_target->clear_depth;
        clears[att_count].depthStencil.stencil = depth_stencil_target->clear_stencil;
        has_ds = true;
        ++att_count;
    }

    if (att_count == 0 || width == 0 || height == 0) return nullptr;

    VkSubpassDescription subpass{};
    subpass.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    subpass.colorAttachmentCount = num_color_targets;
    subpass.pColorAttachments = num_color_targets ? color_refs : nullptr;
    subpass.pDepthStencilAttachment = has_ds ? &ds_ref : nullptr;

    VkRenderPassCreateInfo rpci{};
    rpci.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO;
    rpci.attachmentCount = att_count;
    rpci.pAttachments = atts;
    rpci.subpassCount = 1;
    rpci.pSubpasses = &subpass;

    auto *pass = new (std::nothrow) UvVkRenderPass();
    if (!pass) return nullptr;
    pass->cmd = cmd;

    if (dev->vkCreateRenderPass(dev->device, &rpci, nullptr, &pass->rp) != VK_SUCCESS) {
        delete pass;
        return nullptr;
    }

    VkFramebufferCreateInfo fbci{};
    fbci.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO;
    fbci.renderPass = pass->rp;
    fbci.attachmentCount = att_count;
    fbci.pAttachments = views;
    fbci.width = width;
    fbci.height = height;
    fbci.layers = 1;
    if (dev->vkCreateFramebuffer(dev->device, &fbci, nullptr, &pass->fb) != VK_SUCCESS) {
        dev->vkDestroyRenderPass(dev->device, pass->rp, nullptr);
        delete pass;
        return nullptr;
    }

    VkRenderPassBeginInfo bi{};
    bi.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO;
    bi.renderPass = pass->rp;
    bi.framebuffer = pass->fb;
    bi.renderArea.extent = {width, height};
    bi.clearValueCount = att_count;
    bi.pClearValues = clears;
    dev->vkCmdBeginRenderPass(cmd->handle, &bi, VK_SUBPASS_CONTENTS_INLINE);
    return pass;
}

extern "C" void uv_vk_end_render_pass(UvVkRenderPass *pass) {
    if (!pass || !pass->cmd || !pass->cmd->dev) return;
    UvVkDevice *dev = pass->cmd->dev;
    dev->vkCmdEndRenderPass(pass->cmd->handle);
    if (pass->fb) dev->vkDestroyFramebuffer(dev->device, pass->fb, nullptr);
    if (pass->rp) dev->vkDestroyRenderPass(dev->device, pass->rp, nullptr);
    delete pass;
}

extern "C" void uv_vk_cmd_blit_texture(UvVkCommandBuffer *cmd, const SDL_GPUBlitInfo *info) {
    if (!cmd || !cmd->recording || !info) return;
    auto *stex = reinterpret_cast<UvVkTexture *>(info->source.texture);
    auto *dtex = reinterpret_cast<UvVkTexture *>(info->destination.texture);
    if (!stex || !dtex) return;

    uv_vk_transition_image(cmd, stex, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    uv_vk_transition_image(cmd, dtex, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);

    VkImageBlit region{};
    region.srcSubresource.aspectMask =
        stex->is_depth_stencil ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;
    region.srcSubresource.mipLevel = info->source.mip_level;
    region.srcSubresource.baseArrayLayer = info->source.layer_or_depth_plane;
    region.srcSubresource.layerCount = 1;
    region.srcOffsets[0] = {static_cast<int32_t>(info->source.x),
                            static_cast<int32_t>(info->source.y), 0};
    region.srcOffsets[1] = {static_cast<int32_t>(info->source.x + info->source.w),
                            static_cast<int32_t>(info->source.y + info->source.h), 1};

    region.dstSubresource.aspectMask =
        dtex->is_depth_stencil ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;
    region.dstSubresource.mipLevel = info->destination.mip_level;
    region.dstSubresource.baseArrayLayer = info->destination.layer_or_depth_plane;
    region.dstSubresource.layerCount = 1;
    region.dstOffsets[0] = {static_cast<int32_t>(info->destination.x),
                            static_cast<int32_t>(info->destination.y), 0};
    region.dstOffsets[1] = {static_cast<int32_t>(info->destination.x + info->destination.w),
                            static_cast<int32_t>(info->destination.y + info->destination.h), 1};

    cmd->dev->vkCmdBlitImage(cmd->handle,
                             stex->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                             dtex->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                             1, &region,
                             static_cast<VkFilter>(uv_vk_filter(info->filter)));
}

static void uv_vk_push_uniform(UvVkCommandBuffer *cmd, UvVkUniformSlice *slots, bool *dirty,
                               uint32_t slot, const void *data, uint32_t length) {
    if (!cmd || !data || length == 0 || slot >= 2u) return;
    UvVkDevice *dev = cmd->dev;
    if (!dev || !dev->ubo_ring_ptr) return;

    if (length > dev->ubo_ring_size) return;
    const uint32_t aligned = (length + dev->ubo_align - 1u) & ~(dev->ubo_align - 1u);
    if (aligned == 0 || aligned > dev->ubo_ring_size) return;
    if (dev->ubo_ring_cursor + aligned > dev->ubo_ring_size) {
        dev->ubo_ring_cursor = 0; /* wrap ring */
    }
    const uint32_t offset = dev->ubo_ring_cursor;
    dev->ubo_ring_cursor += aligned;
    memcpy(dev->ubo_ring_ptr + offset, data, length);

    slots[slot].buffer = dev->ubo_ring;
    slots[slot].offset = offset;
    slots[slot].size = length;
    *dirty = true;
}

extern "C" void uv_vk_reset_descriptor_pools(UvVkDevice *dev) {
    if (!dev || !dev->device || !dev->vkResetDescriptorPool) return;
    for (uint32_t i = 0; i < dev->desc_pool_count; ++i) {
        if (dev->desc_pools[i]) {
            (void)dev->vkResetDescriptorPool(dev->device, dev->desc_pools[i], 0);
        }
    }
    dev->desc_pool_active = 0u;
    dev->ubo_ring_cursor = 0u;
}

extern "C" void uv_vk_push_vertex_uniform(UvVkCommandBuffer *cmd, uint32_t slot,
                                          const void *data, uint32_t length) {
    if (!cmd) return;
    uv_vk_push_uniform(cmd, cmd->vs_ubo, &cmd->vs_ubo_dirty, slot, data, length);
}

extern "C" void uv_vk_push_fragment_uniform(UvVkCommandBuffer *cmd, uint32_t slot,
                                            const void *data, uint32_t length) {
    if (!cmd) return;
    uv_vk_push_uniform(cmd, cmd->fs_ubo, &cmd->fs_ubo_dirty, slot, data, length);
}

extern "C" void uv_vk_bind_graphics_pipeline(UvVkRenderPass *pass, UvVkGraphicsPipeline *pipe) {
    if (!pass || !pipe) return;
    pass->pipe = pipe;
    pass->set0_dirty = (pipe->vs_samplers + pipe->vs_ssbos) > 0;
    pass->set2_dirty = (pipe->fs_samplers + pipe->fs_ssbos) > 0;
    if (pass->cmd) {
        pass->cmd->vs_ubo_dirty = pipe->vs_ubos > 0;
        pass->cmd->fs_ubo_dirty = pipe->fs_ubos > 0;
    }
    pass->cmd->dev->vkCmdBindPipeline(pass->cmd->handle, VK_PIPELINE_BIND_POINT_GRAPHICS, pipe->handle);
}

extern "C" void uv_vk_bind_vertex_samplers(UvVkRenderPass *pass, uint32_t first_slot,
                                           const SDL_GPUTextureSamplerBinding *bindings,
                                           uint32_t count) {
    if (!pass || !bindings) return;
    for (uint32_t i = 0; i < count && (first_slot + i) < 16u; ++i) {
        pass->vs_tsb[first_slot + i] = bindings[i];
    }
    if (first_slot + count > pass->vs_ntsb) {
        pass->vs_ntsb = (first_slot + count > 16u) ? 16u : (first_slot + count);
    }
    pass->set0_dirty = true;
}

extern "C" void uv_vk_bind_vertex_storage_buffers(UvVkRenderPass *pass, uint32_t first_slot,
                                                  UvVkBuffer *const *buffers, uint32_t count) {
    if (!pass || !buffers) return;
    for (uint32_t i = 0; i < count && (first_slot + i) < 4u; ++i) {
        pass->vs_sbuf[first_slot + i] = buffers[i];
    }
    if (first_slot + count > pass->vs_nsbuf) {
        pass->vs_nsbuf = (first_slot + count > 4u) ? 4u : (first_slot + count);
    }
    pass->set0_dirty = true;
}

extern "C" void uv_vk_bind_fragment_samplers(UvVkRenderPass *pass, uint32_t first_slot,
                                             const SDL_GPUTextureSamplerBinding *bindings,
                                             uint32_t count) {
    if (!pass || !bindings) return;
    for (uint32_t i = 0; i < count && (first_slot + i) < 16u; ++i) {
        pass->fs_tsb[first_slot + i] = bindings[i];
    }
    if (first_slot + count > pass->fs_ntsb) {
        pass->fs_ntsb = (first_slot + count > 16u) ? 16u : (first_slot + count);
    }
    pass->set2_dirty = true;
}

extern "C" void uv_vk_bind_fragment_storage_buffers(UvVkRenderPass *pass, uint32_t first_slot,
                                                    UvVkBuffer *const *buffers, uint32_t count) {
    if (!pass || !buffers) return;
    for (uint32_t i = 0; i < count && (first_slot + i) < 4u; ++i) {
        pass->fs_sbuf[first_slot + i] = buffers[i];
    }
    if (first_slot + count > pass->fs_nsbuf) {
        pass->fs_nsbuf = (first_slot + count > 4u) ? 4u : (first_slot + count);
    }
    pass->set2_dirty = true;
}

static VkDescriptorSet uv_vk_alloc_descriptor_set(UvVkDevice *dev, VkDescriptorSetLayout layout) {
    if (!dev || !dev->device || layout == VK_NULL_HANDLE) return VK_NULL_HANDLE;
    const VkDescriptorPoolSize pool_sizes[3] = {
        {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 8192u},
        {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 2048u},
        {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 4096u},
    };
    while (dev->desc_pool_active < UvVkDevice::kMaxDescPools) {
        if (dev->desc_pool_active >= dev->desc_pool_count) {
            VkDescriptorPoolCreateInfo dpci{};
            dpci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
            dpci.maxSets = 4096u;
            dpci.poolSizeCount = 3u;
            dpci.pPoolSizes = pool_sizes;
            if (dev->vkCreateDescriptorPool(dev->device, &dpci, nullptr,
                                            &dev->desc_pools[dev->desc_pool_count]) != VK_SUCCESS) {
                return VK_NULL_HANDLE;
            }
            ++dev->desc_pool_count;
        }
        VkDescriptorSet dset = VK_NULL_HANDLE;
        VkDescriptorSetAllocateInfo ai{};
        ai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
        ai.descriptorPool = dev->desc_pools[dev->desc_pool_active];
        ai.descriptorSetCount = 1;
        ai.pSetLayouts = &layout;
        VkResult r = dev->vkAllocateDescriptorSets(dev->device, &ai, &dset);
        if (r == VK_SUCCESS) return dset;
        if (r == VK_ERROR_OUT_OF_POOL_MEMORY || r == VK_ERROR_FRAGMENTED_POOL) {
            ++dev->desc_pool_active;
            continue;
        }
        return VK_NULL_HANDLE;
    }
    ps4_boot_trace("e5-shim: exhausted all 16 descriptor pools without frame reset");
    return VK_NULL_HANDLE;
}

static void uv_vk_flush_res_set(UvVkRenderPass *pass, uint32_t set_idx,
                                uint32_t nsmp, const SDL_GPUTextureSamplerBinding *tsb,
                                uint32_t nssbo, UvVkBuffer *const *sbuf) {
    UvVkDevice *dev = pass->cmd->dev;
    VkDescriptorSet dset = uv_vk_alloc_descriptor_set(dev, pass->pipe->set_layouts[set_idx]);
    if (dset == VK_NULL_HANDLE) return;

    VkDescriptorImageInfo imgs[16]{};
    VkDescriptorBufferInfo bufs[4]{};
    VkWriteDescriptorSet writes[20]{};
    uint32_t nw = 0;

    for (uint32_t i = 0; i < nsmp && i < 16u; ++i) {
        auto *tex = reinterpret_cast<UvVkTexture *>(tsb[i].texture);
        auto *smp = reinterpret_cast<UvVkSampler *>(tsb[i].sampler);
        if (!tex || !smp) continue;
        imgs[i].sampler = smp->handle;
        imgs[i].imageView = tex->view;
        imgs[i].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        writes[nw].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[nw].dstSet = dset;
        writes[nw].dstBinding = i;
        writes[nw].descriptorCount = 1;
        writes[nw].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        writes[nw].pImageInfo = &imgs[i];
        ++nw;
    }
    for (uint32_t i = 0; i < nssbo && i < 4u; ++i) {
        if (!sbuf[i]) continue;
        bufs[i].buffer = sbuf[i]->buffer;
        bufs[i].offset = 0;
        bufs[i].range = sbuf[i]->size;
        writes[nw].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[nw].dstSet = dset;
        writes[nw].dstBinding = nsmp + i;
        writes[nw].descriptorCount = 1;
        writes[nw].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
        writes[nw].pBufferInfo = &bufs[i];
        ++nw;
    }
    if (nw > 0) dev->vkUpdateDescriptorSets(dev->device, nw, writes, 0, nullptr);
    dev->vkCmdBindDescriptorSets(pass->cmd->handle, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                 pass->pipe->layout, set_idx, 1, &dset, 0, nullptr);
}

static void uv_vk_flush_ubo_set(UvVkRenderPass *pass, uint32_t set_idx,
                                uint32_t nubo, const UvVkUniformSlice *ubos) {
    UvVkDevice *dev = pass->cmd->dev;
    VkDescriptorSet dset = uv_vk_alloc_descriptor_set(dev, pass->pipe->set_layouts[set_idx]);
    if (dset == VK_NULL_HANDLE) return;

    VkDescriptorBufferInfo bufs[2]{};
    VkWriteDescriptorSet writes[2]{};
    uint32_t nw = 0;
    for (uint32_t i = 0; i < nubo && i < 2u; ++i) {
        if (!ubos[i].buffer || ubos[i].size == 0) continue;
        bufs[i].buffer = ubos[i].buffer;
        bufs[i].offset = ubos[i].offset;
        bufs[i].range = ubos[i].size;
        writes[nw].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        writes[nw].dstSet = dset;
        writes[nw].dstBinding = i;
        writes[nw].descriptorCount = 1;
        writes[nw].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        writes[nw].pBufferInfo = &bufs[i];
        ++nw;
    }
    if (nw > 0) dev->vkUpdateDescriptorSets(dev->device, nw, writes, 0, nullptr);
    dev->vkCmdBindDescriptorSets(pass->cmd->handle, VK_PIPELINE_BIND_POINT_GRAPHICS,
                                 pass->pipe->layout, set_idx, 1, &dset, 0, nullptr);
}

static void uv_vk_flush_descriptors(UvVkRenderPass *pass) {
    if (!pass || !pass->pipe || !pass->cmd) return;
    if (pass->set0_dirty && (pass->pipe->vs_samplers + pass->pipe->vs_ssbos) > 0) {
        uv_vk_flush_res_set(pass, 0, pass->pipe->vs_samplers, pass->vs_tsb,
                            pass->pipe->vs_ssbos, pass->vs_sbuf);
        pass->set0_dirty = false;
    }
    if (pass->cmd->vs_ubo_dirty && pass->pipe->vs_ubos > 0) {
        uv_vk_flush_ubo_set(pass, 1, pass->pipe->vs_ubos, pass->cmd->vs_ubo);
        pass->cmd->vs_ubo_dirty = false;
    }
    if (pass->set2_dirty && (pass->pipe->fs_samplers + pass->pipe->fs_ssbos) > 0) {
        uv_vk_flush_res_set(pass, 2, pass->pipe->fs_samplers, pass->fs_tsb,
                            pass->pipe->fs_ssbos, pass->fs_sbuf);
        pass->set2_dirty = false;
    }
    if (pass->cmd->fs_ubo_dirty && pass->pipe->fs_ubos > 0) {
        uv_vk_flush_ubo_set(pass, 3, pass->pipe->fs_ubos, pass->cmd->fs_ubo);
        pass->cmd->fs_ubo_dirty = false;
    }
}

extern "C" void uv_vk_bind_index_buffer(UvVkRenderPass *pass, const SDL_GPUBufferBinding *binding,
                                        SDL_GPUIndexElementSize index_element_size) {
    if (!pass || !binding || !binding->buffer) return;
    auto *buf = reinterpret_cast<UvVkBuffer *>(binding->buffer);
    pass->cmd->dev->vkCmdBindIndexBuffer(
        pass->cmd->handle, buf->buffer, binding->offset,
        static_cast<VkIndexType>(uv_vk_index_type(index_element_size)));
}

extern "C" void uv_vk_set_viewport(UvVkRenderPass *pass, const SDL_GPUViewport *viewport) {
    if (!pass || !viewport) return;
    VkViewport vp{viewport->x, viewport->y, viewport->w, viewport->h,
                  viewport->min_depth, viewport->max_depth};
    pass->cmd->dev->vkCmdSetViewport(pass->cmd->handle, 0, 1, &vp);
}

extern "C" void uv_vk_set_scissor(UvVkRenderPass *pass, const SDL_Rect *scissor) {
    if (!pass || !scissor) return;
    VkRect2D rect{{scissor->x, scissor->y},
                  {static_cast<uint32_t>(scissor->w), static_cast<uint32_t>(scissor->h)}};
    pass->cmd->dev->vkCmdSetScissor(pass->cmd->handle, 0, 1, &rect);
}

extern "C" void uv_vk_set_stencil_reference(UvVkRenderPass *pass, uint8_t reference) {
    if (!pass) return;
    pass->cmd->dev->vkCmdSetStencilReference(pass->cmd->handle, VK_STENCIL_FACE_FRONT_AND_BACK, reference);
}

extern "C" void uv_vk_draw_primitives(UvVkRenderPass *pass, uint32_t num_vertices,
                                      uint32_t num_instances, uint32_t first_vertex,
                                      uint32_t first_instance) {
    if (!pass) return;
    uv_vk_flush_descriptors(pass);
    pass->cmd->dev->vkCmdDraw(pass->cmd->handle, num_vertices, num_instances,
                              first_vertex, first_instance);
}

extern "C" void uv_vk_draw_indexed_primitives(UvVkRenderPass *pass, uint32_t num_indices,
                                              uint32_t num_instances, uint32_t first_index,
                                              int32_t vertex_offset, uint32_t first_instance) {
    if (!pass) return;
    uv_vk_flush_descriptors(pass);
    pass->cmd->dev->vkCmdDrawIndexed(pass->cmd->handle, num_indices, num_instances,
                                     first_index, vertex_offset, first_instance);
}
