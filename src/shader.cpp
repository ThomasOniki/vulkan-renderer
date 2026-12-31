#include "vulkan-renderer/shader.hpp"

#include <SPIRV/GlslangToSpv.h>
#include <glslang/Public/ResourceLimits.h>
#include <glslang/Public/ShaderLang.h>
#include <vector>

#include "vulkan-renderer/state.hpp"
#include "yacsl/debug/assert.hpp"
#include "yacsl/debug/log.hpp"
#include "yacsl/debug/panic.hpp"
#include "yacsl/memory/lifetimes.hpp"
#include "yacsl/type_aliases.hpp"

namespace vulkan_renderer {

yacsl::containers::Result<Shader, Shader::Error>
Shader::compile(yacsl::ranges::StringView glsl, ShaderKind kind) noexcept {
  EShLanguage lang = [&] {
    switch (kind) {
    case ShaderKind::Vertex:
      return EShLangVertex;
    case ShaderKind::Fragment:
      return EShLangFragment;
    case ShaderKind::Compute:
      return EShLangCompute;
    [[unlikely]] case ShaderKind::Auto:
      yacsl::debug::panic(
          "ShaderKind::Auto is only supported when passing "
          "filenames ending with .vert, .frag or .comp, not {}!",
          kind);
    [[unlikely]] default:
      yacsl::debug::panic("Invalid shader kind {}!", kind);
    }
  }();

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
    yacsl::debug::log_error("shader info log:\n{}", shader.getInfoLog());
    return Error::ParseError;
  }

  auto program = glslang::TProgram();
  program.addShader(&shader);

  if (!program.link(EShMsgDefault)) {
    return Error::LinkError;
  }

  auto& intermediate = *program.getIntermediate(lang);

  std::vector<yacsl::u32> code;

  glslang::SpvOptions opts = {
      .disassemble = true,
      .validate    = true,
  };
  spv::SpvBuildLogger logger;
  glslang::GlslangToSpv(intermediate, code, &logger, &opts);

  std::string ver;
  glslang::GetSpirvVersion(ver);
  yacsl::debug::log_info("SPIRV ver: {}", ver.c_str());

  if (!logger.getAllMessages().empty()) {
    yacsl::debug::log_error("SPIRV log messages: {}",
                            logger.getAllMessages().c_str());
    return Error::ParseError;
  }

  VkShaderModuleCreateInfo info = {
      .sType    = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
      .codeSize = code.size() * sizeof(yacsl::u32),
      .pCode    = code.data(),
  };

  Shader ret;

  yacsl::debug::assert_eq(
      STATE->vk.CreateShaderModule(
          STATE->device, &info, &STATE->vk_cpu_alloc_callbacks, &ret._handle),
      VK_SUCCESS);
  yacsl::debug::log_debug("Created shader module {}", ret._handle);

  return ret;
}

void Shader::deinit(this Shader& self) noexcept {
  if (self._handle != VK_NULL_HANDLE) {
    STATE->vk.DestroyShaderModule(STATE->device, self._handle,
                                  &STATE->vk_cpu_alloc_callbacks);
    yacsl::debug::log_debug("Destroyed shader module {}", self._handle);
  }
}

} // namespace vulkan_renderer
