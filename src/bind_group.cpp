#include "vulkan-renderer/bind_group.hpp"
#include "vulkan-renderer/context.hpp"
#include "vulkan/vulkan_core.h"
#include "yacsl/containers/stack_array.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/debug/assert.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/type_aliases.hpp"

using yacsl::u32, yacsl::containers::StackArray, yacsl::containers::Vector32,
    yacsl::debug::assert_eq, yacsl::debug::log_debug;

namespace vulkan_renderer {

static yacsl::usize get_descriptor_pool_index() {
  auto sizes = StackArray<VkDescriptorPoolSize, 0>({});

  VkDescriptorPoolCreateInfo info = {
      .sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
      .flags         = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT,
      .maxSets       = 16,
      .poolSizeCount = sizes.len(),
      .pPoolSizes    = sizes.data(),
  };
  assert_eq(CONTEXT->vk.CreateDescriptorPool(
                CONTEXT->device, &info, &CONTEXT->vk_cpu_alloc_callbacks,
                &CONTEXT->descriptor_pools.push().handle),
            VK_SUCCESS);
  log_debug("Created descriptor pool {}",
            CONTEXT->descriptor_pools.last().handle);
  return CONTEXT->descriptor_pools.len() - 1;
}

BindGroup::BindGroup(Description const& desc) noexcept
    : pool_index_(get_descriptor_pool_index()), sets_(desc.instance_count) {
  Vector32<VkDescriptorSetLayoutBinding> bindings;
  VkDescriptorSetLayoutCreateInfo        layout_info = {
      .sType        = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
      .bindingCount = bindings.len(),
      .pBindings    = bindings.data(),
  };
  assert_eq(CONTEXT->vk.CreateDescriptorSetLayout(
                CONTEXT->device, &layout_info, &CONTEXT->vk_cpu_alloc_callbacks,
                &layout_),
            VK_SUCCESS);

  auto layouts = Vector32<VkDescriptorSetLayout>(desc.instance_count, layout_);

  VkDescriptorSetAllocateInfo alloc_info = {
      .sType              = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
      .descriptorPool     = CONTEXT->descriptor_pools[pool_index_].handle,
      .descriptorSetCount = layouts.len(),
      .pSetLayouts        = layouts.data(),
  };
  assert_eq(CONTEXT->vk.AllocateDescriptorSets(CONTEXT->device, &alloc_info,
                                               sets_.data()),
            VK_SUCCESS);
  log_debug("Allocated descriptor sets {} with pool {}", sets_,
            CONTEXT->descriptor_pools[pool_index_].handle);
}

BindGroup::~BindGroup() noexcept {
  CONTEXT->vk.DestroyDescriptorSetLayout(CONTEXT->device, layout_,
                                         &CONTEXT->vk_cpu_alloc_callbacks);
  CONTEXT->vk.FreeDescriptorSets(CONTEXT->device,
                                 CONTEXT->descriptor_pools[pool_index_].handle,
                                 sets_.len(), sets_.data());
  log_debug("Freed descriptor sets {} from pool {}", sets_,
            CONTEXT->descriptor_pools[pool_index_].handle);
}

} // namespace vulkan_renderer
