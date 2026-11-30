#include "vulkan-renderer/context.hpp"
#include "context.hpp"
#include "glfw.hpp"
#include "yacsl/containers/stack_array.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/debug/assert.hpp"
#include "yacsl/memory/alignment.hpp"
#include "yacsl/memory/arena.hpp"
#include "yacsl/type_aliases.hpp"
#include <string.h>
#include <vulkan/vulkan_core.h>

#ifdef _WIN32
#include <libloaderapi.h>
#else
#include <dlfcn.h>
#endif

using yacsl::memory::MainArenaAllocator;

namespace vulkan_renderer {

ContextInitializer::ContextInitializer() noexcept {
  CONTEXT = reinterpret_cast<Context*>(
      MainArenaAllocator::get()
          .allocate(sizeof(Context), yacsl::memory::Alignment{alignof(Context)})
          .data());
}
ContextInitializer::~ContextInitializer() noexcept {
  CONTEXT->~Context();
  CONTEXT = nullptr;
}

using yacsl::u32, yacsl::usize;
using yacsl::containers::Vector, yacsl::containers::StackArray;
using yacsl::debug::assert_eq, yacsl::debug::assert_;
using yacsl::memory::Alignment;

struct Context::VulkanCPUAllocCallbacks {
  // NOLINTBEGIN(bugprone-easily-swappable-parameters)
  static VKAPI_ATTR void* VKAPI_CALL
  alloc(void* pself, yacsl::usize size, yacsl::usize alignment,
        VkSystemAllocationScope /*scope*/) noexcept {
    auto& self = *static_cast<Context*>(pself);
    void* ptr =
        self.vk_cpu_arena.allocate(size, yacsl::memory::Alignment{alignment})
            .data();
    self.vk_cpu_allocs.insert(ptr, size);
    return ptr;
  }
  static VKAPI_ATTR void* VKAPI_CALL
  realloc(void* pself, void* original, yacsl::usize size,
          yacsl::usize alignment, VkSystemAllocationScope /*scope*/) noexcept {
    auto& self = *static_cast<Context*>(pself);
    void* ptr =
        self.vk_cpu_arena.allocate(size, yacsl::memory::Alignment{alignment})
            .data();
    if (original != nullptr) {
      memcpy(ptr, original, self.vk_cpu_allocs.get(original));
      self.vk_cpu_allocs.remove(original);
    }
    self.vk_cpu_allocs.insert(ptr, size);
    return ptr;
  }
  static VKAPI_ATTR void VKAPI_CALL free(void* pself, void* ptr) noexcept {
    auto& self = *static_cast<Context*>(pself);
    self.vk_cpu_allocs.remove(ptr);
  }
  static VKAPI_ATTR void VKAPI_CALL internal_alloc(
      void* /*pself*/, usize /*size*/, VkInternalAllocationType /*type*/,
      VkSystemAllocationScope /*scope*/) noexcept {}
  static VKAPI_ATTR void VKAPI_CALL internal_free(
      void* /*pself*/, usize /*size*/, VkInternalAllocationType /*type*/,
      VkSystemAllocationScope /*scope*/) noexcept {}
  // NOLINTEND(bugprone-easily-swappable-parameters)
};

void Context::create_instance(this Context& self) noexcept {
#ifdef VULKAN_RENDERER_VALIDATION_LAYERS
  StackArray<char const*, 1> layers = {"VK_LAYER_KHRONOS_validation"};
#else
  StackArray<char const*, 0> layers = {};
#endif

  Vector<char const*, 10, yacsl::memory::MainArenaAllocator, u32> extensions;

  VkInstanceCreateFlags flags = 0;

  u32 supported_extension_count = 0;
  assert_eq(self.vk_.EnumerateInstanceExtensionProperties(
                nullptr, &supported_extension_count, nullptr),
            VK_SUCCESS);
  auto extension_properties =
      Vector<VkExtensionProperties>(supported_extension_count);
  assert_eq(
      self.vk_.EnumerateInstanceExtensionProperties(
          nullptr, &supported_extension_count, extension_properties.data()),
      VK_SUCCESS);

  for (auto const& properties : extension_properties) {
    if (strcmp(properties.extensionName, "VK_KHR_portability_enumeration") ==
        0) {

      extensions.push_range({
          "VK_KHR_portability_enumeration",
          "VK_KHR_get_physical_device_properties2",
      });
      flags |= VK_INSTANCE_CREATE_ENUMERATE_PORTABILITY_BIT_KHR;
      break;
    }
  }

  detail::glfw_retain();

  u32          glfw_extension_count = 0;
  char const** glfw_extensions =
      glfwGetRequiredInstanceExtensions(&glfw_extension_count);
  assert_(glfw_extensions != nullptr,
          "glfwGetRequiredInstanceExtensions() failed!");

  for (u32 i = 0; i < glfw_extension_count; ++i) {
    extensions.push(glfw_extensions[i]);
  }
  VkInstanceCreateInfo info = {
      .sType                   = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
      .flags                   = flags,
      .pApplicationInfo        = nullptr,
      .enabledLayerCount       = layers.len(),
      .ppEnabledLayerNames     = layers.data(),
      .enabledExtensionCount   = extensions.len(),
      .ppEnabledExtensionNames = extensions.data(),
  };
  assert_eq(self.vk_.CreateInstance(&info, &self.vk_cpu_alloc_callbacks_,
                                    &self.instance_),
            VK_SUCCESS);

  detail::glfw_release();
}

void Context::pick_physical_device(this Context& self) noexcept {
  u32 count = 0;
  assert_eq(self.vk_.EnumeratePhysicalDevices(self.instance_, &count, nullptr),
            VK_SUCCESS);
  auto devices = yacsl::containers::Vector<VkPhysicalDevice, 4>(count);
  assert_eq(
      self.vk_.EnumeratePhysicalDevices(self.instance_, &count, devices.data()),
      VK_SUCCESS);
  self.physical_device_ = devices[0];
}

void Context::find_queue_family_index(this Context& self) noexcept {
  u32 count = 0;
  self.vk_.GetPhysicalDeviceQueueFamilyProperties(self.physical_device_, &count,
                                                  nullptr);
  auto properties_vec = Vector<VkQueueFamilyProperties, 4,
                               yacsl::memory::MainArenaAllocator, u32>(count);
  self.vk_.GetPhysicalDeviceQueueFamilyProperties(self.physical_device_, &count,
                                                  properties_vec.data());

  bool found = false;

  for (u32 index : properties_vec.indices()) {
    if ((properties_vec[index].queueFlags & VK_QUEUE_GRAPHICS_BIT) > 0) {
      self.device_info_.queue_family_index = index;
      found                                = true;
      break;
    }
  }
  assert_(found, "No queue families were found!");
}

void Context::find_memory_type_indices(this Context& self) noexcept {
  VkPhysicalDeviceMemoryProperties mem_props;
  self.vk_.GetPhysicalDeviceMemoryProperties(self.physical_device_, &mem_props);

  for (u32 i = 0; i < mem_props.memoryTypeCount; ++i) {
    bool const host_visible = (mem_props.memoryTypes[i].propertyFlags &
                               VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) > 0;
    bool const device_local = (mem_props.memoryTypes[i].propertyFlags &
                               VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) > 0;
    if (host_visible) {
      self.device_info_.mappable_memory_type_index = i;
    }
    if (device_local) {
      self.device_info_.optimal_memory_type_index = i;
      if (host_visible) {
        break;
      }
    }
  }

  assert_(self.device_info_.mappable_memory_type_index != VK_MAX_MEMORY_TYPES);
  assert_(self.device_info_.optimal_memory_type_index != VK_MAX_MEMORY_TYPES);
}

void Context::create_device(this Context& self) noexcept {
  Vector<char const*, 2, yacsl::memory::MainArenaAllocator, u32> extensions = {
      "VK_KHR_swapchain",
  };

  u32 supported_extension_count = 0;
  assert_eq(
      self.vk_.EnumerateDeviceExtensionProperties(
          self.physical_device_, nullptr, &supported_extension_count, nullptr),
      VK_SUCCESS);
  auto extension_properties =
      Vector<VkExtensionProperties>(supported_extension_count);
  assert_eq(self.vk_.EnumerateDeviceExtensionProperties(
                self.physical_device_, nullptr, &supported_extension_count,
                extension_properties.data()),
            VK_SUCCESS);

  for (auto const& properties : extension_properties) {
    if (strcmp(properties.extensionName, "VK_KHR_portability_subset") == 0) {
      extensions.push("VK_KHR_portability_subset");
      break;
    }
  }

  float              priority     = 1;
  auto               queue_infoes = StackArray<VkDeviceQueueCreateInfo, 1>({
      {
          .sType            = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
          .queueFamilyIndex = self.device_info_.queue_family_index,
          .queueCount       = 1,
          .pQueuePriorities = &priority,
      },
  });
  VkDeviceCreateInfo info         = {
      .sType                   = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
      .queueCreateInfoCount    = queue_infoes.len(),
      .pQueueCreateInfos       = queue_infoes.data(),
      .enabledExtensionCount   = extensions.len(),
      .ppEnabledExtensionNames = extensions.data(),
  };
  assert_eq(self.vk_.CreateDevice(self.physical_device_, &info,
                                  &self.vk_cpu_alloc_callbacks_, &self.device_),
            VK_SUCCESS);
}

void Context::create_cmd_pool(this Context& self) noexcept {
  VkCommandPoolCreateInfo info = {
      .sType            = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
      .flags            = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
      .queueFamilyIndex = self.device_info_.queue_family_index,
  };
  assert_eq(self.vk_.CreateCommandPool(self.device_, &info,
                                       &self.vk_cpu_alloc_callbacks_,
                                       &self.cmd_pool_),
            VK_SUCCESS);
}

void Context::create_pipeline_cache(this Context& self) noexcept {
  VkPipelineCacheCreateInfo info = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO,
  };
  assert_eq(self.vk_.CreatePipelineCache(self.device_, &info,
                                         &self.vk_cpu_alloc_callbacks_,
                                         &self.pipeline_cache_),
            VK_SUCCESS);
}

Context::Context() noexcept
    : vk_cpu_alloc_callbacks_{
          .pUserData             = this,
          .pfnAllocation         = VulkanCPUAllocCallbacks::alloc,
          .pfnReallocation       = VulkanCPUAllocCallbacks::realloc,
          .pfnFree               = VulkanCPUAllocCallbacks::free,
          .pfnInternalAllocation = VulkanCPUAllocCallbacks::internal_alloc,
          .pfnInternalFree       = VulkanCPUAllocCallbacks::internal_free,
      } {
  load_global_functions();
  create_instance();
  load_instance_functions();
  pick_physical_device();
  find_queue_family_index();
  find_memory_type_indices();
  create_device();
  load_device_functions();
  vk_.GetDeviceQueue(device_, device_info_.queue_family_index, 0, &queue_);
  create_cmd_pool();
  create_pipeline_cache();
}

Context::~Context() noexcept {
  vk_.DestroyPipelineCache(device_, pipeline_cache_, &vk_cpu_alloc_callbacks_);
  vk_.DestroyCommandPool(device_, cmd_pool_, &vk_cpu_alloc_callbacks_);
  vk_.DestroyDevice(device_, &vk_cpu_alloc_callbacks_);
  vk_.DestroyInstance(instance_, &vk_cpu_alloc_callbacks_);

#ifdef _WIN32
  FreeLibrary(static_cast<HMODULE>(vulkan_lib_));
#else
  dlclose(vulkan_lib_);
#endif
}

void Context::load_global_functions(this Context& self) noexcept {
#ifdef _WIN32
  self.vulkan_lib_ = LoadLibraryA("vulkan-1.dll");
#elifdef __APPLE__
  self.vulkan_lib_ = dlopen("libvulkan.1.dylib", RTLD_LAZY | RTLD_LOCAL);
#else
  self.vulkan_lib_ = dlopen("libvulkan.so.1", RTLD_LAZY | RTLD_LOCAL);
#endif

  assert_(self.vulkan_lib_ != nullptr, "Failed to load vulkan!");

#ifdef _WIN32
  self.vk_.GetInstanceProcAddr =
      reinterpret_cast<PFN_vkGetInstanceProcAddr>(GetProcAddress(
          static_cast<HMODULE>(self.vulkan_lib_), "vkGetInstanceProcAddr"));
#else
  self.vk_.GetInstanceProcAddr = reinterpret_cast<PFN_vkGetInstanceProcAddr>(
      dlsym(self.vulkan_lib_, "vkGetInstanceProcAddr"));
#endif
  assert_(self.vulkan_lib_ != nullptr, "Failed to load vkGetInstanceProcAddr!");

  auto load = [&self]<typename F>(F& fptr, char const* name) {
    fptr = reinterpret_cast<F>(self.vk_.GetInstanceProcAddr(nullptr, name));
    assert_(fptr != nullptr, "Failed to load {}!", name);
  };

  auto& table = self.vk_;
  // clang-format off
  load(table.EnumerateInstanceExtensionProperties, "vkEnumerateInstanceExtensionProperties");
  load(table.CreateInstance,                       "vkCreateInstance");
  // clang-format on
}

void Context::load_instance_functions(this Context& self) noexcept {
  auto load = [&self]<typename F>(F& fptr, char const* name) {
    fptr =
        reinterpret_cast<F>(self.vk_.GetInstanceProcAddr(self.instance_, name));
    assert_(fptr != nullptr, "Failed to load {}!", name);
  };

  auto& table = self.vk_;
  // clang-format off
  load(table.DestroyInstance,                          "vkDestroyInstance");
  load(table.EnumeratePhysicalDevices,                 "vkEnumeratePhysicalDevices");
  load(table.GetPhysicalDeviceQueueFamilyProperties,   "vkGetPhysicalDeviceQueueFamilyProperties");
  load(table.GetPhysicalDeviceMemoryProperties,        "vkGetPhysicalDeviceMemoryProperties");
  load(table.EnumerateDeviceExtensionProperties,       "vkEnumerateDeviceExtensionProperties");
  load(table.GetPhysicalDeviceSurfaceFormatsKHR,       "vkGetPhysicalDeviceSurfaceFormatsKHR");
  load(table.GetPhysicalDeviceSurfacePresentModesKHR,  "vkGetPhysicalDeviceSurfacePresentModesKHR");
  load(table.GetPhysicalDeviceSurfaceCapabilitiesKHR,  "vkGetPhysicalDeviceSurfaceCapabilitiesKHR");
  load(table.CreateDevice,                             "vkCreateDevice");
  load(table.DestroySurfaceKHR,                        "vkDestroySurfaceKHR");
  // clang-format on

  load(table.GetDeviceProcAddr, "vkGetDeviceProcAddr");
}

void Context::load_device_functions(this Context& self) noexcept {
  auto load = [&self]<typename F>(F& fptr, char const* name) {
    fptr = reinterpret_cast<F>(self.vk_.GetDeviceProcAddr(self.device_, name));
    assert_(fptr != nullptr, "Failed to load {}!", name);
  };

  auto& table = self.vk_;
  // clang-format off
  load(table.GetDeviceProcAddr,                        "vkGetDeviceProcAddr");
  load(table.DestroyDevice,                            "vkDestroyDevice");
  load(table.GetDeviceQueue,                           "vkGetDeviceQueue");
  load(table.CreateCommandPool,                        "vkCreateCommandPool");
  load(table.DestroyCommandPool,                       "vkDestroyCommandPool");
  load(table.AllocateCommandBuffers,                   "vkAllocateCommandBuffers");
  load(table.FreeCommandBuffers,                       "vkFreeCommandBuffers");
  load(table.BeginCommandBuffer,                       "vkBeginCommandBuffer");
  load(table.EndCommandBuffer,                         "vkEndCommandBuffer");
  load(table.CmdCopyBuffer,                            "vkCmdCopyBuffer");
  load(table.CmdBeginRenderPass,                       "vkCmdBeginRenderPass");
  load(table.CmdEndRenderPass,                         "vkCmdEndRenderPass");
  load(table.CmdBindPipeline,                          "vkCmdBindPipeline");
  load(table.CmdBindIndexBuffer,                       "vkCmdBindIndexBuffer");
  load(table.CmdBindVertexBuffers,                     "vkCmdBindVertexBuffers");
  load(table.CmdDrawIndexedIndirect,                   "vkCmdDrawIndexedIndirect");
  load(table.QueueSubmit,                              "vkQueueSubmit");
  load(table.CreateBuffer,                             "vkCreateBuffer");
  load(table.DestroyBuffer,                            "vkDestroyBuffer");
  load(table.GetBufferMemoryRequirements,              "vkGetBufferMemoryRequirements");
  load(table.AllocateMemory,                           "vkAllocateMemory");
  load(table.FreeMemory,                               "vkFreeMemory");
  load(table.BindBufferMemory,                         "vkBindBufferMemory");
  load(table.MapMemory,                                "vkMapMemory");
  load(table.UnmapMemory,                              "vkUnmapMemory");
  load(table.FlushMappedMemoryRanges,                  "vkFlushMappedMemoryRanges");
  load(table.CreateRenderPass,                         "vkCreateRenderPass");
  load(table.DestroyRenderPass,                        "vkDestroyRenderPass");
  load(table.CreateImageView,                          "vkCreateImageView");
  load(table.DestroyImageView,                         "vkDestroyImageView");
  load(table.CreateFramebuffer,                        "vkCreateFramebuffer");
  load(table.DestroyFramebuffer,                       "vkDestroyFramebuffer");
  load(table.CreateSemaphore,                          "vkCreateSemaphore");
  load(table.DestroySemaphore,                         "vkDestroySemaphore");
  load(table.CreateFence,                              "vkCreateFence");
  load(table.DestroyFence,                             "vkDestroyFence");
  load(table.WaitForFences,                            "vkWaitForFences");
  load(table.ResetFences,                              "vkResetFences");
  load(table.CreateSwapchainKHR,                       "vkCreateSwapchainKHR");
  load(table.DestroySwapchainKHR,                      "vkDestroySwapchainKHR");
  load(table.AcquireNextImageKHR,                      "vkAcquireNextImageKHR");
  load(table.QueuePresentKHR,                          "vkQueuePresentKHR");
  load(table.GetSwapchainImagesKHR,                    "vkGetSwapchainImagesKHR");
  load(table.QueueWaitIdle,                            "vkQueueWaitIdle");
  load(table.CreatePipelineCache,                      "vkCreatePipelineCache");
  load(table.DestroyPipelineCache,                     "vkDestroyPipelineCache");
  load(table.CreateGraphicsPipelines,                  "vkCreateGraphicsPipelines");
  load(table.DestroyPipeline,                          "vkDestroyPipeline");
  // clang-format on
}

} // namespace vulkan_renderer
