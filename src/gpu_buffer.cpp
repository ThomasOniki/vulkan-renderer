#include "vulkan-renderer/gpu_buffer.hpp"

#include <limits.h>
#include <vulkan/vulkan_core.h>

#include "common.hpp"
#include "vulkan-renderer/compute_context.hpp"
#include "vulkan-renderer/state.hpp"
#include "yacsl/containers/option.hpp"
#include "yacsl/containers/string.hpp"
#include "yacsl/debug/assert.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/fmt/format_string.hpp"
#include "yacsl/math/arithmetic.hpp"
#include "yacsl/memory/lifetimes.hpp"
#include "yacsl/ranges/slice.hpp"
#include "yacsl/type_aliases.hpp"
#include "yacsl/utils/nil.hpp"

using yacsl::u8, yacsl::u32, yacsl::usize, yacsl::containers::Option,
    yacsl::ranges::Slice;
using yacsl::debug::assert_eq, yacsl::debug::log_debug;

namespace vulkan_renderer {

GPUBuffer::GPUBuffer(Layout layout, VkBufferUsageFlags usage,
                     MemoryType memory_type) noexcept
    : _memory_type(memory_type) {
  VkDeviceSize align = memory_type <= MemoryType::GPUOptimalReadWrite
                           ? 1
                           : STATE->device_info.buffer_map_flush_align;

  if ((usage & VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT) > 0) {
    align = yacsl::math::max(align, STATE->device_info.ubo_align);
  }
  if ((usage & VK_BUFFER_USAGE_STORAGE_BUFFER_BIT) > 0) {
    align = yacsl::math::max(align, STATE->device_info.ssbo_align);
  }

  _padded_section_size =
      yacsl::math::round_up_to_multiple(layout.section_size, align);

  if (_memory_type == MemoryType::GPUOptimalReadOnly) {
    usage |= VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
  } else if (_memory_type == MemoryType::GPUOptimalWriteOnly) {
    usage |= VK_BUFFER_USAGE_TRANSFER_DST_BIT;
  } else if (_memory_type == MemoryType::GPUOptimalReadWrite) {
    usage |=
        VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
  }

  auto [buf, mem] = create_buffer(
      {.usage          = usage,
       .size           = static_cast<VkDeviceSize>(_padded_section_size *
                                                   layout.section_count),
       .mem_type_index = memory_type <= MemoryType::GPUOptimalReadWrite
                             ? STATE->device_info.optimal_memory_type_index
                             : STATE->device_info.mappable_memory_type_index});
  _buffer = buf;
  _memory = mem;

  if (memory_type == MemoryType::AlwaysMap) {
    assert_eq(STATE->vk.MapMemory(STATE->device, _memory, 0, VK_WHOLE_SIZE, 0,
                                  &_mapped),
              VK_SUCCESS);
  }
}

void GPUBuffer::deinit(this GPUBuffer& self) noexcept {
  if (self._buffer != VK_NULL_HANDLE) {
    if (self._memory_type == MemoryType::AlwaysMap) {
      STATE->vk.UnmapMemory(STATE->device, self._memory);
    }
    STATE->vk.FreeMemory(STATE->device, self._memory,
                         &STATE->vk_cpu_alloc_callbacks);
    STATE->vk.DestroyBuffer(STATE->device, self._buffer,
                            &STATE->vk_cpu_alloc_callbacks);
    log_debug("Destroyed buffer {}", self._buffer);
  }
}

static void copy(GPUBuffer const& src, GPUBuffer const& dst,
                 VkBufferCopy region) noexcept {
  auto compute_ctx = ComputeContext();
  compute_ctx.begin();
  compute_ctx.copy_buffers(src, dst, {region});
  compute_ctx.end();
  compute_ctx.submit({});
  ComputeContext::wait_queue_idle();
}

void GPUBuffer::access(this GPUBuffer& self, RWInfo info, void* pvoid_data,
                       bool write) noexcept {
  GPUBuffer*        to_map         = &self;
  Option<GPUBuffer> staging_buffer = yacsl::utils::NIL;
  VkDeviceSize      map_offset     = info.section * self._padded_section_size;

  yacsl::usize data_len = 0;
  if (write) {
    data_len = static_cast<Slice<u8 const>*>(pvoid_data)->len();
  } else {
    data_len = static_cast<Slice<u8>*>(pvoid_data)->len();
  }

  if (self._memory_type <= MemoryType::GPUOptimalReadWrite) {
    to_map = &staging_buffer.emplace(
        Layout{.section_size = data_len, .section_count = 1},
        write ? VK_BUFFER_USAGE_TRANSFER_SRC_BIT
              : VK_BUFFER_USAGE_TRANSFER_DST_BIT,
        MemoryType::AlwaysMap);
    map_offset = 0;

    if (!write) {
      copy(self, *to_map,
           {
               .srcOffset = info.section * self._padded_section_size,
               .dstOffset = 0,
               .size      = data_len,
           });
    }
  }

  if (to_map->_memory_type == MemoryType::MapOnWrite) {
    assert_eq(STATE->vk.MapMemory(STATE->device, to_map->_memory,
                                  info.section * self._padded_section_size,
                                  self._padded_section_size, 0,
                                  &to_map->_mapped),
              VK_SUCCESS);

    if (write) {
      auto const& data = *static_cast<Slice<u8 const>*>(pvoid_data);
      yacsl::memory::copy(data, static_cast<yacsl::u8*>(to_map->_mapped));
    } else {
      // NOLINTNEXTLINE(misc-const-correctness)
      auto& data = *static_cast<Slice<u8>*>(pvoid_data);
      yacsl::memory::copy(
          {static_cast<yacsl::u8*>(to_map->_mapped), data.len()}, data.data());
    }

  } else {
    if (write) {
      auto const& data = *static_cast<Slice<u8 const>*>(pvoid_data);
      yacsl::memory::copy(data, static_cast<yacsl::u8*>(to_map->_mapped) +
                                    map_offset);
    } else {
      // NOLINTNEXTLINE(misc-const-correctness)
      auto& data = *static_cast<Slice<u8>*>(pvoid_data);
      yacsl::memory::copy(
          {static_cast<yacsl::u8*>(to_map->_mapped) + map_offset, data.len()},
          data.data());
    }
  }

  VkMappedMemoryRange memory_range = {
      .sType  = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE,
      .memory = to_map->_memory,
      .offset = map_offset,
      .size   = to_map->_padded_section_size,
  };
  assert_eq(STATE->vk.FlushMappedMemoryRanges(STATE->device, 1, &memory_range),
            VK_SUCCESS);

  if (to_map->_memory_type == MemoryType::MapOnWrite) {
    STATE->vk.UnmapMemory(STATE->device, to_map->_memory);
  }

  if (write && to_map != &self) {
    copy(*to_map, self,
         {
             .srcOffset = 0,
             .dstOffset = info.section * self._padded_section_size,
             .size      = data_len,
         });
  }
}

} // namespace vulkan_renderer
