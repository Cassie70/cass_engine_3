cmake_minimum_required(VERSION 3.20)

project(engine LANGUAGES CXX)

add_library(engine src/core/Application.cpp src/window/Window.cpp src/core/Time.cpp)

target_include_directories(engine PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

set(SHADER_OUTPUT_DIR "${CMAKE_BINARY_DIR}/shaders")
file(TO_CMAKE_PATH "${SHADER_OUTPUT_DIR}" SHADER_OUTPUT_DIR)
target_compile_definitions(
  engine PRIVATE "CASS_SHADER_DIRECTORY=\"${SHADER_OUTPUT_DIR}\""
)

add_custom_target(
  copy_shaders ALL
  COMMAND
    ${CMAKE_COMMAND} -E copy_directory
    "${CMAKE_CURRENT_SOURCE_DIR}/src/shaders" "${SHADER_OUTPUT_DIR}"
  COMMENT "Copying shader assets"
)

find_package(Vulkan REQUIRED)
add_subdirectory(dependencies/glfw)

target_link_libraries(engine PUBLIC glfw Vulkan::Vulkan)