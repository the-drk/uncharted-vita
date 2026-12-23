/*
 * E5 bring-up probe: initializes Vulkan via ps4-kit's statically linked RADV
 * (ps4kit::vk_get_instance_proc_addr) and dumps Liverpool (gfx7) device limits
 * and format properties for all E2 texture formats to boot-trace.log.
 */
#ifndef UV_PS4_VK_PROBE_H
#define UV_PS4_VK_PROBE_H

#ifdef __cplusplus
extern "C" {
#endif

/* Returns 0 on success, negative on Vulkan init failure. */
int uv_vk_probe_run(void);

#ifdef __cplusplus
}
#endif
#endif
