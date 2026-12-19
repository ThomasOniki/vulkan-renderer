#include "vulkan-renderer/texture.hpp"
#include "image_view.hpp"
#include "vulkan-renderer/cmd_encoder.hpp"
#include "vulkan-renderer/gpu_buffer.hpp"
#include "vulkan-renderer/state.hpp"
#include "yacsl/debug/assert.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/image/decode.hpp"
#include "yacsl/math/vector.hpp"
#include <vulkan/vulkan_core.h>

using yacsl::debug::assert_eq;

namespace vulkan_renderer {

static VkImage create_image(VkFormat                        format,
                            yacsl::math::Vec2<yacsl::usize> size) {
  VkImageCreateInfo image_info = {
      .sType       = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
      .imageType   = VK_IMAGE_TYPE_2D,
      .format      = format,
      .extent      = {.width  = static_cast<yacsl::u32>(size[0]),
                      .height = static_cast<yacsl::u32>(size[1]),
                      .depth  = 1},
      .mipLevels   = 1,
      .arrayLayers = 1,
      .samples     = VK_SAMPLE_COUNT_1_BIT,
      .tiling      = VK_IMAGE_TILING_LINEAR,
      .usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT,
      .sharingMode           = VK_SHARING_MODE_EXCLUSIVE,
      .queueFamilyIndexCount = 1,
      .pQueueFamilyIndices   = &STATE->device_info.queue_family_index,
      .initialLayout         = VK_IMAGE_LAYOUT_UNDEFINED,
  };
  VkImage image = VK_NULL_HANDLE;
  assert_eq(STATE->vk.CreateImage(STATE->device, &image_info,
                                  &STATE->vk_cpu_alloc_callbacks, &image),
            VK_SUCCESS);
  yacsl::debug::log_debug("Created texture image {}", image);

  return image;
}

Texture::Texture(yacsl::image::Decoded decoded, VkFormat format) noexcept {
  // NOLINTNEXTLINE(*)
  image_ = create_image(format, decoded.size);

  VkMemoryRequirements requirements;
  STATE->vk.GetImageMemoryRequirements(STATE->device, image_, &requirements);

  VkMemoryAllocateInfo malloc_info = {
      .sType           = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
      .allocationSize  = requirements.size,
      .memoryTypeIndex = STATE->device_info.optimal_memory_type_index,
  };
  assert_eq(STATE->vk.AllocateMemory(STATE->device, &malloc_info,
                                     &STATE->vk_cpu_alloc_callbacks, &memory_),
            VK_SUCCESS);

  assert_eq(STATE->vk.BindImageMemory(STATE->device, image_, memory_, 0),
            VK_SUCCESS);

  auto staging_buffer =
      GPUBuffer(decoded.data.slice(), VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                GPUBuffer::MemoryType::MapOnWrite);

  {
    auto cmd_encoder = CmdEncoder();
    cmd_encoder.begin();

    VkImageMemoryBarrier barrier = {
        .sType               = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
        .srcAccessMask       = 0,
        .dstAccessMask       = VK_ACCESS_TRANSFER_WRITE_BIT,
        .oldLayout           = VK_IMAGE_LAYOUT_UNDEFINED,
        .newLayout           = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        .srcQueueFamilyIndex = STATE->device_info.queue_family_index,
        .dstQueueFamilyIndex = STATE->device_info.queue_family_index,
        .image               = image_,
        .subresourceRange    = {.aspectMask     = VK_IMAGE_ASPECT_COLOR_BIT,
                                .baseMipLevel   = 0,
                                .levelCount     = 1,
                                .baseArrayLayer = 0,
                                .layerCount     = 1},
    };
    STATE->vk.CmdPipelineBarrier(
        cmd_encoder.handle(), VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
        VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &barrier);

    VkBufferImageCopy region = {
        .bufferOffset      = 0,
        .bufferRowLength   = static_cast<yacsl::u32>(decoded.size[0]),
        .bufferImageHeight = static_cast<yacsl::u32>(decoded.size[1]),
        .imageSubresource =
            {
                .aspectMask     = VK_IMAGE_ASPECT_COLOR_BIT,
                .mipLevel       = 0,
                .baseArrayLayer = 0,
                .layerCount     = 1,
            },
        .imageOffset = {.x = 0, .y = 0, .z = 0},
        .imageExtent =
            {
                .width  = static_cast<yacsl::u32>(decoded.size[0]),
                .height = static_cast<yacsl::u32>(decoded.size[1]),
                .depth  = 1,
            },
    };
    STATE->vk.CmdCopyBufferToImage(
        cmd_encoder.handle(), staging_buffer.handle(), image_,
        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
    yacsl::debug::log_trace1("Copied buffer {} to image {}",
                             staging_buffer.handle(), image_);

    barrier.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    barrier.oldLayout     = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    barrier.newLayout     = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    STATE->vk.CmdPipelineBarrier(cmd_encoder.handle(),
                                 VK_PIPELINE_STAGE_TRANSFER_BIT,
                                 VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, 0, 0,
                                 nullptr, 0, nullptr, 1, &barrier);

    cmd_encoder.end();
    cmd_encoder.submit({});
  }

  // NOLINTNEXTLINE(cppcoreguidelines-prefer-member-initializer)
  view_ = create_image_view(image_, format);

  VkSamplerCreateInfo sampler_info = {
      .sType                   = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
      .magFilter               = VK_FILTER_NEAREST,
      .minFilter               = VK_FILTER_NEAREST,
      .mipmapMode              = VK_SAMPLER_MIPMAP_MODE_NEAREST,
      .addressModeU            = VK_SAMPLER_ADDRESS_MODE_REPEAT,
      .addressModeV            = VK_SAMPLER_ADDRESS_MODE_REPEAT,
      .addressModeW            = VK_SAMPLER_ADDRESS_MODE_REPEAT,
      .anisotropyEnable        = VK_FALSE,
      .compareEnable           = VK_FALSE,
      .borderColor             = VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK,
      .unnormalizedCoordinates = VK_FALSE,
  };
  assert_eq(STATE->vk.CreateSampler(STATE->device, &sampler_info,
                                    &STATE->vk_cpu_alloc_callbacks, &sampler_),
            VK_SUCCESS);
}

Texture::~Texture() noexcept {
  if (image_ != VK_NULL_HANDLE) {
    STATE->vk.DestroySampler(STATE->device, sampler_,
                             &STATE->vk_cpu_alloc_callbacks);
    STATE->vk.DestroyImageView(STATE->device, view_,
                               &STATE->vk_cpu_alloc_callbacks);
    STATE->vk.FreeMemory(STATE->device, memory_,
                         &STATE->vk_cpu_alloc_callbacks);
    STATE->vk.DestroyImage(STATE->device, image_,
                           &STATE->vk_cpu_alloc_callbacks);
    yacsl::debug::log_debug("Destroyed texture image {}", image_);
  }
}

} // namespace vulkan_renderer
