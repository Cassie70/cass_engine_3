cmake_minimum_required(VERSION 3.20)

project(engine LANGUAGES C CXX)

# Disable optional external dependencies in FreeType so it builds self-contained
set(FT_DISABLE_HARFBUZZ ON CACHE BOOL "" FORCE)
set(FT_DISABLE_BZIP2 ON CACHE BOOL "" FORCE)
set(FT_DISABLE_BROTLI ON CACHE BOOL "" FORCE)
set(FT_DISABLE_PNG ON CACHE BOOL "" FORCE)
set(FT_DISABLE_ZLIB OFF CACHE BOOL "" FORCE)

set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)

add_subdirectory(dependencies/glfw)
add_subdirectory(dependencies/cass/json)
add_subdirectory(dependencies/freetype)

add_library(engine
  src/audio/AudioManager.cpp
  src/audio/detail/AudioChannel.cpp
  src/audio/detail/AudioSound.cpp
  src/core/Application.cpp
  src/core/Time.cpp
  src/window/Window.cpp
  src/graphics/vulkan/VulkanContext.cpp
  src/graphics/vulkan/GpuBuffer.cpp
  src/graphics/vulkan/Swapchain.cpp
  src/graphics/vulkan/TextureRegistry.cpp
  src/graphics/vulkan/Texture.cpp
  src/graphics/Renderer2D.cpp
  src/graphics/Render.cpp
  src/graphics/SpriteAnimation.cpp
  src/graphics/text/MsdfGenerator.cpp
  src/graphics/text/Font.cpp
  dependencies/miniaudio/miniaudio.c
)

set_target_properties(engine PROPERTIES
  C_STANDARD 11
  C_STANDARD_REQUIRED ON
)

target_compile_definitions(engine PUBLIC GLFW_INCLUDE_NONE)

target_include_directories(engine PUBLIC
  ${CMAKE_CURRENT_SOURCE_DIR}/src
  ${CMAKE_CURRENT_SOURCE_DIR}/src/core
  ${CMAKE_CURRENT_SOURCE_DIR}/dependencies
  ${CMAKE_CURRENT_SOURCE_DIR}/dependencies/stb
)

set(SHADER_OUTPUT_DIR "${CMAKE_BINARY_DIR}/shaders")
file(TO_CMAKE_PATH "${SHADER_OUTPUT_DIR}" SHADER_OUTPUT_DIR)
target_compile_definitions(
  engine PRIVATE "CASS_SHADER_DIRECTORY=\"${SHADER_OUTPUT_DIR}\""
)

find_program(SLANGC_EXECUTABLE slangc
  HINTS
    "$ENV{VULKAN_SDK}/Bin"
    "C:/VulkanSDK/1.4.363.0/Bin"
)

if(SLANGC_EXECUTABLE)
  add_custom_command(
    OUTPUT "${CMAKE_CURRENT_SOURCE_DIR}/src/shaders/renderer2d.spv"
    COMMAND ${SLANGC_EXECUTABLE}
      "${CMAKE_CURRENT_SOURCE_DIR}/src/shaders/renderer2d.slang"
      -target spirv -profile spirv_1_4 -emit-spirv-directly
      -fvk-use-entrypoint-name -entry vertMain -entry fragMain
      -o "${CMAKE_CURRENT_SOURCE_DIR}/src/shaders/renderer2d.spv"
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/shaders/renderer2d.slang"
    COMMENT "Compiling renderer2d.slang to SPIR-V"
  )
  add_custom_target(
    compile_shaders
    DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/src/shaders/renderer2d.spv"
  )
endif()

file(GLOB_RECURSE SHADER_FILES CONFIGURE_DEPENDS
  "${CMAKE_CURRENT_SOURCE_DIR}/src/shaders/*"
)

set(SHADER_COPY_COMMANDS)
foreach(shader IN LISTS SHADER_FILES)
  file(RELATIVE_PATH shader_relative_path
    "${CMAKE_CURRENT_SOURCE_DIR}/src/shaders"
    "${shader}"
  )
  get_filename_component(shader_relative_directory "${shader_relative_path}" DIRECTORY)

  list(APPEND SHADER_COPY_COMMANDS
    COMMAND ${CMAKE_COMMAND} -E make_directory
      "${SHADER_OUTPUT_DIR}/${shader_relative_directory}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${shader}"
      "${SHADER_OUTPUT_DIR}/${shader_relative_path}"
  )
endforeach()

add_custom_target(copy_shaders ALL
  ${SHADER_COPY_COMMANDS}
  COMMENT "Copying changed shader assets"
  VERBATIM
)

if(TARGET compile_shaders)
  add_dependencies(copy_shaders compile_shaders)
endif()

find_package(Vulkan REQUIRED)

target_link_libraries(engine PUBLIC
  glfw
  Vulkan::Vulkan
  cass::json
  freetype
)
