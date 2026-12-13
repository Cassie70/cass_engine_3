cmake_minimum_required(VERSION 3.28)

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

# The engine is a C++20 modules library: every header is a module interface unit
# (FILE_SET CXX_MODULES) and every translation unit is a module implementation
# unit. Third-party and standard library headers stay in each module's global
# module fragment, so they are never attached to a named module.
add_library(engine)

target_sources(engine
  PUBLIC
    FILE_SET CXX_MODULES FILES
      src/audio/AudioTypes.cppm
      src/audio/AudioManager.cppm
      src/audio/detail/AudioChannel.cppm
      src/audio/detail/AudioSound.cppm
      src/core/Application.cppm
      src/core/Time.cppm
      src/event/Event.cppm
      src/event/EventType.cppm
      src/event/GamepadEvent.cppm
      src/event/KeyEvent.cppm
      src/event/MouseEvent.cppm
      src/graphics/Camera2D.cppm
      src/graphics/Render.cppm
      src/graphics/Renderer2D.cppm
      src/graphics/SpriteAnimation.cppm
      src/graphics/Types.cppm
      src/graphics/text/Font.cppm
      src/graphics/text/MsdfGenerator.cppm
      src/graphics/vulkan/GpuBuffer.cppm
      src/graphics/vulkan/Swapchain.cppm
      src/graphics/vulkan/Texture.cppm
      src/graphics/vulkan/TextureRegistry.cppm
      src/graphics/vulkan/VulkanContext.cppm
      src/input/Gamepad.cppm
      src/input/Key.cppm
      src/input/Mouse.cppm
      src/window/Window.cppm
      src/window/WindowProperties.cppm
  PRIVATE
    src/audio/AudioManager.cpp
    src/audio/detail/AudioChannel.cpp
    src/audio/detail/AudioSound.cpp
    src/core/Application.cpp
    src/core/Time.cpp
    src/graphics/Render.cpp
    src/graphics/Renderer2D.cpp
    src/graphics/SpriteAnimation.cpp
    src/graphics/text/Font.cpp
    src/graphics/text/MsdfGenerator.cpp
    src/graphics/vulkan/GpuBuffer.cpp
    src/graphics/vulkan/Swapchain.cpp
    src/graphics/vulkan/Texture.cpp
    src/graphics/vulkan/TextureRegistry.cpp
    src/graphics/vulkan/VulkanContext.cpp
    src/window/Window.cpp
    dependencies/miniaudio/miniaudio.c
)

set_target_properties(engine PROPERTIES
  C_STANDARD 11
  C_STANDARD_REQUIRED ON
  CXX_SCAN_FOR_MODULES ON
)

target_compile_features(engine PUBLIC cxx_std_23)

# Solo importa a las unidades del motor que incluyen glfw3.h.
target_compile_definitions(engine PRIVATE GLFW_INCLUDE_NONE)

# Project headers are modules and are reached through `import`, never through the
# include path. Las raíces de terceros quedan privadas: el código de juego no
# necesita ninguna cabecera de dependencia, de modo que <GLFW/glfw3.h> (ni su
# forma larga <glfw/include/GLFW/glfw3.h>) no es alcanzable desde `app`. Si algún
# día el juego necesita una cabecera de terceros, conviene exponerla
# explícitamente en lugar de reabrir estas rutas.
target_include_directories(engine PRIVATE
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

# GLFW es un detalle de implementación: sus cabeceras solo llegan a las unidades
# del propio `engine`. El código de juego usa `Window`, `GamepadId`, `Key` y
# `Mouse`, así que incluir <GLFW/glfw3.h> desde `app` es ahora un error de
# compilación. `engine` es estática, de modo que CMake sigue poniendo glfw en la
# línea de enlazado del consumidor (como $<LINK_ONLY:glfw>) sin propagar sus
# rutas de inclusión.
target_link_libraries(engine
  PRIVATE
    glfw
  PUBLIC
    Vulkan::Vulkan
    cass::json
    freetype
)
