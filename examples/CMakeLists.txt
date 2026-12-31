file(
  GLOB_RECURSE
  VULKAN_RENDERER_EXAMPLE_SHADERS
  "${CMAKE_CURRENT_SOURCE_DIR}/shaders/*.vert"
  "${CMAKE_CURRENT_SOURCE_DIR}/shaders/*.frag"
  "${CMAKE_CURRENT_SOURCE_DIR}/shaders/*.comp")

file(GLOB_RECURSE VULKAN_RENDERER_EXAMPLE_SOURCES
     "${CMAKE_CURRENT_SOURCE_DIR}/src/*.cpp")

foreach(path IN LISTS VULKAN_RENDERER_EXAMPLE_SOURCES)
  cmake_path(RELATIVE_PATH path BASE_DIRECTORY
             "${CMAKE_CURRENT_SOURCE_DIR}/src" OUTPUT_VARIABLE out)
  cmake_path(REMOVE_EXTENSION out)

  add_executable("${out}")
  target_sources("${out}" PRIVATE "${path}" "${VULKAN_RENDERER_SHADERS}")
  add_warnings("${out}")

  target_compile_definitions(
    "${out}"
    PRIVATE
      "SHADER_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/shaders\""
      "VULKAN_RENDERER_EXAMPLE_ASSET_DIR=\"${CMAKE_CURRENT_SOURCE_DIR}/assets\""
  )

  target_link_libraries("${out}" PRIVATE vulkan-renderer)
endforeach()
