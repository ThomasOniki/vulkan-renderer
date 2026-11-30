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

using yacsl::u32, yacsl::usize;
using yacsl::containers::Vector, yacsl::containers::StackArray;
using yacsl::debug::assert_eq, yacsl::debug::assert_;
using yacsl::memory::Alignment;

static void set_alloc_callbacks() noexcept;
static void create_instance() noexcept;
static void pick_physical_device() noexcept;
static void find_queue_family_index() noexcept;
static void find_memory_type_indices() noexcept;
static void create_device() noexcept;
static void create_cmd_pool() noexcept;
static void create_pipeline_cache() noexcept;

static void load_global_functions() noexcept;
static void load_instance_functions() noexcept;
static void load_devicefunctions() noexcept;

ContextInitializer::ContextInitializer() noexcept {
  CONTEXT = reinterpret_cast<Context*>(
      MainArenaAllocator::get()
          .allocate(sizeof(Context), yacsl::memory::Alignment{alignof(Context)})
          .data());
  new (CONTEXT) Context();

  set_alloc_callbacks();
  load_global_functions();
  create_instance();
  load_instance_functions();
  pick_physical_device();
  find_queue_family_index();
  find_memory_type_indices();
  create_device();
  load_devicefunctions();
  CONTEXT->vk.GetDeviceQueue(CONTEXT->device,
                             CONTEXT->device_info.queue_family_index, 0,
                             &CONTEXT->queue);
  create_cmd_pool();
  create_pipeline_cache();
}

ContextInitializer::~ContextInitializer() noexcept {
  CONTEXT->vk.DestroyPipelineCache(CONTEXT->device, CONTEXT->pipeline_cache_,
                                   &CONTEXT->vkcpu_alloc_callbacks);
  CONTEXT->vk.DestroyCommandPool(CONTEXT->device, CONTEXT->cmd_pool_,
                                 &CONTEXT->vkcpu_alloc_callbacks);
  CONTEXT->vk.DestroyDevice(CONTEXT->device, &CONTEXT->vkcpu_alloc_callbacks);
  CONTEXT->vk.DestroyInstance(CONTEXT->instance_,
                              &CONTEXT->vkcpu_alloc_callbacks);

#ifdef _WIN32
  FreeLibrary(static_cast<HMODULE>(CONTEXT->vulkan_lib_));
#else
  dlclose(CONTEXT->vulkan_lib_);
#endif

  CONTEXT->~Context();
  CONTEXT = nullptr;
}

void create_instance() noexcept {
#ifdef VULKAN_RENDERER_VALIDATION_LAYERS
  StackArray<char const*, 1> layers = {"VK_LAYER_KHRONOS_validation"};
#else
  StackArray<char const*, 0> layers = {};
#endif

  Vector<char const*, 10, yacsl::memory::MainArenaAllocator, u32> extensions;

  VkInstanceCreateFlags flags = 0;

  u32 supported_extension_count = 0;
  assert_eq(CONTEXT->vk.EnumerateInstanceExtensionProperties(
                nullptr, &supported_extension_count, nullptr),
            VK_SUCCESS);
  auto extension_properties =
      Vector<VkExtensionProperties>(supported_extension_count);
  assert_eq(
      CONTEXT->vk.EnumerateInstanceExtensionProperties(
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
  assert_eq(CONTEXT->vk.CreateInstance(&info, &CONTEXT->vkcpu_alloc_callbacks,
                                       &CONTEXT->instance_),
            VK_SUCCESS);

  detail::glfw_release();
}

static void pick_physical_device() noexcept {
  u32 count = 0;
  assert_eq(
      CONTEXT->vk.EnumeratePhysicalDevices(CONTEXT->instance_, &count, nullptr),
      VK_SUCCESS);
  auto devices = yacsl::containers::Vector<VkPhysicalDevice, 4>(count);
  assert_eq(CONTEXT->vk.EnumeratePhysicalDevices(CONTEXT->instance_, &count,
                                                 devices.data()),
            VK_SUCCESS);
  CONTEXT->physical_device = devices[0];
}

static void find_queue_family_index() noexcept {
  u32 count = 0;
  CONTEXT->vk.GetPhysicalDeviceQueueFamilyProperties(CONTEXT->physical_device,
                                                     &count, nullptr);
  auto properties_vec = Vector<VkQueueFamilyProperties, 4,
                               yacsl::memory::MainArenaAllocator, u32>(count);
  CONTEXT->vk.GetPhysicalDeviceQueueFamilyProperties(
      CONTEXT->physical_device, &count, properties_vec.data());

  bool found = false;

  for (u32 index : properties_vec.indices()) {
    if ((properties_vec[index].queueFlags & VK_QUEUE_GRAPHICS_BIT) > 0) {
      CONTEXT->device_info.queue_family_index = index;
      found                                   = true;
      break;
    }
  }
  assert_(found, "No queue families were found!");
}

static void find_memory_type_indices() noexcept {
  VkPhysicalDeviceMemoryProperties mem_props;
  CONTEXT->vk.GetPhysicalDeviceMemoryProperties(CONTEXT->physical_device,
                                                &mem_props);

  for (u32 i = 0; i < mem_props.memoryTypeCount; ++i) {
    bool const host_visible = (mem_props.memoryTypes[i].propertyFlags &
                               VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) > 0;
    bool const devicelocal  = (mem_props.memoryTypes[i].propertyFlags &
                               VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) > 0;
    if (host_visible) {
      CONTEXT->device_info.mappable_memory_type_index = i;
    }
    if (devicelocal) {
      CONTEXT->device_info.optimal_memory_type_index = i;
      if (host_visible) {
        break;
      }
    }
  }

  assert_(CONTEXT->device_info.mappable_memory_type_index !=
          VK_MAX_MEMORY_TYPES);
  assert_(CONTEXT->device_info.optimal_memory_type_index !=
          VK_MAX_MEMORY_TYPES);
}

static void create_device() noexcept {
  Vector<char const*, 2, yacsl::memory::MainArenaAllocator, u32> extensions = {
      "VK_KHR_swapchain",
  };

  u32 supported_extension_count = 0;
  assert_eq(CONTEXT->vk.EnumerateDeviceExtensionProperties(
                CONTEXT->physical_device, nullptr, &supported_extension_count,
                nullptr),
            VK_SUCCESS);
  auto extension_properties =
      Vector<VkExtensionProperties>(supported_extension_count);
  assert_eq(CONTEXT->vk.EnumerateDeviceExtensionProperties(
                CONTEXT->physical_device, nullptr, &supported_extension_count,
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
          .queueFamilyIndex = CONTEXT->device_info.queue_family_index,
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
  assert_eq(CONTEXT->vk.CreateDevice(CONTEXT->physical_device, &info,
                                     &CONTEXT->vkcpu_alloc_callbacks,
                                     &CONTEXT->device),
            VK_SUCCESS);
}

static void create_cmd_pool() noexcept {
  VkCommandPoolCreateInfo info = {
      .sType            = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
      .flags            = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
      .queueFamilyIndex = CONTEXT->device_info.queue_family_index,
  };
  assert_eq(CONTEXT->vk.CreateCommandPool(CONTEXT->device, &info,
                                          &CONTEXT->vkcpu_alloc_callbacks,
                                          &CONTEXT->cmd_pool_),
            VK_SUCCESS);
}

static void create_pipeline_cache() noexcept {
  VkPipelineCacheCreateInfo info = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO,
  };
  assert_eq(CONTEXT->vk.CreatePipelineCache(CONTEXT->device, &info,
                                            &CONTEXT->vkcpu_alloc_callbacks,
                                            &CONTEXT->pipeline_cache_),
            VK_SUCCESS);
}

// NOLINTBEGIN(bugprone-easily-swappable-parameters)
static VKAPI_ATTR void* VKAPI_CALL
alloc_callback(void* pctx, yacsl::usize size, yacsl::usize alignment,
               VkSystemAllocationScope /*scope*/) noexcept {
  auto& ctx = *static_cast<Context*>(pctx);
  void* ptr =
      ctx.vkcpu_arena.allocate(size, yacsl::memory::Alignment{alignment})
          .data();
  ctx.vkcpu_allocs.insert(ptr, size);
  return ptr;
}
static VKAPI_ATTR void* VKAPI_CALL realloc_callback(
    void* pctx, void* original, yacsl::usize size, yacsl::usize alignment,
    VkSystemAllocationScope /*scope*/) noexcept {
  auto& ctx = *static_cast<Context*>(pctx);
  void* ptr =
      ctx.vkcpu_arena.allocate(size, yacsl::memory::Alignment{alignment})
          .data();
  if (original != nullptr) {
    memcpy(ptr, original, ctx.vkcpu_allocs.get(original));
    ctx.vkcpu_allocs.remove(original);
  }
  ctx.vkcpu_allocs.insert(ptr, size);
  return ptr;
}
static VKAPI_ATTR void VKAPI_CALL free_callback(void* pctx,
                                                void* ptr) noexcept {
  auto& self = *static_cast<Context*>(pctx);
  self.vkcpu_allocs.remove(ptr);
}
static VKAPI_ATTR void VKAPI_CALL internal_alloc_callback(
    void* /*pself*/, usize /*size*/, VkInternalAllocationType /*type*/,
    VkSystemAllocationScope /*scope*/) noexcept {}
static VKAPI_ATTR void VKAPI_CALL internal_free_callback(
    void* /*pself*/, usize /*size*/, VkInternalAllocationType /*type*/,
    VkSystemAllocationScope /*scope*/) noexcept {}
// NOLINTEND(bugprone-easily-swappable-parameters)

static void set_alloc_callbacks() noexcept {
  CONTEXT->vkcpu_alloc_callbacks = {
      .pUserData             = CONTEXT,
      .pfnAllocation         = alloc_callback,
      .pfnReallocation       = realloc_callback,
      .pfnFree               = free_callback,
      .pfnInternalAllocation = internal_alloc_callback,
      .pfnInternalFree       = internal_free_callback,
  };
}
static void load_global_functions() noexcept {
#ifdef _WIN32
  CONTEXT->vulkan_lib_ = LoadLibraryA("vulkan-1.dll");
#elifdef __APPLE__
  CONTEXT->vulkan_lib_ = dlopen("libvulkan.1.dylib", RTLD_LAZY | RTLD_LOCAL);
#else
  CONTEXT->vulkan_lib_ = dlopen("libvulkan.so.1", RTLD_LAZY | RTLD_LOCAL);
#endif

  assert_(CONTEXT->vulkan_lib_ != nullptr, "Failed to load vulkan!");

#ifdef _WIN32
  CONTEXT->vk.GetInstanceProcAddr =
      reinterpret_cast<PFN_vkGetInstanceProcAddr>(GetProcAddress(
          static_cast<HMODULE>(CONTEXT->vulkan_lib_), "vkGetInstanceProcAddr"));
#else
  CONTEXT->vk.GetInstanceProcAddr = reinterpret_cast<PFN_vkGetInstanceProcAddr>(
      dlsym(CONTEXT->vulkan_lib_, "vkGetInstanceProcAddr"));
#endif
  assert_(CONTEXT->vulkan_lib_ != nullptr,
          "Failed to load vkGetInstanceProcAddr!");

  auto load = []<typename F>(F& fptr, char const* name) {
    fptr = reinterpret_cast<F>(CONTEXT->vk.GetInstanceProcAddr(nullptr, name));
    assert_(fptr != nullptr, "Failed to load {}!", name);
  };

  auto& table = CONTEXT->vk;
  // clang-format off
  load(table.EnumerateInstanceExtensionProperties, "vkEnumerateInstanceExtensionProperties");
  load(table.CreateInstance,                       "vkCreateInstance");
  // clang-format on
}

void load_instance_functions() noexcept {
  auto load = []<typename F>(F& fptr, char const* name) {
    fptr = reinterpret_cast<F>(
        CONTEXT->vk.GetInstanceProcAddr(CONTEXT->instance_, name));
    assert_(fptr != nullptr, "Failed to load {}!", name);
  };

  auto& table = CONTEXT->vk;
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

void load_devicefunctions() noexcept {
  auto load = []<typename F>(F& fptr, char const* name) {
    fptr = reinterpret_cast<F>(
        CONTEXT->vk.GetDeviceProcAddr(CONTEXT->device, name));
    assert_(fptr != nullptr, "Failed to load {}!", name);
  };

  auto& table = CONTEXT->vk;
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
