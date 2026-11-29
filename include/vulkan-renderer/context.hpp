#pragma once

#include "vulkan-renderer/compiler/export.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>
#include <yacsl/containers/hash_map.hpp>
#include <yacsl/memory/arena.hpp>
#include <yacsl/memory/lifetimes.hpp>

namespace vulkan_renderer {

class Context {
public:
  Context() noexcept VULKAN_RENDERER_API;
  ~Context() noexcept VULKAN_RENDERER_API;

  Context(Context const&)            = delete;
  Context(Context&&)                 = delete;
  Context& operator=(Context const&) = delete;
  Context& operator=(Context&&)      = delete;

  [[nodiscard]] auto instance(this Context const& self) noexcept {
    return self.instance_;
  }
  [[nodiscard]] auto device(this Context const& self) noexcept {
    return self.device_;
  }
  [[nodiscard]] auto physical_device(this Context const& self) noexcept {
    return self.physical_device_;
  }
  [[nodiscard]] auto queue(this Context const& self) noexcept {
    return self.queue_;
  }

  [[nodiscard]] auto const& device_info(this Context const& self) noexcept {
    return self.device_info_;
  }
  [[nodiscard]] auto const&
  vk_cpu_alloc_callbacks(this Context const& self) noexcept {
    return self.vk_cpu_alloc_callbacks_;
  }

  [[nodiscard]] auto cmd_pool(this Context const& self) noexcept {
    return self.cmd_pool_;
  }
  [[nodiscard]] auto pipeline_cache(this Context const& self) noexcept {
    return self.pipeline_cache_;
  }

  [[nodiscard]] auto const& vk(this Context const& self) noexcept {
    return self.vk_;
  }

public:
  struct DeviceInfo {
    yacsl::u32 queue_family_index         = 0;
    yacsl::u32 mappable_memory_type_index = VK_MAX_MEMORY_TYPES;
    yacsl::u32 optimal_memory_type_index  = VK_MAX_MEMORY_TYPES;
  };

  // clang-format off
  struct VulkanTable {
    PFN_vkGetInstanceProcAddr                      GetInstanceProcAddr;
    PFN_vkEnumerateInstanceExtensionProperties     EnumerateInstanceExtensionProperties;
    PFN_vkCreateInstance                           CreateInstance;

    PFN_vkDestroyInstance                          DestroyInstance;
    PFN_vkEnumeratePhysicalDevices                 EnumeratePhysicalDevices;
    PFN_vkGetPhysicalDeviceQueueFamilyProperties   GetPhysicalDeviceQueueFamilyProperties;
    PFN_vkGetPhysicalDeviceMemoryProperties        GetPhysicalDeviceMemoryProperties;
    PFN_vkEnumerateDeviceExtensionProperties       EnumerateDeviceExtensionProperties;
    PFN_vkGetPhysicalDeviceSurfaceFormatsKHR       GetPhysicalDeviceSurfaceFormatsKHR;
    PFN_vkGetPhysicalDeviceSurfacePresentModesKHR  GetPhysicalDeviceSurfacePresentModesKHR;
    PFN_vkGetPhysicalDeviceSurfaceCapabilitiesKHR  GetPhysicalDeviceSurfaceCapabilitiesKHR;
    PFN_vkCreateDevice                             CreateDevice;
    PFN_vkDestroySurfaceKHR                        DestroySurfaceKHR;

    PFN_vkGetDeviceProcAddr                        GetDeviceProcAddr;
    PFN_vkDestroyDevice                            DestroyDevice;
    PFN_vkGetDeviceQueue                           GetDeviceQueue;
    PFN_vkCreateCommandPool                        CreateCommandPool;
    PFN_vkDestroyCommandPool                       DestroyCommandPool;
    PFN_vkAllocateCommandBuffers                   AllocateCommandBuffers;
    PFN_vkFreeCommandBuffers                       FreeCommandBuffers;
    PFN_vkBeginCommandBuffer                       BeginCommandBuffer;
    PFN_vkEndCommandBuffer                         EndCommandBuffer;
    PFN_vkCmdCopyBuffer                            CmdCopyBuffer;
    PFN_vkCmdBeginRenderPass                       CmdBeginRenderPass;
    PFN_vkCmdEndRenderPass                         CmdEndRenderPass;
    PFN_vkCmdBindPipeline                          CmdBindPipeline;
    PFN_vkCmdBindIndexBuffer                       CmdBindIndexBuffer;
    PFN_vkCmdBindVertexBuffers                     CmdBindVertexBuffers;
    PFN_vkCmdDrawIndexedIndirect                   CmdDrawIndexedIndirect;
    PFN_vkQueueSubmit                              QueueSubmit;
    PFN_vkCreateBuffer                             CreateBuffer;
    PFN_vkDestroyBuffer                            DestroyBuffer;
    PFN_vkGetBufferMemoryRequirements              GetBufferMemoryRequirements;
    PFN_vkAllocateMemory                           AllocateMemory;
    PFN_vkFreeMemory                               FreeMemory;
    PFN_vkBindBufferMemory                         BindBufferMemory;
    PFN_vkMapMemory                                MapMemory;
    PFN_vkUnmapMemory                              UnmapMemory;
    PFN_vkFlushMappedMemoryRanges                  FlushMappedMemoryRanges;
    PFN_vkCreateRenderPass                         CreateRenderPass;
    PFN_vkDestroyRenderPass                        DestroyRenderPass;
    PFN_vkCreateImageView                          CreateImageView;
    PFN_vkDestroyImageView                         DestroyImageView;
    PFN_vkCreateFramebuffer                        CreateFramebuffer;
    PFN_vkDestroyFramebuffer                       DestroyFramebuffer;
    PFN_vkCreateSemaphore                          CreateSemaphore;
    PFN_vkDestroySemaphore                         DestroySemaphore;
    PFN_vkCreateFence                              CreateFence;
    PFN_vkDestroyFence                             DestroyFence;
    PFN_vkWaitForFences                            WaitForFences;
    PFN_vkResetFences                              ResetFences;
    PFN_vkCreateSwapchainKHR                       CreateSwapchainKHR;
    PFN_vkDestroySwapchainKHR                      DestroySwapchainKHR;
    PFN_vkAcquireNextImageKHR                      AcquireNextImageKHR;
    PFN_vkQueuePresentKHR                          QueuePresentKHR;
    PFN_vkGetSwapchainImagesKHR                    GetSwapchainImagesKHR;
    PFN_vkQueueWaitIdle                            QueueWaitIdle;
		PFN_vkCreatePipelineCache                      CreatePipelineCache;
		PFN_vkDestroyPipelineCache                     DestroyPipelineCache;
		PFN_vkCreateGraphicsPipelines                  CreateGraphicsPipelines;
		PFN_vkDestroyPipeline                          DestroyPipeline;
  };
  // clang-format on

private:
  using Allocations = yacsl::containers::HashMap<void*, yacsl::usize, 16>;

  struct VulkanCPUAllocCallbacks;

  yacsl::memory::Arena  vk_cpu_arena;
  Allocations           vk_cpu_allocs           = Allocations(16);
  VkAllocationCallbacks vk_cpu_alloc_callbacks_ = {};
  VkInstance            instance_               = VK_NULL_HANDLE;
  VkPhysicalDevice      physical_device_        = VK_NULL_HANDLE;
  VkDevice              device_                 = VK_NULL_HANDLE;
  VkQueue               queue_                  = VK_NULL_HANDLE;
  DeviceInfo            device_info_;

  VkCommandPool   cmd_pool_       = VK_NULL_HANDLE;
  VkPipelineCache pipeline_cache_ = VK_NULL_HANDLE;

  void*       vulkan_lib_ = nullptr;
  VulkanTable vk_         = {};

private:
  void create_instance(this Context& self) noexcept;
  void pick_physical_device(this Context& self) noexcept;
  void find_queue_family_index(this Context& self) noexcept;
  void find_memory_type_indices(this Context& self) noexcept;
  void create_device(this Context& self) noexcept;
  void create_cmd_pool(this Context& self) noexcept;
  void create_pipeline_cache(this Context& self) noexcept;

  void load_global_functions(this Context& self) noexcept;
  void load_instance_functions(this Context& self) noexcept;
  void load_device_functions(this Context& self) noexcept;
};

} // namespace vulkan_renderer
