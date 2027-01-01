#include "common.hpp"

#include <SPIRV/GlslangToSpv.h>
#include <glslang/Public/ResourceLimits.h>
#include <glslang/Public/ShaderLang.h>
#include <limits.h>
#include <vulkan/vulkan_core.h>

#include "vulkan-renderer/state.hpp"
#include "yacsl/containers/string.hpp"
#include "yacsl/containers/vector.hpp"
#include "yacsl/debug/assert.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/fmt/format_string.hpp"
#include "yacsl/memory/lifetimes.hpp"

namespace {
enum class StrongUsage : VkBufferUsageFlags {};
} // namespace

namespace yacsl::fmt {
template <typename T> class Formatter;

template <> class Formatter<StrongUsage> {
public:
  constexpr char const* parse(this Formatter& /*self*/,
                              char const* fmt) noexcept {
    return fmt + 2;
  }
  void format(this Formatter const& /*self*/, containers::String* buf,
              StrongUsage flags) noexcept {
    if (flags != StrongUsage{0}) {
      for (u32 i = 0; i < sizeof(VkBufferUsageFlags) * CHAR_BIT; ++i) {
        auto masked = static_cast<VkBufferUsageFlags>(flags) & (1U << i);
        if (masked > 0) {
          fmt::format_to(buf, "{}|",
                         static_cast<VkBufferUsageFlagBits>(masked));
        }
      }
      buf->resize(buf->len() - 1);
    }
  }
};
} // namespace yacsl::fmt

namespace vulkan_renderer {

using yacsl::debug::assert_eq, yacsl::debug::log_debug;

yacsl::containers::Tuple<VkBuffer, VkDeviceMemory>
create_buffer(BufferInfo buffer_info) noexcept {
  VkBufferCreateInfo create_info = {
      .sType                 = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
      .size                  = buffer_info.size,
      .usage                 = buffer_info.usage,
      .sharingMode           = VK_SHARING_MODE_EXCLUSIVE,
      .queueFamilyIndexCount = 1,
      .pQueueFamilyIndices   = &STATE->device_info.queue_family_index,
  };
  VkBuffer buffer = VK_NULL_HANDLE;
  assert_eq(STATE->vk.CreateBuffer(STATE->device, &create_info,
                                   &STATE->vk_cpu_alloc_callbacks, &buffer),
            VK_SUCCESS);
  log_debug("Created buffer {} with size {}, usage {}", buffer,
            buffer_info.size, StrongUsage{buffer_info.usage});

  VkMemoryRequirements requirements;
  STATE->vk.GetBufferMemoryRequirements(STATE->device, buffer, &requirements);

  VkMemoryAllocateInfo alloc_info = {
      .sType           = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
      .allocationSize  = requirements.size,
      .memoryTypeIndex = buffer_info.mem_type_index,
  };
  VkDeviceMemory memory = VK_NULL_HANDLE;
  assert_eq(STATE->vk.AllocateMemory(STATE->device, &alloc_info,
                                     &STATE->vk_cpu_alloc_callbacks, &memory),
            VK_SUCCESS);

  assert_eq(STATE->vk.BindBufferMemory(STATE->device, buffer, memory, 0),
            VK_SUCCESS);

  return {buffer, memory};
}

VkImageView create_image_view(VkImage image, VkFormat format) noexcept {
  VkImageViewCreateInfo info = {
      .sType    = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
      .image    = image,
      .viewType = VK_IMAGE_VIEW_TYPE_2D,
      .format   = format,
      .subresourceRange =
          {
              .aspectMask = VK_IMAGE_ASPECT_COLOR_BIT,
              .levelCount = 1,
              .layerCount = 1,
          },
  };
  VkImageView image_view = VK_NULL_HANDLE;
  assert_eq(STATE->vk.CreateImageView(STATE->device, &info,
                                      &STATE->vk_cpu_alloc_callbacks,
                                      &image_view),
            VK_SUCCESS);
  return image_view;
}

VkSemaphore create_semaphore() noexcept {
  VkSemaphoreCreateInfo info = {
      .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO,
  };
  VkSemaphore semaphore = VK_NULL_HANDLE;
  assert_eq(STATE->vk.CreateSemaphore(STATE->device, &info,
                                      &STATE->vk_cpu_alloc_callbacks,
                                      &semaphore),
            VK_SUCCESS);
  return semaphore;
}

VkFence create_fence(VkFenceCreateFlags flags) noexcept {
  VkFenceCreateInfo info = {
      .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
      .flags = flags,
  };
  VkFence fence = VK_NULL_HANDLE;
  assert_eq(STATE->vk.CreateFence(STATE->device, &info,
                                  &STATE->vk_cpu_alloc_callbacks, &fence),
            VK_SUCCESS);
  return fence;
}

VkPipelineLayout create_pipeline_layout(
    yacsl::ranges::Slice<VkDescriptorSetLayout const, yacsl::u32>
        set_layouts) noexcept {
  VkPipelineLayoutCreateInfo info = {
      .sType                  = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
      .setLayoutCount         = set_layouts.len(),
      .pSetLayouts            = set_layouts.data(),
      .pushConstantRangeCount = 0,
  };

  VkPipelineLayout layout = nullptr;
  assert_eq(STATE->vk.CreatePipelineLayout(
                STATE->device, &info, &STATE->vk_cpu_alloc_callbacks, &layout),
            VK_SUCCESS);
  log_debug("Created pipeline layout {}", layout);
  return layout;
}

VkShaderModule create_shader_module(yacsl::ranges::StringView glsl,
                                    VkShaderStageFlagBits     stage) noexcept {
  EShLanguage lang = EShLangCount;
  if (stage == VK_SHADER_STAGE_VERTEX_BIT) {
    lang = EShLangVertex;
  } else if (stage == VK_SHADER_STAGE_FRAGMENT_BIT) {
    lang = EShLangFragment;
  } else if (stage == VK_SHADER_STAGE_COMPUTE_BIT) {
    lang = EShLangCompute;
  } else [[unlikely]] {
    yacsl::debug::unreachable("Invalid shader stage {}!", stage);
  }

  auto shader = glslang::TShader(lang);

  shader.setEnvTarget(glslang::EShTargetSpv, glslang::EShTargetSpv_1_0);
  shader.setEnvClient(glslang::EShClientVulkan, glslang::EShTargetVulkan_1_0);
  shader.setEntryPoint("main");

  int  glslver    = 450;
  bool fwd_compat = false;

  char const* string     = glsl.data();
  auto        string_len = static_cast<int>(glsl.len());
  shader.setStringsWithLengths(&string, &string_len, 1);

  glslang::TShader::ForbidIncluder includer;
  std::string                      preprocessed;
  shader.preprocess(GetDefaultResources(), glslver, ENoProfile, false,
                    fwd_compat, EShMsgDefault, &preprocessed, includer);

  string = preprocessed.c_str();
  shader.setStrings(&string, 1);

  if (!shader.parse(GetDefaultResources(), glslver, fwd_compat,
                    EShMsgDefault)) {
    yacsl::debug::panic("shader info log:\n{}", shader.getInfoLog());
  }

  auto program = glslang::TProgram();
  program.addShader(&shader);

  if (!program.link(EShMsgDefault)) {
    yacsl::debug::panic("program info log:\n{}", program.getInfoLog());
  }

  auto& intermediate = *program.getIntermediate(lang);

  std::vector<yacsl::u32> code;

  glslang::SpvOptions opts = {
      .disassemble = true,
      .validate    = true,
  };
  spv::SpvBuildLogger logger;
  glslang::GlslangToSpv(intermediate, code, &logger, &opts);

  if (!logger.getAllMessages().empty()) {
    yacsl::debug::panic("SPIRV log messages: {}",
                        logger.getAllMessages().c_str());
  }

  VkShaderModuleCreateInfo info = {
      .sType    = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
      .codeSize = code.size() * sizeof(yacsl::u32),
      .pCode    = code.data(),
  };

  VkShaderModule ret = VK_NULL_HANDLE;
  yacsl::debug::assert_eq(
      STATE->vk.CreateShaderModule(STATE->device, &info,
                                   &STATE->vk_cpu_alloc_callbacks, &ret),
      VK_SUCCESS);
  yacsl::debug::log_debug("Created shader module {}", ret);

  return ret;
}

} // namespace vulkan_renderer
