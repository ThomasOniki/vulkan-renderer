#pragma once

#include <vulkan/vulkan_core.h>

#include "vulkan-renderer/compiler/export.hpp"
#include "yacsl/containers/hash_map.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/memory/arena.hpp"
#include "yacsl/type_aliases.hpp"

namespace vulkan_renderer {

struct State;

// This variable is set by StateInitializer().
// You need to set it to the main thread's value if you use multiple threads.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
thread_local inline constinit State const* STATE = nullptr;

struct StateInitializer {
  explicit StateInitializer() noexcept VULKAN_RENDERER_API;
  ~StateInitializer() noexcept VULKAN_RENDERER_API;

  StateInitializer(StateInitializer const&)            = delete;
  StateInitializer(StateInitializer&&)                 = delete;
  StateInitializer& operator=(this StateInitializer&,
                              StateInitializer const&) = delete;
  StateInitializer& operator=(this StateInitializer&,
                              StateInitializer&&)      = delete;
};

struct State {
  using Allocations = yacsl::containers::HashMap<void*, yacsl::usize, 16>;

  struct VulkanCPUAllocCallbacks;

  yacsl::memory::Arena  vk_cpu_arena;
  Allocations           vk_cpu_allocs          = Allocations(16);
  VkAllocationCallbacks vk_cpu_alloc_callbacks = {};
  VkInstance            instance               = VK_NULL_HANDLE;
  VkPhysicalDevice      physical_device        = VK_NULL_HANDLE;
  VkDevice              device                 = VK_NULL_HANDLE;
  VkQueue               queue                  = VK_NULL_HANDLE;

  struct DeviceInfo {
    // max(minMemoryMapAlignment, nonCoherentAtomSize)
    VkDeviceSize buffer_map_flush_align = 0;
    VkDeviceSize ubo_align              = 0;
    VkDeviceSize ssbo_align             = 0;

    yacsl::u32 queue_family_index         = 0;
    yacsl::u32 mappable_memory_type_index = VK_MAX_MEMORY_TYPES;
    yacsl::u32 optimal_memory_type_index  = VK_MAX_MEMORY_TYPES;
  };

  DeviceInfo device_info;

  VkCommandPool   cmd_pool       = VK_NULL_HANDLE;
  VkPipelineCache pipeline_cache = VK_NULL_HANDLE;

  struct DescriptorPool {
    VkDescriptorPool handle;
    yacsl::u32       available_sets;
  };
  mutable yacsl::containers::Vector<DescriptorPool> descriptor_pools;

  // clang-format off
  struct VulkanTable {
#define VULKAN_RENDERER_INSTANCE_FUNCTIONS() \
    X(GetInstanceProcAddr); \
    X(EnumerateInstanceExtensionProperties); \
    X(CreateInstance); \
    X(DestroyInstance); \
    X(EnumeratePhysicalDevices); \
    X(GetPhysicalDeviceProperties); \
    X(GetPhysicalDeviceQueueFamilyProperties); \
    X(GetPhysicalDeviceMemoryProperties); \
    X(EnumerateDeviceExtensionProperties); \
    X(GetPhysicalDeviceSurfaceFormatsKHR); \
    X(GetPhysicalDeviceSurfacePresentModesKHR); \
    X(GetPhysicalDeviceSurfaceCapabilitiesKHR); \
    X(CreateDevice); \
    X(DestroySurfaceKHR)

#define VULKAN_RENDERER_DEVICE_FUNCTIONS() \
    X(GetDeviceProcAddr); \
    X(DestroyDevice); \
    X(GetDeviceQueue); \
    X(CreateCommandPool); \
    X(DestroyCommandPool); \
    X(AllocateCommandBuffers); \
    X(FreeCommandBuffers); \
    X(BeginCommandBuffer); \
    X(EndCommandBuffer); \
    X(CmdCopyBuffer); \
    X(CmdCopyBufferToImage); \
		X(CmdPipelineBarrier); \
    X(CmdBeginRenderPass); \
    X(CmdEndRenderPass); \
    X(CmdSetViewport); \
    X(CmdSetScissor); \
    X(CmdBindPipeline); \
    X(CmdBindIndexBuffer); \
    X(CmdBindVertexBuffers); \
    X(CmdBindDescriptorSets); \
    X(CmdDrawIndexedIndirect); \
    X(CmdDispatch); \
    X(QueueSubmit); \
    X(CreateBuffer); \
    X(DestroyBuffer); \
    X(GetBufferMemoryRequirements); \
    X(AllocateMemory); \
    X(FreeMemory); \
    X(BindBufferMemory); \
    X(MapMemory); \
    X(UnmapMemory); \
    X(FlushMappedMemoryRanges); \
    X(CreateRenderPass); \
    X(DestroyRenderPass); \
    X(CreateImage); \
    X(DestroyImage); \
    X(GetImageMemoryRequirements); \
    X(BindImageMemory); \
    X(CreateImageView); \
    X(DestroyImageView); \
    X(CreateSampler); \
    X(DestroySampler); \
    X(CreateFramebuffer); \
    X(DestroyFramebuffer); \
    X(CreateSemaphore); \
    X(DestroySemaphore); \
    X(CreateFence); \
    X(DestroyFence); \
    X(WaitForFences); \
    X(ResetFences); \
    X(CreateSwapchainKHR); \
    X(DestroySwapchainKHR); \
    X(AcquireNextImageKHR); \
    X(QueuePresentKHR); \
    X(GetSwapchainImagesKHR); \
    X(QueueWaitIdle); \
    X(CreateShaderModule); \
    X(DestroyShaderModule); \
    X(CreatePipelineCache); \
    X(DestroyPipelineCache); \
    X(CreatePipelineLayout); \
    X(DestroyPipelineLayout); \
    X(CreateGraphicsPipelines); \
    X(CreateComputePipelines); \
    X(DestroyPipeline); \
    X(CreateDescriptorPool); \
    X(DestroyDescriptorPool); \
    X(CreateDescriptorSetLayout); \
    X(DestroyDescriptorSetLayout); \
    X(AllocateDescriptorSets); \
    X(FreeDescriptorSets); \
    X(UpdateDescriptorSets)

#define X(func) PFN_vk##func func
	VULKAN_RENDERER_INSTANCE_FUNCTIONS();
	VULKAN_RENDERER_DEVICE_FUNCTIONS();
#undef X
  };
  // clang-format on

  void*       vulkan_lib = nullptr;
  VulkanTable vk         = {};
};

} // namespace vulkan_renderer
