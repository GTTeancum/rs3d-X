// third_party/patches/bgfx-vulkan-vr.patch: what bgfx asks while it makes its Vulkan device. All NULL: nothing.
#pragma once
#include <stdint.h>
typedef struct re_VkHooks {
    uint32_t (*instanceExtensions)(const char** out, uint32_t max);
    void*    (*physicalDevice)(void* getInstanceProcAddr, void* instance);
    uint32_t (*deviceExtensions)(const char** out, uint32_t max);
    void     (*ready)(void* instance, void* physicalDevice, void* device, uint32_t queueFamily, void* queue);
} re_VkHooks;
extern re_VkHooks re_vkHooks;
