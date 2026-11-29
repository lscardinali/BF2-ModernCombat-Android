#pragma once
// Vulkan commands as function pointers (the targets build with VK_NO_PROTOTYPES): loaded from whichever
// vkGetInstanceProcAddr vk::OpenVulkan found, the system loader or a custom driver (libadrenotools, Android). Call sites
// keep the usual names.
#include <vulkan/vulkan.h>

#define VK_DISPATCH_GLOBAL(X) \
    X(vkCreateInstance)       \
    X(vkEnumerateInstanceVersion)

#define VK_DISPATCH_INSTANCE(X)                    \
    X(vkDestroyInstance)                           \
    X(vkEnumeratePhysicalDevices)                  \
    X(vkGetPhysicalDeviceProperties)               \
    X(vkGetPhysicalDeviceProperties2)              \
    X(vkGetPhysicalDeviceFeatures)                 \
    X(vkGetPhysicalDeviceFeatures2)                \
    X(vkGetPhysicalDeviceFormatProperties)         \
    X(vkGetPhysicalDeviceMemoryProperties)         \
    X(vkGetPhysicalDeviceQueueFamilyProperties)    \
    X(vkEnumerateDeviceExtensionProperties)        \
    X(vkCreateDevice)                              \
    X(vkGetDeviceProcAddr)                         \
    X(vkDestroySurfaceKHR)                         \
    X(vkGetPhysicalDeviceSurfaceSupportKHR)        \
    X(vkGetPhysicalDeviceSurfaceCapabilitiesKHR)   \
    X(vkGetPhysicalDeviceSurfaceFormatsKHR)        \
    VK_DISPATCH_PLATFORM_SURFACE(X)

#ifdef _WIN32
#define VK_DISPATCH_PLATFORM_SURFACE(X)  // vk_context.cpp loads vkCreateWin32SurfaceKHR itself (no windows.h here)
#else
#define VK_DISPATCH_PLATFORM_SURFACE(X) X(vkCreateAndroidSurfaceKHR)
#endif

#define VK_DISPATCH_DEVICE(X)          \
    X(vkDestroyDevice)                 \
    X(vkGetDeviceQueue)                \
    X(vkDeviceWaitIdle)                \
    X(vkQueueSubmit)                   \
    X(vkQueuePresentKHR)               \
    X(vkCreateSwapchainKHR)            \
    X(vkDestroySwapchainKHR)           \
    X(vkGetSwapchainImagesKHR)         \
    X(vkAcquireNextImageKHR)           \
    X(vkAllocateMemory)                \
    X(vkFreeMemory)                    \
    X(vkMapMemory)                     \
    X(vkCreateBuffer)                  \
    X(vkDestroyBuffer)                 \
    X(vkBindBufferMemory)              \
    X(vkGetBufferMemoryRequirements)   \
    X(vkCreateImage)                   \
    X(vkDestroyImage)                  \
    X(vkBindImageMemory)               \
    X(vkGetImageMemoryRequirements)    \
    X(vkCreateImageView)               \
    X(vkDestroyImageView)              \
    X(vkCreateSampler)                 \
    X(vkCreateShaderModule)            \
    X(vkCreatePipelineCache)           \
    X(vkGetPipelineCacheData)          \
    X(vkCreatePipelineLayout)          \
    X(vkCreateGraphicsPipelines)       \
    X(vkCreateDescriptorSetLayout)     \
    X(vkCreateDescriptorPool)          \
    X(vkResetDescriptorPool)           \
    X(vkAllocateDescriptorSets)        \
    X(vkUpdateDescriptorSets)          \
    X(vkCreateCommandPool)             \
    X(vkDestroyCommandPool)            \
    X(vkAllocateCommandBuffers)        \
    X(vkFreeCommandBuffers)            \
    X(vkResetCommandBuffer)            \
    X(vkBeginCommandBuffer)            \
    X(vkEndCommandBuffer)              \
    X(vkCreateFence)                   \
    X(vkDestroyFence)                  \
    X(vkResetFences)                   \
    X(vkWaitForFences)                 \
    X(vkCreateSemaphore)               \
    X(vkDestroySemaphore)              \
    X(vkCreateQueryPool)               \
    X(vkGetQueryPoolResults)           \
    X(vkCmdBindPipeline)               \
    X(vkCmdBindDescriptorSets)         \
    X(vkCmdBindIndexBuffer)            \
    X(vkCmdDraw)                       \
    X(vkCmdDrawIndexed)                \
    X(vkCmdClearAttachments)           \
    X(vkCmdClearColorImage)            \
    X(vkCmdCopyBufferToImage)          \
    X(vkCmdCopyImageToBuffer)          \
    X(vkCmdPipelineBarrier)            \
    X(vkCmdPushConstants)              \
    X(vkCmdResetQueryPool)             \
    X(vkCmdWriteTimestamp)             \
    X(vkCmdSetViewport)                \
    X(vkCmdSetScissor)                 \
    X(vkCmdSetBlendConstants)          \
    X(vkCmdSetDepthBias)               \
    X(vkCmdSetStencilCompareMask)      \
    X(vkCmdSetStencilReference)        \
    X(vkCmdSetStencilWriteMask)        \
    X(vkCmdBeginRendering)             \
    X(vkCmdEndRendering)

#define VK_DISPATCH_DECLARE(name) extern PFN_##name name;
extern PFN_vkGetInstanceProcAddr vkGetInstanceProcAddr;
VK_DISPATCH_GLOBAL(VK_DISPATCH_DECLARE)
VK_DISPATCH_INSTANCE(VK_DISPATCH_DECLARE)
VK_DISPATCH_DEVICE(VK_DISPATCH_DECLARE)
#undef VK_DISPATCH_DECLARE

namespace vk {

// Finds Vulkan: the custom driver user/driver names (Android, libadrenotools; see vk_dispatch.cpp), else the system
// loader. Loads the global commands. `user_dir` is the game's user folder, `lib_dir` the app's native library folder.
bool OpenVulkan(const char* user_dir, const char* internal_dir, const char* lib_dir);
void LoadInstance(VkInstance instance);
// The device's commands; dynamic rendering from 1.3 or VK_KHR_dynamic_rendering. False when a command is missing.
bool LoadDevice(VkDevice device, bool core13);
// "stock" or the custom driver's name, for the log
const char* DriverName();
// The game got going with the custom driver (removes user/driver_trial).
void DriverTrialPassed();

}  // namespace vk
