#pragma once

#include "vulkan-renderer/compiler/export.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>
#include <yacsl/containers/hash_map.hpp>
#include <yacsl/memory/arena.hpp>
#include <yacsl/memory/lifetimes.hpp>

namespace vulkan_renderer {

struct Context;

// This variable is set by ContextInitializer().
// You need to set it to the main thread's value if you use multiple threads.
// NOLINTNEXTLINE(cppcoreguidelines-avoid-non-const-global-variables)
thread_local inline constinit Context const* CONTEXT = nullptr;

struct ContextInitializer {
  explicit ContextInitializer() noexcept VULKAN_RENDERER_API;
  ~ContextInitializer() noexcept VULKAN_RENDERER_API;

  ContextInitializer(ContextInitializer const&)            = delete;
  ContextInitializer(ContextInitializer&&)                 = delete;
  ContextInitializer& operator=(this ContextInitializer&,
                                ContextInitializer const&) = delete;
  ContextInitializer& operator=(this ContextInitializer&,
                                ContextInitializer&&)      = delete;
};

struct Context {
  using Allocations = yacsl::containers::HashMap<void*, yacsl::usize, 16>;

  struct VulkanCPUAllocCallbacks;

  yacsl::memory::Arena  vkcpu_arena;
  Allocations           vkcpu_allocs           = Allocations(16);
  VkAllocationCallbacks vk_cpu_alloc_callbacks = {};
  VkInstance            instance               = VK_NULL_HANDLE;
  VkPhysicalDevice      physical_device        = VK_NULL_HANDLE;
  VkDevice              device                 = VK_NULL_HANDLE;
  VkQueue               queue                  = VK_NULL_HANDLE;

  struct DeviceInfo {
    // max(minMemoryMapAlignment, nonCoherentAtomSize)
    VkDeviceSize buffer_map_flush_align;
    VkDeviceSize ubo_align;
    VkDeviceSize ssbo_align;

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
    PFN_vkGetInstanceProcAddr                      GetInstanceProcAddr;
    PFN_vkEnumerateInstanceExtensionProperties     EnumerateInstanceExtensionProperties;
    PFN_vkCreateInstance                           CreateInstance;

    PFN_vkDestroyInstance                          DestroyInstance;
    PFN_vkEnumeratePhysicalDevices                 EnumeratePhysicalDevices;
    PFN_vkGetPhysicalDeviceProperties              GetPhysicalDeviceProperties;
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
    PFN_vkCmdSetViewport                           CmdSetViewport;
    PFN_vkCmdSetScissor                            CmdSetScissor;
    PFN_vkCmdBindPipeline                          CmdBindPipeline;
    PFN_vkCmdBindIndexBuffer                       CmdBindIndexBuffer;
    PFN_vkCmdBindVertexBuffers                     CmdBindVertexBuffers;
    PFN_vkCmdBindDescriptorSets                    CmdBindDescriptorSets;
    PFN_vkCmdDraw                                  CmdDraw;
    PFN_vkCmdDrawIndexed                           CmdDrawIndexed;
    PFN_vkCmdDrawIndexedIndirect                   CmdDrawIndexedIndirect;
    PFN_vkCmdDispatch                              CmdDispatch;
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
    PFN_vkCreateShaderModule                       CreateShaderModule;
    PFN_vkDestroyShaderModule                      DestroyShaderModule;
    PFN_vkCreatePipelineCache                      CreatePipelineCache;
    PFN_vkDestroyPipelineCache                     DestroyPipelineCache;
    PFN_vkCreatePipelineLayout                     CreatePipelineLayout;
    PFN_vkDestroyPipelineLayout                    DestroyPipelineLayout;
    PFN_vkCreateGraphicsPipelines                  CreateGraphicsPipelines;
    PFN_vkCreateComputePipelines                   CreateComputePipelines;
    PFN_vkDestroyPipeline                          DestroyPipeline;
    PFN_vkCreateDescriptorPool                     CreateDescriptorPool;
    PFN_vkDestroyDescriptorPool                    DestroyDescriptorPool;
    PFN_vkCreateDescriptorSetLayout                CreateDescriptorSetLayout;
    PFN_vkDestroyDescriptorSetLayout               DestroyDescriptorSetLayout;
    PFN_vkAllocateDescriptorSets                   AllocateDescriptorSets;
    PFN_vkFreeDescriptorSets                       FreeDescriptorSets;
    PFN_vkUpdateDescriptorSets                     UpdateDescriptorSets;
  };
  // clang-format on

  void*       vulkan_lib = nullptr;
  VulkanTable vk         = {};
};

} // namespace vulkan_renderer
