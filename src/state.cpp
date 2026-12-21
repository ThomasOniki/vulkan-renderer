#include "vulkan-renderer/state.hpp"

#include <string.h>
#include <vulkan/vk_platform.h>
#include <vulkan/vulkan_core.h>

#include "glfw.hpp"
#include "yacsl/containers/stack_array.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/debug/assert.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/math/arithmetic.hpp"
#include "yacsl/memory/arena.hpp"
#include "yacsl/memory/lifetimes.hpp"
#include "yacsl/memory/raw_memory.hpp"
#include "yacsl/type_aliases.hpp"
#include "yacsl/ranges/integer_range.hpp"

#ifdef _WIN32
#include <libloaderapi.h>
#else
#include <dlfcn.h>
#endif

using yacsl::debug::log_info, yacsl::debug::log_debug;

namespace vulkan_renderer {

using yacsl::u32, yacsl::usize;
using yacsl::containers::Vector, yacsl::containers::Vector32,
    yacsl::containers::StackArray;
using yacsl::debug::assert_eq, yacsl::debug::assert_;

static void set_alloc_callbacks(State* state) noexcept;
static void create_instance(State* state) noexcept;
static void pick_physical_device(State* state) noexcept;
static void get_physical_device_properties(State* state) noexcept;
static void find_queue_family_index(State* state) noexcept;
static void find_memory_type_indices(State* state) noexcept;
static void create_device(State* state) noexcept;
static void create_cmd_pool(State* state) noexcept;
static void create_pipeline_cache(State* state) noexcept;

static void load_global_functions(State* state) noexcept;
static void load_instance_functions(State* state) noexcept;
static void load_device_functions(State* state) noexcept;

StateInitializer::StateInitializer() noexcept {
  auto* state = static_cast<State*>(
      yacsl::memory::MainArenaAllocator::INSTANCE
          .allocate({.size = sizeof(State), .align = alignof(State)})
          .data);
  yacsl::memory::construct_at(state);
  STATE = state;

  log_info("Initializing state {}...", state);

  set_alloc_callbacks(state);
  load_global_functions(state);
  create_instance(state);
  load_instance_functions(state);
  pick_physical_device(state);
  get_physical_device_properties(state);
  find_queue_family_index(state);
  find_memory_type_indices(state);
  create_device(state);
  load_device_functions(state);
  state->vk.GetDeviceQueue(state->device, state->device_info.queue_family_index,
                           0, &state->queue);
  create_cmd_pool(state);
  create_pipeline_cache(state);

  log_info("Initialized state {}.", STATE);
}

StateInitializer::~StateInitializer() noexcept {
  log_info("Deinitializing state {}...", STATE);

  for (auto const& pool : STATE->descriptor_pools) {
    STATE->vk.DestroyDescriptorPool(STATE->device, pool.handle,
                                    &STATE->vk_cpu_alloc_callbacks);
    log_debug("Destroyed descriptor pool {}", pool.handle);
  }

  STATE->vk.DestroyPipelineCache(STATE->device, STATE->pipeline_cache,
                                 &STATE->vk_cpu_alloc_callbacks);
  STATE->vk.DestroyCommandPool(STATE->device, STATE->cmd_pool,
                               &STATE->vk_cpu_alloc_callbacks);
  STATE->vk.DestroyDevice(STATE->device, &STATE->vk_cpu_alloc_callbacks);
  log_debug("Destroyed device {}", STATE->device);
  STATE->vk.DestroyInstance(STATE->instance, &STATE->vk_cpu_alloc_callbacks);
  log_debug("Destroyed instance {}", STATE->instance);

#ifdef _WIN32
  FreeLibrary(static_cast<HMODULE>(STATE->vulkan_lib));
#else
  dlclose(STATE->vulkan_lib);
#endif

  STATE->~State();

  log_info("Deinitialized state {}", STATE);
  yacsl::debug::flush_logger();

  STATE = nullptr;
}

void create_instance(State* state) noexcept {
#ifdef VULKAN_RENDERER_VALIDATION_LAYERS
  StackArray<char const*, 1> layers = {"VK_LAYER_KHRONOS_validation"};
#else
  StackArray<char const*, 0> layers = {};
#endif

  Vector32<char const*, 10> extensions;

  VkInstanceCreateFlags flags = 0;

  u32 supported_extension_count = 0;
  assert_eq(state->vk.EnumerateInstanceExtensionProperties(
                nullptr, &supported_extension_count, nullptr),
            VK_SUCCESS);
  auto extension_properties =
      Vector<VkExtensionProperties>(supported_extension_count);
  assert_eq(
      state->vk.EnumerateInstanceExtensionProperties(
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
  assert_eq(state->vk.CreateInstance(&info, &state->vk_cpu_alloc_callbacks,
                                     &state->instance),
            VK_SUCCESS);

  detail::glfw_release();

  log_debug("Created instance {} with layers {?}, extensions {?}",
            state->instance, layers, extensions);
}

static void pick_physical_device(State* state) noexcept {
  u32 count = 0;
  assert_eq(
      state->vk.EnumeratePhysicalDevices(state->instance, &count, nullptr),
      VK_SUCCESS);
  auto devices = yacsl::containers::Vector<VkPhysicalDevice, 4>(count);
  assert_eq(state->vk.EnumeratePhysicalDevices(state->instance, &count,
                                               devices.data()),
            VK_SUCCESS);
  state->physical_device = devices[0];
}

static void get_physical_device_properties(State* state) noexcept {
  VkPhysicalDeviceProperties properties;
  state->vk.GetPhysicalDeviceProperties(state->physical_device, &properties);
  state->device_info.buffer_map_flush_align =
      yacsl::math::max(properties.limits.minMemoryMapAlignment,
                       properties.limits.nonCoherentAtomSize);
  state->device_info.ubo_align =
      properties.limits.minUniformBufferOffsetAlignment;
}

static void find_queue_family_index(State* state) noexcept {
  u32 count = 0;
  state->vk.GetPhysicalDeviceQueueFamilyProperties(state->physical_device,
                                                   &count, nullptr);
  auto properties_vec = Vector32<VkQueueFamilyProperties, 4>(count);
  state->vk.GetPhysicalDeviceQueueFamilyProperties(
      state->physical_device, &count, properties_vec.data());

  bool found = false;

  for (u32 index : properties_vec.indices()) {
    if ((properties_vec[index].queueFlags & VK_QUEUE_GRAPHICS_BIT) > 0) {
      state->device_info.queue_family_index = index;
      found                                 = true;
      break;
    }
  }
  assert_(found, "No queue families were found!");
}

static void find_memory_type_indices(State* state) noexcept {
  VkPhysicalDeviceMemoryProperties mem_props;
  state->vk.GetPhysicalDeviceMemoryProperties(state->physical_device,
                                              &mem_props);

  for (u32 i = 0; i < mem_props.memoryTypeCount; ++i) {
    bool       host_visible = (mem_props.memoryTypes[i].propertyFlags &
                               VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) > 0;
    bool const devicelocal  = (mem_props.memoryTypes[i].propertyFlags &
                               VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) > 0;
    if (host_visible) {
      state->device_info.mappable_memory_type_index = i;
    }
    if (devicelocal) {
      state->device_info.optimal_memory_type_index = i;
      if (host_visible) {
        break;
      }
    }
  }

  assert_(state->device_info.mappable_memory_type_index != VK_MAX_MEMORY_TYPES);
  assert_(state->device_info.optimal_memory_type_index != VK_MAX_MEMORY_TYPES);
}

static void create_device(State* state) noexcept {
  Vector32<char const*, 2> extensions = {
      "VK_KHR_swapchain",
  };

  u32 supported_extension_count = 0;
  assert_eq(
      state->vk.EnumerateDeviceExtensionProperties(
          state->physical_device, nullptr, &supported_extension_count, nullptr),
      VK_SUCCESS);
  auto extension_properties =
      Vector<VkExtensionProperties>(supported_extension_count);
  assert_eq(state->vk.EnumerateDeviceExtensionProperties(
                state->physical_device, nullptr, &supported_extension_count,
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
          .queueFamilyIndex = state->device_info.queue_family_index,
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
  assert_eq(state->vk.CreateDevice(state->physical_device, &info,
                                   &state->vk_cpu_alloc_callbacks,
                                   &state->device),
            VK_SUCCESS);

  log_debug("Created device {} with extensions {?}", state->device, extensions);
}

static void create_cmd_pool(State* state) noexcept {
  VkCommandPoolCreateInfo info = {
      .sType            = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
      .flags            = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
      .queueFamilyIndex = state->device_info.queue_family_index,
  };
  assert_eq(state->vk.CreateCommandPool(state->device, &info,
                                        &state->vk_cpu_alloc_callbacks,
                                        &state->cmd_pool),
            VK_SUCCESS);
}

static void create_pipeline_cache(State* state) noexcept {
  VkPipelineCacheCreateInfo info = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO,
  };
  assert_eq(state->vk.CreatePipelineCache(state->device, &info,
                                          &state->vk_cpu_alloc_callbacks,
                                          &state->pipeline_cache),
            VK_SUCCESS);
}

// NOLINTBEGIN(bugprone-easily-swappable-parameters)
static VKAPI_ATTR void* VKAPI_CALL
alloc_callback(void* pstate, yacsl::usize size, yacsl::usize alignment,
               VkSystemAllocationScope /*scope*/) noexcept {
  auto& state = *static_cast<State*>(pstate);
  void* ptr =
      state.vk_cpu_arena
          .allocate({
              .size  = yacsl::math::round_up_to_multiple(size, alignment),
              .align = alignment,
          })
          .data;
  state.vk_cpu_allocs.insert(ptr, size);
  return ptr;
}
static VKAPI_ATTR void* VKAPI_CALL realloc_callback(
    void* pstate, void* original, yacsl::usize size, yacsl::usize alignment,
    VkSystemAllocationScope /*scope*/) noexcept {
  auto& state    = *static_cast<State*>(pstate);
  usize old_size = 0;
  if (original != nullptr) {
    old_size = state.vk_cpu_allocs.remove(original);
  }
  void* ptr = state.vk_cpu_arena
                  .reallocate_nocopy(
                      {
                          .data = original,
                          .layout =
                              {
                                  .size  = old_size,
                                  .align = alignment,
                              },
                      },
                      yacsl::math::round_up_to_multiple(size, alignment))
                  .data;
  if (ptr != original) {
    memcpy(ptr, original, yacsl::math::min(old_size, size));
    state.vk_cpu_arena.deallocate(
        {.data = original, .layout = {.size = old_size, .align = alignment}});
  }
  state.vk_cpu_allocs.insert(ptr, size);
  return ptr;
}

static VKAPI_ATTR void VKAPI_CALL free_callback(void* pstate,
                                                void* ptr) noexcept {
  auto& self = *static_cast<State*>(pstate);
  self.vk_cpu_allocs.remove(ptr);
}
static VKAPI_ATTR void VKAPI_CALL internal_alloc_callback(
    void* /*pself*/, usize /*size*/, VkInternalAllocationType /*type*/,
    VkSystemAllocationScope /*scope*/) noexcept {}
static VKAPI_ATTR void VKAPI_CALL internal_free_callback(
    void* /*pself*/, usize /*size*/, VkInternalAllocationType /*type*/,
    VkSystemAllocationScope /*scope*/) noexcept {}
// NOLINTEND(bugprone-easily-swappable-parameters)

static void set_alloc_callbacks(State* state) noexcept {
  state->vk_cpu_alloc_callbacks = {
      .pUserData             = state,
      .pfnAllocation         = alloc_callback,
      .pfnReallocation       = realloc_callback,
      .pfnFree               = free_callback,
      .pfnInternalAllocation = internal_alloc_callback,
      .pfnInternalFree       = internal_free_callback,
  };
}
static void load_global_functions(State* state) noexcept {
#ifdef _WIN32
  state->vulkan_lib = LoadLibraryA("vulkan-1.dll");
#elifdef __APPLE__
  state->vulkan_lib = dlopen("libvulkan.1.dylib", RTLD_LAZY | RTLD_LOCAL);
#else
  state->vulkan_lib = dlopen("libvulkan.so.1", RTLD_LAZY | RTLD_LOCAL);
#endif

  assert_(state->vulkan_lib != nullptr, "Failed to load vulkan!");

#ifdef _WIN32
  state->vk.GetInstanceProcAddr =
      reinterpret_cast<PFN_vkGetInstanceProcAddr>(GetProcAddress(
          static_cast<HMODULE>(state->vulkan_lib), "vkGetInstanceProcAddr"));
#else
  state->vk.GetInstanceProcAddr = reinterpret_cast<PFN_vkGetInstanceProcAddr>(
      dlsym(state->vulkan_lib, "vkGetInstanceProcAddr"));
#endif
  assert_(state->vulkan_lib != nullptr,
          "Failed to load vkGetInstanceProcAddr!");

  auto load = []<typename F>(F& fptr, char const* name) {
    fptr = reinterpret_cast<F>(STATE->vk.GetInstanceProcAddr(nullptr, name));
    assert_(fptr != nullptr, "Failed to load {}!", name);
  };

  auto& table = state->vk;
  // clang-format off
  load(table.EnumerateInstanceExtensionProperties, "vkEnumerateInstanceExtensionProperties");
  load(table.CreateInstance,                       "vkCreateInstance");
  // clang-format on
}

void load_instance_functions(State* state) noexcept {
  auto load = []<typename F>(F& fptr, char const* name) {
    fptr = reinterpret_cast<F>(
        STATE->vk.GetInstanceProcAddr(STATE->instance, name));
    assert_(fptr != nullptr, "Failed to load {}!", name);
  };

  auto& table = state->vk;
  // clang-format off
  load(table.DestroyInstance,                          "vkDestroyInstance");
  load(table.EnumeratePhysicalDevices,                 "vkEnumeratePhysicalDevices");
  load(table.GetPhysicalDeviceProperties,              "vkGetPhysicalDeviceProperties");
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

void load_device_functions(State* state) noexcept {
  auto load = []<typename F>(F& fptr, char const* name) {
    fptr =
        reinterpret_cast<F>(STATE->vk.GetDeviceProcAddr(STATE->device, name));
    assert_(fptr != nullptr, "Failed to load {}!", name);
  };

  auto& table = state->vk;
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
  load(table.CmdCopyBufferToImage,                     "vkCmdCopyBufferToImage");
  load(table.CmdPipelineBarrier,                       "vkCmdPipelineBarrier");
  load(table.CmdBeginRenderPass,                       "vkCmdBeginRenderPass");
  load(table.CmdEndRenderPass,                         "vkCmdEndRenderPass");
  load(table.CmdSetViewport,                           "vkCmdSetViewport");
  load(table.CmdSetScissor,                            "vkCmdSetScissor");
  load(table.CmdBindPipeline,                          "vkCmdBindPipeline");
  load(table.CmdBindIndexBuffer,                       "vkCmdBindIndexBuffer");
  load(table.CmdBindVertexBuffers,                     "vkCmdBindVertexBuffers");
  load(table.CmdBindDescriptorSets,                    "vkCmdBindDescriptorSets");
  load(table.CmdDraw,                                  "vkCmdDraw");
  load(table.CmdDrawIndexed,                           "vkCmdDrawIndexed");
  load(table.CmdDrawIndexedIndirect,                   "vkCmdDrawIndexedIndirect");
  load(table.CmdDispatch,                              "vkCmdDispatch");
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
  load(table.CreateImage,                              "vkCreateImage");
  load(table.DestroyImage,                             "vkDestroyImage");
  load(table.GetImageMemoryRequirements,               "vkGetImageMemoryRequirements");
  load(table.BindImageMemory,                          "vkBindImageMemory");
  load(table.CreateImageView,                          "vkCreateImageView");
  load(table.DestroyImageView,                         "vkDestroyImageView");
  load(table.CreateSampler,                            "vkCreateSampler");
  load(table.DestroySampler,                           "vkDestroySampler");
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
  load(table.CreateShaderModule,                       "vkCreateShaderModule");
  load(table.DestroyShaderModule,                      "vkDestroyShaderModule");
  load(table.CreatePipelineCache,                      "vkCreatePipelineCache");
  load(table.DestroyPipelineCache,                     "vkDestroyPipelineCache");
  load(table.CreatePipelineLayout,                     "vkCreatePipelineLayout");
  load(table.DestroyPipelineLayout,                    "vkDestroyPipelineLayout");
  load(table.CreateGraphicsPipelines,                  "vkCreateGraphicsPipelines");
  load(table.CreateComputePipelines,                   "vkCreateComputePipelines");
  load(table.DestroyPipeline,                          "vkDestroyPipeline");
  load(table.CreateDescriptorPool,                     "vkCreateDescriptorPool");
  load(table.DestroyDescriptorPool,                    "vkDestroyDescriptorPool");
  load(table.CreateDescriptorSetLayout,                "vkCreateDescriptorSetLayout");
  load(table.DestroyDescriptorSetLayout,               "vkDestroyDescriptorSetLayout");
  load(table.AllocateDescriptorSets,                   "vkAllocateDescriptorSets");
  load(table.FreeDescriptorSets,                       "vkFreeDescriptorSets");
  load(table.UpdateDescriptorSets,                     "vkUpdateDescriptorSets");
  // clang-format on
}

} // namespace vulkan_renderer
