#include "vulkan-renderer/bind_group.hpp"
#include "common.hpp"
#include "vulkan-renderer/gpu_buffer.hpp"
#include "vulkan-renderer/state.hpp"
#include "vulkan-renderer/texture.hpp"
#include "vulkan-renderer/uniform_buffer.hpp"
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
get_descriptor_pool_index(BindGroup::Description const& group_desc,
                          yacsl::u32                    instance_count) {
  auto sizes = StackArray<VkDescriptorPoolSize, 3>({
      VkDescriptorPoolSize{
          .type            = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
          .descriptorCount = yacsl::math::max(u32{16}, group_desc.ubos.len()),
      },
      VkDescriptorPoolSize{
          .type            = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
          .descriptorCount = yacsl::math::max(u32{16}, group_desc.ssbos.len()),
      },
      VkDescriptorPoolSize{
          .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
          .descriptorCount =
              yacsl::math::max(u32{16}, group_desc.textures.len()),
      },
  });

  VkDescriptorPoolCreateInfo info = {
      .sType         = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
      .flags         = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT,
      .maxSets       = yacsl::math::max(u32{16}, instance_count),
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

static VkDescriptorSetLayout
create_layout(BindGroup::Description const& desc) noexcept {
  Vector32<VkDescriptorSetLayoutBinding> bindings;
  for (auto const& ubo : desc.ubos) {
    bindings.push(VkDescriptorSetLayoutBinding{
        .binding         = bindings.len(),
        .descriptorType  = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
        .descriptorCount = 1,
        .stageFlags      = ubo.visibility,
    });
  }
  for (auto const& ssbo : desc.ssbos) {
    bindings.push(VkDescriptorSetLayoutBinding{
        .binding         = bindings.len(),
        .descriptorType  = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
        .descriptorCount = 1,
        .stageFlags      = ssbo.visibility,
    });
  }
  for (auto const& texture : desc.textures) {
    bindings.push(VkDescriptorSetLayoutBinding{
        .binding         = bindings.len(),
        .descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .descriptorCount = 1,
        .stageFlags      = texture.visibility,
    });
  }
  VkDescriptorSetLayoutCreateInfo layout_info = {
      .sType        = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
      .bindingCount = bindings.len(),
      .pBindings    = bindings.data(),
  };

  VkDescriptorSetLayout layout = VK_NULL_HANDLE;
  assert_eq(STATE->vk.CreateDescriptorSetLayout(STATE->device, &layout_info,
                                                &STATE->vk_cpu_alloc_callbacks,
                                                &layout),
            VK_SUCCESS);
  return layout;
}

static void
update_descriptors(BindGroup::Description const&              desc,
                   yacsl::ranges::Slice<VkDescriptorSet, u32> sets) {
  u32 binding_count = desc.ubos.len() + desc.ssbos.len() + desc.textures.len();
  Vector32<VkWriteDescriptorSet>   writes;
  Vector32<VkDescriptorBufferInfo> buf_infoes;
  Vector32<VkDescriptorImageInfo>  img_infoes;
  for (u32 i = 0; i < sets.len(); ++i) {
    for (auto const& ubo : desc.ubos) {
      buf_infoes.push(VkDescriptorBufferInfo{
          .buffer = ubo.buffer->_buffer,
          .offset = ubo.buffer->_section_size * i,
          .range  = ubo.buffer->_section_size,
      });
      writes.push(VkWriteDescriptorSet{
          .sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
          .dstSet          = sets[i],
          .dstBinding      = writes.len() % binding_count,
          .descriptorCount = 1,
          .descriptorType  = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER,
          .pBufferInfo     = &buf_infoes.last(),
      });
    }
    for (auto const& ssbo : desc.ssbos) {
      buf_infoes.push(VkDescriptorBufferInfo{
          .buffer = ssbo.buffer->_buffer,
          .offset = ssbo.buffer->_padded_section_size * i,
          .range  = ssbo.buffer->_padded_section_size,
      });
      writes.push(VkWriteDescriptorSet{
          .sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
          .dstSet          = sets[i],
          .dstBinding      = writes.len() % binding_count,
          .descriptorCount = 1,
          .descriptorType  = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER,
          .pBufferInfo     = &buf_infoes.last(),
      });
    }
    for (auto const& texture : desc.textures) {
      img_infoes.push(VkDescriptorImageInfo{
          .sampler     = texture.texture->_sampler,
          .imageView   = texture.texture->_view,
          .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
      });
      writes.push(VkWriteDescriptorSet{
          .sType           = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
          .dstSet          = sets[i],
          .dstBinding      = writes.len() % binding_count,
          .descriptorCount = 1,
          .descriptorType  = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
          .pImageInfo      = &img_infoes.last(),
      });
    }
  }

  STATE->vk.UpdateDescriptorSets(STATE->device, writes.len(), writes.data(), 0,
                                 nullptr);
}

BindGroup create_bind_group(BindGroup::Description const& desc,
                            u32 instance_count) noexcept {
  BindGroup group;
  group._layout = create_layout(desc);

  group._pool_index = get_descriptor_pool_index(desc, instance_count);
  group._sets.resize(instance_count);

  auto layouts = Vector32<VkDescriptorSetLayout>(instance_count, group._layout);

  VkDescriptorSetAllocateInfo alloc_info = {
      .sType              = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
      .descriptorPool     = STATE->descriptor_pools[group._pool_index].handle,
      .descriptorSetCount = instance_count,
      .pSetLayouts        = layouts.data(),
  };
  assert_eq(STATE->vk.AllocateDescriptorSets(STATE->device, &alloc_info,
                                             group._sets.data()),
            VK_SUCCESS);
  log_debug("Allocated descriptor sets {} with pool {}", group._sets,
            STATE->descriptor_pools[group._pool_index].handle);

  update_descriptors(desc, group._sets.slice());

  return group;
}

BindGroup::~BindGroup() noexcept {
  if (_layout != VK_NULL_HANDLE) {
    STATE->vk.DestroyDescriptorSetLayout(STATE->device, _layout,
                                         &STATE->vk_cpu_alloc_callbacks);
    STATE->vk.FreeDescriptorSets(STATE->device,
                                 STATE->descriptor_pools[_pool_index].handle,
                                 _sets.len(), _sets.data());
    log_debug("Freed descriptor sets {} from pool {}", _sets,
              STATE->descriptor_pools[_pool_index].handle);
  }
}

} // namespace vulkan_renderer
