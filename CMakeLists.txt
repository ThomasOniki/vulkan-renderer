cmake_minimum_required(VERSION 3.28)
project(vulkan-renderer LANGUAGES CXX C)

include(
  "${CMAKE_CURRENT_SOURCE_DIR}/third_party/cmake-helpers/cmake-helpers.cmake")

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
add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/third_party/yacsl")
target_link_libraries(vulkan-renderer PUBLIC yacsl::yacsl)

add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/third_party/glfw")
target_link_libraries(vulkan-renderer PRIVATE glfw)

set(VULKAN_HEADERS_ENABLE_INSTALL ON)
add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/third_party/Vulkan-Headers")
target_link_libraries(vulkan-renderer PUBLIC Vulkan-Headers)

if(WIN32)
  set(VULKAN_RENDERER_VULKAN_LIBRARY_NAME vulkan-1.dll)
elseif(APPLE)
  set(VULKAN_RENDERER_VULKAN_LIBRARY_NAME libvulkan.1.dylib)
else()
  set(VULKAN_RENDERER_VULKAN_LIBRARY_NAME libvulkan.so.1)
endif()

if(NOT WIN32)
  find_library(VULKAN_RENDERER_VULKAN_LIBRARY_PATH
               "${VULKAN_RENDERER_VULKAN_LIBRARY_NAME}" REQUIRED)

  get_filename_component(VULKAN_RENDERER_VULKAN_LIBRARY_DIR
                         "${VULKAN_RENDERER_VULKAN_LIBRARY_PATH}" DIRECTORY)

  set_target_properties(
    vulkan-renderer
    PROPERTIES BUILD_RPATH "${VULKAN_RENDERER_VULKAN_LIBRARY_DIR}"
               INSTALL_RPATH "${VULKAN_RENDERER_VULKAN_LIBRARY_DIR}")
endif()

target_compile_definitions(
  vulkan-renderer
  PRIVATE
    VULKAN_RENDERER_VULKAN_LIBRARY_NAME="${VULKAN_RENDERER_VULKAN_LIBRARY_NAME}"
)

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
  add_subdirectory("${CMAKE_CURRENT_SOURCE_DIR}/examples")
endif()

install_project_targets(vulkan-renderer TARGETS vulkan-renderer)
