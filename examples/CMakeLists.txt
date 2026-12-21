file(GLOB_RECURSE VULKAN_RENDERER_EXAMPLE_SHADERS
     "${CMAKE_CURRENT_SOURCE_DIR}/shaders/*.slang")

foreach(path IN LISTS VULKAN_RENDERER_EXAMPLE_SHADERS)
  cmake_path(RELATIVE_PATH path BASE_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
             OUTPUT_VARIABLE out)
  cmake_path(REPLACE_EXTENSION out spv)

  add_custom_command(
    OUTPUT "${out}"
    COMMAND slangc -profile spirv_1_0 -O3 -o "${out}" "${path}"
    MAIN_DEPENDENCY "${path}"
    VERBATIM)

  list(APPEND VULKAN_RENDERER_SHADER_OUTPUTS
       "${CMAKE_CURRENT_BINARY_DIR}/${out}")
endforeach()

file(GLOB_RECURSE VULKAN_RENDERER_EXAMPLE_SOURCES
     "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")

foreach(path IN LISTS VULKAN_RENDERER_EXAMPLE_SOURCES)
  cmake_path(RELATIVE_PATH path BASE_DIRECTORY
             "${CMAKE_CURRENT_SOURCE_DIR}/src" OUTPUT_VARIABLE out)
  cmake_path(REMOVE_EXTENSION out)

  add_executable("${out}")
  target_sources("${out}" PRIVATE "${path}" "${VULKAN_RENDERER_SHADER_OUTPUTS}")
  add_warnings("${out}")

  if(VULKAN_RENDERER_LINT)
    enable_clang_tidy("${out}")
    enable_iwyu("${out}" -Xiwyu --use_c_headers)
  endif()

  target_compile_definitions(
    "${out}"
    PRIVATE
      "VULKAN_RENDERER_EXAMPLE_SHADER_BUILD_DIR=\"${CMAKE_CURRENT_BINARY_DIR}/shaders\""
      "VULKAN_RENDERER_EXAMPLE_ASSET_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/assets\""
  )

  target_link_libraries("${out}" PRIVATE vulkan-renderer)
endforeach()
