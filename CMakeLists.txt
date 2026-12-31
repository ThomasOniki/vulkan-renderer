cmake_minimum_required(VERSION 3.28)
project(vulkan-renderer LANGUAGES CXX C)

include(
  "${CMAKE_CURRENT_SOURCE_DIR}/third_party/cmake-helpers/cmake-helpers.cmake")
include(CMakeDependentOption)

option(VULKAN_RENDERER_PCH "Use a precompiled header." ON)

option(VULKAN_RENDERER_WERROR "Treat warnings as errors." ON)
option(VULKAN_RENDERER_NO_LIBCPP "Don't link with the c++ standard library."
       OFF)
option(VULKAN_RENDERER_VALIDATION_LAYERS "Enable vulkan validation layers." OFF)

add_library(vulkan-renderer)
add_library(vulkan-renderer::vulkan-renderer ALIAS vulkan-renderer)

source_directory(vulkan-renderer "${CMAKE_CURRENT_SOURCE_DIR}/src")
public_include_directory(vulkan-renderer "${CMAKE_CURRENT_SOURCE_DIR}/include")
gen_export_header(vulkan-renderer "vulkan-renderer/compiler/export.hpp"
                  "VULKAN_RENDERER_API")

add_warnings(vulkan-renderer)

set_utf8(vulkan-renderer)
set_hidden_visibility(vulkan-renderer)
link_threads(vulkan-renderer)
target_compile_features(vulkan-renderer PUBLIC cxx_std_26)

set(YACSL_PCH "${VULKAN_RENDERER_PCH}")
set(YACSL_WERROR OFF)
set(YACSL_NO_LIBCPP "${VULKAN_RENDERER_NO_LIBCPP}")

add_subdirectory(third_party/yacsl)

set(VULKAN_HEADERS_ENABLE_INSTALL ON)
add_subdirectory(third_party/Vulkan-Headers)
set_target_properties(
  Vulkan-Headers
  PROPERTIES
    INTERFACE_SYSTEM_INCLUDE_DIRECTORIES
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/third_party/Vulkan-Headers/include>"
)

add_subdirectory(third_party/glfw)
set_target_properties(
  glfw
  PROPERTIES
    INTERFACE_SYSTEM_INCLUDE_DIRECTORIES
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/third_party/glfw/include>")

add_subdirectory(third_party/SPIRV-Headers)

set(SPIRV_SKIP_EXECUTABLES ON)
add_subdirectory(third_party/SPIRV-Tools)

set(ENABLE_HLSL OFF)
set(GLSLANG_ENABLE_INSTALL ON)
set(ENABLE_GLSLANG_BINARIES OFF)
add_subdirectory(third_party/glslang)
set_target_properties(
  glslang
  PROPERTIES
    INTERFACE_SYSTEM_INCLUDE_DIRECTORIES
    "$<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/third_party/glslang/glslang/..>"
)

target_link_libraries(vulkan-renderer PUBLIC Vulkan-Headers yacsl::yacsl)
target_link_libraries(
  vulkan-renderer PRIVATE glfw glslang::glslang
                          glslang::glslang-default-resource-limits)

if(NOT WIN32)
  if(APPLE)
    find_library(LIBVULKAN_PATH libvulkan.1.dylib REQUIRED)
  else()
    find_library(LIBVULKAN_PATH libvulkan.so.1 REQUIRED)
  endif()

  get_filename_component(LIBVULKAN_DIR "${LIBVULKAN_PATH}" DIRECTORY)

  target_link_options(vulkan-renderer PUBLIC "-Wl,-rpath,${LIBVULKAN_DIR}")
endif()

set_target_properties(vulkan-renderer PROPERTIES COMPILE_WARNING_AS_ERROR
                                                 ${VULKAN_RENDERER_WERROR})

target_compile_options(vulkan-renderer
                       PRIVATE "-Wno-missing-field-initializers")

if(VULKAN_RENDERER_NO_LIBCPP)
  target_compile_options(vulkan-renderer PUBLIC "-nostdinc++" "-fno-exceptions")
  target_link_options(vulkan-renderer PUBLIC "-nostdlib++")
  target_compile_definitions(vulkan-renderer PUBLIC VULKAN_RENDERER_NO_LIBCPP)
endif()

if(VULKAN_RENDERER_VALIDATION_LAYERS)
  target_compile_definitions(vulkan-renderer
                             PRIVATE VULKAN_RENDERER_VALIDATION_LAYERS)
endif()

if(VULKAN_RENDERER_PCH)
  target_precompile_headers(vulkan-renderer PUBLIC
                            "${CMAKE_CURRENT_SOURCE_DIR}/src/pch.hpp")
endif()

if(PROJECT_IS_TOP_LEVEL)
  add_subdirectory(examples)
endif()

install_project_targets(vulkan-renderer TARGETS vulkan-renderer)
