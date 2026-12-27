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

set(MSDFGEN_CORE_ONLY ON CACHE BOOL "" FORCE)
set(MSDFGEN_BUILD_STANDALONE OFF CACHE BOOL "" FORCE)
set(MSDFGEN_USE_VCPKG OFF CACHE BOOL "" FORCE)
set(MSDFGEN_USE_SKIA OFF CACHE BOOL "" FORCE)
set(MSDFGEN_DISABLE_SVG ON CACHE BOOL "" FORCE)
set(MSDFGEN_DISABLE_PNG ON CACHE BOOL "" FORCE)
set(MSDFGEN_DYNAMIC_RUNTIME ON CACHE BOOL "" FORCE)

add_subdirectory(dependencies/glfw)
add_subdirectory(dependencies/cass/json)
add_subdirectory(dependencies/cass/physics)
add_subdirectory(dependencies/freetype)
add_subdirectory(dependencies/msdfgen)

find_package(Vulkan REQUIRED)

# ---------------------------------------------------------------------------
# Shaders
#
# Compiled artifacts land in the build tree, never in the source tree: a build
# must not modify `src/`.
# ---------------------------------------------------------------------------
set(SHADER_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/shaders")
set(SHADER_OUTPUT_DIR "${CMAKE_BINARY_DIR}/shaders")
file(TO_CMAKE_PATH "${SHADER_OUTPUT_DIR}" SHADER_OUTPUT_DIR)

set(COMPILED_SPIRV "${SHADER_OUTPUT_DIR}/renderer2d.spv")

find_program(SLANGC_EXECUTABLE slangc
  HINTS
    "$ENV{VULKAN_SDK}/Bin"
    "C:/VulkanSDK/1.4.363.0/Bin"
)

if(SLANGC_EXECUTABLE)
  add_custom_command(
    OUTPUT "${COMPILED_SPIRV}"
    COMMAND ${CMAKE_COMMAND} -E make_directory "${SHADER_OUTPUT_DIR}"
    COMMAND ${SLANGC_EXECUTABLE}
      "${SHADER_SOURCE_DIR}/renderer2d.slang"
      -target spirv -profile spirv_1_4 -emit-spirv-directly
      -fvk-use-entrypoint-name -entry vertMain -entry fragMain
      -o "${COMPILED_SPIRV}"
    DEPENDS "${SHADER_SOURCE_DIR}/renderer2d.slang"
    COMMENT "Compiling renderer2d.slang to SPIR-V"
    VERBATIM
  )
  add_custom_target(compile_shaders DEPENDS "${COMPILED_SPIRV}")
else()
  # Without slangc, fall back to the committed SPIR-V so a fresh checkout still
  # runs; it is copied into the build tree and never written back to `src/`.
  add_custom_target(compile_shaders
    COMMAND ${CMAKE_COMMAND} -E make_directory "${SHADER_OUTPUT_DIR}"
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
      "${SHADER_SOURCE_DIR}/renderer2d.spv" "${COMPILED_SPIRV}"
    COMMENT "Copying prebuilt renderer2d.spv"
    VERBATIM
  )
endif()

# Copy the remaining shader assets (sources and auxiliary SPIR-V). The
# `renderer2d.spv` output is excluded: it is produced by `compile_shaders` and a
# stale committed copy must never overwrite it.
file(GLOB_RECURSE SHADER_FILES CONFIGURE_DEPENDS
  "${SHADER_SOURCE_DIR}/*"
)
list(REMOVE_ITEM SHADER_FILES "${SHADER_SOURCE_DIR}/renderer2d.spv")

set(SHADER_COPY_COMMANDS)
foreach(shader IN LISTS SHADER_FILES)
  file(RELATIVE_PATH shader_relative_path
    "${SHADER_SOURCE_DIR}"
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

add_dependencies(copy_shaders compile_shaders)

# ---------------------------------------------------------------------------
# Layering
#
# The engine is a C++ modules library split in three static libraries so that
# the public/private boundary is enforced by the build, not by convention:
#
#   engine_core    value types, window, input and events
#   engine_detail  Vulkan, renderer, swapchain, audio backends, MSDF generator
#   engine         the game-facing API (Render, Application, Font, Audio, ...)
#
# `engine_detail` is linked into `engine` PRIVATE, so its module directories are
# used while compiling the engine and are not propagated to a consumer: `import
# cass.engine.graphics.renderer2d;` from a game does not resolve. CMake 3.28+
# allows a single CXX_MODULES file set per target, so layering is what keeps the
# detail modules out of reach; a single target cannot express that split.
#
# There is intentionally no umbrella module: a game imports exactly the modules
# it uses (`cass.engine.graphics.render`, `cass.engine.core.application`, ...),
# and each public module re-exports only the types in its API surface.
# ---------------------------------------------------------------------------

# --- engine_core -----------------------------------------------------------
add_library(engine_core STATIC)

target_sources(engine_core
  PUBLIC
    FILE_SET CXX_MODULES FILES
      src/audio/AudioTypes.cppm
      src/event/Event.cppm
      src/event/GamepadEvent.cppm
      src/event/KeyEvent.cppm
      src/event/MouseEvent.cppm
      src/graphics/Camera2D.cppm
      src/graphics/Texture.cppm
      src/graphics/Types.cppm
      src/input/Gamepad.cppm
      src/input/Key.cppm
      src/input/Mouse.cppm
      src/window/Window.cppm
      src/window/WindowProperties.cppm
)

target_sources(engine_core
  PRIVATE
    src/window/Window.cpp
)

# --- engine_detail ---------------------------------------------------------
add_library(engine_detail STATIC)

target_sources(engine_detail
  PUBLIC
    FILE_SET CXX_MODULES FILES
      src/audio/detail/AudioChannel.cppm
      src/audio/detail/AudioSound.cppm
      src/graphics/Renderer2D.cppm
      src/graphics/detail/ActiveRenderer.cppm
      src/graphics/text/detail/MsdfGenerator.cppm
      src/graphics/vulkan/GpuBuffer.cppm
      src/graphics/vulkan/Swapchain.cppm
      src/graphics/vulkan/Texture.cppm
      src/graphics/vulkan/TextureRegistry.cppm
      src/graphics/vulkan/VulkanContext.cppm
)

target_sources(engine_detail
  PRIVATE
    src/audio/detail/AudioChannel.cpp
    src/audio/detail/AudioSound.cpp
    src/graphics/Renderer2D.cpp
    src/graphics/detail/ActiveRenderer.cpp
    src/graphics/text/detail/MsdfGenerator.cpp
    src/graphics/vulkan/GpuBuffer.cpp
    src/graphics/vulkan/Swapchain.cpp
    src/graphics/vulkan/Texture.cpp
    src/graphics/vulkan/TextureRegistry.cpp
    src/graphics/vulkan/VulkanContext.cpp
    dependencies/miniaudio/miniaudio.c
)

# --- engine (public facade) ------------------------------------------------
add_library(engine STATIC)

target_sources(engine
  PUBLIC
    FILE_SET CXX_MODULES FILES
      src/audio/AudioManager.cppm
      src/core/Application.cppm
      src/core/Geometry.cppm
      src/graphics/Drawables.cppm
      src/graphics/AnimatedSprite.cppm
      src/graphics/Resources.cppm
      src/graphics/Render.cppm
      src/graphics/SpriteSheet.cppm
      src/graphics/TileMap2D.cppm
      src/graphics/text/Font.cppm
      src/physics/PhysicsTypes.cppm
      src/physics/Physics.cppm
      src/ui/UI.cppm
      src/world/Level2D.cppm
)

target_sources(engine
  PRIVATE
    src/audio/AudioManager.cpp
    src/core/Application.cpp
    src/graphics/Render.cpp
    src/graphics/AnimatedSprite.cpp
    src/graphics/Resources.cpp
    src/graphics/SpriteSheet.cpp
    src/graphics/TileMap2D.cpp
    src/graphics/text/Font.cpp
    src/physics/Physics.cpp
    src/ui/UI.cpp
)

foreach(lib engine_core engine_detail engine)
  set_target_properties(${lib} PROPERTIES
    C_STANDARD 11
    C_STANDARD_REQUIRED ON
    CXX_SCAN_FOR_MODULES ON
  )
  target_compile_features(${lib} PUBLIC cxx_std_23)

  # Solo importa a las unidades del motor que incluyen glfw3.h.
  target_compile_definitions(${lib} PRIVATE GLFW_INCLUDE_NONE)

  # Project headers are modules and are reached through `import`, never through
  # the include path. Las raíces de terceros quedan privadas: el código de juego
  # no necesita ninguna cabecera de dependencia, de modo que <GLFW/glfw3.h> (ni
  # su forma larga <glfw/include/GLFW/glfw3.h>) no es alcanzable desde `app`.
  target_include_directories(${lib} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/dependencies
    ${CMAKE_CURRENT_SOURCE_DIR}/dependencies/stb
  )
endforeach()

# The linear math library is also part of the game-facing API.
target_include_directories(engine PUBLIC
  "${CMAKE_CURRENT_SOURCE_DIR}/dependencies/cass/linear"
)

target_compile_definitions(
  engine_detail PRIVATE "CASS_SHADER_DIRECTORY=\"${SHADER_OUTPUT_DIR}\""
)

# Vulkan, FreeType, MSDFGen and GLFW are implementation dependencies. Static
# library link requirements still reach the final executable without adding
# their headers or module files to the game-facing interface.
target_link_libraries(engine_core
  PRIVATE
    glfw
)

target_link_libraries(engine_detail
  PRIVATE
    freetype
    glfw
    msdfgen::msdfgen-core
    Vulkan::Vulkan
  PUBLIC
    engine_core
)

# `engine_detail` is PRIVATE: a game gets its symbols on the link line but not
# its module directories, so the detail modules cannot be imported.
target_link_libraries(engine
  PRIVATE
    engine_detail
    freetype
    cass::json
    cass::physics
  PUBLIC
    engine_core
)
