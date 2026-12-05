#include "vulkan-renderer/bind_group.hpp"
#include "vulkan-renderer/state.hpp"
#include "yacsl/containers/stack_array.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/debug/assert.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/math/arithmetic.hpp"
#include "yacsl/type_aliases.hpp"
#include <vulkan/vulkan_core.h>

using yacsl::u32, yacsl::containers::StackArray, yacsl::containers::Vector32,
    yacsl::debug::assert_eq, yacsl::debug::log_debug;

namespace vulkan_renderer {

static yacsl::usize
get_descriptor_pool_index(BindGroup::Description const& group_desc) {
  auto sizes = StackArray<VkDescriptorPoolSize, 2>({
      VkDescriptorPoolSize{
          .type            = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
          .descriptorCount = yacsl::math::max(u32{16}, group_desc.ubos.len()),
      },
      VkDescriptorPoolSize{
          .type            = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
          .descriptorCount = yacsl::math::max(u32{16}, group_desc.ssbos.len()),
      },
  });

  VkDescriptorPoolCreateInfo info = {
      .sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
      .flags         = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT,
      .maxSets       = yacsl::math::max(u32{16}, group_desc.instance_count),
      .poolSizeCount = sizes.len(),
      .pPoolSizes    = sizes.data(),
  };
  assert_eq(STATE->vk.CreateDescriptorPool(
                STATE->device, &info, &STATE->vk_cpu_alloc_callbacks,
                &STATE->descriptor_pools.push().handle),
            VK_SUCCESS);
  log_debug("Created descriptor pool {}",
            STATE->descriptor_pools.last().handle);
  return STATE->descriptor_pools.len() - 1;
}

BindGroup::BindGroup(Description const& desc) noexcept
    : pool_index_(get_descriptor_pool_index(desc)), sets_(desc.instance_count) {
  Vector32<VkDescriptorSetLayoutBinding> bindings;
  for (auto const idx : desc.ubos.indices()) {
    bindings.push(VkDescriptorSetLayoutBinding{
        .binding         = idx,
        .descriptorType  = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
        .descriptorCount = 1,
        .stageFlags      = desc.ubos[idx].visibility,
    });
  }
  for (auto const idx : desc.ssbos.indices()) {
    bindings.push(VkDescriptorSetLayoutBinding{
        .binding         = desc.ubos.len() + idx,
        .descriptorType  = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
        .descriptorCount = 1,
        .stageFlags      = desc.ssbos[idx].visibility,
    });
  }
  VkDescriptorSetLayoutCreateInfo layout_info = {
      .sType        = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
      .bindingCount = bindings.len(),
      .pBindings    = bindings.data(),
  };
  assert_eq(STATE->vk.CreateDescriptorSetLayout(STATE->device, &layout_info,
                                                &STATE->vk_cpu_alloc_callbacks,
                                                &layout_),
            VK_SUCCESS);

  auto layouts = Vector32<VkDescriptorSetLayout>(desc.instance_count, layout_);

  VkDescriptorSetAllocateInfo alloc_info = {
      .sType              = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
      .descriptorPool     = STATE->descriptor_pools[pool_index_].handle,
      .descriptorSetCount = layouts.len(),
      .pSetLayouts        = layouts.data(),
  };
  assert_eq(STATE->vk.AllocateDescriptorSets(STATE->device, &alloc_info,
                                             sets_.data()),
            VK_SUCCESS);
  log_debug("Allocated descriptor sets {} with pool {}", sets_,
            STATE->descriptor_pools[pool_index_].handle);

  Vector32<VkWriteDescriptorSet> writes;
  for (u32 i = 0; i < desc.instance_count; ++i) {
    for (auto const idx : desc.ubos.indices()) {
      VkDescriptorBufferInfo buf_info = {
          .buffer = desc.ubos[idx].buffer->handle(),
          .offset = desc.ubos[idx].buffer->padded_section_size() * i,
          .range  = desc.ubos[idx].buffer->padded_section_size(),
      };
      writes.push(VkWriteDescriptorSet{
          .sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
          .dstSet          = sets_[i],
          .dstBinding      = idx,
          .descriptorCount = 1,
          .descriptorType  = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
          .pBufferInfo     = &buf_info,
      });
    }
    for (auto const idx : desc.ssbos.indices()) {
      VkDescriptorBufferInfo buf_info = {
          .buffer = desc.ssbos[idx].buffer->handle(),
          .offset = desc.ssbos[idx].buffer->padded_section_size() * i,
          .range  = desc.ssbos[idx].buffer->padded_section_size(),
      };
      writes.push(VkWriteDescriptorSet{
          .sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
          .dstSet          = sets_[i],
          .dstBinding      = desc.ubos.len() + idx,
          .descriptorCount = 1,
          .descriptorType  = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
          .pBufferInfo     = &buf_info,
      });
    }
  }

  STATE->vk.UpdateDescriptorSets(STATE->device, writes.len(), writes.data(), 0,
                                 nullptr);
}

BindGroup::~BindGroup() noexcept {
  if (layout_ != VK_NULL_HANDLE) {
    STATE->vk.DestroyDescriptorSetLayout(STATE->device, layout_,
                                         &STATE->vk_cpu_alloc_callbacks);
    STATE->vk.FreeDescriptorSets(STATE->device,
                                 STATE->descriptor_pools[pool_index_].handle,
                                 sets_.len(), sets_.data());
    log_debug("Freed descriptor sets {} from pool {}", sets_,
              STATE->descriptor_pools[pool_index_].handle);
  }
}

} // namespace vulkan_renderer
