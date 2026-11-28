#include "vulkan-renderer/context.hpp"
#include "glfw.hpp"
#include "yacsl/containers/stack_array.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/debug/assert.hpp"
#include "yacsl/memory/alignment.hpp"
#include "yacsl/memory/arena.hpp"
#include "yacsl/type_aliases.hpp"
#include <string.h>
#include <vulkan/vulkan_core.h>

namespace vulkan_renderer {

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
  assert_eq(vkEnumerateInstanceExtensionProperties(
                nullptr, &supported_extension_count, nullptr),
            VK_SUCCESS);
  auto extension_properties =
      Vector<VkExtensionProperties>(supported_extension_count);
  assert_eq(vkEnumerateInstanceExtensionProperties(nullptr,
                                                   &supported_extension_count,
                                                   extension_properties.data()),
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
  assert_eq(
      vkCreateInstance(&info, &self.vk_cpu_alloc_callbacks_, &self.instance_),
      VK_SUCCESS);

  detail::glfw_release();
}

void Context::pick_physical_device(this Context& self) noexcept {
  u32 count = 0;
  assert_eq(vkEnumeratePhysicalDevices(self.instance_, &count, nullptr),
            VK_SUCCESS);
  auto devices = yacsl::containers::Vector<VkPhysicalDevice, 4>(count);
  assert_eq(vkEnumeratePhysicalDevices(self.instance_, &count, devices.data()),
            VK_SUCCESS);
  self.physical_device_ = devices[0];
}

void Context::find_queue_family_index(this Context& self) noexcept {
  u32 count = 0;
  vkGetPhysicalDeviceQueueFamilyProperties(self.physical_device_, &count,
                                           nullptr);
  auto properties_vec = Vector<VkQueueFamilyProperties, 4,
                               yacsl::memory::MainArenaAllocator, u32>(count);
  vkGetPhysicalDeviceQueueFamilyProperties(self.physical_device_, &count,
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
  vkGetPhysicalDeviceMemoryProperties(self.physical_device_, &mem_props);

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
  assert_eq(vkEnumerateDeviceExtensionProperties(self.physical_device_, nullptr,
                                                 &supported_extension_count,
                                                 nullptr),
            VK_SUCCESS);
  auto extension_properties =
      Vector<VkExtensionProperties>(supported_extension_count);
  assert_eq(vkEnumerateDeviceExtensionProperties(self.physical_device_, nullptr,
                                                 &supported_extension_count,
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
  assert_eq(vkCreateDevice(self.physical_device_, &info,
                           &self.vk_cpu_alloc_callbacks_, &self.device_),
            VK_SUCCESS);
}

void Context::create_cmd_pool(this Context& self) noexcept {
  VkCommandPoolCreateInfo info = {
      .sType            = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
      .flags            = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
      .queueFamilyIndex = self.device_info_.queue_family_index,
  };
  assert_eq(vkCreateCommandPool(self.device_, &info,
                                &self.vk_cpu_alloc_callbacks_, &self.cmd_pool_),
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
  create_instance();
  pick_physical_device();
  find_queue_family_index();
  find_memory_type_indices();
  create_device();
  vkGetDeviceQueue(device_, device_info_.queue_family_index, 0, &queue_);
  create_cmd_pool();
}

Context::~Context() noexcept {
  vkDestroyCommandPool(device_, cmd_pool_, &vk_cpu_alloc_callbacks_);
  vkDestroyDevice(device_, &vk_cpu_alloc_callbacks_);
  vkDestroyInstance(instance_, &vk_cpu_alloc_callbacks_);
}

} // namespace vulkan_renderer
