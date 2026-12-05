#include "vulkan-renderer/context.hpp"
#include "glfw.hpp"
#include "yacsl/containers/stack_array.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/debug/assert.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/math/arithmetic.hpp"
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

using yacsl::memory::MainArenaAllocator, yacsl::debug::log_info,
    yacsl::debug::log_debug;

namespace vulkan_renderer {

using yacsl::u32, yacsl::usize;
using yacsl::containers::Vector, yacsl::containers::StackArray;
using yacsl::debug::assert_eq, yacsl::debug::assert_;
using yacsl::memory::Alignment;

static void set_alloc_callbacks(Context* ctx) noexcept;
static void create_instance(Context* ctx) noexcept;
static void pick_physical_device(Context* ctx) noexcept;
static void get_physical_device_properties(Context* ctx) noexcept;
static void find_queue_family_index(Context* ctx) noexcept;
static void find_memory_type_indices(Context* ctx) noexcept;
static void create_device(Context* ctx) noexcept;
static void create_cmd_pool(Context* ctx) noexcept;
static void create_pipeline_cache(Context* ctx) noexcept;

static void load_global_functions(Context* ctx) noexcept;
static void load_instance_functions(Context* ctx) noexcept;
static void load_device_functions(Context* ctx) noexcept;

ContextInitializer::ContextInitializer() noexcept {
  auto* ctx = reinterpret_cast<Context*>(
      MainArenaAllocator::get()
          .allocate(sizeof(Context), yacsl::memory::Alignment{alignof(Context)})
          .data());
  new (ctx) Context();
  CONTEXT = ctx;

  log_info("Initializing context {}...", ctx);

  set_alloc_callbacks(ctx);
  load_global_functions(ctx);
  create_instance(ctx);
  load_instance_functions(ctx);
  pick_physical_device(ctx);
  get_physical_device_properties(ctx);
  find_queue_family_index(ctx);
  find_memory_type_indices(ctx);
  create_device(ctx);
  load_device_functions(ctx);
  ctx->vk.GetDeviceQueue(ctx->device, ctx->device_info.queue_family_index, 0,
                         &ctx->queue);
  create_cmd_pool(ctx);
  create_pipeline_cache(ctx);

  log_info("Initialized context {}.", CONTEXT);
}

ContextInitializer::~ContextInitializer() noexcept {
  log_info("Deinitializing context {}...", CONTEXT);

  for (auto const& pool : CONTEXT->descriptor_pools) {
    CONTEXT->vk.DestroyDescriptorPool(CONTEXT->device, pool.handle,
                                      &CONTEXT->vk_cpu_alloc_callbacks);
    log_debug("Destroyed descriptor pool {}", pool.handle);
  }

  CONTEXT->vk.DestroyPipelineCache(CONTEXT->device, CONTEXT->pipeline_cache,
                                   &CONTEXT->vk_cpu_alloc_callbacks);
  CONTEXT->vk.DestroyCommandPool(CONTEXT->device, CONTEXT->cmd_pool,
                                 &CONTEXT->vk_cpu_alloc_callbacks);
  CONTEXT->vk.DestroyDevice(CONTEXT->device, &CONTEXT->vk_cpu_alloc_callbacks);
  log_debug("Destroyed device {}", CONTEXT->device);
  CONTEXT->vk.DestroyInstance(CONTEXT->instance,
                              &CONTEXT->vk_cpu_alloc_callbacks);
  log_debug("Destroyed instance {}", CONTEXT->instance);

#ifdef _WIN32
  FreeLibrary(static_cast<HMODULE>(CONTEXT->vulkan_lib));
#else
  dlclose(CONTEXT->vulkan_lib);
#endif

  CONTEXT->~Context();

  log_info("Deinitialized context {}", CONTEXT);
  yacsl::debug::flush_logger();

  CONTEXT = nullptr;
}

void create_instance(Context* ctx) noexcept {
#ifdef VULKAN_RENDERER_VALIDATION_LAYERS
  StackArray<char const*, 1> layers = {"VK_LAYER_KHRONOS_validation"};
#else
  StackArray<char const*, 0> layers = {};
#endif

  Vector<char const*, 10, yacsl::memory::MainArenaAllocator, u32> extensions;

  VkInstanceCreateFlags flags = 0;

  u32 supported_extension_count = 0;
  assert_eq(ctx->vk.EnumerateInstanceExtensionProperties(
                nullptr, &supported_extension_count, nullptr),
            VK_SUCCESS);
  auto extension_properties =
      Vector<VkExtensionProperties>(supported_extension_count);
  assert_eq(
      ctx->vk.EnumerateInstanceExtensionProperties(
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
  assert_eq(ctx->vk.CreateInstance(&info, &ctx->vk_cpu_alloc_callbacks,
                                   &ctx->instance),
            VK_SUCCESS);

  detail::glfw_release();

  log_debug("Created instance {}", ctx->instance);
}

static void pick_physical_device(Context* ctx) noexcept {
  u32 count = 0;
  assert_eq(ctx->vk.EnumeratePhysicalDevices(ctx->instance, &count, nullptr),
            VK_SUCCESS);
  auto devices = yacsl::containers::Vector<VkPhysicalDevice, 4>(count);
  assert_eq(
      ctx->vk.EnumeratePhysicalDevices(ctx->instance, &count, devices.data()),
      VK_SUCCESS);
  ctx->physical_device = devices[0];
}

static void get_physical_device_properties(Context* ctx) noexcept {
  VkPhysicalDeviceProperties properties;
  ctx->vk.GetPhysicalDeviceProperties(ctx->physical_device, &properties);
  ctx->device_info.buffer_map_flush_align =
      yacsl::math::max(properties.limits.minMemoryMapAlignment,
                       properties.limits.nonCoherentAtomSize);
  ctx->device_info.ubo_align =
      properties.limits.minUniformBufferOffsetAlignment;
}

static void find_queue_family_index(Context* ctx) noexcept {
  u32 count = 0;
  ctx->vk.GetPhysicalDeviceQueueFamilyProperties(ctx->physical_device, &count,
                                                 nullptr);
  auto properties_vec = Vector<VkQueueFamilyProperties, 4,
                               yacsl::memory::MainArenaAllocator, u32>(count);
  ctx->vk.GetPhysicalDeviceQueueFamilyProperties(ctx->physical_device, &count,
                                                 properties_vec.data());

  bool found = false;

  for (u32 index : properties_vec.indices()) {
    if ((properties_vec[index].queueFlags & VK_QUEUE_GRAPHICS_BIT) > 0) {
      ctx->device_info.queue_family_index = index;
      found                               = true;
      break;
    }
  }
  assert_(found, "No queue families were found!");
}

static void find_memory_type_indices(Context* ctx) noexcept {
  VkPhysicalDeviceMemoryProperties mem_props;
  ctx->vk.GetPhysicalDeviceMemoryProperties(ctx->physical_device, &mem_props);

  for (u32 i = 0; i < mem_props.memoryTypeCount; ++i) {
    bool const host_visible = (mem_props.memoryTypes[i].propertyFlags &
                               VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) > 0;
    bool const devicelocal  = (mem_props.memoryTypes[i].propertyFlags &
                               VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT) > 0;
    if (host_visible) {
      ctx->device_info.mappable_memory_type_index = i;
    }
    if (devicelocal) {
      ctx->device_info.optimal_memory_type_index = i;
      if (host_visible) {
        break;
      }
    }
  }

  assert_(ctx->device_info.mappable_memory_type_index != VK_MAX_MEMORY_TYPES);
  assert_(ctx->device_info.optimal_memory_type_index != VK_MAX_MEMORY_TYPES);
}

static void create_device(Context* ctx) noexcept {
  Vector<char const*, 2, yacsl::memory::MainArenaAllocator, u32> extensions = {
      "VK_KHR_swapchain",
  };

  u32 supported_extension_count = 0;
  assert_eq(
      ctx->vk.EnumerateDeviceExtensionProperties(
          ctx->physical_device, nullptr, &supported_extension_count, nullptr),
      VK_SUCCESS);
  auto extension_properties =
      Vector<VkExtensionProperties>(supported_extension_count);
  assert_eq(ctx->vk.EnumerateDeviceExtensionProperties(
                ctx->physical_device, nullptr, &supported_extension_count,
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
          .queueFamilyIndex = ctx->device_info.queue_family_index,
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
  assert_eq(ctx->vk.CreateDevice(ctx->physical_device, &info,
                                 &ctx->vk_cpu_alloc_callbacks, &ctx->device),
            VK_SUCCESS);

  log_debug("Created device {}", ctx->device);
}

static void create_cmd_pool(Context* ctx) noexcept {
  VkCommandPoolCreateInfo info = {
      .sType            = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
      .flags            = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
      .queueFamilyIndex = ctx->device_info.queue_family_index,
  };
  assert_eq(ctx->vk.CreateCommandPool(ctx->device, &info,
                                      &ctx->vk_cpu_alloc_callbacks,
                                      &ctx->cmd_pool),
            VK_SUCCESS);
}

static void create_pipeline_cache(Context* ctx) noexcept {
  VkPipelineCacheCreateInfo info = {
      .sType = VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO,
  };
  assert_eq(ctx->vk.CreatePipelineCache(ctx->device, &info,
                                        &ctx->vk_cpu_alloc_callbacks,
                                        &ctx->pipeline_cache),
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

static void set_alloc_callbacks(Context* ctx) noexcept {
  ctx->vk_cpu_alloc_callbacks = {
      .pUserData             = ctx,
      .pfnAllocation         = alloc_callback,
      .pfnReallocation       = realloc_callback,
      .pfnFree               = free_callback,
      .pfnInternalAllocation = internal_alloc_callback,
      .pfnInternalFree       = internal_free_callback,
  };
}
static void load_global_functions(Context* ctx) noexcept {
#ifdef _WIN32
  ctx->vulkan_lib = LoadLibraryA("vulkan-1.dll");
#elifdef __APPLE__
  ctx->vulkan_lib = dlopen("libvulkan.1.dylib", RTLD_LAZY | RTLD_LOCAL);
#else
  ctx->vulkan_lib = dlopen("libvulkan.so.1", RTLD_LAZY | RTLD_LOCAL);
#endif

  assert_(ctx->vulkan_lib != nullptr, "Failed to load vulkan!");

#ifdef _WIN32
  ctx->vk.GetInstanceProcAddr =
      reinterpret_cast<PFN_vkGetInstanceProcAddr>(GetProcAddress(
          static_cast<HMODULE>(ctx->vulkan_lib), "vkGetInstanceProcAddr"));
#else
  ctx->vk.GetInstanceProcAddr = reinterpret_cast<PFN_vkGetInstanceProcAddr>(
      dlsym(ctx->vulkan_lib, "vkGetInstanceProcAddr"));
#endif
  assert_(ctx->vulkan_lib != nullptr, "Failed to load vkGetInstanceProcAddr!");

  auto load = []<typename F>(F& fptr, char const* name) {
    fptr = reinterpret_cast<F>(CONTEXT->vk.GetInstanceProcAddr(nullptr, name));
    assert_(fptr != nullptr, "Failed to load {}!", name);
  };

  auto& table = ctx->vk;
  // clang-format off
  load(table.EnumerateInstanceExtensionProperties, "vkEnumerateInstanceExtensionProperties");
  load(table.CreateInstance,                       "vkCreateInstance");
  // clang-format on
}

void load_instance_functions(Context* ctx) noexcept {
  auto load = []<typename F>(F& fptr, char const* name) {
    fptr = reinterpret_cast<F>(
        CONTEXT->vk.GetInstanceProcAddr(CONTEXT->instance, name));
    assert_(fptr != nullptr, "Failed to load {}!", name);
  };

  auto& table = ctx->vk;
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

void load_device_functions(Context* ctx) noexcept {
  auto load = []<typename F>(F& fptr, char const* name) {
    fptr = reinterpret_cast<F>(
        CONTEXT->vk.GetDeviceProcAddr(CONTEXT->device, name));
    assert_(fptr != nullptr, "Failed to load {}!", name);
  };

  auto& table = ctx->vk;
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
